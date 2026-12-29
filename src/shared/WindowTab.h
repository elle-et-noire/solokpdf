/* Copyright 2022 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

struct AIChatAPIRequest;
struct SelectionOnPage;
struct MainWindow;
struct DocController;
struct DisplayModel;
struct ChmModel;
struct MarkdownModel;
struct BrowserDocController;
class EngineBase;
struct TocTree;
struct TabState;
struct Annotation;
struct WatchedFile;
struct HexView;
#if !defined(SUMATRA_NG)
struct LoadArgs;
#endif
struct ReadAloudHighlightMap;

#if defined(SUMATRA_NG)
enum class SidebarContent {
    Bookmarks,
    Thumbnails,
    Favorites,
    Layers,
};
#else
struct PdfSigResult;

// what a sidebar panel shows
enum class SidebarView {
    Bookmarks,
    Thumbnails,
    Favorites,
    Signatures,
    Layers,
    // last: values are saved by name, the order is the header's (SidebarPanel.cpp)
    Annotations,
};
constexpr int kSidebarViewCount = 6;
static_assert(kSidebarViewCount == (int)SidebarView::Annotations + 1);

SidebarView SidebarViewFromStr(Str s, SidebarView def);
Str SidebarViewToStr(SidebarView);
#endif

// why a started auto-scroll isn't moving; one reason at a time
enum class AutoScrollStop {
    None, // scrolling
    User,
    AtEnd,     // reached the end in the scroll direction
    TimeUp,    // ReadingAutoScrollMinutes ran out
    Minimized, // resumes on restore
};

struct AutoScroll {
    bool on = false;
    AutoScrollStop stop = AutoScrollStop::None;
    int dir = 1;
    float accum = 0;
    i64 lastQpc = 0;
    // seconds scrolled since start, for ReadingAutoScrollMinutes
    float runSec = 0;

    bool IsStopped() const { return stop != AutoScrollStop::None; }
};

struct ReadingBarTab {
    bool on = false;
    float yFrac = 0.40f;
};

#if !defined(SUMATRA_NG)
constexpr int kVimMarkCount = 26;
struct VimMark {
    int page = 0;
    double x = 0;
    double y = 0;
};
#endif

#if !defined(SUMATRA_NG)
struct AIChatPastedImages {
    ~AIChatPastedImages();
    Vec<Str> pngs;
    int bytes = 0;
};

struct AIChatExcerpt {
    Str id;
    Str path;
    Str pageLabel;
    Str version;
    Str text;
    Str png;
    RectF area;
    u64 loadId = 0;
    int first = 0;
    int last = 0;
    int generation = 0;
    int elements = 0;
    bool unsaved = false;

    void Free();
    AIChatExcerpt Copy() const;
};

struct AIChatExcerpts {
    ~AIChatExcerpts();
    Vec<AIChatExcerpt> items;
};

struct AIChatDraft {
    Str sessionId;
    Str text;
    AIChatPastedImages* images = nullptr;
    AIChatExcerpts* excerpts = nullptr;
};

enum class ChatVersionState : u8 {
    None,
    Pending,
    Ready,
    Changed
};

struct AIChatAttachment {
    Str path;
    Str version;
    Str range;
    u64 loadId = 0;
    int generation = 0;
    int elements = 0;
    int page = 0;
    ChatVersionState versionState = ChatVersionState::None;
    bool includePath = false;
    bool includePage = true;
    bool includeText = false;
    bool includeImage = false;
    bool collapsed = false;
};
#endif

// Win32 owns this state in the conversation list. Ng owns it per tab and provider.
struct AIChatTabState {
    ~AIChatTabState();
    Str sessionId;
#if !defined(SUMATRA_NG)
    int provider = -1;
    Str conversationId;
    Str workingDir;
    Vec<AIChatAttachment> attachments;
    str::Builder transcript;
    bool transcriptEndsInText = false;
    bool historySaveFailed = false;
    bool historyDeferred = false;
    bool archived = false;
    StrVec citationSources;
    int restoredSources = 0;
    Vec<AIChatDraft> drafts;
    StrVec* prompts = nullptr;
    int promptIndex = -1;
    i64 usageTokens = -1;
    i64 contextLimit = 0;
    Str sessionTitle;
    // FILETIME ticks of the last question; orders the conversation list
    i64 lastUsed = 0;
    bool titlePending = false;
    Str pendingQuestion;
    AIChatPastedImages* pendingImages = nullptr;
    AIChatExcerpts* pendingExcerpts = nullptr;
    bool capturingExcerpt = false;
    bool apiHasPages = false;
    bool apiConversationChanged = false;
    bool turnFailed = false;
    bool turnAnswered = false;
    HANDLE preparingChatPages = nullptr;
    HANDLE chatInterrupt = nullptr;
    // Codex approval requests: the answer events and the card waiting for one (0 if none)
    HANDLE approvalAllow = nullptr;
    HANDLE approvalDeny = nullptr;
    int approvalCards = 0;
    int approvalPending = 0;
    void* processJob = nullptr;
    u64 stopDeadline = 0;
    u64 stopKillAt = 0;
    u64 turnStartedAt = 0;
    StrVec turnSettings;
    bool turnGenerating = false;
    bool stopStreamFinished = false;
#endif
    str::Builder chatLog;
    AIChatAPIRequest* apiRequest = nullptr;
    str::Builder apiMessages;
    str::Builder apiReply;
    Str apiIdentity;
    bool apiFailed = false;
    void* process = nullptr;
    // the running turn, 0 if none: its updates are routed by this
    int turnId = 0;
    enum class ProcessClose {
        Release,
        Terminate
    };
    void CloseProcess(ProcessClose);
};

/* Data related to a single document loaded into a tab/window */
/* (none of these depend on MainWindow, so that a WindowTab could
   be moved between windows once this is supported) */
struct WindowTab {
    enum class LoadState {
        None,
        Loading,
        LoadedPending,
        Error,
    };
    enum class Type {
        None,
        About,
        Document,
        Favorites, // full-window favorites list (CmdFavoriteShowInTab)
        HexView,   // filePath's bytes (CmdViewAsHex)
    };
    MainWindow* win = nullptr;
    DocController* ctrl = nullptr;
    bool isPinned = false;
    HexView* hex = nullptr;
    u64 loadStartedAt = 0;
#if !defined(SUMATRA_NG)
    u64 documentLoadId = 0;
#if !defined(SUMATRA_NG)
    Str chatDiskVersion;
    ChatVersionState chatVersionState = ChatVersionState::None;
    RectF chatCitationArea;
    u64 chatCitationLoadId = 0;
    int chatCitationPage = 0;
    int chatCitationGeneration = 0;
    int chatCitationElements = 0;
#endif
    // network-drive copy progress while loading (-1 = not in copy phase)
    i64 loadCopyBytesCopied = -1;
    i64 loadCopyBytesTotal = 0;
    LoadArgs* pendingLoadArgs = nullptr;
#endif
    // FileWatcher token for unsubscribing
    WatchedFile* watcher = nullptr;
    // list of rectangles of the last rectangular, text or image selection
    // (split by page, in user coordinates)
    Vec<SelectionOnPage>* selectionOnPage = nullptr;
    TocTree* currToc = nullptr;   // not owned by us
    TabState* tabState = nullptr; // when lazy loading
    Annotation* selectedAnnotation = nullptr;
#if !defined(SUMATRA_NG)
    PointF selectedAnnotClick;
    bool hasSelectedAnnotClick = false;
    void ClearAnnotationSelection();
    HWND hwndPDFInfo = nullptr;
    HWND hwndPDFOutline = nullptr;
#endif
    // file size / mtime seen at the previous kAutoReloadTimerID tick, and when
    // the pending auto-reload was first scheduled. Used to wait out a writer
    // that is still producing the file (see kAutoReloadTimerID in Canvas.cpp)
    i64 autoReloadSize = -1;
    u64 autoReloadStartMs = 0;
    FILETIME autoReloadModTime{};
#if defined(SUMATRA_NG)
    Countdown autoReload;
#else
    bool autoReloadNeedsStability = false;
    i64 autoReloadSavedSize = 0;
    FILETIME autoReloadSavedTime{};
#endif
    ReadAloudHighlightMap* readAloudHighlight = nullptr;
    Str filePath;
    Str displayName;
    // why the load failed, shown under the error message (owned; empty if we
    // couldn't tell). See FileLoadErrorReasonTemp()
    Str loadErrorReason;
    Str pendingFindText;
    Str homeSearchQuery;
#if !defined(SUMATRA_NG)
    VimMark vimMarks[kVimMarkCount]{};
    VimMark vimJumpBack{};
    bool vimMarksLoaded = false;
#endif
    // text of win->hwndFrame when the tab is selected
    Str frameTitle;
    Str pdfTitle;
    // an array of ids for ToC items that have been expanded/collapsed by user
    Vec<int> tocState;
    Str readAloudText;
    // per-provider AI chat state, indexed by AIChatBackend
    // (0 = Claude, 1 = Grok, 2 = Codex, 3 = AntiGravity)
#if defined(SUMATRA_NG)
    AIChatTabState aiChat[kAIChatProviderCount];
#endif
    Type type = Type::None;
    LoadState loadState = LoadState::None;
    // previous View settings, needed when unchecking the Fit Width/Page toolbar buttons
    float prevZoomVirtual{kInvalidZoom};
    DisplayMode prevDisplayMode{DisplayMode::Automatic};
    // per-document background color from FileState; kColorUnset = use default
    Color bgColor = kColorUnset;
    // per-document tab color from FileState; kColorUnset = use default
    Color tabColor = kColorUnset;

    // which AI chat sidebar is open for this tab
    // (-1 = none; 0 = Claude, 1 = Grok, 2 = Codex, 3 = AntiGravity)
#if defined(SUMATRA_NG)
    int aiChatPanelOpen = -1;
#endif
    int readAloudResumePos = -1;
    // utf8 offset in the highlight map where readAloudText[0] maps to
    int readAloudHighlightBase = 0;
    // current chunk within readAloudText (for WinRT-sized TTS segments)
    int readAloudChunkStart = 0;
    int readAloudChunkEnd = 0;
    // next chunk submitted to TtsQueueUtf8; 0 if none
    int readAloudQueuedEnd = 0;
    enum ReadAloudScope {
        ReadAloudScopeSmart = 1,
        ReadAloudScopeViewport = 2,
        ReadAloudScopeSelection = 3,
        ReadAloudScopeCursor = 4,
    };
    // how the current read-aloud session was started (for the playback bar label)
    int readAloudScope = 0;
    // canvas dimensions when the document was last visible
    Rect canvasRc;

    // state of the table of contents
    bool showToc = false;
    bool showTocPresentation = false;
#if defined(SUMATRA_NG)
    SidebarContent sidebarContent = SidebarContent::Bookmarks;
#else
    // what the sidebar's top panel shows (showToc: whether it does)
    SidebarView sidebarView = SidebarView::Bookmarks;
    // what checking the signatures found; set by a background job. Owned
    PdfSigResult* signatures = nullptr;
#endif
    // whether to auto-reload the document when the tab is selected
    bool reloadOnFocus = false;
    // opened via CmdOpenFileNoHistory: do not write File History / Windows Recent
    bool skipHistory = false;
    // the temporary-folder notification was shown for filePath (#6437)
    bool temporaryFileNotified = false;

    // TODO: terrible hack
    bool askedToSaveAnnotations = false;
    bool didScrollToSelectedAnnotation = false; // only automatically scroll once
    bool pendingShowSelectedAnnotation = false;
    bool hideAnnotations = false;
    // true if per-document background is explicitly set to checkered pattern
    bool bgColorCheckered = false;
    // a page of this tab has been painted from the render cache at least
    // once. Until then page placeholders paint in the theme background color
    // instead of the (possibly white) page color, so e.g. restoring a session
    // into a maximized window doesn't flash white in dark themes while the
    // first render is in flight
    bool everPaintedPage = false;
    // Suppress watcher notifications for a version we already saved and loaded.
    bool ignoreNextAutoReload = false;
    // follow the spoken word while reading; disabled when the user scrolls away
    bool readAloudAutoScroll = false;
    AutoScroll autoScroll;
    ReadingBarTab readingBar;

    explicit WindowTab(MainWindow* win);
    WindowTab(const WindowTab&) = delete;
    WindowTab& operator=(const WindowTab&) = delete;
    ~WindowTab();
#if !defined(SUMATRA_NG)
    void DropPendingLoad();
#endif

    bool IsAboutTab() const;
    bool IsFavoritesTab() const;
    bool IsHexTab() const;
    bool IsNonDocumentTab() const;

    DisplayModel* AsFixed() const;

    void SetFilePath(Str path);
    void SetDisplayName(Str name);

    EngineBase* GetEngine() const;
    Kind GetEngineType() const;

    ChmModel* AsChm() const;
    MarkdownModel* AsMarkdown() const;
    BrowserDocController* AsBrowser() const;

    Str GetTabTitle() const;
    bool IsDocLoaded() const;
    void MoveDocBy(int dx, int dy) const;
    float NextToggleZoom() const;
    void ToggleZoom() const;
};

#if !defined(SUMATRA_NG)
bool SaveDataToFile(HWND hwndParent, Str fileName, Str data);
#endif

bool IsPdfDoc(WindowTab* tab);
bool IsEpubDoc(WindowTab* tab);
bool IsMupdfNonPdfDoc(WindowTab* tab);
bool IsCajDoc(WindowTab* tab);
