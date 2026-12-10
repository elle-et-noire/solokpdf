# SolokPDF features

Behavior SolokPDF adds to or changes from SumatraPDF. PDF engine behavior is in
[limitations.md](limitations.md).

## Windows menus

The menu bar is File, View, Go To, Favorites, Tools, Settings and Help.
Debug and prerelease builds also show Debug.

- File starts with **Open…**, which opens the default picker. Change the default
  under Settings. File groups other ways to open a document, external viewers
  and email, and file management. **Properties** is in File and **Show in
  folder** is under **File → File Management**.
- View puts page layouts, fit width, fit page, rotation and fullscreen at the
  top level, along with Outline (upstream: Bookmarks; ADR-029) and
  Thumbnails. Other magnifications are under Zoom. Page Display contains reading and page options, including
  trimming and restoring the whole-page view. Window Layout
  contains other sidebar and toolbar controls. Outline titles wrap by default.
- The default toolbar follows Zotero 7's reader (ADR-029): one row with a left
  group (sidebar | zoom out, zoom in, toggle zoom | page view, read aloud |
  page arrows and page box), the annotation tools centered, and
  a right group (Open, Print | search, AI Chat). Icons are Lucide's, drawn
  as Obsidian draws them: a 1.75-unit stroke at 20 DIP, muted at rest and in
  the text color when hovered. Cells are 40 DIP square with a 32 DIP hover
  fill, and thin lines separate the groups' parts. The sidebar and AI Chat buttons show whether
  their panel is open; Page View is a drop-down of page layouts and
  rotation. In a narrow window Print, Open, read aloud, page view, toggle
  zoom, AI Chat, zoom, the page arrows and finally the sidebar button make
  room; the page box, search and the tools' ⌄ stay. Go To offers history Back and
  Forward.
  Custom toolbars keep upstream's look and can wrap onto additional rows;
  `ToolbarCustomLayout` also takes `PageView` and `Spacer` (a flexible gap),
  and a layout with spacers takes the default's look and stays on one row.
- Outside a document page, the canvas context menu offers zoom and page layout.
  On a page, **Select Page Text** selects the clicked page, including the other
  page of a spread. The **Select Current Page** shortcut uses the active page.
  The context menu offers **Count Words** only when there is a selection.
- The canvas menu leads with text or image selection actions when opened over
  the selection. The Menu key and Shift+F10 use the selected text or region
  and otherwise the active page. The context menu can follow links, open or
  save attachments, and edit or delete the annotation under the pointer.
- **File → Tabs** and the tab bar's blank space offer tab groups, New Tab
  and reopening closed documents. A document tab's menu also offers moving,
  reloading and renaming that tab. **View → Window Layout** includes sidebar
  views and the app-wide scrollbar settings.
- Home rows offer opening the selected file in a new tab or window, copying its
  path, and separate history and disk removal commands. The blank-space menu
  changes the view, sort order and reading progress display. Search file
  history in Home. Open Home with Ctrl+T, the tab bar's **+**, or
  **File → Tabs → New Tab**. Ctrl+Shift+T reopens the last closed document.
- On an empty Home, **Open…** is the primary action. File search and the view
  buttons appear when history has entries. A search with no matches keeps
  its query and view buttons.
- Home keeps the toolbar row but shows only the buttons that work without a
  document, such as the sidebar and Open; the page box, page arrows,
  zoom and search are hidden rather than disabled (ADR-031) and keep their
  places, so switching between Home and a document doesn't move anything.
- Tools starts with Command Palette. It also contains Selection, Read Aloud,
  PDF Operations and Measurement. **Save Trimmed Pages As…**
  is under **Tools → PDF Operations**. The palette offers hex view and either
  file picker for one-time use.
- **AI Chat** in the menu bar opens or closes the conversation panel
  (`CmdToggleAIChat`). The panel has no header (ADR-039): it starts with the
  provider, then the conversation, whose drop-down alone shows its title. A chat
  stays open as you switch or close PDF tabs and works from Home. Its buttons
  run commands a key can run too: `CmdAIChatFocusInput`,
  `CmdAIChatNewConversation`, `CmdAIChatAddPdf` (the **+** menu, below the
  button), `CmdAIChatSend`, `CmdAIChatStop`, `CmdAIChatRename` (Rename, or
  Save while renaming), `CmdAIChatDetails` and `CmdAIChatPickModel` (opens the
  model list). Each opens the panel first.
- Other buttons run commands too, so a key does what the click does:
  auto-scroll's Pause, Reverse and Stop (`CmdAutoScrollPause`,
  `CmdAutoScrollReverse`, `CmdToggleAutomaticallyScroll`), Read Aloud's Pause
  and Stop, the signature bar's panel button (`CmdShowSignatures`), the
  annotation toolbar's Delete (`CmdDeleteAnnotation`, which then takes the
  selected annotation), the find bar's ✕ (`CmdCloseFindBar`) and Settings'
  **Configure Restricted Use...** and **Help** (`CmdSettingsHelp`).
  `CmdCloseNotification` closes the top notification.
- Notifications stack down from the top-right of the document area, as in
  Obsidian, clear of the toolbar, the AI chat input and an overlay scrollbar
  (mirrored for right-to-left UI). Upstream used the top-left, bottom-left or
  bottom-right corner per kind. Progress and status bars stay along the
  bottom edge.
- A conversation without a sent question shows in the drop-down only while
  a panel shows it, as "New conversation", and is not saved. Leaving it
  discards it with its PDFs; its input text and images go to the next new
  conversation. **New conversation** on it keeps it.
- **+** below the input adds an open PDF to the next question. Each PDF gets
  one row above the input: its name, then icon toggles for **Path** (link),
  **Page no.** (#), **Text** and **Image**, and **×** to remove it. A toggle
  shows the accent fill when on; its tooltip reads, e.g., "Text: on". Path
  appears only with CLI providers and Image only with Codex and Claude Code.
  While Page no., Text or Image is on, a page range field sits before the
  toggles; empty means the page shown when it was added. Past four PDFs the
  rows scroll with the wheel. Tab reaches each toggle and ×, and Space
  toggles. Screen readers get each row's name, toggles, ×, + and Send/Stop. With a CLI provider, a new PDF sends only
  its **Path**; one with unsaved annotations or not on disk starts with
  **Page no.** and **Text** instead. Adding the same PDF again keeps its choices. If a selected
  PDF closes or changes, its name's tooltip says so; choose it again or remove
  it. Chat keeps the draft. Clicking a citation takes you to the cited PDF and
  page when that version is available. A PDF sent by path is told to cite
  pages by path and page number, so those citations work too.
- **Text** goes to Codex and Claude Code as a file: each PDF's selected pages,
  every page after a `--- page 12 ---` line, saved in the conversation's
  folder; the chat says, e.g., "Text of pages 1–43 saved for the AI
  (gk-handwave.txt)." Only a 50 MB safety cap applies. Custom AI gets the text
  in the message, up to 128 KiB; Grok and Antigravity up to 32,000 bytes,
  since their question travels on a command line. The chat names pages left
  out.
- A reply's link to a local PDF (`file:///C:/…/x.pdf#page=3`, a Markdown link
  to `C:\…\x.pdf`, `#nameddest=…`) or citation of one not attached opens it in
  SolokPDF, switching to its tab if open, at that page. Other local files and
  network paths stay text; nothing is run. A missing PDF shows an error.
- A message's copy button, and Ctrl+C or Copy on selected chat text, copy
  Markdown source: formulas and citations as written, not their rendering.
  Part of one paragraph copies without heading or quote markers.
- Send (arrow) and Stop (square) sit inside the input at its bottom-right.
  The text wraps before the button.
- `CustomAI.IncludeCurrentPage` selects **Text** by default when adding a PDF
  to a Custom AI question.
- **Details…** shows the selected attachments, permissions, and CLI working
  folder. Each new conversation has its own working folder by default.
- Codex has an approval drop-down beside its Sandbox (ADR-040): **Never ask**
  (default) or **Ask on request**. With Ask on request, when Codex wants to run
  something outside its sandbox, such as reading a PDF under
  `\\wsl.localhost`, the chat shows the request with **Allow once** and
  **Deny**; the reply waits. Esc denies; Stop cancels. Without the app-server
  (exec fallback) Codex can't ask and the chat says so.
- `CodexBuild.WindowsSandbox` picks how Codex sandboxes commands on Windows:
  `elevated`, `unelevated` or `mxc`; empty follows Codex's `config.toml`.
  Details… shows the mode. No mode lets the sandbox read `\\wsl.localhost`;
  use Ask on request for that.
- **Check Codex access** (`CmdAIChatCheckCodexAccess`, also a Details… button
  with Codex) runs `whoami`, `wsl -l -v` and a read of the shown PDF in
  Codex's sandbox with the chat's settings, then shows what each returned.
- Claude Code runs without the `PATH` folders that hold `pdftoppm`: with it,
  Claude's Read reports unencrypted PDFs as password-protected. Other tools in
  those folders, such as TeX Live's, are unavailable to Claude.
- With Codex or Claude Code, paste a screenshot or copied bitmap into the
  chat input with Ctrl+V. The attachment count appears above the input, where
  you can remove the last image. Each message accepts up to four pasted images,
  up to 3 MiB each, within the 12 MiB budget shared with PDF page images.
  Sending images with an empty question asks the provider to describe them.
- Help opens the in-app keyboard shortcuts dialog or the SolokPDF manual
  (ADR-045), embedded from `docs/solokpdf/manual`. F1 opens Keyboard
  Shortcuts. Links to upstream manual pages, from Home tips, notifications and
  dialogs, open the matching SolokPDF page; without WebView2 the page opens on
  GitHub. About links to the manual and to the upstream website.
- The Ctrl+Tab switcher opens with the list of tabs. It loads document
  annotations when you change its `@` query to an annotation search with `*`.
- Convert to Images runs in the background for PDFs and reports how many
  images were saved and which pages failed. Cancel stops the remaining work.
  Images already saved remain on disk.
- Right-click selected text for Copy and Highlight, a web link for Copy Link
  Address, or an image for Copy Image and Save Image. Page favorites, annotations
  and cursor-based reading stay on the page menu. A selection takes priority
  when the clicked point is also on a link or image.
- Right-click a tab to close, duplicate or locate it. Close Multiple Tabs
  groups the bulk actions. The outline menu starts with chapter or embedded
  file actions when available. On Home, Remove From History and Delete File are
  separate actions. Right-click a Home entry for its file actions. The keyboard
  context menu opens beside the selected entry.
- In the Favorites sidebar and tab, right-click a favorite to go to its
  saved position, open it in a new tab, edit it or remove it. The Menu key
  and Shift+F10 use the selected row. A document group can be expanded,
  collapsed or removed in full. Right-click blank space to sort by name,
  clear the search or open Edit Favorites.
- The sidebar thumbnails and thumbnail navigation share a page menu. Right-click
  a thumbnail to go to its page, add or remove its favorite, save the page as an
  image, or start PDF extraction with that page prefilled. The Menu key and
  Shift+F10 use the selected thumbnail. Blank space offers **Close**. The menu
  applies disk, copy and preference permissions and the extraction tool's format
  and page-count limits.
- Right-click a sidebar header to switch to an available view or toggle sidebar
  auto-hide. The header also offers the current view's settings. The header has
  no close button (ADR-032): the toolbar's sidebar button and the shown view's
  command (F12 for the Outline) hide the sidebar, the tab strip's ✕ closes the
  Favorites tab. Upstream had a ✕ and a
  **Close** item.
- The Outline search field is hidden until asked for, as in Zotero (ADR-032).
  The magnifier at the header's top right, shown while the Outline is, shows
  and focuses it and stays on; clicking it again hides it. **Search Outline**
  in the outline menu shows it too. Esc in the field clears its text first and
  hides it when empty, the keyboard returning to the outline; Esc in the
  outline hides it. Hiding clears the filter, and another view or document
  starts with it hidden. Upstream always showed the field. The magnifier runs
  `CmdToggleOutlineSearch` (Outline: Search, Ctrl+Shift+O), which a key can
  run from any view.
- Default keys for the panels, free of other defaults and of Windows'
  shortcuts: Ctrl+Shift+O Outline: Search, Ctrl+Shift+F Find: Toggle Find
  Window, Ctrl+Shift+B Toggle Sidebar, Ctrl+Shift+A AI Chat. Upstream had
  none for them.
- The sidebar is one panel (ADR-031). Its view icons and the Outline,
  Thumbnails, Annotations, Favorites, Signatures and Layers commands switch what it shows;
  the command of the shown view closes it. Upstream stacks up to three panels.
  Settings saved with stacked panels open each document of the next session
  with one view: its own if shown, else the old bottom panel's. `ShowFavorites`,
  `SidebarBottomView`, `ShowSidebarMiddle`, `TocDy` and `SidebarMiddleDy` are
  then reset. Home shows only Favorites, with or without a Home tab; Favorites
  shown when the last document closes stay shown on Home.
  **Change Scrollbars (App-wide)** opens the shared setting for the document
  canvas, app-controlled lists and the AI chat transcript.
- Right-click a signature for its properties and, when available, its signer's
  certificate. In MuPDF, right-click an unlocked layer to show or hide it.
  Restore default visibility from the Layers header or list. The Menu key and
  Shift+F10 use the selected row.
- Right-click toolbar buttons with a drop-down to open it. Right-click a
  custom color swatch for **Remove this color**.
- The main toolbar's blank area opens its display, position, size and button
  settings. The selection toolbar also offers visibility and button settings.
- The selection toolbar shows Copy and a dot per highlight color
  (`Annotations.PresetColors`), as Zotero does. One click on a dot highlights
  the selection in that color and makes it the highlight color, as picking it
  in the toolbar's color drop-down does; each dot is named for screen readers
  ("Highlight: Yellow"). Translate, Read Aloud, Underline, Squiggly, Strike Out
  and the text note are under its ⌄ menu. Upstream shows every action as a
  button. A `SelectionToolbarLayout` lists exactly its buttons; `Colors` there
  places the dots.
- The compact find bar's menu offers search history, search options and the
  floating Find window (`CmdToggleFindWindow`, which the window's dock button
  runs too). Right-click a match there to go to it or copy its excerpt.
  The bar groups the query, count, match arrows and window button. Switching
  between the bar and window keeps the query and matches. It is a flyout
  below the toolbar's search button, right-aligned to it,
  and the button stays pressed while it is open (ADR-029); it used to sit on
  the toolbar row, where it covered the AI Chat panel's top. Without the
  toolbar it goes at the window's top right.
- Annotating has no mode (ADR-031; upstream: Edit PDF). The
  annotation tools are in the toolbar row whenever the document takes
  annotations, and picking one starts placing it. They never add a row, so
  starting or ending an edit doesn't move the sidebar or the document. They
  group markup and notes, then a color button: a disc of the color the tool
  in use makes annotations in, whose drop-down sets it. Save shows while
  there are edits to save, and its tooltip names the document it writes to.
  Undo and Redo are Ctrl+Z and Ctrl+Shift+Z and in the command palette,
  not on the toolbar. Tools that don't fit go in a ⌄ drop-down, Save and the most used first. The tools take only
  the room the main buttons leave, except for the ⌄, which a main button
  makes room for when any tool is hidden, and for the tool being placed or,
  with none, Save, which main buttons give way to in ADR-013's order before
  any other tool goes in the ⌄. Shape tools are available under
  **Tools → Annotations → Shapes**.
- A click on an annotation selects it; a drag that starts on a highlight,
  underline, squiggly or strike-out selects text instead. Shapes, notes,
  stamps and ink are selected and moved by a drag. Over a link, the click
  goes to the annotation and Ctrl+click follows the link. With one selected,
  a click on another annotation selects it and a click elsewhere only
  deselects. Esc drops the tool being placed or deselects the annotation;
  only an Esc with neither quits under EscToExit. A new annotation is selected, except markup made from
  selected text without Shift+A. Whether an annotation is under the click
  comes from PDFium, so a click elsewhere doesn't load the MuPDF editor;
  before it loads, hover outlines an annotation and shows the hand from the
  same bounds. There is no hover card; Show Comment in an annotation's context menu
  opens its comment. `CmdToggleEditPDF` does nothing, and settings,
  shortcuts and toolbar layouts naming it still load.
- While a tool is being placed its button shows selected; clicking it again,
  like Esc, ends the placement. The other tools and their color drop-downs
  stay disabled until then, so a click can't act mid-placement.
- Annotation context menus keep the clicked annotation as their target. The
  Annotations view offers **Go to Annotation Page** and **Copy Marked Text**
  and shows how many selected annotations will be deleted.
- Annotations are listed in the sidebar's Annotations view (ADR-038), as in
  Zotero; upstream shows a floating Annotations window. One card per
  annotation, in reading order, shows its color, type, page, marked text (up
  to 3 lines) and comment. A click selects the annotation and goes to it; a
  click on the comment (or F2) edits it in place: Enter or leaving commits,
  Shift+Enter adds a line, Esc reverts, and Undo takes it back. The search
  matches comments and marked text and keeps the filter syntax (`:a=`, `:t=`,
  `:c+`); with two or more colors, color dots filter by color. Delete removes
  the selected cards. **Find Annotation** shows the view and focuses its
  search; with the search focused it hides the view. The view loads
  annotations only while shown, and reads marked text from the background
  text extraction.
- In Merge PDF, the page menu acts on the selected pages. Blank space offers
  Add Files, Paste and Select All when available. If the result includes pages
  from an encrypted PDF, **Save** and **Save As** require an encrypted starting
  PDF. Use **Encrypt PDF** on the starting document, then start the merge from
  the encrypted copy.
- The file navigator's row menu opens files in the current or a new tab,
  copies paths, shows files in Explorer or deletes them. The blank-area menu
  offers Refresh and Go Up.
- A tab-group row offers Restore and Delete. Settings rows offer Copy, Edit
  and Restore Default Value where applicable. Hotkeys rows offer Copy
  Shortcuts, Add Shortcut, Remove for each key and Restore Default Shortcuts.
- In Hex view, Copy Offset uses the clicked byte or the offset column's row
  start. Copy Visible Bytes copies the displayed bytes as hexadecimal text.
- WebView2 menus offer Copy for selected text and Open Link or Copy Link Address
  for links, subject to the app's permissions. Opening a link follows the
  document or manual's navigation rules. AI chat opens allowed links externally.

## Portable identity

SolokPDF disables upstream update checks, commands and settings UI. Existing
`CheckForUpdates` settings remain parseable but have no effect.

- `kAppName` and executable identity change only with `SOLOKPDF_PDFIUM`.
  The underlying upstream target name remains for a small build-system diff;
  the staging wrapper names the runnable application `SolokPDF.exe`.
- `SolokPDF-settings.txt`, local `SolokPDF` / `SolokPDF-data`, instance-map and
  DDE service names are separate. Existing settings are not migrated or overwritten.
- The frame, QuickLook agent class and mutex, QuickLook startup value, and
  preview logging key and directory also have SolokPDF names.
  `ad-hoc-solok-coexist` puts a fake SumatraPDF frame first and checks that
  reuse and DDE reach SolokPDF.
- About links to this repository's manual, limitations, source and licenses;
  its footer names the upstream SumatraPDF version with a link to upstream's
  website. Upstream's author's product promos are not shown.
- The default-app association works through `Applications\SolokPDF.exe`;
  installer behavior remains unvalidated.
- The installer uses SolokPDF CLSIDs for Explorer previews, thumbnails and
  search filters. **Replace existing handlers for selected features** permits
  changing the current handler for the selected options. Silent installs use
  `-replace-shell-handlers` with `-with-preview`, `-with-thumbnails` or
  `-with-filter` for the same choice. The option applies to the installation's
  registry scope.
- The installer and the uninstaller draw in the theme and UI font of the
  installed app's settings (`-appdata`'s if given), Theme = System following
  Windows, and never write that file (ADR-044). Their header is About's logo
  and name over the version; buttons, check boxes and the folder field are the
  dialogs' own; a failure shows in the warning colors, progress as a yellow
  bar, and Install draws Lucide's shield when installing needs elevation
  (before: upstream's yellow window with Impact letters and Windows' controls).
  logview draws in gui/'s system palette with the same controls and the
  dialogs' default font; it reads no settings.
- Copyright/license files remain unchanged. The package includes root notices,
  vendored license files and all PDFium `licenses/` texts plus the pin manifest.
  MuPDF and its AGPL obligations remain because the fallback/library remain.
- No binary, downloaded PDF, build cache, PDB or archive is added to Git.

## Upstream additions (D14)

The 2026-11-15 merge adds Save Trimmed Pages As, View As Hex, Custom AI chat
with an API endpoint, and Close Tabs of Missing Files. `KeepMissingSessionTabs`
controls missing session placeholders. The new views use the existing theme
colors; Settings stays on Ctrl+, with the single settings screen.

Per-build crash/log directories use the PE build ID under SolokPDF-data.
PDFium remains the default engine; ordinary text, rendering and thumbnails
keep using PDFium. See [PDF tools](limitations.md#pdf-tools) for exports.

## Network comics

Network RAR comics and CBX files above the memory limit use local copies keyed
by source path, size and write time. File information bypasses the network
attribute cache. Unchanged versions reuse a complete copy; a newer version
keeps a separate path so existing engines and Clones retain their input.

Copies remain private until copying finishes and source metadata is rechecked.
Metadata, copy or publication failures fall back to the source path. Changes
that preserve both size and write time are not detected. See the
[E30 results](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#e30-network-comic-cache-2026-11-10).

## Theme-colored icon

The app icon is SumatraPDF's (badge, band, "PDF") traced to vector paths in
`src/solokpdf/AppIcon.svg`: badge and band are a few cubics fitted to the
original outline, the letters rounded rects fitted to its text. Windows draw it
with GDI+ at each size in the document text color (`TextColor`), which the
theme already keeps readable on its title bar: band and badge as one shape, cut
by a 6-unit gap along the badge's upper-left edge (at least 1 px) and by "PDF",
so the title bar shows through both. The gap runs past the outline at both ends
and the cuts are multiplied out of the shape's coverage, so its ends are clean
cuts with no hairlines. Taskbar, Alt+Tab, About and dialogs follow;
windows update on a theme change, open dialogs keep their icon. The main
window's title bar shows no icon (ADR-024; upstream: the icon, whose click or
drag opened the system menu or moved the window): the menu button or menu bar starts at
its edge. Right-click the title bar or press Alt+Space for the system menu.
With the native caption (tabs off) Windows is told not to draw it. The big icon
(taskbar, Alt+Tab) sits on the taskbar, not the title bar, so it takes the
text color only where that shows there by contrast 3; else the canvas color,
else one pushed toward white or black. The taskbar's color comes from Windows'
personalization settings (light, dark, or the accent shade) and is re-read
when they change.

The exe's icon (Explorer, Start, shortcuts) can't follow the theme; it is the
same drawing in One Dark's text color. `tools/solokpdf/make-icon.py` generates it
(`src/solokpdf/SolokPDF.ico`) and the path data (`AppIconPaths.h`) from the SVG.

## Chrome-style tabs

Tabs follow Obsidian's (ADR-029): the active tab rises from the strip with
rounded top corners, a hovered one gets a soft rounded fill, and inactive
titles, the "+" and the ✕ are muted until hovered.

Ctrl+T opens a new Home tab like the "+" button, including when Home search has
focus. Ctrl+Shift+T still reopens the last closed file; plain T changes theme.

Home from "+", Ctrl+T or the Home command leaves the focus on its file list
(upstream focused the search box, which hid the selection outline).
Plain keys on Home run their shortcuts, such as T for the next theme. A search
starts by clicking the box, Ctrl+F, or `/` with Vim keys on (E90).
If the history has files and a search finds none, Home shows “No matching
files” in the results area and hides the general tip. Esc clears the search.

The Home history exposes its current results to Windows UI Automation in
both views. Item names include the folder so identical filenames can be
distinguished. UI Automation can select and open files and find the Open link.

`NoHomeTab` defaults to true: opening a file leaves no pinned Home tab behind.
Home from "+" or the Home command is replaced when a file opens from it. Set
`NoHomeTab = false` to keep the pinned Home tab.

Upstream drew the selected tab and the empty tab strip in the toolbar's color
and only unselected tabs as boxes, so the unselected ones stood out. As in
Chrome, the title bar, tab strip, caption buttons and window border now take
`InactiveTabBackgroundColor` (`ThemeTabStripColor`); unselected tabs merge into
it (a hovered one shows a faint box). The selected tab takes the surface below
it: the canvas, or the signature bar's color (its warning yellow or red too)
when that bar sits right below the strip, so the tab joins the document
(upstream: `ControlBackgroundColor`).
`ActiveTabBackgroundColor` now defaults to that; the built-in themes no longer
set it. Greeny's and Light Warm's `InactiveTabBackgroundColor` now sit
1.3 to 1.4 from the canvas, as the other themes' do (were 2.55 and 1.72). Every tab shows its close
button (upstream: the selected one only); non-selected tabs narrower than 100
DIP hide it, and the pinned Home tab has none. Hovered, the ✕ steps toward
the text color instead of turning
white on a red circle. Minimize, maximize and close are 46 DIP wide, as Windows
11 draws them (upstream: square, as tall as the caption). A hovered or pressed close
button's red reaches the window's top and outer edges, as in Windows 11
(upstream stopped 1–2 px short); those border pixels still resize.

The title bar's menu button, minimize, maximize or restore and close, the tabs'
✕ and "+" are toolbar icons
(ADR-024): 24-unit SVGs with a 1.75-unit stroke, Lucide's weight like the
toolbar's icons (ADR-029), muted at rest like them, at the toolbar's icon size
(`ToolbarSize` scaled by DPI, rounded up to 4 px), drawn through the toolbar's
renderer. Upstream drew each its own way (a hamburger of bars an eighth of the
caption tall, Segoe Fluent outlines, 2 px lines for the tab ✕), and SolokPDF
had 1 px pixel-grid window glyphs and a solid 2 px "+". The window glyphs are
as wide as the ✕ (12 units). The ✕ of notifications, Home thumbnails, Keyboard
Shortcuts and the signature bar is the same icon.

The menu bar beside the tabs takes the title bar color and `TextColor`; a
hovered or open menu takes the selected tab's color (`StripSelectedColor`).
The native menu bar above the tabs (tabs not in the title bar) follows the same rule in every theme except
high contrast; in an inactive window its text is `DarkerTextColor`, as Windows
mutes it, lifted to contrast 4.5 on the tab strip (or the text's own, if
lower; before: 3.4 in Gruvbox Light). Upstream let darkmodelib
draw it as a box in `ControlBackgroundColor` with `DarkerTextColor`, and left
the native one to Windows in the default theme.

The toolbar, the sidebar (every view, splitters included) and the AI Chat
panel, the chrome (`ThemeChromeColor`), take the canvas color, as the page and
its surroundings do, with no line between them and the document and no frame
or shadow around the page (ADR-028). From 2026-12-05 to 2026-12-06 (ADR-025)
they were a separate surface a step off the canvas with a 1 px line toward the
document; its `ChromeBackgroundColor` theme field is gone, and a custom theme
that still sets it loads with the key ignored. The panels' search fields and
AI Chat's inputs take
`ControlBackgroundColor` when the theme sets it, else the chrome
(`ThemeChromeFieldColor`); they and the Outline and Favorites trees have a
6×4 DIP margin (upstream: flush with the panel's edges). AI Chat's transcript
is the chrome (or the provider's `BgColor`) from its creation, before its page
loads (before: black until it loaded). The WebView shows once the page has
loaded, with its theme already in the page: WebView2 would otherwise show its
dark color-scheme canvas (#121212) while a dark Windows starts the page. A
hovered outline entry or favorite fills its row with the hover color below
(upstream: the Explorer theme's own hot face). The Signatures and Layers lists
take the chrome too (upstream: `ControlBackgroundColor`). A layer's check box or
radio button is the chrome's own, dimmed when the layer is locked (before: a
13 DIP outline in the text color). Muted texts are lifted to stay readable
on the chrome as on dialogs. The signature bar below the toolbar is chrome
too (upstream: `ControlBackgroundColor`). The compact find bar takes the
raised color (upstream: `ControlBackgroundColor`).

The page and chapter boxes, the panels' search fields, the find bar's field and
AI Chat's fields, drop-downs and buttons share one look (ADR-024,
`ChromeCtrl.h`): a line of the UI font plus 4 DIP above and below, text 6 DIP
from the edge (buttons 12), a 1 DIP outline (`ThemeCtrlEdgeOn`: `EdgeColor`
mixed toward the text until contrast 1.5 with the surface) with 4 DIP corners.
Under the mouse a field's outline turns the hover edge, a drop-down or
button takes the hover gray step, pressed the pressed step; keyboard focus is a
2 DIP ring in the accent; disabled takes the disabled outline and text. The
redrawn dialogs' and Save Image's buttons are these buttons on the dialog
color; the default action, which Enter clicks, is filled in the text color
with the field color's text, a step lighter or darker under the mouse (before:
their own filled, outlined and outline-less ghost buttons). A
drop-down's arrow is the toolbar's chevron icon, and its whole 20 DIP arrow
area opens the list (before: a 2 px line at 150%, and an editable one opened
only from the narrower native button). They
sit on the chrome, or on the raised color in the floating find bar. Toolbar
buttons and groups, and AI Chat's controls and rows, are 4 DIP apart. An
icon-only button's hover or selected fill keeps at least 4 DIP around the icon
(Home's view buttons, AI Chat's PDF toggles and ×; before: 0 and 2 DIP). A button
narrower than its label, as in a narrow wrap row, ends it in "…" instead of
clipping it. Labels, buttons, tabs, tree rows, drop-downs, toolbar menu rows
and notifications are laid out at the width gdiplus draws their text
(`MeasureLabel`), so one at its own width shows whole (before: gdi measured
it a few px narrower, and at 150% some got a spurious "…"). Tab and
Shift+Tab move through AI Chat's controls, its input included, as part of the
window's Tab ring (before: the input typed a tab). AI
Chat's input shows its scroll position as a 3 DIP mark in its frame instead of
a scroll bar: the wheel and keys scroll, dragging the mark scrolls with it and a click
above or below it pages. Upstream:
native boxes (white in Light), Windows' drop-downs and buttons, a classic scroll
bar, and a page box 2 px shorter than the outline's search box.

The filter fields of Settings (and its Hotkeys search), Zoom, Navigate
Files in Folder and the command palette, and
the Find window's box and page field take that look on their window's surface:
a dialog's color with its `EdgeColor` outline, the raised color in the command
palette (upstream: borderless; before: a 1 px border without hover or focus
ring, and the Find window's box native white in Light). Each outline is
`EdgeColor` mixed toward the text until contrast 1.5 with its surface
(`ThemeCtrlEdgeOn`; Nord's palette field was 1.41). Navigate Files in
Folder's path editor, the Measure window's fields and tool drop-down, the
Annotations view's search and the annotation note editor (raised, as its bar)
take it too (before: a native 1 px border). So do the drop-downs of Change
Theme, eBook Settings, Page Grid, the PDF tools, Sign Document, Translate,
Inverse Search, Save Image and Advanced Settings' value editor, which shows
its frame instead of the edit's underline (before: Windows' drop-downs). An
editable drop-down keeps its text inside the frame after a theme change
(before: darkmodelib's restyle moved it over the focus ring), and its height
(before: 2 DIP shorter than a field). Without the focus it shows no selection
(before: a resize or a new scale left its text highlighted). The other dialog fields (Page Grid, eBook
Settings, Sign Document, Add Favorite, Change Color, Open from URL, the
password prompt, Save Tab Group, the online API key, the PDF tools' and Save
Image's destination, Merge's page and PDF Script's arguments) take it too, as
tall as the drop-downs beside them (before: a bare field over a hairline).
The open list of these drop-downs and the chrome's has the field's fill, text
and outline color; the current item is in the selection color (ADR-026), the
one under the mouse or the keys in the hover step, both in rounded corners;
its scroll bar is an overlay one over the rows' far edge: a 4 DIP thumb in
the theme's thumb color, an 8 DIP thumb on its track while the mouse is on it.
A press above or below the thumb pages, dragging it scrolls, the wheel scrolls,
and none of them picks a row or closes the list (before: Windows' list, white
in Light, with a classic or darkmodelib scroll bar, then a classic bar's strip
with only its thumb painted and arrows that were blank).
The read-only boxes (the setting help of Configure Restricted Use and the
command palette) and the text viewers (PDF
Info, the outline, errors, fonts, render and cache info) are framed and padded
like a field on their surface, the palette's help aligned with its query
(before: a square 1 px line, or a native frame at the window's edges). Render
info now wraps its lines.
Go To Page's field, Change Language's search, and the multi-line panes of eBook
Settings (custom CSS), Translate (source and result), PDF Script (script and
output, which keeps the muted text), Document Properties and Signature
Properties are chrome fields on the dialog too; a pane that holds more lines
than it shows has the scroll mark in its frame (before: a bare field or a pane
without a frame, the panes with Windows' scroll bars). PDF Script's lines
don't wrap and scroll sideways with the caret, without a horizontal bar; a
pane with a line wider than it shows has a second 3 DIP mark in its frame's
bottom, as wide and as far right as the visible part, which drags and pages
like the vertical one (before: no sign of the hidden part).
In an RTL UI the vertical mark is on the field's left, where Windows puts an
RTL field's scroll bar (before: on the right, beside right-aligned text).
Check boxes and radio buttons in dialogs and AI Chat are the app's own: a
16 DIP box (a circle for a radio button) with the field's outline, fill and
hover edge when off, filled with the accent and a check mark or dot in the
field's color when on (ADR-026; black or white where the field's color
stands out less than 3:1). Keyboard focus, shown after keyboard use as in
Windows, turns the outline into the accent ring. The label is drawn as
Windows draws it, the mnemonic underlined after Alt (before: Windows' check
boxes in Light, darkmodelib's in Dark). So do the installer's.
Configure Restricted Use's rows show the same box, and its buttons take the
chrome's button look on the dialog (before: a 13 DIP outline with a drawn
check, and gray filled buttons).
So do the buttons of Measure (dialog surface), the manual's Back and Forward, AI Chat's PDF buttons (chrome) and
the background-response notification's button (raised). The manual's row
takes a new monitor's scale with its buttons (before: they kept the padding of
the monitor it opened on). So does every dialog with these buttons: on a
monitor with another scale its fonts, buttons, fields, lists and spacing scale
from the DPI they were made for, and the window takes Windows' suggested size,
grown if its content needs more (before: they kept the sizes of the monitor it
opened on). Configure Restricted Use and Measure, whose buttons came from the
generic factory, and dialog notes such as Restricted Use's do too (before:
they kept the monitor's sizes and font they opened with). A field's frame,
and any control's border or scroll bars, is repainted at its new size after
any resize (before: Page Grid's fields kept the frame of their old size). Controls a
dialog adds or draws later, such as PDF Script's argument rows, Merge's page
count, the PDF tools' source path and Document Properties' text, use its new
scale too (before: the font it opened with). Merge's page cells grow with it and
their thumbnails are rendered again for them (before: both kept the size of
the monitor it opened on).

The Windows outline tree uses the virtual sidebar control and follows the
document's `Scrollbars` setting. Long titles scroll horizontally by default.
`ShowTocPageNumbers` shows the document's page labels in an aligned column,
in the muted text color (`DarkerTextColor`, lifted to contrast 4.5 on the
row, or the text's own if lower) so they read as secondary to the titles
(ADR-024; upstream: the titles' color). A selected row's page number keeps
the selection's text color.
`TocWrapText` wraps long titles to the sidebar width. A wrapped title ends
4 DIP (the controls' gap, ADR-024) before the page-number column, and a word
wider than its room breaks between letters (upstream: a gap of about a row
height and a quarter, and a long word clipped). Rows are measured with the
renderer that draws them, so no line is cut off.
A narrow window narrows the sidebar (ADR-024): the document keeps 480 DIP,
or 3/5 of a window too narrow for that, and the sidebar may drop below its
150 DIP minimum to allow it. Wrapped titles take more lines. The AI Chat
panel sits beside the document while the document keeps 480 DIP and the
panel and a shown sidebar 150 DIP each; the two share what the document
leaves, in proportion to their widths. A narrower window puts the panel
under the document, across its full width, the sidebar staying on the left
(ADR-042, as Zotero does with its item pane). It goes back beside once the
window is 48 DIP wider than that, so a width at the edge doesn't flip it.
A horizontal splitter sets its height there, at least 160 DIP for it and for
the document, and for the panel no less than its controls need. Like the
vertical splitter it draws no line, only the resize cursor and the hover
color. The panel pads its controls 6 DIP from every edge in both places. It
keeps its draft, focus and transcript across the move, a transcript read to
its end staying at the end as the panel resizes. Before: both panels shared
the width, and in a window too narrow for both the one opened last stayed
and the other was hidden.
`SidebarDx`, `AIChatSidebarDx` and `AIChatPanelDy` keep the sizes the user
chose, which come back when the window grows. Upstream kept 200 px for the
document and saved the narrowed width as the new choice.
Search matches are filtered without highlighting the matched text.

The F12 outline row menu navigates to the clicked entry, copies its title
and offers actions for its destination. The Menu key and Shift+F10 use the
focused tree's selected row. Blank space offers whole-tree expansion, depth,
the current page's entry and search. Clearing an active search restores
the full tree. The row, blank space and header menus offer current-item
highlighting, page labels and title wrapping.

A hovered toolbar or sidebar button is filled with a gray step of its surface
(`ThemeHoverColorOn`); a toggled-on one (the shown sidebar view, the tool
being placed, the zoom mode) takes the accent's selection fill (ADR-026, see
[Selection colors](#selection-colors)) and keeps it under the mouse (upstream:
it took the hover color).

Toolbar buttons light up in a rounded box 2 DIP inside their neighbors and 4
DIP inside the bar's top and bottom (upstream: the full button, edge to edge).
The default toolbar's box is 32 DIP square, 4 DIP inside its 40 DIP cell
(ADR-029).

Splitters (sidebar, AI chat) take the panel's color, without upstream's
darker bar; it shows while hovered or dragged.

17 themes got a new strip color: one step darker than the toolbar (contrast at
least 1.18, OKLCH lightness step at most 0.11), taken from the theme's own
colors where one fits (Monokai and Gruvbox their page background, Latte and Ayu
their hover color, Gruvbox Light, Rose Pine Dawn, Sepia and GitHub Dark their
edge color, Purpy its notification background) and otherwise the toolbar's hue
darkened. Themes whose toolbar is too dark to go below (Dark, Nebula, Purpy,
Purpy Slate, GitHub Dark, Mocha, Macchiato, Tokyo Night, Ayu, Palenight) get a
lighter strip instead.

Where the strip nearly matches the canvas (contrast under 1.13), it takes the
nearest palette color instead, darker if one fits: `ControlBackgroundColor`
for Choco, Choco Navy, Purpy, Purpy Slate, Nord, Gruvbox, Night Owl and
Palenight, `NotificationBackgroundColor` for Solarized Dark and Monokai,
`EdgeColor` for Light Warm.

## Virtual sidebar trees

The outline and favorites use virtual trees by default in Debug and Release
since `3412a2174` (2026-11-09). The former opt-in switches have been removed.
Normal launches and `-for-testing` use the same control.

The virtual trees use the existing `TreeModel` and support `Scrollbars` modes
`windows`, `overlay`, `smart` and `hidden`, horizontal scrolling, filtering,
keyboard navigation, UI Automation and MSAA. The scroll area reaches the
document area's bottom, with 4 DIP padding below the last row.

As in Obsidian (ADR-029), rows are 10 DIP taller than their text (upstream: 6) and a hovered or selected row is a rounded fill. The panel's view tabs
are icons in rounded boxes, muted until hovered; the AI Chat panel has no
tab or title (ADR-039). Clicking a panel's shown tab focuses it,
as Obsidian's tab headers do.
`TocHighlightAllMatches = false` highlights only the current entry, as in 3.6
(upstream: every entry on the current page and its parents, always). With
it on, those entries get a 3-DIP accent bar at the row's leading edge,
half a line tall, in the selection outline's color; only the selected row
takes the selection fill (ADR-026; upstream and before: all of them took the
fill, so several rows looked selected).
To switch modes, right-click a row, blank space or the Outline header and
choose **Highlight Only the Current Item**. The checkmark follows the setting
in Advanced Settings and the `=` palette.
Always-visible overlay bars reserve room in the tree's viewport so a revealed
row or title stays clear of the bars.
Rows are measured when first shown, so collapsed branches of a large outline
cost nothing until expanded.
Expanders are Segoe Fluent Icons chevrons (Segoe MDL2 Assets on Windows 10):
`>` collapsed (`<` in RTL), `v` expanded, sized like upstream's Explorer
TreeView glyphs and centered in the expander cell (upstream's sit about 2 px
right of and below its center). They follow theme colors: the row's text
color, softened at rest and full on the hovered row (upstream: OS theme
glyphs in fixed grays). Without either font, Marlett triangles stand in.

See the [rollout results](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#virtual-sidebar-rollout-2026-11-09) and
[F2 acceptance record](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#virtual-sidebar-acceptance-2026-11-09).
Use the [test setup](testing.md#virtual-sidebar-trees) and
[physical check procedure](testing.md#physical-tree-checks) for rechecks.

## Selection colors

Home list rows, Home thumbnails and F12 page thumbnails show a selection as
in Windows 11 and macOS: the selection color (`ThemeSelectionBg`, from
`SelectionBackgroundColor` when the theme sets it) behind the entry, and a
2-DIP rounded outline in that color's own hue, mixed toward the accent (toward
the text color for a theme's own `SelectionBackgroundColor`) until it stands
out from the surface by 3:1 (`ThemeSelectionEdgeOn`, WCAG 1.4.11; the fill
alone is 1.35). The fill takes the hover fill's shape: the
row in the list, the cell and caption in Home thumbnails, the gap between the
page and its outline in F12; it never tints a page image. The selected entry's
text takes `SelectionTextColor`, as in the outline. High contrast mode uses
the system highlight. Upstream drew a fixed blue outline on Home list rows, a
text-color ring on Home thumbnails and a 3-px blue frame on the current F12
page; E89 kept the text-color ring, but a 2-DIP ring in the text color is the
Fluent keyboard focus visual, too harsh as a lasting selection mark (E94).

On Home the selection marks the entry chosen by a click, the arrow keys or the
filter; hovering no longer moves it (upstream did, so the mouse took the
selection from the keys). A hovered Home entry gets a fill of its own, as in
Explorer: a gray step of Home's background (`ThemeHoverColorOn`, half the
pressed step). Selected and hovered, it keeps the selection look, as the
outline does: hover adds no third shade. The selection hides while the search
box has the focus (as upstream; Enter there opens nothing); the hover fill
stays. Home file entries have no tooltips in either view. On hover, F12 page
thumbnails get a ring at the selection outline's place and half its strength
with no fill: a 2-DIP ring mixed from the sidebar toward the text color until
it stands out by the square root of the outline's ratio (`ThemeHoverEdgeOn`,
about 1.75:1 against 3:1; E95). Like every hover it is gray (ADR-026; E95
gave it the outline's hue, which was gray too before the accent). E92's
hover fill there, 1.13:1 in a 4-DIP band, was hard to see. The current page
keeps its selection look when hovered, and leaving the sidebar clears it
(E92). Page thumbnails keep their thin frame; the selection outline sits
four DPI-scaled pixels outside the page. The sidebar reserves room for the
outline at its edges and between rows. Neither Home nor the sidebar has a
separate keyboard focus ring. Focus rings that exist (dialog buttons, the
dashed ring of a focused list, the Merge grid's focused page) take the
accent's outline color (`ThemeFocusColorOn`, upstream: the text color or
`HotEdgeColor`).

The command palette and the floating selection toolbar are the topmost layer,
so they take a raised surface (`ThemeRaisedColor`), lighter than the canvas
as Fluent's flyouts (#2c2c2c over #202020 dark, #f9f9f9 over #f3f3f3 light).
A theme's `ControlBackgroundColor` wins; otherwise the canvas is mixed toward
white until it stands out by Fluent's own step, 1.17 in dark themes and 1.05
in light ones, as long as the text keeps 4.5:1 on it: Solarized Dark (1.05)
and Greeny (1.03) stop there. Muted text keeps its minimum contrast on both
the canvas and the raised surface. Dialogs and other controls keep
`ControlBackgroundColor`'s canvas fallback. On the page, the toolbar has an
`EdgeColor` border and a drop shadow; those, not the card's color, set it
apart from images (E91). The shadow is Fluent 2's shadow8 (0 0 2px and
0 4px 8px), black at 12/14% and twice that in dark themes, as Fluent's; a
flyout's larger shadow would shade the line the toolbar sits 6 DIP from.
Shadows are not chrome, so it is not a theme color. It is painted on the
canvas under the toolbar and goes with it. On a black page (Dark) it cannot
show; the border alone separates there. High contrast mode has no shadow, as
Windows. Upstream's toolbar has none; E89 gave it the tab strip's color, the
receding window-frame layer.
Every other floating surface (the command palette, the find bar, toolbar
drop-downs, Home's About hover, the citation preview and the comment
card) has the system's soft drop shadow (`CS_DROPSHADOW`,
set in one place, `kFloatingClassStyle`), so it reads as raised on any
canvas; on Light the raised color is the canvas's white.
Combo box lists, menus and tooltips are system windows with their own shadow.
The annotation editing toolbar takes the same colors and shadow. The read-aloud and
auto-scroll bars keep the notification color but outline their buttons and
draw their slider track in `EdgeColor` (was a fixed gray).

A selection uses `SelectionBackgroundColor` and `SelectionTextColor` from the
current theme in the outline, favorites, dialog lists, Markdown pages and selected
toolbar and sidebar buttons. If unset, the background is derived from its surface
to contrast 1.35 with it, and the text
is adjusted to contrast 4.5 with that background. Explicit colors are respected.
Windows high contrast mode uses its system selection colors. Native edit controls,
HTML, CHM and the manual use their own selection colors.

Selections, toggled-on buttons and focus rings take each theme's accent
(ADR-026, `ThemeStateAccentColor`). AI Chat uses thin, neutral focus rings.
`AccentColor` (new theme field) sets the accent;
user themes without it get Light's blue on a light canvas, Dark's on a dark
one. The fallback selection background is its surface mixed toward the accent
by the first 1% step that stands out by 1.35 (at most halfway, then on toward
the text color, so an accent as light as the surface never fills a row), so it
stands out equally in every theme in the accent's hue. Hover stays a gray step
of the surface: halfway to the pressed step, the surface mixed toward the text
color to 1.35 (`ThemePressedColorOn`). Before ADR-026 the selection was that
gray step too, 1.35 from toolbars and trees in their own hue, and hard to see.
The accent is not the app icon's yellow of reading progress and search matches
(`ThemeAccentColor`); text selection on the page, search matches and
annotation colors keep their own colors.

| Theme                | `AccentColor` | Selection on canvas |
| -------------------- | ------------- | ------------------- |
| Light                | #0f6cbd       | #cde0f1             |
| Dark                 | #4c9ee8       | #122638             |
| Light Warm           | #0b62c4       | #bac9d5             |
| Light Gray           | #1f5fbf       | #bdcbe1             |
| Dark from 3.5        | #5aa8d8       | #304856             |
| Charcoal             | #3794ff       | #2f435b             |
| Solarized Light      | #268bd2       | #c3d9de             |
| Solarized Dark       | #268bd2       | #09415a             |
| Dracula              | #bd93f9       | #413c57             |
| Nebula               | #a99cff       | #2c284b             |
| Greeny               | #b8d88a       | #627742             |
| Choco                | #c8864a       | #4a2812             |
| Choco Navy           | #5fa8d3       | #193447             |
| Purpy                | #c792ea       | #462f50             |
| Purpy Slate          | #c792ea       | #3c354b             |
| One Dark             | #61afef       | #324254             |
| Monokai              | #ae81ff       | #41394c             |
| Nord                 | #88c0d0       | #3c4956             |
| GitHub Dark          | #388bfd       | #172d4c             |
| Catppuccin Mocha     | #89b4fa       | #2e354d             |
| Tokyo Night          | #7aa2f7       | #2b334c             |
| Gruvbox              | #4a8fe0       | #2f3f50             |
| Night Owl            | #82aaff       | #172f4c             |
| Ayu                  | #59c2ff       | #182d3c             |
| Palenight            | #82aaff       | #38425f             |
| Catppuccin Latte     | #1e66f5       | #bfd1f5             |
| Catppuccin Frappe    | #8caaee       | #404863             |
| Catppuccin Macchiato | #8aadf4       | #343c58             |
| Gruvbox Light        | #076678       | #c8d4b6             |
| Everforest Light     | #3a94c5       | #c4dada             |
| Rose Pine Dawn       | #8a5cc4       | #decee3             |
| Sepia                | #0b62c4       | #c3cfd4             |

On the canvas and the raised surface of every built-in theme the
fill stands out by 1.35 to 1.39, its text by 4.69 or more and its outline by
3.00 or more; the Debug unit tests check those floors. The accents come from
each theme's palette where one fits (Solarized's blue, Dracula's purple,
Nord's frost) and are restrained blues for Light and Dark. Warm canvases
(Choco, Gruvbox, Rose Pine Dawn) take a stronger blue or violet, since their
palette blues mix to gray there; Greeny keeps its lime. Fills stay dark on
dark themes, so saturated ones (Solarized Dark, Greeny) don't glare.

The fallback selection background used to be the surface's own hue. Upstream
shifted the background's HSL lightness by 25 to 45 units, which made saturated
themes garish (Solarized Dark a bright teal, Greeny a bright green); picking a
palette color instead mostly picked `EdgeColor`, a line color, too strong and
sometimes off-hue (Solarized Light's gray-blue).

Every list and button that marks a selection or a hover takes these steps
on its own background, where each used to shift the lightness by its own amount
(14 to 45 units): the command palette, the find results, the files-in-folder and
annotation lists, Advanced Settings and the other dialogs' lists, the Merge
grid, the Home page's view buttons, the minimize and maximize buttons, the
sidebar splitters and dialog buttons. Dialog buttons rest at the hover step and
light up to the gray pressed step, the default one a step further; the minimize,
maximize and menu buttons press to it too. Slider tracks and the Home list's
separators take `EdgeColor`. Context menus aren't ours to color: Windows draws
them.

The built-in themes' `EdgeColor` (borders, dividers, scrollbar thumbs) stands
out from the canvas by contrast 1.7 to 2 and from fields by 1.3 or more.
Dracula, Monokai, Solarized Dark and Gruvbox had theirs over 2.2; Night Owl,
One Dark, Ayu, Rose Pine Dawn and Light Warm under 1.35, so field borders all
but vanished, and Dark from 3.5, Light Gray, Greeny, Purpy, Purpy Slate, GitHub
Dark, Palenight, Gruvbox Light and Sepia under 1.6; Solarized Light, Everforest
Light and Dark had a cool gray on a warm or neutral background.

The outline tree uses the theme pair when focused; high contrast uses the
system pair. Document selection uses a translucent overlay without changing
the text. `TextSelectionColor`, `SearchMatchColor`, and
`CurrentSearchMatchColor` set overlay colors in the current theme. Use
`#aarrggbb` to set opacity; `#rrggbb` uses the default opacity. Search is
painted first, so overlapping selection and search colors blend. Forward
search and link destinations retain their separate highlight setting.
Lists (thumbnails, annotations, find results, command palette) and the
Favorites tree draw no dotted focus outline; the selection shows where the
keys go.

## Theme page colors

Added 2026-10-27.

Home, the area around PDF pages, the toolbar and the side panels use the
theme's `BackgroundColor` (see [Chrome-style tabs](#chrome-style-tabs));
Light's is #ffffff (upstream and before ADR-028: #f2f2f2). With
`DocumentColorsFollowTheme = off`, pages retain document colors. With `smart`,
pages use theme text and background colors while embedded images retain their
colors. With `legacy`, images are recolored too. Shift+I swaps page colors for
the current session.

PDFium and MuPDF recolor text, paths and gradients while keeping image colors,
including where text overlaps images. PDFium uses a temporary per-page snapshot
for this; see [limitations](limitations.md) for its fallback. Home and page
thumbnails use cached image bounding rectangles during recoloring.

A stencil mask (`/ImageMask`, e.g. the rules dvips and Ghostscript write) paints
its fill color like a path, so it takes theme colors and is not an image element.
Both engines apply this one rule (`IsPdfPicture`, B76).

Pages with uncolored pattern strokes, or colored Type 3 glyphs under a fill
alpha below 1, use MuPDF in every color mode, so `off` also retains their
original colors and transparency. Renderer selection is cached independently
of theme colors and zoom.

F12 page thumbnails use the same page colors as the view. Home saves neutral PNGs
with the engine class and image rectangles embedded in the file. Both
recolor cached bitmaps, so text or transparent areas inside an image rectangle
can retain their original colors. Changing the theme or
`DocumentColorsFollowTheme` refreshes the cached renders. Home also reads older
sidecars. A cached PNG without image rectangles uses whole-image recoloring
when its file type calls for it. Covers and image files keep their pixels.

New themes: Catppuccin Latte/Frappe/Macchiato, Gruvbox Light, Everforest Light,
Rose Pine Dawn, Sepia.

Inactive tabs of 13 dark themes took colors from outside their palettes, mostly
purple (Solarized Dark `#5b0c6f`): upstream copied an old computed blend. They
now use a neighboring color of the theme's own palette, as Light and Dark do.

Choco and Purpy (upstream #5194, no source palette) had pages and UI in
unrelated hues: Choco a brown page under a navy UI, Purpy a slate page under a
purple UI. Each now comes in two variants that keep every color's lightness and
take the other side's hue; text, link, hot-edge and notification highlight
colors are unchanged. Choco spreads the page's brown to the UI, Choco Navy the
UI's navy to the page; Purpy spreads the UI's purple to the page, Purpy Slate
the page's slate to the UI. The name keeps the color it names.

Themes change from the keyboard: the command palette (Ctrl+K) lists every
theme as "Set theme '…'" (upstream hides them there), and the Change Theme
dialog previews with the arrow keys, applies with Enter and cancels with Esc.
`T` / `Shift+T` (`CmdNextTheme` / `CmdPrevTheme`, new) step through the themes
in menu order, wrapping, and show the new theme's name. Zoom and theme
notifications can appear together. Esc dismisses one visible notification in
the current window after handling open tools such as Find. Persistent warnings, page
information and cursor position take priority over zoom and theme feedback.
`tests/ad-hoc-theme-keyboard.ts` drives all three.

`smart` is now the default (upstream: `off`); a settings file that saved `off`
keeps it. Light keeps white pages, and its canvas is white to match (upstream:
gray, as with `off`); Light Gray (new) is the gray-page variant, with gray
sidebar, tabs, toolbar and title bar too.

`tests/ad-hoc-pdfium-theme.ts` checks a dark and a light theme: no white paper,
both photos untouched, a figure's gray backdrop recolored, and `legacy` recoloring
photos; it fails on the previous build. `ad-hoc-theme-stencil-mask` checks black
stencil-mask rules take the theme text color in the view and on Home, on both engines.

`ad-hoc-pdfium-theme-switch` keeps one PDFium tab open through dark → light →
dark, then smart → legacy → off → smart. Photo and paper counts return to their
original values. PDFium's cached image rectangles describe page objects and do
not depend on theme or mode; `UpdateDocumentColors` advances the render cache's
dark-mode epoch. B6 needs no engine invalidation.

## Overlay scrollbars

Added 2026-11-01.

`Scrollbars = overlay` is the default (upstream: `windows`); a settings file
that saved `windows` keeps it.

In AI chat, `windows` uses the browser's default scrollbar in the current
light or dark scheme. `overlay` uses the theme's track and thumb colors,
and `smart` uses the same colors on a thin bar. `hidden` hides the bar while
the transcript remains scrollable. WebView2 controls hover and fade behavior.

`Scrollbars = smart` and `overlay` draw with the theme native scrollbars use
(`DarkMode_Explorer` in dark themes), so they look like `windows` ones: on
Windows 11 a thin line that widens with arrows on hover, cross-faded over the
theme's transition time with an ease-out. SolokPDF draws the resting thumb as
a rounded 6 DIP pill in the middle of the bar instead (ADR-029): the line at
the bar's edge read as a stray divider next to the AI Chat panel. Both bars shown fill the corner box,
with a size grip that resizes the frame when it isn't maximized.

- `overlay` keeps room for the bars beside the page (right and bottom window
  margins grow by the bar widths), so fit width and scrolling to the edge never
  leave the page's edge under a bar, and the page doesn't move as bars come and
  go.
- `smart` has no background: the thumb (a thin line at rest, wide on hover)
  and, on hover, the arrows, over the page; no corner box. The empty track
  still takes clicks while hovered. It fades out 1.5 s after the mouse stops
  or a scroll (was 3 s and 5 s, at once) and takes no room.
- Every theme, Light and Dark included, tints the bars: `ScrollbarColor` and
  `ScrollbarThumbColor` (new theme fields), by default the color of the
  surface the bar scrolls: the canvas; a list's or tree's background (the
  canvas in the sidebar views, the raised color in the command palette); the
  transcript's background in AI Chat
  and a palette color: `EdgeColor`, or `DisabledTextColor` where `EdgeColor`'s
  contrast with the track is under 1.5 (custom themes only).
  Lists, the thumbnails included, take `ScrollbarThumbColor` too. A lightness
  shift of the track made saturated themes garish (Solarized Dark a bright
  teal, Greeny a bright green). Each pixel of the native look
  keeps its place between Windows' track and thumb colors, mapped onto the
  theme's pair. High contrast and `windows` bars keep Windows' colors.

The thumbnails' scrollbar (sidebar and command palette) is drawn the same way
(`PaintThemedBar`): as wide as a native bar, a thin line at rest that widens
with arrows on hover over the theme's transition, arrows stepping a row. It
runs along the list's right edge over its whole height, outside the padding.
The current page's frame is 3 px of `ScrollbarThumbColor` (upstream: a fixed
blue); the other pages get a 1px frame in it (upstream: none, so Light's white
pages vanished on its white sidebar).

`tests/smart-scrollbars-autohide.ts` reads the bars from a capture of the
canvas and checks an auto-hidden smart bar stays hidden.

The bars are layered child windows of the canvas or sidebar tree they scroll
(upstream: popups over the frame), so they hide, move and clip with it (E97).
Windows the frame floats over the canvas, such as the auto-hiding sidebar,
cover the canvas's bars instead of the bars covering them.

## Popups over a window

Popups that belong to a window inside the frame (the toolbar's hover
drop-down, Home's About hover, the canvas tip and the citation hover) move
with it when the frame or the window moves, and go
when it hides or the canvas shows another tab or document (upstream: they
stay at their screen place). A tip shown at the
cursor goes when the cursor leaves the canvas. The overlay toolbar stays up
while the cursor is in its drop-down (E98–E100).

The find bar, the selection toolbar, the annotation toolbar, the comment card
and the read-aloud and Automatically Scroll bars are placed from what the
canvas shows. They are placed again whenever the canvas moves or resizes,
not only when the frame moves. The ones about the document go with its tab.
The compact find bar also follows the toolbar's search button when the toolbar
moves on its own. It uses the frame for placement while the toolbar is hidden.
Opening the next or previous file in the same tab dismisses the find UI.
The annotation toolbar keeps the original markup click position when the
selection scrolls out of view or its tab is switched away and back (E125).
The annotation toolbar no longer shows over the desktop while the window is
minimized (E110). These popups and the ones above hide with the minimized
frame and come back where they were when it is restored, also one shown while
it was minimized (E121). One hidden meanwhile stays
hidden, e.g. the selection toolbar after the selection was cleared; Esc on
the minimized window closes the find bar (E138). The comment
card and the annotation toolbar's contents edit come back open, with their
text and the focus: losing the focus to the minimize is not a click away
(E136, E137); the focus going to another window meanwhile is: the card
closes and the edit commits (E139), and the focus stays in that window, as
after a click there without a minimize. With another app active, the restore
doesn't take the focus: the popup gets it back when the window is activated
(E142). Hovers (the
toolbar drop-down, About hover and citation hover) go with
the minimize, as they do when another window activates (E124). The floating
find window and the window's other popups that don't sit
next to a control follow the same rules: back where they were, with their focus,
unless closed meanwhile (Esc closes the find window while minimized) (E140).
So do the keyboard help, Merge PDF and the PDF tool dialogs, and the AI chat
splitter's drag bar; Document Properties, which the window doesn't own, stays
on screen. A message box or file dialog taking the focus meanwhile is like
another app: the popup keeps its state and gets the focus back once the window
is active again (E143). What the app does on its own, later or as an edit ends, moves the
focus only from its own window: closing the search bar while another app or
window has the focus leaves it there, and a click on another window that ends the
free text box or an Advanced Settings value keeps the focus there (E144).
The same holds for Advanced Settings' drop-down closing, a Change Theme preview,
a tab shown or a CHM / Markdown page navigating for the app, and the command
palette or Navigate Files closing. A contents or Advanced Settings value edit
whose focus another app took gets it back once its window (the dialog, for
Advanced Settings) is active again, as after a minimize (E146).

## Screen readers

Every control a screen reader can reach has a UI Automation name (ADR-043): toolbar buttons
(toggles say on or off), the sidebar header's view buttons and Outline search, tabs (selected
or not) and the + (tooltip New Tab), the find bar, notifications and their ✕, the selection
toolbar, the Annotations list and cards, Home and AI Chat. A drawn control is named by its text
or tooltip; a text field or drop-down by its placeholder, else by what it holds (Page, Model).
Names keep the tooltip's shortcut (`Open (Ctrl + O)`). `uia-names` checks this.

## Count prefix

`KeyScrollLineAmount` sets the vertical keyboard line step (default 48 px at
96 DPI); values below 1 fall back to `ScrollLineAmount`. `j`/`k`, Up/Down,
command counts, and count prefixes use it. Wheel, touchpad, scrollbar arrows,
and horizontal scrolling retain `ScrollLineAmount`.

In the document view, digits prefix the next scroll or page command (`3j`,
`10k`). The prefix multiplies a command's own count argument, stops at 9999,
and clears on Esc, mouse input, focus loss, or another command. A shortcut
assigned to a digit takes precedence. The pending count appears at the bottom
right.

Reading-bar adjustments, annotation-placement completion and keyboard-caret
navigation discard a pending count (E13).

## Find history

Alt+Down opens the search field's history; Alt+Up closes it in both the compact
bar and floating find window. The keys stay with the search field.

## Form text and search

Form edits and Undo/Redo refresh text, search matches, counts, snippets and
selection coordinates in both engines, including JavaScript changes on other
pages. This includes fields initially empty and side effects of rejected
input. See [form text tests](testing.md#form-text-and-search-e29).

## Settings

**Settings → Settings…** and Ctrl+, open the settings screen (ADR-033). The
left pane lists categories: **Commonly used**, Appearance, Windows and tabs,
Toolbar and sidebar, Reading and navigation, Keyboard, Files and history,
Document types, Annotations, Printing, LaTeX, AI chat and Advanced. The search
box above them finds settings by label, raw name and description, from every
category, grouped under category headings.

Each setting is a row: its name, a muted description and a control. Bools use
a switch; values with choices, the theme and the file picker use a drop-down;
strings and numbers use a text box; colors show a swatch with the text.
Clicking the swatch opens the annotation color palette with **Custom...**,
which opens the app's color dialog (themed, unlike Windows' ChooseColor). A
pick applies at once; an `#aarrggbb` setting keeps its alpha on a palette
swatch and gets an opacity slider in the dialog. Arrays
show a count and **Edit in settings file**. The row's context menu restores
the default. The font settings (UIFontName, TreeFontName, AIChat.FontName,
EBookUI.FontName, ChmUI.FontName) use a drop-down of **Default** and the
installed fonts; typing filters it, Enter takes the first match, and a name
that is not installed is refused. `UIFontName` sets the font of menus, the
toolbar, tabs, sidebars, dialogs and the AI Chat controls; an `automatic`
tree font follows it. The interface and tree fonts and sizes apply to open
windows at once (before: after a restart). A setting that takes effect only
after a restart says **Restart required** under its description.
One that reaches only documents opened later (DisableJavaScript,
DisableAutoLinks, AllowExternalImages, OfdTrustedCertificates) says **Applies to
documents opened after the change**; open documents are not reloaded, so
unsaved annotations stay. Turning DisableJavaScript on still stops the scripts
of open documents.
Rows and their controls are UI Automation elements: a row is named by its
setting and value, a switch or drop-down by its setting with its state.

Changes apply and save at once; there is no Save or Cancel. Text applies on
Enter or when the box loses focus, and Esc reverts it. Refused text keeps the
old value and shows the reason under the row. Esc closes the screen when no
editor is open. Tab moves through categories, search, rows and buttons; arrow
keys change the category and Space flips a switch.

**Commonly used** starts with the theme and includes the default layout and
zoom, tabs, session restore, the file picker and Vim key mode.
The file picker choices are **Windows file picker** and **Built-in file
picker**. The theme picker lists built-in themes, custom themes from the
settings file and **Follow Windows**; a pick applies at once. Theme commands
and keyboard shortcuts remain available.

**Open Settings File** opens the settings file for editing custom themes,
external viewers and other entries. **Configure Restricted Use…** opens its
own profile dialog. Both buttons are in the left pane, below the categories.

**Full screen click turns page** (`FullScreenClickTurnsPage`, Reading and
navigation, on by default) off makes clicks in Fullscreen and Presentation
select text and follow links; keys and the wheel still turn pages.

The app UI uses English. SolokPDF continues to read settings files with
`UiLanguage`. Windows controls the language of its common dialogs.

The palette and settings screen apply changes from memory, including derived
fonts, colors and shortcuts. Saving remains separate: `-for-testing` applies
changes for the current process without updating the settings file (E11).
Normal runs save changes; external file edits still reload settings.

## Hotkeys

Settings has a **Hotkeys** category, as in Obsidian (ADR-037). Settings >
Customize Keyboard Shortcuts opens it. Each command has one row: its name, its
keys, **+** and, when its keys differ from the defaults, a reset icon. The
search box above the rows matches command names and keys (`ctrl+k`);
**Customized only** shows the changed commands.

- **+** shows **Press keys...** and takes the next key; Esc cancels. A key that
  runs another command asks before moving it.
- Hovering a key shows its **x**, which removes it. A removed default key stays
  removed: it is saved as `Cmd = CmdNone`.
- The reset icon, or Delete on the row, restores the command's default keys.
- Enter or Space starts recording on the selected row; the row menu offers
  Copy Shortcuts, Add Shortcut, Remove and Restore Default Shortcuts.
- Each change applies and saves at once (ADR-033). While **+** records a key
  for a command that takes an argument, a box before **Press keys...** takes
  it: type `4`, press Enter, then the key. The key runs `CmdScrollDown 4`, kept
  in the settings file as before, and shows on its own row, **Scroll Down 4**,
  whose **+** adds more keys with that argument. Such a row has no reset.
- The separate Keyboard Shortcuts dialog is gone.

Search for `AI Chat` to assign a shortcut for opening the panel. Search for
`Codex chat`, `Claude chat`, or another provider to open that provider directly.

## Vim key mode

`VimKeys = true` enables the mode. It is off by default and can be changed
in Settings or toggled from the command palette. User `Shortcuts` take precedence.
Keys work in the document canvas or frame, not in edit fields.

| Keys                             | Action                                                       |
| -------------------------------- | ------------------------------------------------------------ |
| `gg`, `G`, `{n}gg`, `{n}G`       | First, last, or numbered page                                |
| `/`, `n`, `N`                    | Find box, next match, previous match                         |
| `Ctrl+O`, `Ctrl+I`               | Navigation back, forward                                     |
| `f`                              | Label visible links; type a label to follow, Esc to cancel   |
| `m{a-z}`, `'{a-z}`, `` `{a-z} `` | Set or jump to a document mark                               |
| `''`                             | Return to the position before the last jump                  |
| `Ctrl+D/U`, `Ctrl+F/B`           | Half-page or full-page down/up; counts apply                 |
| `Ctrl+E/Y`                       | One wheel line down/up (`KeyScrollLineAmount`); counts apply |
| `zz`, `zt`, `zb`                 | Center current page, align its top or bottom                 |
| `yy`, `{n}yy`                    | Copy current page text, or text from `n` pages               |
| `gt`, `gT`, `{n}gt`              | Next, previous, or numbered tab                              |
| `:`                              | Bottom command line                                          |

The command line accepts a page number, `q` (close tab), `qa` (exit), `w`
(Save As), `tabn`, `tabp`, `set vim`, and `set novim`. Up/Down recall commands
for the session; other text opens a filtered command palette. Marks use page
coordinates and persist in `FileState.VimMarks` when file history is enabled.

Displaced defaults: `g` Go To Page dialog, `n` next page, `f` fullscreen,
`m` cursor position, `Ctrl+O` Open, `Ctrl+D` Properties, `Ctrl+F` Find,
`Ctrl+B` Add Favorite, and `Ctrl+Y` Custom Zoom. `Ctrl+E` and `Ctrl+U`
were unbound. The menus retain the displaced commands. `p`, Space and
PageDown retain previous-page and page-down navigation.

Link hints use the existing page-link path and work on fixed-page documents.
Vim matches the character produced by `ToUnicodeEx`, including `/`, `'`,
`` ` ``, and `:` on JIS keyboards; the JIS regression test covers these keys.
