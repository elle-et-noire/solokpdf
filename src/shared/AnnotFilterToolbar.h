/* Copyright 2026 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

namespace gpui {
struct Ctx;
struct El;
} // namespace gpui

struct MainWindow;

void DeleteAnnotFilterToolbar(MainWindow*);
void UpdateAnnotFilterToolbar(MainWindow*);
void RefreshAnnotFilterAnnotations(MainWindow*);
void ClearAnnotFilterAnnotations(MainWindow*);
void ToggleFloatingAnnotList(MainWindow*);
bool IsFloatingAnnotListVisible(MainWindow*);
void ApplyAnnotFilterText(MainWindow* win, Str text);
void PaintAnnotFilterWindow(MainWindow* win);
bool AnnotFilterOnKeyDown(MainWindow*, int vk, bool ctrl, bool shift, bool alt);
void AnnotFilterOnMouseDown(MainWindow*, float x, float y);
bool AnnotFilterOnEscape(MainWindow*);
void AnnotFilterTestAction(MainWindow*, Str action, int arg, int mods);
void ToggleAnnotFilterNote(MainWindow*);
void AnnotFilterTick(MainWindow*, int elapsedMs);
gpui::El* AnnotFilterListBuild(MainWindow*, gpui::Ctx*);
TempStr AnnotFilterToolbarStateTemp(MainWindow*);

#if !defined(SUMATRA_NG)
// the Annotations sidebar view (ADR-038)
struct ILayout;
struct VirtCtrl;
struct WindowTab;
struct Annotation;
#if defined(SOLOKPDF_PDFIUM)
TempStr AnnotationExcerptTemp(WindowTab*, Annotation*);
#endif
void CreateAnnotsView(MainWindow*);
ILayout* AnnotsViewLayout(MainWindow*);
VirtCtrl* AnnotsListView(MainWindow*);
bool AnnotsSearchShown(MainWindow*);
void ToggleAnnotsSearch(MainWindow*);
bool AnnotsViewAvailable(WindowTab*);
void AnnotsViewColorsAndDpi(MainWindow*, int dpi);
void UpdateAnnotsView(MainWindow*, bool shown);
void FindAnnotationInSidebar(MainWindow*);
void ShowSelectedAnnotsMenu(MainWindow*);
#endif
