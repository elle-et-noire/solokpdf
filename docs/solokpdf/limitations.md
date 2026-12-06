# SolokPDF limitations

Current behavior of PDFium tabs by area, compared with MuPDF. See the
[archived history](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md)
for earlier B/D/E items and measurements.

## Shutdown

Cleanup waits for render workers to stop before freeing their dependencies.
If the five-second stop budget expires, or dangerous threads remain after ten
seconds, the app retains shared resources and exits through the OS (E32).
Debug/ASan normally perform cleanup; Release normally exits through the OS.
This does not bound every shutdown callback or ordinary tab-close wait.

## Settings

- Settings and Advanced Settings open one screen on either engine. Ctrl+, opens
  it; commonly used settings appear above the full list (B70).
- SolokPDF uses GDI+ for UI drawing by default. PDF pages use the configured engine.
- Palette and settings-screen changes apply without rereading the settings
  file, including under `-for-testing`. Test-mode changes are not persisted;
  normal saving and external-file reloads remain supported
  ([E11 validation](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#e11-settings-application-2026-11-09)).
- The toolbar's chapter and page boxes keep `ControlBackgroundColor` when
  normal, focused, selected and disabled (`theme-control-background`).
  Selections use the system highlight. A disabled native edit draws its text
  in the system gray (1.09:1 on a `#52739b` custom background), but the app
  disables these boxes only while they are empty (E8).

## Opening files

- Ctrl+T opens a new Home tab from a document or Home search (B57).
- With default `NoHomeTab = true`, opening a file leaves no pinned Home tab;
  Home from the Home command is replaced by the opened file (B56).

- PDFium handles file-backed PDFs, in-memory attachments, `.p7m` PDFs and Kindle
  Print Replica. The shell preview/filter DLLs and PDFs generated inside other
  document engines retain their upstream paths. Files above 4 GiB fall back.
- Password-protected PDFs open in PDFium via the password dialog, `-pwd` and
  `DefaultPasswords`; a canceled dialog isn't repeated by MuPDF. PDFium's open
  API accepts a password, not MuPDF's decryption key. When "Remember password"
  is checked, file history keeps the existing MuPDF key and a separate PDFium
  password encrypted with current-user DPAPI. PDFium fingerprints the retained
  source in 64 KiB reads for handle-backed files. The MD5 digest is DPAPI
  entropy, so a changed file cannot reuse it. A fingerprint read failure leaves
  manual entry available and disables remembered credentials for that open.
  Deleting the history entry deletes both stored values. Existing MuPDF
  keys still reopen in MuPDF. DPAPI is user-scoped and local to Windows, so
  copying settings to another account or machine does not carry the PDFium
  password. See [Decrypt PDF](#decrypt-pdf) for creating an unencrypted copy.
  PDFium reads the effective print, copy,
  annotation and form permissions from `FPDF_GetDocPermissions` and reads the
  underlying user mask with `FPDF_GetDocUserPermissions`; security revision
  `-1` means unencrypted. The effective mask gives an owner-password opener
  full rights, matching MuPDF's `fz_has_permission`. Document Properties lists
  all four denied operations on either engine. The standard Windows build
  defines `DISABLE_DOCUMENT_RESTRICTIONS`, so both engines report denials but
  allow the operations; changing that policy would change existing MuPDF
  behavior. No MuPDF editor is loaded to read PDFium's permission flags.
  `tests/ad-hoc-pdfium-permissions.ts` compares both engines with restricted
  user and owner passwords and checks the standard build's print/form policy.
- Files of 32 MiB or more keep a handle that shares writes, as MuPDF's does:
  producers can overwrite them while open and the document reloads
  (`tests/ad-hoc-pdfium.ts` covers small and 33 MiB files). PDFium Save As
  after rename/delete reads that handle (`tests/ad-hoc-pdfium-saveas.ts`).
  Hover reads annotation comments through PDFium without loading the hidden
  MuPDF editor; annotated pages also keep their files renameable
  (`tests/ad-hoc-pdfium-hover.ts`). For a large file, PDFium clones and the MuPDF
  editor duplicate the retained handle and read at explicit offsets, including
  while deletion is pending. Clones of a smaller file (thumbnails, printing)
  share the engine's in-memory copy.
  The direct MuPDF engine's large-file handle still blocks rename/delete on Windows.
- After rename, delete or replacement of the path, PDFium's editor, clones,
  print preferences and auxiliary links use the retained input. Save As copies
  that input even when the destination is the original path. Saving edits uses
  the editor and then reloads. See `tests/ad-hoc-pdfium-source-lifetime.ts`.
  Overwriting a large file in place
  still requires reload; its open handle is not an immutable snapshot.
- Closing a dirty document still asks Save/Discard/Cancel after its source
  path disappears. Small PDFs, memory attachments and PDFium's retained
  handles allow saving edits to a new PDF. A missing mmap source offers
  Cancel and Discard; restore the source before saving. Save cancellation
  and failure keep the edits. `tests/missing-source-unsaved.ts` covers both
  engines and a missing MuPDF path through a directory junction.
- `/OpenAction` (array and GoTo forms) sets the first-open page. PDFium has no
  API for it; when the byte scan finds a catalog key, engine creation opens the
  render probe's MuPDF parse and reads it there (E60). The former separate
  query cost (Release, 3 runs) 0.6–1.1 ms on Attention/BERT, 5.6–5.9 ms on the
  41 MB vector PDF and 18.8–20.4 ms on IPA, whose AES-256 (R6) key check MuPDF
  repeats.
- The catalog's `/PageLayout` and `/ViewerPreferences/Direction` apply on
  PDFium tabs (`issue-2022` failed before on PDFium: `r2l=0` for a catalog
  declaring R2L). The same read takes them before the display model is built.
  It does not load the hidden editor. Both engines pass `issue-2022`, including
  remembered state (B38). The page geometry byte scan also looks for
  `/OpenAction`, `/PageLayout` and `/Direction`, including escaped names and
  Flate object streams. PDFium skips the query when the scan excludes these
  keys. Encrypted object streams and files of 32 MiB or more still query.
  `ad-hoc-pdfium-catalog-layout` covers these paths and escaped annotation keys.
- Page labels match MuPDF in the toolbar and label lookup (fixture plus
  Attention/BERT/IPA). Labels are read eagerly at open, one call per page.

## Rendering and geometry

- Home list, Home thumbnails and F12 page thumbnails use a theme-text selection
  outline. F12 keeps a thin page frame and spaces the selected ring outside it
  (B54).
- F12 and Home thumbnails follow theme page colors, preserving PDF photos in
  PreserveImages mode and recoloring them in legacy mode (B55). Grayscale,
  brightness and contrast match the view; Home uses each file's remembered
  brightness and contrast, since preview-only values are not saved per file.
  EPUB page thumbnails recolor as a bitmap, so embedded images can change color;
  browser-captured HTML/Markdown thumbnails keep the theme at capture time.

- View tiles use integer page extents. Tile edges came back from the
  transform with float error (5507.9995 px) and were floored, drawing about a
  third of high-zoom tiles a pixel off; they now snap within 0.05 px.
  `tests/ad-hoc-pdfium-tiles.ts` checks 45-degree hairlines across tile edges
  at five fractional zooms (res 1–4) for both engines. Page size, link/search
  positions and rendered geometry now match MuPDF for offset/intersected page
  boxes, snapped rotation and `/UserUnit` 0.5, 2 and 3.7
  (`tests/ad-hoc-pdfium-pagebox.ts`). That test also covers compressed page
  dictionaries in plain and Flate object streams and a 33 MiB file. PDFium
  reads geometry from the MuPDF render probe when the key scan finds a
  possible override or cannot rule one out. It uses its own geometry if the
  probe cannot read the document geometry.
- Opaque views use an identity gray palette when every rendered pixel is
  opaque and R=G=B; other opaque views use BGR. PDFium still renders unchanged
  BGRA.
- Normal rendering is opaque white. The transparency-grid path uses alpha;
  full transparent-page compositing parity and advanced dark-mode parity are
  not established (E4 dropped: rare documents).
- Theme colors apply to PDFium pages; see
  [Theme page colors](features.md#theme-page-colors).
- In `smart` mode, PDFium uses a temporary per-page color-filtered PDF
  snapshot. Repaired PDFs require a full in-memory rewrite. If a snapshot
  cannot be created, MuPDF renders that page with theme colors instead.
  Forms that inherit painting colors also use this fallback.
- Pages with uncolored tiling pattern strokes use MuPDF rendering in every color
  mode, including strokes in forms, annotations, text and Type 3 glyphs. `off`
  retains original colors; `smart` applies theme colors while preserving images;
  `legacy` applies the usual bitmap color conversion after rendering.
  Extremely deep form nesting can still exceed MuPDF's interpreter limits.
- Render-route checks keep a MuPDF parse of each PDFium document open, opened
  at load when the catalog needs reading and otherwise at the first tile. Its
  object table cost about 7 MiB of private memory on the 113,083-object, 41 MB
  vector benchmark file. First-render and navigation times did not change
  measurably. A check canceled mid-analysis discards the parse; the next check
  reparses the document.
- Tiles of pages routed to MuPDF draw from that parse (E62). A tile drawn while
  another holds it opens the file for itself. Fonts and images those tiles
  leave in its 32 MiB store are dropped 1.5 s after the last use.
- PDFium draws colored Type 3 glyphs at full opacity under a fill alpha below
  1, set on the page or inherited by a form. Such pages use MuPDF in every
  color mode. Pages with a Type 3 font and a translucent ExtGState get a
  content scan; soft masks, transparency groups and annotations without a
  fill alpha stay on PDFium, which draws them correctly.
- B72 compared PDFium and MuPDF captures of the corpus and the test PDFs (711
  page pairs in `off`, `smart` and `legacy`). These differences are not
  routed to MuPDF:
  - `cs`/`CS` reset the color to the space's initial value (black, or a
    Separation's full tint). PDFium keeps painting with the previous color
    until the next color operator; in `smart`, paint left at the initial black
    stays unthemed. Only the synthetic `theme-color-mask-default` and
    `-tint` fixtures showed it; no corpus page did. Detecting it needs a
    content scan of every page on first render (up to 25 ms on heavy pages),
    so the route was reverted.
  - Strokes thinner than a device pixel: PDFium draws at least 1 px, MuPDF
    partial coverage. Hairlines and table rules look darker on PDFium, and
    Word's synthesized bold (text filled and stroked at about 0.3 pt) looks
    bolder at fit-page zoom (the IPA corpus file, 103 of 192 page captures).
  - Non-embedded fonts: PDFium substitutes Windows fonts, MuPDF its built-in
    ones; `issue-4655`'s Symbol bracket pieces differ in shape.
  - Widget rectangles round up to 2 px differently (`xmp-visagesoft`).
  - `NeedAppearances` text fields (see the forms section below).
- PDF page surrounds use the theme background in both PDFium and MuPDF.
- PDFium tabs hide Engineering Drawing Enhancement. MuPDF applies a
  render-device pass to vector strokes, text and narrow fills, adjusts minimum
  line width, and darkens raster drawings; PDFium has no equivalent per-render
  control. The toggle continues to work on MuPDF tabs. `ad-hoc-pdfium-cad`
  checks both command states. `ad-hoc-pdfium-commands` compares every
  command's menu and palette state between engines on plain, outlined,
  annotated, form and encrypted PDFs; this command is the only difference.
  `issue-6361` detects raster CAD on MuPDF and fails on PDFium. Detection
  without the prohibited PDFium color processing would leave the drawing
  unchanged (B21).
- With the active settings file, `issue-3731` passes on MuPDF and fails on
  PDFium: an opt-in external image stream renders blank. PDFium exposes no
  external stream loader. Rendering the page through the MuPDF editor passes,
  but violates the PDFium render path and large-file memory/locking rules
  (B27 dropped: such PDFs are rare).

## Engine contention (E133)

Page actions can wait on MuPDF's per-document `pagesLock`, `renderLock` and
`docLock`, acquired in that order when nested, or PDFium's process-wide
`gPdfiumLock`. A PDFium tab can also wait on its MuPDF editor's document lock.
PDFium theme preparation uses `themeLock` and takes `probeLock` or
`gPdfiumLock` beneath it. A blocked page read cancels foreground and background
renders that use the same lock.

| Producer                     | Locks held and cancellation points                                                                                                                                                                                                                                                                                                            | Recovery                                                                                                                                                                                               |
| ---------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| Canvas tiles                 | PDFium holds `gPdfiumLock` for page acquisition, progressive drawing and widgets. The pause callback checks cancellation during progressive drawing. MuPDF takes `renderLock` and `docLock` to build the display list, then replays it with `renderLock` and a cookie. PDFium's MuPDF editor pass uses the same cookie chain for annotations. | `AbortForAction` cancels canvas requests and schedules repaint, including other PDFium tabs sharing the lock.                                                                                          |
| Home and page thumbnails     | Single and bulk Home covers and the F12/sidebar worker pass a render cookie. Page actions cancel by lock identity, including PDFium clones sharing `gPdfiumLock`. Bulk MuPDF covers open separate documents with separate locks.                                                                                                              | The bulk worker resumes with the interrupted cover after the UI action. A single Home cover retries while its history entry is pending. The active sidebar or F12 controller retries unfinished pages. |
| Citation popup               | The worker passes a render cookie for the destination and optional continuation on the open engine.                                                                                                                                                                                                                                           | The current request retries after cancellation. Hiding the popup or queuing a newer request invalidates the interrupted request.                                                                       |
| MuPDF display-list build     | A cold build runs the page under `renderLock` and `docLock`. A canvas tile passes its abort cookie through to `fz_run_page`. Synchronous geometry queries still build without a cookie.                                                                                                                                                       | A cancelled build discards its partial list. The next tile builds the list again and renders it.                                                                                                       |
| Page text and PDFium widgets | Text prefetch holds `gPdfiumLock` through `FPDFText_LoadPage`, glyph extraction and annotation inspection. MuPDF extraction nests `pagesLock`, `renderLock` and `docLock`. `FPDF_FFLDraw` and `FPDFText_LoadPage` have no pause callback. The tile checks before and after widget drawing.                                                    | Finished text, including a failed extraction, updates the cache. Canceled tiles discard their bitmap and repaint.                                                                                      |
| Printing                     | The print worker normally uses a clone. A PDFium clone shares `gPdfiumLock`. A MuPDF clone has independent locks. If cloning and reopening fail, printing can use the open engine. Printing checks its own cookie between bands and inside supported renders.                                                                                 | A page action leaves the print job running. A user-canceled print aborts the spool job.                                                                                                                |
| PDF writes                   | Saving live annotations and taking a snapshot for a PDF tool run on the UI thread and hold the MuPDF document lock through serialization. The lock belongs to the editor on a PDFium tab. An unmodified PDFium Save As copies source bytes without the PDFium page lock.                                                                      | Save uses its existing failure and temporary-file handling.                                                                                                                                            |

Timed holds cover widget drawing, text prefetch and a print band. The widget
test verifies cancellation after the pause. Text prefetch publishes the text
after the lock is released. The print test uses an in-memory target. Input queued
at the start of a PDF write is dispatched after the UI thread returns to the
message loop. The two-page fixture measured 5.9–8.8 ms per write, with times
varying by document and storage. [E133 results](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#e133-input-queued-behind-a-pdf-write)

Opening a bulk cover's PDFium document precedes the render cookie. Native
non-interruptible PDFium calls, PDF serialization and MuPDF's interval
between abort checks have no established duration bound.

## Text, search and selection

- D14 joins horizontal left-to-right paragraph wraps using PDFium glyph geometry
  and the same boundary rules as MuPDF. Headings and paragraph breaks remain.
  Rotated and right-to-left lines keep PDFium's breaks. No editor is loaded
  for this step; `copy-join-lines` covers the four paragraph layouts.

- Both engines show document selection with a translucent overlay, preserving
  the original text drawing. Theme fields `TextSelectionColor`, `SearchMatchColor`
  and `CurrentSearchMatchColor` control selection and search overlays; overlapping
  colors blend. The selection-only glyph rendering and its outline fallbacks
  were removed in `8cd54d631`. `FixedPageUI.SelectionColor` was removed without
  migration. See [selection colors](features.md#selection-colors).
- PDFium extracts routine page text through its own text API. Character gaps,
  loose glyph boxes, line breaks and a CP-1251 font mapping preserve spacing,
  Unicode and selection bounds. A page with unmapped glyphs, or a shown widget
  whose appearance draws text (or, lacking one, has a value), uses MuPDF text
  only when requested. Hover's text prefetch keeps PDFium's text there until a
  search, selection or copy reads the page, so hovering never loads the editor;
  until then hover shows no I-beam over read-only field text (B49,
  `ad-hoc-pdfium-form-highlight`). Plain pages leave the editor unloaded.
  `ad-hoc-pdfium-text-fallback` extracted all 95 pages of 3 corpus PDFs:
  Attention 15, BERT 16, Japanese IPA 64. `TestCurrentPdf editor` stayed
  `none` after every page (B14 check); no narrowing was needed.
- `TryGetElements` and `TryExtractPageText` skip a page whose render holds the
  PDFium lock, as MuPDF does, so link outlines and the I-beam
  hover don't wait for a render on the UI thread (B11). They keep the lock they
  probed and never load the hidden editor: until it is loaded, elements are
  PDFium's (every link but file-attachment ones, which a blocking read adds),
  and text MuPDF must supply returns false, so search reads such a page once,
  blocking. Once loaded, the editor answers through its own non-blocking reads
  (B51, `ad-hoc-pdfium-try-reads`). Hover's lookups (element, annotation, form
  field cursor, I-beam text, plain-text citation) tell such a page (busy) from
  one without anything; text not extracted yet is busy too, while a background
  extraction runs. The canvas keeps its cursor, link tip, annotation card and
  citation popup and looks again every 50 ms until the answer is known (E120,
  E122). A plain-text citation the walk can't resolve from extracted pages waits
  for them in the background, a few pages at a time, so its popup can come
  seconds later on a long document; hover reads text a page needs MuPDF for
  (widget text, missing Unicode) as PDFium's partial text, without the editor.
  A user action (link click, image drag, context menu, annotation click, form
  field click, turning on keyboard link hints or following one, a press or
  double-click on text, Tab between form fields, read aloud at the cursor) cancels the
  renders that may hold the lock and waits for it instead, so it finds what it
  would with no render running (E123, E127). Those are the document's renders
  and, on PDFium, whose lock is process-wide, those of documents in other
  windows; a form field commit cancels the renders drawing annotations with the
  editor first. The wait lasts until the render's next cancellation check
  (PDFium's pause callback between drawing steps, MuPDF's cookie per display
  list node or annotation), and every canceled tile is rendered again without
  input (E128). Citation previews, sidebar and F12 thumbnails, and a single
  Home cover also yield at the render's cancellation checks (E133). An action
  can still wait for bulk Home regeneration, a print band or export render,
  a page of text extraction, synchronous MuPDF geometry queries, PDFium's
  form widget pass, or a single long drawing step. Print jobs keep running.
  An action reads text a page needs
  MuPDF for as PDFium's partial text, without the editor, as hover does, and
  without canceling renders when the page is ready. Starting keyboard link
  hints loads any unprepared MuPDF page it needs. After scrolling, the canvas
  waits for scrolling to settle, then uses the same 50 ms retry as hover
  until every visible page's links are ready. PDFium leaves the hidden editor
  unloaded for both lookups (E131). Other UI-thread annotation edits still wait
  for a render's annotation pass.
- PDFium drops its discretionary hyphen marker from extracted text, so search
  joins split words as MuPDF does. `issue-1189` and the generated B15 search
  test cover this path without loading the editor.
- PDFium keeps the space in `Protected Access` from issue #5871. Its 0.2 em
  filter rejected the condensed font's word gap; the same 0.1 em threshold
  used for MuPDF now keeps it. `issue-5871` fails before and passes after on
  PDFium (B34).
- PDFium keeps a space before right-to-left letters, which its 0.1 em tracking
  filter dropped, and puts back the chars of a lam-alef ligature or a letter
  with its marks (one origin), which PDFium reverses with the right-to-left run
  around them. `issue-6483` fails before and passes after on PDFium (D7).
  Words a LibreOffice PDF writes letter by letter as ActualText stay in visual
  order on PDFium; MuPDF reads them in logical order. `issue-6485` checks only
  its ligature lines on PDFium.
- Rotated text selects along glyph quads, as with MuPDF (`issue-4839`, which
  failed with PDFium before). PDFium reports only axis-aligned boxes, so quads
  are built from each glyph's matrix, origin, advance and the font's
  ascent/descent; on the test's 45° Helvetica they match MuPDF's width and
  direction and are 19% shorter (MuPDF uses the font bbox). Upright pages
  keep no quads, as before.

## Zoom, trim, page boxes and images

- Fit Content and Fit Visible use PDFium page-object bounds, clipped to the
  visible page. Blank pages use the page box. Zoom never loads the editor;
  `issue-6241` checks the content ratio and editor state.
- PDFium reports a 12-point text line as about 60 × 8.7 points. The trim
  guard used to discard it because its height was under 10 points; it now
  discards a box only when both dimensions are under 10 points.
  `issue-trim-margins` fails before and passes after on PDFium; MuPDF and trim
  restore also pass (B29).
- Page box overlays read explicit boxes through PDFium. An inherited box uses
  the editor only when PDFium omits a named box that the file contains.
  `issue-814` and the B20 test check direct and inherited boxes.
- PDFium enumerates image bounds for cursor hit testing and the Selected Image
  menu, cut to clip paths and the page as MuPDF's (`issue-6441`). Copy and
  Save resolve the matching image through the lazy MuPDF editor, preserving
  orientation and CMYK JPEG/TIFF data without changing PDFium rendering. If the
  engines enumerate different placement counts, extraction fails rather than
  returning another image.
  `tests/ad-hoc-pdfium-images.ts` checks extraction and orientation;
  `tests/issue-6360.ts` checks the context menu and clipboard.

- Measure snaps to PDFium path endpoints, including those in form XObjects.
  After Apply Redactions it uses the edited page's geometry until Undo or reload.
  Hover collects and indexes points on a worker. A click waits for the current
  page's points so it can place the measurement accurately (`issue-750`, E130).
  Mirror Pages, Trim Pages To Selection, Read Columns, Count
  Words and Show Selected Text work from PDFium's text and page geometry
  (`issue-6221`, `issue-3585`, `read-columns`, `issue-6489`, `issue-6496`).
  Read Columns fits and centers a column on the page area, beside the room
  the overlay scrollbars take on the right.
- Replace Image and Edit Image in Another App are hidden on PDFium tabs:
  PDFium draws the page from the file, so an image replaced in the editor
  would not show. MuPDF tabs keep both.
- Layers (optional content): the Layers view, `CmdToggleLayers` and the page
  info bar's "Has layers" are absent on PDFium tabs, which draw the default
  layer states. PDFium has no API to change them; routing such documents to
  MuPDF rendering was judged too invasive (D7). Open the PDF with MuPDF to
  toggle layers (`issue-6486` checks both).

## Links, outline and navigation

- The outline and favorites use the [virtual-tree implementation](features.md#virtual-sidebar-trees)
  in Debug and Release, including normal launches. Both follow `Scrollbars`.
  [Physical acceptance results](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#virtual-sidebar-acceptance-2026-11-09)
  cover screen readers, scrollbars and monitor DPI.

- All eight destination views, link `/Contents` tooltips and GoToR/Launch file
  links match MuPDF on a fixture (links and outline). PDFium reports
  First/Last/Prev/NextPage actions only as unsupported and can't name a GoToR
  destination without loading the target, so a page with such a link reads
  them with MuPDF, from the render probe's parse when it is free (E63), like
  `/OpenAction`. Named links match MuPDF's targets and
  rects, including on a cropped, rotated page; a GoToR with a named `/D` opens
  the target there, as with MuPDF (an explicit page array opens at the start in
  both). Outlines containing named actions or GoToR destinations use the lazy
  MuPDF editor's TOC, including its attachment entries. PDFium reads ordinary
  outlines itself. `tests/ad-hoc-pdfium-outline.ts` compares both engines.
  PDFium reads bookmark colors and bold/italic styles through its own API;
  `issue-3560` checks the sidebar colors against MuPDF.
  GoToE remains unsupported by both engines.
- PDFium's bookmarks tree selects its top-level items. The selection walker
  used to treat the hidden root as collapsed, so the first item stayed
  unselected. `toc-selection-visible` passes on both engines (B28).
- Auto Generate TOC uses MuPDF's numbered-heading scanner for PDFium documents.
  Its text-line and hierarchy rules therefore yield the same entries and pages
  as MuPDF. PDFium opens the hidden editor only when the setting is enabled or
  the command is invoked, and skips it when the PDF has an outline. The scan
  stays on MuPDF's background thread; PDFium displays its generated tree when
  ready. This avoids a second heuristic and leaves ordinary PDF opens and
  renders unchanged. `tests/issue-5724.ts` checks exact entries and pages in
  both engines; `tests/issue-6227.ts` checks the command on demand.
- Plain-text URLs, e-mails and DOIs become links through MuPDF's shared
  linkifier, honoring `DisableAutoLinks`. PDFium uses the lazy MuPDF page
  elements for unsupported actions and other annotations. Navigating push
  buttons enter PDFium's link list through a lightweight MuPDF path-and-data
  query, without loading the hidden editor (B61); `issue-1914` checks keyboard
  following and destination zoom on both engines. PDFium excludes hidden,
  no-view and invisible buttons; MuPDF tabs keep their existing link behavior.
  PDFium cannot inspect a widget action's nested `/S` through its public API,
  so a non-navigating button with an `/A` or `/AA` dictionary still triggers
  that query (B62 dropped: 1.2 ms on a small form, 2.5 ms on a generated
  35 MiB form). A document-wide scan would delay the first link request.
  A form field's `/TU` tooltip comes from PDFium.
  Wrapped URLs join from PDFium's page text without loading the editor.
  JavaScript menus, KiCad's too (#6503), still use MuPDF. Link `/QuadPoints`
  limit clicks and hover to the quads, as on MuPDF tabs (#6472, D7).
  `tests/ad-hoc-pdfium-links.ts` checks both
  engines. PDFium text still differs on some plain URLs (4 of 95 sampled pages).
- PDFium tabs create a SyncTeX synchronizer when a sidecar exists. Command-line
  and DDE forward search and inverse lookup use the same page coordinates as
  MuPDF. The synchronizer needs only page count for `.synctex` and page media
  boxes for legacy `.pdfsync`. Neither path loads the hidden editor.
  `tests/ad-hoc-pdfium-synctex.ts` compares two pages and their rectangles.
- Known external PDF viewers accept a PDFium tab as a PDF document. Their
  file-extension gate still excludes other formats. `issue-6184` fails before
  and passes after with its temporary HKCU viewer registration (B35).

## Responsiveness

- PDFium reuses its loaded bookmark tree without taking the global render lock.
  Hover annotation and link queries also skip a page while rendering holds
  that lock, as MuPDF's hover does. `issue-6362` scrolls and changes pages
  without stalling locally (B23).
- PDFium is not thread-safe, so one lock (`gPdfiumLock`) serializes PDFium calls
  for every open document. Hover, link and text queries skip a page while a tile
  draws; reads that must answer wait for it: page elements for clicks and context
  menus (`GetElements`), Fit Content's content box (`PageContentBox`) and named
  destinations (`GetNamedDest`). On a slow page, or while another tab draws, the
  UI can pause for that tile (E55).
- PDFium keeps the last three pages it parsed for tiles, links, text and hover,
  and closes them 1.5 s after their last use (E61). With smart colors, each
  cached themed snapshot keeps its PDFium document and drawn page until the
  same idle release or its eviction (E66).

## Annotations, forms, signatures and attachments

- Ctrl+drag rectangular selections can create highlights on PDFium tabs,
  matching MuPDF (`tests/issue-6467.ts`).

- Annotations of PDFium documents are edited, undone and saved by a hidden
  MuPDF document of the same file, which draws them over PDFium's pages once
  loaded, including redaction marks.
- Full PDF rewrites, including applied redactions and repaired documents, stage
  beside the destination and replace it after output closes and flushes (E39).
  Failed writes or publication preserve the original and leave edits dirty.
  An in-place rewrite retains MuPDF's source bytes until reload; ordinary open
  and render stay unchanged. Full MuPDF copies, Merge and EPUB/image/OFD
  conversions use the same publication helper. `ad-hoc-pdfium-full-save` covers small/33 MiB in-place saves
  in both engines; `atomic-pdf-save` covers copies and Merge.
- PDFium loads the editor for explicit comment queries and before the first
  annotation journal operation. Page render and hover leave it unloaded;
  PDFium supplies hover comments and authors, with MuPDF's line-break cleanup.
  Once an edited page is loaded, hover reads its new comments without blocking.
  File attachment hits use PDFium until a click resolves the embedded file;
  links take priority over overlapping comments. The markup diagnostic reads all
  pages. `issue-5329` passes on both engines after seeding the active settings
  file; annotation tooltips include authors when enabled (B26, B63).
- Annotation lists (command palette, Annotations view, a picked tool) load the editor only
  when the open's byte scan finds an annotation other than links and widgets, or the editor
  is already loaded. Files of 32 MiB or more aren't scanned and still load it; so may an
  encrypted file with object streams (E68, `ad-hoc-pdfium-palette-editor`). The same gate
  keeps annotation hit tests (the command palette or a context menu with the cursor on a
  page) from loading it (E69). A click on a page loads it only when PDFium's annotation
  rectangles (other than links, popups and widgets) contain the click (ADR-031).
- Applying redactions on a PDFium tab rewrites pages in the already loaded
  MuPDF editor and, as on MuPDF tabs, leaves the file unsaved and the step
  undoable. Until Save reloads the tab, PDFium draws, extracts text and lists
  elements of a page that an applied redaction step rewrote through the
  editor. Undo returns the page to PDFium (B17). During unsaved redactions,
  the command palette's page thumbnails render the live editor on both
  engines (B52). Printing captures an in-memory copy of the redacted PDF
  before rendering, so later Undo leaves the job's content intact (R11).
  If the copy cannot be created, printing fails. Save prepared signatures
  before printing a document with unsaved redactions.
  Which pages are redacted is derived from the undo
  journal on apply, undo, redo and save and read without the editor's lock,
  so other pages never wait for it; text extracted while a redaction changes
  a page is dropped, so search can't find redacted words, and redacted pages
  take recolor skip rects and the annotation switch from the editor (B53).
  Failed pages retain their marks, and a persistent warning identifies them;
  successful pages remain edited and undoable. Applying requires a journal (E37).
  The editor remains lazy until
  annotation work starts; ordinary PDF open and render are unchanged.
  `tests/ad-hoc-pdfium-redactions.ts` runs `redact-annotations.ts` in both
  engines; `ad-hoc-pdfium-redaction-undo` checks the black box, text, file and
  undo/redo in both, and `annot-undo-one-step`'s redaction part passes on both.
- Document-level JavaScript runs in PDFium documents through the hidden MuPDF
  editor when enabled. Neither engine supports editing XFA forms; PDFium shows
  them read-only and reports XFA in Unsupported Features, matching MuPDF's
  read-only fallback.
  Document Properties lists the ones a document uses ("Unsupported
  Features"; empty for most papers), checked by
  `tests/ad-hoc-pdfium-unsupported.ts`. PDFium documents no longer show it as
  a notification on every load. Signed PDFium documents use the hidden MuPDF
  editor for verification text and certificate details in Document Properties.
  PDFium's signature count and nonempty signature contents gate that load;
  ordinary PDFs and unsigned signature fields stay on PDFium alone.
  Signed PDFium tabs also show validation status, the Signatures sidebar and
  `CmdShowSignatures`; signed contents gate this load too.
  Sign Document and signature-field clicks use the lazy MuPDF editor to sign,
  certify and save incrementally, then reopen the result in PDFium while
  retaining the view state. Unsaved annotation and form edits share that save.
  Failed preparation restores the prior document and pending signatures;
  canceling or failing the later save retains the prepared signature (E28).
  Undo removes a prepared signature and its signer; Redo cannot restore it (E40).
  See [signing and Undo](architecture.md#署名の保存と-undo).
- A form field value or widget appearance stream over 1 MiB is not read on PDFium
  tabs: the field counts as filled and is not highlighted (E54).
- Form field widgets are displayed and printed. `FPDF_ANNOT` draws every
  annotation except widgets, so form fields used to be blank; documents with
  an AcroForm now get a form handle and `FPDF_FFLDraw` after each render
  (`ad-hoc-pdfium`: 9600 widget pixels on screen and in print, as MuPDF). For
  fields without an appearance (`NeedAppearances`) PDFium builds its own, as in
  Chrome: its checkmark glyph and a combo box arrow differ from MuPDF's. When
  the field's default-resources font has no `/Encoding`, PDFium drops the
  accents of Latin-1 letters such as Í and Ý (`issue-5404`); with
  `/WinAnsiEncoding` they render. Such pages are not routed to MuPDF, since
  widgets keep PDFium's appearances until the editor loads (B72). Fields
  can be filled through the hidden MuPDF editor, which loads on the first
  click on a field or edit only when PDFium reports an AcroForm.
  `HighlightFormFields` and the hover cursor (I-beam or hand, by MuPDF's
  smallest-widget and read-only rules) read fields with PDFium's form API until
  then, so painting, hovering and clicking off fields do not load it
  (`tests/ad-hoc-pdfium-form-highlight.ts`,
  `tests/ad-hoc-pdfium-form-hover.ts`). Once loaded, MuPDF draws widgets
  over PDFium's page instead of PDFium's widget pass, so edited values do not
  show stale appearances. Text, choice, checkbox and radio edits use MuPDF's
  existing incremental save and undo paths. `tests/issue-6240.ts` checks
  buttons and saving; `tests/ad-hoc-pdfium-forms.ts` checks text and choice
  values, view/print rendering and saved copies in both engines. XFA remains
  unsupported; signing uses the same lazy MuPDF editor for PDFium documents.
  PDFium draws untouched widgets. The first click on a field loads the hidden
  MuPDF editor, whose widgets replace PDFium's widget pass after an edit;
  documents without forms keep the PDFium-only open and render path. Its
  existing edit, undo and incremental save paths handle text, choice and
  button fields. `EngineMupdf::FinishLoading()` enables form JavaScript in that
  editor under the same `DisableJavaScript` setting as a MuPDF document, with
  no separate PDFium script runner. A calculated value survives save and
  reopen in both engines (`tests/ad-hoc-pdfium-form-js.ts`). PDFium checks the
  document's JavaScript action count on open and loads the editor only when it
  is nonzero and JavaScript is enabled. This runs document scripts before the
  first page render; its widgets then show any initialized values. Loading on
  open avoids a second render and lets scripts affect the initial view. PDFs
  without document scripts and runs with `DisableJavaScript` keep the
  PDFium-only open path. `tests/ad-hoc-pdfium-document-js.ts` checks both
  engines, the setting, initialized widget rendering and the no-script path.
- PDFium's attachment count gates loading the hidden MuPDF editor when the TOC
  is first requested. Its attachment entries are copied after PDFium's
  bookmarks; the same editor supplies bytes to Open/Save Attachment. This
  keeps ordinary PDF opens and renders on PDFium alone and avoids PDFium's
  whole-document save. A page-link query checks PDFium annotation subtypes and
  reads FileAttachment links from that editor only when the page has one. The
  editor's quick page load avoids text extraction.
  The copied entries keep MuPDF's attachment numbers, which Open/Save
  Attachment use (they were -1 after upstream moved them out of the page
  number). `tests/ad-hoc-pdfium-unsupported.ts` checks the list against MuPDF;
  `tests/embedded-image-attachment.ts` opens a page attachment in both engines.
- Document Properties and the page info bar read the PDF version from PDFium
  (`FPDF_GetFileVersion`, with MuPDF's AES-256 extension levels); the bar's
  Encrypted and Signed come from PDFium's password and signature checks,
  without the editor (`issue-6494`).
- Document Properties parses PDFium's `CreationDate` and `ModDate` as PDF
  dates, including their time zones, matching MuPDF
  (`tests/ad-hoc-pdfium-dates.ts`). Missing Info properties fall back to the
  lazy MuPDF editor when the file has Catalog XMP metadata. Info values win.
  `xmp-properties` checks both engines; a generated XMP document is in the
  quick SolokPDF CI checks.

## PDF tools

- D14 supports Save Trimmed Pages As on PDFium tabs through the lazy editor,
  including unsaved annotations and encrypted input. Each page gets its shown
  CropBox. Content outside the box remains in the PDF, and applied redactions
  discard obsolete streams. Extract Pages and Delete Pages keep encryption.
  Convert to Images renders through PDFium and uses the editor for pages with
  applied, unsaved redactions.
  `ad-hoc-pdfium-d14` covers plain and AES-256 inputs; `issue-6520` checks
  saved page geometry. The editor records a disk version for retained input
  only when those bytes still match the file, so encrypted tools can reuse
  the unlocked key without accepting a changed source.

- Tool dialogs stay attached to the tab that opened them. Convert to Images
  captures that tab's pages and rotation at the start. The source window's
  controls are disabled during background export. Cancel closes the dialog and
  stops after any write in progress. Documents with multiple chapters export
  synchronously to keep page numbers stable while pagination can change.
  After closing or reloading the source before starting an export, reopen the
  tool. Bake, page extraction and the other file-tool dialogs commit pending
  form and annotation input in their source PDF before taking focus.

- PDF tools accept a PDFium tab. The viewer stays in PDFium while MuPDF's
  existing file tools perform bake, compression, page extraction/deletion,
  encryption/decryption, merge, text extraction and scripts on demand. Merge
  includes unsaved edits from the tab that opened the tool and reads added
  files from disk. Bake, Compress, Decompress, Encrypt, Decrypt, Extract Text,
  Extract Pages and Delete Pages use the open PDF's unsaved edits, including
  applied redactions. File tools open or reload their output through the normal
  PDFium path. View rotation changes the presentation of the open document.
  `tests/pdf-tools-encrypted.ts`, `tests/ad-hoc-pdfium-tools.ts`,
  `merge-struct-parents.ts`, `tool-merge.ts` and `pdf-script.ts` cover these paths.

- Bake, Compress, Decompress, Encrypt, Decrypt, Extract Pages, Delete Pages and
  text export publish completed files. A failed export leaves existing output in
  place. Extract Pages and Merge remove temporary copies of edited inputs on
  both success and failure.

### Decrypt PDF

Open the encrypted PDF in either engine, then choose **Tools → PDF Operations
→ Decrypt PDF** or find **Decrypt PDF** in the command palette. PDFium opens the
source with a password, including one it remembered. MuPDF can also use the
decryption key remembered in file history. The tool uses the unlocked tab's
credentials. If the source changed on disk, reopen it before decrypting.

Decrypt PDF writes an unencrypted copy that opens without a password and
includes the tab's committed edits, including applied redactions. Bake,
Compress, Decompress, Extract Pages and Delete Pages retain the source PDF's
encryption. [Remembered-key test](../../tests/pdf-decrypt-remembered-key.ts) ·
[Encrypted tool outputs](../../tests/pdf-tools-encrypted.ts)

## Printing

- Print **bitmap generation** passed. PDFium tabs read `/ViewerPreferences`
  print defaults through an on-demand MuPDF query, without loading the editor
  (`tests/ad-hoc-pdfium-print-prefs.ts` checks all four values on both
  engines). After Apply Redactions and before Save, print renders the
  redacted document from the editor, not the file (B52,
  `ad-hoc-pdfium-redaction-undo`). Physical printers, print dialogs, spooler
  behavior and export
  workflows were not comprehensively tested.

## Sessions, memory and robustness

- Two-document Tab Groups and normal-session paths persisted across restart.
  `tests/ad-hoc-pdfium-view-state.ts` restores page, zoom and scroll from the
  session and from file history; both engines save identical values (scroll
  within 0.2 pt of the seed).
  `ad-hoc-pdfium-leak` cycles two PDF tabs through open, scroll, zoom, search,
  tab switch and close. A 2-minute local run completed 147 cycles and 12 idle
  samples: Private Bytes 113.1–126.7 MiB (last 115.7), handles 686→680,
  GDI 225–226. The sustained-trend thresholds passed. `--minutes=N` extends
  the duration; hours-long runtime has not been measured (E2).
- `tests/ad-hoc-pdfium-fuzz.ts` mutates a seed covering every link action,
  outline view, named destinations, page labels, boxes/rotation and rotated
  text (plus corpus PDFs when present) at byte and token level (extreme
  numbers, swapped keywords, dangling/cyclic references), then renders each
  input and reads its links, outline and text in one Debug app, flagging a
  crash or a 20 s hang. 1,150 inputs (seeds 1 and 2) found none; most still
  reached rendering, links and the outline. Debug only: no ASan build of
  PDFium or the app, so silent memory errors aren't caught (E3 dropped:
  prebuilt PDFium isn't ASan). A passing close
  stress check is not an exhaustive proof against races.
- Crash dumps are written by a helper process started with the app (the same
  exe with `-crash-dump-helper`), so a thread stopped inside the loader no
  longer hangs a crash (E102). Each instance has one more `SumatraPDF.exe`
  process. The E102 Debug build used 5.1 MB private and 13.5 MB working set
  for the helper.
- The helper saves the primary dump before the app builds the crash report
  (E116). A completed report can add the usual embedded comment and upload
  the dump. The fatal handler allows up to 10 seconds for helper startup,
  30 seconds for the primary dump and 8 seconds for reporting, including the
  crash dialog. The app terminates when reporting finishes or its time expires.
  The helper enforces the deadline if its dump writer suspends the app.
  If the helper is unavailable, the report worker attempts a smaller in-process
  dump with the faulting thread, its exception and registers. It avoids
  DbgHelp's thread suspension and DLL loading. A very early crash may precede
  worker readiness, and unavailable storage can prevent writing any dump.

## Tests and CI

Hosted results apply to their recorded revisions. See the [validation summary](README.md#status)
for current coverage.

Control connections allow 30 seconds, scaled for ASan. Startup timeouts capture
diagnostics; the old timeout cause remains unknown. The palette helper locates
its edit through control state without requiring foreground focus. B71's
tab-view check waits for a stable view before comparing tab switches within
one point. Follow [testing.md](testing.md) for local runs and desktop constraints.

- B65 saves each tab's view state when a window close is accepted. The CI runner
  reports app processes left by each test. `pdf-edit-toolbar-interaction` logs
  its actual DPI through `TestDpi`.
- B58 sizes thumbnail tests explicitly, compares tab widths within the same
  layout and keeps click-away points within the canvas. The narrow-window tab
  check is `issue-6464`'s tab layout test. B59 gives controlled tests a
  process-local cursor position; message-driven tests no longer move the
  system pointer.
  B60 makes all Win32 test launches DPI aware, updates the TOC palette prefix
  to `%`, and checks every visible caption button against the app's child-window
  stacking rather than desktop window occlusion.
  B63 opens the annotation fixture after setting that cursor, keeps PDFium
  hover off the editor. The B59 test's mouse-leave check, which needed the
  real pointer over the window and never ran in CI, was removed.
  `issue-6269` and `drag-out-attachment-tab` now use the test cursor and
  window messages; neither moves the real pointer. `issue-6269` checks the
  UI thread's focus and active window around Copy in the background. In CI or
  with `SOLOKPDF_REAL_DESKTOP=1`, it activates only its test frame and probes
  the WA_INACTIVE popup path. Its process-local Copy sink leaves the owner's
  clipboard untouched. `issue-3472`, `issue-6045`, and `ad-hoc-4600-*`
  still set foreground. Ng/mac `moveTestCursor()` still moves the real pointer.
  See [testing.md](testing.md).
- B68 opens `-for-testing` windows behind other windows without activation.
  A visible-desktop check covers three launches. Hidden runs rely on auditing
  activation calls; static lint limits tests that move the system pointer or
  activate a window. The B59 cursor test no longer
  compares the real pointer during clicks or override clearing.
- B69 runs local app tests on a unique hidden desktop. The runner suppresses
  inherited crash UI, relays bounded output, and ends the process tree on
  timeout or Ctrl+C. Test-mode shell launches are blocked. Two keyboard tests
  activate only in the runner, CI or with explicit opt-in, then wait for focus.
  Foreground and screen-pixel checks still need the visible input desktop;
  see [testing.md](testing.md). B67 keeps test clipboard data in the app process,
  including Markdown browser Copy; browser Paste is blocked in test mode.
- `toolbar-hover-dropdown` passes on both engines, locally and in hosted CI
  (runs 41627802937, 41627807442), so the full suite runs it again.
  With the original PDF fixture, both engines display upright RTL toast text.
  `PrintWindow` with `PW_RENDERFULLCONTENT` captured a clipped strip on both;
  its stray bars triggered the PDFium failure. B37 paints toast content for
  `WM_PRINTCLIENT`, and standard `PrintWindow` capture passes locally on both
  engines without reading displayed pixels; it also passes in SolokPDF CI.
- `shape-annotation-placement` passed on both engines in hosted CI run
  41349548951 (B39).
- The baseline clipboard test failure was fixed with per-read opens and
  retries; the unit suite passed 11 consecutive runs.
- GitHub Actions CI builds SolokPDF debug on pushes and PRs to `solokpdf-dev`.
  It runs unit tests and selected PDFium, Vim, count-prefix, and update-check
  tests. Pushes and manual runs also build the release ZIP in parallel with
  debug (D1); the ZIP is kept as an Actions artifact for 14 days. No upload
  secrets are used.
- The full-suite workflow runs weekly on Monday at 02:00 JST with separate
  PDFium and MuPDF jobs; manual runs still accept an engine and test filter
  (D4). `run-github-ci.ts` skips the by-design PDFium gaps (`issue-5937`,
  `issue-6361`, `issue-3731`; unless `SOLOKPDF_ENGINE=mupdf`). A failing
  run needs triage to distinguish app regressions from test or runner failures (B50).
  Per-test timeouts cut off hangs. The suite takes about 25 minutes per engine.
  Both engines passed in run 41349548951.
