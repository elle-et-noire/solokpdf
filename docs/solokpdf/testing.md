# SolokPDF test setup

## Local Windows runs

Release builds run only in GitHub Actions; do not build Release locally.
Use Debug for local checks and ASan when ownership/lifetime paths change.
Owner instruction, 2026-11-10: local Release builds are too expensive.

Build commands and output paths are in the [root readme](../../readme.md).
Palette and settings-screen changes apply under `-for-testing` without writing
the settings file. Use a dedicated `-appdata` without `-for-testing` only when
the test needs to verify persistence; it still runs on the hidden desktop.

Run every local test that can launch an app through the hidden-desktop runner,
outside the Codex sandbox. The runner creates a unique desktop in `WinSta0`,
checks it is not the input desktop, and never switches desktops. Ordinary child
windows stay off the owner's screen. It forwards output and exit status; a
timeout or Ctrl+C ends the process tree. The child inherits Windows error mode
flags that suppress hard-error and crash dialogs; the app also sets WER no-UI
mode under the runner. Crashes still fail tests.

```powershell
. ./tools/solokpdf/env.ps1
bun cmd/solok-build.ts -quick
bun tools/solokpdf/run-hidden.ts -- bun tests/issue-1914.ts --no-build
```

`--timeout-ms=N` before `--` changes the default ten-minute limit. Run the
test process itself through the runner, so any Bun child it launches inherits
the desktop. Keep `-for-testing` on ad-hoc app launches. SolokPDF CI runs its
feature tests directly on the hosted Windows desktop.

The B69 probe (`tests/ad-hoc-b69-hidden-desktop.ts`) creates a visible window
and checks its desktop name against the input desktop. Run it first when
checking the runner. Local app tests must never run on the owner's desktop.

### Hosted test runner

`tests/run-github-ci.ts` runs each named test in a separate Windows Job Object.
A timeout terminates the worker and its children before the next test starts.
The summary counts passes, partial runs, runtime skips, failures and tests
excluded before execution. Passing a test name retries it regardless of the
default exclusions.

`bun tests/github-ci-runner.ts` verifies timeout cleanup and result counts with
synthetic child processes. For a named test that opens the app, run the hosted
runner through the hidden desktop locally.

### Choose a Debug build

| What to check                                        | Build                                                                 |
| ---------------------------------------------------- | --------------------------------------------------------------------- |
| App code and the pinned PDFium runtime               | `bun cmd/solok-build.ts -quick`, then test `out/dbg64/SumatraPDF.exe` |
| Embedded manual, PDF examples or other staged assets | `bun cmd/solok-build.ts -dbg`, then check the asset in the app        |
| Portable folder or ZIP                               | `bun cmd/solok-build.ts -dbg`, then use the ZIP smoke test below      |

Quick calls MSBuild directly. Its prebuild can pack existing staged files.
Normal Debug runs asset generation first, then stages the portable folder and
ZIP. The manual and PDF examples need the `sumatra-website` checkout. The build
log reports when it omits them.

### Embedded manual context menu (B80)

Embed a test page with selectable text and internal and external links in a
temporary Debug build. Invoke `CmdHelpOpenManual` through `TestInvokeCommand`
and copy the selected text.
Copy the internal link address, then open the link and check that the
destination renders in the same window. Check that the external link offers
both link actions. Repeat with `-restrict` and verify that the link and
selection menus are suppressed.

### Portable ZIP

Build and test the Debug ZIP locally.

```powershell
. ./tools/solokpdf/env.ps1
bun cmd/solok-build.ts -dbg
bun tools/solokpdf/run-hidden.ts -- bun tests/ad-hoc-solok-portable.ts out/SolokPDF-experimental-debug-x64.zip
```

The release job runs the same check before upload. It verifies the runtime
files, notices and README after a fresh extraction. It launches the extracted
app, opens a sample PDF and checks the log and package manifest against the
PDFium pin.

The test also restages a synthetic loose package. The staging manifest lets
the build remove retired files it previously managed. Settings and other
untracked files stay in the loose folder. The ZIP contains this build's runtime
and notices without the loose manifest or debugging symbols.

The smoke test uses the resolved Windows TEMP directory before extracting
the ZIP. On hosted Windows, TEMP can be an 8.3 path while the app reports the
expanded path.

### PDFium pin

Update the release tag, version and published Windows x64 asset SHA-256 in
[`cmd/solok-pdfium-pin.json`](../../cmd/solok-pdfium-pin.json). The build
and native probe use the pinned headers and DLL, and the app and benchmark
checks use the same version. A populated `.work/pdfium` cache can stay in
place. If the cached archive matches the new digest, the build works offline.

Run `bun tests/solok-pdfium-pin.ts` to test cache migration and repair without
network access. Then build and check the extracted Debug ZIP as shown above.

### Unit tests

```powershell
. ./tools/solokpdf/env.ps1
bun tools/solokpdf/run-hidden.ts -- bun cmd/run-unit-tests.ts -solok -dbg
```

`-solok` uses the SolokPDF build wrapper and writes the test output to
`out/dbg64/unit-tests-dbg.txt`. Pass `-asan` in place of `-dbg` for the x64
ASan build and `out/dbg64_asan/unit-tests-asan.txt`. The runner passes
`-unit-tests -for-ai -for-testing` and requires both a zero exit code and
the unit-test pass summary.

### Dialog targets (E34)

Run `tests/dialog-target-reentry.ts` in Debug and ASan through the hidden runner.
Both PDF engines cover Save As with unchanged, switched, closed and reloaded
targets; reload with password acceptance, cancellation, target close and app exit.
Save As requests the Explorer-style dialog in test mode and uses the common-dialog
protocol through `TestSaveFileName(path, "dialog")` to verify its full target path
before accepting it. The test waits for the Save As command to return.
`ctx-menu-reload`, `auto-reload-unsaved` and `missing-source-unsaved` cover related
reload and save behavior.

`auto-reload-unsaved` also covers pending FreeText and toolbar contents input
in both PDF engines. It checks that external updates preserve the input, cancel
allows the deferred reload, and committed input stays protected until Undo
returns the document to its clean state. `--save-notifications-only` checks
that a save causes no second reload and a subsequent external write reloads
once whether the tab is current or selected later. It also checks replacement
with the same size and timestamp after the save notification has been consumed.

### Monkey test (E71)

`tests/ad-hoc-monkey.ts` drives seeded random operation sequences through
`-dbg-control`: navigation, zoom, views, sidebars, themes, find, tab open, close,
switch and reload, annotation creation and undo, form edits, saves and text
queries. A crash, ReportIf exit, ASan report, request timeout, unexpected quit
or a dialog it cannot close is a finding. The "Unsaved changes" prompt gets the
op's recorded answer; any other dialog is cancelled and printed as a note. A
dialog after Quit is answered so the app exits, and is a `dialog` finding:
Quit never prompts (`tests/ad-hoc-quit-pending-input.ts`). Form ops first select
the tab of `form.pdf` or a copy saved from it, opening `form.pdf` when no tab
shows one; logs recorded before E73 replay with this targeting.

```powershell
bun tools/solokpdf/run-hidden.ts -- bun tests/ad-hoc-monkey.ts --no-build --seed 1 --ops 300 --runs 5
$env:SOLOKPDF_ENGINE = 'mupdf'   # MuPDF tabs; PDFium is the default
bun tools/solokpdf/run-hidden.ts -- bun tests/ad-hoc-monkey.ts --no-build --replay tests/tmp/monkey/findings/<name>/ops.jsonl
```

Run `i` uses seed `seed+i`. With `SUMATRA_TEST_EXE` set to the ASan build, the
harness supplies the ASan options above when `ASAN_OPTIONS` is unset. Each finding
goes to `tests/tmp/monkey/findings/<engine>-<build>-seed<n>-<kind>/`: `ops.jsonl`
up to the failing op, `app.log`, `stderr.txt` and `summary.txt`. A finding that
replays is shrunk to `shrunk.jsonl` (`--shrink-attempts`, default 30; 0 skips);
one that does not replay is marked so and kept unshrunk. The excluded commands
and reasons are listed at the top of the test.

### AI Chat conversations

Run the conversation test through the hidden desktop in Debug and ASan. It
uses a loopback API and generated PDFs to exercise sending from Home, restoring
history, selecting fields for two PDFs, following citations and keeping a draft
when a source closes. The Codex and Claude tests also exercise the CLI working
folder and image transport with a mock executable. The resume test opens a
saved 200-turn conversation stored as streamed deltas and checks that it
arrives in one script, in order, typeset and scrolled to the end.

```powershell
bun tools/solokpdf/run-hidden.ts -- bun tests/ai-chat-conversations.ts --no-build
bun tools/solokpdf/run-hidden.ts -- bun tests/ai-chat-resume.ts --no-build
bun tools/solokpdf/run-hidden.ts -- bun tests/codex-provider.ts --no-build
```

### Pending input and failed saves (SOL1–SOL3, E39)

Run these individually through the hidden runner in Debug and ASan:

```powershell
bun tools/solokpdf/run-hidden.ts -- bun tests/pending-document-input.ts --no-build
bun tools/solokpdf/run-hidden.ts -- bun tests/atomic-pdf-save.ts --no-build
bun tools/solokpdf/run-hidden.ts -- bun tests/ad-hoc-pdfium-full-save.ts --no-build
bun tools/solokpdf/run-hidden.ts -- bun tests/print-close-reentry.ts --no-build
```

`pending-document-input` checks FreeText, annotation contents, text and choice
input in both engines: save, prior dirty state, failed save/retry, Save As,
manual reload, tab close and window close. Reload/close includes Cancel and
retry; every case reopens the saved PDF and checks the value. Multi-line FreeText
window close also checks the saved bounds.
`PENDING_INPUT_CASE=<engine>-<input>-<action>` selects one case.

Run `pdf-tools-pending-input` through the hidden runner in Debug and ASan for
tool changes. It opens Bake and Extract Pages from the menu or a shortcut with
form or annotation input still pending, then checks both engines' outputs and
the original bytes. It also closes the target tab during commit and opens a
tool in one window while a choice is pending in another.

`atomic-pdf-save` checks small/large PDFium copies, both engines' Merge PDF and
full MuPDF copies with pending annotations (20 cases).
It compares existing output bytes after read/write failure or read-only
publication failure, checks temporary-file cleanup and verifies successful output.
Debug-only failures require `-for-testing`; Release skips them.
`ATOMIC_SAVE_CASE=<engine>-<small|big|merge|copy>-<w|r|p|f|empty>` selects one case;
`copy` uses `f`, `p` and empty (success).

`atomic-pdf-save --pdf-tools-only` selects eight additional SolokPDF cases.
Extract Pages and Merge use a dedicated `TEMP` and check failed input copies,
failed publication and retry with unsaved annotations on both engines.
Extract Text tests a source that cannot be reopened after the tool starts.
Compress tests rejected replacement of a read-only output. Both dialogs must
preserve the existing file and publish readable output on retry.

For E133, run `atomic-pdf-save` with `--queued-input-only` in Debug or ASan.
It queues Page Down while the UI thread holds the document lock, then checks
the saved annotation and page change. It measures incremental saves and full
copies on both engines, excluding the test's wait before each write.

`ad-hoc-pdfium-full-save` applies redactions to generated small and 33 MiB PDFs
in both engines. It injects a partial-output failure, denies replacement with a
read-only target, compares original bytes, checks the failure warning and dirty
state, and verifies temp cleanup, retry, reopened text and another edit/save.
`FULL_SAVE_CASE=<engine>-<small|big>` selects one case. SolokPDF CI runs the
small PDFium case; Debug fault injection requires `-for-testing`.

`print-close-reentry` uses a bounded test worker, without a printer. It ends
that worker while the real print confirmation is modal, then exits the app.
The close permission must reject a destroyed window; No must keep a live one.
Choice input must commit before the print question can steal focus.
This tests the dialog/lifetime contract, not spooler or physical printing.

### Virtual sidebar trees

The outline and favorites use virtual trees by default in Debug and Release.
The old opt-in environment variables have no effect. The Debug control probes
still require `-for-testing`; the displayed control matches normal launches.

Build once, then run the targeted tests through the hidden desktop:

```powershell
. ./tools/solokpdf/env.ps1
bun cmd/solok-build.ts -quick
bun tools/solokpdf/run-hidden.ts -- bun tests/ad-hoc-tree-prototype.ts --no-build
bun tools/solokpdf/run-hidden.ts -- bun tests/ad-hoc-virtual-toc.ts --no-build
bun tools/solokpdf/run-hidden.ts -- bun tests/ad-hoc-virtual-favorites.ts --no-build
bun tools/solokpdf/run-hidden.ts -- bun tests/ad-hoc-virtual-tree-focus.ts --no-build
bun tools/solokpdf/run-hidden.ts -- bun tests/ad-hoc-vim-keys.ts --tree-only --no-build
```

The document-tree tests exercise the defaults without environment switches.
Other tree checks: page labels and wrapped-row navigation `toc-native-scroll`,
row heights at different widths `issue-1139`, selection `toc-selection-visible`,
`toc-expand-chapter`, `toc-tree-sent-click`, `issue-1841`, `issue-1998`, `issue-6167`;
colors `toc-scrollbar-theme`, `toc-hover-colors`; UIA/MSAA and lifetime
`ad-hoc-tree-uia` (also `--favorites`), `ad-hoc-tree-reentrant`,
`ad-hoc-favorites-stale-uia`, `ad-hoc-tree-prototype --uia --delete-in-scroll-event`.
Overlay scrollbars hiding and moving with their tree or the canvas:
`ad-hoc-sidebar-tree-bars`; their pixels, from a PrintWindow of the canvas:
`smart-scrollbars-autohide`, `overlay-scrollbar-theme`.
Popups moving and hiding with their window (toolbar drop-down, Home's About
hover and keyboard tip, link tip, citation hover; find bar, Automatically Scroll
and read-aloud bars, selection and annotation toolbars, comment card):
`ad-hoc-e98-anchored-popups`. It minimizes the frame on the UI thread through
`TestMinimizeFrame` in both orders: Windows hides the popups first
(`os-first`), or they are shown again while the frame is minimized and the
anchor layer sees them first (`anchor-first`); a minimize from another process
races between the two (E121). With `away` the focus also leaves the app as the
popups hide, as on an interactive desktop, where Windows activates another
window; the hidden desktop has no foreground and keeps it (E136). The test
activates a never-shown `STATIC` window that stands in for another app
(`active=away`): not of the app's classes, it takes the focus without a
`SetFocus()` and leaves the UI thread without an active window of its own. The restore must leave it there;
the popup gets its focus back once `TestFocusState activate` activates the
frame (E142). With `frame`
it moves to the frame as Windows hides the popup that has it, before the frame
is iconic (E137). The move happens at the popup's `WM_WINDOWPOSCHANGED` hide,
which Windows sends inside its `WM_SHOWWINDOW` (`SW_PARENTCLOSING`): on CI
Windows moves the focus off the hidden active popup before that message
returns, so an injection after it found none to move (E141).
`TestMinimizeFrame hide <popup>` has the popup's owner hide it while the frame
is minimized: it must stay hidden on restore, and the hovers must not come back
(E124); one Esc closes while minimized (find bar, Automatically Scroll bar,
selection toolbar) must too (E138). With the comment card or the contents edit
focused, a new window takes the focus while the frame is minimized
(`TestFocusState activate-last`, as a click on it; `focus=other-window`) and
the frame comes back without activating: the card is closed and the edit
committed, as for a click there (E139). Popups the frame owns without an
anchor (the floating find window, `SearchUIFloating = true`) run the
minimize, owner hide (`hide find`) and Esc steps too, with their focus
(`TestFocusState find-edit`) (E140).
E142: `TestMinimizeFrame restore last` restores and activates the newest window
in one UI-thread call, before the layer's posted sync; `TestFocusState
kill-moves-focus` makes the focus's `WM_KILLFOCUS` move the focus to the canvas
at once, as an owner reacting synchronously would, and `detail` reports how
often that took (`killMoved`) and where the caret is (`caret=focus`);
`page-edit-last` focuses the newest window's page box (opened with
`CmdDuplicateInNewWindow`). The contents edit, the floating find window and
the command palette must leave the focus in the other
window and its page box with its caret.
E143: the keyboard help, Merge PDF and Compress PDF (windows the frame owns, the last
two overlapped) run the floating popups' steps; `TestFocusState owned-popup` focuses
the shown one (`focus=owned`). Document Properties, not owned, stays on screen. The
AI chat splitter's resize overlay (a custom AI provider that is never called opens
the panel) comes back mid-drag and stays hidden when the drag ends while minimized.
`TestFocusState dialog` / `dialog-owned` show a `STATIC` window (not the app's class)
owned by nothing or by the frame and focus it, as a MessageBox does (`focus=dialog`);
`dialog-close` destroys it. With the contents edit held through a minimize, the
dialog keeps the focus through the restore, the edit stays open, and it gets the
focus back once the frame is active.
E144: `tests/ad-hoc-e144-focus-restores.ts`. `TestFocusState away` drops the
thread's focus and activates the stand-in for another app, as a move to another
thread does (the minimize's `away` only activates it, which on a shown popup
gives it the focus); `none` drops the focus with the window active, as the
on-screen keyboard does; `click-frame` / `click-last` activate the frame or the
newest window with `SetActiveWindow()` alone, as a caption click does:
`activate` / `activate-last` end with a `SetFocus()` that would hide a focus
move made in a loss handler.
E146: `TestFocusState click-hwnd <hwnd>` activates that window as a caption click
does (Advanced Settings isn't owned by the frame, so `activate` doesn't bring its
edit back); `page-navigating` calls the frame's `FocusFrame(false)` as a CHM or
Markdown page's `OnBeforeNavigate` does (IE navigates asynchronously and the CHM
fixture has one page); an Edit in an unowned window reads `other-edit`. A DDE
open loads synchronously here, so `LoadModelIntoTab`'s focus is tested through
`TestSelectTab`.
E145/E150: while Run PDF Script is minimized, the test sends the dialog
`WM_SETREDRAW` FALSE/TRUE and separately sets `WS_VISIBLE` with `SetWindowLong`.
It also picks a script example through the dialog's normal path (E147), which
skips the dialog's redraw toggle while hidden. The dialog must stay off screen
and come back at its place with the focus. `TestPdfScript load-examples -1 <path>`
loads the fixture before the dialog opens.

Run PDF Script minimize and restore failures include the `TestActivationTrace start-focus` /
`stop-focus` output. Each entry records the desktop foreground window and PID
(`none`, `app` or `other`), the UI thread's active and focus HWNDs, and the test's
simulated background flag. The sequence includes minimize, handoff, reshow,
redraw, and restore. The restore request also marks the external style write.
On the hidden desktop an active window and focus can coexist with
`foreground=none`. In run 44274089888 the synthetic handoff destroyed its
stand-in, leaving no foreground window. Windows made the restored frame the
foreground during `ShowWindow`, before the test explicitly reactivated it.
The hosted modal handoff cases activate a second SolokPDF process while the
frame is minimized and verify that its window stays in the foreground through
the restore. This covers Run PDF Script, Add Favorite and Zoom. The
hidden-desktop cases exercise the simulated handoff and verify the dialog's
focus after reactivation.

E148: Run PDF Script is modal, its frame disabled. Windows hides it with the frame
(`SW_PARENTCLOSING`, as other owned windows) and, on the foreground queue, activates
the next window, which can't be a disabled frame: another app gets the activation, the
app goes to the background and the restore leaves it there. The hidden desktop has no
foreground and keeps the dialog active. The `frame` way models that move: its hook
activates and destroys a window not the app's (`active=none`), or the `away` stand-in at
the hide, and reports `leftApp=1`. The control layer then keeps the app in the
background until `activate` / `activate-owned` (a click on the shown window the frame
owns): Windows moves no activation off a background queue's hidden window, and
`SetActiveWindow()` doesn't activate there, so the `away` stand-in is skipped. Each
dialog step starts with `activate-owned`; without it the `frame` way then `away`
reproduced CI's "focus=none active=none" and "the restore took the focus from another
app: focus=owned active=owned". The dialog has no kept way: with the app in the
foreground Windows never leaves it active.
E149/E117: `TestFocusState activating-click <hwnd> <packed client point>` moves
the test cursor, checks `WM_NCHITTEST` and consults `WM_MOUSEACTIVATE` on the
target when its root is inactive. The button messages are queued before any
required root activation, so the click runs before work posted by activation.
The selection toolbar's Copy case checks that the click reaches the toolbar
and the other window stays active. The existing canvas and page-box cases
check that the reactivating click sets focus. After `away` (`SetFocus(nullptr)`),
use `activate` to focus the frame. Markdown navigation is observed once the
page's URL is served (`TestMarkdownServed`).
[Win32 `WM_MOUSEACTIVATE`](https://learn.microsoft.com/en-us/windows/win32/inputdev/wm-mouseactivate)
E147: tips (`Tooltip`) are unowned topmost popups: Windows doesn't hide them with the
frame, and `anchor-first` shows again only what the frame owns, so tips of the frame's
own windows (toolbar, bookmarks tree) run the `os-first` ways; the About hover's link
tip, whose window the frame owns, runs both orders. Its finder takes the tip below the
link: once the restored frame is activated, Home's keyboard selection tip shows. Modal
Add Favorite, Zoom and Go to page run the modal minimize steps. The test hides
the toolbar to open Go to page. Run only the owned-window cases with
`ad-hoc-e98-anchored-popups --owned-windows-only`, adding `--work-area` for the
hosted layout. `TestMarkdownServed` also lists a CHM document's served urls;
`tests/chm-fixture.ts` writes a multi-page CHM (`makeChmPages`), so e144 navigates CHM
pages as it does Markdown ones. `TestFocusState` names the frame's page box `page-box`.
For E151, `ad-hoc-e144-focus-restores --trace-navigation` prints the frame's
Next Page receipt, logical page changes, browser requests and completion, served
URLs, and foreground, active and focus windows in one sequence. On failure or
with that flag, the test also saves `markdown-navigation.txt` or
`chm-navigation.txt` under `ad-hoc-e144/` in the test output. The existing
CI failure artifact includes these files. Add `--work-area` to run the standalone
test in the hosted suite's layout on the hidden desktop.
The Debug test replays page a's older WebView2 completion after page b is served.
It checks that logical page b is retained before requesting page c and checking focus.
[WebView2 navigation events](https://learn.microsoft.com/en-us/microsoft-edge/webview2/concepts/navigation-events)
For E112, `ad-hoc-e98-anchored-popups` moves and hides the toolbar independently
of the canvas. It checks the find bar's placement on the toolbar and its
fallback to the frame, then checks that showing the toolbar restores placement.
`--find-replacement-only` opens the next PDF in the same tab and checks for one
find bar hide in `replacement-trace.txt`.
Dumps that report a popup shown (`visible=1`, `floatVisible=1`, the annotation
toolbar's `annotEditToolbar visible=1`) read
`HwndIsOnScreen()`: a popup hidden with its minimized frame reads hidden there,
though its owner sees it shown. A failed step prints what the app logged meanwhile. A link tip, citation popup, I-beam, form field
cursor, plain-text citation and annotation hover while a render holds
the page's lock, on both engines: `ad-hoc-e120-busy-hover` (E122); link
and image context menus, image drag, annotation click, link click, text
press-drag and double-click, form field click and Tab under the same lock:
`ad-hoc-e123-busy-actions` (E127). `ad-hoc-e128-busy-render` parks a real
render at its cancellation check (`park-render`) instead of holding the lock:
a context menu, an empty click, a link click, text press-drag, double-click and
form Tab on both engines and a click while another window's PDFium render holds
the lock finish well before the park ends, cancel it and get the tiles back
with no input (`park-state` doesn't paint). `lint-hover-lookups` keeps hover's
`Try*` lookups out of user actions.
`ad-hoc-e128-busy-render --display-list-only` parks the first MuPDF render of
a cold page before display-list construction, clicks the page and verifies
that the build is cancelled and the missing tile is rendered again.
`--widgets-only` injects a non-interruptible pause at PDFium widget drawing and
checks the form click and tile recovery after cancellation reaches the boundary.
`--text-prefetch-only` parks a worker while it holds the page locks in each
engine. A link click proceeds after release, and the prefetched text remains
available in the cache. `--print-band-only` parks a print clone during a real
band render and checks for ink in a memory bitmap. The PDFium click waits for
the shared lock, and the MuPDF click proceeds while the independent clone is
still parked. Both print renders complete.
`--link-menu-only` checks Copy Link Address and writes `link-menu-trace.txt`
with command delivery, popup and menu handles, owner, and menu contents.
`--thumbnails-only`, `--citation-only` and `--home-thumbnail-only` park those
workers during rendering on PDFium and MuPDF. A click or context menu cancels
the render. The tests wait for the sidebar pages, the citation popup or the
Home cache file to return without further input.
`--bulk-home-only` changes `ThumbnailsType` while viewing a different page. The
click cancels a PDFium cover and both covers regenerate. MuPDF's separate
cover document keeps rendering while the click proceeds.
`ad-hoc-e98-anchored-popups --annotation-anchor-only` checks the markup click
position after scrolling, minimize and tab switches. `--home-tip-only` checks
that thumbnail hover and keyboard selection show no file tooltip and that the
list-view button still has a tooltip. Add `--work-area` to run either test with
the full work area.
After lifetime, notification or test-hook changes, also run the last four and
`ad-hoc-tree-lifetime` under ASan. See the
[rollout results](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#virtual-sidebar-rollout-2026-11-09). Use
`tests/sidebar-tree.ts` for item counts, selection and row operations.
The tree probes remain outside `run-almost-all.ts`. The regular SolokPDF CI set
now includes `ad-hoc-virtual-toc`, `ad-hoc-virtual-favorites`,
`ad-hoc-virtual-tree-focus` and `ad-hoc-tree-lifetime`, using the shared list in
`tests/run-solokpdf-trees.ts`. Run only that group locally with:

```powershell
bun tools/solokpdf/run-hidden.ts -- bun tests/run-solokpdf-trees.ts --no-build
```

`--tree-only` runs the existing Vim test's tree navigation and custom shortcuts
without its document clipboard, dialog and link-hint checks.

E14's [validation record](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#e14-virtual-tree-encapsulation-2026-11-10)
maps encapsulation checks to the existing tests. `ad-hoc-tree-lifetime` includes
`event-name`, which destroys the tree synchronously during a name-change WinEvent.
Run startup/layout checks after builds finish; keep the executable hash fixed during each set.

### Controller deletion (E31)

Run `tests/controller-delete-handles.ts` through the hidden runner with Debug
and ASan. Both engines repeat 24 closes after rendering and 24 closes while a
Debug-only barrier holds a published render request. Each close checks the
pending-delete path, releases the barrier and waits for deletion before sampling
process HANDLE counts. Six warm-up closes precede each group; the process-wide
growth allowance is eight handles. The same test destroys the parent frame
while deletion is pending, then checks completion and graceful exit.

The test runs in the regular and SolokPDF CI sets; Release skips it.
It does not exercise thread-creation failure. E32's shutdown checks are below.

### Worker shutdown (E32)

Run `tests/render-cache-shutdown.ts` through the hidden runner with Debug and
ASan. Both engines cover idle exit, a published request released by stop,
a request held past the five-second stop budget, dangerous-thread UI completion
and the ten-second dangerous-thread timeout. The test checks pending-delete
draining, cleanup versus retained dependencies, exit status and ASan diagnostics.
Its measured waits place it in the regular slow tests and SolokPDF CI set;
Release skips the Debug-only injections.

`RenderCache_UnitTestStop` checks request-lock and semaphore-lock contention,
live-thread timeout, retained HANDLEs and successful retry. Run the Debug/ASan
unit tests for changes to this boundary. Normal-close regressions use
`controller-delete-handles`; related checks are `font-cache-shutdown` and
`theme-render-cancel`. This coverage does not establish bounded shutdown for
every worker or UI callback.

### Network comic cache (E30)

Run `tests/cbr-network-unrar.ts` through the hidden runner with Debug and ASan.
It needs the local administrative share (`\\localhost\c$`); an unavailable
share skips the test. It checks same-size RAR/large-CBZ updates, same-process
reload, cache hits and old Clones. Debug barriers check unpublished copies,
source changes during copying, racing publication and failed-publication
fallback. Release CI skips the barriers; the remaining checks still run.

### PDF annotations and forms

Use `ad-hoc-pdfium-annots` for annotation placement, Undo/Redo, clipboard
operations and incremental save. Use `ad-hoc-pdfium-forms` for text and choice
edits, rendering and saved values, `issue-6240` for radios and checkboxes,
and `ad-hoc-pdfium-document-js` for form initialization at open.

### Form text and search (E29)

Run `tests/form-text-cache.ts` through the hidden runner with Debug and ASan.
It warms display/editor caches before editing and checks both engines, cross-page
JS, choice/checkbox, empty fields, validation side effects, search continuation,
selection and Undo/Redo. In-place text entry also checks the floating search
count changes from zero to two and back. Related checks are
`ad-hoc-pdfium-forms`, `ad-hoc-pdfium-form-js` and `ad-hoc-pdfium-redaction-undo`.
The same test checks choice validation rejection, accepted values, saving and
JavaScript-disabled acceptance for both engines (E35).

### Signature rollback (E28)

Signature rollback (E28): run `tests/sign-rollback.ts` through the hidden
runner with Debug and ASan. It compares document state and rendering after
input errors and injected preparation failures, then retries and verifies
every saved signature. It also covers prior edits, Redo, pending/saved
signatures, a malformed field tree and failed saves. Debug-only injections
are skipped by Release CI; the remaining checks still run.
`--save-failures-only` covers cancellation, digest failures during incremental
saves, and replacement failure after a full write. It checks the destination,
pending signers and verified signatures after retrying on both engines.
`tests/sign-undo.ts` covers Undo and Redo of a prepared signature, with
and without later edits, on both engines (E40).
Use `ad-hoc-pdfium-signing` for saved signatures and certification,
`issue-5964` for clicking a signature field and `ad-hoc-sign-document`
for the dialog.

### Redaction failures (E37)

Run `tests/redact-partial.ts` and `tests/redact-no-journal.ts` through the
hidden runner with Debug and ASan. Both engines cover partial and total
failure, failed page loading, failure after annotation deletion, annotation
enumeration and reload failures, and missing or unavailable journal operations.
The tests check the warning, text, marks, overlapping FreeText, dirty state,
Undo/Redo, retry and saved output. Debug fault injection is unavailable in
Release; it skips these tests.

### Page geometry and image export (E157)

Run `tests/ad-hoc-pdfium-pagebox.ts` and `tests/convert-images-partial.ts`
through the hidden runner. Both engines cover 33 MiB page geometry, partial
and total image write failures, the source tab, and cancellation while a
page render is parked. Repeat the image export test with ASan for worker
and dialog lifetime.

### ASan builds

Build the PDFium-enabled static executable and stage both runtime DLLs with
the SolokPDF wrapper. It delegates to `cmd/build.ts`; no generated project
edits or direct MSBuild workaround are needed.

```powershell
. ./tools/solokpdf/env.ps1
bun cmd/solok-build.ts -asan
$env:SUMATRA_TEST_EXE = Join-Path $PWD 'out/dbg64_asan/SumatraPDF-static.exe'
$env:ASAN_OPTIONS = 'windows_hook_legacy_allocators=0:suppressions="' + (Join-Path $PWD 'asan.supp') + '"'
bun tools/solokpdf/run-hidden.ts -- bun tests/ad-hoc-tree-lifetime.ts --no-build
```

Run app tests outside the sandbox, on the hidden desktop. The options match
the project's ASan debugger environment, disabling legacy-allocator hooks and
loading the checked-in suppressions. The test runner copies the ASan DLL into
its isolated executable directory. The wrapper does not create a portable ZIP.
The SolokPDF ASan wrapper downloads Microsoft's pinned `14.52.37029` compiler,
CRT and ASan packages into `.work/msvc-asan`, checking their catalog hashes.
The installed Windows SDK and Visual Studio MSBuild are still required.
Compilation, linking and runtime staging use the same tools directory.
Original-app builds use the installed default toolset unless
`SUMATRA_ASAN_TOOLS` explicitly selects another directory; ASan unit-test builds
honor the same selection. Missing files fail without a toolset or LLVM fallback.
`bun tests/build-cli.ts` checks this selection without compiling.
The pinned PDFium DLL is not ASan-instrumented.
See [E16's results](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#e16-asan-build-path-2026-11-10) and the
[earlier workaround](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#e14-virtual-tree-encapsulation-2026-11-10).

### ASan CI

The [independent shutdown probe](../../tools/solokpdf/asan-shutdown/README.md)
can compare the pinned ASan runtime with the installed one.

[solokpdf-asan.yml](../../.github/workflows/solokpdf-asan.yml) adds a manual
workflow and a weekly run on Tuesday at 17:23 UTC (Wednesday 02:23 JST).
It builds with `bun cmd/solok-build.ts -asan` on a fresh hosted runner.
Only `.work/pdfium` is cached; compiled outputs are not restored. The build
fetches the pinned ASan toolset separately.

The workflow runs `atomic-pdf-save`, `ad-hoc-tree-lifetime` and
`ad-hoc-pdfium --fallback-only --no-build`. The latter reuses the existing
missing-DLL check without its cursor, dialog or screenshot checks. It verifies
search through MuPDF and the reported DLL-load error. The complete
`ad-hoc-pdfium` test still includes the same check.

For the same focused fallback check locally, use the ASan environment above:

```powershell
bun tools/solokpdf/run-hidden.ts -- bun tests/ad-hoc-pdfium.ts --fallback-only --no-build
```

Build/test failures preserve their exit status and upload logs plus the final
test's scratch files as `solokpdf-asan-output`. The lifetime and fallback steps
still run if an earlier test fails, provided the build succeeded and the run
was not canceled.
The prebuilt PDFium DLL remains uninstrumented.

GitHub requires the workflow on the default branch for
[scheduled and manual execution](https://docs.github.com/en/actions/reference/workflows-and-actions/events-that-trigger-workflows#schedule).
The repository's default branch is `solokpdf-dev`. D13/E17 are committed as
`9083edafe`; dated hosted status is in the [validation record](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#hosted-d13e17-validation-2026-11-10).

### Physical tree checks

Narrator/NVDA, real monitor DPI changes, native scrollbar thumb dragging and
real-cursor smart-bar hover are manual checks. The owner reported all F2 checks
OK on 2026-11-09. Rechecks use the owner's visible desktop.
[F2 acceptance record](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#virtual-sidebar-acceptance-2026-11-09)

From the repository root, prepare the PDF and dedicated settings in
`.work/tree-reader-check` (overwritten on each run) and launch:

```powershell
. ./tools/solokpdf/env.ps1 -Toolset v145
bun tools/solokpdf/tree-reader-fixture.ts
& ./out/dbg64/SumatraPDF.exe -for-testing -appdata "$PWD/.work/tree-reader-check/appdata" "$PWD/.work/tree-reader-check/tree-reader-check.pdf"
```

Build Debug first if needed with `bun cmd/solok-build.ts -quick`.

Screen readers: check Narrator and NVDA separately, one enabled at a time.

1. Focus the bookmarks. The tree name and `First`, `Second`, `Third` with their
   selection state are announced.
2. Right arrow on `Second` announces expansion, child `Nested` and its level;
   left arrow collapses it with the state change announced.
3. Tab/Shift+Tab move between bookmarks and favorites. The favorites tree name
   and file name are announced; right arrow on the file name exposes
   `First favorite` and `Third favorite` with level and selection.
4. Up/down in favorites, then Enter goes to the selected item's page. Check the
   keyboard context menu.
5. Filter each tree with its search box, then clear it. Results and restored
   items are announced.

Record each reader's version, result and anything not announced or not operable.

Scrollbars and DPI: use a document and settings whose bookmarks and favorites
overflow both ways; the small reader fixture cannot reach the bar ends. Switch
modes with the palette's `=Scrollbars`, or launch each with its own `-appdata`
holding `Scrollbars`. Check both trees.

| Target    | Operation and expected result                                                                                                     |
| --------- | --------------------------------------------------------------------------------------------------------------------------------- |
| `windows` | Drag both thumbs with the real cursor; the end is reachable and rows match the position.                                          |
| `overlay` | Operate both bars; the last row is not clipped and bars work after search, clear and resize.                                      |
| `smart`   | Move the real cursor in and out; thick, thin and hidden states switch, and a hidden bar takes no input.                           |
| `hidden`  | No bar shows; wheel and keys reach the end.                                                                                       |
| DPI       | Move between real monitors with different scaling; row, text and bar sizes, click positions, tooltips and selection stay correct. |

Simulated DPI changes or test-cursor success do not count as physical checks.

### Keyboard input (E12/E13)

Start with these tests before and after changing input classification.

```powershell
. ./tools/solokpdf/env.ps1
bun cmd/solok-build.ts -quick
bun tools/solokpdf/run-hidden.ts -- bun tests/ad-hoc-vim-keys.ts --no-build
bun tools/solokpdf/run-hidden.ts -- bun tests/ad-hoc-count-prefix.ts --no-build
bun tools/solokpdf/run-hidden.ts -- bun tests/keyboard-input-targets.ts --no-build
bun tools/solokpdf/run-hidden.ts -- bun tests/find-history-alt-down.ts --no-build
```

Add `keyboard-ime`, `ad-hoc-virtual-tree-focus`, `issue-1841`, `issue-5971`,
`ad-hoc-hotkeys` or `command-palette-typing` only when the changed path needs them. `keyboard-ime`
may skip when Japanese IME is unavailable. Set `SOLOKPDF_REQUIRE_JAPANESE_IME=1`
to make that a failure. The test sets composition text through the IME API
and posts keys to search and Vim input. Physical keys, OS hotkey conflicts and
real IME operation are outside active scope by owner instruction (2026-11-10).
`keyboard-input-targets` covers focus changes, toolbar and Find popups,
Alt/F10 and Vim special modes. It runs in regular and SolokPDF CI.
`find-history-alt-down` sets the UI thread's Alt state and posts system-key
press/release pairs for both find UIs. Neither test generates physical keys.
For the affected special modes and Merge PDF, use `issue-5771`, `issue-6169`,
`issue-4684` and `issue-6372` when the changed path needs them.
See the [E12](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/keyboard-investigation.md#入力先共通化の結果e122026-11-09)
and [E13](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/keyboard-investigation.md#自動テストの経路確認e13)
coverage records for the original test results.

### Settings application (E11)

For changes to application, saving or external reloads, use the existing
`command-palette-settings`, `adv-settings-home-reload` and
`adv-settings-external-reload` tests through the same runner. The first two
check both `-for-testing` and normal saving with dedicated settings files.
Recorded results are in [history.md](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#e11-settings-application-2026-11-09).

### Reader controls (B82)

Hidden-desktop Debug checks on 2026-11-29 exercised opening from Home,
switching tabs, entering a page while resizing, opening Find, and highlighting
selected text at 960 and 430 pixels (125% scaling). At both widths the page
arrows moved one page, the default PDF toolbar fit one row, and the sidebar
close button and annotation Save button were visible. Saving to a new PDF
wrote the highlight to the selected path. A temporary translation
catalog checked Japanese labels at the same widths and at 960 and 516 pixels
with 150% scaling.

- `toolbar-wrap` checks the default row, page arrows, wrap in custom layouts,
  and the file name and bounds of the annotation Save button.
- `solok-menu-layout`, `ad-hoc-toc-context-menu` and `issue-1139` check menu
  routes and bookmark wrapping. `print-dialog-multi-file` checks Windows
  print dialog entry.
- `ad-hoc-home-empty-search` checks first launch and searches that hide every
  history entry. `ad-hoc-b70-settings`, `command-palette-settings` and
  `ad-hoc-keyboard-help-content` check the old update setting and F1.
- `find-float-switch-results` checks query and match retention in both
  directions. `pdf-edit-toolbar-interaction` and `toolbar-hover-dropdown`
  check editing, the Save menu and saving in place.

### Reader UX acceptance

The reader changes on 2026-12-16 recorded targeted Debug and ASan checks and
Light and Dark checks at 100%, 125%, 150%, and 200% scaling. The subsequent
feature CI passed `uia-names`, which exercises UI Automation for reader
controls, docked Find and Properties, and sidebar list status.
[Reader verification commit](https://github.com/elle-et-noire/solokpdf/commit/548fc0435657724faaf5b592915dc59dd26299dc) · [Feature CI](https://github.com/elle-et-noire/solokpdf/actions/runs/49738348662)

The following interactive desktop checks still need a recorded result.
[Reader specification](reader-ux.md)

- Verify control visibility and access in Windows high contrast at 100%,
  125%, 150%, and 200% scaling, at widths of 430 and 960 DIP.
- Move the window between monitors with different scaling. Check the focus
  outline, popup anchors, splitter and clickable areas against their positions.
- With Narrator enabled, verify that page changes, search completion and
  cancellation, document load, and annotation save are announced while focus
  stays in place.

### Settings, Home history and English UI

Run these tests on the hidden desktop for changes to ADR-016, ADR-017 and ADR-033.

- `ad-hoc-settings-obsidian` covers the categories, search, keys, switches,
  text entry with a refused value and a theme pick. It saves Light and Dark
  screenshots under `settings-obsidian` in the test scratch directory.
- `ad-hoc-b70-settings` covers the theme choices applied at once, the file
  picker and Vim defaults, and both Settings entry buttons. It also checks that
  a legacy language shortcut does not open a dialog and that saving preserves
  the legacy update preference.
- `ad-hoc-theme-keyboard` checks the palette, theme dialog and theme cycling commands.
- `ad-hoc-e88-home-focus-hover` checks that typing T on Home starts a search.
- `recent-files-menu` checks that File omits history, Ctrl+Shift+T reopens a
  closed tab, and Home search opens the matching file from the keyboard.
- `solok-menu-layout` checks menu placement and English labels with
  `UiLanguage = ja`. `command-palette-settings` checks that the palette omits
  `UiLanguage`, including when a value is typed.

For the 2026-11-29 verification, the Debug build included a temporary German and
Japanese catalog with settings and menu labels. The app displayed English with
both the old setting and `-lang ja`.

### Startup timeout diagnostics

`ad-hoc-pdfium-window-bg` writes a separate startup log for each app launch.
If the control pipe times out, it captures the live process before ending it:
window details, stderr, a thread dump and (when cdb is available) stacks.
CI also saves the matching executable and PDBs in the failure artifact.
Verify the capture locally with `bun tools/solokpdf/run-hidden.ts -- bun tests/ad-hoc-startup-diagnostics.ts --no-build`.
The forced-timeout test passed on both engines in hosted run 42522810078;
see the [D8 audit](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#d8-hosted-validation-audit-2026-11-09).

### Desktop-dependent checks

| Check                                    | Hidden-desktop behavior                                                                                                                      |
| ---------------------------------------- | -------------------------------------------------------------------------------------------------------------------------------------------- |
| `ad-hoc-b68-window` foreground assertion | Skips when the never-shown desktop has no foreground window.                                                                                 |
| `issue-6269` foreground branch           | Skips locally without CI or `SOLOKPDF_REAL_DESKTOP=1`; its background Copy branch runs.                                                      |
| `taskbar-icon-contrast`                  | Skips with a message when the hidden desktop has no taskbar; compare pixels on a visible input desktop.                                      |
| System clipboard                         | Shared by desktops in `WinSta0`; `-for-testing` uses an app-local clipboard. Real clipboard tests require CI or `SOLOKPDF_REAL_CLIPBOARD=1`. |

The two skipped foreground branches need a visible input desktop for their
foreground assertions. Do not opt in to them during local hidden runs. DPI
awareness remains per process; window geometry and `PrintWindow` passed in the
hidden SolokPDF CI set (`issue-6113`, `ad-hoc-pdfium-window-bg`, thumbnail and
theme captures). Markdown WebView2 scrolling (`issue-6142`) and HTML loading
and thumbnail capture (`issue-6448`) also passed there. The older
`ad-hoc-md-find` probe fails at its find-bar locator: it expects `Edit` and
`Static` children, while the current bar uses a combo box and virtual status.
That failure is not established as desktop-specific.

The app blocks shell launches under `-for-testing`, including URLs, external
viewers, log files and folder selection. A test may set
`SOLOKPDF_REAL_SHELL_LAUNCH=1` for its app process only when it controls
the launch target and runs on CI or the hidden desktop. The separate desktop is not an
absolute isolation boundary: a process can explicitly target the input
desktop, system services may show UI there, and the clipboard is shared.
Processes launched outside the runner's job need separate review.

`-for-testing` stores text, bitmap, DIB, file-drop, and registered formats in
the app process. `-dbg-control` `TestClipboardText` sets and reads text;
`TestClipboardFormat` registers names, sets and reads format bytes, lists formats,
and reports the local sequence. Browser Copy stores selected text there; browser
Cut and Paste are blocked. Tests needing Windows clipboard synthesis or contention
run only in CI or with `SOLOKPDF_REAL_CLIPBOARD=1`.

The first hidden SolokPDF CI run passed 52/54 tests. `ad-hoc-vim-keys` and
`ad-hoc-count-prefix` had no focused frame and failed keyboard assertions;
both passed individually after activating their own frames. The full set was
run once, before those test changes.

`-dbg-control` `TestDpi` `["window", hwnd, dpi]` delivers a monitor scale
change to one window on the UI thread: every window then reports `dpi`, and the
window gets `WM_DPICHANGED` with its rect scaled by the ratio. It then paints
the window and replies with a `stale` line per chrome control whose frame is
not the one painted for its new size, on the screen, and per other control
whose border or scroll bars change when painted again. `["browser"]`
opens the manual's window on a blank page, since the manual itself needs the
website's docs. `dialog-dpi-restyle` uses both.

Controlled Win32 tests send window messages and set an app-local cursor through
`-dbg-control` `TestCursorPosition` (169). Use `moveTestCursor()` in
`tests/win-automation.ts` before mouse messages; `clickAt()` does this for
clicks. Two screen coordinates set the position; a request without arguments
clears it. The response is the position. The override works even when a controlled run saves
settings without `-for-testing`; it never moves the Windows pointer.

Annotating has no mode (ADR-031). A test that hovers, clicks or lists existing
annotations calls `prepareAnnotEditing(client)` in `tests/win-automation.ts`
first: it loads the current document's annotations, as picking a tool does.
`annot-no-edit-mode` checks that a click away from annotations leaves the
editor unloaded.

The Outline search field is hidden until asked for (ADR-032). A test that
types into it while visible, or captures it, calls
`toggleOutlineSearch(client, frame)` in `tests/win-automation.ts` first: it
clicks the sidebar header's search button, which focuses the field.
`sidebar-outline-search` checks the button, Esc and view switches.

With `-for-testing`, app windows open behind other windows without activation. Dialogs and new tabs opened by tests may take focus and activate on a visible desktop; local tests use the hidden desktop, so this is acceptable.
Tests that require foreground-only behavior activate their own frame through
`-dbg-control` `TestFocusState("activate")`. Tests that need normal window-state transitions can set
`SOLOKPDF_REAL_WINDOW_ACTIVATION=1` for their app process on CI or a hidden
desktop; this allows activation.

Loading `tests/winapi.ts` makes the test process per-monitor-v2 DPI aware.
Coordinates and captures therefore use physical pixels on scaled displays.

Window code never checks for tests. What the app sees of the mouse and the
foreground goes through the app input layer in `src/base/Win.cpp`
(`//--- app input`): `GetCursorPosition`, `HwndGetCursorPos`,
`GetMessageCursorPosition`, `HwndWindowFromPoint`, `HwndGetForeground`,
`ArmMouseLeave` and `TrackMouseLeave`. Only that layer knows a test cursor is set:

- a `WM_MOUSEMOVE` / `WM_NCMOUSEMOVE` that Windows makes off the test cursor
  (e.g. at a window shown or moved under the physical pointer) is dropped by a
  `WH_MOUSE` hook on the UI thread before Windows sends `WM_SETCURSOR` for it
  to the window under the pointer (E113: Home's tip went on CI, where that
  pointer rests on the frame); a posted one is dropped by a `WH_GETMESSAGE`
  hook, in modal loops too; drags pass. The pointer is shared by desktops: the
  hidden desktop gets these moves too, wherever the owner's mouse is
- the cursor and message positions are the test cursor
- the window under a point is found among the UI thread's windows only
- the foreground is the active window: another app in front on CI doesn't
  change what the app sees, as on the hidden desktop, which has none
- setting the cursor cancels Windows' mouse-leave tracking; the layer tracks
  the test cursor instead, as Windows does the pointer: one window, leave
  posted when the cursor moves off it (at once if already off), cancelled by
  a mouse capture

The layer also owns leave re-arming, for real users too: a capture cancels
leave tracking without a `WM_MOUSELEAVE`, so each window that asked for leave
(`ArmMouseLeave` / `TrackMouseLeave`) is subclassed and re-armed when its
capture ends (leave at once if the mouse is outside), and forgotten at
`WM_NCDESTROY`. Window code has no re-arm of its own (E105).

Raw `GetCursorPos`, `GetMessagePos`, `WindowFromPoint` and `TrackMouseEvent` stay
inside the layer; raw `GetForegroundWindow` only where Windows activation is the
subject (raising, `AttachThreadInput`, startup). `tests/lint-app-input.ts`
enforces this: a raw call elsewhere in `src/` fails unless its file and
function are in the lint's allowlist with a reason. Tests should send their own
mouse moves with `sendMessage` at the test cursor; post a move only to mimic
Windows' physical moves. `ad-hoc-e101-physical-moves` posts such moves to the
canvas, bookmarks tree, toolbar, page thumbnails and Home.

`setTestWindowLayout()` defaults to `"rightHalf"`: the right half of the work
area, three quarters of its height. `run-almost-all.ts` selects it explicitly.
`run-github-ci.ts` selects `"workArea"` for the whole work area. App launch
helpers use `testWindowPos()` unless a test supplies its own position.

Original-app message-driven hover, clicks, selection and tab drag-out use the
test cursor without moving the real pointer. `issue-6269` opens a second
controlled app window to test the first frame in the background; it does not
call a foreground API on the local default run. It queries the UI thread's
`GetFocus()` and `GetActiveWindow()` before and after Copy mouse-down/up.
In CI or with `SOLOKPDF_REAL_DESKTOP=1`, it activates its test frame and
sends `WA_INACTIVE` to check the popup's activation guard. The Copy test uses a
process-local clipboard, leaving the system clipboard untouched.
Copy is not a focusable virtual control.
`issue-3472`, `issue-6045`, and the
`ad-hoc-4600-*` tests still call `SetForegroundWindow`. An unlocked desktop is needed
for those native paths.

Run app-launching tests outside the Codex sandbox or any similarly restricted
runner. Inside it, WebView2 crashes with an
`msedgewebview2.exe - アプリケーション エラー` dialog and tests report
`browser not ready`.

## Hosted full suite

The [full-test workflow](../../.github/workflows/solokpdf-full-tests.yml)
runs Debug on PDFium and MuPDF in the weekly matrix. A manual dispatch
selects one engine. Leave `tests` empty for the full suite or provide a
comma-separated list for a targeted recheck. For a two-engine manual result,
record the two run IDs and the tested commit. The runner logs tests excluded
for each engine. [Current validation](README.md#status)
