# Upstream merges

## Current status (2026-11-15)

Merged through `b1a8e2257` in `4e4bc8593` (D14); see the
[latest result](#merge-result-2026-11-15). D14 validation is recorded there.
D8–D13 remain complete within their recorded scope.

Records below are oldest first. Later results update the validation recorded
at each merge; they do not establish that every test passes at current HEAD.

## Resolving ng changes

SolokPDF removed `src/ng/`, `ext/gpui/`, `cmd/ng-*.ts` and
`cmd/helper/ng-*.ts` ([ADR-041](adr/041-remove-ng.md)). Resolve upstream
changes there, and to tests deleted with them, as "keep deleted"
(`git rm` the path). Keep `SUMATRA_NG` branches in `src/shared/` and
`USE_NG` branches in tests as upstream has them.

## Checking product references

After merging, run `bun tests/lint-solok-identity.ts` and
`bun tests/lint-manual.ts`. SolokPDF CI runs the first check before both
Windows builds. Run both locally for docs-only changes, which skip CI.

Review flagged strings in the reader, command and setting generators,
portable README and manual. Use `kAppName`, `kSolokManualUrl` or
`kSourceRepoUrl` where appropriate. Fix generated text at its source.
Keep service names such as SumatraPDF Web and compatibility identifiers.
Limit any new exception to the reviewed string and file.

The scanner recognizes common build guards and checks both branches of
unknown conditions. Review computed strings and changed links by hand.
For startup or packaging changes, follow the [testing guide](testing.md)
and [product audit](product-audit.md). Check a complete ZIP, then use
separate disposable copies. Verify fallback and recovery guidance without
`pdfium.dll`. Check the installer prompt when `libsumatrapdf.dll` is
absent and the repair guidance when its size is wrong.

## Merging crash diagnostics

Keep symbol initialization on demand when merging changes to the crash
worker. Run `solok-lazy-startup` and the crash helper regression.
[ADR-048](adr/048-defer-crash-symbols.md#決定)

## Merging MuPDF error handlers

After an upstream merge, run `bun tests/lint-fz-catch.ts` and review new or
changed app-side catches. Preserve cleanup, return values and selective
rethrows when choosing a helper. [Helper definitions](../../src/shared/mupdf/fz-catch.h)

- Use `fz_catch_report` to report errors and silently consume cancellation.
- Use `fz_catch_report_except` to rethrow one specified code and report the others.
- Use `fz_catch_ignore` for an expected failure. Give the reason in the string argument.
- Use `fz_catch_code` when the handler needs the code. Report or propagate it
  with `fz_report_caught` or `fz_rethrow_caught` where required.
- Use `fz_catch_rethrow` for cleanup followed by unconditional propagation.
  Let execution reach the end of its body to run the rethrow.

On a MuPDF update, check the catch helper's dependency on MuPDF's error
state. [Patch ledger](../../ext/patches/README.md)

## Assessment (2026-10-29)

At `ece895b27`, `upstream/master` at `a30e4d642` was 71 commits ahead of the
`842ea1be5` base, bringing sidebar, Merge PDF, printing and markdown changes.
A detached trial merge found six conflicts in generated commands/settings and
debug-control IDs; it was aborted without a build or behavior check.
The planned integration branch would regenerate tables, review PDFium/Vim paths
and preserve MuPDF patches; estimated effort was 2–4 engineer-days.

## Merge result (27797acfd)

Merged `upstream/master` at `27797acfd` (75 commits from the base) on
`merge-upstream`. Upstream's sidebar command precedes SolokPDF's theme/Vim
commands; command IDs shift, but shortcuts and settings use names. Regenerated
both command and settings tables, kept SolokPDF's settings defaults, and moved
its debug-control IDs after upstream's 139. PDFium remains the default;
branding, app-data paths, and disabled update checks are retained. Vendored
MuPDF edits and patches `0065`–`0072` remain paired.

SolokPDF and ng Windows debug builds passed. Unit tests, all 15 PDFium ad-hoc
tests (including 300 fuzz inputs), the five requested keyboard/theme/update
checks, and targeted sidebar/Merge PDF tests passed. The Vim test failed once
on injected keys, then passed three reruns. Two upstream sidebar tests needed
SolokPDF's settings filename and DPI-aware click coordinates; both now pass.

Open: no known merge regression. The full suites later passed in run
41349548951; ng GUI runtime was not run. The website checkout is absent, so
generated settings docs were skipped.

## Merge result (2026-10-31)

Merged `upstream/master` at `f45967f87`, 25 commits after `27797acfd`, into
`solokpdf-dev`. Upstream brought Convert EPUB to PDF, EPUB footnote popups,
markdown code highlighting (`microlighter`), separate Explorer thumbnail and
preview handlers, temporary-file copy offers, `DisableLeftDragPan`,
`ShowThumbnailsIfNoToc`, a no-overwrite Convert PDF to Images, clipped image
rects, faster search, unique crash minidumps, a GPUI update and MuPDF patch
`0073` (EPUB footnotes, paired with its vendored edits).

Conflicts:

| File                                                                    | Resolution                                                                                                                                |
| ----------------------------------------------------------------------- | ----------------------------------------------------------------------------------------------------------------------------------------- |
| `cmd/gen-commands.ts`                                                   | Upstream's three commands first, SolokPDF's theme/Vim commands after; regenerated `Commands.h/.cpp`.                                      |
| `src/Settings.cpp`, `src/ng/Settings.cpp`                               | Regenerated with both settings generators (merged cleanly); SolokPDF defaults kept.                                                       |
| `src/SumatraControl.cpp`, `tests/control.ts`                            | Upstream took debug-control 140–144; SolokPDF's moved to 145–150.                                                                         |
| `src/SumatraPDF.cpp`                                                    | Save-as name: upstream's open-cache base name plus SolokPDF's data-backed PDFium name. Crash message: upstream's wording with `kAppName`. |
| `tests/issue-5819.ts`, `tests/issue-6252.ts`, `tests/run-almost-all.ts` | Kept SolokPDF's `SETTINGS_FILE` and test order on top of upstream's rewrites.                                                             |

`issue-6407`, `issue-6437` and `issue-6444` now write `SETTINGS_FILE`.
`gen-code.ts` could not regenerate virtual-key tables (no `cl` on PATH); the
command, settings and flag generators ran and match.

Tests: `solok-build -dbg` passed; 104622 unit tests passed; 36/36
`run-solokpdf-ci.ts`. Merge-touched upstream tests on PDFium and MuPDF: 5819,
5924, 6230, 6252, 6360, 6402, 6407, 6433, 6434, 6435, 6437, 6444 and
`ng-embedded` passed. `issue-6441` passed on MuPDF only (PDFium image rects
ignored clip paths; fixed separately, B48). Failing on both engines here:
`convert-epub-to-pdf`, `issue-6431` and `issue-6439` click dialog or canvas
controls, which this locked desktop drops (as B37/B39; `annot-nudge` fails the
same way before the merge); `installer-desktop-shortcut` and `issue-6442` find
the installer's checkboxes overlapping by 1 px with upstream's added
thumbnails option, in layout code identical to upstream's. The ng build and
full suites were not run then. All five tests passed on both engines in hosted
CI run 41349548951.

## Merge result (2026-11-02)

Merged `upstream/master` at `254c2ae7c`, 80 commits after `f45967f87`, into
`solokpdf-dev`. Upstream brought EU Trusted List and revocation validation,
validation at signing time, the Signatures sidebar and `CmdShowSignatures`,
LIT/ebook/RTF fixes, Ctrl+drag highlights, `CmdDebugSaveSettings`, extra Home
tabs with a "+" button, thumbnail progress, GPUI, ng/wasm work, and MuPDF
patches `0074`–`0082`. All vendored patch names appear in the patch ledger.

Conflicts:

| File                                              | Resolution                                                                                        |
| ------------------------------------------------- | ------------------------------------------------------------------------------------------------- |
| `cmd/gen-commands.ts`, generated commands         | Upstream's commands first, SolokPDF's theme/Vim commands after; regenerated.                      |
| Generated settings                                | Regenerated both versions from merged generators; SolokPDF defaults retained.                     |
| `src/SumatraControl.cpp`, `tests/control.ts`      | Upstream IDs 145–148; SolokPDF IDs moved to 149–154.                                              |
| `TabsCtrl.cpp`, sidebar and ng shell              | Kept SolokPDF theme colors and close buttons; added Home sizing and themed "+"; kept ng branding. |
| `MergePdf.cpp`, `PdfTools.cpp`, shared MuPDF code | Kept PDFium encrypted-file handling and upstream tool keys, widgets and signature validation.     |
| Properties, exports, test list                    | Kept PDFium dates, EPUB ISO dates and extra exports; combined upstream tests with SolokPDF order. |

Signed PDFium tabs use the hidden MuPDF editor for the signature list and
validation, after PDFium finds nonempty signature contents. Unsigned PDFium
tabs leave the editor unloaded. Ctrl+drag highlight uses the shared selection
path on PDFium tabs.

SolokPDF and ng Windows debug builds passed. The debug unit runner passed
104843 tests with each engine. The PDFium CI set passed 39/39; the MuPDF run
passed 36/39, with three PDFium-specific assertions in `sig-status`,
`catalog-layout` and `theme-switch` inapplicable to MuPDF. Both engines passed
`issue-6467`, `issue-6468`, `create-annot-enters-edit-mode`, RTF, encrypted PDF
tools and password reuse. `issue-6455` passed on both with the VS compiler
environment; `issue-6448` and `issue-6459` failed on both (no WebView thumbnail
and no PDF after the simulated Convert click).

The locked desktop prevented the foreground/click checks in `issue-6269`,
`issue-6385`, `issue-6464` and `sig-validation` on both engines. `issue-5918`
did not switch to the next Markdown file; `issue-6380` saw no WebView resource
requests. Network-dependent EU Trusted List and revocation probes and the large
external RTF corpus were skipped.

Later test-cursor and DPI fixes removed the general cursor-input constraint;
foreground popups still need an unlocked desktop.

Follow-up commits `c97ca137f` restored the upstream vs2022 projects, and
`0522b0580` passed PDFium tabs' passwords to PDF Info and extraction after
review.

## Merge result (2026-11-08)

Merged `upstream/master` at `8b716234f`, 207 commits after `254c2ae7c`, into
`solokpdf-dev` (D7). Upstream brought PDF layers, the measuring tool, Replace
Image, Mirror Pages, Trim Pages To Selection, Read Columns, Count Words, Show
Selected Text, the page info bar, tab groups, Ctrl+Shift+T window reopen,
toolbar wrapping, auto-scroll timer, `InvertMouseWheel`, `FitWidthPercent`,
`TabsEqualWidth`, `TocWrapText`, mouse side-button and media-key shortcuts,
Previous/Next Chapter, Open from URL, OFD documents, link `/QuadPoints`, KiCad
JavaScript menus, Arabic copy fixes, markdown-it, MuPDF patches `0083`–`0085`
and a refactor moving duplicated orig/ng functions into `src/shared/*Common.cpp`.

Conflicts (48 files):

| File                                                        | Resolution                                                                                                                                                             |
| ----------------------------------------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `build.yml`, `linux-daily.yml`, `.gitignore`                | Workflows stay deleted; `.gitignore` is the union.                                                                                                                     |
| `cmd/gen-commands.ts`, settings generators, generated files | Upstream's entries first, SolokPDF's after; regenerated, SolokPDF defaults kept. Both added Ctrl+T → CmdNewTab; one kept. No other default shortcut collides.          |
| `SumatraControl.cpp`, `tests/control.ts`                    | Upstream ids to 162 (161–162 ng only); SolokPDF's 163–173. `lint-control-ids` passes.                                                                                  |
| `ext/patches/README.md`                                     | SolokPDF's patches renamed `solok-0001`–`solok-0020` in their own table, applied after upstream's numbered ones; none shares a MuPDF file with `0083`–`0085`.          |
| Moved to `*Common.cpp`                                      | SolokPDF's edits re-applied there: thumbnail colors and pending flag, PDFium encryption in the command context, editor routing for signatures and attachments, probes. |
| `Canvas.cpp`, `WindowBase.cpp`, `Win.cpp`, `MainWindow.cpp` | Kept key-scroll amounts, test activation and clipboard helpers with upstream's lifetime checks; upstream's removed unused helpers stay removed.                        |
| Theme UI, tabs, TOC, palette, settings dialogs              | Kept SolokPDF colors, every-tab ✕ and single settings screen; the pinned Home tab has no ✕; wrapped TOC rows draw with SolokPDF's hover.                               |
| `EngineBase.cpp`, `RenderCache.cpp`, `EngineMupdf.cpp`      | Upstream's retired page-text list; SolokPDF's `RenderViewPage` with upstream's `RenderWasDropped`; OFD signatures/attachments with PDFium editor routing.              |
| Tests                                                       | Upstream tests write `SETTINGS_FILE` and use the test cursor; SolokPDF's test order stays first in `run-almost-all.ts`.                                                |

Follow-ups for PDFium tabs and SolokPDF defaults:

| Feature                                               | PDFium status                                                                                       |
| ----------------------------------------------------- | --------------------------------------------------------------------------------------------------- |
| Link `/QuadPoints` (#6472)                            | Read with `FPDFLink_GetQuadPoints`; hit test shared with MuPDF.                                     |
| JavaScript menu links (#6503)                         | Already from the editor's links; passes.                                                            |
| Attachment numbers                                    | Copied to PDFium's TOC entries (were -1).                                                           |
| `elementsGeneration`                                  | PDFium frees no elements; the canvas adds the editor's generation, whose elements PDFium hands out. |
| Layers (#6486)                                        | Hidden: PDFium draws default states and can't change them.                                          |
| Measure snapping (#750)                               | PDFium path points.                                                                                 |
| Replace Image / Edit Image in Another App             | Hidden: PDFium wouldn't show the replaced image.                                                    |
| Mirror, Trim To Selection, Count Words, Selected Text | Work unchanged.                                                                                     |
| Read Columns                                          | Fixed for overlay scrollbars on both engines.                                                       |
| Arabic copy (#6483, #6485, #6488)                     | Spaces and ligatures fixed; ActualText words stay in visual order.                                  |
| Page info bar                                         | PDF version, Encrypted and Signed from PDFium.                                                      |
| Theme colors                                          | Page info bar takes the toolbar's canvas color; Layers and Signatures lists the sidebar's.          |

Upstream tests assume upstream defaults: `issue-6476` now keeps the Home
tab, `issue-6221` uses Windows scrollbars, `issue-6469` expects no list
focus ring (SolokPDF dropped it), and on PDFium `issue-6486` and
`replace-image` check that the features are hidden and `issue-6485` checks its
ligature lines. `replace-image` saves the edited image again until the file
watcher, which starts on its own thread, sees it. The ng settings golden file
gains `FavoritesManualOrder`, which upstream added without updating it.

Tests: SolokPDF and ng Windows debug builds passed; `lint-command-ids`, `lint-control-ids`,
`lint-desktop-input`, `lint-system-clipboard` and `lint-posted-tasks` passed.
The debug unit runner passed 105092 tests and ng `test_util` 106830. The
SolokPDF CI set passed 62/64 after the last change; `ad-hoc-pdfium-commands`
then gained the two hidden image commands as intended differences and passed,
and `ad-hoc-selection-outlines` passed four reruns. 61 merge-touched upstream
and SolokPDF tests ran on PDFium and 56 on MuPDF (step-4 features, tabs, TOC,
thumbnails, auto-scroll, mouse buttons, tab groups, keyboard, IME, theme keys):
all pass except `issue-4788` on both engines (fixed after the merge: it
now measures with `DocumentColorsFollowTheme = off`, since smart colors tint
the page with Light's #f2f2f2) and `overlay-scrollbar-theme` on PDFium (screen capture needs a
visible desktop). Not done: the full suites, a dark/light screenshot check of
the new UI, and byte verification of the MuPDF patch ledger (no pristine
1.28.5 checkout here).

Review fixes: signed OFD files lost their signature bar because the merge
took every EngineMupdf document for a PDF (`issue-1909`); upstream's
keyboard focus ring returned to the thumbnails sidebar and is off again
(`issue-6469` now checks the ring's state after Down); a PDFium tab no
longer clears layer states a MuPDF tab saved. Read Columns now centers a
column on the page area beside an overlay scrollbar (B74), and `issue-6221`
checks Mirror with overlay scrollbars against the page rect (B75). These review
fixes were complete at merge time; the remaining validation was tracked in D8–D11
and completed in the follow-ups below.

2026-11-09 follow-up: scheduled run
[42522810078](https://github.com/elle-et-noire/solokpdf/actions/runs/42522810078)
tested the post-merge source `99ba47b52`. Both engines built successfully;
PDFium passed 574/584 tests and MuPDF 577/587. D9's
[failure record](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#d9-scheduled-suite-failures-2026-11-09) lists the
11 distinct failures.
Later 2026-11-09 follow-up: D9's eleven targets passed three hosted runs per
engine. The merged-UI Light/Dark check (D10) and MuPDF patch-byte check (D11)
are also complete; see the results linked at the top. No full suite was rerun.

## Merge result (2026-11-15)

Merged `upstream/master` at `b1a8e2257`, 131 commits after `8b716234f`,
into `solokpdf-dev` (D14, merge commit `4e4bc8593`). Upstream adds
Save Trimmed Pages As, View As Hex, Custom AI chat, Close Tabs of Missing
Files and `KeepMissingSessionTabs`; Extract Pages and Convert to Images
cover more document types. It shares annotation loading, narrows engine and
UI interfaces, renders MuPDF pages into cached BGRA buffers, reuses the open
engine for thumbnails, extracts MuPDF text from display lists, joins wrapped
copy lines, reduces background painting and scrollbar updates, and fixes
lifetimes around rendering, tabs, find, drags and save prompts. Dependencies
include libjpeg-turbo 3.2.1, djvudec, GPUI and MuPDF patches 0086–0087.

Conflicts (34 files):

| Files                                                                   | Resolution                                                                                                                                                                                                                                 |
| ----------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| Command/flag generators; Commands, Flags and both Settings outputs      | Upstream entries first, SolokPDF commands/flags after; regenerated. SolokPDF defaults and retired color flags stay as before. No new upstream default shortcut clashes with Ctrl+,, Vim or theme keys.                                     |
| premake5.files.lua; TestApp.cpp                                         | Union with the new JPEG SIMD layout. Keep TestTree.cpp and a guarded testapp flag for three SolokPDF tree tests; drop the unused old app/layout/tab harness. vs2022 matches upstream exactly.                                              |
| EngineAll.h, EngineCreate.cpp, EngineMupdf.cpp                          | Keep PDFium creation, selection, render probe and EditorLoad routing; move annotation entry points into upstream's shared implementation. Preserve redaction, source retention, signature Undo and operation-failure behavior.             |
| AnnotEditToolbar.cpp                                                    | Shared loader takes EngineBase; loading routes through the editor for editing. Remove the old direct EngineMupdf loader.                                                                                                                   |
| SumatraControl.cpp, tests/control.ts                                    | Keep upstream IDs through 164 and its holes; SolokPDF IDs are 165–176. Shared control framing is unchanged.                                                                                                                                |
| HomePage, RegistryPreview, CrashHandler                                 | Move promo suppression and version attribution into HomePageCommon. Keep branding, crash policy and SolokPDF-data paths with the PE build ID.                                                                                              |
| Theme/settings dialogs; BrightnessContrast and SignDocument common code | Keep the single Settings screen, SolokPDF label/button colors, and PDFium signing. Use upstream's renamed button styling helper.                                                                                                           |
| OverlayScrollbar.cpp, Win.cpp, MainWindow.cpp                           | Shared thumb geometry retains SolokPDF RTL behavior, guarded from ng; keep keyboard/Vim/IME, test cursor, activation and clipboard helpers. Keep upstream JS submenus and remove unused window-size helpers.                               |
| SumatraPDF.cpp and Common; ng/SumatraPDF.cpp                            | Keep render-color snapshots and shutdown retention with upstream lifetime checks. Annotation visibility calls SetHideAnnotations. Thumbnails share the open PDFium engine and retain theme metadata, pending state and stale-batch checks. |
| Orig/ng unit tests, ng/test_util, run-almost-all.ts                     | Use upstream's shared parser tests with SolokPDF's retired flags removed; keep high-contrast coverage and SolokPDF order after issue-5978. Remove upstream-deleted tests.                                                                  |

Fork preservation audit: compared the SolokPDF hunks from `8b716234f..0e0d4f651`
for all 153 overlapping files under src/, cmd/ and tests/. Added behavior survives
in place or at the shared location. Intentional removals: unused EngineDump flag;
the old TestApp launcher (the tree test calls TestTree directly); obsolete
annotation/Undo forwarding wrappers and uncalled ResizeHwndToClientArea;
duplicate parser tests moved upstream; disabled caption-paint and file-checker
loops. Generated numeric tables change by regeneration. Upstream removed
`TestVirtTree`'s hit mode (3e2e764dd), which `issue-6464` (SolokPDF CI) uses; a
follow-up restores it as SolokPDF code. Upstream's other deleted control commands
and harness flags have no SolokPDF caller.

MuPDF patches 0086–0087 are in the upstream table; solok-0001–0023 remain in
their own table after it. Neither new patch touches a SolokPDF-patched file.
A fresh 1.28.5 tree plus all 93 patches reproduces all 1410 vendored files
byte for byte. No new vendored edit was needed.

| Feature                       | PDFium status                                                                                                                                                                          |
| ----------------------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Save Trimmed Pages As         | Initially wrote nothing. Now uses the lazy editor; the copied encrypted PDF reuses its unlocked key. CropBox geometry and encryption are tested.                                       |
| Extract Pages                 | Existing PDF file tools remain; retained-input editors now record a verified source version so encrypted tabs can pass their key. Non-PDF extraction is upstream's vector path.        |
| Convert to Images             | The open PDFium engine renders exports, including encrypted input; the editor stays unloaded.                                                                                          |
| Page text / joined copy lines | PDFium's own text API; horizontal LTR wraps share MuPDF's paragraph heuristic. Rotated/RTL lines keep their source breaks. The test selection helper now includes the final character. |
| Open-engine thumbnails        | Share the live PDFium engine with a reference; no editor for routine thumbnails. Keep theme colors and stale-render rejection.                                                         |
| JavaScript submenus           | Existing document-JS editor path uses upstream's nested menu data.                                                                                                                     |
| Annotation loading            | Shared loader, with PDFium editing routed through the lazy editor.                                                                                                                     |

Follow-ups also correct RGB-order background initialization after upstream's
BGRA render-target change; the existing RenderCache color unit test caught it.
PDFium's fonts, antialiasing, resolution and rendering color path are unchanged.
The new ad-hoc D14 test is registered in SolokPDF CI and the regular test list.
The new session tests use SETTINGS_FILE; copy/menu tests use the process-local
clipboard helpers.

Validation (local Debug, hidden desktop, after the follow-ups): SolokPDF and
ng Windows debug builds passed. Unit tests passed with each engine (105971
on the PDFium solution); ng `test_util` passed 106669 after its settings
golden test learned that SolokPDF retired `SelectionColor`. All five lint
tests passed.

`run-solokpdf-ci` passed 89/90 on PDFium and 86/90 on MuPDF. The shared
failure, `issue-6464-tab-layout`, needed the restored `TestVirtTree` hit
mode; `issue-6464` then passed on both engines. MuPDF's other three
(`ad-hoc-pdfium-sig-status`, `ad-hoc-pdfium-catalog-layout`,
`ad-hoc-pdfium-links`) assert PDFium behavior; the MuPDF hidden-button link
code is unchanged from before the merge.

Upstream's changed tests (`ad-hoc-chapters`, `background-tab-reload`,
`caption-capture-loss`, `close-window-with-dialog`, `copy-join-lines`,
`custom-ai-ui`, `custom-ai`, `f7-ends-placement`, `find-ui-one-at-a-time`,
`hex-view`, `issue-3940`, `issue-5875`, `issue-6439`, `issue-6505`,
`issue-6506`, `issue-6509`, `issue-6517`, `issue-6520`,
`menu-bar-armed-deactivate`, `next-file-save-prompt`,
`page-links-fresh-engine`, `pending-tab-freed-session-state`,
`reload-keeps-fullscreen-layout`, `scrollbar-capture-loss`,
`session-restore-broken-file`, `tab-switch-ends-modes`,
`tab-switch-presentation`) passed on both engines. `codex-provider` ran the
Codex CLI on PATH instead of its mock: on Windows its `PATH` override sat
beside the inherited `Path` key and was ignored. Fixed in `25de8e3c6`; it passes.

SolokPDF tests touched by conflicts passed on both engines: `keyboard-ime`,
`ad-hoc-theme-keyboard`, `theme-document-background`, `theme-render-cancel`,
`ad-hoc-pdfium-theme`, `ad-hoc-pdfium-tiles`, `render-selections-8bpp`,
`pdf-tools-encrypted`, `password-dialog-reuse-instance` and
`theme-control-background` (after its wait also covers the dialog's
drop-down, created after the titled window). `overlay-scrollbar-theme` needs
a visible input desktop for screen pixels ([testing](testing.md)).

Hosted CI: run
[43716827963](https://github.com/elle-et-noire/solokpdf/actions/runs/43716827963)
failed `auto-reload-unsaved` (MuPDF `other-text`: the click after a tab move
missed the field during relayout); after `48e9f484a` made the test wait and
retry, run
[43718747287](https://github.com/elle-et-noire/solokpdf/actions/runs/43718747287)
passed. Full suites not run.
