/* Copyright 2026 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

// The Annotations sidebar view (ADR-038): a card per annotation in reading
// order, with search and color filters on request.
//
//   [Search annotations     ]
//   (o) (o) (o)                  colors in use; picked ones filter the cards
//   +-------------------------+
//   |# [icon] Highlight Page 3|  # is the annotation's color
//   |# "the marked text ..."  |  up to kQuoteLines lines
//   |# the comment            |  muted; a click edits it in place
//   +-------------------------+

#include "base/Base.h"
#include "base/File.h"
#include "base/Win.h"
#include "gui/Dpi.h"

#include "gui/UIModels.h"
#include "gui/Layout.h"
#include "gui/win/WinGui.h"
#include "gui/PlatformFont.h"
#include "gui/Gfx.h"
#include "gui/GuiColors.h"
#include "gui/VirtCtrl.h"
#include "gui/win/ChromeCtrl.h"

#include "Settings.h"
#include "SumatraConfig.h"
#include "AppSettings.h"
#include "Annotation.h"
#include "DocController.h"
#include "EngineBase.h"
#include "base/GuessFileType.h"
#include "EngineAll.h"
#include "DisplayModel.h"
#include "Flags.h"
#include "Theme.h"
#include "Translations.h"
#include "SvgIcons.h"
#include "SumatraPDF.h"
#include "MainWindow.h"
#include "Notifications.h"
#include "AIChatTypes.h"
#include "WindowTab.h"
#include "AIChatPanel.h"
#include "Commands.h"
#include "AnnotSearch.h"
#include "AnnotEditToolbar.h"
#include "AnnotEditToolbarCommon.h"
#include "CommandAvailability.h"
#include "MainWindowCommon.h"
#include "SumatraDialogs.h"
#include "Toolbar.h"
#include "ToolbarCommon.h"
#include "SidebarPanel.h"

#include "AnnotFilterToolbar.h"
#include "AnnotFilterToolbarCommon.h"
#include "AppHelpersCommon.h"

// card geometry, in DIP
constexpr int kCardGap = 6;
constexpr int kCardPadX = 8;
constexpr int kCardPadY = 6;
constexpr int kCardRound = 8;
constexpr int kColorBarDx = 3;
constexpr int kCardIconDx = 16;
constexpr int kCardLineGap = 4;
constexpr int kQuoteLines = 3;
constexpr int kCommentLines = 6;
constexpr int kEditLines = 3;
// the color filter's dots
constexpr int kDotDx = 14;
constexpr int kDotGap = 8;
// text still being extracted: look again this often, this many pages at a time
constexpr UINT_PTR kQuoteTimerId = 0x4154;
constexpr UINT kQuoteRetryMs = 150;
constexpr int kMaxPendingQuotePages = 4;
constexpr int kQuotesPerTick = 24;

// an item of the context menu that the shared list menu doesn't have
constexpr int kMenuGoToPage = 100;
constexpr int kMenuCopyQuote = 101;
constexpr int kMenuCopyMarkdown = 104;
#if defined(SOLOKPDF_PDFIUM)
constexpr int kMenuCopyLocation = 105;
constexpr int kMenuChatQuote = 102;
constexpr int kMenuChatExcerpt = 103;
#endif

struct AnnotFilterToolbar;

// what a card shows; the annotation stays the engine's
struct AnnotCard {
    Annotation* annot = nullptr;
    // the text under a markup's quads
    Str quote;
    bool quotePending = false;
    Vec<RectF> quads;
    Str author;
    // Contents() as measured, to see when it changes
    Str comment;
    Color color = kColorUnset;
    ~AnnotCard() {
        str::Free(quote);
        str::Free(author);
        str::Free(comment);
    }
};

// the cards' rows, read by the list and UI Automation
struct AnnotCardsModel : ListBoxModel {
    AnnotFilterToolbar* f = nullptr;
    int ItemsCount() override;
    Str Item(int) override;
};

struct AnnotCardsList : VirtListBox {
    AnnotFilterToolbar* f = nullptr;
    int measuredDx = 0;

    int ContentDx();
    Str UiaItemStatus(int idx) override;
    void SetBounds(Rect) override;
    void Paint(VirtPaintCtx&) override;
    void DrawCard(DrawItemEvent* ev);
    void OnCardsMouseDown(VirtMouseEvent* ev);
    void OnCardsWheel(VirtMouseEvent* ev);
    void OnCardsKeyDown(VirtKeyEvent* ev);
    void OnCardsMenu(VirtMouseEvent* ev);
};

// the colors the document's annotations use, as dots to filter by
struct AnnotColorDots : VirtCtrl {
    AnnotFilterToolbar* f = nullptr;
    Vec<Color> colors;
    int hover = -1;

    AnnotColorDots();
    Size GetIdealSize() override;
    void Paint(VirtPaintCtx&) override;
    Rect DotRect(int i);
    int DotAt(Point local);
    void OnDotsMouseDown(VirtMouseEvent* ev);
    void OnDotsMouseMove(VirtMouseEvent* ev);
    void OnDotsLeave();
    void OnDotsTooltip(VirtTooltipEvent* ev);
};

struct AnnotFilterToolbar : AnnotFilterToolbarBase {
    Edit* searchEdit = nullptr;
    ILayout* searchRow = nullptr;
    AnnotColorDots* dots = nullptr;
    VirtButton* scanButton = nullptr;
    ILayout* scanRow = nullptr;
    // owns the cards' model
    AnnotCardsList* list = nullptr;
    ILayout* dotsRow = nullptr;
    VBox* layout = nullptr;
    AnnotListFilter filter;
    bool filterChanged = false;
    // parallel to annotations, and to visibleAnnots
    Vec<AnnotCard*> cards;
    Vec<AnnotCard*> visibleCards;
    // the document the cards were read from; a refresh while hidden only marks them stale
    WindowTab* loadedTab = nullptr;
    u64 loadedId = 0;
    bool stale = true;
    bool retryCards = false;
    bool quotesPaused = false;
    int pendingQuotes = 0;
    // the comment being edited in place
    Edit* commentEdit = nullptr;
    AnnotationTarget editTarget;
    bool editClosing = false;
    bool editAccept = false;
    int dpi = 96;
};

static void ReloadCards(AnnotFilterToolbar* f, ListViewport viewport);
static void ApplyFilter(AnnotFilterToolbar* f, ListViewport viewport);
static void UpdateScanButton(AnnotFilterToolbar* f);
static void MeasureCards(AnnotFilterToolbar* f);
static void PlaceCommentEdit(AnnotFilterToolbar* f);
static void EndCommentEdit(AnnotFilterToolbar* f, bool accept);
static void StartCommentEdit(AnnotFilterToolbar* f, int idx);
static void ShowCardMenu(AnnotFilterToolbar* f, int idx, Point screen);
static void DeleteSelectedCards(AnnotFilterToolbar* f);

static AnnotCard* VisibleCardAt(AnnotFilterToolbar* f, int idx) {
    return VecIsValidIndex(f->visibleCards, idx) ? f->visibleCards[idx] : nullptr;
}

static EngineBase* TabEngine(WindowTab* tab) {
    DisplayModel* dm = tab ? tab->AsFixed() : nullptr;
    return dm ? dm->GetEngine() : nullptr;
}

static bool IsViewShown(AnnotFilterToolbar* f) {
    return f && f->win && IsSidebarViewShown(f->win, SidebarView::Annotations);
}

// form fields, links and popups aren't annotations a reader makes
static bool IsListedAnnot(Annotation* annot) {
    switch (Type(annot)) {
        case AnnotationType::Widget:
        case AnnotationType::Link:
        case AnnotationType::Popup:
            return false;
        default:
            return true;
    }
}

static const char* AnnotTypeIcon(AnnotationType tp) {
    switch (tp) {
        case AnnotationType::Highlight:
            return gIconAnnotHighlight;
        case AnnotationType::Underline:
            return gIconAnnotUnderline;
        case AnnotationType::Squiggly:
            return gIconAnnotSquiggly;
        case AnnotationType::StrikeOut:
            return gIconAnnotStrikeOut;
        case AnnotationType::FreeText:
            return gIconAnnotFreeText;
        case AnnotationType::Line:
            return gIconAnnotLine;
        case AnnotationType::Square:
            return gIconAnnotSquare;
        case AnnotationType::Circle:
            return gIconAnnotCircle;
        case AnnotationType::Polygon:
            return gIconAnnotPolygon;
        case AnnotationType::PolyLine:
            return gIconAnnotPolyLine;
        case AnnotationType::Ink:
            return gIconAnnotInk;
        case AnnotationType::Redact:
            return gIconAnnotRedact;
        case AnnotationType::Stamp:
            return gIconAnnotStamp;
        case AnnotationType::Caret:
            return gIconAnnotCaret;
        case AnnotationType::FileAttachment:
            return gIconAnnotFileAttachment;
        default:
            return gIconAnnotText;
    }
}

//--- the marked text

// a page glyph counts as marked when a quad covers most of it, as for a selection
static bool GlyphInQuads(Rect glyph, const Vec<RectF>& quads) {
    if (glyph.dx <= 0 || glyph.dy <= 0) {
        return false;
    }
    for (RectF q : quads) {
        Rect isect = q.Round().Intersect(glyph);
        if (!isect.IsEmpty() && 1.0 * isect.dx * isect.dy / (1.0 * glyph.dx * glyph.dy) >= 0.3) {
            return true;
        }
    }
    return false;
}

// The text a markup marks, from the page text the engine extracted in the
// background: reading the list never extracts on this thread. pending: the
// page's text isn't there yet
static TempStr MarkedTextTemp(EngineBase* engine, AnnotCard* card, bool& pending) {
    pending = false;
    if (!engine || len(card->quads) == 0) {
        return {};
    }
    int textLen = 0;
    Rect* coords = nullptr;
    PageHit<Str> hit = engine->CachedTextForPage(PageNo(card->annot), &textLen, &coords);
    if (hit.busy) {
        pending = true;
        return {};
    }
    Str text = hit.value;
    if (len(text) == 0 || !coords) {
        return {};
    }
    str::Builder out;
    int byteIdx = 0;
    for (int i = 0; i < textLen && byteIdx < len(text); i++) {
        int start = byteIdx;
        int c = Utf8CodepointNext(text, byteIdx);
        bool isSpace = c == ' ' || c == '\t' || c == '\n' || c == '\r';
        if (isSpace) {
            // line breaks and soft-join spaces separate the marked words
            if (out.len > 0 && out.LastChar() != ' ') {
                out.AppendChar(' ');
            }
            continue;
        }
        if (GlyphInQuads(coords[i], card->quads)) {
            out.Append(Str(text.s + start, byteIdx - start));
        }
    }
    return str::NormalizeWSTemp(ToStrTemp(out));
}

#if defined(SOLOKPDF_PDFIUM)
TempStr AnnotationExcerptTemp(WindowTab* tab, Annotation* annot) {
    if (!CanAddChatQuote(tab)) return {};
    Str comment = Contents(annot);
    if (!AnnotationIsTextMarkup(Type(annot))) return TempStr(comment);
    AnnotCard card;
    card.annot = annot;
    card.quads = GetQuadPointsAsRect(annot);
    bool pending = false;
    TempStr quote = MarkedTextTemp(tab->GetEngine(), &card, pending);
    if (len(quote) == 0) return TempStr(comment);
    return comment ? fmt("%s\n\n%s", quote, comment) : quote;
}
#endif

static void PostedQuoteRetry(MainWindow* win);

static void CALLBACK QuoteTimerProc(HWND hwnd, UINT, UINT_PTR id, DWORD) {
    KillTimer(hwnd, id);
    MainWindow* win = FindMainWindowByHwnd(hwnd);
    if (win) {
        PostedQuoteRetry(win);
    }
}

static void ScheduleCardRetry(AnnotFilterToolbar* f) {
    if (auto* panel = f->win->sidebarPanel) {
        SetTimer(panel->hwnd, kQuoteTimerId, kQuoteRetryMs, QuoteTimerProc);
    }
}

static void StopCardRetry(AnnotFilterToolbar* f) {
    if (auto* panel = f->win->sidebarPanel) {
        KillTimer(panel->hwnd, kQuoteTimerId);
    }
}

// fills the quotes whose page text is ready; asks for at most
// kMaxPendingQuotePages pages at a time. Returns whether any changed
static bool FillQuotes(AnnotFilterToolbar* f) {
    if (f->quotesPaused || f->pendingQuotes == 0) {
        return false;
    }
    EngineBase* engine = TabEngine(FilterTab(f));
    if (!engine || engine->annotScanState == AnnotScanState::Stopping ||
        engine->annotScanState == AnnotScanState::Paused) {
        return false;
    }
    Vec<int> pendingPages;
    bool changed = false;
    int checked = 0;
    for (AnnotCard* card : f->cards) {
        if (!card->quotePending) {
            continue;
        }
        int pageNo = PageNo(card->annot);
        bool waiting = VecContains(pendingPages, pageNo);
        if (!waiting && len(pendingPages) >= kMaxPendingQuotePages) {
            continue;
        }
        bool pending = false;
        TempStr quote = waiting ? TempStr{} : MarkedTextTemp(engine, card, pending);
        if (waiting || pending) {
            if (!waiting) {
                VecAppend(pendingPages, pageNo);
            }
            continue;
        }
        card->quotePending = false;
        f->pendingQuotes--;
        str::ReplaceWithCopy(&card->quote, quote);
        changed = true;
        if (++checked == kQuotesPerTick) {
            break;
        }
    }
    if (f->pendingQuotes) {
        ScheduleCardRetry(f);
    }
    return changed;
}

static void PostedQuoteRetry(MainWindow* win) {
    AnnotFilterToolbar* f = IsMainWindowValidAndNotClosing(win) ? win->annotFilterToolbar : nullptr;
    if (!f || !IsViewShown(f)) {
        return;
    }
    WindowTab* tab = FilterTab(f);
    if (tab != f->loadedTab || (tab && tab->documentLoadId != f->loadedId)) {
        return;
    }
    if (f->retryCards) {
        ReloadCards(f, ListViewport::Keep);
        return;
    }
    if (FillQuotes(f)) {
        ApplyFilter(f, ListViewport::Keep);
    }
}

//--- loading and filtering

static void FreeCards(AnnotFilterToolbar* f) {
    DeleteVecMembers(f->cards);
    VecReset(f->visibleCards);
    VecReset(f->annotations);
    VecReset(f->visibleAnnots);
    f->pendingQuotes = 0;
}

static void ReadCards(AnnotFilterToolbar* f, Vec<Annotation*>* loaded) {
    FreeCards(f);
    Vec<Annotation*> all;
    for (Annotation* annot : *loaded) {
        if (IsListedAnnot(annot)) {
            VecAppend(all, annot);
        }
    }
    SortAnnotsByPosition(all);
    VecAppendVec(f->annotations, all);
    for (Annotation* annot : f->annotations) {
        auto* card = new AnnotCard();
        card->annot = annot;
        if (AnnotationIsTextMarkup(Type(annot))) {
            card->quads = GetQuadPointsAsRect(annot);
            card->quotePending = len(card->quads) > 0;
            f->pendingQuotes += card->quotePending;
        }
        card->author = str::Dup(Author(annot));
        card->comment = str::Dup(Contents(annot));
        card->color = AnnotListColor(annot);
        VecAppend(f->cards, card);
    }
}

// Keep the reader's current cards while a worker holds the annotation locks.
static void ReloadCards(AnnotFilterToolbar* f, ListViewport viewport) {
    EngineBase* engine = TabEngine(FilterTab(f));
    f->retryCards = !EngineMupdfVisitAnnots(engine, MkFunc1(ReadCards, f));
    if (f->retryCards) {
        ScheduleCardRetry(f);
        UpdateScanButton(f);
        return;
    }
    f->stale = false;
    FillQuotes(f);
    ApplyFilter(f, viewport);
}

bool AnnotsSearchShown(MainWindow* win) {
    auto* f = win->annotFilterToolbar;
    return f && f->searchRow->GetVisibility() == Visibility::Visible;
}

static bool UpdateDotsVisibility(AnnotFilterToolbar* f) {
    bool show = f->list->IsVisible() && AnnotsSearchShown(f->win) && len(f->dots->colors) > 1;
    f->dots->SetIsVisible(show);
    Visibility vis = show ? Visibility::Visible : Visibility::Collapse;
    if (f->dotsRow->GetVisibility() == vis) {
        return false;
    }
    f->dotsRow->SetVisibility(vis);
    return true;
}

// the colors in use, in the order their first annotations appear
static void UpdateDots(AnnotFilterToolbar* f) {
    AnnotColorDots* d = f->dots;
    VecReset(d->colors);
    for (AnnotCard* card : f->cards) {
        if (card->color != kColorUnset && !VecContains(d->colors, card->color)) {
            VecAppend(d->colors, card->color);
        }
    }
    // a picked color no annotation has any more filters nothing
    for (int i = len(f->filter.colors) - 1; i >= 0; i--) {
        if (!VecContains(d->colors, f->filter.colors[i])) {
            VecRemoveAt(f->filter.colors, i);
        }
    }
    if (UpdateDotsVisibility(f)) {
        RelayoutSidebarPanel(f->win->sidebarPanel);
    }
    d->Invalidate();
}

static Annotation* SelectedAnnot(AnnotFilterToolbar* f) {
    WindowTab* tab = FilterTab(f);
    return tab ? tab->selectedAnnotation : nullptr;
}

static AnnotScanState CurrentScan(AnnotFilterToolbar* f) {
    auto* engine = TabEngine(FilterTab(f));
    return engine ? engine->annotScanState : AnnotScanState::Idle;
}

static void UpdateScanButton(AnnotFilterToolbar* f) {
    AnnotScanState scan = CurrentScan(f);
    Str label;
    if (scan == AnnotScanState::Stopping) {
        label = Tr("Stopping annotation scan…");
    } else if (scan == AnnotScanState::Paused || f->quotesPaused) {
        label = Tr("Resume annotation scan");
    } else if (scan == AnnotScanState::Failed) {
        label = Tr("Retry annotation scan");
    } else if (scan == AnnotScanState::Running || f->pendingQuotes) {
        label = Tr("Stop annotation scan");
    }
    bool shown = label && IsViewShown(f);
    Visibility vis = shown ? Visibility::Visible : Visibility::Collapse;
    auto* button = f->scanButton;
    button->SetIsEnabled(scan != AnnotScanState::Stopping);
    if (str::Eq(button->s, label) && f->scanRow->GetVisibility() == vis) {
        return;
    }
    button->SetText(label);
    button->SetIsVisible(shown);
    f->scanRow->SetVisibility(vis);
    RelayoutSidebarPanel(f->win->sidebarPanel);
}

static void ToggleScan(AnnotFilterToolbar* f) {
    WindowTab* tab = FilterTab(f);
    auto* engine = TabEngine(tab);
    if (!engine || !IsViewShown(f) || engine->annotScanState == AnnotScanState::Stopping) {
        return;
    }
    AnnotScanState scan = engine->annotScanState;
    if (scan == AnnotScanState::Paused || scan == AnnotScanState::Failed || f->quotesPaused) {
        f->quotesPaused = false;
        if (scan == AnnotScanState::Paused || scan == AnnotScanState::Failed) {
            engine->annotScanState = AnnotScanState::Idle;
            StartLoadingAnnotationsForUi(tab);
        }
        ReloadCards(f, ListViewport::Keep);
    } else if (scan == AnnotScanState::Running || f->pendingQuotes) {
        EngineMupdfCancelLoadAllAnnotations(engine);
        StopCardRetry(f);
        f->retryCards = false;
        f->quotesPaused = true;
    }
    UpdateScanButton(f);
    f->list->Invalidate();
}

// runs the filter, keeping the selected cards and, with Keep, the scroll position
static void ApplyFilter(AnnotFilterToolbar* f, ListViewport viewport) {
    f->filterChanged = false;
    AnnotCardsList* lb = f->list;
    Vec<Annotation*> keepSel;
    Vec<int> idxs;
    lb->GetSelectedIndices(idxs);
    for (int i : idxs) {
        if (Annotation* a = VisibleAnnotAt(f, i)) {
            VecAppend(keepSel, a);
        }
    }
    int scrollY = lb->scrollY;

    UpdateDots(f);
    VecReset(f->visibleCards);
    VecReset(f->visibleAnnots);
    for (AnnotCard* card : f->cards) {
        if (len(f->filter.colors) > 0 && !AnnotListHasColor(f->filter, card->color)) {
            continue;
        }
        if (AnnotMatchesFieldsQuote(card->author, card->comment, card->quote, Type(card->annot), f->filter.match)) {
            VecAppend(f->visibleCards, card);
            VecAppend(f->visibleAnnots, card->annot);
        }
    }
    lb->SetModel(lb->model, viewport);
    Annotation* sel = SelectedAnnot(f);
    if (sel && !VecContains(keepSel, sel)) {
        VecReset(keepSel);
    }
    int caret = sel ? VecFind(f->visibleAnnots, sel) : -1;
    if (caret >= 0) {
        lb->SetCurrentSelection(caret, ListSelectionEvent::Silent);
    }
    for (Annotation* a : keepSel) {
        int i = VecFind(f->visibleAnnots, a);
        if (i >= 0 && !lb->IsSelected(i)) {
            lb->ToggleSelected(i);
        }
    }
    MeasureCards(f);
    if (viewport == ListViewport::Keep) {
        lb->ScrollTo(scrollY);
    }
    EditSetCueText(f->searchEdit, fmt(Tr("Search %d annotations").s, len(f->cards)));
    UpdateScanButton(f);
    PlaceCommentEdit(f);
    lb->Invalidate();
}

// reads the cards again if they are of another document or stale; the view
// shows them, so the editor may load to list a document's annotations
static void EnsureCardsLoaded(AnnotFilterToolbar* f) {
    WindowTab* tab = FilterTab(f);
    u64 loadId = tab ? tab->documentLoadId : 0;
    if (f->loadedTab == tab && f->loadedId == loadId) {
        if (f->stale && !f->quotesPaused) {
            ReloadCards(f, ListViewport::Keep);
        } else if (FillQuotes(f) || f->filterChanged) {
            ApplyFilter(f, ListViewport::Keep);
        }
        UpdateScanButton(f);
        return;
    }
    EndCommentEdit(f, true);
    StopCardRetry(f);
    FreeCards(f);
    f->loadedTab = tab;
    f->loadedId = loadId;
    f->quotesPaused = false;
    f->list->SetModel(f->list->model);
    StartLoadingAnnotationsForUi(tab);
    ReloadCards(f, ListViewport::Reset);
}

//--- the cards' layout

struct CardMetrics {
    int lineDy = 0;
    int padX = 0;
    int padY = 0;
    int gap = 0;
    int barDx = 0;
    int iconDx = 0;
    int lineGap = 0;
};

static CardMetrics GetCardMetrics(AnnotCardsList* lb, Gfx* gfx) {
    CardMetrics m;
    int dpi = lb->dpi;
    m.lineDy = gfx ? gfx->MeasureText(StrL("Ag"), lb->font).dy : DpiScaleByDpi(dpi, 16);
    m.padX = DpiScaleByDpi(dpi, kCardPadX);
    m.padY = DpiScaleByDpi(dpi, kCardPadY);
    m.gap = DpiScaleByDpi(dpi, kCardGap);
    m.barDx = DpiScaleByDpi(dpi, kColorBarDx);
    m.iconDx = RoundUp(DpiScaleByDpi(dpi, kCardIconDx), 4);
    m.lineGap = DpiScaleByDpi(dpi, kCardLineGap);
    return m;
}

// where a card's parts go, relative to its row's top left
struct CardLayout {
    Rect card;
    Rect header;
    Rect quote;
    Rect comment;
};

static bool CanEditComment(Annotation* annot) {
    return annot && Type(annot) != AnnotationType::Widget;
}

static bool IsEditingCard(AnnotFilterToolbar* f, AnnotCard* card) {
    if (!f->commentEdit || !card) {
        return false;
    }
    AnnotationTarget t = CaptureAnnotationTarget(card->annot);
    return t.pageNo == f->editTarget.pageNo && t.id == f->editTarget.id;
}

static TempStr QuoteTextTemp(AnnotCard* card) {
    return fmt("\xE2\x80\x9C%s\xE2\x80\x9D", card->quote);
}

// a selected card without a comment offers one
static bool ShowsCommentPlaceholder(AnnotFilterToolbar* f, AnnotCard* card, bool selected) {
    return selected && len(card->comment) == 0 && CanEditComment(card->annot) && !IsEditingCard(f, card);
}

static CardLayout LayoutCard(AnnotFilterToolbar* f, Gfx* gfx, AnnotCard* card, int dx, bool selected) {
    AnnotCardsList* lb = f->list;
    CardMetrics m = GetCardMetrics(lb, gfx);
    CardLayout l;
    int cardDx = std::max(0, dx - (2 * m.gap));
    int x = m.padX + m.barDx + m.padX;
    int textDx = std::max(1, cardDx - x - m.padX);
    int y = m.padY;
    l.header = {x, y, textDx, std::max(m.lineDy, m.iconDx)};
    y = l.header.Bottom();
    bool compact = gSettings->compactAnnotationCards && !selected && !IsEditingCard(f, card);
    if (len(card->quote) > 0) {
        int h = gfx && !compact ? gfx->MeasureWrappedHeight(QuoteTextTemp(card), lb->font, textDx) : m.lineDy;
        h = std::min(std::max(h, m.lineDy), kQuoteLines * m.lineDy);
        l.quote = {x, y + m.lineGap, textDx, h};
        y = l.quote.Bottom();
    }
    int commentDy = 0;
    if (IsEditingCard(f, card)) {
        commentDy = kEditLines * m.lineDy + 2 * m.lineGap;
    } else if (len(card->comment) > 0) {
        int h = gfx && !compact ? gfx->MeasureWrappedHeight(card->comment, lb->font, textDx) : m.lineDy;
        commentDy = std::min(std::max(h, m.lineDy), kCommentLines * m.lineDy);
    } else if (ShowsCommentPlaceholder(f, card, selected)) {
        commentDy = m.lineDy;
    }
    if (commentDy > 0) {
        l.comment = {x, y + m.lineGap, textDx, commentDy};
        y = l.comment.Bottom();
    }
    l.card = {m.gap, m.gap / 2, cardDx, y + m.padY};
    l.header.Offset(m.gap, m.gap / 2);
    l.quote.Offset(m.gap, m.gap / 2);
    l.comment.Offset(m.gap, m.gap / 2);
    return l;
}

int AnnotCardsList::ContentDx() {
    return bounds.dx - padding.left - padding.right - ScrollbarDx();
}

// one measuring Gfx for all the cards: creating one per text is slow
static void MeasureCards(AnnotFilterToolbar* f) {
    AnnotCardsList* lb = f->list;
    int dx = lb->ContentDx();
    if (dx <= 0) {
        return;
    }
    lb->measuredDx = dx;
    HDC dc = GetDC(nullptr);
    Gfx* gfx = GfxCreate(dc);
    CardMetrics m = GetCardMetrics(lb, gfx);
    Vec<int> heights;
    for (int i = 0; i < len(f->visibleCards); i++) {
        CardLayout l = LayoutCard(f, gfx, f->visibleCards[i], dx, lb->IsSelected(i));
        VecAppend(heights, l.card.dy + m.gap);
    }
    delete gfx;
    ReleaseDC(nullptr, dc);
    lb->SetRowHeights(heights);
}

//--- the list

int AnnotCardsModel::ItemsCount() {
    return len(f->visibleCards);
}

// what UI Automation reads for a card
Str AnnotCardsModel::Item(int i) {
    AnnotCard* card = VisibleCardAt(f, i);
    if (!card) {
        return {};
    }
    str::Builder s;
    s.Append(fmt("%s, %s", AnnotationReadableNameTemp(Type(card->annot)), fmt(Tr("Page %d").s, PageNo(card->annot))));
    if (len(card->quote) > 0) {
        s.Append(fmt(": %s", QuoteTextTemp(card)));
    }
    if (len(card->comment) > 0) {
        s.Append(fmt(" - %s", card->comment));
    }
    return ToStrTemp(s);
}

void AnnotCardsList::SetBounds(Rect r) {
    VirtListBox::SetBounds(r);
    if (f && ContentDx() != measuredDx) {
        MeasureCards(f);
        PlaceCommentEdit(f);
    }
}

Str AnnotCardsList::UiaItemStatus(int idx) {
    if (idx >= 0) {
        AnnotCard* card = VisibleCardAt(f, idx);
        if (!gSettings->compactAnnotationCards || !card) {
            return {};
        }
        return IsSelected(idx) || IsEditingCard(f, card) ? Tr("Expanded") : Tr("Collapsed");
    }
    if (!FilterTab(f)) {
        return {};
    }
    AnnotScanState scan = CurrentScan(f);
    if (f->quotesPaused || scan == AnnotScanState::Paused || scan == AnnotScanState::Stopping) {
        return Tr("Annotation scan incomplete");
    }
    if (scan == AnnotScanState::Failed) {
        return Tr("Could not read annotations");
    }
    if (scan == AnnotScanState::Running || f->retryCards) {
        return Tr("Loading annotations…");
    }
    if (f->pendingQuotes) {
        return Tr("Searching annotation text…");
    }
    if (ItemsCount() > 0) {
        return {};
    }
    return len(f->cards) > 0 ? Tr("No matching annotations") : Tr("No annotations");
}

void AnnotCardsList::Paint(VirtPaintCtx& ctx) {
    VirtListBox::Paint(ctx);
    if (ItemsCount() > 0) {
        return;
    }
    Str msg = UiaItemStatus(-1);
    if (len(msg) == 0) {
        return;
    }
    Rect r = ctx.content;
    r.dy = std::min(r.dy, DpiScaleByDpi(dpi, 48));
    Color bg = GetColor(kColListBg);
    ctx.gfx->DrawText(msg, r, gfxTextCenter | gfxTextVCenter | gfxTextEllipsis, font, ThemeMutedTextOn(bg));
}

void AnnotCardsList::DrawCard(DrawItemEvent* ev) {
    AnnotCard* card = VisibleCardAt(f, ev->itemIndex);
    if (!card) {
        return;
    }
    Gfx* gfx = ev->gfx;
    Rect row = ev->itemRect;
    Color bg = GetColor(kColListBg);
    gfx->FillRect(row, bg);
    CardLayout l = LayoutCard(f, gfx, card, row.dx, ev->selected);
    l.card.Offset(row.x, row.y);
    l.header.Offset(row.x, row.y);
    l.quote.Offset(row.x, row.y);
    l.comment.Offset(row.x, row.y);
    CardMetrics m = GetCardMetrics(this, gfx);
    int radius = DpiScaleByDpi(dpi, kCardRound);

    Color fill = ev->selected ? ThemeSelectionBg(bg) : bg;
    Color edge = ev->selected ? ThemeSelectionEdgeOn(bg) : ThemeCtrlEdgeOn(bg);
    gfx->FillRoundedRect(l.card, radius, fill, edge);
    Color text = ev->selected ? ThemeSelectionText(fill, ThemeWindowTextColor()) : ThemeWindowTextColor();
    Color muted = ThemeMutedTextOn(fill);

    // the annotation's color, down the card's left edge
    Rect bar = {l.card.x + m.padX, l.card.y + m.padY, m.barDx, l.card.dy - (2 * m.padY)};
    Color barCol = card->color != kColorUnset ? card->color : ThemeCtrlEdgeOn(fill);
    gfx->FillRect(bar, barCol);

    // [icon] Type ........ Page N
    Rect h = l.header;
    Pixmap* icon = GetCachedPixmapForSvg(Str(AnnotTypeIcon(Type(card->annot))), m.iconDx, m.iconDx, muted);
    if (icon) {
        gfx->DrawPixmap(icon, {h.x, h.y + ((h.dy - m.iconDx) / 2), m.iconDx, m.iconDx});
    }
    TempStr page = fmt(Tr("Page %d").s, PageNo(card->annot));
    int pageDx = gfx->MeasureText(page, font).dx;
    Rect rcPage = {h.Right() - pageDx, h.y, pageDx, h.dy};
    gfx->DrawText(page, rcPage, gfxTextRight | gfxTextVCenter, font, muted);
    int nameX = h.x + m.iconDx + m.lineGap;
    Rect rcName = {nameX, h.y, std::max(0, rcPage.x - m.lineGap - nameX), h.dy};
    gfx->DrawText(AnnotationReadableNameTemp(Type(card->annot)), rcName, gfxTextEllipsis | gfxTextVCenter, font, muted);

    if (!l.quote.IsEmpty()) {
        gfx->DrawText(QuoteTextTemp(card), l.quote, gfxTextWrap | gfxTextEllipsis, font, text);
    }
    if (l.comment.IsEmpty() || IsEditingCard(f, card)) {
        return;
    }
    if (len(card->comment) > 0) {
        gfx->DrawText(card->comment, l.comment, gfxTextWrap | gfxTextEllipsis, font, muted);
        return;
    }
    gfx->DrawText(Tr("Add comment"), l.comment, gfxTextEllipsis, font, muted);
}

// a card's comment rectangle in the list's window coords
static Rect CommentRectInWindow(AnnotFilterToolbar* f, int idx) {
    AnnotCardsList* lb = f->list;
    AnnotCard* card = VisibleCardAt(f, idx);
    Rect row = lb->ItemRect(idx);
    if (!card || row.IsEmpty()) {
        return {};
    }
    HDC dc = GetDC(nullptr);
    Gfx* gfx = GfxCreate(dc);
    CardLayout l = LayoutCard(f, gfx, card, row.dx, lb->IsSelected(idx));
    delete gfx;
    ReleaseDC(nullptr, dc);
    l.comment.Offset(row.x, row.y);
    return l.comment;
}

static void SelectCard(AnnotFilterToolbar* f, int idx) {
    WindowTab* tab = FilterTab(f);
    Annotation* annot = VisibleAnnotAt(f, idx);
    if (!tab || !annot) {
        return;
    }
    if (annot == tab->selectedAnnotation) {
        // clicked again: go to it, it may have scrolled away
        tab->didScrollToSelectedAnnotation = false;
        ScheduleShowSelectedAnnotationView(tab);
        return;
    }
    SetSelectedAnnotation(tab, annot);
}

// a click on a card selects it and goes to it; one on its comment edits it
void AnnotCardsList::OnCardsMouseDown(VirtMouseEvent* ev) {
    int idx = ev->button == 0 ? ItemFromPoint(ev->pt) : -1;
    bool plain = !ev->isCtrl && !ev->isShift;
    Rect comment = idx >= 0 && plain ? CommentRectInWindow(f, idx) : Rect{};
    bool onComment = !comment.IsEmpty() && comment.Contains(ev->ptWindow);
    OnMouseDown(ev);
    if (idx < 0 || !plain) {
        return;
    }
    SelectCard(f, idx);
    AnnotCard* card = VisibleCardAt(f, idx);
    if (onComment && card && CanEditComment(card->annot)) {
        StartCommentEdit(f, idx);
    }
}

void AnnotCardsList::OnCardsWheel(VirtMouseEvent* ev) {
    OnMouseWheel(ev);
    PlaceCommentEdit(f);
}

void AnnotCardsList::OnCardsKeyDown(VirtKeyEvent* ev) {
    int idx = GetCurrentSelection();
    switch (ev->vkey) {
        case VK_RETURN:
            SelectCard(f, idx);
            ev->didHandle = true;
            return;
        case VK_F2:
            if (AnnotCard* card = VisibleCardAt(f, idx); card && CanEditComment(card->annot)) {
                StartCommentEdit(f, idx);
            }
            ev->didHandle = true;
            return;
        case VK_DELETE:
            DeleteSelectedCards(f);
            ev->didHandle = true;
            return;
    }
    OnKeyDown(ev);
}

void AnnotCardsList::OnCardsMenu(VirtMouseEvent* ev) {
    ev->didHandle = true;
    ShowCardMenu(f, ItemFromPoint(ev->pt), HwndClientToScreen(root->hwnd, ev->ptWindow));
}

// the arrows move the selection on the page too
static void OnCardsSelectionChanged(AnnotFilterToolbar* f) {
    AnnotCardsList* lb = f->list;
    // a selected card offers a comment: its height changes
    MeasureCards(f);
    if (lb->SelectedCount() > 1) {
        return;
    }
    WindowTab* tab = FilterTab(f);
    Annotation* annot = VisibleAnnotAt(f, lb->GetCurrentSelection());
    if (tab && annot && annot != tab->selectedAnnotation) {
        SetSelectedAnnotation(tab, annot);
    }
}

//--- the color dots

AnnotColorDots::AnnotColorDots() {
    cursor = CursorId::Hand;
    onMouseDown = MkMethod1<AnnotColorDots, VirtMouseEvent*, &AnnotColorDots::OnDotsMouseDown>(this);
    onMouseMove = MkMethod1<AnnotColorDots, VirtMouseEvent*, &AnnotColorDots::OnDotsMouseMove>(this);
    onMouseLeave = MkMethod0<AnnotColorDots, &AnnotColorDots::OnDotsLeave>(this);
    onGetTooltip = MkMethod1<AnnotColorDots, VirtTooltipEvent*, &AnnotColorDots::OnDotsTooltip>(this);
}

Size AnnotColorDots::GetIdealSize() {
    int dpi = f ? f->dpi : 96;
    int d = DpiScaleByDpi(dpi, kDotDx) + (2 * DpiScaleByDpi(dpi, 2));
    return {std::max(1, len(colors)) * (d + DpiScaleByDpi(dpi, kDotGap)), d};
}

// relative to the control
Rect AnnotColorDots::DotRect(int i) {
    int dpi = f ? f->dpi : 96;
    int ring = DpiScaleByDpi(dpi, kDotDx) + (2 * DpiScaleByDpi(dpi, 2));
    int step = ring + DpiScaleByDpi(dpi, kDotGap);
    return {i * step, 0, ring, ring};
}

int AnnotColorDots::DotAt(Point local) {
    for (int i = 0; i < len(colors); i++) {
        if (DotRect(i).Contains(local)) {
            return i;
        }
    }
    return -1;
}

// a picked color is ringed; the others show their ring on hover
void AnnotColorDots::Paint(VirtPaintCtx& ctx) {
    Color bg = ThemePanelColor();
    int t = DpiScaleByDpi(f ? f->dpi : 96, 1);
    for (int i = 0; i < len(colors); i++) {
        Rect ring = DotRect(i);
        ring.Offset(ctx.bounds.x, ctx.bounds.y);
        bool picked = AnnotListHasColor(f->filter, colors[i]);
        if (picked || i == hover) {
            ctx.gfx->FillEllipse(ring, picked ? ThemeStateAccentColor() : ThemeMutedTextOn(bg));
            Rect hole = ring;
            hole.Inflate(-t, -t);
            ctx.gfx->FillEllipse(hole, bg);
        }
        Rect dot = ring;
        dot.Inflate(-2 * t, -2 * t);
        ctx.gfx->FillEllipse(dot, ThemeCtrlEdgeOn(bg));
        dot.Inflate(-t, -t);
        ctx.gfx->FillEllipse(dot, colors[i]);
    }
}

void AnnotColorDots::OnDotsMouseDown(VirtMouseEvent* ev) {
    int i = DotAt(ev->pt);
    ev->didHandle = true;
    if (i < 0) {
        return;
    }
    ToggleAnnotListColor(f->filter, colors[i]);
    ApplyFilter(f, ListViewport::Reset);
    Invalidate();
}

void AnnotColorDots::OnDotsMouseMove(VirtMouseEvent* ev) {
    int i = DotAt(ev->pt);
    if (i != hover) {
        hover = i;
        Invalidate();
    }
}

void AnnotColorDots::OnDotsLeave() {
    hover = -1;
    Invalidate();
}

void AnnotColorDots::OnDotsTooltip(VirtTooltipEvent* ev) {
    int i = DotAt(ev->ptLocal);
    if (i >= 0) {
        ev->tip = fmt(Tr("Show %s annotations").s, AnnotColorNameTemp(colors[i]));
    }
}

//--- editing a comment in place

static void PostedAcceptComment(MainWindow* win) {
    AnnotFilterToolbar* f = IsMainWindowValid(win) ? win->annotFilterToolbar : nullptr;
    if (f && f->commentEdit && f->editClosing) {
        EndCommentEdit(f, f->editAccept);
    }
}

static void QueueEndCommentEdit(AnnotFilterToolbar* f, bool accept) {
    if (!f->commentEdit || f->editClosing) {
        return;
    }
    f->editClosing = true;
    f->editAccept = accept;
    PostForWindow(f->win, PostedAcceptComment, "EndAnnotCommentEdit");
}

// Enter commits, Shift+Enter starts a new line, Esc reverts
static void OnCommentEditWndProc(AnnotFilterToolbar* f, ControlBase::WndProcEvent* ev) {
    if (ev->msg == WM_KEYDOWN && (ev->wparam == VK_ESCAPE || (ev->wparam == VK_RETURN && !IsShiftPressed())) &&
        !HwndImeComposing(f->commentEdit->hwnd)) {
        QueueEndCommentEdit(f, ev->wparam == VK_RETURN);
        ev->didHandle = true;
        ev->result = 0;
        return;
    }
    // the WM_CHAR of those keys would add a line or ding
    bool enterChar = ev->wparam == '\r' && !IsShiftPressed();
    if (ev->msg == WM_CHAR && (ev->wparam == VK_ESCAPE || enterChar || ev->wparam == '\n')) {
        ev->didHandle = true;
        ev->result = 0;
        return;
    }
    if (f->commentEdit) {
        f->commentEdit->WndProc(ev);
    }
}

// a click elsewhere is done, as Enter
static void OnCommentEditKillFocus(AnnotFilterToolbar* f) {
    QueueEndCommentEdit(f, true);
}

static int EditingRow(AnnotFilterToolbar* f) {
    for (int i = 0; i < len(f->visibleCards); i++) {
        if (IsEditingCard(f, f->visibleCards[i])) {
            return i;
        }
    }
    return -1;
}

// the edit box over its card's comment; a card scrolled away ends the edit
static void PlaceCommentEdit(AnnotFilterToolbar* f) {
    if (!f->commentEdit || f->editClosing) {
        return;
    }
    int idx = EditingRow(f);
    Rect r = idx >= 0 ? CommentRectInWindow(f, idx) : Rect{};
    Rect view = f->list->BoundsInWindow();
    if (r.IsEmpty() || !view.Contains(Point{r.x, r.y}) || !view.Contains(Point{r.x, r.Bottom() - 1})) {
        QueueEndCommentEdit(f, true);
        return;
    }
    f->commentEdit->SetBounds(r);
}

static void StartCommentEdit(AnnotFilterToolbar* f, int idx) {
    AnnotCard* card = VisibleCardAt(f, idx);
    SidebarPanel* panel = f->win->sidebarPanel;
    if (!card || !panel || IsEditingCard(f, card)) {
        return;
    }
    EndCommentEdit(f, true);
    Edit::CreateArgs args;
    args.parent = panel->hwnd;
    args.isMultiLine = true;
    args.noScrollBars = true;
    args.ctrlSurface = CtrlSurface::Chrome;
    args.font = GetAppFont();
    args.isRtl = IsUIRtl();
    auto* edit = new Edit();
    if (!edit->Create(args)) {
        delete edit;
        return;
    }
    f->commentEdit = edit;
    HwndSetUiaName(edit->hwnd, Tr("Comment"));
    f->editTarget = CaptureAnnotationTarget(card->annot);
    f->editClosing = false;
    ApplyCtrlColors(edit);
    TempStr s = str::DupTemp(card->comment);
    str::NormalizeNewlinesToLFInPlace(s);
    edit->SetText(str::LFToCRLFTemp(s));
    edit->onWndProc = MkFunc1(OnCommentEditWndProc, f);
    edit->onKillFocus = MkFunc0(OnCommentEditKillFocus, f);
    MeasureCards(f);
    f->list->EnsureVisible(idx);
    PlaceCommentEdit(f);
    ShowWindow(edit->hwnd, SW_SHOW);
    edit->SetFocus();
    EditSetCursorPosAtEnd(edit);
    f->list->Invalidate();
}

// Writes the comment as one annotation change, which Undo takes back
static void EndCommentEdit(AnnotFilterToolbar* f, bool accept) {
    Edit* edit = f->commentEdit;
    if (!edit) {
        return;
    }
    TempStr text = edit->GetTextTemp();
    str::NormalizeNewlinesToLFInPlace(text);
    bool hadFocus = GetFocus() == edit->hwnd;
    AnnotationTarget target = f->editTarget;
    // cleared first: destroying the box sends its kill focus back here
    f->commentEdit = nullptr;
    f->editClosing = false;
    delete edit;
    WindowTab* tab = FilterTab(f);
    if (hadFocus) {
        FocusSidebarPanel(f->win->sidebarPanel);
    }
    Annotation* annot = accept ? ResolveAnnotationTarget(TabEngine(tab), target) : nullptr;
    if (annot && !str::Eq(text, Contents(annot)) && SetContents(annot, text)) {
        AnnotChanged(tab);
        return;
    }
    MeasureCards(f);
    f->list->Invalidate();
}

//--- the context menu

static void DeleteAnnots(AnnotFilterToolbar* f, WindowTab* tab, const Vec<Annotation*>& toDelete) {
    if (len(toDelete) == 0) {
        return;
    }
    Annotation* keepSelected = tab->selectedAnnotation;
    if (VecContains(toDelete, keepSelected)) {
        keepSelected = nullptr;
    }
    for (Annotation* annot : toDelete) {
        DetachAnnotationFromUI(annot);
        DeleteAnnotation(annot);
    }
    RefreshAnnotationLists(tab);
    SetSelectedAnnotation(tab, keepSelected);
    if (IsMainWindowValidAndNotClosing(f->win)) {
        MainWindowRerender(f->win);
        ToolbarUpdateStateForWindow(f->win, true);
    }
}

// the selected cards, or the one at idx if it isn't among them
static void CollectMenuTargets(AnnotFilterToolbar* f, int idx, Vec<AnnotationTarget>& out) {
    AnnotCardsList* lb = f->list;
    if (!lb->IsSelected(idx)) {
        VecAppend(out, CaptureAnnotationTarget(VisibleAnnotAt(f, idx)));
        return;
    }
    Vec<int> idxs;
    lb->GetSelectedIndices(idxs);
    for (int i : idxs) {
        if (Annotation* a = VisibleAnnotAt(f, i)) {
            VecAppend(out, CaptureAnnotationTarget(a));
        }
    }
}

static void DeleteSelectedCards(AnnotFilterToolbar* f) {
    WindowTab* tab = FilterTab(f);
    int idx = f->list->GetCurrentSelection();
    if (!tab || idx < 0) {
        return;
    }
    Vec<AnnotationTarget> targets;
    CollectMenuTargets(f, idx, targets);
    Vec<Annotation*> toDelete;
    for (AnnotationTarget target : targets) {
        if (Annotation* a = ResolveAnnotationTarget(TabEngine(tab), target)) {
            VecAppend(toDelete, a);
        }
    }
    DeleteAnnots(f, tab, toDelete);
}

static void CopyAnnotationsMarkdown(AnnotFilterToolbar* f, WindowTab* tab, const Vec<AnnotationTarget>& targets) {
    EngineBase* engine = TabEngine(tab);
    bool copyQuote = engine && (gDisableDocumentRestrictions || engine->allowsCopyingText);
    Str path = CanAccessDisk() && file::Exists(tab->filePath) ? tab->filePath : Str{};
    str::Builder text;
    for (AnnotationTarget target : targets) {
        Annotation* annot = ResolveAnnotationTarget(engine, target);
        if (!annot) {
            continue;
        }
        if (len(text) > 0) text.Append(StrL("\n\n"));
        int page = PageNo(annot);
        TempStr label = fmt(Tr("Page %d").s, page);
        TempStr link = PdfPageLinkTemp(path, page);
        text.Append(link ? fmt("[%s](<%s>)", label, link) : label);
        if (copyQuote) {
            for (AnnotCard* card : f->cards) {
                if (card->annot != annot) continue;
                bool pending = false;
                Str quote = card->quotePending ? MarkedTextTemp(engine, card, pending) : card->quote;
                if (pending) {
                    ShowPlainWarningNotification(f->win, Tr("Marked text is still being extracted."),
                                                 kNotifDefaultTimeOut);
                    return;
                }
                if (len(quote) > 0) text.Append(fmt("\n\n> %s", quote));
                break;
            }
        }
        Str comment = Contents(annot);
        if (len(comment) > 0) text.Append(fmt("\n\n%s", comment));
    }
    if (len(text) > 0) CopyTextToClipboard(ToStrTemp(text));
}

// the list's actions on the clicked card, or on the selected cards
static void ShowCardMenu(AnnotFilterToolbar* f, int idx, Point screen) {
    MainWindow* win = f->win;
    WindowTab* tab = FilterTab(f);
    AnnotCard* card = VisibleCardAt(f, idx);
    DisplayModel* dm = tab ? tab->AsFixed() : nullptr;
    if (!card || !dm) {
        return;
    }
    Annotation* annot = card->annot;
    AnnotationTarget picked = CaptureAnnotationTarget(annot);
    Vec<AnnotationTarget> targets;
    CollectMenuTargets(f, idx, targets);
    Str quote = str::Dup(card->quote);
    defer {
        str::Free(quote);
    };

    Vec<AnnotListMenuItem> items;
    AnnotListMenuItems(win, annot, len(targets), items);
    HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING, kMenuGoToPage, CWStrTemp(Tr("Go to Annotation Page")));
    if (len(quote) > 0) {
        AppendMenuW(menu, MF_STRING, kMenuCopyQuote, CWStrTemp(Tr("Copy Marked Text")));
    }
    if (HasPermission(Perm::CopySelection) && len(targets) > 0) {
        AppendMenuW(menu, MF_STRING, kMenuCopyMarkdown, CWStrTemp(Tr("Copy as Markdown")));
    }
#if defined(SOLOKPDF_PDFIUM)
    Str location;
    defer {
        str::Free(location);
    };
    if (CanAccessDisk() && HasPermission(Perm::CopySelection) && file::Exists(tab->filePath)) {
        location = str::Dup(ReaderLinkTemp(tab->filePath, PageNo(annot), GetBounds(annot)));
        if (location) {
            AppendMenuW(menu, MF_STRING, kMenuCopyLocation, CWStrTemp(Tr("Copy Annotation Location Link")));
        }
    }
    if ((len(quote) > 0 || len(card->comment) > 0) && CanAddChatQuote(tab)) {
        AppendMenuW(menu, MF_STRING, kMenuChatQuote, CWStrTemp(Tr("Add Quote to AI Chat")));
        AppendMenuW(menu, MF_STRING, kMenuChatExcerpt, CWStrTemp(Tr("Attach Annotation to AI Chat")));
    }
#endif
    for (const AnnotListMenuItem& it : items) {
        UINT flags = MF_STRING | (it.disabled ? MF_GRAYED : 0);
        AppendMenuW(menu, flags, (UINT)it.id, ToWStrTemp(it.title).s);
    }
    HWND frame = win->hwndFrame;
    int cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, screen.x, screen.y, 0, frame, nullptr);
    DestroyMenu(menu);
    // the popup may have outlived the document or the view
    if (cmd == 0 || !IsMainWindowValidAndNotClosing(win) || win->annotFilterToolbar != f || win->CurrentTab() != tab ||
        win->AsFixed() != dm || !IsViewShown(f)) {
        return;
    }
    EngineBase* engine = dm->GetEngine();
    if (cmd == kMenuCopyMarkdown) {
        CopyAnnotationsMarkdown(f, tab, targets);
        return;
    }
    annot = ResolveAnnotationTarget(engine, picked);
    if (!annot) {
        return;
    }
    if (cmd == kMenuGoToPage) {
        int page = PageNo(annot);
        if (dm->ValidPageNo(page)) {
            dm->GoToPage(page, true);
        }
        return;
    }
    if (cmd == kMenuCopyQuote) {
        CopyTextToClipboard(quote);
        return;
    }
#if defined(SOLOKPDF_PDFIUM)
    if (cmd == kMenuCopyLocation) {
        CopyTextToClipboard(location);
        return;
    }
    if (cmd == kMenuChatQuote || cmd == kMenuChatExcerpt) {
        Str comment = Contents(annot);
        Str text = len(quote) == 0 ? comment : len(comment) == 0 ? quote : fmt("%s\n\n%s", quote, comment);
        int page = PageNo(annot);
        if (cmd == kMenuChatQuote)
            AddChatQuote(tab, page, page, text);
        else
            AttachChatQuote(tab, page, GetBounds(annot), text);
        return;
    }
#endif
    switch ((AnnotListMenu)cmd) {
        case AnnotListMenu::CopyComment:
            CopyTextToClipboard(Contents(annot));
            break;
        case AnnotListMenu::Edit: {
            SetSelectedAnnotation(tab, annot);
            int row = VecFind(f->visibleAnnots, annot);
            if (row >= 0) {
                StartCommentEdit(f, row);
            }
            break;
        }
        case AnnotListMenu::Delete: {
            Vec<Annotation*> toDelete;
            for (AnnotationTarget target : targets) {
                Annotation* a = ResolveAnnotationTarget(engine, target);
                if (!a) {
                    return;
                }
                VecAppend(toDelete, a);
            }
            DeleteAnnots(f, tab, toDelete);
            break;
        }
    }
}

// Shift+F10 / the menu key: the selected card's menu
void ShowSelectedAnnotsMenu(MainWindow* win) {
    AnnotFilterToolbar* f = win->annotFilterToolbar;
    if (!f || !f->list->root) {
        return;
    }
    int idx = f->list->GetCurrentSelection();
    if (idx >= 0) {
        f->list->EnsureVisible(idx);
        ShowCardMenu(f, idx, SidebarListMenuPos(f->list, idx));
    }
}

//--- the search box

static void OnSearchTextChanged(AnnotFilterToolbar* f) {
    SetAnnotListText(f->filter, f->searchEdit->GetTextTemp());
    if (!f->list->IsVisible()) {
        f->filterChanged = true;
        return;
    }
    ApplyFilter(f, ListViewport::Reset);
}

static bool ClearSearch(AnnotFilterToolbar* f) {
    bool colors = len(f->filter.colors) > 0;
    VecReset(f->filter.colors);
    if (len(f->searchEdit->GetTextTemp()) > 0) {
        f->searchEdit->SetText(StrL(""));
        return true;
    }
    if (colors) {
        OnSearchTextChanged(f);
    }
    return colors;
}

static void PlaceSearch(AnnotFilterToolbar* f) {
    bool show = f->list->IsVisible() && AnnotsSearchShown(f->win);
    ShowWindow(f->searchEdit->hwnd, show ? SW_SHOW : SW_HIDE);
    f->searchEdit->SetIsVisible(show);
    UpdateDotsVisibility(f);
}

static void SetSearchRow(AnnotFilterToolbar* f, Visibility visibility) {
    if (f->searchRow->GetVisibility() == visibility) {
        return;
    }
    if (visibility == Visibility::Collapse) {
        ClearSearch(f);
    }
    f->searchRow->SetVisibility(visibility);
    PlaceSearch(f);
    UpdateSidebarPanelsIcons(f->win);
    RelayoutSidebarPanel(f->win->sidebarPanel);
}

static void OnScanClick(AnnotFilterToolbar* f, VirtMouseEvent*) {
    ToggleScan(f);
}

// Down moves into the cards. Esc clears both filters, then closes the search.
static LRESULT CALLBACK WndProcAnnotSearch(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR data) {
    auto* f = (AnnotFilterToolbar*)data;
    if (msg == WM_KEYDOWN && (wp == VK_DOWN || wp == VK_ESCAPE || wp == VK_RETURN) && HwndImeComposing(hwnd)) {
        return DefSubclassProc(hwnd, msg, wp, lp);
    }
    if (msg == WM_KEYDOWN && wp == VK_DOWN) {
        AnnotCardsList* lb = f->list;
        if (lb->ItemsCount() > 0) {
            if (lb->GetCurrentSelection() < 0) {
                lb->SetCurrentSelection(0);
                OnCardsSelectionChanged(f);
            }
            FocusSidebarPanel(f->win->sidebarPanel);
        }
        return 0;
    }
    if (msg == WM_KEYDOWN && wp == VK_ESCAPE) {
        if (!ClearSearch(f)) {
            HwndMoveFocus(hwnd, f->win->hwndCanvas);
            SetSearchRow(f, Visibility::Collapse);
        }
        return 0;
    }
    if (msg == WM_KEYDOWN && wp == VK_RETURN) {
        SelectCard(f, f->list->GetCurrentSelection() >= 0 ? f->list->GetCurrentSelection() : 0);
        return 0;
    }
    if (msg == WM_CHAR && (wp == VK_ESCAPE || wp == VK_RETURN || wp == '\n')) {
        return 0;
    }
    return DefSubclassProc(hwnd, msg, wp, lp);
}

//--- the view's lifetime

void CreateAnnotsView(MainWindow* win) {
    auto* f = new AnnotFilterToolbar();
    f->win = win;
    win->annotFilterToolbar = f;
    HWND parent = win->sidebarPanel->hwnd;
    f->dpi = DpiGetForHwnd(parent);

    auto* edit = new Edit();
    Edit::CreateArgs eargs;
    eargs.parent = parent;
    eargs.ctrlSurface = CtrlSurface::Chrome;
    eargs.cueText = Tr("Search annotations");
    eargs.font = GetAppFont();
    edit->Create(eargs);
    edit->onTextChanged = MkFunc0(OnSearchTextChanged, f);
    SetWindowSubclass(edit->hwnd, WndProcAnnotSearch, NextSubclassId(), (DWORD_PTR)f);
    f->searchEdit = edit;

    f->dots = new AnnotColorDots();
    f->dots->f = f;
    f->dots->SetIsVisible(false);

    auto* model = new AnnotCardsModel();
    model->f = f;
    auto* lb = new AnnotCardsList();
    lb->f = f;
    lb->multiSelect = true;
    lb->wholeRows = false;
    lb->SetUiaName(Tr("Annotations"));
    lb->SetModel(model);
    lb->onDrawItem = MkMethod1<AnnotCardsList, VirtListBox::DrawItemEvent*, &AnnotCardsList::DrawCard>(lb);
    lb->onMouseDown = MkMethod1<AnnotCardsList, VirtMouseEvent*, &AnnotCardsList::OnCardsMouseDown>(lb);
    lb->onMouseWheel = MkMethod1<AnnotCardsList, VirtMouseEvent*, &AnnotCardsList::OnCardsWheel>(lb);
    lb->onKeyDown = MkMethod1<AnnotCardsList, VirtKeyEvent*, &AnnotCardsList::OnCardsKeyDown>(lb);
    lb->onContextMenu = MkMethod1<AnnotCardsList, VirtMouseEvent*, &AnnotCardsList::OnCardsMenu>(lb);
    lb->onSelectionChanged = MkFunc0(OnCardsSelectionChanged, f);
    lb->SetIsVisible(false);
    f->list = lb;

    auto* vbox = new VBox();
    vbox->alignMain = MainAxisAlign::MainStart;
    vbox->alignCross = CrossAxisAlign::Stretch;
    f->searchRow = PadSidebarItem(edit, parent);
    f->searchRow->SetVisibility(Visibility::Collapse);
    vbox->AddChild(f->searchRow);
    f->dotsRow = PadSidebarItem(f->dots, parent);
    f->dotsRow->SetVisibility(Visibility::Collapse);
    vbox->AddChild(f->dotsRow);
    f->scanButton = new VirtButton({}, lb->font);
    f->scanButton->ctrlSurface = CtrlSurface::Chrome;
    f->scanButton->onClick = MkFunc1(OnScanClick, f);
    f->scanButton->SetIsVisible(false);
    f->scanRow = PadSidebarItem(f->scanButton, parent);
    f->scanRow->SetVisibility(Visibility::Collapse);
    vbox->AddChild(f->scanRow);
    vbox->AddChild(lb, 1);
    f->layout = vbox;
    AnnotsViewColorsAndDpi(win, f->dpi);
}

ILayout* AnnotsViewLayout(MainWindow* win) {
    AnnotFilterToolbar* f = win->annotFilterToolbar;
    return f ? f->layout : nullptr;
}

VirtCtrl* AnnotsListView(MainWindow* win) {
    AnnotFilterToolbar* f = win->annotFilterToolbar;
    return f ? f->list : nullptr;
}

// PDFs: every one can take annotations, even with none yet
bool AnnotsViewAvailable(WindowTab* tab) {
    return tab && tab->IsDocLoaded() && EngineSupportsAnnotations(TabEngine(tab));
}

void AnnotsViewColorsAndDpi(MainWindow* win, int dpi) {
    AnnotFilterToolbar* f = win->annotFilterToolbar;
    if (!f) {
        return;
    }
    f->dpi = dpi;
    AnnotCardsList* lb = f->list;
    lb->font = GetAppFontForDpi(dpi);
    f->scanButton->font = lb->font;
    lb->dpi = dpi;
    lb->SetColor(kColListText, ThemeWindowTextColor());
    lb->SetColor(kColListBg, ThemePanelColor());
    f->searchEdit->SetFont(lb->font);
    ApplyCtrlColors(f->searchEdit);
    f->searchEdit->SetCueColor(ThemeWindowTextDisabledColor());
    if (f->commentEdit) {
        f->commentEdit->SetFont(lb->font);
        ApplyCtrlColors(f->commentEdit);
    }
    MeasureCards(f);
    PlaceCommentEdit(f);
    lb->Invalidate();
    f->dots->Invalidate();
}

// shown: the cards follow the current tab; hidden: they wait
void UpdateAnnotsView(MainWindow* win, bool shown) {
    AnnotFilterToolbar* f = win->annotFilterToolbar;
    if (!f) {
        return;
    }
    f->list->SetIsVisible(shown);
    // A dock can temporarily cover the view without ending the search.
    if (!shown && AnnotsSearchShown(win) && win->sidebarPanel->view != SidebarView::Annotations) {
        f->searchRow->SetVisibility(Visibility::Collapse);
        ClearSearch(f);
    }
    PlaceSearch(f);
    if (!shown) {
        EndCommentEdit(f, true);
        StopCardRetry(f);
        f->scanButton->SetIsVisible(false);
        f->scanRow->SetVisibility(Visibility::Collapse);
        return;
    }
    EnsureCardsLoaded(f);
}

// CmdFindAnnotation: the view with its search focused; again, the view goes
void FindAnnotationInSidebar(MainWindow* win) {
    AnnotFilterToolbar* f = win->annotFilterToolbar;
    if (!f) {
        return;
    }
    if (IsViewShown(f) && f->searchEdit->IsFocused()) {
        HideSidebarView(win, SidebarView::Annotations);
        HwndSetFocus(win->hwndCanvas);
        return;
    }
    ShowAnnotFilterWindow(win);
}

static void FocusAnnotSearch(MainWindow* win) {
    AnnotFilterToolbar* f = win->annotFilterToolbar;
    if (f && IsViewShown(f)) {
        SetSearchRow(f, Visibility::Visible);
        EditSetFocus(f->searchEdit);
        EditSelectAll(f->searchEdit);
    }
}

void ToggleAnnotsSearch(MainWindow* win) {
    if (!AnnotsSearchShown(win)) {
        FocusAnnotSearch(win);
        return;
    }
    SetSearchRow(win->annotFilterToolbar, Visibility::Collapse);
    FocusSidebarPanel(win->sidebarPanel);
}

// posted after the sidebar shows the view: another app or window that took the focus keeps it
static void PostedFocusAnnotSearch(MainWindow* win) {
    AnnotFilterToolbar* f = win->annotFilterToolbar;
    if (!f || !IsViewShown(f)) {
        return;
    }
    SetSearchRow(f, Visibility::Visible);
    HWND edit = f->searchEdit->hwnd;
    if (HwndMoveFocus(win->hwndFrame, edit) || HwndMoveFocus(nullptr, edit)) {
        EditSelectAll(f->searchEdit);
    }
}

// the sidebar shows the view at its next update
void ShowAnnotFilterWindow(MainWindow* win) {
    if (IsSidebarViewShown(win, SidebarView::Annotations)) {
        FocusAnnotSearch(win);
        return;
    }
    ShowSidebarView(win, SidebarView::Annotations);
    PostForWindow(win, PostedFocusAnnotSearch, "FocusAnnotSearch");
}

void HideAnnotFilterWindow(MainWindow* win) {
    HideSidebarView(win, SidebarView::Annotations);
}

bool IsFloatingAnnotListVisible(MainWindow* win) {
    return IsSidebarViewShown(win, SidebarView::Annotations);
}

// the selection on the page, a changed comment or color, a theme
struct CardChanges {
    AnnotFilterToolbar* view;
    bool changed = false;
};

static void ReadCardChanges(CardChanges* changes, Vec<Annotation*>*) {
    for (AnnotCard* card : changes->view->cards) {
        if (!AnnotationIsLive(card->annot)) {
            continue;
        }
        Str comment = Contents(card->annot);
        Color color = AnnotListColor(card->annot);
        if (!str::Eq(comment, card->comment) || color != card->color) {
            str::ReplaceWithCopy(&card->comment, comment);
            card->color = color;
            changes->changed = true;
        }
    }
}

void UpdateAnnotFilterToolbar(MainWindow* win) {
    AnnotFilterToolbar* f = win ? win->annotFilterToolbar : nullptr;
    if (!f || !IsViewShown(f) || win->isBeingClosed) {
        return;
    }
    WindowTab* tab = FilterTab(f);
    if (tab != f->loadedTab || (tab && tab->documentLoadId != f->loadedId)) {
        EnsureCardsLoaded(f);
        return;
    }
    CardChanges changes{f};
    if (len(f->cards) > 0 && !EngineMupdfVisitAnnots(TabEngine(tab), MkFunc1(ReadCardChanges, &changes)) &&
        !f->quotesPaused) {
        f->retryCards = true;
        ScheduleCardRetry(f);
    }
    AnnotCardsList* lb = f->list;
    Annotation* sel = SelectedAnnot(f);
    int idx = sel ? VecFind(f->visibleAnnots, sel) : -1;
    bool caretMoved = idx >= 0 && lb->GetCurrentSelection() != idx;
    // a move or a resize changes neither: it repaints only
    if (!changes.changed && !caretMoved) {
        lb->Invalidate();
        return;
    }
    ApplyFilter(f, ListViewport::Keep);
    if (caretMoved) {
        lb->EnsureVisible(idx);
    }
}

// The cards hold the engine's Annotation*, which the caller is about to free:
// drop them now and read the current tab's once the close is done.
void ClearAnnotFilterAnnotations(MainWindow* win) {
    AnnotFilterToolbar* f = win ? win->annotFilterToolbar : nullptr;
    if (!f) {
        return;
    }
    EndCommentEdit(f, false);
    StopCardRetry(f);
    FreeCards(f);
    f->loadedTab = nullptr;
    f->stale = true;
    f->retryCards = false;
    f->quotesPaused = false;
    f->list->SetModel(f->list->model);
    f->list->Invalidate();
    PostForWindow(win, PostedRefreshAnnots, "RefreshAnnotFilterAnnots");
}

// annotations added, deleted, loaded or taken back
void RefreshAnnotFilterAnnotations(MainWindow* win) {
    AnnotFilterToolbar* f = win ? win->annotFilterToolbar : nullptr;
    if (!f) {
        return;
    }
    if (!IsViewShown(f)) {
        f->stale = true;
        return;
    }
    WindowTab* tab = FilterTab(f);
    if (tab != f->loadedTab || (tab && tab->documentLoadId != f->loadedId)) {
        EnsureCardsLoaded(f);
        return;
    }
    if (f->quotesPaused) {
        UpdateScanButton(f);
        f->list->Invalidate();
        return;
    }
    // an edit in progress keeps its card: it is found by editTarget
    ReloadCards(f, ListViewport::Keep);
}

void DeleteAnnotFilterToolbar(MainWindow* win) {
    AnnotFilterToolbar* f = win ? win->annotFilterToolbar : nullptr;
    if (!f) {
        return;
    }
    if (f->commentEdit) {
        Edit* edit = f->commentEdit;
        f->commentEdit = nullptr;
        delete edit;
    }
    StopCardRetry(f);
    FreeCards(f);
    // the layout owns the search box, the dots and the list, which owns the model
    delete f->layout;
    win->annotFilterToolbar = nullptr;
    delete f;
}

void ApplyAnnotFilterText(MainWindow* win, Str text) {
    AnnotFilterToolbar* f = win ? win->annotFilterToolbar : nullptr;
    if (f) {
        f->searchEdit->SetText(text);
    }
}

void PaintAnnotFilterWindow(MainWindow* win) {
    AnnotFilterToolbar* f = win ? win->annotFilterToolbar : nullptr;
    if (f && win->sidebarPanel) {
        f->list->Invalidate();
        UpdateWindow(win->sidebarPanel->hwnd);
    }
}

void ToggleAnnotFilterNote(MainWindow*) {}

//--- for tests

static Rect PanelRect(VirtCtrl* c, Rect local) {
    Rect b = c->BoundsInWindow();
    local.Offset(b.x, b.y);
    return local;
}

// TestAnnotFilter: "click <i>", "comment <i>" (starts the edit), "color <i>"
void AnnotFilterTestAction(MainWindow* win, Str action, int arg, int) {
    AnnotFilterToolbar* f = win ? win->annotFilterToolbar : nullptr;
    if (!f) {
        return;
    }
    if (str::EqI(action, StrL("click"))) {
        f->list->SetCurrentSelection(arg);
        SelectCard(f, arg);
    } else if (str::EqI(action, StrL("comment"))) {
        SelectCard(f, arg);
        StartCommentEdit(f, arg);
    } else if (str::EqI(action, StrL("color")) && arg >= 0 && arg < len(f->dots->colors)) {
        ToggleAnnotListColor(f->filter, f->dots->colors[arg]);
        ApplyFilter(f, ListViewport::Reset);
    } else if (str::EqI(action, StrL("scan"))) {
        ToggleScan(f);
    }
}

TempStr AnnotFilterToolbarStateTemp(MainWindow* win) {
    AnnotFilterToolbar* f = win ? win->annotFilterToolbar : nullptr;
    if (!f) {
        return str::DupTemp(StrL("annotFilter sidebarVisible=0 nAll=0 nVisible=0 sel=-1\n"));
    }
    AnnotCardsList* lb = f->list;
    bool shown = IsViewShown(f);
    str::Builder out;
    HWND panel = win->sidebarPanel ? win->sidebarPanel->hwnd : nullptr;
    HWND edit = f->commentEdit ? f->commentEdit->hwnd : nullptr;
    out.Append(
        fmt("annotFilter sidebarVisible=%d nAll=%d nVisible=%d sel=%d nSel=%d panel=%d search=%d "
            "searchFocused=%d commentEdit=%d stale=%d pendingQuotes=%d scanButton=%s\n",
            shown ? 1 : 0, len(f->cards), len(f->visibleCards), lb->GetCurrentSelection(), lb->SelectedCount(),
            (int)(intptr_t)panel, (int)(intptr_t)f->searchEdit->hwnd, f->searchEdit->IsFocused() ? 1 : 0,
            (int)(intptr_t)edit, f->stale ? 1 : 0, f->pendingQuotes, f->scanButton->s));
    if (!shown) {
        return ToStrTemp(out);
    }
    for (int i = 0; i < len(f->dots->colors); i++) {
        Rect r = PanelRect(f->dots, f->dots->DotRect(i));
        out.Append(fmt("annotColor i=%d color=%s picked=%d rect=%d,%d,%d,%d\n", i,
                       SerializeColorTemp(f->dots->colors[i]), AnnotListHasColor(f->filter, f->dots->colors[i]) ? 1 : 0,
                       r.x, r.y, r.dx, r.dy));
    }
    for (int i = 0; i < len(f->visibleCards); i++) {
        AnnotCard* card = f->visibleCards[i];
        Rect r = lb->ItemRect(i);
        Rect c = CommentRectInWindow(f, i);
        out.Append(
            fmt("annotCard i=%d page=%d type=%s color=%s selected=%d rect=%d,%d,%d,%d "
                "commentRect=%d,%d,%d,%d quote=%s comment=%s\n",
                i, PageNo(card->annot), AnnotationReadableNameTemp(Type(card->annot)), SerializeColorTemp(card->color),
                lb->IsSelected(i) ? 1 : 0, r.x, r.y, r.dx, r.dy, c.x, c.y, c.dx, c.dy, card->quote,
                str::ReplaceTemp(card->comment, StrL("\n"), StrL("\\n"))));
    }
    return ToStrTemp(out);
}
