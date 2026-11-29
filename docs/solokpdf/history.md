# SolokPDF history

Measurement and work log, oldest first. Current behavior is in
[features.md](features.md) and [limitations.md](limitations.md); open items are in [backlog.md](backlog.md).
Condensed measurements are in [data/](data/).
The [current status](README.md#status) summarizes the latest verification.

## Navigation

| Topic                           | Records                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                      |
| ------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| Earlier validation              | [E70 hosted recheck](#hosted-recheck), [E38 hosted ASan](#e38-runtime-correction-2026-11-11), [D13/E17 hosted results](#hosted-d13e17-validation-2026-11-10), [D12 successful regular CI](#d12-hosted-evidence-2026-11-10), [E16 local ASan checks](#e16-asan-build-path-2026-11-10), [F2 owner acceptance](#virtual-sidebar-acceptance-2026-11-09)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                          |
| Earlier suite failures          | [D9 failures at `99ba47b52` and local triage](#d9-scheduled-suite-failures-2026-11-09), [E70 failures at `b12535517`](#e70-scheduled-suite-failures-2026-11-15)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                              |
| Merge follow-ups                | [D10 Light/Dark review](#d10-merged-ui-review-2026-11-09), [D11 MuPDF patch verification](#d11-mupdf-patch-verification-2026-11-09)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                          |
| UI polish audit (2026-11-16)    | [E77 findings](#e77-ui-polish-audit-2026-11-16)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                              |
| Monkey test (2026-11-16)        | [E71 monkey test](#e71-monkey-test-2026-11-16), [E72 quit with pending input](#e72-quit-with-pending-input-2026-11-16), [E73 form targeting](#e73-monkey-form-targeting-2026-11-16), [E74 find callback](#e74-find-callback-after-tab-switch-2026-11-16)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                     |
| Performance review (2026-11-16) | [E59 default-app log](#e59-startup-default-app-log-2026-11-16), [E60 catalog](#e60-catalog-read-at-load-2026-11-16), [E61 page handles](#e61-pdfium-page-handles-2026-11-16), [E62 MuPDF tiles](#e62-mupdf-route-tiles-from-the-probe-2026-11-16), [E63 MuPDF links](#e63-mupdf-links-from-the-probe-2026-11-16), [E64 lazy rows](#e64-lazy-tree-row-measuring-2026-11-16), [E65 file buffer](#e65-shared-file-buffer-2026-11-16), [E66 snapshot pages](#e66-themed-snapshot-pages-2026-11-16), [E67 wrapped URLs](#e67-soft-wrapped-urls-2026-11-16), [E68 annotation lists](#e68-annotation-lists-without-the-editor-2026-11-16), [E69 palette hit test](#e69-palette-hit-test-on-the-runner-2026-11-16)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                   |
| 2026-11-13 review fixes         | [E39 full saves](#e39-full-pdf-saves-2026-11-15), [E40 signature undo](#e40-signature-undo-2026-11-15), [E41 Vim modifiers](#e41-vim-modifier-keys-2026-11-15), [E42 page text](#e42-retired-page-text-2026-11-15), [E43 outline limit](#e43-pdfium-outline-limit-2026-11-15), [E44 expander](#e44-tree-expander-click-2026-11-15), [E45 favorites](#e45-favorite-click-navigation-2026-11-15), [E46 thumbnail colors](#e46-reflowable-thumbnail-colors-2026-11-15), [E47 hidden thumbnails](#e47-hidden-page-thumbnails-2026-11-15), [E48 shortcuts OK](#e48-shortcuts-dialog-ok-2026-11-15), [E49 named shortcuts](#e49-named-shortcut-keys-2026-11-15), [E50 wheel deltas](#e50-small-tree-wheel-deltas-2026-11-15), [E51 key capture](#e51-shortcut-key-capture-focus-2026-11-15), [E52 auto-scroll](#e52-auto-scroll-key-target-2026-11-15), [E53 partial text](#e53-partial-page-text-2026-11-15), [E54 form reads](#e54-form-value-reads-2026-11-15), [E55 lock](#e55-pdfium-lock-serialization-2026-11-15), [E56 tile cost](#e56-smart-theme-tile-cost-2026-11-15), [E57 large outlines](#e57-large-outlines-in-the-virtual-tree-2026-11-15), [E58 flat outlines](#e58-flat-outline-open-2026-11-15) |
| Independent review (2026-11-11) | [SOL1–SOL3 corrections](#sol1sol3-corrections-2026-11-11), [E38 shutdown investigation](#e38-shutdown-investigation-2026-11-11), [E38 runtime correction](#e38-runtime-correction-2026-11-11)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                |
| Boundary refactors (2026-11-10) | [E14 tree encapsulation](#e14-virtual-tree-encapsulation-2026-11-10), [tree layout](#virtual-tree-layout-boundary-2026-11-10), [PDFium runtime](#pdfium-runtime-boundary-2026-11-10), [key state](#keyboard-state-boundary-2026-11-10)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                       |
| Earlier implementation          | [E13 route checks](#e13-keyboard-route-checks-2026-11-09), [E12 input targets](#e12-input-target-classification-2026-11-09), [E11 settings](#e11-settings-application-2026-11-09), [sidebar rollout](#virtual-sidebar-rollout-2026-11-09)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                    |
| Keyboard input                  | [Initial review](#keyboard-input-review-2026-11-04), [current routing and E12/E13 results](keyboard-investigation.md)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                        |
| Startup and memory              | [Performance measurements](#phase-4-performance-measurements-and-changes), [system font cache](#system-font-cache-2026-10-26), [empty-window memory](#empty-window-direct2d-memory-2026-11-04)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                               |
| Project origin                  | [Baseline](#baseline-2026-10-24), [engine map](#engine-map-at-baseline-842ea1be5), [portable identity](#phase-5-portable-development-identity)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                               |
| Completed work                  | [Backlog archive](#completed-backlog), [upstream merges](upstream-merges.md), [review reports](archive/README.md)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                            |

See [current validation](README.md#validation-as-of-2026-11-20) for the latest
hosted results and [D13/E17](#ci-coverage-expansion-2026-11-10) for the
original coverage expansion.
The completed E18–E37 reviews and fixes have these records:

- E21: [Color-stage selection](#e21-color-stage-policy-2026-11-10) and
  [effective color inputs](#e21-effective-color-inputs-2026-11-10).
- E19: [Render execution and output contracts](#e19-render-results-2026-11-10).
- E22: [Cache dependencies and invalidation](#e22-cache-contracts-2026-11-10).
- E18: [Read results and lazy-editor side effects](#e18-read-contracts-2026-11-10).
- E20: [Document inputs, ownership and teardown](#e20-document-lifetime-2026-11-10).
- E23–E25: [Operation review, findings and validation](#e23e25-structure-and-code-review-2026-11-10).
  [Priorities, scope correction and completed synthesis](#e25-review-synthesis-2026-11-10).
- E26: [Automatic reload and unsaved edits](#e26-automatic-reload-2026-11-10).
- E27: [Missing source and unsaved edits](#e27-missing-source-2026-11-10).
- E28: [Signature rollback](#e28-signature-rollback-2026-11-10).
- E29: [Form text cache](#e29-form-text-cache-2026-11-10).
- E30: [Network comic cache](#e30-network-comic-cache-2026-11-10).
- E31: [Controller-delete handles](#e31-controller-delete-handles-2026-11-10).
- E32: [Worker shutdown](#e32-worker-shutdown-2026-11-10).
- E33: [Text extraction failure](#e33-text-extraction-failure-2026-11-10).
- E34: [Dialog targets](#e34-dialog-targets-2026-11-10).
- E35: [Choice validation](#e35-choice-validation-2026-11-10).
- E36: [Committed edit notification](#e36-committed-edit-notification-2026-11-11).
- E37: [Redaction failures](#e37-redaction-failures-2026-11-11).

## Baseline (2026-10-24)

- The initial repository had no commits or files. Its `origin` remains
  `git@github.com:elle-et-noire/solokpdf.git`.
- Added `upstream=https://github.com/sumatrapdfreader/sumatrapdf.git` for future
  merges; no upstream history was rewritten.
- Fetched full SumatraPDF history and checked out branch `solokpdf-dev` at
  `842ea1be52b1a708c3cf60fe8d42a51cab536d34`. No local commits or pushes
  existed when the baseline was captured.
- Read `readme.md`, `agents.md`, Premake definitions, original build/test
  scripts and CI configuration. Only the original Windows application is in scope.
- Environment: VS Community 2026 18.11.1 at `D:\vs2026`, MSVC
  14.51.36231 (v145), Windows SDK 10.0.26100.0. v143 is absent.
- Bun 1.3.11 is installed locally under ignored `.work/tools/`.
  Archive: `https://github.com/oven-sh/bun/releases/download/bun-v1.3.11/bun-windows-x64.zip`.
  Observed SHA-256: `066f8694f8b7d8df592452746d18f01710d4053e93030922dbc6e8c34a8c4b9f`.
  This hash was calculated after download, not independently authenticated.
- Build script imports `minio` even when no website checkout exists. Installed
  `minio@8.0.6` and `prettier@3.6.2` in ignored `.work/build-deps/`.
- Generated VS projects using `bin/premake5.exe vs2022`. Never hand-edit projects.
- Initial failures: VS not on PATH; missing Bun package; sandbox SDK lookup
  denied; missing v143. Build uses a local MSBuild
  `ForceImportBeforeCppProps` override to select installed v145 without
  modifying upstream source. Windows 7 compatibility is unverified.
- Unmodified debug build **passed**. Initial
  links of newly created PE files intermittently returned LNK1104; retrying
  without source changes passed. The cause was not established; no security
  settings were changed.
- Official `bun cmd/run-unit-tests.ts -dbg` **failed on the unmodified baseline**:
  `ClipboardImage_ut.cpp:88`, `len(dib) > sizeof(BITMAPV5HEADER)`, followed by
  access violation at line 90. The baseline suite failed.
  `GetClipboardData` later lost the open
  clipboard on this host. ESET's `ebehmoni.dll` and ATOK's TIP were injected;
  the culprit was unconfirmed. Per-read opens and retries fixed the test, and
  the unit suite passed 11 consecutive runs.

## Engine map at baseline (842ea1be5)

| Responsibility     | Existing implementation / integration boundary                                                                                                                                    |
| ------------------ | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Engine abstraction | `src/shared/EngineBase.{h,cpp}`; ref-counted lifetime; `RenderPage` returns owned `Pixmap`; cached text and asynchronous extraction                                               |
| Engine selection   | `src/shared/EngineCreate.cpp`, `CreateEngineForKind`; PDF, XPS and Markdown currently select MuPDF                                                                                |
| PDF implementation | `src/shared/EngineMupdf.{h,cpp}`; vendored MuPDF 1.28.5; document, page and render locks; per-thread contexts                                                                     |
| Display/navigation | `src/shared/DisplayModel.{h,cpp}`, `DocController`; engine coordinates and navigation history; UI dispatches `Navigate(-1/1)`                                                     |
| Render cache       | `src/shared/RenderCache.{h,cpp}`; queued background tile rendering, abort cookies, cache eviction, postprocessing; engine must support clipped tiles and close during queued work |
| Text               | `src/shared/TextSelection.cpp`, `TextSearch.cpp`; consume engine text with one bounding box per Unicode codepoint                                                                 |
| Links/outline      | Engine methods `GetElements`, `GetElementAtPos`, `GetNamedDest`, `GetToc`; existing destination and TOC types can be reused                                                       |
| Sessions           | `src/TabGroupsManage.cpp`, shared header and generated settings; UI-level tab/session management                                                                                  |
| Build integration  | `premake5.files.lua` and `premake5.lua`; regenerate using official Premake                                                                                                        |

MuPDF-specific annotation/form APIs extended beyond EngineBase at baseline.
The PDFium engine later gained a lazy hidden MuPDF editor for annotations,
forms and signatures. Thumbnail/print cloning can temporarily open another
engine instance, as the existing EngineBase contract permits.

PDFium public `fpdfview.h` requires serialization of **all** calls across the
process, including calls on different documents. A per-document mutex alone
would be insufficient. Destruction must use the same global synchronization.

The baseline `vs2022` build used `tools/solokpdf/env.ps1 -Toolset v145`
because v143 was absent on that host.

## Phase 2: independent renderer

Pin: PDFium **158.0.8111.0**, release `chromium/8111`,
[bblanchon/pdfium-binaries](https://github.com/bblanchon/pdfium-binaries/releases/tag/chromium/8111).
`cmd/solok-fetch-pdfium.ts` downloads `pdfium-win-x64.tgz`, verifies GitHub's
published SHA-256 **before extraction**, and stages it under `.work/pdfium/`.

```text
https://github.com/bblanchon/pdfium-binaries/releases/download/chromium/8111/pdfium-win-x64.tgz
SHA-256 3452d11031050ec65e57f180215b57b9e6d465e3fbedafa8a77ad90885c7d23e
```

The archive's `args.gn` confirms x64 Windows, Release, no V8, no XFA, no
PartitionAlloc. The fixed branch's `build_overrides/pdfium.gni` defaults to
AGG and FreeType (`pdf_use_skia_override=false`). No Skia backend was built or
benchmarked here. Renderer selection must not be guessed: `fpdfview.h` warns
that selecting an unavailable renderer can crash during initialization.

```powershell
. ./tools/solokpdf/env.ps1 -Toolset v145
bun cmd/solok-build-probe.ts
New-Item -ItemType Directory -Force out/render | Out-Null
./out/pdfium-probe/pdfium-render.exe paper.pdf 4 144 out/render/page4.png --repeat 5
# Optional: --lcd, --scale 2 (points-to-pixels), --dll <absolute-or-relative-path>
bun experiments/pdfium/compare.ts .work/corpus/attention-1706.03762v7.pdf
```

`experiments/pdfium/render.cpp` is independent of SumatraPDF. It uses custom
file reads (Unicode paths, bounded offsets), explicit DLL loading, WIC PNG
output, RAII cleanup, dimension/allocation limits and JSON metrics. DPI and
scale are alternatives; 72 DPI equals one pixel per PDF point. `--scale`
overrides the positional DPI. Process memory is sampled before initialization
and after rendering, excluding PNG encoding. It is not a PDFium allocator trace.
The probe intentionally rejects files above 4 GiB and images above 64M pixels.

Corpus: [Attention Is All You Need, arXiv:1706.03762v7](https://arxiv.org/abs/1706.03762v7),
downloaded from `https://arxiv.org/pdf/1706.03762v7` into ignored `.work/corpus/`.
Observed PDF SHA-256:
`bdfaa68d8984f0dc02beaca527b76f207d99b666d31d1da728ee0728182df697`.
The PDF is not redistributed in Git or the portable package.

Comparison results:

- Pages 3 and 4, 96 and 144 DPI, PDFium normal/LCD and the baseline's
  `sumatrapdf-tool draw -A 8` (MuPDF 1.28.5). Matching page pixel dimensions.
- PDFium normal and LCD PNGs are byte-identical in these four comparisons.
- Full pages were visually inspected for body text, fractions, subscripts,
  Greek symbols, vector diagrams and thin lines. No missing formula glyphs or
  displaced content was observed on these pages. This is limited visual evidence,
  not a broad correctness or readability score.
- PNG probe runs report initialization, document/page loading, render samples,
  PNG encoding and process memory separately. Runs varied substantially with
  machine load; raw JSON is retained. For example, the first isolated 144-DPI
  page-3 trial rendered in 26.1 ms, then 16.9–23.2 ms; later runs were slower.
- MuPDF CLI timings include its own I/O/encoding and its memory counters are
  allocator counters. They are **not directly comparable** to the probe's
  render-only time or Windows process counters. Use the UI comparison below.
- Chrome/Edge pixel output was **not measured**. A headless Edge 155 screenshot
  attempt returned an empty gray image, so it was excluded rather than treated
  as a PDF rendering comparison. Chromium's
  [PDFium engine source](https://chromium.googlesource.com/chromium/src/+/refs/heads/main/pdf/pdfium/pdfium_engine.cc)
  uses LCD flags but also different bitmap/compositing and form rendering paths.
  Sharing PDFium does not establish identical browser output.

## Phase 3: integration and validation

Build/test commands:

```powershell
. ./tools/solokpdf/env.ps1 -Toolset v145
bun cmd/solok-build.ts -dbg
$env:SUMATRA_TEST_EXE = "$PWD/out/solokpdf-dev/SolokPDF.exe"
bun tests/ad-hoc-pdfium.ts --no-build
Remove-Item Env:SUMATRA_TEST_EXE
./out/solokpdf-dev/SolokPDF.exe -for-testing paper.pdf
$env:SOLOKPDF_ENGINE = 'mupdf'
./out/solokpdf-dev/SolokPDF.exe -for-testing paper.pdf
Remove-Item Env:SOLOKPDF_ENGINE
```

The wrapper generates `vs2026/` (ignored, toolset v145) with `--with-pdfium`
and builds its `.slnx` through `SUMATRA_SLN`, so the committed `vs2022/`
projects stay upstream's. `bin/premake5.exe vs2022` regenerates those; they
still need `env.ps1 -Toolset v145` where v143 is missing. Generated
projects should not be hand-edited or relied on as the source of the option.
`cmd/run-unit-tests.ts` also regenerates **without** this option: it is the
upstream unit baseline, not the PDFium build/test entry point. Use the targeted
test above after `solok-build.ts`; `--no-build` prevents the common test runner
from replacing the experimental build with an upstream one.

Implementation details:

- All PDFium calls, initialization, document/page close and shutdown share one
  process-wide mutex. PDFium is dynamically loaded only when selected.
- Like MuPDF, files under 32 MiB are read into memory and their handle is
  closed, so producers (e.g. LaTeX) can overwrite the open PDF and it reloads.
  This costs the file size per open document. Larger files keep a handle and
  custom reader for the document's lifetime. Pages/text pages/render
  handles are closed after each operation. Later annotation, form and signature
  work added a lazy hidden MuPDF editor.
- Existing cache owns BGRA pixmaps; progressive render pause callbacks consume
  an atomic AbortCookie. Queued cancellation is checked after acquiring the
  mutex; render-close precedes page-close. No detached PDFium worker is added.
- Existing EngineBase reference counting and RenderCache close synchronization
  govern lifetime. Text extraction has one UTF-8 codepoint/rectangle pair.
- CropBox/intrinsic rotation are normalized through PDFium's coordinate API;
  view rotation uses the existing engine transform. Coordinate quantization
  is below 0.01 point in the targeted fixture.
- Owned page links, cached named destinations and bounded bookmark trees use
  existing destination/TOC types. The UI and Tab Groups implementation are reused.
- The DLL stays mapped for the process lifetime to avoid loader churn. Later,
  startup font warm-up kept PDFium initialized between documents.

`tests/ad-hoc-pdfium.ts` passed on the renamed portable debug executable:

- Synthetic two-page fixture with offset CropBoxes, intrinsic 90-degree
  rotation, named/internal destination, URI link and bookmark.
- Win32 page display and screenshot, zoom, additional rotation, text search,
  text selection geometry, view/print bitmap generation, bookmark navigation,
  Back/Forward command path (the commands bound to Alt+Left/Right).
- Two tabs saved using the Tab Groups dialog, closed and restored in the same
  process. Cross-process persistence is not covered by this test.
- Close with pending high-zoom render requests; normal process shutdown.
- Malformed PDF rejected without a crash; missing PDFium DLL reports the
  attempted path/Windows error and MuPDF fallback still finds the fixture text.
- An isolated `SumatraPDF-settings.txt` sentinel stays unchanged.

The test uses `-for-testing` and isolated appdata, and never kills unrelated
SumatraPDF processes. High-DPI virtual control testing needs
`setProcessDpiAware()`; without it, coordinates and captures were clipped and
Tab Groups clicks missed their controls. The application itself was unchanged.
An early ownership error (`defaultExt` was a literal rather than owned memory)
was caught by this test and corrected; it now exercises engine destruction.

## Phase 4: performance measurements and changes

Run `bun experiments/pdfium/benchmark-ui.ts <pdf>` after both builds exist.
Raw samples are checked in as `data/benchmark-2026-10-24.json`.

Machine: Windows 10.0.26300 / 26H2, Intel i7-1260P, 16 logical processors,
15.7 GiB RAM. Debug x64, v145, same 900×1000 requested window, 100% zoom,
same PDF, fresh identical isolated settings, warm OS file cache. Three process
launches per configuration and PDF-tab count. Application PDBs were temporarily
unavailable for **all** variants to avoid asymmetric debugger symbol memory;
the script restores them in `finally`. Shared DLLs and their PDBs are unchanged.
The first exploratory run with unequal PDB conditions was superseded.

Medians (MiB = 1,048,576 bytes):

| Configuration    | PDF tabs | Process start → first render idle, ms | Page 4 request → idle, ms | 12 scroll lines → idle, ms | Private Bytes after all tabs visited, MiB | Working set, MiB |
| ---------------- | -------: | ------------------------------------: | ------------------------: | -------------------------: | ----------------------------------------: | ---------------: |
| Original MuPDF   |        1 |                                 670.7 |                      79.6 |                      632.1 |                                      87.3 |            119.7 |
| Original MuPDF   |        4 |                                 846.1 |                      72.7 |                      458.8 |                                     117.7 |            168.8 |
| SolokPDF, MuPDF  |        1 |                                 652.0 |                      82.9 |                      455.9 |                                      87.3 |            120.6 |
| SolokPDF, MuPDF  |        4 |                                 791.7 |                      83.6 |                      463.0 |                                     113.0 |            164.1 |
| SolokPDF, PDFium |        1 |                                 907.3 |                      53.0 |                      463.6 |                                      98.7 |            123.6 |
| SolokPDF, PDFium |        4 |                                1228.2 |                      55.9 |                      466.3 |                                     148.0 |            173.0 |

These are request-to-idle measurements, including control transport, layout,
render scheduling and polling. They are not raw render time, empty-window
startup, input-to-photon latency or a cold boot benchmark. The scroll batch is
dominated by UI/polling overhead and does not establish smoother scrolling.
Counters cover the entire process, not engine allocations or cache ownership.
Non-active cache bytes and cache eviction sensitivity were not separately
instrumented. Three samples and one paper do not establish general performance.

PDFium navigates faster in this fixture but starts slower and uses more private
memory. The lightweight objective is **not achieved yet**. The implementation
already uses lazy file reads and short-lived PDFium page handles, renders into
the final Pixmap buffer, reuses upstream tile/text caches, and bounds output
allocations. No speculative cache tuning was applied.

### Release comparison (2026-10-25)

Run `bun experiments/pdfium/benchmark-ui.ts --release <pdf>`. Same settings,
machine, three runs and counter definitions as above, using the same optimized
SolokPDF executable with the two engine choices. No unmodified upstream Release
binary was built; these numbers must not be compared against the Debug baseline
as an engine-only change. Raw data:
`data/benchmark-release-2026-10-25.json`.

| Release engine | PDF tabs | First render idle, ms | Page 4 → idle, ms | 12 scroll lines → idle, ms | Private Bytes, MiB | Working set, MiB |
| -------------- | -------: | --------------------: | ----------------: | -------------------------: | -----------------: | ---------------: |
| MuPDF          |        1 |                 698.3 |              60.3 |                      483.5 |               85.3 |            115.5 |
| MuPDF          |        4 |                 930.5 |              51.0 |                      480.3 |              105.3 |            154.6 |
| PDFium         |        1 |                1047.6 |              54.9 |                      472.4 |              104.6 |            127.4 |
| PDFium         |        4 |                1622.2 |              55.1 |                      456.8 |              138.4 |            161.5 |

There is no established Release navigation-speed win: the difference is small
and changes direction at four tabs. PDFium startup and private memory remain
higher. Next work should profile document/outline destination loading, font
caches and serialization costs before changing cache policy. At `48eb0f96a`,
bookmark coordinate normalization eagerly loaded the target page.

### Deferred destination coordinates (2026-10-25)

`EnginePdfium.cpp` now copies destination page/coordinates/zoom without loading
the target page's content. `GetRect()` normalizes coordinates on first use and
caches the result under the existing PDFium mutex. No PDFium destination handle
is retained. Rendering, text and tile cache policy are unchanged.

Compared the Release executable from `48eb0f96a` with this change, using identical
PDFium/MuPDF DLLs. Same machine, PDF, requested window, zoom, isolated settings,
warm file cache and PDB exclusion as above. Two rounds of three launches per
variant/tab count; variant order reverses in each round's middle run. No build
ran during measurement. Raw samples, PDF/executable/DLL hashes and round numbers:
`data/benchmark-lazy-dest-2026-10-25.json`.

Medians of six launches per row; MiB uses process counters:

| Release engine        | PDF tabs | First render idle, ms | Private Bytes at first idle, MiB | Private Bytes after all tabs visited, MiB | Working set after all tabs visited, MiB |
| --------------------- | -------: | --------------------: | -------------------------------: | ----------------------------------------: | --------------------------------------: |
| Before PDFium         |        1 |                1606.0 |                             97.8 |                                     100.9 |                                   124.7 |
| Deferred PDFium       |        1 |                1594.2 |                             96.6 |                                     100.5 |                                   124.4 |
| Before PDFium         |        4 |                2023.2 |                            136.9 |                                     150.2 |                                   174.2 |
| Deferred PDFium       |        4 |                1972.3 |                            134.6 |                                     141.5 |                                   165.6 |
| Current MuPDF control |        1 |                1263.1 |                            103.1 |                                     107.6 |                                   142.6 |
| Current MuPDF control |        4 |                1467.4 |                            123.4 |                                     109.8 |                                   164.1 |

Four-tab private memory after visiting all tabs fell in both rounds
(152.6→141.5 and 147.8→141.4 MiB). The combined median fell 8.7 MiB (5.8%).
One-tab savings are small. Startup timings overlap; the one-tab difference
reversed in round two. These data do not establish a startup-speed improvement.
Page-4 request medians were 46.8→49.1 ms (one tab), 48.7→48.5 ms (four tabs).
PDFium still starts slower than the MuPDF control and uses more private memory
at four tabs. One paper and six launches do not establish general performance.

The expanded `tests/ad-hoc-pdfium.ts` passed before and after in Release and
after the change in Debug,
including the actual deferred TOC-click path, cropped/rotated link coordinates,
search/selection, view/print bitmap generation, history, Tab Groups and close
with pending renders. The benchmark's before/after page-4 screenshots are
byte-identical and were visually inspected. This is limited regression evidence.

Debug and Release builds passed with zero warnings/errors. Fresh executables
initially rejected reads/launches; Debug also hit `LNK1104` on output DLLs/exe.
Retries passed without ACL/security changes.

### Font-loading diagnosis (2026-10-25)

This iteration adds diagnostics; it adopts no new rendering/font policy.
Raw measurements and hashes: `data/profile-2026-10-25.json`.

`experiments/pdfium/make-corpus.ts` verifies the original paper's hash and creates
two ignored fixtures: 20 copies merged into 300 vector pages (39.5 MiB), and all
15 pages rasterized at 144 DPI in grayscale (2.5 MiB). They exercise size and
image paths, not independent papers, font diversity or real scans. The merged
document's outline differs from the source. Vector regeneration changed bytes
despite the writer's `reproducible` option; exact measured copies were restored
from the benchmark output and their hashes retained. Never regenerate inputs
between compared variants.

Release baselines use the `c80d298c4` implementation, unchanged since the previous
iteration. Same requested window, zoom, settings, warm file cache and PDB
exclusion; three launches per row, fixed MuPDF→PDFium order. These are exploratory
baselines, not before/after optimization results.

| Derived fixture   | Engine | Tabs | First render idle, ms | Private Bytes after all tabs visited, MiB |
| ----------------- | ------ | ---: | --------------------: | ----------------------------------------: |
| Vector, 300 pages | MuPDF  |    1 |                1853.3 |                                      93.0 |
| Vector, 300 pages | PDFium |    1 |                2071.8 |                                     117.2 |
| Vector, 300 pages | MuPDF  |    4 |                2210.9 |                                     126.5 |
| Vector, 300 pages | PDFium |    4 |                2700.9 |                                     172.6 |
| Raster, 15 pages  | MuPDF  |    1 |                1629.3 |                                      97.8 |
| Raster, 15 pages  | PDFium |    1 |                1634.9 |                                      97.4 |
| Raster, 15 pages  | MuPDF  |    4 |                2272.1 |                                     129.3 |
| Raster, 15 pages  | PDFium |    4 |                2034.9 |                                     135.3 |

`SOLOKPDF_PROFILE=1` now enables per-phase logs in `EnginePdfium.cpp`.
`experiments/pdfium/profile-ui.ts` opens each supplied PDF and visits page 4,
the middle, the last page and page 1, recording memory and logs. These Debug
diagnostics retain PDBs and logging; their process counters/times are not
comparable to the Release table.

For the original paper and 300-page fixture, the first page load took 368.8 and
352.6 ms, while bitmap rendering took 8.9 and 7.5 ms. Another renderer waited
384.9 ms on the PDFium mutex in the original-paper run. The raster first-page
load took 2.1 ms. No text-extraction calls appeared during these diagnostic
launches; per-character coordinate conversion was left unchanged.

The paper's first page has an unembedded Times-Roman font. The pinned SDK offers
[per-request system font matching](https://pdfium.googlesource.com/pdfium/+/refs/heads/main/public/fpdf_sysfontinfo.h)
(`FPDF_SYSFONTINFO.version=2`), which skips full font enumeration. This is an
experimental API. `pdfium-render.exe --font-info-v2` tests it only in the
standalone probe; the application does not enable it.

`experiments/pdfium/font-check.ts` compares both modes in three rounds, reversing
their order in the middle round. Paper-page-1 load medians fell 262.2→3.7 ms;
page-1/page-4 PNGs matched in all rounds. A generated fixture with the 14 standard
fonts and 16 unembedded TrueType font names/aliases changed nine rows every time:
Calibri, Calibri-Bold, Cambria, CambriaMath, Consolas, SegoeUI, SegoeUI-Bold,
Meiryo and MS-Gothic. The fixture uses Latin text, not Japanese glyph coverage.
The script intentionally exits nonzero on a rendering difference. This candidate
was rejected; the speedup is not an application startup improvement.

The diagnostic Debug build passed with zero warnings/errors. The existing
`tests/ad-hoc-pdfium.ts` passed with profiling disabled and enabled. The optimized
standalone probe also built successfully. Output-file `LNK1104` failures cleared
on retries without ACL/security changes.

### Opaque view bitmap storage (2026-10-25)

PDFium still renders into BGRA with the same fonts, LCD/annotation flags,
resolution and colors. After rendering, opaque view bitmaps are packed to BGR
in place and their allocation is shrunk. RGB bytes are unchanged; rows retain
DWORD alignment. Print and transparent-background bitmaps retain BGRA. Cache
policy and render requests are unchanged.

Shrinking bypasses cache-trimming hooks under the PDFium mutex. If shrinking
fails, the original allocation retains valid compacted pixels. The existing
test helper now copies BGR/RGBA heap images to BGRA for inspection.

Release comparison against `bd4dd4a9c`, with identical DLL hashes, PDFs and
fresh settings; no builds or other tests ran during these final measurements.
Same machine as above, requested 900x1000 window, measured frame DPI 120,
warm file cache and application PDBs temporarily hidden. Two rounds of three
launches per variant/input/tab count; order alternates within each round and
starts in the opposite order in round two. Raw counters, hashes, timings and
pixel comparisons: `data/memory-2026-10-25.json`.

The workload visits pages 1/4, uses 25/50/100/200/400% zoom, scrolls, toggles
transparency, visits all tabs, then repeats zoom/cancellation and closes tabs
with a pending render. Memory snapshots wait 500 ms after visible render idle;
this does not prove all predictive work is finished. Peaks are sampled whole-
process Private Bytes, with polling requested every 5 ms from control connection.
Synchronous UI calls can delay polling, so short peaks may be missed. These
results are not comparable to the earlier, shorter benchmark workload.

Medians of six launches per row, MiB:

| Fixture           | Tabs | Private Bytes after tab visits, before → after | Sampled peak Private Bytes, before → after |
| ----------------- | ---: | ---------------------------------------------: | -----------------------------------------: |
| Paper             |    1 |                                  123.5 → 119.1 |                              177.1 → 167.1 |
| Paper             |    4 |                                  170.0 → 151.2 |                              207.4 → 196.0 |
| Vector, 300 pages |    1 |                                  131.2 → 132.3 |                              183.9 → 175.9 |
| Vector, 300 pages |    4 |                                  188.4 → 173.3 |                              241.2 → 226.6 |
| Raster, 15 pages  |    1 |                                  122.1 → 105.6 |                              164.7 → 157.9 |
| Raster, 15 pages  |    4 |                                  155.4 → 158.5 |                              201.6 → 191.0 |
| Font aliases      |    1 |                                  134.3 → 129.3 |                              174.6 → 171.5 |
| Font aliases      |    4 |                                  153.7 → 146.0 |                              202.0 → 192.4 |

Four-tab peak medians fell in both rounds for all four inputs; combined savings
are 4.7–6.1%. Post-tab snapshots are not uniformly lower. Four-tab switch-to-idle
medians (ms) were paper 57.8→74.1, vector 76.1→76.7, raster 65.2→70.3 and fonts
42.7→46.1. Packing adds CPU work; these samples show a tab-switch latency cost.
Zoom/cancel median changes across all rows range from -4.4 to +8.6 ms, with
outliers on both sides. Startup/tail-latency improvements are not established.

All 72 image pairs have matching dimensions, pixels and PNG hashes: 64 pairs
from two corpus rounds and eight from the generated odd-width/color/alpha/
rotation fixture. Math, diagrams, standard fonts and aliases are covered;
the alias fixture uses Latin text, not Japanese glyph coverage. Representative
math and transparent images were visually inspected. This remains one paper
and derived/synthetic fixtures, not broad PDF compatibility evidence.

Both final builds passed with zero warnings/errors. `tests/ad-hoc-pdfium.ts`
passed in Release and Debug, including search/selection, cropped/rotated links,
TOC, view/print bitmap generation, history, Tab Groups and pending-render close.
Earlier PE/PDB access failures
required retries/output backups; no ACL or security settings were changed.

A prior render-buffer serialization trial was rejected: memory gains were not
consistent. It is absent from the final code. Its exploratory data are in
`data/memory-lock-trial-2026-10-25.json`; its first launch overlapped a
functional check and its workload differed, so do not combine it with the
accepted comparison.

### Lossless gray view bitmap storage (2026-10-25)

After the same PDFium BGRA rendering, opaque view tiles whose every pixel has
R=G=B and A=255 use an 8-bit identity-palette DIB. Each gray level maps to its
original RGB triplet. One differing channel keeps the existing BGR path;
print and transparent images retain BGRA. Fonts, flags, resolution, colors,
render requests and cache policy are unchanged. Allocation failure retains the
original bitmap. The native storage helper lives in `base/Pixmap.cpp` and runs
without cache-trimming hooks under the PDFium mutex.

Compared the Release executable from `e258f5944` with this change, using the same
rebuilt DLLs on both sides. DLL/PDF/executable/source hashes, counters and image
comparisons: `data/memory-gray-2026-10-25.json`. Frozen inputs and workload
match the previous storage experiment: 1/4 tabs, pages 1/4, 25/50/100/200/400%
zoom, scrolling, transparency, tab visits, zoom cancellation and pending-render
close. Two rounds of three launches per variant/input/tab count, alternating
order and reversing the starting order in round two. Requested window 900x1000,
measured DPI 120, fresh settings, warm file cache and application PDBs hidden.
No build or other test ran during measurement.

Medians of six launches per row; before → after, MiB:

| Fixture           | Tabs | Private after tabs | Working set after tabs | Sampled peak Private | OS peak working set |
| ----------------- | ---: | -----------------: | ---------------------: | -------------------: | ------------------: |
| Paper             |    1 |       123.1 → 95.4 |          146.3 → 118.8 |        166.9 → 129.1 |       189.9 → 153.9 |
| Paper             |    4 |      137.0 → 118.8 |          160.4 → 142.3 |        185.5 → 142.1 |       208.7 → 173.7 |
| Vector, 300 pages |    1 |      113.7 → 110.8 |          137.1 → 134.0 |        170.4 → 142.9 |       193.6 → 166.4 |
| Vector, 300 pages |    4 |      168.2 → 150.0 |          191.7 → 173.6 |        218.8 → 178.2 |       242.6 → 210.1 |
| Raster, 15 pages  |    1 |       102.5 → 86.6 |          125.2 → 109.4 |        150.8 → 112.2 |       176.3 → 135.7 |
| Raster, 15 pages  |    4 |      147.9 → 112.8 |          170.6 → 135.6 |        185.1 → 125.1 |       207.8 → 147.9 |
| Font aliases      |    1 |      120.1 → 115.9 |          143.1 → 139.0 |        162.5 → 136.8 |       185.3 → 159.9 |
| Font aliases      |    4 |      140.4 → 124.6 |          163.7 → 147.7 |        184.7 → 153.4 |       207.8 → 177.1 |

Four-tab post-visit working sets fell 15.9–35.0 MiB (9.5–20.5%), in both rounds
for all four inputs. One-tab vector snapshots reversed between rounds:
137.1→126.8 and 137.0→145.2 MiB. Post-visit savings are not uniform. Small edge
fixtures have only one launch per variant; they establish no memory benefit.
Native DIBs change allocation type, so Private Bytes alone do not measure total
memory savings. Working sets also exclude some kernel costs. OS peak working
sets are cumulative peaks observed before exit; Private peaks use requested
5 ms polling and can miss short allocations during synchronous UI calls.

Four-tab switch-to-idle medians (median per launch, then across six launches)
were paper 52.4→55.5 ms, vector 54.0→54.8, raster 54.3→54.0 and fonts 37.4→36.6.
Zoom/cancel median changes across all rows range from -5.5 to +9.9 ms. One-tab
paper pending-close median increased 87.7→108.3 ms. These data establish no
general startup, close or tail-latency improvement.

All 80 image pairs match dimensions, pixels and PNG hashes: 64 corpus pairs and
16 edge pairs. The new fixture covers 256 gray levels, a one-channel difference,
odd widths and rotation; the existing fixture covers color and alpha. Math,
diagrams, font aliases and gray gradients were visually inspected. The corpus
remains one paper plus derived/synthetic inputs; alias text is Latin, not
Japanese glyph coverage.

`tests/ad-hoc-pdfium.ts` passed with the matched-DLL baseline, three consecutive
Release runs and Debug. A focused harness ran the new gray round-trip/rejection
test plus existing palette/BGR/BGRA tests: 210 checks, zero failures. Full unit
suites were not run. Both final builds passed with zero warnings/errors.
PE reads/launches and Debug links needed
retries/output backups, without ACL/security changes. An earlier GUI check
overlapping a build timed out in the missing-DLL fallback; standalone repeats
passed. The access failures and timeout causes remain unresolved.

### Independent documents, retention and cancellation (2026-10-25)

This continues `d7fd279f3` without changing the application. The same frozen
Release executables and DLLs from the gray-storage comparison are reused;
their hashes and the current engine/pixmap source hashes match the prior record.
Only measurement helpers and fixtures change. Fonts, rendering and cache policy
remain unchanged.

The additional independent inputs are [BERT](https://arxiv.org/pdf/1810.04805)
and IPA's Japanese [2026 organization guide](https://www.ipa.go.jp/security/10threats/omgdg50000008fi8-att/kaisetsu_2026_soshiki.pdf).
Downloaded PDFs remain under `.work/corpus/independent/`, outside Git. Freeze
their SHA-256 values before comparing builds; an unversioned URL may change.
These add real Japanese text and another paper, not broad compatibility coverage.
The IPA file has 64 pages; its font scan lists MS-Gothic, MS-PGothic and
MS-Mincho subsets among 18 fonts. View comparisons primarily cover pages 1/4,
not every font/page or unembedded CJK substitution. Japanese body text and the
BERT page-4 view were also visually inspected.

The standard workload uses the same requested 900x1000 window and measured
120 DPI as before. Two rounds of two launches per variant/input/tab count,
alternating order and reversing the starting order in round two. Fresh settings,
identical DLLs, warm file cache and application PDBs hidden for both variants.
No build or other GUI test ran concurrently. Machine load and OS memory pressure
were not fixed. Medians across four launches, BGR → gray, MiB:

| Input | Tabs | Private after visits | Working set after visits | Sampled peak Private |
| ----- | ---: | -------------------: | -----------------------: | -------------------: |
| BERT  |    1 |        108.4 → 125.3 |            134.4 → 149.1 |        154.1 → 152.8 |
| BERT  |    4 |        147.2 → 150.8 |            173.1 → 175.1 |        180.4 → 184.8 |
| IPA   |    1 |        111.9 → 112.1 |            138.2 → 135.8 |        150.6 → 127.2 |
| IPA   |    4 |        194.4 → 179.5 |            220.6 → 203.7 |        222.1 → 189.4 |

IPA four-tab post-visit working sets and sampled peaks fell in both rounds.
BERT four-tab working sets and peaks reversed direction between rounds;
one-tab BERT working sets rose in both. Gray storage does not establish a
general process-memory reduction. All 32 view comparisons match.
Four-tab switch medians were BERT 56.3→54.2 ms and IPA 67.7→63.9 ms;
zoom/cancel medians were 385.8→390.5 and 381.8→384.3 ms. One BERT gray
pending-close sample took 499.3 ms; no tail-latency improvement is established.

`memory-ui.ts` now records current/peak GDI and USER counts at lifecycle
snapshots, supports mixed-document tabs and a timed hold, and verifies pixels
after holding and reactivating tabs. Its idle responses record actual viewport,
zoom, tile resolution and cache limits. Private Bytes polling remains 5 ms
during activity and changes to 1000 ms during the hold. Synchronous UI calls
can delay polling. Native DIB/kernel costs remain incompletely accounted for.

The retention workload opens the original paper, BERT, the IPA guide and
`tests/issue-6101.pdf` in four separate tabs. After visiting each tab it holds
for 120 seconds, performs 24 cycles of four tab switches, then runs zoom
requests and closes all tabs. Snapshots include 500 ms and 5.5 seconds after
close. This bounds observation to minutes; it does not establish long-run
leak freedom or attribute retained memory to fonts.

Two launches per variant, alternating order; MiB and GDI counts:

| Variant / run | Private after visits → 120 s → reactivation → closed | Working set at 120 s | GDI at 120 s → reactivation → closed |
| ------------- | ---------------------------------------------------: | -------------------: | -----------------------------------: |
| BGR / 0       |                         123.1 → 120.3 → 121.7 → 84.1 |                145.4 |                      217 → 219 → 216 |
| Gray / 0      |                         141.9 → 117.7 → 119.1 → 83.9 |                140.4 |                      218 → 220 → 216 |
| Gray / 1      |                         139.2 → 116.7 → 119.1 → 84.3 |                141.7 |                      217 → 220 → 216 |
| BGR / 1       |                         121.6 → 119.3 → 121.5 → 84.1 |                140.1 |                      216 → 218 → 215 |

Closed values are 5.5 seconds after closing. Gray's immediate post-visit Private
Bytes are higher in both launches; by 120 seconds they are slightly lower.
The working-set direction reverses between runs. A single 500 ms snapshot is
insufficient to claim a retention improvement.

Across all 24 reactivation-cycle snapshots, GDI ranges were 219–219 / 220–220
in run 0 (BGR / gray), and 218–218 / 219–220 in run 1. USER counts stayed within
96–98; closed counts were 89–90. No growing resource trend appeared in this
bounded workload. No inactive-tab eviction or font-lifetime change was made.
All 15 comparisons matched: 11 cross-variant views and four within-variant
hold/reactivation checks. Per-launch reactivation medians were 41.4/43.3 ms
for BGR and 43.4/40.2 ms for gray; no redraw-latency benefit is established.

`make-wide-fixture.ts` creates two 14000x420-point pages (one with odd dimensions
and a small channel difference). Gray levels, text and 2000 diagonal paths
exercise large, shallow tiles. This is synthetic allocation/cancellation stress,
not another independent document. The `--large` workload includes settled
1600/6400% captures, alternates 100/1600/25% with 20 ms pauses and closes during
a new 100% request. Requests are cancellation pressure, not a count of confirmed
PDFium aborts.

The requested 2400x1800 window was constrained: recorded viewport at 100% was
839x1026, with a 1920x1200 cache tile limit. The shallow-page rule nevertheless
selected resolution 0 at render zoom 1.667: approximately 23334x700 pixels
(16.3 million) for page 1. High zoom used smaller tiles (resolution 6/8 at
1600/6400%). This is large-tile stress from aspect ratio, not a 4K-display test.

Two rounds of two launches per variant/tab count; medians, BGR → gray:

| Tabs | Post-visit working set, MiB | Sampled peak Private, MiB | Zoom requests → idle, ms | Pending close, ms |
| ---: | --------------------------: | ------------------------: | -----------------------: | ----------------: |
|    1 |               202.0 → 170.0 |             302.0 → 311.1 |          1660.4 → 1763.3 |     486.1 → 481.1 |
|    4 |               484.1 → 358.8 |             583.7 → 523.2 |          1644.8 → 1719.3 |     508.6 → 506.7 |

Post-visit working sets fell in both rounds for both tab counts. One-tab sampled
peaks rose in both rounds. Four-tab peak savings differed substantially between
rounds: 615.4→523.2 and 538.5→500.3 MiB. One-tab zoom/cancel medians increased
in both rounds (1510.0→1713.8 and 1779.8→1788.1 ms); four-tab direction reversed.
Pending close across both variants ranged 285.2–662.1 ms. The total workload
times include fixed command pauses and final rendering; they do not isolate
abort latency. All 20 view pairs match, including 1600/6400% captures. The
gray/line view was visually inspected.

All 52 final launches and 67 image comparisons completed. Counters, phase
summaries, executable/DLL/PDF/source hashes and image hashes are in
`data/memory-extended-2026-10-25.json`; full polling samples and PNGs
remain under its `experiments[].path` directories. Earlier exploratory runs
(`out/solok-independent-preflight`, `out/solok-independent-paired`) are excluded:
the measurement helpers were still being extended. All temporarily hidden PDBs
were restored. No application rebuild, full unit suite or portable replacement
was needed for these diagnostic-only changes.

This run applied no further memory optimization.

### Batched cancellation and retention pass (2026-10-25)

The accepted change stops work after cancellation: before bitmap allocation,
after page load/fill, and between rows of gray scanning/copying, BGR packing
and alpha conversion. Canceling gray conversion preserves the original pixmap
and deletes any partial DIB. Canceled BGR/alpha buffers are discarded. Normal
rendering, fonts, flags, resolution, colors and cache policy are unchanged.

The baseline added only optional phase diagnostics and an unused cancellation
argument to `d7fd279f3`. The comparison used matched DLLs; no baseline or
portable executable was overwritten at the time.

The new focused test failed first: 219 checks, six failures. After adding
cancellation it passed 222 checks with zero failures, including existing
palette/BGR/BGRA tests. Cases cover cancellation during gray scanning and DIB
copying, source preservation and GDI cleanup. Release and Debug built with zero
warnings/errors and passed `tests/ad-hoc-pdfium.ts`. Full unit suites were not
run; the earlier clipboard baseline failure was fixed later.

Optional `SOLOKPDF_PROFILE=1` logs now separate geometry, allocation, lock wait,
page load, fill, drawing, close, alpha conversion, gray scan/allocation/copy and
BGR packing. In the dense wide-tile diagnostic baseline, large tiles had median
drawing time 130.3 ms, gray scanning 11.5 ms and BGR packing 17.7 ms. The first
page load reached 389.3 ms and a render-lock wait reached 569.6 ms. These are
phase wall times, including scheduling; they are not isolated CPU costs.

In the cancellation-only diagnostic, 29 requests were rejected before allocation:
1,408,043,768 bytes of requested BGRA storage in total. This counts avoided
requests, not peak/process memory savings. No mid-gray cancellation was observed
in that UI trace; the deterministic unit test covers it. Diagnostic logging is
excluded from performance aggregates.

For the accepted change, dense-wide medians across four launches per row;
before → after:

| Tabs | Sampled peak Private, MiB | OS peak working set, MiB | Zoom → idle, ms | Process CPU during zoom, ms | Pending close, ms |
| ---: | ------------------------: | -----------------------: | --------------: | --------------------------: | ----------------: |
|    1 |             311.3 → 280.1 |            310.9 → 310.8 | 1606.9 → 1770.7 |             1421.9 → 1578.1 |     491.1 → 491.6 |
|    4 |             461.1 → 476.0 |            499.1 → 498.9 | 1799.4 → 1643.3 |             1546.9 → 1445.3 |     490.7 → 463.6 |

Post-visit working sets were 170.6→170.4 and 359.7→359.2 MiB. These results
establish no general steady-memory, peak-memory or latency improvement. The
accepted scope is eliminating already-canceled allocations and bounding
postprocessing after cancellation. CPU counters are quantized; Private Bytes
polling can miss short peaks during synchronous UI calls.

An additional candidate published immutable page sizes under a separate mutex,
allowing cached layout reads without waiting for PDFium. It passed rendering
comparisons and GUI checks, but was rejected for higher peak memory:

| Workload   | Tabs | Sampled peak Private, MiB | OS peak working set, MiB | Zoom → idle, ms |
| ---------- | ---: | ------------------------: | -----------------------: | --------------: |
| Dense wide |    1 |             296.6 → 350.0 |            310.9 → 310.9 |  1609.8 → 668.5 |
| Dense wide |    4 |             500.1 → 538.9 |            492.0 → 499.1 |  1709.8 → 616.7 |
| Light wide |    1 |             314.6 → 338.3 |            305.7 → 298.0 |   568.8 → 575.4 |
| Light wide |    4 |             490.6 → 533.2 |            481.8 → 493.0 |   565.8 → 588.0 |

Dense rows use four launches per variant; light rows use two. Each has two
rounds with opposite starting orders. `make-cancel-fixture.ts` generates the
light fixture: large gray/near-gray tiles with little drawing work. Its pauses
are 35 ms; dense/standard workloads use 20 ms. Faster geometry may allow more
overlapping temporary buffers, but allocation ownership was not isolated.
The rejected trial's counters were kept separate. The working tree was
restored exactly to the accepted candidate's four C/C++ source hashes.

The lifetime workload starts empty, opens the original paper, BERT, the IPA
guide and font aliases, visits every tab, holds for 600 seconds, then performs
32 open/close cycles. A second pair of launches reverses the starting order
and repeats 32 cycles without a hold: 528 document opens/closes in four
processes. Each close snapshot waits 500 ms; the final empty snapshot waits
another five seconds. Counters include GDI/USER, process handles, CPU and OS
memory pressure. Held views matched their pre-hold pixels in all four launches.

| Variant / run | Hold, s | Empty Private start → final, MiB | Closed first 8 → last 8 median, MiB | Closed GDI range | Closed handle range |
| ------------- | ------: | -------------------------------: | ----------------------------------: | ---------------: | ------------------: |
| Before / 0    |     600 |                      80.9 → 85.9 |                         97.8 → 90.8 |          249–251 |             696–696 |
| After / 0     |     600 |                      81.7 → 85.6 |                       102.9 → 103.0 |          250–250 |             692–696 |
| After / 1     |       0 |                      81.6 → 86.0 |                         94.3 → 94.2 |          251–253 |             703–715 |
| Before / 1    |       0 |                      81.8 → 86.2 |                         94.9 → 91.4 |          251–257 |             703–715 |

At 600 seconds, Private Bytes were 150.7/150.6 MiB (before/after). Final GDI
counts were 248–249. Final handles remained 37–50 above cold startup; no
increasing per-cycle trend appeared. OS load ranged 75–85%, so small memory
differences are not attributable to the change. PDFium's DLL and render workers
remain for the process lifetime by design; the rest of the warm/cold difference
was not attributed. Minutes and 32 cycles do not prove leak freedom over hours.

Final accepted-candidate comparisons use the original paper, independent BERT
and IPA documents, the font-alias fixture and the derived raster PDF. Two rounds
of two launches per variant/input/tab count, reversing the starting order;
requested 900x1000, measured 120 DPI, matched DLLs, fresh settings, application
PDBs hidden and warm file cache. No application build or other GUI test ran
concurrently. Whole-process medians across four launches, before → after, MiB:

| Input        | Tabs | Working set after visits | Sampled peak Private |
| ------------ | ---: | -----------------------: | -------------------: |
| Paper        |    1 |            123.3 → 123.3 |        137.0 → 136.8 |
| Paper        |    4 |            147.5 → 147.1 |        150.2 → 150.3 |
| BERT         |    1 |            133.8 → 138.1 |        154.3 → 150.7 |
| BERT         |    4 |            163.5 → 162.9 |        178.1 → 184.7 |
| IPA          |    1 |            138.5 → 138.8 |        127.1 → 128.0 |
| IPA          |    4 |            199.4 → 187.1 |        187.3 → 186.1 |
| Font aliases |    1 |            151.6 → 151.8 |        145.5 → 150.0 |
| Font aliases |    4 |            161.9 → 153.0 |        154.6 → 154.0 |
| Raster       |    1 |            117.5 → 121.5 |        117.2 → 116.7 |
| Raster       |    4 |            139.9 → 138.1 |        129.9 → 130.2 |

Savings are not uniform. One accepted-candidate raster four-tab zoom/cancel
batch took 1536.5 ms; its four-launch median was 385.9 ms. General resident
memory, startup and tail-latency gains are not established. The retained change
removes known-aborted allocation/processing work; it does not meet the original
lightweight objective against MuPDF.

The accepted version completed 110 measured launches and 130 matching image
comparisons: 80 standard-corpus, 16 gray/color/alpha/rotation edge, 20 dense-wide,
10 diagnostic and four hold comparisons. The rejected candidate completed
another 28 launches and 60 matching comparisons. Results are not mixed between
candidate hashes. Input/executable/DLL/source/image hashes, phase summaries,
CPU/pressure counters, lifecycle snapshots and test logs are recorded in
`data/phase4-batch-2026-10-25.json`.

All temporary PDB renames were restored, and generated VS files were returned
to their original state after verifying only `--with-pdfium` generation changes.
SDK discovery, PE reads/launches and output links required retries; no ACL or
security settings changed. Portable folders and ZIP archives were not updated.

The four planned checks are complete. Further work needs allocation ownership
and a bounded render-buffer design before revisiting layout-lock separation;
exact warm-resource attribution and longer real-document sessions remain.

### Render-buffer ownership pass (2026-10-25)

Baseline: `6a4198892`. The diagnostic baseline adds only optional buffer-scope
counters; its pixels match the previous accepted Release. The candidate acquires
a separate render mutex before allocating pixels and checks cancellation after
waiting. Allocation can still trim caches without holding the SDK mutex. PDFium
calls and postprocessing keep their existing SDK lock. Fonts, flags, geometry,
resolution, colors and cache eviction policy are unchanged.

The counters sum each active RenderPage call's initial BGRA size until return;
compacted output may be smaller. They exclude gray-copy scratch, SDK allocations
and output already handed to callers/caches. They are not total process memory.
The initial diagnostic observed 2+ buffers and failed the limit-one check:
124.9 MiB peak with one tab, 187.4 MiB with four. The candidate passed with one
buffer and 62.5 MiB in both cases; every trace ended at zero reservations.

Logging-disabled comparisons use matched DLLs, hidden app PDBs (including the
recorded build path), fresh settings, requested 900x1000 at 120 DPI and alternating
variant order. Dense/light rows combine two rounds with opposite starting orders,
four launches per variant/tab count. Both workloads repeat 24 zoom/cancel cycles;
dense pauses are 20 ms, light pauses 35 ms. Whole-process medians, before → after:

| Workload   | Tabs | Sampled peak Private, MiB | OS peak working set, MiB |   Zoom → idle, ms | Process CPU during zoom, ms |
| ---------- | ---: | ------------------------: | -----------------------: | ----------------: | --------------------------: |
| Dense wide |    1 |             311.3 → 264.4 |            310.7 → 310.3 | 13679.6 → 14229.7 |           11515.6 → 11875.0 |
| Dense wide |    4 |             537.6 → 445.4 |            498.3 → 483.1 | 12608.2 → 12562.7 |           10898.4 → 10945.3 |
| Light wide |    1 |             266.3 → 251.3 |            305.5 → 305.5 |   3859.4 → 4268.2 |             3070.3 → 3742.2 |
| Light wide |    4 |             500.9 → 405.8 |            493.1 → 448.4 |   4030.5 → 3514.0 |             3218.8 → 3226.6 |

The candidate is retained as a peak-memory tradeoff, not a general speedup.
Light-wide single-tab wall time rose 10.6% and CPU 21.9%; dense single-tab wall
time rose 4.0%. Dense four-tab switching rose 442.4→474.9 ms and pending close
579.6→602.2 ms; light four-tab switching/close improved. Cancellation scheduling
can affect completed work, but the extra CPU was not attributed to a phase.
Host memory pressure varied; polling can miss short Private Bytes peaks. These
results do not establish tail latency or steady-memory improvements.

After tab visits, dense working sets were 169.8→169.8 MiB (one tab) and
358.6→358.8 MiB (four); light rows were 165.1→165.1 and 354.2→353.9 MiB.
Paper/BERT/IPA comparisons use two launches per variant/tab count with reversed
starting order. Normal-workload zoom medians were 373–401 ms, except the one-run
raster edge baseline at 411 ms. No uniform ordinary-document memory gain emerged.

The ownership probe opens the independent paper, BERT, Japanese IPA guide and
font aliases, visits each tab, holds for 60 seconds and closes all tabs. Both
variants retain seven registered tiles, estimated as 39.49 MiB by Cache Info.
That UI uses width*height*4, an upper estimate for gray/BGR output. Held Private
Bytes were 149.7→149.8 MiB; after closing/settling, both were 81.3 MiB, with zero
registered objects, 250 GDI objects and 699 handles. The additional eight
open/close cycles per variant completed 72 document lifetimes. This does not
attribute SDK/allocator warm state or prove hours-long leak freedom.

The first ownership-only probe hid the staged PDB but left the raw build-output
PDB readable. The candidate could load matching symbols; its cold footprint was
about 20 MiB larger, so those two runs were excluded. Performance/lifetime scripts
already hid both PDB locations, so their results were unaffected.

Release and Debug built with zero warnings/errors and passed the targeted GUI
checks. There were 72 paired memory-workload launches (64 without diagnostics),
118 matching image pairs and 72 document lifetimes in the open/close check.
No full unit suite was run. The complete evidence is assembled in
`data/phase4-ownership-2026-10-25.json`. Debug output links needed retries after
LNK1104; no ACL/security settings changed. Generated VS files were restored
after validation. The previous accepted artifacts and portable build remain
unchanged. The trial was not adopted.

The light-wide CPU increase prevented a queue scheduling change. Inactive-tab
eviction was not introduced because reactivation costs were unmeasured.

### Tab-group restore under background-load gates (2026-10-25)

`experiments/pdfium/tabgroup-ui.ts` creates fresh test settings containing a
persisted group and invokes the real Restore Tab Group dialog asynchronously.
`OpenTabGroup()` loads entries sequentially; rendering and thumbnail engine
clones may overlap. The application code/binaries were not changed in this pass.
The previously frozen Release baseline and ownership candidate use matched DLLs,
hidden raw/staged PDBs, 900x1000 requested geometry, 120 DPI and 100% initial zoom.
Every restored path is verified by visiting all tabs after restoration.

Inputs are the independent Attention paper, BERT and Japanese IPA guide, plus
the derived Attention raster PDF. The 8/16-tab groups repeat these four sources
under separate paths. This is not coverage of 16 independent real-world files.
The group is read from generated settings; the Save UI had earlier two-file
coverage. Settings, cache files and captures stay in isolated `out/` directories.

Background monitoring uses [GetSystemTimes](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getsystemtimes):
total CPU is kernel+user, busy CPU subtracts idle, and target-process CPU is
subtracted to estimate other activity. Kernel time includes idle; this host has
16 logical processors. The remainder includes the harness and OS services, not
just unrelated apps. This reduces interference but does not isolate CPU cores,
frequency, disk activity or paging.

Fixed before the primary runs:

- Start after three consecutive one-second samples with total busy CPU ≤10%
  and OS memory load ≤85%.
- Accept a measured row only with other-CPU mean ≤10%, p95 ≤20% over 200 ms
  windows, and memory load ≤90%.
- Accept a pair only if both rows qualify and starting memory load differs by
  at most three percentage points. Retry at most three times; retain failures.
- Alternate attempted starting order. After exclusions each 4/8-tab dataset
  has three baseline-first pairs and one candidate-first pair: residual order
  imbalance remains.

The CPU wrapper uses separate FILETIME output buffers: the shared-buffer probe
returned zero idle time on this host. Independent P/Invoke queries bracketed
and verified the wrapper's counters/units. A preliminary 20 ms CPU-p95 policy
was rejected during calibration for short-interval noise; 200 ms windows were
fixed before the primary runs. Some adjacent raw snapshots backstep slightly;
every used 200 ms window was audited for positive total/idle deltas. Calibration
data is excluded from the primary comparisons.

Four qualifying launches per variant/count; whole-process medians, before → after:

| Tabs | Restore peak Private, MiB | OS peak working set, MiB | Active-ready, ms | Restore CPU, ms | Tab switch median, ms |
| ---: | ------------------------: | -----------------------: | ---------------: | --------------: | --------------------: |
|    4 |             133.4 → 130.9 |            158.7 → 156.3 |    691.0 → 767.9 |   367.2 → 406.3 |           26.2 → 24.7 |
|    8 |             164.8 → 161.5 |            189.6 → 186.4 |  1104.2 → 1158.9 |   570.3 → 640.6 |           27.5 → 28.1 |

Active-ready means the final selected restored tab is fully rendered and the
control interface responds after all entries were opened. It is not first-paint
timing or a guarantee that background thumbnail work has ended. Restore peaks
include another 500 ms of settling; screenshots occur after timed traversal.
Private Bytes sampling requests 20 ms intervals; qualifying maximum gaps were
46–54 ms, so short peaks can be missed. OS peak working set is cumulative from
the fresh process start.

After visiting all tabs, Private Bytes were 118.1→117.2 MiB (4) and
153.2→153.2 MiB (8). Working sets were 143.5→142.1 and 177.9→177.9 MiB.
The 2–3 MiB restore-peak differences are small; these runs establish no substantial
ordinary tab-group benefit or general speedup. Residual background load and
order imbalance prevent attributing every small difference to the mutex.

Across the two primary output directories, 32 processes produced 16 pairs:
eight qualify (4/8 tabs), eight are excluded. Six excluded pairs are 16-tab
attempts: other-CPU means reached 11.9–21.3%, with p95 up to 35.6%. All failed
the unchanged limits. The user confirmed a concurrent heavy task cannot be
stopped, so no further performance runs were started. A qualifying 16-tab
excluded measurements are not adoption evidence.

All 108 paired canvas images matched, including 96 from excluded 16-tab pairs.
The latter validate rendering/path restoration in those attempts, not performance.
PDBs were restored after every failed/finished run. Unrelated formatter-only
hunks were reverted. No full suites, portable replacement or
additional application optimization was performed.

Results and audits are in `data/tabgroup-2026-10-25.json`. The ownership
candidate remained a large-tile peak-memory experiment pending the quiet-host
rerun below.

### Quiet-host 16-tab rerun and rollback (2026-10-25/26)

The rerun used the frozen executables, DLLs and four sources above. Four of five
pairs met the fixed CPU/memory gates; the first pair was excluded for 11.1%
background CPU mean. Both variants' 32 paired canvas images matched. Eligible
whole-process medians, baseline → trial:

| 16-tab restore      |  Baseline |     Trial |
| ------------------- | --------: | --------: |
| Peak Private Bytes  | 243.5 MiB | 230.1 MiB |
| OS peak working set | 267.7 MiB | 254.4 MiB |
| Active-ready        | 2338.4 ms | 2376.5 ms |

Peak Private Bytes fell 13.4 MiB (5.5%). One of four pairs had a 1.0 MiB higher
peak with the trial. The largest sampling gap was 55.6 ms. The 4/8-tab gains
remain small and the light-wide single-tab CPU regression remains. The trial
was rejected for general use; only its render mutex and allocation counters
were removed from `EnginePdfium.cpp`, restoring its `6a4198892` content. Full
results are in `data/tabgroup-16-idle-2026-10-25.json`.

The reverted Release and Debug built with zero warnings/errors.
Debug needed retries for intermittent output-file `LNK1104` errors.
`tests/ad-hoc-pdfium.ts` passed on both rebuilt executables. A four-document
ownership probe on the Release executable measured 82.8 MiB Private Bytes in an
empty window, 153.6 MiB after visiting all tabs and 84.6 MiB five seconds after
closing them. Cache Info reported seven tiles while open and zero after close.
Its 39.49 MiB tile estimate assumes four bytes/pixel, so it is not an allocation
breakdown for compact gray/BGR tiles.

### Pixel accounting and controlled CPU comparison (2026-10-26)

Cache Info now reports known pixel payload (`stride * height`) separately from
the unchanged eviction estimate. In one four-document diagnostic, seven tiles
cost 23.10 MiB of pixels versus the 39.49 MiB policy estimate. Private Bytes were
80.8 MiB empty, 153.1 MiB after visits and 83.7 MiB after closing/settling.
These are not SDK allocation measurements; GDI/allocator overhead remains separate.

The trial bounds renders above 16 MiB with an exclusive gate; small renders share
the gate. Large conversions release the SDK lock after closing SDK handles so
UI requests can cancel conversion. Fonts, pixels, resolution and cache eviction
accounting stay unchanged. The overlap check failed on the preceding candidate
and passed on the final trial. The trial is saved as
`experiments/pdfium/render-gate.patch`; it no longer applies to current source.

Exploratory memory/CPU comparisons did not monitor background CPU continuously.
They are not sufficient to attribute CPU differences to the code. A separate
group-restore benchmark rejected all three attempted pairs under its existing
background-load limits. Those restore timings are not adoption evidence.

`experiments/pdfium/load-ui.ts` then reran the light-wide single-tab case:

- Three consecutive one-second start samples: host CPU <=10%, memory load <=85%.
- An independent Bun process samples host/target CPU and memory every 200 ms,
  including while the UI driver blocks. Maximum observed sample gap: 217.8 ms.
- Accept rows only with other-CPU mean <=10%, p95 <=20% and memory load <=90%.
  Paired starting memory load must differ by at most three percentage points.
- Same DLLs/PDF/settings/geometry, hidden raw/staged app PDBs, warm file cache,
  target idle before timing, alternating order; 24 zoom cycles at 35 ms intervals.

All four pairs qualified on their first attempt. Other-CPU means were 2.6–4.8%,
p95 8.1–13.5%. Whole-process medians, before -> trial:

| Light-wide, one tab    | Before |  Trial |
| ---------------------- | -----: | -----: |
| Process CPU, ms        | 2406.3 | 2656.3 |
| Zoom batch -> idle, ms | 3454.6 | 3441.8 |

CPU rose 10.4%; three pairs rose and one fell. Four pairs do not establish
universal behavior, but background load alone no longer explains the observation.
The large-tile savings remain a workload tradeoff. The trial is not enabled in
normal builds; no startup or general resident-memory improvement is claimed.

The default-v1 font callback probe initially changed alias pixels because of its
face-name terminator handling. Matching internal-style name lengths restored all
15 paired PNGs. This correction is probe-only. Version 2 still changed alias
pixels with normalized names, so application font matching remains untouched.

The trial matched 38 paired canvas images and completed 40 document lifetimes,
including the wide fixture. Stable Release/Debug builds passed the targeted GUI
and new two-document disk group/session-restart checks. The cache serializer's
focused harness passed 27 checks. Full unit suites were not run; the clipboard
baseline failure was fixed later. Condensed results, hashes, exclusions and
controlled CPU samples are in
`data/memory-2026-10-26.json`.

### Normal-PDF startup and resident-memory diagnosis (2026-10-26)

`experiments/pdfium/normal-startup-ui.ts` opens a PDF from a fresh empty Release
window, waits for render idle, samples after one second, closes it and samples
again after one second. It uses the same executable and DLLs for both engines,
fresh isolated settings, a warm OS file cache, hidden application PDBs and the
same 900x1000 window. An independent Bun process samples host and target CPU,
process memory and OS memory load every 200 ms while the UI driver may block.
The existing background-load gates apply: three quiet one-second start samples;
other-CPU mean <=10%, p95 <=20%, OS memory load <=90%, and paired starting
memory load within three points. Attempts alternate engine order.

Dispatch **SolokPDF startup performance** from GitHub Actions to repeat both
comparisons on a hosted Windows runner. `--ci` takes seven alternating pairs
per PDF, records three start-load samples per attempt and keeps pairs that miss
the load gates marked non-qualifying. Use paired PDFium-minus-MuPDF gaps and
their trends; hosted-runner absolute times are not comparable to local times.

```powershell
.work/tools/bun-windows-x64/bun.exe experiments/pdfium/normal-startup-ui.ts --runs 3 --output out/solok-normal-startup-2026-10-26 .work/corpus/attention-1706.03762v7.pdf .work/corpus/independent/bert-1810.04805.pdf .work/corpus/independent/ipa-2026-soshiki.pdf
```

Three qualifying pairs each for the attention paper and independent BERT PDF:

| PDF       | Open to render idle, PDFium / MuPDF | Private Bytes above empty, PDFium / MuPDF | Private Bytes above empty after close, PDFium / MuPDF |
| --------- | ----------------------------------: | ----------------------------------------: | ----------------------------------------------------: |
| Attention |                    282.8 / 131.1 ms |                             7.7 / 5.8 MiB |                                         0.5 / 1.1 MiB |
| BERT      |                    256.0 / 123.7 ms |                             9.6 / 3.7 MiB |                                         0.2 / 1.6 MiB |

Eligible other-CPU means ranged 3.2–9.8%, p95 reached 17.2%, OS memory load
reached 61%, and the largest monitor gap was 216.8 ms. Four pairs were excluded
for background CPU (two BERT, two IPA attempts); the final IPA attempt could
not start after the host exceeded the quiet-start limit for 60 seconds. No IPA
performance or memory comparison qualifies. Condensed results are in
`data/normal-startup-2026-10-26.json`. A pilot caught and corrected an
empty-window `WaitRenderIdle` call in the measurement script; pilot data are
excluded. Application C/C++ code and PDFium rendering were not changed.

This isolates PDF opening from process startup. The two qualifying documents
point to PDFium's first-page path as a startup cost, not a general shell-start
cost. Prior phase logging measured a 368.8 ms first-page load versus an 8.9 ms
bitmap render on the attention paper; a raster first-page load took 2.1 ms.
Its unembedded Times-Roman and the font-info v2 probe make font matching a
plausible cause, not a proven allocation or CPU breakdown. Font-info v2 changed
alias text pixels and remains probe-only. The normal-PDF runs did not enable
profiling, so their open times cannot be assigned to one PDFium API. Background
windows span open, settle and close; a brief load spike during open can still
bias one timing. Three pairs per document do not establish a general speed gap.

The empty window used about 81–82 MiB regardless of the selected engine. After
closing one document, PDFium's Private Bytes were within 0.2–0.5 MiB of its
empty baseline. This does not support a large one-document SDK leak. Prior
four-document accounting measured 153.1 MiB after visits versus 80.8 MiB empty;
23.1 MiB was known cached pixel payload, leaving roughly 49 MiB across SDK,
GDI, UI caches and allocator overhead unassigned. Whole-process counters cannot
identify an owner or justify cache eviction changes. These warm open timings
are not direct process-launch or first-paint measurements. A controlled direct
launch comparison follows.

Decision at this stage: continue diagnosis only. Measure direct process launch,
time first-page loading in Release, and attribute non-pixel memory before
proposing a change. Any font-path candidate must preserve PDFium's font
selection, antialiasing, resolution and colors and match rendered text pixels,
including aliases and Japanese glyphs.

### Controlled direct launch and first-page attribution (2026-10-26)

`experiments/pdfium/direct-startup-ui.ts` launches the same Release executable
with each PDF on its command line. An independent CPU/memory monitor is ready
before process creation and attached within 6–9 ms. The script waits for render
idle, samples memory again after one second, then reads Cache Info's measured
pixel payload and closes the PDF. It uses the same settings, window, DLLs, PDB
exclusion and background gates as the empty-window open comparison. Profiling
is disabled in performance rows; separate profile runs are diagnostic only.
The CI workflow uses the two public arXiv PDFs only; IPA has no known public
source URL. It uploads raw samples and a summary for 30 days.

```powershell
.work/tools/bun-windows-x64/bun.exe experiments/pdfium/direct-startup-ui.ts --runs 3 --output out/solok-direct-startup-2026-10-26 .work/corpus/attention-1706.03762v7.pdf .work/corpus/independent/bert-1810.04805.pdf
.work/tools/bun-windows-x64/bun.exe experiments/pdfium/direct-startup-ui.ts --runs 3 --output out/solok-direct-startup-ipa-2026-10-26 .work/corpus/independent/ipa-2026-soshiki.pdf
```

All six text-PDF pairs and three IPA pairs qualified. One additional IPA pair
was excluded for background-CPU p95 above 20%. Eligible other-CPU means were
at most 7.5%, p95 at most 17.7%, OS memory load at most 64%, and the longest
monitor gap was 218.6 ms. Medians of three pairs per document:

| PDF       | Launch to render idle, PDFium / MuPDF | Paired PDFium delay | Settled Private Bytes, PDFium / MuPDF | Cache pixels, PDFium / MuPDF |
| --------- | ------------------------------------: | ------------------: | ------------------------------------: | ---------------------------: |
| Attention |                        1606 / 1155 ms |             +429 ms |                       86.5 / 83.4 MiB |                5.1 / 6.4 MiB |
| BERT      |                        1420 / 1112 ms |             +284 ms |                       88.1 / 80.9 MiB |               8.0 / 10.6 MiB |
| IPA       |                        1568 / 1509 ms |              +13 ms |                       92.0 / 96.7 MiB |               8.0 / 10.6 MiB |

The paired Private-Bytes differences were +3.1, +7.2 and -4.7 MiB. After
closing, both engines returned to about 79–81 MiB in these fresh processes.
GDI and handle counts were similar. PDFium's smaller measured tile payload
cannot explain its higher text-PDF Private Bytes. It does not identify the
remaining bytes: SDK, other app caches and allocator/GDI overhead are still
combined. A sampled startup peak is not an allocation trace, and 200 ms polls
can miss short peaks. These are warm-file, process-start-to-render-idle times,
including UI/control work, not cold boot or first-paint latency. The separate
pilot pair is excluded from the planned primary comparison.

With `SOLOKPDF_PROFILE=1`, Release logged first-page `FPDF_LoadPage` time of
366.5 ms for Attention and 289.5/404.8 ms for BERT; drawing took 6.7–7.3 ms.
IPA's first-page load took 2.8/10.3 ms, with 23.9–24.3 ms drawing. Document
load took 15–41 ms in these traces. The same pinned PDFium DLL was used by the
earlier standalone font probe: it recorded one 243–306 ms font enumeration on
both text PDFs and none on IPA across three rounds. Its instrumented default-v1
path matched all 15 paired PNGs, but it is not an in-app allocation trace.
The font-info v2 path changed alias text pixels and remains rejected. The
combined evidence makes first-use font enumeration the leading startup cause
for these text PDFs; it does not prove the exact application font calls or
their retained memory.

At this stage, startup savings appeared plausible on PDFs that trigger font
enumeration; IPA showed no general PDFium delay. Resident-memory savings were
unestablished, so tile-cache policy stayed unchanged. A font-path change needed
matching pixels for aliases and Japanese glyphs, as well as unchanged font
selection, antialiasing, resolution and colors. No optimization was made then.

Condensed results and hashes: `data/direct-startup-2026-10-26.json`.

### Non-pixel allocation attribution and continuation decision (2026-10-26)

An opt-in Release profile now records process Private Bytes and working set at
PDFium load/render/close phase markers. It built with zero warnings/errors, and
`tests/ad-hoc-pdfium.ts --no-build` passed against the instrumented executable.
The stable portable executable was restored after the build. Profile-phase deltas in the
application overlap UI and render allocations, so they are not PDFium-only
allocation counts. Six direct-launch pairs qualified and three were excluded by
background CPU or monitor gaps; they are diagnostic and excluded from the
performance medians above.

`experiments/pdfium/render.cpp` now snapshots process memory around PDFium
initialization, document/page load, bitmap/render, and each close. The
standalone `alloc-probe.ts` checks three consecutive quiet one-second host
samples before each launch (CPU <=10%, OS memory load <=85%), then compares
the rendered PNG with the earlier unmodified probe. Three runs per document
used the pinned DLL, page 1, 96 DPI and LCD text. All nine default-path PNGs
matched. Median net Private Bytes at `FPDF_LoadPage`:

| PDF                | Default page load | Font data returned by callbacks | After document close |
| ------------------ | ----------------: | ------------------------------: | -------------------: |
| Attention          |         +2.05 MiB |                        1.44 MiB |            -2.05 MiB |
| BERT               |         +2.23 MiB |                        1.44 MiB |            -1.57 MiB |
| IPA                |         +3.91 MiB |                               0 |            -3.89 MiB |
| Font-alias fixture |        +36.17 MiB |                       36.88 MiB |           -36.03 MiB |

The font callback profile separately matched the default-path PNGs. Attention,
BERT and the alias fixture each triggered one font enumeration; IPA triggered
none. The first two returned 225 font-data blocks; the alias fixture returned 299. Their callback time is consistent with the previously observed slow first
page, but these short runs have no continuous background CPU gate and are not
new timing evidence. The alias fixture is 16 KiB yet makes PDFium retain about
36 MiB until document close. This identifies font data as the principal source
of that fixture's non-pixel memory. For the normal text PDFs, font data accounts
for part of the roughly 2 MiB page state, not the entire application's memory.
The IPA page state arises without this font enumeration.

The probe-only font-info v2 path reduced page-load Private Bytes to 1.60 MiB
for Attention, 1.84 MiB for BERT and 16.34 MiB for the alias fixture. For the
alias fixture it returned 15.39 MiB of font data in 62 calls, versus 36.88 MiB
in 299 calls on the default path. V2's alias PNG differed from the default
path in all three trials; an earlier application comparison also found alias
text pixel changes. It is therefore rejected as an application change.

`multi-alloc.cpp` isolates PDFium from the application and tile cache. It opens
the same four documents, loads/closes page 1 of each, holds all documents, then
closes them. Three alternating-order runs, each after the quiet-start gate,
measured +42.20–42.30 MiB Private Bytes while open and +0.57–0.66 MiB after
close relative to the post-initialization baseline. This probe uses PDFium's
file-path loader rather than the application's custom file callback. The three
ordinary PDFs without the alias fixture used +7.69–8.14 MiB while open, and
the alias fixture alone used +36.21 MiB. The latter dominates the
four-document result; it must not be generalized to ordinary PDFs. These are
process-wide net measurements of the isolated SDK path, not allocation stacks
or a complete application memory breakdown.

The corresponding application four-document diagnostic was repeated in reverse
engine order. PDFium's visited-all Private Bytes were 152.9/152.6 MiB versus
MuPDF's 143.4/143.3 MiB. PDFium's measured cached pixel payload was 23.1 MiB
versus MuPDF's 29.7 MiB. After all tabs closed and settled, PDFium returned to
83.6/84.7 MiB from 82.8/81.7 MiB empty; MuPDF remained at 116.6/116.9 MiB
from 81.7/81.6 MiB empty. GDI/handle counts were similar. The isolated PDFium
probe explains why the synthetic alias document can dominate PDFium's open-tab
Private Bytes. Pixel payload, SDK net memory and application Private Bytes
cannot be added as exact ownership buckets: GDI backing, allocator overhead,
render work and UI caches differ between processes. The remaining ordinary-PDF
application increment is not assigned to an exact allocation stack.

Windows heap ETW capture was attempted with `wpr -start HeapSnapshot -filemode`
and denied by the OS (`Access is denied`); snapshot heap configuration was
disabled. UMDH, GFlags and VMMap were unavailable here, and the pinned PDFium
package contains no PDB. Thus exact heap call stacks and the remaining
application-side buckets cannot be established in this environment. This is
the remaining measurement limit, not evidence of a PDFium leak. The small
post-close residuals and repeated document-close recovery argue against a
large persistent PDFium leak in this corpus.

At this stage, first-use font enumeration was the specific startup candidate.
Font-info v2 changed text pixels, so tile-cache policy and rendering settings
stayed unchanged. No optimization was implemented in this diagnostic pass.
Condensed results and hashes are in `data/allocation-2026-10-26.json`.

## Phase 5: portable development identity

The initial `48eb0f96a` Debug and Release ZIPs excluded PDBs, settings,
caches and downloaded PDFs. On 2026-10-27 both were rebuilt with theme page
colors. Extracted packages opened and rendered PDFs, including with a dark
theme, and exited normally without a PDB or source tree. The host briefly
denied file reads and process creation after a build; retries passed without
security or ACL changes, and the cause was not established.

The 2026-10-29 Release ZIP at `2091722eb` was 23,051,111 bytes. Its exe
passed all 18 `ad-hoc-pdfium*.ts` tests plus Vim, count prefix, shortcuts,
sidebar and Merge PDF checks. Signing needed private-key access outside
the sandbox; locked-session cursor input blocked `issue-5819`. The extracted
ZIP opened and rendered a PDF, then exited with code 0.

SolokPDF's names, settings and notices: [Portable identity](features.md#portable-identity).

## System font cache (2026-10-26)

The extended probe (`pdfium-render.exe --font-profile --gdi-enum`) split the
first text page's 218–334 ms font enumeration: GDI's own enumeration took
3–5 ms; 198–296 ms were font reads PDFium makes from inside it. For each of
~112 localized family names (Japanese names on this system) PDFium opens the
font with GDI and reads its `name` table for the PostScript name
(`CFX_FontMapper::AddInstalledFont`, `GetPSNameFromTT`). IPA uses only
embedded fonts and enumerates nothing.

`src/solokpdf/PdfiumFontCache.cpp` wraps PDFium's default system font info and
serves those reads from `pdfium-fonts.cache` in the app data dir: per family,
whether a font opened and its nameID 6 records byte for byte (27 KB). Only
those records are read by `GetNameFromTT`, so PDFium derives the same names.
The key is the PDFium version, GDI's full family list and the fonts registry
keys' write times; a mismatch re-records. The wrapper also drops the trailing
NUL PDFium's `FPDF_SYSFONTINFO` adapter keeps in face names, which the earlier
probe needed for identical pixels. `SOLOKPDF_FONT_CACHE=0` disables it.

`experiments/pdfium/font-cache-check.ts` renders pages in the Release app with
the cache off, cold and warm, three rounds. All Attention p1/p4, BERT p1 and
IPA p1 images matched. Slowest page load: off 116–273 ms, cold 119–302 ms,
warm 31–62 ms on Attention/BERT; IPA 7–12 ms throughout. Warm enumeration
took 27–58 ms: 7–15 ms for the key and cache, the rest PDFium's own pass over
~5,200 GDI entries. `tests/ad-hoc-pdfium.ts` compares off/cold/warm on a
fixture with unembedded localized fonts and Japanese glyphs; serving empty
`name` tables made it fail. Results: `data/font-cache-2026-10-26.json`.

### Direct launch with a warm cache

`direct-startup-ui.ts --warm` launches each fresh settings dir once unmeasured,
so the measured PDFium run replays the cache (confirmed in every text-PDF log).
Three qualifying pairs per document; two pairs excluded for background CPU.
Paired PDFium minus MuPDF launch-to-render-idle medians:

| PDF       | Cold cache (earlier pass) | Warm cache | Warm pairs, ms |
| --------- | ------------------------: | ---------: | -------------: |
| Attention |                   +429 ms |    +123 ms |     123/129/72 |
| BERT      |                   +284 ms |    +114 ms |    118/114/111 |
| IPA       |                    +13 ms |     +10 ms |        10/2/11 |

Absolute times were about half the earlier pass's for both engines (host
state differs); only paired differences are comparable. Diagnostic
`--profile` runs on the text PDFs: document load 21–26 ms; the two visible
pages render one after the other under `gPdfiumLock`, page 1 waiting 49–52 ms;
its load then took 45–53 ms, 42–51 ms of it the font replay. On BERT the
start-page thumbnail thread opened the PDF again and waited 118–136 ms for the
lock. Results: `data/direct-startup-warm-2026-10-26.json`.

### Startup font warm-up

`StartPdfiumWarmUp()` runs at startup when PDFium is the engine: a background
thread loads a one-page in-memory PDF with unembedded Helvetica, so PDFium
builds its font list while the window starts. It keeps its runtime reference,
so the list also serves documents opened after others close (before, closing
the last PDF destroyed the library and the next one enumerated again).
`SOLOKPDF_WARMUP=0` disables it. Every document now pays the enumeration once
in the background, including IPA-like ones that never needed it.

Profiles: the warm-up took 43–54 ms and ended before the document load took
the lock. `font-cache-check.ts` (2 rounds) matched off/cold/warm and the
previous build's hashes; first-page loads fell to 3–14 ms. Same-exe A/B,
warm-up on minus off, five pairs each: Attention −91 ms, BERT −105 ms, IPA
+5 ms (−15 to +93). Against MuPDF, on a noisier host than the warm-cache
pass: +13/+79/+56 ms. Closed-document Private Bytes stayed at MuPDF's level
(77.7 vs 77.6 MiB). Results: `data/font-warmup-2026-10-26.json`.

### Shared thumbnail engine

The home-page thumbnail thread reopened the PDF (BERT above), adding a load
and render under the global lock while the view rendered. For PDFium tabs it
now takes a reference to the tab's engine instead. Every PDFium run then
opened the document once, and BERT's thumbnail PNG was byte-identical. Against
MuPDF (5 pairs each, warm cache and warm-up): BERT +64 ms, Attention +26 ms,
IPA −8 ms. BERT's remaining gap matches its two visible pages rendering in
turn under the lock. `issue-5817` and `issue-6352` failed at the time because
they wrote `SumatraPDF-settings.txt`; the settings-path fixes came later.

### Narrower lock scope

A 4-tab Release profile showed each tab's load waiting 21–47 ms for the lock
while the previous tab rendered. Opening a file took 19–38 ms in-app; opening
the same files from another process took 19–29 ms, so the cost is the open
itself, not PDFium (`FPDF_LoadCustomDocument` took 0.2–3.5 ms). Renders held
the lock for the backdrop fill and gray/BGR conversion too. Now the file is
opened and read before the lock, and `DrawPage()` holds it only from
`FPDF_LoadPage` to `FPDF_ClosePage`; the backdrop is a `memset` of the same
bytes `FPDFBitmap_FillRect` wrote. `font-cache-check` matched the earlier
hashes and a debug view capture was byte-identical.

`benchmark-ui.ts --release --warm` (3 runs, no background gates), 4 tabs,
PDFium minus MuPDF: +68 ms before, +50 ms with file I/O outside the lock,
+19 ms with both. 1-tab medians moved within noise (+17, +15, +62 ms; the
control connected at the same time in the gated runs). Results:
`data/lock-scope-2026-10-26.json`.

### Zoom latency

`experiments/pdfium/zoom-ui.ts` (Attention, warm cache, 5 alternating runs)
times zoom command to render idle. PDFium medians were lower or equal despite
drawing tiles one at a time: 200% 38 vs 63 ms, 400% 40 vs 60, 800% 26 vs 22,
150% 33 vs 52, fit width 20 vs 20, 100% 19 vs 26.

### Memory by region type

`experiments/pdfium/memory-map.ts` sums committed and working-set bytes per
image, mapped file and private memory (`processMemoryMap()` in
`tests/winapi.ts`: `QueryWorkingSet` + `VirtualQueryEx`), at render idle and
after closing all tabs. Before this change, total working set was already at
MuPDF's level: BERT 146.1/147.5 MiB, Attention 144.3/142.9, 4 tabs
173.4/181.6 (PDFium/MuPDF); after close +1.3–2.3 MiB, mostly the kept PDFium
runtime and DLL pages. Private memory differed (BERT 73.4/64.5, 4 tabs
100.8/83.5) because PDFium's color tiles were heap buffers, while MuPDF puts
tiles in DIB sections over pagefile-backed mappings, which neither Private
Bytes nor Task Manager's memory column counts. A DIB section without a mapping
didn't help: GDI allocates its bits as private memory.

PDFium's gray and color tiles now use `CreateMappedDib()` like MuPDF's.
Private memory became 65.3/64.7 (BERT), 66.2/64.5 (Attention), 69.7/77.5
(IPA) and 80.1/83.0 MiB (4 tabs); total working set didn't change, since the
same pixels moved. The debug view capture was byte-identical, unit tests
passed and zoom medians stayed within noise (200% 39 vs 61 ms for MuPDF).

### Leak check of the 2026-10-26 additions

`experiments/pdfium/leak-ui.ts` runs one Release process (`96ac65471`) for a
set time. Each round opens four tabs: a generated 3-page form (24 fields, with
and without appearances), a generated page set with Named/GoToR links and
45-degree text, Attention and BERT. In each tab it steps through five zooms,
pages forward, selects text, reads links and searches, then closes all tabs
and samples the process after 500 ms. 224 rounds ran in 40 minutes (about
2,700 tab opens plus 1,800 link/search engines).

| Closed-state sample | Rounds 6–55, min/median/max |    Last 50 rounds |
| ------------------- | --------------------------: | ----------------: |
| Private Bytes, MiB  |           109.6/111.8/133.7 | 110.8/111.3/124.5 |
| Working set, MiB    |           139.3/147.1/168.7 | 139.8/140.3/153.4 |
| Handles             |                 651/657/664 |       652/652/652 |
| GDI / USER objects  |                 222 / 76–77 |          222 / 74 |

Fitted growth after five warm-up rounds: −8 KiB Private Bytes, −0.03 handles
and 0 GDI objects per round. Private Bytes alternate between about 111 and
120 MiB from round to round (allocator/cache state), so a leak below roughly
10 KiB per round would not show. This bounds the new form handle, form page
views, MuPDF link queries and text quads; it is not an hours-long proof.

### Lock-free page sizes for the UI thread

`PageMediabox` took the global lock even for a cached size, so the UI thread
waited for whichever page was drawing: about 10 ms per call at BERT startup.
Sizes are now published atomically and read without the lock. Renders still
read them under the lock before allocating, which keeps out the rejected
size-cache candidate's extra concurrent tile buffers. Traced UI-thread lock
waits at startup fell to one 3–7 ms `GetToc` wait.

Same DLLs, two rounds of 1/4 tabs (`memory-ui.ts --large --cycles 24`, no
background-load gates), before → after:

| Wide fixture | Zoom → idle, ms       | Peak Private Bytes, MiB |
| ------------ | --------------------- | ----------------------- |
| Dense        | 3759–4271 → 2266–2289 | 403–475 → 332–336       |
| Light        | 2284–2316 → 2276–2287 | 330–338 → 330–338       |

All 20 view comparisons matched. BERT/Attention direct-launch render idle
didn't change measurably (+31–46 ms behind MuPDF before, +46 ms after, four
gated pairs each); the stall delayed UI work, not rendering.

## UI review (2026-10-29)

Reviewed `ee2cdc1e7` and every commit in `ee2cdc1e7..0e219f451`: Light Gray, count prefixes, shortcuts dialog and VS entries, keyboard scroll distance, Vim mode and link hints, update checks, restore session, and keyboard help. The refactor is `ee040d363`.

### Findings

| Severity | Location                                                 | Scenario                                                                                                                          | Resolution                                                         |
| -------- | -------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------ |
| Medium   | `src/VimKeys.cpp:331`, `src/shared/Accelerators.cpp:198` | JIS `:`, `'`, and backtick use different virtual keys from US; Vim commands fail. `/` and `?` also depended on physical OEM keys. | Match produced characters; JIS layout regression test. `d6515434a` |
| Medium   | `src/shared/LinkFollow.cpp:265`                          | Pressing `f` on a page with no links left Vim hint mode set; later plain keys were consumed.                                      | Clear the mode through the normal stop path. `30f0033b2`           |
| Medium   | `src/VimKeys.cpp:300`, `src/VimKeys.cpp:396`             | `Ctrl+E` and `Ctrl+Y` ignored `KeyScrollLineAmount`.                                                                              | Use the keyboard scroll helper. `90adca0ab`                        |
| Medium   | `src/SumatraPDF.cpp:176`, `src/ng/SessionState.cpp:432`  | `RestoreSession = true` reopened documents even when file history was disabled and the checkbox was unavailable.                  | Require `RememberOpenedFiles` at startup. `dc785dbda`              |
| Medium   | `src/VimKeys.cpp:346`                                    | JIS `;` is `VK_OEM_PLUS`; the Vim hint matcher only accepted the US OEM key, so a `;` hint could be cancelled.                    | Capture the produced character. `b682c262a`                        |
| Medium   | `src/VimKeys.cpp:198`                                    | Enter or Escape during IME composition in the `:` edit submitted or closed the command before the IME handled it.                 | Pass both keys to the edit during composition. `0593bce2d`         |

No further actionable defect was found in the theme, shortcuts dialog, VS entries, update-check guard, or keyboard-help changes. Non-Vim bindings remain in the original accelerator layer. Mark jumps check the page against the current document before setting scroll state. The startup and Vim regressions above were observed failing before their fixes and passing afterward.

## Full-suite triage (2026-10-29)

The paired run at `e7de6e7ac` reached 462 eligible tests per engine: 122
distinct failures (S80, P30, R5, E5, M2). Settings-path fixes (`9653c39a3`,
E5) and test repairs resolved S; PDFium work including B14–B29 and B48
addressed P. B50 skips by-design gaps on hosted CI. Both engines passed run
41349548951; B37's unlocked-desktop checks passed after correcting RTL toast
printing. Hosted CI has not yet run the changed test.

On the original `zlib.3.pdf`, the RTL toast had style `0x500008` on both
engines. Its window-DC Z bar was upright at x=43, y=27. PrintWindow with
`PW_RENDERFULLCONTENT` instead captured a clipped strip at y=2; its longest
bar was at x=84 on PDFium and x=33 on MuPDF. The former tripped the old
left-half assertion even though both displayed toasts were upright. The app
now paints the toast for `WM_PRINTCLIENT`, and the test uses standard
PrintWindow, which does not need displayed pixels.

## B62 widget action query gate (dropped, 2026-11-03)

Pinned PDFium 158.0.8111.0 exposes a widget's `/A` only as a dictionary type.
Its public headers provide no widget action handle or nested `/S` value;
`FPDFAnnot_GetLink` accepts only `/Link` annotations. Form JavaScript getters
cover keystroke, format, validate and calculate, not a button's click action.

Temporary profiling around `PdfLinksMupdf` in a Debug build measured 101
JavaScript-only button queries. Median: 1.214 ms on a 1,296-byte form and
2.512 ms on the same form with a 35 MiB unreferenced stream (36,701,538
bytes). A document-wide query would still pay this cost on the first
JavaScript-only button and scan pages that were not requested. B62 remains
the per-page lightweight query; the profiling code was removed.

## Empty-window Direct2D memory (2026-11-04)

An earlier software Direct2D comparison was invalid: the experiment build reused
the GDI+ object from the preceding test. The original executable also loaded
local symbols, adding about 22 MiB to its empty-window working set. The corrected
software build recompiles both Gfx files. Comparison copies have their executable
debug directories removed; their PDFium and engine DLLs match.

On one Windows host, three alternating Release launches per variant used fresh
settings, a 900x1000 window, a hidden desktop and no PDFium warm-up. At eight
seconds, median working set / Private Bytes were 94.3 / 75.2 MiB for default
Direct2D, 70.3 / 44.0 MiB for software Direct2D, and 60.4 / 41.0 MiB for
GDI+. Three PDFs with one and four tabs also used less private memory with
either alternative. Both alternatives matched the default canvas in all 24
captured page/zoom/scroll conditions; one captured text selection also matched
in the document region. Full-frame UI pixels differed; random Home tips prevent
attributing all empty-window differences to rendering.

Three short runs of tab switches, resize and scroll completed for each mode.
These timings have no background-load gate, and fixed waits affect zoom/scroll;
they cannot establish a performance ranking. Long-term stability, broader UI
coverage and other graphics drivers remain untested. GDI+ was then made the
SolokPDF default. Measurements and hashes:
`data/ui-renderers-2026-11-04.json`.

Three paired empty-window runs on the same host compared 3.6.1 with the GDI+
trial, using fresh settings and executable symbols removed from the trial.
Both requested a 900x1000 window, but 3.6.1 ignored `-window-pos`, so their
actual sizes were not matched. Median working set / Private Bytes were 41.8 / 15.0 MiB for
3.6.1 and 62.0 / 41.4 MiB for the trial with PDFium warm-up. Disabling warm-up
gave 60.4 / 41.0 MiB; forcing SAPI as well gave 53.1 / 40.2 MiB. Forcing SAPI
changes voice availability, so it is not an optimization decision. These are
process-wide counters, not heap ownership. A separate three-run QueryWorkingSet
probe counted non-shareable resident pages: 5.5 MiB for 3.6.1, 17.5 MiB for
the warmed GDI+ trial, 17.1 MiB without warm-up and 16.3 MiB with SAPI. These
are diagnostic page counts, not a claim of exact Task Manager equivalence.
Different app versions also have different UI and features. No further memory
change was made. See `data/gdi-startup-2026-11-04.json`.

## Deferred startup initialization (2026-11-04)

The crash handler now initializes symbols for a debug report instead of at
startup; crashes still write minidumps. Read-aloud voice selection is applied
on first use, while speed is retained at startup. Invalid saved voices are
cleared on first use, and settings reloads still update an active voice.

Three alternating empty-window Release runs on one Windows host used GDI+,
PDFium warm-up, a hidden desktop, fresh settings and a 900x1000 window. The
old executable's debug directory was removed; the new executable kept its PDB
available. At eight seconds, median working set / Private Bytes went from
62.0 / 41.5 MiB to 40.9 / 14.4 MiB. Non-shareable resident pages went from
17.5 to 9.1 MiB. No background CPU gate was used; these figures do not prove
first-open speed or general performance. A local intentional crash produced a
minidump with the crash comment. Results: `data/lazy-startup-2026-11-04.json`.

## GDI+ UI font scaling (2026-11-04)

GDI+ now uses the HFONT's pixel height for UI drawing, matching Direct2D's
size without applying display scaling twice. Tests cover 96, 120 and 144 DPI
with Latin and Japanese text. At 120 DPI the Home logo text matched the
Direct2D capture's height and differed by one pixel in width.

## Empty-window bitmap memory (2026-11-04)

Three alternating runs on one Windows host compared fresh Release processes
on a hidden desktop. Both frames were resized with `MoveWindow` and measured
three seconds later. Median non-shareable working set for 3.6.1 was 5.32 MiB
at 600x500 and 5.33 MiB at 1600x1000; SolokPDF used 6.89 and 11.76 MiB.
These counters approximate private resident pages, not Task Manager's exact
metric. No continuous host-load gate was applied.

Both versions buffer the canvas, but 3.6.1 uses `CreateCompatibleBitmap` and
SolokPDF uses a 32-bit DIB for Direct2D compatibility. An isolated GDI probe
painted a 1600x1000 bitmap: its non-shareable working set grew 6.11 MiB for a
DIB and did not change for a compatible bitmap. This supports the DIB as a
major contributor, but does not measure kernel or GPU allocations. The
subsequent change needs validation on other systems.
See `data/window-bitmap-memory-2026-11-04.json`.

## GDI+ canvas buffer (2026-11-04)

The GDI+ canvas now uses a compatible bitmap; Direct2D retains the 32-bit
DIB. On one Windows host, three alternating Release runs at 1600x1000 reduced
median non-shareable resident memory from 11.82 to 6.39 MiB with no PDF and
from 12.64 to 7.16 MiB with a PDF. The PDF canvas captures were pixel-identical
at 600x500 and 1600x1000. These process counters exclude kernel and GPU memory.
See `data/canvas-buffer-memory-2026-11-04.json`.

With that change, the same-size empty-window comparison at 1600x1000 measured
5.34 MiB for 3.6.1 and 6.35 MiB for SolokPDF in non-shareable resident pages
(three-run medians, one host). Instrumenting the other Gfx buffers in a debug
build found two live DIBs totaling 433,632 bytes at this size, both with and
without a PDF. This covers the initial UI, not every dialog or sidebar state.
See `data/ui-buffer-review-2026-11-04.json`.

## Keyboard input review (2026-11-04)

Vim prefixes and counts run before the accelerator table. The frame and canvas
use the main table; edit controls use a reduced table and the bookmarks tree
uses its own navigation rules. Custom bindings take priority over Vim keys.
Counts are cleared on focus loss, tab changes, Escape and unhandled keydowns.

The review kept native delivery in each control and centralized input-target
classification, shortcut precedence and key state in successive changes.
The initial handoff reported three or more passing Debug runs and a passing
Release run of `ad-hoc-vim-keys`, plus passing count, scroll-step,
shortcut-dialog and related issue tests.

Vim search and link hints now clear an unused count. During IME composition,
the Vim command line leaves Up and Down to the edit control instead of replacing
its contents with history. Tests simulate IME messages; a real IME session was
not exercised. Keyboard tests post window messages on a hidden desktop and do
not establish physical keyboard behavior across all input methods.

## Virtual sidebar rollout (2026-11-09)

`dff595cf0` added the opt-in prototype. `a844148bc` centralized expansion and
lifetime handling; `3412a2174` made virtual bookmarks and favorites the default
in Debug and Release, removing the opt-in switches and native sidebar drawing.
At rollout, E10 remained open for the F2 physical acceptance checks; see the
[later owner acceptance](#virtual-sidebar-acceptance-2026-11-09). Settings application
under `-for-testing` was fixed separately in [E11](#e11-settings-application-2026-11-09).

Expansion delegates from `SidebarTree` to `VirtTree`; depth-based node updates
and visible-row rebuilding live in `VirtTreeState`. `VirtTreeGuard` shares
model, row and window validity checks across expansion notifications without
changing their order. Debug probes live in `SidebarTree::TestMessage`.

The refactor passed Debug/ASan builds and existing navigation, reentrancy,
destruction and stale-UIA tests. Expansion depth and sibling collapse matched
before and after the change. The diff review found no further issues; no new
test files were added.

The rollout adapted existing tests to the virtual controls. The Vim test
reproduced posted arrow keys reaching document accelerators; selecting the
table by the sidebar's focus target fixed routing. Its tree-only run passed
three times, and the full Vim test passed. Navigation, styles, colors, all four
scrollbar modes, large trees and Markdown/HTML outlines passed. ASan covered
model replacement, destruction, stale UIA references and key routing in real
documents and the shared control.

Permanent overlay bars now reserve viewport space. The large-favorites test
failed before the last-row correction and passed three times after it. End
visibility, reentrancy and destruction checks also passed under ASan. The final
Release build had no warnings or errors; Light/Dark rendering and UIA/MSAA
passed on the hidden desktop.

The prototype exercised four scrollbar modes, RTL, high contrast and simulated
DPI changes. Debug and ASan covered 2,000 favorites and 4,000 bookmarks,
including scroll positions above 65,535, filtering and restoration. An actual
UIA client completed `ScrollIntoView` on the prototype after the equivalent
check timed out on the native tree. ASan covered model/window destruction during
accessibility notifications and scrollbar mode changes.
[Current test procedures](testing.md#virtual-sidebar-trees)

## E11: Settings application (2026-11-09)

Implemented in `87fcfd46c`.

Palette and Advanced Settings changes now rebuild derived settings from the
current values. Saving is separate; applying no longer rereads stale disk
values when `-for-testing` suppresses saves. Startup and external-file reloads
share the same normalization and initialization. Advanced Settings invalidates
the edited color's parsed cache without recreating the settings object.

The existing `command-palette-settings` and `adv-settings-home-reload` tests
failed before the fix. Both now exercise test mode and normal saving, checking
live values and the settings file after graceful exit. Test mode checks file
contents and modification time. Their suite entries follow `issue-5978`.

Windows x64 Debug built with no warnings or errors. Both changed tests and
`adv-settings-external-reload` passed three consecutive runs on the hidden
desktop. `ad-hoc-b70-settings` (PDFium and MuPDF), `reload-settings-memory-trim`,
`settings-restore-default`, `settings-persist` and `adv-settings-fresh-defaults`
also passed. B70's translated-settings check skipped because this build has no
embedded translations. Full suites were not run.

## E12: Input-target classification (2026-11-09)

Implemented in `1e49e9185`.

`MainWindow.cpp` now classifies keyboard targets as document, input, tree or
other. Accelerator selection and the document-input predicate share this
classification. Other children retain the full shortcut table without gaining
Vim/count input. Properties, Merge PDF and palette exceptions keep their order;
message targets and actual focus remain separate.

Windows x64 Debug built with no warnings or errors. The six baseline tests and
two additional routing checks passed after the change on the hidden desktop;
the Japanese IME API test ran without skipping. No full suites ran. See the
[coverage and remaining routes](keyboard-investigation.md#入力先共通化の結果e122026-11-09).
Input-target consolidation is implemented. The uncovered paths were checked
later in E13 below; physical input checks remain F3.

## E13: Keyboard route checks (2026-11-09)

Implemented in `c3859f4a7`.

Added posted-key checks for favorites, toolbar focus, both find UIs and their
history lists, menu activation and special modes. Merge PDF reuses
`issue-6372`'s message-loop Ctrl+A check. The
[coverage table](keyboard-investigation.md#自動テストの経路確認e13) records each path.

The reading-bar test failed with a pending count of 3 after Ctrl+Down. The same
count survived highlighter completion with Enter and keyboard-caret Right in
separate probes. Those paths now discard the count when they handle the key.

`find-history-alt-down` failed 3/3 on both the modified and clean baseline builds.
Setting the UI thread's Alt state alone did not fix it. Both find UIs now use a
shared ComboBox helper for Alt+Down/Up. The test sets that state, posts key
press/release pairs and checks both compact and floating find UIs.

`keyboard-input-targets` is registered near the start of the regular suite and
in SolokPDF CI. The corrected history test also moves near the start. Physical
keyboard, IME and OS hotkey checks remain F3; these posted-key checks do not
establish them.

Windows x64 Debug built with no warnings or errors. `keyboard-input-targets`
and `find-history-alt-down` each passed three consecutive runs on PDFium and
MuPDF. `ad-hoc-vim-keys` and `issue-6372` passed on both; `ad-hoc-count-prefix`,
`issue-6169`, `issue-5771` and `issue-4684` passed on PDFium. All GUI runs used
the hidden desktop. Desktop-input and control-ID lint, C++ formatting and
Prettier checks passed. Full suites and ASan were not run.

## Virtual sidebar acceptance (2026-11-09)

After receiving the F2 procedure, the owner reported all checks OK: Narrator,
NVDA, native thumb dragging, real-cursor smart-bar hover and monitor DPI
changes. E10 and F2 are complete by owner report. The tested build, Windows
version, reader versions and monitor scaling were unspecified. Before the
physical check, automated UIA/MSAA client tests covered names, navigation,
expansion, selection and scrolling. Light/Dark captures on the hidden desktop
covered Windows and overlay bars. [Manual procedure](testing.md#physical-tree-checks)

## D8: Hosted validation audit (2026-11-09)

Read the existing Actions logs; no new full suites were run.
[42522810078](https://github.com/elle-et-noire/solokpdf/actions/runs/42522810078)
tested `99ba47b52` on both engines. The later regular CI run
[42604035875](https://github.com/elle-et-noire/solokpdf/actions/runs/42604035875)
tested `3412a2174`: Debug and Release built, unit tests passed, and feature
tests passed 64/64. These runs predate E11–E13.

| D8 item                      | Evidence                                                                                                                                                                                                                                                          | Result                                                          |
| ---------------------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | --------------------------------------------------------------- |
| Startup timeout diagnostics  | `ad-hoc-startup-diagnostics` passed on both engines in 42522810078 (1.7 s each). It forces a timeout and checks the report, nonempty dump and stderr file. `issue-5978` and `issue-6140` also passed on both.                                                     | Hosted capture verified; the old timeout cause remains unknown. |
| Palette lookup without focus | `free-text-annotation-placement` and `command-palette-typing` passed on both engines in 42522810078, including the editor/palette distinction added by `9afaf6da9`.                                                                                               | Hosted regression checks verified.                              |
| Stable tab-view sampling     | `ad-hoc-b70-tab-view` passed in 41746574203 after `424a7316c`, and again in 42604035875 (4.5 s). The test checks both engines.                                                                                                                                    | Hosted check verified.                                          |
| Toolbar at 100% DPI          | Targeted runs [42624660455](https://github.com/elle-et-noire/solokpdf/actions/runs/42624660455) (PDFium) and [42624664986](https://github.com/elle-et-noire/solokpdf/actions/runs/42624664986) (MuPDF) passed on `3da0b8ee1`, both logging `frame=96 current=96`. | Hosted 100% DPI verified.                                       |

Added one DPI-state log to the existing toolbar test using `dpiRequest`.
The targeted hidden-desktop test passed on PDFium (2.3 s) and MuPDF (2.5 s),
both reporting `frame=120 current=120` (125%). This was a logging-only test
change; the app was not rebuilt. TypeScript formatting ran; unrelated
formatter changes were discarded.

Committed and pushed as `3da0b8ee1`. PDFium passed the single targeted test in
1.6 s and MuPDF in 1.2 s, both at 96 DPI (100%). All four D8 items are verified;
D8 is complete. These filtered runs do not resolve D9's full-suite failures.

The push CI [42624633444](https://github.com/elle-et-noire/solokpdf/actions/runs/42624633444)
also passed its Debug build, 104954 unit tests and 65/65 feature tests,
including `keyboard-input-targets`.

To repeat only the toolbar test:

```powershell
gh workflow run solokpdf-full-tests.yml --repo elle-et-noire/solokpdf --ref solokpdf-dev -f engine=pdfium -f tests=pdf-edit-toolbar-interaction
gh workflow run solokpdf-full-tests.yml --repo elle-et-noire/solokpdf --ref solokpdf-dev -f engine=mupdf -f tests=pdf-edit-toolbar-interaction
```

Record the source commit, result and actual DPI when repeating these checks.

## D9: Scheduled-suite failures (2026-11-09)

Run 42522810078 passed 574/584 tests on PDFium and 577/587 on MuPDF.
The 11 distinct failing tests below are separate from D8's passing checks.
These are recorded failures at `99ba47b52`, not confirmed failures at current HEAD.

| Engines     | Failing tests                                                                                                                                                                  |
| ----------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| Both        | `issue-6151`, `issue-6330`, `issue-1293`, `epub-first-page-image`, `css-invalid-color`, `epub-pre-wraps`, `selection-mupdf-colors`, `selection-purpy-contrast`, `toolbar-wrap` |
| PDFium only | `selection-document-colors`                                                                                                                                                    |
| MuPDF only  | `issue-6360`                                                                                                                                                                   |

Each test was triaged separately with repeated targeted runs; see
[local triage](#local-triage) and [hosted completion](#hosted-triage).
No full suite was rerun.

### Local triage

Validation base: `6c3df5580`, Debug quick build, Windows build 26300.9818,
120 DPI (125%), hidden desktop. App source and vendored MuPDF were unchanged.
Before changing the tests, each of the ten non-clipboard tests ran three times
per engine. Eight failed consistently; `selection-document-colors` and
`toolbar-wrap` passed all six isolated runs.

- `issue-6151`, `issue-6330`, `issue-1293`, `epub-first-page-image`,
  `css-invalid-color` and `epub-pre-wraps` assumed unthemed page colors. The
  tests now use `DocumentColorsFollowTheme = off`; the EPUB tests also set
  `CustomScreenDPI = 96` and retain their content-geometry assertions.
- `selection-mupdf-colors` still expected redrawn red text, and
  `selection-purpy-contrast` still expected the removed outline fallback and
  contrast adjustment. They now check the documented translucent overlay,
  including ActualText, Type 3, clipped and transparent text. The adjacent
  `ad-hoc-selection-mupdf` cases passed three times per outer engine setting;
  that helper always selects MuPDF. The Purpy test includes its own engine cases.
- `selection-document-colors` assumed white paper even in its smart-dark
  case. It now compares selected pixels with the original pixels and the
  configured alpha blend, within the selection bounds. This includes
  antialiased glyph edges instead of requiring solid-white glyph samples.
- `toolbar-wrap` now uses dedicated settings and logs actual frame width
  and DPI. The old hosted failure was not reproduced locally; its cause
  was identified by the hosted recheck below. A controlled settings-contamination probe made the
  original test fail three times; the isolated version passed all three.

The eight consistently failing tests passed three times per outer engine
setting after their changes. The final `selection-document-colors` and
`toolbar-wrap` versions also passed three times per engine. The ten affected suite entries moved directly
below `issue-5978` for the next release run. No full suite was run.

The MuPDF image menu opened and copied a process-local 4x4 `CF_BITMAP` in
three local probes. This does not verify Windows' `CF_DIB` synthesis or
clipboard contention; the original `issue-6360` needs hosted verification.
The owner's system clipboard was not used.

### Hosted triage

The initial `ee72b00a2` rechecks (42630775847 and 42630790144) were canceled
when replaced by runs on the pushed repairs, `b24b868b9`.

| Engine | Run                                                                               | Result                                                |
| ------ | --------------------------------------------------------------------------------- | ----------------------------------------------------- |
| PDFium | [42632361034](https://github.com/elle-et-noire/solokpdf/actions/runs/42632361034) | 30/33 passed; only `toolbar-wrap` failed, three times |
| MuPDF  | [42632366342](https://github.com/elle-et-noire/solokpdf/actions/runs/42632366342) | 30/33 passed; only `toolbar-wrap` failed, three times |

The other ten targets passed three times per engine, including `issue-6360`'s
system-clipboard and contention checks. Its earlier menu failure did not recur.

The toolbar log showed a 1024x720 work area at 96 DPI, but the 1400px-wide
launch produced a 540px client. `EnsureAreaVisibility` replaces an oversized
width with the default page-ratio width. The wide and narrow toolbars both
took two rows, invalidating the test's one-row baseline. The test now caps
its wide launch at the work-area width; its row and Edit PDF assertions stay
unchanged. That version passed three local runs per engine and moved directly
below `issue-5978`. A local 1024px work-area override also passed three times
per engine without changing the owner's display settings.

The `toolbar-wrap`-only rechecks on `4ad4c30ae` passed at 96 DPI:

| Engine | Run                                                                               | Result            |
| ------ | --------------------------------------------------------------------------------- | ----------------- |
| PDFium | [42634964249](https://github.com/elle-et-noire/solokpdf/actions/runs/42634964249) | 3/3 passed, 6.1 s |
| MuPDF  | [42634970093](https://github.com/elle-et-noire/solokpdf/actions/runs/42634970093) | 3/3 passed, 5.6 s |

Both logged client widths 1008/404px. The wide toolbar was 36px high and the
narrow one 72px; Edit PDF added 36px to each. All eleven original targets
have now passed three hosted runs per engine, across `b24b868b9` and
`4ad4c30ae`. D9 is complete. No full suite was rerun.

The regular push CI [42632289120](https://github.com/elle-et-noire/solokpdf/actions/runs/42632289120)
also passed its Debug and Release jobs on `b24b868b9`, 105055 unit tests and
65/65 feature tests.

## D10: Merged UI review (2026-11-09)

Debug app built from `6c3df5580`; Windows build 26300.9818, 120 DPI (125%).
Captured eight 1024x800 frames with `PrintWindow` on the hidden desktop:
Light/Dark × PDFium/MuPDF × layered/signed PDF. Inspected every capture.

- Page-info bars use the toolbar surface and readable theme text on both engines.
- Signature lists use the sidebar surface on both engines. The generated
  signer is deliberately untrusted; its warning and ellipsized list text are expected.
- MuPDF's Layers list follows the sidebar colors; PDFium keeps the Layers
  panel hidden as designed.

The control-state checks confirmed the page-info row and expected panel
visibility. D10 is complete for these merged UI areas. This was a Debug
capture review, not a new Release, physical-DPI or screen-reader acceptance.
Local captures, state and generated PDFs are under `.work/d10/`.

## D11: MuPDF patch verification (2026-11-09)

Downloaded the official `ArtifexSoftware/mupdf` tag `1.28.5` archive into
`.work/d11/`; SHA-256:
`eb902f036011f6e57979a1c6b00f724de8a8a724bb423f5bb54b6fa38999fdc0`.

The first pass applied 87/88 patches. `0053-pdf-sign-docmdp-certify.patch`
contained only the `/Lock /P` addition and assumed its own DocMDP block
already existed. The other 1409 vendored files matched. Restored the missing
DocMDP block to that patch from the existing vendored file; no vendored bytes changed.

Applied all 88 patches again to a fresh extraction with LF preserved and
compared all 1410 vendored files byte for byte: zero differences. D11 is
complete. The archive, application logs and comparison results are in
`.work/d11/`; the repeat procedure is in the
[patch ledger](../../ext/patches/README.md#verifying-them).

## Virtual-tree layout boundary (2026-11-10)

Committed as `caff25da5`, based on `07b099f65`. Moved font/DPI/padding updates, remeasurement,
item rectangles, hit testing and visible-row enumeration from `SidebarTree`
into `VirtTree`. The adapter keeps the sidebar's 4 DIP padding policy and
tooltip handling; geometry arithmetic and measurement/bar-update order remain
the same. Model, theme, direction and accessibility references remain outside
this step.

Debug quick builds passed before and after the change; the final build had
zero warnings and errors. The same five existing targeted tests passed on
both versions using the hidden-desktop runner:

- `ad-hoc-tree-prototype`
- `ad-hoc-virtual-toc`
- `ad-hoc-virtual-favorites`
- `ad-hoc-virtual-tree-focus`
- `ad-hoc-vim-keys --tree-only`

The hidden-desktop probe also passed before the baseline tests. Coverage
includes scrollbar modes, large scroll ranges, simulated DPI updates, RTL,
tooltips and keyboard navigation. Logs are in `.work/tree-refactor-*.log`.
No full suite, Release build or new physical-device acceptance was run.

## PDFium runtime boundary (2026-11-10)

Committed as `9c6ee8e74`, based on `caff25da5`. Moved the DLL API table, loading,
initialization, reference count and font-cache setup from `EnginePdfium.cpp`
to `PdfiumRuntime.{h,cpp}`. Module, user count and font-cache state are private
to the runtime. The engine still owns document operations and warm-up work;
the application-facing startup functions keep their existing declarations.

The shared `gPdfiumLock` still serializes all PDFium calls, including runtime
acquire/release. The DLL stays loaded at zero users; the next acquire
reinitializes the library and font cache. Warm-up still retains its reference.
All 133 DLL API entries match the original list, including order.

The Debug quick build passed with zero warnings and errors. Existing
`ad-hoc-pdfium` checks passed before and after the change on the hidden
desktop, both with normal warm-up and with `SOLOKPDF_WARMUP=0`. Coverage
includes multiple documents, close/reopen, password-protected files, missing-DLL
fallback and font-cache pixel equality when disabled, recorded and replayed.
Logs are in `.work/pdfium-runtime-*.log`. No full suite or Release build was run.

## Keyboard state boundary (2026-11-10)

Committed as `93668ab08`, based on `9c6ee8e74`. Replaced the window's public count/prefix
fields with `KeyInputState`, which owns digit accumulation, the leading-zero
rule, the 9999 limit, prefix assignment and consumption of both values.
Its state is private; readers receive a value copy. It has no window, settings
or notification dependencies. See the [state boundary](keyboard-investigation.md#状態管理の分離2026-11-10).

`VimKeys.cpp` keeps routing and shortcut precedence. Consumption and clearing
share `TakePendingKeys`, which resets state before removing the notification.
Focus, activation and tab-change hooks remain at their existing call sites.

The Debug quick build passed with zero warnings and errors. These existing
tests passed before and after the change on the hidden desktop:

- `ad-hoc-vim-keys`
- `ad-hoc-count-prefix`
- `keyboard-input-targets`
- `find-history-alt-down`
- `keyboard-ime` (no skip on either version)

The accepted post-change run started after build completion and verified the
executable hash stayed unchanged throughout. Logs are in
`.work/key-state-baseline-*.log` and `.work/key-state-final-*.log`.
No full suite or Release build was run. IME checks use API-driven composition;
physical-key checks were tracked as F3 and removed from active scope by the
owner on 2026-11-10, without being marked passed.

## E14: Virtual-tree encapsulation (2026-11-10)

Committed as `bef32a49c`, implemented and tested on top of `93668ab08`.
`VirtTree` now owns queries for
selection, expansion, first item and generation-tagged references, color and
direction updates, and accessible-name storage and notifications. `SidebarTree`
keeps the `TreeView` adapter, settings policy and tooltips. Model ownership is
unchanged.

State, row/measurement caches, host, bars and UIA/MSAA objects are private.
The lifetime guard is a private nested type. `SidebarTree` and `TestTree.cpp`
use operations and copied diagnostics; Debug-only hooks retain the existing
reentrancy and destruction probes. No mutable state getter or `friend` was added.
The prototype's DPI handler now uses the same font update API as the sidebar.
At implementation, local diff review was complete; no independent review was
recorded. The owner subsequently confirmed review completion under
[E15](#e15-refactor-review-2026-11-10).

Debug quick and Release builds passed with zero warnings and errors.
The following 15 configurations passed before and after the refactor on the
hidden desktop; each accepted set kept its executable hash unchanged:

- `ad-hoc-b69-hidden-desktop`
- `ad-hoc-tree-prototype`, also with `--uia` and `--uia --delete-in-scroll-event`
- `ad-hoc-virtual-toc`, `ad-hoc-virtual-favorites`
- `ad-hoc-favorites-stale-uia`, `ad-hoc-tree-reentrant`
- `toc-scrollbar-theme`, `toc-hover-colors`
- `ad-hoc-tree-uia`, also with `--favorites`
- `ad-hoc-tree-lifetime`
- `ad-hoc-virtual-tree-focus`, `ad-hoc-vim-keys --tree-only`

The existing lifetime test was then extended with `event-name`: a synchronous
WinEvent hook destroys the tree during an accessible-name change. The Debug
lifetime test passed. One additional prototype run during concurrent Release
linking exhausted its initial layout wait (client height 0, viewport 432).
After all builds finished, that same executable passed three standalone
prototype runs. No timeout or assertion was relaxed. The other four harness
configurations (reentrancy, extended lifetime, prototype `--uia` and prototype
`--uia --delete-in-scroll-event`) passed after builds finished, recorded
separately under `.work/e14-quiet-*`.

Four ASan configurations passed: `ad-hoc-tree-lifetime` (including `event-name`),
`ad-hoc-tree-reentrant`, `ad-hoc-favorites-stale-uia` and
`ad-hoc-tree-prototype --uia --delete-in-scroll-event`. The executable hash
stayed unchanged throughout that set.
The standard `bun cmd/build.ts -asan` command failed because its
`Debug|x64_asan` selection does not match the generated VS2026 project's
`Debug x64_asan|x64` configuration. The native build used:

```powershell
msbuild vs2026/SumatraPDF-static.vcxproj '/p:Configuration=Debug x64_asan;Platform=x64' /m
```

Logs and executable-hash manifests are in `.work/e14-*`; the native ASan build
logs are `.work/e14-asan-build-native.log` and `.work/e14-asan-extended-build.log`.
No full suite was run.

## E15: Refactor review (2026-11-10)

The owner confirmed that review of the four refactors (`caff25da5`,
`9c6ee8e74`, `93668ab08`, `bef32a49c`) was already complete. Removed E15
from planned work. This confirmation adds no build or test results.

## E16: ASan build path (2026-11-10)

Committed as `fc8b455e8`, implemented and locally tested on top of `bef32a49c`.
Regenerating PDFium-enabled VS2026 projects and
running `cmd/build.ts -asan` with `SUMATRA_SLN=vs2026/SumatraPDF.slnx`
reproduced E14's configuration failure. Added an existing `build-cli` test
check that asks MSBuild to validate the project configuration without compiling
the app; it failed on `Debug|x64_asan` before the fix.

Premake's slnx generator omitted the custom platform mapping. The generation
hook now maps each `x64_asan` solution configuration to its native project
configuration, for example `Debug|x64_asan` to `Debug x64_asan|x64`.
Generated files are not hand-edited. The SolokPDF wrapper accepts `-asan`,
delegates to `cmd/build.ts`, and stages `pdfium.dll` beside the static executable
and ASan runtime in `out/dbg64_asan/`. It does not create a portable ZIP.

The first lifetime run then exited before opening its window (exit 53): test
staging copied the executable without its ASan DLL. `prepareTestEnvironment`
now copies that DLL too. The PDFium test's missing-DLL probe also assumed a
dynamic MuPDF build; after observing its missing-file failure, changed the
probe to copy the available MuPDF/ASan dependencies while omitting PDFium.

Validation:

- `build-cli` passed, including Debug and Release ASan configuration checks.
  Moved it immediately after `issue-5978` for early coverage in the next suite.
- `bun cmd/solok-build.ts -asan` passed as a native incremental build with zero
  warnings and errors. The sandbox attempt hit MSBuild FileTracker access
  restrictions; the accepted build ran outside the sandbox.
- `ad-hoc-tree-lifetime` passed on the hidden desktop (14.7 s), including
  synchronous name-change destruction.
- `ad-hoc-pdfium` passed on the hidden desktop (31.1 s), including actual
  PDFium rendering, font-cache pixel equality and missing-DLL MuPDF fallback.
- The executable SHA-256 stayed unchanged across the GUI tests; staged PDFium
  matched the pinned DLL. Hash manifests are `.work/e16-binaries-{before,after}.txt`.

Commands and ASan options are in [testing.md](testing.md#asan-builds). Logs:
`.work/e16-build-before.log`, `.work/e16-test-{before,after}.log`,
`.work/e16-build-native.log`, `.work/e16-lifetime{,-after}.log` and
`.work/e16-pdfium{,-after}.log`. No clean rebuild, Release ASan executable,
full suite or hosted run was performed. The prebuilt PDFium DLL is not
ASan-instrumented. Subsequent regular CI is recorded under [D12](#d12-hosted-evidence-2026-11-10).

## D12: Hosted evidence (2026-11-10)

Inspected the existing [SolokPDF CI run 42659387417](https://github.com/elle-et-noire/solokpdf/actions/runs/42659387417)
through GitHub's run/job API and logs. The run tested `fc8b455e8ca33b5dc0d3e24afe52a14fe579c88d`
on `solokpdf-dev` and completed successfully at 2026-11-09 17:10:47 UTC
(2026-11-10 02:10:47 JST).

| Job                                                                                            | Verified steps                                      | Result        |
| ---------------------------------------------------------------------------------------------- | --------------------------------------------------- | ------------- |
| [Debug](https://github.com/elle-et-noire/solokpdf/actions/runs/42659387417/job/129306514034)   | Build debug, 105117 unit tests, 65/65 feature tests | All succeeded |
| [Release](https://github.com/elle-et-noire/solokpdf/actions/runs/42659387417/job/129306513536) | Build release, Upload portable ZIP                  | All succeeded |

The unit-test log reports `Passed all 105117 tests`; the feature-test log reports
`65/65 SolokPDF tests passed in 3m 1.6s`.

At this revision, regular CI did not run ASan or the standalone tree probes. E14/E16's local
checks retain their recorded scope; this run does not replace them or establish
a full-suite pass at this revision. No workflow was dispatched or test rerun
for this documentation update. D12 is complete with no failed or missing
required step; F1/F3 remain outside active scope.

## CI coverage expansion (2026-11-10)

Committed as `9083edafe`, based on `fb3dcc3fb`; D13 and E17 implement the owner's
selected next steps. Local checks below preceded the commit. Hosted validation
is tracked in [backlog.md](backlog.md).

D13 adds `ad-hoc-virtual-toc`, `ad-hoc-virtual-favorites`,
`ad-hoc-virtual-tree-focus` and `ad-hoc-tree-lifetime` at the start of the
regular SolokPDF CI set. `tests/run-solokpdf-trees.ts` supplies the shared list
and a standalone entry point for those four checks. The regular set grows
from 65 to 69 entries; the unrelated 65 were not rerun locally.

E17 adds `.github/workflows/solokpdf-asan.yml`, manually runnable and scheduled
weekly for Wednesday 02:23 JST. A fresh runner builds the static Debug ASan
executable; only the PDFium download is cached. The job runs the existing tree
lifetime test and `ad-hoc-pdfium --fallback-only`, preserving failure exit
codes and uploading logs. The fallback case is extracted from the existing
PDFium test, which continues to run it too. No rendering assertions or
cursor-dependent checks are skipped in the complete test.

Local validation:

- The four tree checks passed together on the hidden desktop with regular CI's
  `workArea` layout (31.2 s), using `out/dbg64/SumatraPDF.exe`.
- The focused missing-DLL fallback passed on Debug (0.9 s).
- The complete `ad-hoc-pdfium` test passed on Debug (21.6 s), including its
  existing font-cache pixel comparison and the extracted fallback case.
- `actionlint` 1.7.12 accepted the regular and new ASan workflows. Bun bundled
  the updated regular CI entry point and all 93 imported modules successfully.
- `bun cmd/build.ts -asan -clean` rebuilt `out/dbg64_asan` with zero warnings
  and errors (4m 38s), using the existing PDFium-enabled VS2026 solution.
  `bun cmd/solok-build.ts -asan` then regenerated projects, confirmed the build
  and staged PDFium plus the ASan runtime (5 s).
- On that clean ASan build, `ad-hoc-tree-lifetime` passed (17.0 s) and
  `ad-hoc-pdfium --fallback-only` passed (2.1 s), both on the hidden desktop.
  Executable and runtime DLL hashes stayed unchanged across both tests.

Logs are `.work/solokpdf-trees.log`, `.work/solokpdf-fallback-debug.log` and
`.work/solokpdf-pdfium-debug.log`; ASan logs are
`.work/solokpdf-asan-{clean-build,stage,lifetime,fallback}.log`, with hash
manifests in `.work/solokpdf-asan-binaries-{before,after}.txt`.
ASan commands and workflow details are in [testing.md](testing.md#asan-ci).
No full suite or hosted run was performed. The prebuilt PDFium DLL remains
uninstrumented.

### Hosted snapshot (2026-11-10)

At 2026-11-09 18:01 UTC (2026-11-10 03:01 JST), GitHub's run API reported
[regular CI 42669207693](https://github.com/elle-et-noire/solokpdf/actions/runs/42669207693)
in progress for `9083edafebc72a89ad3fbc24b3d813172ab5da50`. Debug and Release
were in their build steps; feature-test results were not yet available.
The ASan workflow's run list returned no runs. D13/E17 remain open.
The latest recorded successful regular CI remains [D12](#d12-hosted-evidence-2026-11-10).
This inspection dispatched no workflows or tests.

## E21: Color-stage policy (2026-11-10)

Committed as `8bf864e18`, implemented and tested on `9e1eaac3b`, which commits the design documentation and plan.
This is E21's first code change, not completion of E21 or the rendering review.

`GetPageColorPass` now selects `None`, `Renderer` or `Bitmap` from the engine
class, source and existing profile. `RenderViewPage` and `ColoredThumbnail`
use this shared decision. The page path classifies its engine once before
rendering. Removed the unused legacy-postprocess predicate and its stub.

| Input                                                    | Existing color stage retained     |
| -------------------------------------------------------- | --------------------------------- |
| PDFium/MuPDF page, smart profile                         | Renderer, before view adjustments |
| PDFium/MuPDF page, other profiles; fixed-layout engine   | Bitmap, after view adjustments    |
| Image collection or reflowable page                      | No bitmap recolor                 |
| Neutral cached thumbnail, except images/captured content | Bitmap, after view adjustments    |

Profile hashing, skip rectangles, RGB mapping, adjustment order, alpha,
annotation composition and cache invalidation are unchanged. The enum states
the intended stage; actual render-result state remains E19 work. Effective
color-input capture remained E21 work at this stage.

Validation:

- Debug quick builds passed before and after, with zero warnings/errors.
  `bun cmd/solok-build.ts -rel` also passed with zero warnings/errors for
  PdfFilter, PdfPreview, the tool and app, and staged the portable ZIP.
- The hidden-desktop probe passed before the baseline. Five configurations
  passed before and after: `ad-hoc-pdfium-theme` on PDFium and MuPDF,
  `ad-hoc-pdfium-thumb-theme` on PDFium, `issue-4788` on PDFium and
  `epub-theme-restyle` on MuPDF. The theme test includes its theme/mode-switch
  and annotation-editor checks.
- Compared 40 saved PNGs using decoded pixels: 35 were identical throughout.
  The other five were Home captures differing only in the random tip text
  at the bottom (Y=730–751 in a 940×762 canvas). Visual inspection and the
  difference bounds confirmed identical thumbnail/content pixels. F12 images
  and the neutral cached PNG were identical throughout.
- E153. The initial baseline thumbnail test captured an empty `f12-light` image.
  It then passed three standalone retries on the unchanged baseline; the
  third supplied the accepted baseline images. The changed version passed
  on its first run. Later targeted runs passed. If it recurs, record the
  thumbnail request, render completion and screenshot times to distinguish
  a missing render from an early capture.
- Executable and DLL hashes stayed fixed within each test batch. Debug exe
  SHA-256 changed from `7AF7366B975A08DC66954AC21DE4A0683E82DA6244FDEE11E3259D8B31652FE8`
  to `833FD3B6FD8C1EDBCCF8D43F8621357204E06F5D9908F86A9915B90F7F71483A`.

Logs and PNGs are in `.work/e21/{baseline,after}/`; the initial failed capture
is under `baseline/thumbnails-failure/`, with retries in `baseline/thumbnail-retry-*.log`.
Pixel differences are in `.work/e21/comparison.json`. Build logs are
`.work/e21-baseline-build.log`, `.work/e21-after-debug-build.log` and
`.work/e21-after-release-build.log`.
GUI checks used Debug; no Release GUI, ASan, ng, hosted or full-suite run was
performed for this change. No new tests were added.

## E21: Effective color inputs (2026-11-10)

Implemented and tested on `8bf864e18`, following the committed color-stage selection.
Commit subject: `Capture effective page colors`. E21 is complete within the validation scope below.
`CapturePageColors` now reads the effective mode once and collects foreground,
page background and link colors into `PageColorInput`. Theme-color resolution
uses that same mode and retains session inversion and the no-settings/no-theme
defaults. Preview precedence remains in the existing mode getter.

The engine-class overload of `BuildViewDarkModeProfile` accepts those values
instead of querying settings or theme accessors. Live rendering and cached
thumbnails capture their input before building the profile. The engine-pointer
overload retains its API and captures values before delegating.
Profile hashing, mode/image-preservation rules, RGB mapping and processing
order are unchanged. This does not make global theme reads atomic or tie
requests to a new generation scheme; that remains E22 work. Actual render
completion/color state remains E19 work; its existing branches are now mapped
in the plan.

Validation:

- The five passing configurations from the preceding step supplied the
  unchanged baseline. Added baseline runs of `theme-document-background` on
  PDFium and MuPDF, covering custom themes, off/smart/legacy, session inversion,
  Home colors and original paper colors.
- The Debug quick build passed with zero warnings/errors. All seven
  configurations then passed: `ad-hoc-pdfium-theme` on both engines,
  `ad-hoc-pdfium-thumb-theme`, `issue-4788`, `epub-theme-restyle`, and the two
  `theme-document-background` configurations.
- `bun cmd/solok-build.ts -rel` passed with zero warnings/errors for the
  app, tool and shell DLLs, and staged the portable ZIP.
- Decoded-pixel comparison covered 66 PNGs: 55 were identical throughout.
  The remaining eleven differed only in Home's random tip text, with every
  changed pixel at Y=730–751 in a 940×762 canvas. Page and thumbnail content,
  including F12 and neutral cached PNGs, was identical. The full comparison
  report retains the tip differences rather than suppressing them.
- No test failed in this step. The preceding baseline thumbnail instability
  remains unresolved; no test code was changed.
- Binaries stayed fixed during each test batch. Debug exe SHA-256 changed
  from `833FD3B6FD8C1EDBCCF8D43F8621357204E06F5D9908F86A9915B90F7F71483A`
  to `E45B71D258A735501E1351192738D2211AD431ADF7529B893EB90374CC0DC042`.

Logs, binary manifests and PNGs are in `.work/e21-input/{baseline,after}/`;
raw pixel differences are in `.work/e21-input/comparison.json`. Build logs are
`.work/e21-input-debug-build.log` and `.work/e21-input-release-build.log`.
No Release GUI, ASan, ng, hosted or full-suite run was performed. System
high contrast and settings-preview UI were not exercised; preview precedence
was checked in code. No new test was added.

## E19: Render results (2026-11-10)

Implemented on `647da5a12` (`Capture effective page colors`).
Commit subject: `Clarify render result contracts (E19)`.
E19 is complete within the validation scope below; E22 is next.
`PdfRenderRoute` remains a route decision. `PageDrawResult` separates completion,
MuPDF retry, cancellation and failure from PDFium's progressive-render status.
`DrawMupdf` owns retry execution; bitmap/render failures still do not trigger it.

PDFium and MuPDF publish `RenderPageColor` only with successful pixels.
`RenderViewPage` uses that state to avoid a second color pass and passes local
profile/output pointers through a copy of the render arguments. Profile inputs,
color calculations, adjustment order, render flags and tile coordinates are unchanged.
The prefilled BGRA destination is borrowed by both renderers. PDFium produces
straight alpha; MuPDF marks premultiplied output. The existing `Pixmap` fields
now control multiplication, replacing `fallbackDrawn`. Annotation source is
selected once per tile; failed annotation composition discards the tile.
Both PDF engines check cancellation before publishing their output.

The annotation change is separate from the result-type refactor: an injected
`EngineMupdfDrawAnnotations` failure exposed its ignored return value. The new
`theme-annotation-failure` test first failed because the body was returned as
successful pixels. After checking the return value, it passed three standalone
runs. Its test-only injection requires `-for-testing`; normal composition and
rendering before lazy-editor creation are also checked. The test is registered
below `issue-5978` in the fast suite.

Validation:

- Baseline and changed Debug quick builds passed with zero warnings/errors.
  The hidden-desktop probe and thirteen existing configurations passed before
  and after: `ad-hoc-pdfium-theme` on both engines, transparent fallback and
  fallback geometry with/without pattern strokes, normal/fallback tile tests,
  `theme-pdfium-fallback`, pattern render cancellation, redaction/undo,
  `issue-4788` and thumbnail themes. The composite fallback test includes
  masks, gradients, Type 3, state/dynamic widgets, cancellation, encrypted,
  repaired and large PDFs.
- Compared 138 PNGs as decoded pixels: 133 were identical. Five Home captures
  differed only in random Tip text at Y=730–751 in a 940×762 canvas. Difference
  bounds and a visual before/after check confirmed identical content and
  thumbnails, including F12 and neutral cached PNGs. Raw differences are retained.
- The changed Debug build also passed `epub-theme-restyle`, covering the shared
  MuPDF/View path for a non-PDF document. No new EPUB baseline was collected.
- Release built with zero warnings/errors and staged the portable ZIP.
  The ASan static build also passed with zero warnings/errors.
- Six ASan configurations passed on the hidden desktop: annotation failure,
  default/pattern render cancellation, transparent fallback with/without pattern
  strokes, and redaction/undo. Saved logs contain no sanitizer reports. Runtime
  options match [testing.md](testing.md#asan-builds); the prebuilt PDFium DLL is
  not instrumented. Executable/runtime hashes stayed fixed in the recorded batch.
- Executable/DLL hashes stayed fixed within each Debug batch. Debug exe SHA-256
  changed from `E81E4FFC337C95D0B517A04A61C64617E9A14ACFD1031E66047A96FC79351BC1`
  to `A8437D06849AA7A76368027D34DEE4A268F7070EBAD9EFE94CE52CD92DA65F9B`.

Logs, binary manifests and PNGs are in `.work/e19/{baseline,after,asan}/`;
the comparison is `.work/e19/comparison.json`. The expected annotation failure
is `.work/e19-annotation-before.log`; passing retries are
`.work/e19-annotation-after-{1,2,3}.log`. ASan's standalone annotation/cancel
logs use `.work/e19-asan-theme-*.log`; build logs use `.work/e19-*-build.log`.
The earlier baseline thumbnail instability remains unresolved; this change's
baseline and changed thumbnail runs both passed. PDFium allocation/progressive
render errors and temporary-document/form-load failures were reviewed in code,
not fault-injected. No Release GUI, ng, hosted, full-suite or performance run was performed.
Request generations and cache invalidation remain E22 work.

## E22: Cache contracts (2026-11-10)

Implemented on `94dbfb1b1` (`Clarify render result contracts (E19)`),
Commit subject: `Align render cache inputs and invalidation (E22)`.
Cache dependencies and lifetimes are listed in
[architecture.md](architecture.md#キャッシュと無効化).

`CaptureViewOptions` captures effective colors and grayscale on the UI thread.
`SetViewColors` publishes the same values and tile generation under the request
and cache locks. Dequeued requests retain those values plus file adjustments;
`RenderViewPage` requires an explicit snapshot. F12 and Merge PDF capture their
worker inputs before dispatch. Merge PDF retains its unadjusted thumbnails.

Three publication defects were tested separately from the input refactor:

- A late tile could pass the worker's generation check, then evict a newer tile
  inside `Add`. `RenderCache_UnitTestStale` failed before the insertion check.
  Insertion now checks cancellation/generation under both locks before eviction.
- An F12 result queued before Refresh could clear the refreshed page's stale
  marker and publish old pixels. `PageThumbnails_UnitTestStale` failed before the
  completion check. Cache/worker/task generations now reject that result on the
  UI thread. Existing thumbnails remain visible until replacement.
- A posted failure from an old theme could mark the current page as failed.
  Extending `RenderCache_UnitTestStale` reproduced this after the tile fix.
  `DisplayModel::RenderFinished` now rejects an old color generation on the UI
  thread; synthetic failures retain their current generation.

`RenderCache_UnitTestColors` also checks actual pixels from a request after
changing the active cache colors. The existing `theme-pdfium-cache` check now
covers grayscale, brightness/contrast, theme return and route-probe reuse.
Its extended version passed on the unchanged production baseline.

PDFium's page/color keys, conversion LRU/capacity and treatment of one oversized
entry are unchanged. Adjustment/zoom changes do not enter conversion keys.
Page routes, geometry, image rectangles and Home's neutral PNG remain retained
across theme changes. Home keeps its profile/adjustment hash and rebuilds the
colored copy after neutral-data replacement. Annotation/redaction/reload paths
retain their existing page invalidation, editor routing and engine lifetime.
MuPDF's conservative theme reset remains unchanged.

Validation:

- The final Debug build passed with zero warnings/errors; all 104610 unit
  assertions passed. All three publication cases failed before their respective
  fixes. The color-snapshot test checks rendered background pixels.
- Ten targeted Debug configurations passed on the hidden desktop:
  `theme-pdfium-cache`, `ad-hoc-pdfium-theme` on PDFium and MuPDF,
  `ad-hoc-pdfium-thumb-theme`, `issue-4788`, `issue-6070`,
  `epub-theme-restyle`, `ad-hoc-pdfium-redaction-undo`, and default/pattern
  `theme-render-cancel`. The first four configurations also passed before the
  production changes; the other checks use their existing assertions.
- Decoded-pixel comparison covered 39 PNGs: 34 were identical throughout.
  Five Home captures differed only in random Tip text at Y=730–751 in a
  940×762 canvas. Difference bounds and visual comparison confirmed unchanged
  document/thumbnail pixels, including F12 and the neutral cached PNG.
  Raw differences are retained in `.work/e22/comparison.json`.
- The ASan static build passed with zero warnings/errors. All 105102 unit
  assertions and four targeted configurations passed: cache reuse, thumbnail
  themes, redaction/undo, and pattern render cancellation. Saved logs contain
  no sanitizer reports. Runtime options follow [testing.md](testing.md#asan-builds);
  the prebuilt PDFium DLL is not instrumented.
- Executable/runtime hashes remained fixed within each final Debug and ASan
  batch. Debug exe SHA-256 changed from the production-baseline test build's
  `261F889BB86801BD43475E227CA2A88E9063AAA31961C522B1CA9A9ECD35C7A7`
  to `21634D993C3C7FD3D6D7FCFD5EEAA7630B7D5F744908CDAD1E10FEAB73C97F90`.
  The baseline build includes the initial regression test, before its fix.

Logs, binary manifests and PNGs are under `.work/e22/`; the expected failures
are `unit-red.log`, `thumb-unit-red.log` and `notification-unit-red.log`.
One intermediate local Release build passed before the owner's policy changed.
The later rebuild was stopped when Release was restricted to GitHub Actions.
Release now runs only in GitHub Actions; no final Release or hosted result is
claimed for this change.
No full suite, ng build, Release GUI, performance benchmark or hosted run was
performed. Ng callers were adapted to the shared cache API only. The earlier
baseline thumbnail timing instability remains unresolved; this change's
baseline, final Debug and ASan thumbnail runs passed.

## E18: Read contracts (2026-11-10)

Implemented on `47c0889e4` as `Clarify read and editor contracts (E18)`.
The [API contracts](architecture.md#読み取り-api-の契約) distinguish capability,
permissions, editor load state, partial text and best-effort element lists.
`EngineCreate` keeps its existing explicit-operation dispatch. Non-PDF defaults
still delegate to blocking extraction; the new result enum is limited to form UI reads.

`PageReadResult` separates ready, pending and existing-editor delegation for
form hover/highlights. Paint uses TryLock and `EditorLoad::IfLoaded`, including
the unknown inherited-signature case. MuPDF's Try text extraction checks
`docLock` after `pagesLock` and `renderLock`. An editor-load failure retains
PDFium's available text with `partial=true`; search cannot store it as complete.
Editor creation still fails once per engine, without repeated load attempts.

Extended `ad-hoc-pdfium-try-reads` before each fix and observed three failures:

- An inherited signature's highlight query changed a fresh clone from
  `before=0` to `after=1` (editor loaded).
- With the editor's document lock held for 1500 ms, Try text returned success
  after 1510 ms instead of declining.
- Moving a file-backed PDF before editor creation returned `chars=11 partial=0`
  for text missing the form value. The test uses a 33 MiB header to keep PDFium
  file-backed and needs no injected engine failure.

The test also checks that hover prefetch keeps the editor unloaded and that
blocking cached text replaces the partial result with `FIELDVALUE` included.
It now runs first in the SolokPDF CI list. The new Debug probes use existing
engine APIs, including releasing the isolated signature clone after its query.

The final Debug build (`bun cmd/solok-build.ts -quick`) passed with zero
warnings/errors. Build and reproduction logs are under `.work/e18-*.log`.
Targeted validation uses the hidden desktop, `-for-testing` and `--no-build`.

All nine targeted tests passed on the final executable:
`ad-hoc-pdfium-try-reads` (three consecutive runs), `ad-hoc-pdfium-hover`,
`ad-hoc-pdfium-form-hover`, `ad-hoc-pdfium-text`, `ad-hoc-pdfium-form-highlight`,
`ad-hoc-pdfium-forms`, `ad-hoc-pdfium-links`, `ad-hoc-pdfium-permissions` and
`epub-theme-restyle`. Logs are `.work/e18-complete-*.log`.
The executable SHA-256 stayed
`581f08648188c9272d83298aa23291a65cccca56af9606ff5e1632a606aa3247`
before and after these runs.

No rendering algorithm changed. There was no before/after pixel comparison;
the existing form tests compare highlight rectangles and hover cursors between
engines and check edited view/print ink counts. No full suite, local Release,
ASan or ng build was run. Ownership and engine reference counting were retained;
E20 remains the document-lifetime and lock-order review. The earlier thumbnail
test instability and hosted D13/E17 follow-ups remain open.

## E20: Document lifetime (2026-11-10)

Baseline: `fcaec8179` (`Clarify read and editor contracts (E18)`).
Implemented as `Preserve document source lifetimes (E20)`.
Ownership, transitions and checked lock paths are
in [architecture.md](architecture.md#所有権と同期).

The new `ad-hoc-pdfium-source-lifetime` test first failed on the baseline:
renaming small and 33 MiB PDFs prevented cloning and lazy-editor creation;
replacing the path made clones, editor text and ordinary Save As use the
replacement PDF. After fixing those paths, an added print-preference check
still failed for large inputs: rename/delete returned no preferences, and
replacement returned `copies=7` instead of the open document's `copies=3`.
Both failures were observed before their fixes.
The final source-copy review also reproduced Save As failure when a large PDF
was copied onto its own renamed file (`.work/e20-self-copy-before.log`).
Opening the destination previously truncated the retained source before reading
it. Save As now compares file identities before truncating, treating the same
file object (including hard links) as a successful no-op.

The implementation now uses retained bytes or the original file object for
lazy editing, cloning, OpenAction/layout, auxiliary links and print preferences.
Large clones and editors reopen that file object with independent positions;
they keep streaming and permit rename/delete. The editor's stream owns its
handle; memory input is copied, so an editor can outlive its PDFium owner.
Normal-file paths are set before editor initialization, preserving attachment
destinations and document-script context. Memory-origin documents retain their
separate save policy. Ordinary Save As uses the engine's original input;
`EngineMupdfSaveUpdated` still saves edits and the UI reloads afterward.

The source-lifetime test covers small/33 MiB × rename/replace/delete, with
automatic reload disabled. Each case checks retained print preferences,
printed text/ink, complete form text and byte-identical original-data copying.
`clone-editor-page` takes an editor reference, releases its temporary PDFium
owner, then renders and reads it. Six repeated pairs of clone/clone-editor
operations per case check output stability and handle growth (tolerance: four).
The copy check overwrites a larger destination and also saves onto the renamed
source and a hard link, verifying that neither source is truncated.
The test is first in `run-solokpdf-ci.ts`; no full suite was run locally.

Renaming or deleting now permits editor creation, so E18's old failure fixture
no longer fails to open. `ad-hoc-pdfium-try-reads` now injects editor creation
failure with `SOLOKPDF_TEST_EDITOR_FAILURE`, gated by `gForTesting`; its partial
text and retry assertions remain. This replaces the filesystem failure trigger,
not the expected incomplete-result contract.

The audit retained these paths:

- The render probe borrows the owner, resets cancellation pointers after use,
  and is dropped before its input. Theme documents close under `themeLock`
  before their cached suffix can be replaced. No ownership change was needed.
- Redaction/Undo keeps journal-derived routing and text invalidation; redacted
  clones AddRef the editor. Original-data copying remains separate from edits.
- Blocking editor delegation and annotation compositing occur after PDFium
  locks are released. TOC checks release PDFium before requesting the editor.
  Password UI runs outside `gPdfiumLock`; form callbacks do not enter UI/editor
  code. No reverse acquisition was found in the checked paths.
- Final release still closes PDFium/probe/input/runtime and returns the editor
  reference under the existing global lock. The checked editor paths do not
  acquire that lock; no teardown lock inversion was identified.
- DisplayModel retirement/cancellation waits for outstanding renders before
  releasing its engine. F12/Home workers retain engine references; detached
  thumbnail caches outlive queued results until worker completion. Their
  reference and UI-task ordering did not require changes.

Debug and ASan builds passed with zero warnings/errors. Commands were
`bun cmd/solok-build.ts -quick` and `bun cmd/solok-build.ts -asan`.
All app tests used the hidden desktop, `--no-build`, and the documented ASan
options when applicable. Final build logs: `.work/e20-debug-build.log` and
`.work/e20-asan-build.log`; test logs: `.work/e20-{debug,asan}-<test>.log`.

All 15 targeted Debug tests passed: `ad-hoc-pdfium-source-lifetime`,
`ad-hoc-pdfium-try-reads`, `ad-hoc-pdfium-saveas`,
`ad-hoc-pdfium-redaction-undo`, `ad-hoc-pdfium-memory`,
`ad-hoc-pdfium-annots`, `ad-hoc-pdfium-forms`,
`ad-hoc-pdfium-document-js`, `ad-hoc-pdfium-form-js`,
`ad-hoc-pdfium-links`, `ad-hoc-pdfium-print-prefs`,
`ad-hoc-pdfium-catalog-layout`, `ad-hoc-pdfium-permissions`,
`sidebar-thumbnails-close` and `theme-render-cancel`.
Debug SHA-256 stayed
`8F374D65EB2D53852129A6A09A833E89DA546A42478CCC5B707B53D2C32BC009`.

All six targeted ASan tests passed: `ad-hoc-pdfium-source-lifetime`,
`ad-hoc-pdfium-try-reads`, `ad-hoc-pdfium-annots`,
`ad-hoc-pdfium-redaction-undo`, `sidebar-thumbnails-close` and
`theme-render-cancel`. ASan SHA-256 stayed
`6E7BE18B324347F52566B5449A74E00947F3F59FA04290F0291E70DF1C72C204`.

No rendering algorithm changed. The source test compares printed text and ink
counts before/after filesystem changes, not complete pixel buffers. The
redaction test's view counts matched the baseline (PDFium 3387 → 15348;
MuPDF 3578 → 15348). Large-file in-place writes remain mutable and require
reload. Files near 4 GiB, filesystem changes during password UI and all thread
interleavings were not tested. The prebuilt PDFium DLL is not ASan-instrumented.
Non-PDF defaults remain unchanged; the three source-query helpers are only
called by the Win32 PDFium engine (verified by source search). No ng build,
local Release or full-suite run was performed. Earlier thumbnail instability
and hosted D13/E17 follow-ups remain open.

## Hosted D13/E17 validation (2026-11-10)

D13's first [regular CI 42669207693](https://github.com/elle-et-noire/solokpdf/actions/runs/42669207693)
completed successfully at `9083edafebc72a89ad3fbc24b3d813172ab5da50`, superseding
the earlier in-progress snapshot. Debug build, unit tests, feature tests,
Release build and ZIP upload all passed.

The latest [regular CI 42755793358](https://github.com/elle-et-noire/solokpdf/actions/runs/42755793358)
tested `7d107cea80115a1bf144d2c394c8df6afb6dcb35`. The same steps passed;
the Debug log reports 105115 unit tests and 70/70 feature tests (3m 35.6s).
D13's four added tests passed: `ad-hoc-virtual-toc` (6.0s),
`ad-hoc-virtual-favorites` (5.1s), `ad-hoc-virtual-tree-focus` (1.6s) and
`ad-hoc-tree-lifetime` (13.8s). E20's `ad-hoc-pdfium-source-lifetime` also
passed (19.7s). Release was built, not feature-tested. D13 is complete.
The downloaded Debug log is `.work/e17-regular-ci-debug.log`.

E17's first [manual ASan run 42760461179](https://github.com/elle-et-noire/solokpdf/actions/runs/42760461179)
was dispatched with `gh workflow run solokpdf-asan.yml --repo elle-et-noire/solokpdf --ref solokpdf-dev`
and tested the same `7d107cea8` revision. It failed:

- The fresh ASan build passed with zero warnings/errors (3m 56s), using MSVC
  `14.51.36231`.
- Tree lifetime failed before opening its first tree: the app exited with
  code 57 after 305.6ms.
- PDFium fallback also exited with code 57 before connecting to its control
  pipe; the test reported failure after its two-minute connection wait.
- Failure output uploaded successfully as `solokpdf-asan-output`
  (artifact `13736849626`).

The artifact contains the fallback executable and ASan runtime. `dumpbin`
found 160 ASan/sanitizer imports in the executable; the staged DLL lacks 41
of those exports, including `__asan_wrap_static_crt_realloc`. The runtime is
1,193,496 bytes, SHA-256
`3AA742521E8CBD23252F0545AA51D5A15624A3E4430FBE2F81567AFAEB3FC59B`.
The locally validated MSVC runtime (1,881,912 bytes, file version
`19.51.36256.0`) provides all 160 required exports. This establishes a runtime
mismatch before the tested application behavior could run.

`cmd/build.ts`'s `findAsanDll` takes the first recursive match under the VS
installation, independently of the toolset used to build. Select the matching
MSVC runtime before retrying E17. No build-script change or retry was made
during this run; E17 remains open. The weekly schedule is configured on the
default branch; its scheduled execution has not been observed.

Logs are `.work/e17-asan-{build-step,tree-step,job}.log`, downloaded failure
files are in `.work/e17-asan-output/`, and symbol comparisons are
`.work/e17-{exe-imports,dll-exports,local-dll-exports}.txt`.

### Runtime-selection correction

Implemented as `Match ASan runtime to the MSVC toolset`.
Both `cmd/build.ts` and `cmd/run-unit-tests.ts`
now use `cmd/helper/asan-runtime.ts`. It reads the installed default toolset
selected by `detectVisualStudio2026` and resolves its `bin/Hostx64/x64` runtime.
Missing version metadata or runtime fails instead of selecting another MSVC
version, architecture or LLVM runtime. Both scripts print the runtime path.

The existing `build-cli` test now models older/default/newer MSVC installations,
an ARM64 runtime and LLVM. Before the fix, it failed by selecting `14.44.35207`
instead of the default `14.51.36231`. Afterward it passed, including refusing
other runtimes when the selected DLL or version file is missing. Its suite
entry moved directly below `issue-5978`. The complete `build-cli` test passed
three consecutive standalone runs, and Bun bundled the updated unit-test
runner successfully. No full suite was run.

`bun cmd/solok-build.ts -asan` passed with zero warnings/errors and selected
`D:\vs2026\VC\Tools\MSVC\14.51.36231\bin\Hostx64\x64\clang_rt.asan_dynamic-x86_64.dll`.
Both affected tests passed three consecutive hidden-desktop runs with the
documented ASan options and `--no-build`: tree lifetime (32.0s, 16.0s, 15.1s)
and PDFium `--fallback-only` (1.2s, 1.1s, 1.3s).

Executable SHA-256 remained
`6E7BE18B324347F52566B5449A74E00947F3F59FA04290F0291E70DF1C72C204`;
runtime SHA-256 remained
`7F901A239979C49B36A3B18ECD1843F551F94B5879585BDED41A650C5B71F35F`.
Logs are `.work/e17-runtime-{before,after,format,build}.log` and
`.work/e17-runtime-{ad-hoc-tree-lifetime,ad-hoc-pdfium}-{1,2,3}.log`.
Repeated build-script checks are `.work/e17-runtime-build-cli-{1,2,3}.log`.
These local checks ran no Release build or hosted tests; the retry below
validates the published correction.

### Hosted retry

[ASan run 42762543479](https://github.com/elle-et-noire/solokpdf/actions/runs/42762543479)
tested `00fa812cda145beff5cc70860b7d11e01c06b4a9` and completed successfully
at 2026-11-10 05:38:43 UTC (14:38:43 JST).

- The fresh ASan build passed with zero warnings/errors (7m 18s).
- The runtime log selects MSVC `14.51.36231`'s
  `bin/Hostx64/x64/clang_rt.asan_dynamic-x86_64.dll`.
- Tree lifetime passed (15.3s).
- PDFium missing-DLL fallback, search and error reporting passed (1.4s).
- Failure-artifact upload was skipped because the run succeeded.

Logs are `.work/e17-retry-build.log` and `.work/e17-retry-job.log`.
E17 is complete within this manual hosted-validation scope. Its weekly
schedule remains configured on the default branch; no scheduled execution
has been observed. The prebuilt PDFium DLL remains uninstrumented.

## E23–E25 structure and code review (2026-11-10)

Reviewed `7c67b529f` using the [review criteria](architecture.md#レビューの評価観点).
There are no `src/`, `cmd/` or `tests/` differences from its `32d95cef7` baseline.
The [results](archive/full-review-results.md) map six operation paths to functions and
tests, record initial observations against all eight criteria, and separate
defects from provisional design judgments and unverified failure paths.
This was an approximately 30-minute initial inspection. E23 is complete;
E24 remains in progress and E25 is not final. Product code is unchanged.

- R1/E26: external updates replace unsaved edits and Undo history; reproduced
  twice per engine with the file watcher enabled.
- R2/E27: closing after moving the source skips the save prompt; reproduced
  on both engines, with an unchanged-path control that shows the prompt.
- R3/E28: a corrupt signature image leaves a new field and Undo step while
  reporting no unsaved changes; reproduced through the UI on both engines.
- R4/E29: form values and pixels change, but cached text and search retain the
  old value; reproduced on both engines.
- R5/E30: the network CBX cache reuses same-path/same-size stale content.
  Code finding; SMB replacement has not been tested.
- R6/E31: asynchronous controller deletion drops a successful thread HANDLE.
  Code finding; handle growth and ASan validation remain open.

Debug quick build passed outside the sandbox with zero warnings/errors.
The first sandboxed attempt failed in MSBuild FileTracker with access denied.
All GUI runs used the hidden-desktop runner, `-for-testing` and isolated
appdata. Twelve targeted path tests plus the desktop probe passed without
skips. The [evidence](data/full-review-2026-11-10.json) contains their names,
logs, binary hashes, reproducer sources and observations. Reproducer exit 0
means observation completed, not that the observed behavior was correct.

The signature probe needed control-creation polling and asynchronous mouse
messages to get past its expected error modal; only its own processes were
terminated. These harness corrections are recorded separately from app results.
No Release, ASan, full suite, physical acceptance or distribution checks ran.
E32/E33 retain worker-timeout and failed-text-read checks; E26–E31 are fixes,
not changes made by this review. D3 and the existing exclusions remain intact.

## E24 continuation and interrupted review (2026-11-10)

Reviewed `0046373df`; product sources remain identical to the plan baseline.
The [continued findings](archive/full-review-results.md#e24-継続点検2026-11-100046373df)
and [evidence](data/full-review-followup-2026-11-10.json) record:

- E33/R7: after an injected PDFium page-load failure, direct extraction
  recovered to nine characters but cached extraction stayed empty.
- E32: Debug shutdown logged worker join timeouts and exited 0 with a
  suspended worker. This confirms missing stop-before-delete enforcement,
  not a reproduced resumed-worker UAF. Active-render stalls instead wait
  earlier in controller cleanup.
- E34: synchronous reload and clean Save As lack the target revalidation
  used by edited-file saving and asynchronous loading. A password/close
  probe lost its control pipe; exit and ASan diagnostics were not retained,
  so the runtime defect remains unconfirmed.
- Non-PDF Clone/save source differences and input/edit failure boundaries
  were inspected; missing validation remains listed in the results.

The current ASan Debug build passed with zero warnings/errors. Existing
`ctx-menu-reload` passed in 4.0 seconds without skips on the hidden desktop.
The desktop-isolation probe also passed. The ASan suspended-worker probe
left timeout logs but lost its result JSON/stderr when the next probe failed;
it is not counted as passing lifetime validation. No Release/full suite ran.

E24 and E25 remain incomplete; fixes and commits have not started.

## E24 contract review continuation (2026-11-10)

Reviewed `a272e9137`; product sources are unchanged from the plan baseline.
The Debug exe/DLL and Debug ASan exe hashes match the previous record.
The hidden-desktop isolation probe passed before the new GUI checks.

- R8/E35: choice-field validation rejection returns success and marks the
  document dirty without changing the value or creating Undo history.
  Reproduced twice per engine; text-field rejection is the clean control.
- Seven local non-PDF cases recorded Clone/text/save differences after
  source rename or replacement. Image Clone can read the current path;
  copied pixels alone do not establish an original-input snapshot.
- R9/E34: DDE opens another tab while clean Save As is modal; accepting
  the original dialog writes the other document. Debug and Debug ASan
  both reproduced it and exited 0 with empty stderr.
- The reload probe missed the custom password window by expecting
  `#32770`. Its cleanup Quit reentered the modal loop and produced an
  ASan lifetime diagnostic, exit 1. Result JSON and stderr were retained;
  the intended DDE step was never reached. This is not a passing test.

Sources, observations and hashes are in the
[contract evidence](data/full-review-contracts-2026-11-10.json).

The initial form probe preloaded PDFium's editor with JavaScript disabled;
the probe was corrected before repeating the checks. The first non-PDF
probe waited at its expected save-error modal. It was rerun alone with
modal dismissal and a 45-second runner limit. Its earlier form results
remained saved. These are harness issues, not product crashes.

## E24 review completion (2026-11-10)

Reviewed `a272e9137` plus documentation changes. `src/`, `cmd/`, `tests/`
and `ext/` remain identical to baseline `32d95cef7`.
E24 covered six operation paths and eight
[evaluation criteria](architecture.md#レビューの評価観点).

The [completion record](archive/full-review-results.md#e24-完了確認)
resolves the remaining investigation:

- E32: choose an owner-side stop result before shared cleanup. Workers
  must clear active requests on exit; failed stop retains dependencies
  for process exit. Extending join time or retaining only the cache does
  not meet that contract. Implementation and lifetime checks remain open.
- R10/E36: committed annotation/form values can lose dirty/repaint
  notification when a later appearance update fails. Acceptance, actual
  changes and update errors need separate results at the shared boundary.
- R11/E37: redaction reports any successful page as overall success.
  Keep successful-page work but expose partial failure and reconcile
  failed-page annotations; journal abandon alone does not sync loaded
  pages. Both new findings are code findings, not runtime reproductions.

Existing Debug x64 tests passed in eight configurations, no skips:
desktop isolation, forms, form-js, redaction-undo, render-cancel, plus
redact-only one-step on each engine and render-cancel's pattern variant.
The last variant asserts cancellation occurred; the default only asserts
render start and graceful exit. Redaction/one-step forcibly end their
test processes and do not establish graceful-shutdown correctness.

[Evidence](data/e24-completion-2026-11-10.json) records commands, inputs,
environment, times, logs, binary/source hashes, inspected functions and
unexecuted regression conditions. No rebuild, new ASan run, Release,
full suite, failure-injection/reentry probe or product change was made.
The earlier ASan evidence remains separate. No commit was made.

## E25 review synthesis (2026-11-10)

Committed E24's investigation and evidence as `44250b78c`
(`Record E24 review completion`), then drafted E25's fix order and boundaries.
The assistant prematurely declared E25 and the whole review complete.
The owner challenged that claim; it was withdrawn for recheck.

The [recheck](archive/full-review-results.md#e25-再点検) established priority
rationale, dependencies, change boundaries and the unverified fix conditions.
Product fixes and new regression tests remain unimplemented.

The recheck found gaps in the first synthesis:

- E26 must preserve active form input and pending reload state, not only
  engine dirty state. E27 must distinguish querying dirty from safely
  reading a retained or mmap source while saving.
- E34 must own the path before entering the factory and validate targets
  on failure as well as success. E32's application shutdown gate must
  account for pending UI deletes and dangerous threads before cleanup.
- E37 moves from P2 to P1: a partial redaction can report completion
  while text remains. This is a code finding, not a new runtime repro.
- E30 needs versioned, completely published copies so open Clones keep
  their old input. Adding write time alone does not define publication.
- E36 cannot infer document changes from acceptance or Undo position;
  nested operations and rejected JS with side effects need a decision.
  E28's rollback must address pending signatures and loaded pages,
  not just journalled PDF objects. Detailed design belongs to E36 and E28.

Parsed the four existing evidence JSON files and recalculated all 56
distinct recorded path/log + SHA-256 pairs: all matched, none missing.
Read the existing test assertions and skip conditions; their ordinary
success paths do not establish the unexecuted failure conditions.
No app test, build, new ASan run, Release or full suite was run.

The assistant then incorrectly made E28/E36 implementation details a
condition for E25 completion. Corrected that scope: E25 is complete for
priorities, minimum change directions, dependencies, decisions and
remaining work. Detailed design, implementation and regression tests
remain in E26–E37. Next product work is E26, then E27.

## E26 automatic reload (2026-11-10)

Completed E26 on `b0a43d187` plus these changes. Automatic reload now checks
unsaved edits and this window's active form input before canceling an editor
or replacing the controller. Deferred updates remain on the tab across
selection changes. Reload/close teardown leaves another window's editor alone.

Reload Document commits input and asks Save/Discard/Cancel. Cancel and failed
saves retain the edits; the prompt is rearmed after the dialog. The caller
rechecks the tab, window and controller. Explicit Discard Changes and the
intentional post-save reload keep their direct paths.

Added `tests/auto-reload-unsaved.ts`. Before product edits, all six initial
cases failed: dirty edits/Undo, active text and active choice, in both engines.
The final ten cases passed in Debug (31.7 s) and ASan (64.6 s) on the hidden
desktop. They cover pending updates after tab selection, Undo/Redo, manual
Reload with active input, Cancel/Discard, read-only save failure and retry,
post-save reload, and another window reloading during text/choice input.

Targeted existing tests passed: `ad-hoc-pdfium-forms`,
`ad-hoc-pdfium-form-js`, `reload-debounce`, `annot-text-popup-reload`.
An initial parallel attempt collided in the shared test scratch directory;
the reported passes are from the sequential rerun. Debug and ASan builds
passed. Ng's Windows Debug build also passed for the shared API change;
its Reload behavior was not changed. The test is registered in the slow suite
(watcher waits) and SolokPDF CI. The desktop-input lint passed.
Logs and hashes are in [the evidence record](data/e26-2026-11-10.json).

E26 is complete for the Windows SolokPDF path. This does not close E27's
missing-source save contract, E34's synchronous factory/dialog lifetime work,
or E28/E36's missing dirty notifications. No Release build, full suite or
ng GUI test was run.

## E27 missing source (2026-11-10)

Completed E27 on `396ddd0b2` plus these changes. Closing a dirty document
now asks about unsaved edits before checking its source path. Retained memory
and owned PDFium read handles allow Save to new PDF after rename/delete.
A missing mmap source offers Cancel and explicit Discard, with instructions
to restore the source. Dialog failure cancels closing.

The shared save boundary rejects missing mmap input before reading PDF data
and rejects an in-place save to a missing path. Save cancellation and failure
rearm the prompt. Existing dialog engine references and target checks remain.
Ng's dirty query also retains the prompt; it shares the save guard.

Added `tests/missing-source-unsaved.ts` to the slow and SolokPDF CI sets.
Before the fix, nine of eleven cases closed without asking; two PDFium
memory-attachment controls already passed. The final eleven cases passed
three consecutive Debug runs. They cover both engines, small files, memory
attachments, PDFium handles, rename/delete, Cancel, SaveNew cancellation,
failed save/retry, saved values after reopening, and graceful close.
A junction makes MuPDF's mmap path unavailable without disconnecting a drive:
direct saves fail, restoring the path enables saving, and Discard closes.
The first post-fix run exposed a test wait that could select a hidden dialog;
the test now selects visible dialogs before answering.

The eleven cases also passed Debug ASan (64.9 s). Existing tests passed:
`auto-reload-unsaved`, `ad-hoc-pdfium-source-lifetime`,
`ad-hoc-pdfium-saveas`, `ad-hoc-pdfium-memory`. Save As reports Windows denied
two large MuPDF rename/delete operations; the new junction case covers that
missing-path condition. Debug, ASan and ng Windows Debug builds passed, as
did the desktop-input lint. All app tests used hidden desktops outside the sandbox.

Build/test commands, results and hashes are in
[the evidence record](data/e27-2026-11-10.json).
E27 is complete for Windows SolokPDF. E34's broader dialog/factory lifetime
work and E28/E36's missing dirty notifications remain open. No Release build,
full suite, ng GUI test or physical drive-disconnection test was run.

## E28 signature rollback (2026-11-10)

Completed E28 on `e1b821eef` plus these changes. Signature preparation validates
inputs before editing and commits creation, field options and signing as one
Undo step. Failure removes only the new pending signer, abandons the PDF
changes and synchronizes loaded widgets while retaining existing wrappers.
An absent or busy journal prevents preparation. Save Cancel/failure after
successful preparation still retains the dirty signature.

MuPDF patch `solok-0021` preserves Redo until commit, balances operation-start
allocation failures, fixes pending-signer removal and propagates widget-creation
errors. All 89 patches reproduce all 1,410 vendored files byte for byte.

`tests/sign-rollback.ts` covers both engines, new/existing fields, prior edits,
Redo, pending/saved signatures, malformed field trees and failed saves.
The initial failing regression left one field and three Undo steps with dirty
still false. A rendering probe also caught lost local appearances after
abandon; rollback now requests their regeneration.

All 22 scenarios (202 failed attempts, 20 retries/saves) passed Debug (30.1 s)
and ASan (41.6 s), including rendering and every saved signature's digest.
Existing `ad-hoc-pdfium-signing`, `sign-certify`, `ad-hoc-sign-document`,
`annot-undo-redo` and `annot-undo-one-step` passed. All app tests used hidden
desktops outside the sandbox. No Release build, full suite or ng GUI test
was run. Detailed results and binary hashes are in
[the evidence record](data/e28-2026-11-10.json).

## E29 form text cache (2026-11-10)

Completed E29 on `575777b9b` plus these changes. Form setter attempts invalidate
all acquired pages, including rejected-input JavaScript side effects. PDFium
tracks its editor's text generation and reads edited form text there, including
fields empty in the source. In-flight extractions cannot install an older
generation; borrowed text and coordinates retain their engine lifetime.

Search continuation and skipped pages reset after edits. UI scans, counts,
snippets, highlights and selections refresh with the text generation. Undo/Redo
invalidates both engines. Conservative invalidation avoids depending on E36's
pending change-detection contract; dirty/error reporting remains E35/E36 work.

The initial regression failed on both engines: cached text on the edited and
calculated pages remained `OLDWORD`, and searching `NEWWORD` returned zero.
`form-text-cache` now checks ten cases across both engines: in-place text entry,
choice, checkbox, empty fields and rejected validation with cross-page JS.
It warms display/editor caches, repeats the same query, continues through
matches, selects glyphs and checks Undo/Redo. In-place entry also checks the
floating results count changes between zero and two.

Debug and ASan passed. Existing `ad-hoc-pdfium-forms`,
`ad-hoc-pdfium-form-js` and `ad-hoc-pdfium-redaction-undo` passed Debug.
All app tests used hidden desktops outside the sandbox. No Release build,
full suite or ng GUI test was run. Binary hashes and results are in
[the evidence record](data/e29-2026-11-10.json).

## E30 network comic cache (2026-11-10)

Completed E30 on `a3a15cb8d` plus these changes. Network CBX copies now use
path, size and write time, read without the network attribute cache. A new key
namespace excludes legacy copies. Each version retains its own path for open
engines and Clones.

Copying uses a private file in the cache directory. Source size/write time and
copy size are rechecked before publishing by rename. Concurrent publication
keeps the winner; failures remove only the private copy and fall back to the
source. Same-size changes with unchanged write time remain outside the guarantee.

The regression failed before the fix: replacing a RAR with same-size white
pages still returned `ink=256` from the old image instead of `ink=0`.
`cbr-network-unrar` now checks same-process reload, cache reuse, retained old
Clones, a CBZ above 32 MiB, missing metadata, unpublished copies, source updates
during copying, racing publication and failed-publication fallback. The race
checks use a Debug-only copy barrier; Release CI retains the other checks.
The test is registered in the regular and SolokPDF CI sets.

Debug and ASan each passed three consecutive runs. Debug unit tests passed
(105,220 checks). The Windows ng Debug `test_engines` target compiled;
no ng GUI test, Release build or full suite was run. Tests used the reachable
local administrative UNC share and hidden desktops outside the sandbox.
Hashes, commands and results are in [the evidence record](data/e30-2026-11-10.json).

## E31 controller-delete handles (2026-11-10)

Completed E31 on `c27fcd623` plus these changes. `DeleteControllerAsync`
retains the thread handle and closes it after creation. Rendering still finishes
before UI-thread destruction; failed thread creation still deletes synchronously.
E32's shutdown contract remains separate.

Before the fix, both engines gained 24 HANDLEs over 24 closes during rendering.
The completed-render controls gained two. `controller-delete-handles` uses a
Debug-only barrier to verify the asynchronous path, waits for each deletion,
compares process handle counts and destroys a frame while its delete is pending.
The first fixed run reported +5 on MuPDF and +0 on PDFium; the original allowance
of four failed. The final test uses six warm-ups and an allowance of eight
process-wide handles, below the reproduced one-handle-per-close growth.

Debug and ASan each passed three consecutive runs on both engines, including
frame destruction and graceful shutdown. Every final group had zero handle growth.
Both builds had zero warnings/errors;
control-ID lint passed. Tests ran on hidden desktops outside the sandbox.
Thread-creation failure was reviewed but not injected. No Release build, ng GUI
check or full suite was run. Commands, executable hashes and counts are in
[the evidence record](data/e31-2026-11-10.json).

## E32 worker shutdown (2026-11-10)

Completed E32 on `3fa812406` plus these changes. `RenderCache::Stop` closes
admission, drops queued work, aborts published requests and waits for all
workers within one five-second budget, including request/semaphore lock
contention. Failed stops retain thread handles for retry or process exit.
Workers clear published requests before their stack disappears.

Win32 stops the cache before waiting for controller deletes or freeing shared
resources. Dangerous threads still drain UI completions; a ten-second timeout
now forces fast exit. Pending controller deletion has a five-second wait and
drains UI tasks before shared cleanup. Timeout paths retain dependencies;
normal tab-close waits and Release fast exit remain. Ng stops the shared cache
before synchronous model destruction and exits without cleanup on failure.

Before the fix, the new regression held a published MuPDF request and shutdown
still had not returned after twelve seconds. The final test covers both
engines with idle exit, stop-triggered release, an unresponsive renderer,
dangerous-thread completion on the UI thread and dangerous-thread timeout.
It checks cleanup decisions and graceful exit, including pending deletes.
Debug and ASan each passed twice. Request-lock/semaphore-lock contention,
retained HANDLEs and stop retry also passed in Debug/ASan unit tests.

`controller-delete-handles`, `font-cache-shutdown` and `theme-render-cancel`
passed in both builds. All controller-close handle samples had zero growth.
Debug/ASan builds had zero warnings/errors; control-ID lint passed. The Windows
ng Debug app and unit target compiled. Ng unit tests reported only the two
`AppSettings_ut.cpp` serialization failures at lines 42 and 50; the clean
baseline reproduced both in three runs. Those failures remain outside E32.
No Release build, full app suite, ng GUI or non-Windows run was performed.
These checks do not guarantee bounded execution of every shutdown callback.
Commands, hashes and results are in [the evidence record](data/e32-2026-11-10.json).

## E33 text extraction failure (2026-11-10)

PDFium and MuPDF report failed page text extraction separately from successful
empty pages. The shared cache does not store failures; later reads retry.
Existing partial text and cache invalidation semantics remain unchanged.

The Debug unit test failed before the fix and passed afterward. It covers
failure and recovery, cached empty pages, partial replacement and nonblocking
failure. `ad-hoc-pdfium-try-reads` and `form-text-cache` check existing PDFium
and MuPDF text and search behavior. Failure injection into the PDF engines was
not repeated; the failure/recovery regression uses a simulated engine.

## E34 dialog targets (2026-11-10)

Save As and synchronous reload validate the original window, tab, controller
and engine after message-pumping operations. Reload retains its path and engine;
an orphaned controller is discarded. Tab selection rechecks its target after
reload, and the password loop forwards `WM_QUIT`.

The new regression reproduced wrong Save As and reload targets before the fix.
Debug and ASan cover both PDF engines, including target switching, closure,
replacement and exit during the password dialog. ASan also exposed a stale
window in tab selection; the exit test exposed a swallowed quit message. Both
were fixed. `ctx-menu-reload` passed in ASan; `auto-reload-unsaved` and
`missing-source-unsaved` passed in Debug. No Release or full suite was run.

## E35 choice validation (2026-11-10)

Choice setters now return MuPDF's validation result. Text invalidation remains
conservative; dirty tracking for JavaScript side effects remains E36.
The new `form-text-cache` case failed before the fix with unchanged value,
success and dirty state. Debug passed on both engines for rejection, acceptance,
JavaScript-disabled acceptance and saved values. Existing cache, search and
Undo/Redo cases also passed. `ad-hoc-pdfium-forms` passed on both engines,
including accepted choice rendering and saving.

## E36 committed edit notification (2026-11-11)

Form results distinguish acceptance, committed changes and refresh errors.
Nested journal entries detect validation and calculation side effects; an
unknown change without a journal is treated as modified. Changed form edits
invalidate all loaded editor pages and both engines' text caches. Markup edits
also invalidate their text page; PDFium reads changed text from the editor. Failed
appearance updates retain committed edits and report a warning.

In Debug, `form-text-cache` passed on both engines with injected refresh
failure for text, choice, checkbox, radio and free-text markup, including Undo,
Redo and saved values. Text and search were checked after failure; radio drawing
was checked by pixel changes. Rejected JavaScript side effects covered clean and already
modified documents, calculation during refresh and missing journal. The
regressions failed before their fixes. `annot-undo-one-step` and
`ad-hoc-pdfium-form-js` passed; ng Debug built. No Release or full suite ran.

## E37 redaction failures (2026-11-11)

Page operations remain undoable as one gesture. A page is committed only after
its remaining annotations are enumerated; a failure rolls that page back and
rebuilds its loaded page and wrappers. Failed page numbers are reported in a
persistent warning, and successful pages stay edited. Applying requires a
journal. Failed annotation reloads leave wrappers unavailable and retry on the
next page access while preserving text reads.

Debug tests on both engines covered partial and total failure, page loading,
failure after annotation deletion, live and reload enumeration failures,
missing journal, journal start failure, retry, Undo/Redo, user-created marks,
overlapping FreeText and saved text and marks. The notification, journal and
post-deletion/list/reload failure regressions were observed before their fixes.
Existing redaction, rendering and one-step Undo tests passed on both engines.
The two new tests also passed on both engines in
ASan; the PDFium DLL is not instrumented. The post-deletion fault abandons a
nested operation after `pdf_redact_page` returns; it does not inject inside
MuPDF. Ng Debug built and its multi-page redaction Undo test passed; ng failure
injection was not run. Failure of journal abandonment itself was not injected.
No Release or full suite ran.

## Completed backlog

Current work scope is in [backlog.md](backlog.md).

Completed rows from [backlog.md](backlog.md), with dated results. Sources: an audit of every
MuPDF-only gate outside the engines (`kindEngineMupdf` comparisons and
`AsEngineMupdf` helpers), the known limitations, the upstream full suite
and targeted regressions.

### A. Startup and page geometry

| ID  | Item                                                                 | Status                                                                                  |
| --- | -------------------------------------------------------------------- | --------------------------------------------------------------------------------------- |
| A1  | PDFium vs MuPDF startup measurements on GitHub Actions               | done                                                                                    |
| A2  | Page geometry detection inside object streams and files above 32 MiB | done — Bound PDF page geometry scan (A2b); large and encrypted PDFs use PDFium geometry |

### B. PDFium feature gaps

| ID  | Item                                                                                                                                                                         | Where                                                                                            | Status                                                                                            |
| --- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------ | ------------------------------------------------------------------------------------------------- |
| B13 | Hovering a page loads the hidden MuPDF editor for every PDF (Canvas `OnMouseMove` -> `GetAnnotationAtPos`), costing open time and memory and locking files of 32 MiB or more | `Canvas.cpp`, `EngineMupdfGetAnnotationAtPos`                                                    | done — Avoid MuPDF editor on plain PDF hover                                                      |
| B1  | SyncTeX forward and inverse search                                                                                                                                           | `SumatraPDF.cpp` (pdfSync setup), `SearchAndDDECommon.cpp` `OnInverseSearch`, forward-search DDE | done — Enable SyncTeX on PDFium tabs                                                              |
| B2  | PDF `/ViewerPreferences` print defaults (#534)                                                                                                                               | `Print.cpp` `GetPdfViewerPrintPrefs`                                                             | done — Honor PDF print defaults in PDFium (fixes #534)                                            |
| B3  | Document Properties creation/modification date formatting                                                                                                                    | `DocumentPropertiesCommon.cpp` `isPdfDate`                                                       | done — Format PDFium document dates                                                               |
| B4  | `FixedPageUI.WindowBgCol` page-surround color                                                                                                                                | `Canvas.cpp` `isPdf`                                                                             | done — Apply fixed-page background to PDFium tabs                                                 |
| B5  | Engineering-drawing enhance (`CmdToggleEngineeringDrawingEnhance`): implement for PDFium or hide it                                                                          | `EngineMupdfToggleCadEnhance`                                                                    | done — Hide CAD enhance on PDFium tabs; B21 matches                                               |
| B6  | Theme change drops cached dark-mode analysis for PDFium tabs                                                                                                                 | `EngineMupdfInvalidateDarkMode`                                                                  | done — Verify PDFium theme transitions (no change needed)                                         |
| B8  | "Fit content" zoom                                                                                                                                                           | `EnginePdfium`                                                                                   | done — Fit PDFium content bounds (fixes #6241)                                                    |
| B9  | Copy/Save image under the cursor (`GetImageForPageElement`, `GetImageDataForPageElement`)                                                                                    | `EnginePdfium`                                                                                   | done — B18 restores image actions                                                                 |
| B10 | Page boxes query (`GetPdfPageBoxes`)                                                                                                                                         | `EnginePdfium`                                                                                   | done — Report PDFium page boxes (fixes #814)                                                      |
| B11 | Non-blocking `TryGetElements` / `TryExtractPageText` (UI thread waits otherwise)                                                                                             | `EnginePdfium`                                                                                   | done — Skip busy PDFium pages in non-blocking reads (B11)                                         |
| B12 | Test comparing every command's visibility/enabled state between engines on the same PDF                                                                                      | `TestCommandVisibility`                                                                          | done — Compare command visibility across engines (B12)                                            |
| B7  | Triage upstream full-suite failures                                                                                                                                          | full-suite run                                                                                   | done — Triage complete paired full-suite logs (B7); 462 reached per engine, 122 distinct failures |

B71 follow-up: Wait for tab scrolling to settle. Hosted 41741590075 reported page 1 Y=720.938 to 708.563 after a switch. At 125% DPI, a 1280x900 window and 200% zoom, a local boundary probe moved from Y=715.35 to 630.45 without switching tabs after the 150 ms sample. The test now waits for stability before comparison; hosted verification remains pending.
B71 follow-up: Allow more time for control startup. On November 1, MuPDF issue-5978 and issue-6140 took 3.5 s and 8.3 s; on November 3 their control connections timed out after 10 s. The logs do not distinguish slow startup from process exit.
B71 follow-up: Locate the palette edit without focus.
B71 follow-up: Wait for issue-6355 browser readiness.
B71 follow-up: Restore test keyboard focus (B71).
B71 follow-up: Wait for Markdown clipboard readiness (B71).
B71 follow-up: Guard test window activation (B71).
B71 follow-up: Prevent test dialog activation (B71).
B71 follow-up: Prevent settings focus activation (B71).
B71 follow-up: Trace and prevent settings activation (B71).
B71 follow-up: Compare tab views after a normal switch (B71).

#### B7 follow-ups

| ID  | Item                                                                                                                                                                                                                                                                                           | Evidence                                | Status                                                                                                                                                                      |
| --- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | --------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| B14 | PDFium text extraction                                                                                                                                                                                                                                                                         | B7 text group                           | done — Measure PDFium text fallback (B14)                                                                                                                                   |
| B15 | PDFium search                                                                                                                                                                                                                                                                                  | B7 search group                         | done — Join PDFium hyphenated search text (fixes #1189)                                                                                                                     |
| B16 | PDFium links                                                                                                                                                                                                                                                                                   | B7 links group                          | done — Link wrapped URLs in PDFium (fixes #2239)                                                                                                                            |
| B17 | PDFium annotations                                                                                                                                                                                                                                                                             | B7 annotations group                    | done — Keep redaction undo on PDFium tabs (B17); cursor tests need unlocked sessions                                                                                        |
| B18 | PDFium images                                                                                                                                                                                                                                                                                  | B7 images group                         | done — Enable PDFium image actions (fixes #6214)                                                                                                                            |
| B19 | PDFium fit content                                                                                                                                                                                                                                                                             | B7 layout group                         | done — Fit PDFium content bounds (fixes #6241)                                                                                                                              |
| B20 | PDFium page boxes                                                                                                                                                                                                                                                                              | B7 page boxes group                     | done — Report PDFium page boxes (fixes #814)                                                                                                                                |
| B22 | PDFium bookmark colors                                                                                                                                                                                                                                                                         | B7 rendering group                      | done — Honor PDFium bookmark styles (fixes #3560)                                                                                                                           |
| B23 | PDFium scroll responsiveness                                                                                                                                                                                                                                                                   | B7 responsiveness group                 | done — Skip PDFium hover queries while a render holds its lock (fixes #6362)                                                                                                |
| B24 | PDFium XMP properties                                                                                                                                                                                                                                                                          | B7 XMP group                            | done — Fill PDFium XMP properties from lazy editor                                                                                                                          |
| B25 | Restore lazy session tab                                                                                                                                                                                                                                                                       | B7 R: lazy tab no-doc                   | done — Reach the lazy tab in its save test (B25)                                                                                                                            |
| B26 | PDFium comment authors                                                                                                                                                                                                                                                                         | B7 R: issue-5329                        | done — Verify PDFium comment authors                                                                                                                                        |
| B28 | PDFium TOC selection                                                                                                                                                                                                                                                                           | B7 P: toc-selection-visible             | done — Select PDFium bookmarks under the hidden tree root                                                                                                                   |
| B29 | PDFium trim margins                                                                                                                                                                                                                                                                            | B7 P: issue-trim-margins                | done — Keep narrow text bounds when trimming                                                                                                                                |
| B30 | Shared UI command hangs                                                                                                                                                                                                                                                                        | B7 R: issue-5979, issue-6017            | done — Avoid modal AI install dialog in tests                                                                                                                               |
| B31 | Control output assertions                                                                                                                                                                                                                                                                      | Run 3: issue-5944, issue-906            | done — Accept current `screen` and `rect` fields                                                                                                                            |
| B32 | CI annotation cursor                                                                                                                                                                                                                                                                           | Run 3: annotation CI                    | done — Park cursor before checking lazy editor                                                                                                                              |
| B33 | Trim restore assertion                                                                                                                                                                                                                                                                         | Run 3: trim restore                     | done — Compare page aspect on every platform                                                                                                                                |
| B34 | Condensed header spacing                                                                                                                                                                                                                                                                       | Run 3: issue-5871                       | done — Keep PDFium condensed word spaces (fixes #5871)                                                                                                                      |
| B35 | External PDF viewers                                                                                                                                                                                                                                                                           | Run 3: issue-6184                       | done — Open PDFium tabs in known PDF viewers (fixes #6184)                                                                                                                  |
| B36 | Hosted window geometry                                                                                                                                                                                                                                                                         | Run 3: window tests                     | done — Size test windows within the work area                                                                                                                               |
| B37 | Cursor and RTL capture tests (full-suite run 3)                                                                                                                                                                                                                                                | Run 3: toolbar, issue-6113              | done — Fix review findings for B37                                                                                                                                          |
| B38 | PDF catalog layout                                                                                                                                                                                                                                                                             | Run 3: issue-2022                       | done — Honor PDF catalog layout (fixes #2022)                                                                                                                               |
| B39 | MuPDF shape placement                                                                                                                                                                                                                                                                          | Run 3: shape placement                  | done — Passes on hosted CI run 41349548951                                                                                                                                  |
| B40 | HTML next-file navigation                                                                                                                                                                                                                                                                      | Run 3: issue-5918                       | done — Wait out WebView2 cold start in issue-5918 test (B40)                                                                                                                |
| B41 | Palette tab deletion                                                                                                                                                                                                                                                                           | Run 4: PDFium only                      | done — Stabilize palette tab frame count (B41)                                                                                                                              |
| B42 | Home scrollbar assertion                                                                                                                                                                                                                                                                       | Run 4: issue-6367                       | done — Fix home scrollbar test (B42)                                                                                                                                        |
| B43 | Tab scroll assertion                                                                                                                                                                                                                                                                           | Run 4: issue-6405                       | done — Allow tab scroll rounding (B43)                                                                                                                                      |
| B44 | Gate the per-open catalog query (OpenAction, PageLayout, Direction) behind the existing geometry byte scan so PDFs without those keys skip it (~1 ms, 20 ms when encrypted)                                                                                                                    | `EnginePdfium`                          | done — Skip catalog query without catalog keys (B44)                                                                                                                        |
| B45 | Read-aloud restyle chapter                                                                                                                                                                                                                                                                     | Run 5: PDFium only                      | done — Record read-aloud restyle flake (B45)                                                                                                                                |
| B46 | AcroForm PDFs load the hidden MuPDF editor on first paint: `HighlightFormFields` reads empty fields via MuPDF; use PDFium's form API                                                                                                                                                           | B12: form fixture                       | done — Read form highlights with PDFium (B46)                                                                                                                               |
| B47 | Hovering an AcroForm page loads the hidden MuPDF editor: the widget cursor hit test, page elements and text extraction go through MuPDF; use PDFium                                                                                                                                            | B46: form fixture                       | done — Read form hover with PDFium (B47)                                                                                                                                    |
| B48 | PDFium image elements ignore clip paths: double-click and Ctrl+C cover a cropped photo's whole image (upstream #6441)                                                                                                                                                                          | D5: issue-6441                          | done — Clip PDFium image rects to clip paths (B48)                                                                                                                          |
| B49 | Hover's text prefetch loads the hidden MuPDF editor on a form page whose filled field draws text (CI: cursor over the page); keep PDFium text until a full read                                                                                                                                | B47: form fixture                       | done — Prefetch hover text without the editor (B49)                                                                                                                         |
| B50 | Full suite still fails on by-design PDFium gaps (`issue-5937`, `issue-6361`, `issue-3731`) and hosted-desktop cursor/capture tests (`toolbar-hover-dropdown`, `issue-6113`); skip them in `run-github-ci.ts` so a red weekly run means a regression                                            | B7 runs 6-7                             | done — Skip known full-suite failures in CI (B50)                                                                                                                           |
| B51 | B11 follow-up (review 2026-10-31): PDFium `TryGetElements`/`TryExtractPageText` still block or load the editor: editor-loaded form text, `useMupdfElements`/attachment pages, probe-then-relock race; search falls through to a blocking read and extracts form pages twice                    | review                                  | done — Keep PDFium Try reads off the editor (B51)                                                                                                                           |
| B52 | Printing a PDFium tab after Apply Redactions but before Save prints the unredacted file (print clones from disk); print the editor's redacted content                                                                                                                                          | review                                  | done — Print unsaved redactions (B52)                                                                                                                                       |
| B53 | B17 follow-ups (review): `EngineMupdfPageRedacted` takes the editor `docLock` and walks the journal on every render/hover once a page was redacted; step `-1` entries never clear; text invalidation races an in-flight extraction; recolor skip rects and `hideAnnotations` on redacted pages | review                                  | done — Track redacted pages without the editor lock (B53)                                                                                                                   |
| B57 | Ctrl+T opens a new Home tab like "+"                                                                                                                                                                                                                                                           | UI                                      | done — Bind Ctrl+T to a new Home tab (B57)                                                                                                                                  |
| B56 | `NoHomeTab` on by default: the first Home tab is replaced like "+"                                                                                                                                                                                                                             | UI                                      | done — Replace the first Home when opening a file (B56)                                                                                                                     |
| B54 | Theme-colored, spaced selection outlines (Home list, F12 thumbnails)                                                                                                                                                                                                                           | UI                                      | done — Match Home and F12 selection outlines (B54)                                                                                                                          |
| B55 | Theme-colored thumbnails (F12 and Home)                                                                                                                                                                                                                                                        | UI                                      | done — Color F12 and Home thumbnails with themes (B55); Fix review findings for B55                                                                                         |
| B58 | Tests that assume a wide window (issue-6464 tab widths, issue-6270)                                                                                                                                                                                                                            | tests                                   | done — Make tests independent of window size (B58)                                                                                                                          |
| B59 | Tests drive a test-only cursor position instead of the real cursor                                                                                                                                                                                                                             | tests                                   | done — Drive tests with a test cursor position (B59)                                                                                                                        |
| B60 | Test fixes: DPI clicks, TOC prefix, 6355 check                                                                                                                                                                                                                                                 | tests                                   | done — Fix DPI clicks and stale test inputs (B60)                                                                                                                           |
| B61 | PDFium: push-button links in keyboard following                                                                                                                                                                                                                                                | issue-1914                              | done — Read PDFium push-button links without editor (B61)                                                                                                                   |
| B63 | CI failures since B59                                                                                                                                                                                                                                                                          | tests                                   | done — Fix CI failures since B59 (B63); Fix review findings for B63                                                                                                         |
| B64 | Docs cleanup after B54–B63                                                                                                                                                                                                                                                                     | docs                                    | done — Update docs for test and UI changes (B64)                                                                                                                            |
| B65 | Full-suite regressions after B54–B64                                                                                                                                                                                                                                                           | app, tests                              | done — Save view on window close (fixes #4788)                                                                                                                              |
| B66 | Drive issue-6269 and attachment tab drag-out without the real pointer; limit explicit foreground activation to CI or opt-in                                                                                                                                                                    | tests                                   | done — Drive pointer-dependent tests by messages (B66); Fix review findings for B66                                                                                         |
| B67 | Keep test Copy, Cut and Paste off the system clipboard                                                                                                                                                                                                                                         | app, tests                              | done — Keep tests off the system clipboard (B67)                                                                                                                            |
| B68 | Open test windows behind other windows without activation; lint desktop input calls                                                                                                                                                                                                            | app, tests                              | done — Open test windows behind, unactivated (B68); Fix review findings for B68                                                                                             |
| B69 | Run local tests on a separate, invisible Windows desktop                                                                                                                                                                                                                                       | tests                                   | done — Run local tests on a hidden desktop (B69)                                                                                                                            |
| B70 | One settings screen, opened with Ctrl+,                                                                                                                                                                                                                                                        | UI, tests                               | done — Merge Settings into Advanced Settings (B70)                                                                                                                          |
| B71 | CI regressions after B65–B69                                                                                                                                                                                                                                                                   | hosted tests                            | done — Wait for tab scrolling to settle (B71)                                                                                                                               |
| B72 | Corpus PDFium/MuPDF pixel comparison in off, smart and legacy; route further PDFium gaps to MuPDF per page                                                                                                                                                                                     | 711 page pairs (5 corpus, 48 test PDFs) | done, route reverted: Revert "Route color-space reset paint to MuPDF (B72)" (cost on every page for a defect only synthetic fixtures showed); differences in limitations.md |
| B74 | Read Columns: center columns on the page area beside an overlay scrollbar                                                                                                                                                                                                                      | `ColumnViewX`, `FitColumnToWindow`      | done — Center Read Columns beside overlay scrollbar (B74)                                                                                                                   |
| B75 | `issue-6221`: check Mirror with overlay scrollbars against the page rect                                                                                                                                                                                                                       | `issue-6221`                            | done — Check Mirror against the page rect (B75)                                                                                                                             |
| B76 | Theme colors skipped stencil-mask rules (06RJ eq. 19 fraction bar): both renderers kept their paint, PDFium also spared them as photos. One shared image rule (`IsPdfPicture`)                                                                                                                 | `ad-hoc-theme-stencil-mask`             | done — Theme stencil image masks like paths (B76)                                                                                                                           |

### C. Coexistence with SumatraPDF

| ID  | Item                                                                                                                                                                                             | Status                                |
| --- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ | ------------------------------------- |
| C1  | Own window class and other names that clash with an installed SumatraPDF (its installer closes `SUMATRA_PDF_FRAME` windows; `-reuse-instance`/`-dde` forward search finds the first such window) | done — Isolate SolokPDF process names |

### D. CI

| ID  | Item                                                                             | Status                                                                                                                                                                                           |
| --- | -------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| D1  | Release job in parallel with debug                                               | done — Run CI release build in parallel (D1)                                                                                                                                                     |
| D2  | Compiler caching with sccache                                                    | Closed. The gain was uncertain with PCH and `/MP` builds. CI took about 20 min.                                                                                                                  |
| D3  | Shard the full suite across runners                                              | Closed on 2026-11-20. Per-test timeouts cut off hangs and the full hosted suite takes about 25 min per engine. [Measured runs](#d15-hosted-verification-at-c1f07fea0-2026-11-20)                 |
| D4  | Weekly scheduled full suite once it passes                                       | done — Schedule weekly full tests (D4)                                                                                                                                                           |
| D5  | Weekly upstream merge assessment; merge when worthwhile, then run the full suite | done — Merge upstream f45967f87 (D5)                                                                                                                                                             |
| D6  | Merge upstream/master at 254c2ae7c into solokpdf-dev                             | done — Merge upstream/master 254c2ae7c (D6)                                                                                                                                                      |
| D7  | Merge upstream/master at 8b716234f into solokpdf-dev                             | done — Merge upstream/master 8b716234f (D7)                                                                                                                                                      |
| D8  | Record outstanding hosted CI checks                                              | done — Record hosted DPI validation results (D8); all four follow-ups verified; [results](#d8-hosted-validation-audit-2026-11-09)                                                                |
| D9  | Triage the latest scheduled full-test failures                                   | done — Stabilize SolokPDF validation checks (`b24b868b9`); Fit toolbar test to the CI work area (`4ad4c30ae`); all eleven targets passed three hosted runs per engine; [results](#hosted-triage) |
| D10 | Check the merged UI in Light and Dark                                            | done — Debug captures reviewed on both engines; [scope and results](#d10-merged-ui-review-2026-11-09)                                                                                            |
| D11 | Verify the MuPDF patch ledger byte for byte                                      | done — restored the complete signing patch; 88 patches reproduce all 1410 vendored files; [results](#d11-mupdf-patch-verification-2026-11-09)                                                    |
| D12 | Record hosted validation for the published revision                              | done — regular CI at `fc8b455e8` passed Debug/Release builds, unit and feature tests; [evidence and limits](#d12-hosted-evidence-2026-11-10)                                                     |
| D13 | Add the four existing virtual-tree checks to regular SolokPDF CI                 | done — `9083edafe`; first and latest regular CI passed; [results](#hosted-d13e17-validation-2026-11-10)                                                                                          |
| D14 | Merge upstream/master at b1a8e2257 into solokpdf-dev                             | done — Merge upstream/master b1a8e2257 (D14) and its (D14) follow-ups; [results](upstream-merges.md#merge-result-2026-11-15)                                                                     |

### E. Quality

E9 kept the shared selection palette. On 2026-11-06 the selected row in
Solarized Dark measured 3.49:1 contrast, with 4.75:1 for ordinary theme text.
E114 closed when the owner froze ng on 2026-11-17. The E111 catch macros
were outside SolokPDF's Linux/Wasm verification scope.

| ID   | Item                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                            | Status                                                                                                                                                                                                                                  |
| ---- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| E1   | Close the remaining startup gap shown by A1                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                     | done, no change needed: CI pairs put PDFium +2.3/+2.6 ms (normal open) and -1.3/-41.6 ms (direct launch) vs MuPDF on Attention/BERT                                                                                                     |
| E2   | Open/close/render leak stress                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                   | tool added (`--minutes=N`); 2-minute run passed, hours-long run not done                                                                                                                                                                |
| E5   | Tests write `SumatraPDF-settings.txt`, but SolokPDF reads `SolokPDF-settings.txt` (`SETTINGS_FILE`): their settings are silently ignored and they run on defaults. Found 2026-11-01 when `Scrollbars` defaulted to `overlay` (`issue-5850`, `issue-6062` fixed); 30+ `issue-*` tests remain                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                     | done — Write test settings to SETTINGS_FILE (E5): 114 tests; the ad-hoc pdfium / pdfium-session sentinels and ng mac-highlight keep SumatraPDF                                                                                          |
| E6   | ASan run of the render-route probe (pattern strokes, Type 3 alpha, color resets)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                | done — Add nested Type 3 and widget route fixtures (E6): `pdfium-type3-alpha`, `pdfium-pattern-strokes` and `pdfium-color-reset` pass on the debug ASan build, including canceled probes, nested Type 3, forms, annotations and widgets |
| E7   | Theme tests: check dialog colors with `captureWindowDCToPng`; PrintWindow may paint dialogs in the OS theme                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                     | done — Read theme dialog colors from the window DC (E7): crops the client area; 4/4 runs passed                                                                                                                                         |
| E8   | Chapter field colors and states in built-in and custom themes                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                   | done — Check chapter box theme states (E8): no defect; `issue-6095.epub` (`issue-6007.epub` has one chapter)                                                                                                                            |
| E10  | Complete the [virtual sidebar migration](#virtual-sidebar-rollout-2026-11-09)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                   | done — Make virtual sidebar trees the default (`3412a2174`); F2 accepted by owner report, 2026-11-09; [acceptance](#virtual-sidebar-acceptance-2026-11-09)                                                                              |
| E11  | Apply settings without reloading stale values under `-for-testing`                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                              | done — Apply settings without reloading disk values (2026-11-09); [validation](#e11-settings-application-2026-11-09)                                                                                                                    |
| E12  | Share keyboard input-target classification                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                      | done — Centralize keyboard input targets (E12); [validation](#e12-input-target-classification-2026-11-09); F3 excluded, 2026-11-10                                                                                                      |
| E13  | Cover keyboard routes outside E12's targeted checks                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                             | done — Cover keyboard routing gaps (E13); [validation](#e13-keyboard-route-checks-2026-11-09); F3 excluded, 2026-11-10                                                                                                                  |
| E14  | Encapsulate remaining virtual-tree internals                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                    | done — Encapsulate virtual-tree internals (`bef32a49c`); [implementation and validation](#e14-virtual-tree-encapsulation-2026-11-10)                                                                                                    |
| E15  | Review the four committed refactors                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                             | done — owner confirmed completion, 2026-11-10; [record](#e15-refactor-review-2026-11-10)                                                                                                                                                |
| E16  | Make the PDFium-enabled ASan build reproducible                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                 | done — Fix SolokPDF ASan builds (E16) (`fc8b455e8`); build, configuration and GUI checks passed; [record](#e16-asan-build-path-2026-11-10)                                                                                              |
| E17  | Run a clean ASan build, tree lifetime and PDFium fallback checks manually/weekly                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                | done — runtime selection fixed in `00fa812cd`; hosted ASan build and both tests passed; [results](#hosted-d13e17-validation-2026-11-10)                                                                                                 |
| E21  | Centralize color stages and capture effective page colors                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                       | done — Centralize page color stage selection (`8bf864e18`); Capture effective page colors; [results](#e21-effective-color-inputs-2026-11-10)                                                                                            |
| E19  | Clarify render outcomes, color state, alpha, fallback and cancellation                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                          | done — Clarify render result contracts (E19); [results](#e19-render-results-2026-11-10)                                                                                                                                                 |
| E22  | Align cache dependencies, render inputs and invalidation                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                        | done — Align render cache inputs and invalidation (E22); [results](#e22-cache-contracts-2026-11-10)                                                                                                                                     |
| E18  | Clarify read results, waiting and lazy-editor side effects                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                      | done — Clarify read and editor contracts (E18); [results](#e18-read-contracts-2026-11-10)                                                                                                                                               |
| E20  | Review document state, ownership, invalidation and lock ordering                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                | done — Preserve document source lifetimes (E20); [results](#e20-document-lifetime-2026-11-10)                                                                                                                                           |
| E23  | Map operation entry points, implementations and existing tests                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                  | review complete at `7c67b529f`; [mapping](archive/full-review-results.md#e23-入口と実装)                                                                                                                                                |
| E24  | Review operation paths against the structure and code criteria                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                  | review complete at `a272e9137` plus documentation changes; [scope and evidence](#e24-review-completion-2026-11-10); product fixes remain open                                                                                           |
| E25  | Prioritize findings and record remaining work and coverage                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                      | review complete at `44250b78c` plus documentation changes; [scope and synthesis](#e25-review-synthesis-2026-11-10); detailed design and fixes remain in E26–E37                                                                         |
| E26  | Preserve unsaved edits during automatic reload (R1, P1)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                         | done — Preserve edits during automatic reload (E26); [results](#e26-automatic-reload-2026-11-10)                                                                                                                                        |
| E27  | Keep the save prompt after source loss (R2, P1)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                 | done — Preserve edits after source loss (E27); [results](#e27-missing-source-2026-11-10)                                                                                                                                                |
| E28  | Roll back failed signature preparation (R3, P2)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                 | done — Roll back failed signature preparation (E28); [results](#e28-signature-rollback-2026-11-10)                                                                                                                                      |
| E29  | Invalidate form text/search after edits (R4, P2)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                | done — Refresh form text and search caches (E29); [results](#e29-form-text-cache-2026-11-10)                                                                                                                                            |
| E30  | Validate network CBX cache freshness (R5, P2)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                   | done — Version network comic caches (E30); [results](#e30-network-comic-cache-2026-11-10)                                                                                                                                               |
| E31  | Close the asynchronous controller-delete thread handle (R6, P2)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                 | done — Close controller deletion thread handles (E31); [results](#e31-controller-delete-handles-2026-11-10)                                                                                                                             |
| E32  | Guarantee worker lifetime when render-cache shutdown times out (P1)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                             | done — Preserve worker lifetimes during shutdown (E32); [results](#e32-worker-shutdown-2026-11-10)                                                                                                                                      |
| E33  | Distinguish failed text extraction from an empty page                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                           | done — Retry failed page text extraction (E33); [results](#e33-text-extraction-failure-2026-11-10)                                                                                                                                      |
| E34  | Verify targets after synchronous reload and Save As dialogs                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                     | done — Validate document targets after dialogs (E34); [results](#e34-dialog-targets-2026-11-10)                                                                                                                                         |
| E35  | Preserve choice-field validation rejection                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                      | done — Preserve choice validation rejection (E35); [results](#e35-choice-validation-2026-11-10)                                                                                                                                         |
| E36  | Publish committed edits after refresh failures                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                  | done — Preserve committed edits after refresh (E36); [results](#e36-committed-edit-notification-2026-11-11)                                                                                                                             |
| E37  | Report partial redaction and reconcile failed pages                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                             | done — Report partial redactions (E37); [results](#e37-redaction-failures-2026-11-11)                                                                                                                                                   |
| E78  | `tts-engine-crash-recovery` hung (1 in 45 MuPDF runs): the crash callback woke the UI, whose WinRT DLL load the dump suspended; the dump's `psapi.dll` load then waited on it. The UI now wakes after the dump; `psapi.dll` is preloaded. After: 0 hangs in 30 MuPDF and 10 PDFium runs                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                         | done — Wake UI only after a crashed thread's dump (E78)                                                                                                                                                                                 |
| E91  | Floating selection toolbar and annotation editing toolbar: no shadow, and the card took the tab strip's color (`ThemeCardColorOn`), the receding window-frame layer. Owner decision (2026-11-17): a floating bar is the topmost layer, so it gets a raised surface and a Fluent drop shadow. The palette's `ThemeWindowControlBackgroundColor` equals the canvas in every built-in theme (no theme sets `ControlBackgroundColor`), which doesn't read as raised, so palette and toolbars now take `ThemeRaisedColor`: an explicit `ControlBackgroundColor`, else the canvas mixed toward white to Fluent's flyout step (1.17 dark, 1.05 light; 1.17–1.21 with the mix step) while text keeps 4.5:1 (Solarized Dark stops at 1.05, Greeny 1.03); muted text keeps its floor on it too. Dark #171717 over #000, Solarized Dark #052f3a, Light #f8f8f8, Sepia #f7f2e3. The toolbar also gets the drop shadow (shadow8: 0 0 2px + 0 4px 8px, black at 12/14%, 24/28% in dark themes); shadow and `EdgeColor` border, not the card's color, set it apart. The shadow is painted on the canvas under the bar (`BarShadow`, `NewDropShadowPixmap`), repainted where it was when the bar moves or hides; none in high contrast. `ThemeCardColorOn` removed. First row below the card at 100/200%, Light, Dark, Solarized Dark, Sepia: white page 1.41–2.12 (was 1.00), themed page 1.40–1.45 light, 1.14–1.15 Solarized Dark, 1.00 Dark (black page; border 2.09, card 1.00, was 1.19), bands 1.36–2.05 (light themes on yellow/teal 1.37–1.43, card/border there were 1.02–1.34). Card vs themed page: Dark 1.17 (was 1.19 as tab strip), Solarized Dark 1.05, light themes 1.05; hover step 1.15–1.18 on the card. Checked by `selection-toolbar-contrast`; captures in the ignored `.work/e91-captures/` (`after2/` for the raised color)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                            | done — Give floating toolbars a raised surface and a shadow (E91); Raise floating surfaces above the canvas (E91)                                                                                                                       |
| E92  | F12 page thumbnails had no hover feedback (upstream has none). The page under the mouse now gets `ThemeHoverColorOn` in the selection fill's place, between the page and where the outline would be, with no outline and never over the page image; the current page keeps its selection look, also when hovered. Leaving the sidebar clears it; a scroll moves it to the page then under the mouse. The palette's page thumbnails share the drawing; hovering there still selects. Light, Dark, Solarized Dark/Light, Greeny, GitHub Dark, Purpy at 100%: hover 1.13–1.18 to the surface, selection 1.35–1.38. Checked by `ad-hoc-f12-thumb-hover` (Light/Dark); captures in the ignored `.work/e92-captures/`                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                 | done — Give F12 thumbnails a hover fill (E92)                                                                                                                                                                                           |
| E94  | Owner overruled E89: a 2-DIP text-color ring is Fluent's keyboard focus visual, too harsh as a lasting selection. Home list rows, Home thumbnails and the current F12 page now show the selection color (`ThemeSelectionBg`, in the hover fill's shape, never over a page image) and a 2-DIP outline of that hue mixed toward the text color to 3:1 (`ThemeSelectionEdgeOn`); selected text takes `SelectionTextColor`. Selected and hovered keeps the selection look. Light, Dark, Solarized Dark/Light, Greeny, GitHub Dark, Purpy at 100/200%: fill 1.35–1.38, outline 3.01–3.08 to the surface (was 4.65–20.1). Checked by `ad-hoc-e88-home-focus-hover` and `ad-hoc-selection-outlines`; captures in the ignored `.work/e94-captures/`                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                     | done — Draw selections in the selection color (E94)                                                                                                                                                                                     |
| E95  | E92's F12 hover fill was hard to see (Dark 1.13:1 in a ~4-DIP band; owner report). Owner decision (2026-11-17): an outline, no fill. The hovered page now gets the selection outline's 2-DIP ring, in its hue at half its strength: `ThemeHoverEdgeOn` mixes the sidebar toward `ThemeSelectionEdgeOn` until the ratio reaches the square root of the outline's (ratios multiply; a plain halfway mix gave Dark only 1.53). High contrast takes `ThemeHotEdgeColor`. The current page, hovered or not, and Home are unchanged; the palette's thumbnails share the drawing. Light, Dark, Solarized Dark/Light, Greeny, Sepia at 100%: hover ring 1.74–1.77, selection outline 3.01–3.08. Checked by `ad-hoc-f12-thumb-hover` (Light/Dark); captures in the ignored `.work/e95-captures/`                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                         | done — Draw F12 thumbnail hover as a faint outline (E95)                                                                                                                                                                                |
| E96  | F12 thumbnails showed a horizontal scrollbar at the sidebar's bottom left after switching the panel to Bookmarks and back (owner report; not at startup), and closing the sidebar from Bookmarks left it over the canvas. It was the bookmarks tree's: a virtual tree's overlay bars are top-level popups, and hiding the tree or its panel (`ShowWindow`) left them shown; code-traced to the virtual trees with overlay bars (`dff595cf0`, default since `3412a2174`), upstream's native tree hides its bars with the window. `VirtTree` now shows its bars only while it and its parents up to the frame are visible, and the sidebar resyncs both trees' bars after a view switch, a relayout and the floating sidebar showing or hiding. The thumbnails never scroll horizontally (they shrink to the width, as upstream); their own vertical bar stays flush with the panel's right edge. Checked by `ad-hoc-sidebar-tree-bars` (fails before: both tree bars shown over the thumbnails); captures at 100/150% in the ignored `.work/e96-captures/`                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                       | done — Hide sidebar tree scrollbars with the tree (E96)                                                                                                                                                                                 |
| E97  | Overlay scrollbars were top-level popups owned by the frame, so their visibility, position and clipping did not follow the window they scroll: every path that hid or moved the canvas or a sidebar tree had to re-sync them by hand (about 21 calls, E96 added three more), and moving the window still left the bookmarks tree's bars behind. Upstream gets away with it because its only owner, the canvas, shows whenever the frame does; the virtual trees (`dff595cf0`, default since `3412a2174`) put bars in panels that hide on their own. `OverlayScrollbar` is now a layered child (Windows 8+, per-pixel alpha kept) of the canvas or tree it scrolls, above that window's other children: it shows, hides, moves and clips with it and its parents. A subclass of the owner keeps it on the owner's edge when the owner is resized or changes layout direction; a bar not needed hides its window, an auto-hidden one stays a transparent, click-through window as before. It keeps its own cursor and context menu (a child's default would pass both to the page) and its LTR layout under an RTL frame. Removed: E96's `ShownInRoot` and `UpdateSidebarTreeBars` (view switch, `RelayoutFrame`, `PlaceSidebarOverlay`), the canvas bars' frame-move callback, `RelayoutFrame`'s hiding of the canvas bars and their re-placing after a relayout and a DPI change, `OverlayScrollbarHide`, and the tree's re-placing on every scroll update. Kept: calls that carry scroll info, the setting, a theme repaint or a document without bars. Windows floating over the canvas (the auto-hiding sidebar) now cover its bars. Audit of other popups tied to a child window: toolbar hover drop-down, Home About hover and canvas infotip follow it by hand (E98–E100); the find bar and the selection, annotation, read-aloud and auto-scroll bars are popups re-placed and hidden by hand too, with no path found that leaves them behind (read-aloud and auto-scroll stay popups: WebView2 takes clicks from windows over it, #6031; canvas bars are hidden on WebView2 tabs); notifications, the page-info and signature bars are already children. Checked by `ad-hoc-sidebar-tree-bars`, extended with a window move, minimize/restore, tab switch and presentation mode (fails before: the tree's bars stayed 70,50 px behind the moved window). `smart-scrollbars-autohide` and `overlay-scrollbar-theme` now read the bars from a PrintWindow of the canvas and run on the hidden desktop; tests find the bars among child windows. Captures at 100/150% in the ignored `.work/e97-captures/` | done — Make overlay scrollbars child windows (E97)                                                                                                                                                                                      |
| E98  | The toolbar hover drop-down is a popup in screen coordinates placed once under its button; nothing moved it with the frame (drag, Win+arrow) or took it down when the toolbar hid (Toggle Toolbar, the overlay toolbar auto-hiding). Repro (`ad-hoc-e98-anchored-popups`, failing before): the drop-down stayed 60,40 px behind a moved frame, stayed at the toolbar's old place when it became the overlay, and stayed shown after the overlay auto-hid and with the toolbar hidden. Fix: E98–E100 share one mechanism, `AnchorPopup()` in `src/base/Win.cpp` (anchored popups): the owner ties a shown popup to its anchor window; the anchor and its ancestors are subclassed, and in a message posted to the popup once the windows settled the popup is moved by as much as the anchor moved, or dismissed through the owner's callback when the anchor or an ancestor is hidden, the frame is minimized, the anchor shows other content (`AnchorShows()`) or, when asked, the cursor left the anchor. Children of the anchor (E97) were rejected: the drop-down, the About box and the tips extend past their window (clipped), tooltip controls must be popups, and windows over WebView2 lose clicks (#6031). The overlay toolbar now stays up while the cursor is in its drop-down, so the drop-down going with the toolbar does not pull it from under the cursor                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                     | done — Make popups follow their window (E98–E100)                                                                                                                                                                                       |
| E99  | Home's About hover is a popup placed under the logo when shown; it hid only on mouse moves off the logo and on deactivation, and moved only on Home relayouts. After Ctrl+Tab with the cursor resting on it, no move came, so it stayed over the document; a keyboard frame move left it behind. Repro (failing before): Ctrl+Tab to the document tab kept it shown; a frame move left it 60,40 px behind. Now anchored to the canvas with the canvas content (`MainWindow::CanvasContent()`: the document, or the tab when it has none) that `WndProcCanvas` reports on each message through `AnchorShows()`, so a tab or document switch takes it down whatever caused it. Its re-placing on Home relayout (the logo moves inside the canvas) stays                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                           | done — Make popups follow their window (E98–E100)                                                                                                                                                                                       |
| E100 | The canvas infotip is an unowned topmost track-mode tooltip, placed once in screen coordinates; it was taken down by hand on minimize (`WM_SIZE`), tab switch (`LoadModelIntoTab`), document load and reload, and otherwise only by the canvas's next `WM_SETCURSOR`. Repro (failing before): Home's keyboard-selection tip stayed 60,40 px behind a moved frame and at its place when the favorites sidebar shifted the canvas; a link tip stayed shown after the cursor left the canvas for the toolbar (no leave was tracked, and the toolbar says nothing to the canvas). Now `ShowToolTip` / `ShowToolTipAt` anchor it to the canvas with its content; a tip at the cursor also asks for the canvas's leave (E105 re-arms it after captures). Removed: the four hand-written `DeleteToolTip()` calls (minimize, `LoadModelIntoTab`, `LoadDocument`, `ReplaceDocumentInCurrentTab`). Audit of popups tied to a child window: toolbar drop-down, About hover, infotip (E98–E100) and the citation hover (stayed behind a moved frame, `ad-hoc-e98-anchored-popups` failed before) and Edit PDF hover card (same placement, by code reading) now use the mechanism; the find bar, the selection and annotation edit toolbars, the annotation text popup, the read-aloud and auto-scroll bars re-place on frame moves through `RegisterOnWindowMoved` and are hidden by their owners, with no path found that leaves them behind (E97); their place depends on content (selection, annotation), not only the anchor's place, so they stay; notifications, the page-info and signature bars are children. Tests: `ad-hoc-e98-anchored-popups` (new; 9 of its 10 steps failed before, minimize passed by the removed `WM_SIZE` call), `toolbar-hover-dropdown`, `ad-hoc-e88-home-focus-hover`, `ad-hoc-sidebar-tree-bars`, `ad-hoc-b71-hover`, `ad-hoc-e105-leave-after-capture`, `ad-hoc-f12-thumb-hover`, `ad-hoc-pdfium-hover`, `issue-2083`, `issue-6252`, `issue-6328`, `issue-6429`, `issue-6431`, `pdf-edit-toolbar-interaction`, lints `lint-app-input`, `lint-desktop-input`                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                            | done — Make popups follow their window (E98–E100)                                                                                                                                                                                       |
| E101 | Tests drive the app with a test cursor while Windows still delivers physical input and, on the hidden desktop, no foreground window. Each window handled the mismatch itself: 16 `HasTestCursorPosition` / `IsPhysicalTestMove` checks in 11 files, plus `CancelTestMouseLeaveTracking` and the sidebar poll's own `gSidebarTestCursor`; windows without them took physical moves (e008e77f5 was the Home miss, CI only). An app input layer in `src/base/Win.cpp` now owns what the app sees: a `WH_GETMESSAGE` hook on the UI thread drops moves off the test cursor for every window and modal loop; `GetCursorPosition`, `GetMessageCursorPosition`, `HwndWindowFromPoint` (this thread's windows), `HwndGetForeground` (active window when none is in front) and `ArmMouseLeave` / `TrackMouseLeave` (off) hold the override. `HasTestCursorPosition` is gone. With no test cursor each accessor is the previous Windows call. Checked by `ad-hoc-e101-physical-moves` (fails before on the bookmarks tree, toolbar and thumbnails)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                        | done — Own test input in one layer (E101)                                                                                                                                                                                               |
| E102 | Crash dumps were written in process: `MiniDumpWriteDump` suspends every other thread, then needs the loader, so a thread stopped inside the loader hung the crash (E78 only removed our trigger). A helper process (same exe, `-crash-dump-helper`) now starts on the crash handler's thread and writes each dump from outside (`ClientPointers`); the crashing process fills a static request, signals and waits (30 s cap, then no dump). CreateProcess at crash time was rejected: in a probe it hung with a thread parked in a DLL load or holding the heap lock. The report text no longer loads DLLs (signer and WebView2 version gathered at startup) and the dump thread signals completion instead of exiting, since thread exit also needs the loader. `ad-hoc-crash-dump-helper` parks a thread in a DLL load, then crashes: before, a 20 s hang (2/2: report text in WinTrust's delay load); after, exit 1 with a .dmp whose exception and comment streams check out; it also checks the ended voice-engine thread's dump. `tts-engine-crash-recovery` 20/20 MuPDF runs, 0 hangs. Helper: 5.1 MB private, 13.5 MB working set (Debug)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                               | done — Write crash dumps from a helper process (E102)                                                                                                                                                                                   |
| E103 | A mouse capture cancels `TrackMouseEvent` leave tracking without a `WM_MOUSELEAVE`, so after any click or drag on the tab strip leaving it kept hover (and, after a close, frozen widths) until a later move re-armed it. E86 re-armed only in `CloseTab`. Invariant: a window that wants leave re-arms it where its capture ends (`WM_CAPTURECHANGED`, also sent for its own `ReleaseCapture`); `ArmMouseLeave` posts leave at once if the mouse is already outside. Enforced in the tab strip (E86's `CloseTab` call removed), `VirtRoot` (now routed `WM_CAPTURECHANGED` by `VirtTreeOnMessage`; its cached `trackingMouseLeave` flag, which a capture made stale for good, replaced by a `TME_QUERY`), covering the frame's caption buttons and splitters, toolbars, popups and dialogs on virtual controls, and the canvas (all modes). Other `SetCapture` users track no leave. The app input layer now emulates leave tracking at the test cursor (one window, leave on leaving or at once, cancelled by capture). `ad-hoc-e103-tab-leave`: tab click then leave failed before (hover stuck at 0), passes; a click then middle-click close then leave unfreezes widths                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                   | done — Re-arm leave tracking when capture ends (E103)                                                                                                                                                                                   |
| E104 | E91 raised the command palette by recoloring it after `UpdateTheme()`, which paints a window and its native children in `gColsWin[kColWinBg]` (the dialog color): the surface was set twice and the raised color won only by call order, so a refresh that only calls `UpdateTheme()` showed the dialog color. Invariant: a window's surface is an input. `WindowBase::surface` (`WinSurface::Dialog`/`Raised`) picks the background in `UpdateTheme()` and `GetColor(kColWinBg)`; the app pushes `ThemeRaisedColor()` into the new `gColsWin[kColWinRaisedBg]` (system default: the window color). The palette sets `Raised` at creation and reads its colors from the window; the override is gone. Same pattern elsewhere: Advanced settings' value edit takes `ThemeSelectedColorOn` after `UpdateTheme()` (only that path calls it); the annotation filter window re-sets the same dialog color (no conflict); the find window resets its edit to native colors when controls aren't themed (by design). `command-palette-theme` checks window and query edit stay raised after the light/dark toggle, four `CmdNextTheme` and a bare `UpdateTheme()` (`TestCommandPalette update-theme`): before, the last failed (302d2d vs 3a3838)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                      | done — Make palette surface a theme input (E104)                                                                                                                                                                                        |
| E105 | E103 re-armed leave tracking in three windows' `WM_CAPTURECHANGED` code (tab strip, `VirtRoot`, canvas); a new window that captures had to remember it. Invariant now held by the app input layer: `ArmMouseLeave` / `TrackMouseLeave` subclass the window (`LeaveWatchProc`), which re-arms after the window's own `WM_CAPTURECHANGED` handling (leave at once if the mouse is outside) and forgets it at `WM_NCDESTROY`; the three re-arms are removed. Real users and the test cursor share the path (`ArmLeave` picks `TrackMouseEvent` or the emulation). Every leave-tracking window gets it, e.g. also the caption buttons and platform windows. Cost (bench, comctl32 v6): the subclass adds ~1 µs per message to a watched window only; a `WH_CALLWNDPROCRET` hook adds ~2.2–2.9 µs per message sent to any window. The canvas re-armed after every capture without asking; it now asks while an annotation is hovered, so leaving clears that hover with or without a click. `ad-hoc-e105-leave-after-capture`: a click on the Automatically Scroll bar's Pause (captures; the bar has no capture code) then leaving: with the layer re-arm disabled, hover stuck on Pause (`ad-hoc-e103-tab-leave` failed too); passes                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                               | done — Re-arm leave tracking in the input layer (E105)                                                                                                                                                                                  |
| E106 | Nothing kept code from calling raw `GetCursorPos`, `GetMessagePos`, `GetForegroundWindow`, `TrackMouseEvent` or `(Child)WindowFromPoint` past E101's app input layer. `tests/lint-app-input.ts` (in `run-almost-all` and `run-solokpdf-ci`) scans `src/` (not `src/ng`) and fails on such a call outside `base/Win.cpp`'s `//--- app input` section unless its file and enclosing function are allowlisted with a reason; a stale entry fails too. Foreground reads in `CurrentTabForCache` and the password dialog's owner fallback now use `HwndGetForeground`. Allowlisted: activation (`HwndSetFocusForce`, Edit's `SetFocusAttached`, `ActivateForTest`, the palette / folder-browser / platform-window re-raise, screenshot restore), startup (`SetStartupDpi`, `InitConsoleState`), Quick Look's system-wide Explorer checks, and the toolbar's child hit test at its message point. A probe call in `Canvas.cpp` failed the lint                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                        | done — Lint raw input calls outside the input layer (E106)                                                                                                                                                                              |
| E107 | E104's audit left the same pattern on controls: `UpdateTheme()` painted every native child in the window's colors, so a control meaning something else was recolored afterwards and kept its meaning only by call order. Invariant: a control's color role is an input. `ControlBase::role` (`ControlRole::Surface`/`Muted`/`Selected`/`ComboField`) is resolved by `WindowBase::ColorControl()` from new `gColsWin` slots the app pushes (`ThemeWindowDarkerTextColor`, `ThemeSelectedColorOn` on the dialog and raised surfaces, combobox edit colors unset where darkmodelib leaves the ring native), at creation and in `UpdateTheme()`. Converted: Advanced settings' value edit (`Selected`; its post-`UpdateTheme()` recolor is gone), Run PDF Script's output (`Muted`: the closing `UpdateTheme()` of `Create` had already turned it to plain text), the find window's and find bar's combobox edit (`ComboField`; the find window's native reset after `UpdateTheme()` is gone). Duplicates of the base removed: annotation filter window and theme dialog re-set the dialog colors after `UpdateTheme()`. Left: virtual controls (list box, rich text) paint from `gCols*` defaults, outside `UpdateTheme()`; owner-drawn colors (toolbar, home page, popups, canvas overlays) are not on a themed `WindowBase` surface. `control-color-roles`: before, the value edit lost its selected color on a bare `UpdateTheme()` (`TestAdvSettingsRows update-theme`) and the script output was not muted (`TestPdfScript colors`); passes                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                   | done — Make control color roles a theme input (E107)                                                                                                                                                                                    |
| E108 | E107 left virtual controls: where one carried a theme color set once (`SetColor`, `VirtTextArgs::textColor`, `InitKeyHint` colors, `SetVirtButtonStyle`, `VirtFixedLinesText::borderCol`), a theme change left it stale unless a post-refresh recolor re-set it (Advanced settings' `RefreshPreviewColors`, the theme dialog's `Recolor`, the palette's `UpdateColors`). Invariant: a virtual control holds no resolved theme color; its role is the `gCols*` palette it paints from. `GuiDeriveRolePalettes()` derives role palettes (`gColsTextMuted`, `gColsRichTextMuted`/`Raised`/`RaisedMuted`, `gColsListBoxRaised`, `gColsBtnFilled`/`FilledOff`/`Outline`/`Ghost`) whenever the base palette is pushed; `TextRole::Muted`, `InitKeyHint(palette)`, `SetVirtButtonStyle` (a disabled Filled button takes `FilledOff`) and `withBorder` (line color) select them. Converted: Advanced settings (count, default, comment, key hints, buttons, list), theme dialog (label, list, buttons), command palette (list, thumbnails, setting help, switches, hints, count; palette thumbnails now start on the raised surface, as after a refresh), annotation filter (list, borders), Run PDF Script's key hint, `SetDlgButtonEnabled`; the recolor functions and `SetDlgListColors` are gone. Intentional: fixed non-theme colors (`kColWhite`/`kColBlack`, transparent toolbar/selection buttons), colors resolved at paint (tabs' close button, notifications, annotation toolbar key labels), owner palettes re-resolved by the one function that also re-renders their pixmaps or rebuilds them on every theme change (toolbar, sidebar lists/splitters/view buttons, home page, page info bar, read-aloud/auto-scroll bars, hover overlay, selection toolbar), and one-shot dialogs that no theme change reaches (go to page, merge, brightness, color, PDF tools, web/browser, image edit, folder files, signature caption). `control-color-roles`: before, after a theme change under Advanced settings the count, default and comment kept the old muted color (`afa39c` vs `404040`); passes                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                           | done — Make virtual control colors a theme role (E108)                                                                                                                                                                                  |
| E109 | A theme change reached windows only through `UpdateAfterThemeChange()`'s hand-written list (per-MainWindow calls, then `CommandPaletteUpdateTheme()`); a window not on it kept the old theme while open: go to page, merge, brightness, change color, PDF tools, web/browser, image edit, folder files, signature, About, every `NewDlgLabel`/`NewDlgCaption` dialog, and the modal ones under a settings reload or system-theme follow. Invariant: every open top-level or owned `WindowBase` of the UI thread takes the new theme. `UpdateThemeAllWindows()` (`WindowBase.cpp`) walks the HWND list every `WindowBase` is registered in and calls each window's `UpdateTheme()`; a window with more to refresh overrides it (find bar and shortcuts: popup dark mode; image edit: the host's; folder files: nav icons, title bar; read-aloud and auto-scroll bars: repaint, their colors resolve at paint; frame rate: fixed colors). `UpdateTheme()` also re-applies the window's themed icon. Child windows repaint with their parent; main-window parts (toolbar, find bar, sidebar, canvas) stay with the MainWindow refresh. `CommandPaletteUpdateTheme()` and the list's `UpdateFindWindowTheme()` call are gone. Converted: the About window is a `WindowBase` (its proc as `onWndProc`); dialog labels take a `TextRole` (new `Disabled`, `gColsTextDisabled`); PDF tools' meta and hint texts switch roles (`SetTextRole`); merge and PDF tools paint muted text from the theme at paint; the manual browser and About sit on `WinSurface::Main` (`kColWinMainBg`). Look changes: PDF tools' faded meta text and merge's disabled quiet buttons use the theme's disabled color, folder files' key hints are muted. Not convertible: system dialogs (message boxes, task dialogs, file, color and print dialogs) and transient overlays (screenshot, resize, hover popups). `theme-open-windows` (`TestThemeWindows`): Custom zoom (modal), then folder files, Compress PDF, merge, brightness and About across Dark, Light, Dark; before, each kept the old background (`000000` vs `f2f2f2`) and brightness and Compress labels the old muted color (`afa39c`); passes                                                                                                                                                                                                                                                                                                                                                                                                                              | done — Reach every open window on theme change (E109)                                                                                                                                                                                   |
| E110 | E98–E100 left six popups on hand-written sync: the find bar, the selection toolbar, the annotation (Edit PDF) toolbar, the comment card and the read-aloud and Automatically Scroll bars were re-placed through `MainWindow::RegisterOnWindowMoved` (frame `WM_MOVE` / `WM_EXITSIZEMOVE`), after `FrameUpdateUi`'s relayout, a DPI refresh and fullscreen, and the bars from `UpdateCanvasSize`; every new path that moved their anchor had to remember them. Their place depends on content (selection, annotation, the canvas's width), so a fixed offset could not hold them. `AnchorArgs::place` (`src/base/Win.cpp`): when the anchor's client area moved or resized on screen since the popup was placed, the layer calls the owner to place it again, once the windows settled; a placed popup shown again (by Windows with its restored frame) is checked too. All six anchor to the canvas; the toolbars and the card also go with its document or tab (`CanvasContent()`). Removed: `RegisterOnWindowMoved` / `UnregisterOnWindowMoved` / `NotifyWindowMoved` and every registration, `ReadAloudPlaybackBarRelayout`, the bars' relayout in `UpdateCanvasSize`, the selection and annotation toolbars' re-placing after relayout, DPI refresh and fullscreen, and the selection toolbar's hide on tab switch and tab close. Kept, as behavior: find bar hide on tab switch and close (drops the search), its re-placing on toolbar changes (`UpdateToolbarFindText`, relayout, DPI refresh: the search icon moves without the canvas when the overlay toolbar hides or the toolbar is recreated) and on its own DPI change; the paint-path re-placing that follows scrolling and zoom; the selection toolbar's hide on a DPI refresh (its size changes); the card's hide on focus loss and in `ClearMouseState` (its `Annotation*` dies with the engine before a posted sync could run); auto-scroll hide on tab switch and load and pause on minimize (they stop or pause the scroll); read-aloud session hides. Bug found: the annotation toolbar showed over the desktop while the frame was minimized (the frame's `WM_MOVE` re-placed it with `SWP_SHOWWINDOW`); the layer places only while the anchor shows. `ad-hoc-e98-anchored-popups` extended with frame move, sidebar toggle, minimize/restore and tab switch for each of the six (24 steps; before: the annotation toolbar's minimize step failed, the rest passed through the hand sync); passes                                                                                                                                       | done — Move remaining popups onto anchors (E110)                                                                                                                                                                                        |
| E111 | A canceled themed render left its MuPDF error pending: `PdfThemePageMupdf`'s catch skipped `fz_report_error` when the source was canceled, so `fz_drop_context` printed "UNHANDLED EXCEPTION!" and "trylater/abort error: themed PDF rendering canceled" (seen when a test closed the app mid-render). Audit of the 312 `fz_catch` in `src/`: also pending in `EngineMupdfLoadExternalStream`, `SampleImageStats`, pkcs7-windows `windows_check_digest` and `windows_get_signatory`, ng `SavePixmapAsPng` / `SavePixmapAsJpeg` and ng tests and tools; `FzImageFromRgbData` reported, then rethrew code 0; the rest consumed. Now every catch uses `src/shared/mupdf/fz-catch.h`, which consumes before the body: `fz_catch_report` (logs; cancellations silently), `fz_catch_report_except` (rethrows one code), `fz_catch_ignore(ctx, "reason")`, `fz_catch_code` (silent, code for `fz_report_caught` / `fz_rethrow_caught`) and `fz_catch_rethrow` (failure-only cleanup, then rethrows the code saved before it). `tests/lint-fz-catch.ts` (in `run-almost-all` and `run-solokpdf-ci`) scans all of `src/` and fails on a raw `fz_catch`, a direct `fz_report_error` / `fz_ignore_error` / `fz_rethrow*` / `fz_caught` call, an `fz_catch_ignore` without a reason and an early exit from a `fz_catch_rethrow` body; it failed on all 312 before. Behavior: report catches no longer log cancellations. Tests: `EngineMupdf_UnitTestThemeCancel` (failed before: error pending, UNHANDLED warning on drop; passes), Debug unit tests, `theme-render-cancel` (checks stderr in both modes now), `ad-hoc-pdfium-theme`, `theme-pattern-colors`, `render-cache-shutdown`, `issue-1909`, lints                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                 | done — Make every MuPDF catch consume its error (E111)                                                                                                                                                                                  |
| E113 | `ad-hoc-e98-anchored-popups` failed on CI at Home's keyboard tip (gone after the frame moved or never seen) and once locally at the citation step ("no-link"). Causes: (1) the app input layer dropped Windows' off-cursor `WM_MOUSEMOVE` in a `WH_GETMESSAGE` hook, after Windows had already sent `WM_SETCURSOR` for it to the window under the physical pointer; Home's handler read the test cursor, off the canvas after a frame move or sidebar, and deleted the tip. CI's pointer rests on the full-work-area frame; the hidden desktop shares the owner's pointer, so the `workArea` layout failed locally too. A `WH_MOUSE` hook now drops those moves before `WM_SETCURSOR`. (2) Under a test cursor `HwndGetForeground` is the active window, also when another app is in front on CI. (3) The tip kept its offset from the canvas; Home now places it again from its entry (`AnchorArgs::place`) when the canvas moves or resizes, so it stays under the entry after a reflow and inside the work area. (4) `TestRefHover` waited for the page's lock only on MuPDF; on PDFium a render holding `gPdfiumLock` made the lookup miss. It now waits there too; `hold-pdfium-lock` reproduces it. Checked by `ad-hoc-e98-anchored-popups` in both layouts                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                               | done — Fix Home tip and citation steps failing on CI (E113)                                                                                                                                                                             |
| E120 | While a render held the engine lock, hover's element lookup returned none, so a link tip or citation popup stayed away until the next mouse move (2 of 60 `ad-hoc-e98-anchored-popups` runs); E113 hid it from `TestRefHover` with a waiting lookup, and the plain-text citation path then waited for the lock on the UI thread. `TryElementAtPos` now tells busy from none (PDFium `gPdfiumLock`, MuPDF page locks, PDFium's loaded editor). The canvas's hovers (cursor and link tip, citation popup) keep their state on busy, and one hover-retry timer looks again at the cursor every 50 ms until the page is free. `TestRefHover` takes the same path; `EnginePdfiumElementAtPosWait` is gone. `ad-hoc-e120-busy-hover` holds the lock on both engines (failed before: no tip, no popup, UI thread waited 0.8 s)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                         | done — Retry hover lookups a render kept busy (E120)                                                                                                                                                                                    |
| E121 | `ad-hoc-e98-anchored-popups` flaked in E113's runs: the annotation toolbar 120/240 px off after a restore (2) and not shown (1). Windows hides the popups a frame owns before it goes iconic and shows them again on restore, even ones the app hid meanwhile. A minimize from another thread lets the UI thread run between those steps, so an owner can show its popup again over the minimized frame (a canvas paint re-shows the toolbar); the anchor sync then dismissed it, and the dismissal reset its placement state (the highlight's click point). Made deterministic by `TestMinimizeFrame` on the UI thread: `os-first` passed; `anchor-first` put a highlight's toolbar at the highlight's left edge (1219 vs 1385) and lost the comment card. The anchor layer no longer dismisses on minimize: a popup the frame owns that is visible while it is minimized is hidden and shown again with it (`SW_PARENTCLOSING` marks the ones Windows hid), checked against its anchor and content first; only the unowned canvas tip is dismissed. Any show is now checked once settled. The 120/240 px offsets (the favorites sidebar's geometry) did not reproduce at HEAD in 50 runs. The "not shown" failure (4 of 30) is the Edit PDF click finding no annotation while a render holds the editor's page (`hold-editor-lock` drops it every time): moved to E123; the test waits for render idle before that click. Test minimize steps run both orders and check after the restore's syncs ran                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                         | done — Keep anchored popups through a minimize (E121)                                                                                                                                                                                   |
| E122 | E120's audit: hover queries besides the element lookup still took busy for none and never looked again. The I-beam stayed an arrow until the next mouse move when the page's text wasn't extracted yet; the Edit PDF annotation hover (card, outline) stayed away when the editor's page was locked; the form field cursor dropped PDFium's `Pending`; the plain-text citation fallback read the source page and every page back from the last with the blocking `GetTextForPage` on the UI thread. One result shape, `PageHit<T> {value, busy}` (`ElementAt` and `AnnotationAt` are its aliases): `TryOverText`, `TryAnnotationAtPosHover`, `TryWidgetCursorAt` and `RefHoverPlainTextAt` answer busy. Hover reads text with `CachedTextForPage`: cached text, or busy while a background extraction it starts runs; a failed background extraction is `Failed` and is not started again until a blocking read or invalidation, so the retry ends. The canvas sends every busy answer to the one hover retry: `cursor` sends `WM_SETCURSOR` again, `move` runs the mouse-move hover (annotation card, citation popup) again. The citation walk resumes where a busy page stopped it, starts up to 3 extractions ahead and caches nothing while busy. `widget-cursor` answers `busy`; new `cursor-shape` query. `ad-hoc-e120-busy-hover` adds the I-beam (lock held, and before extraction), the field cursor, the plain-text citation (UI thread never busy over 400 ms, no editor load) and the Edit PDF annotation hover on both engines (failed before: 8 of 10; the citation walk blocked the UI thread 1.2-1.7 s)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                         | done — Retry all hovers a busy page left unknown (E122)                                                                                                                                                                                 |
| E123 | A user action while a render held the engine lock treated the busy lookup as no element (E120 audit): a link click didn't follow, a press on an image didn't start its drag, the context menu lacked the link's and image's items, and an Edit PDF click didn't select the annotation (E121's `hold-editor-lock` drop). The `DisplayModel` `Get*` lookups (element, element on a page, annotation, form field) now answer as with no render running: a busy try cancels the document's in-flight and queued renders (`RenderCache::AbortRendering`), waits for the lock (`EngineWait::Wait`), then schedules a repaint that renders them again. A deferred action was rejected: a click's down/up pair and a context menu would act late on a moved pointer. Hover takes the `Try*` lookups (`TryElementAtPos`, `TryAnnotationAtPos`); the engine's `TryElementAtPos` became `ElementAtPos(pageNo, pt, EngineWait)`. Keyboard link following and a click in the citation popup resolve the same way. Commands' context resolves under the cursor only for a context menu or the palette (`NewAppCommandCtx(win, pt)`); toolbar and menu bar contexts have no cursor. ng keeps lookups that don't wait (its hover uses `Get*`). `ad-hoc-e123-busy-actions` holds the lock on both engines (failed before: 10 of 10 steps); `ad-hoc-e98-anchored-popups` no longer waits for render idle before the Edit PDF click                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                | done — Resolve clicks and menus during a render (E123)                                                                                                                                                                                  |
| E124 | Anchored popups an owner hid while the frame was minimized came back on restore: Windows shows the popups it hid for the minimize again (`SW_PARENTOPENING`) also when the app hid them meanwhile, and hiding a hidden window tells the anchor layer nothing, so its own restore showed them too. `TestMinimizeFrame hide <popup>` (find bar, Automatically Scroll and read-aloud bars, selection and annotation toolbars, comment card) failed in both orders, with and without `away`; the toolbar drop-down, About hover, citation hover and Edit PDF hover card came back after a minimize on the hidden desktop, though a deactivation closes them. The anchor layer drops Windows' reshow and shows a popup again only if nothing hid it. Owners hide through `HideAnchoredPopup()`; `ShowAppWindow(SW_HIDE)` goes through it, so `VirtHost` and `WindowBase` hides are covered, raw hides in files with anchored popups fail `lint-anchored-hides`, and hide functions no longer skip a popup that isn't visible. Hovers set `AnchorMinimize::Dismiss`: a minimize dismisses them, as their deactivation handlers do. Passes on both test layouts                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                        | done — Don't reshow popups hidden while minimized (E124)                                                                                                                                                                                |
| E127 | User actions E123 left on hover's lookups while a render held the page: a press on text panned instead of selecting and a double-click selected no word (`IsOverText` was hover's cached-text `TryOverText`, busy until a background extraction finished, so a press on a page whose text no hover had read yet missed too), and Tab / Shift+Tab in a form field edit did nothing (`EngineMupdfGetAdjacentWidget` used the try-lock page lookup). One rule now: `DisplayModel`'s `ForAction` runs every action lookup (element, annotation, form field, text, adjacent field) as a try that, when busy, cancels the document's renders and waits. `IsOverText` is the action's text lookup (press, double-click, read aloud at the cursor): `TextSelection::OverGlyph` reads with `EngineBase::TextForAction`, extracting on the UI thread when the lock is free and otherwise waiting, without loading the editor (text MuPDF must supply stays PDFium's partial text, as hover's). Tab goes through `DisplayModel::GetAdjacentWidget` (`EngineAdjacentWidget(..., FieldStep, EngineWait)`). `tests/lint-hover-lookups.ts` (in `run-almost-all` and `run-solokpdf-ci`) fails on a hover lookup (`Try*`, `CachedTextForPage`, `EngineWait::NoWait`) outside the lookup files unless its file and function are allowlisted as hover. ng keeps its lookups (its hover calls `IsOverText`). New `hold-render-lock` hook. Audit: keyboard link following's activation and scroll relabel still skip a page a render holds (`TryGetElements`); menu and toolbar state stays non-blocking. `ad-hoc-e123-busy-actions` adds text press-drag, double-click, form field click and Tab on both engines (failed before: 6 of 8, the field click passed); `ad-hoc-e120-busy-hover`, `ad-hoc-pdfium-forms`, `ad-hoc-pdfium-form-hover`, `issue-6252`, `issue-6166`, `ad-hoc-triple-click-line`, `selection-mouse-colors`, `issue-6441`, lints pass                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                           | done — Select text and tab fields during a render (E127)                                                                                                                                                                                |
| E128 | E123's tests held the lock with hooks that aren't renders, so they proved the answer, not a short wait or that canceled tiles come back. New `park-render` test hook (`TestArmRenderPark` / `TestRenderPark`): a real view render of the current page parks at its cancellation check holding its locks (PDFium's `gPdfiumLock`, MuPDF's `renderLock`, or the editor's locks in the annotation pass over a PDFium tile), checking its cookie every millisecond until canceled or the armed time ends; `park-state` reports canceled/expired and whether the visible tiles are back without painting. Found: a click in one window waited out another window's PDFium render (process-wide lock; a background tab renders nothing, as a tab switch cancels its renders); on PDFium a form Tab waited the whole annotation pass, as the field commit took the editor's `docLock` uncancellably; and an action's text read on a page whose text only the editor has (missing Unicode) answered busy with nothing rendering, canceling and repainting needlessly. Fix: `RenderCache::AbortForAction` cancels the document's renders and those of documents whose engine has the same `EngineBase::PageLockId()` (PDFium's lock), and `FreePageForAction` repaints each; the annotation pass takes a MuPDF cookie the PDFium tile's cookie aborts (`NewMupdfAbortCookie`); the form commit cancels the document's renders first, as undo does; `TryExtractPageText` returns `PageReadResult` (Pending / UseEditor with PDFium's partial text) and an action's read (`TextReadMode::Action`) keeps the partial text. Bound: the holding render's next cancellation check. Unbounded: renders without a cookie (thumbnails, citation previews, print bands, export), text extraction, MuPDF's display list build, PDFium's widget pass, single long drawing steps, other UI-thread annotation edits. `ad-hoc-e128-busy-render` (failed before: the other window's click and PDFium's form Tab waited the 20 s park out, the needs-editor press canceled renders; without the abort 11 of 14 steps wait the 30 s park out, the form Tabs passing on the commit's own cancel; without the repaint the empty click on both engines and the other window keep missing tiles); `ad-hoc-e123-busy-actions`, `ad-hoc-e120-busy-hover`, `ad-hoc-pdfium-try-reads`, `issue-6252`, lints pass                                                                                                                                                                                                                                    | done — Cancel any render an action waits on (E128)                                                                                                                                                                                      |
| E136 | CI red since E121: `ad-hoc-e98-anchored-popups` "comment card after the frame was restored: at none" in both minimize orders, only on the runner's interactive desktop. There Windows moves the activation off the frame's active popup when it hides it for the minimize, so the card's text lost the focus and the card dismissed itself (its click-away rule), clearing the state the restore needs; on the hidden desktop nothing is foreground and the focus stays. `TestMinimizeFrame <order> away` takes the focus out of the app as the popups hide: both orders lost the card before the fix (`HideAnnotTextPopup` in the app log). The anchor layer tells owners a popup is hidden with its frame (`IsPopupHiddenWithFrame`) and the card's focus-loss dismissal skips it. The layer also gives back the focus the popup had when it was hidden, unless the focus moved to another frame: in `anchor-first` the card came back unfocused even on the hidden desktop, so a click elsewhere no longer closed it. Switching apps still closes the card: it stays on screen then. Minimize steps run with and without `away` and check the card's focus; a failed step prints the app log                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                 | done — Keep the comment card through a minimize (E136)                                                                                                                                                                                  |
| E138 | E124 follow-up: owners read their anchored popup's window visibility as state, and Windows hides it while the frame is minimized, so Esc on a minimized frame didn't close the find bar (`IsFindUIVisible()` saw none), which came back on restore; theme recreation, search results and bar updates dropped it the same way. The anchor layer is now the query: `HwndIsVisible()` (so `VirtHost::IsVisible()`) reports a popup hidden with its minimized frame as shown until the restore, as a child window's visibility doesn't change with the minimize; the layer itself reads `IsWindowVisible()`. Every owner read, and a hide guarded by one (`if (visible) Show(false)`), no longer depends on the minimize, with no owner call site changed. `HwndSetVisible(false)` and `VirtHost::SetPos(r, false)` now hide through `HideAnchoredPopup()`, and `AnchorPopup()` posts a sync so a popup shown before it was anchored while minimized waits for the restore. A handle type wasn't used: owners need the HWND to place and paint, so it couldn't rule out raw Win32 calls; `lint-anchored-hides` now checks only those (raw `SW_HIDE`/`SWP_HIDEWINDOW` and `IsWindowVisible()`), its `SetPos(..., false)` pattern gone. `ad-hoc-e98-anchored-popups` presses Esc while minimized for the find bar, Automatically Scroll bar and selection toolbar, in both orders and with `away`: the find bar failed before, in both layouts                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                        | done — Keep popups shown to owners while minimized (E138)                                                                                                                                                                               |
| E137 | E136 follow-up: the annotation toolbar's contents edit committed and closed when a minimize moved the focus to the frame, as Windows does when it hides the active popup: its click-away rule saw a click elsewhere. `TestMinimizeFrame <order> frame` moves the focus to the frame as the hidden popup gets `SW_PARENTCLOSING` (a minimized frame can't take the focus): the edit closed before the fix. Instead of another per-owner check, the anchor layer subclasses the window that had the focus when its popup hid with the frame and holds back its `WM_KILLFOCUS` until the restore, so no owner sees a minimize as a click away; the card's `IsPopupHiddenWithFrame()` check and the query are gone. Without the hold the card (`away`, `frame`) and the contents edit (`frame`) fail, in both layouts. Audit: among anchored popups only the card and the contents edit act on focus loss; deactivation reaches only hovers, which a minimize dismisses                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                             | done — Keep the contents edit through a minimize (E137)                                                                                                                                                                                 |
| E141 | CI red since E137: `TestMinimizeFrame <order> frame` reported `toFrame=0` for the comment card and the contents edit, only on the runner's interactive desktop. Its hook moved the focus when the popup's `WM_SHOWWINDOW` (`SW_PARENTCLOSING`) returned, but `DefWindowProc` hides the popup inside that message (logged: hidden, focus still in it, at its return on the hidden desktop), and on a foreground queue Windows moves the focus off the hidden active popup right after the hide, before the message returns; the hidden desktop has no foreground and keeps it. Moving the focus to the frame there on the hidden desktop reproduced the four CI failures exactly. The injection now moves it at the popup's `WM_WINDOWPOSCHANGED` hide, before Windows does in either environment; the assertion stays. E137's hold still covers the real ordering: the layer notes the focus when `WM_SHOWWINDOW` arrives, before the hide; without the hold the card and contents edit steps fail                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                              | done — Move the minimize focus at the popup's hide (E141)                                                                                                                                                                               |
| E139 | E137 follow-up: with the comment card or the contents edit focused, the focus going to another of the app's windows while the frame was minimized left the owner holding a focus it had lost: E137's hold swallowed the `WM_KILLFOCUS` and the restore didn't give the focus back, so the card came back and a click away didn't close it, and the edit's text was dropped instead of committed. The anchor layer now installs a thread `WH_CBT` hook while it holds a focus; at `HCBT_SETFOCUS` to a window outside the popup's root owner it ends the hold and sends the owner one `WM_KILLFOCUS` (Windows' own when the held window still has the focus), before the new focus gets `WM_SETFOCUS`, as for a click there. Raw message rather than an owner-level notification: owners only act on `WM_KILLFOCUS` (wParam = new focus), and at that point the only caret is the old focus's, so the Edit's `DestroyCaret` can't take the new window's. `RefocusPopup`'s other-frame check is gone: a focus still held never left the frame. `TestFocusState activate-last` activates the newest window (`focus=other-window`); `ad-hoc-e98-anchored-popups` minimizes in all six ways, focuses a new window, restores without activating and clicks away: the card and edit steps (12) failed before, in both layouts                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                          | done — Tell owners of a focus lost while minimized (E139)                                                                                                                                                                               |
| E140 | E138 follow-up: popups a frame owns without an anchor missed the minimize rules. The floating find window and the annotation list came back after Esc or their owner hid them while minimized (their raw `ShowWindow(SW_HIDE)` of a hidden window told no one and Windows reshowed them with `SW_PARENTOPENING`), stayed on screen when shown again while minimized (`anchor-first`), and lost their focus on restore with `away` / `frame`: 21 of 24 new steps failed, in both layouts. The rules are now part of window creation: a thread `WH_CBT` hook (`TrackOwnedPopups()`, once in WinMain) registers every top-level window of the app's own classes, so a popup whose owner is set later (`GWLP_HWNDPARENT`: find window, annotation list, keyboard help) is covered and the per-owner `AnchorPopup()` choice and `lint-anchored-hides`'s file list are gone. A free popup watches its frame only while minimized. Hides and reads are routed by construction: `Win.h` maps the app's `ShowWindow()`, `SetWindowPos()` and `IsWindowVisible()` to the layer (only Win.cpp `#undef`s them), so `HideAnchoredPopup()` and the lint were deleted. The "hidden with its frame" mark is a window property, so `HwndIsVisible()` is safe on any thread; the registry asserts the tracking thread and a hide from another thread reaches it by `SendMessage`. Test dumps reporting a popup shown read `HwndIsOnScreen()`. comctl32/user32 classes (tooltips, menus, dialogs) are not registered: their code hides them                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                        | done — Apply minimize rules to all owned popups (E140)                                                                                                                                                                                  |
| E142 | E139 follow-up. The held focus's loss was delivered inside the `HCBT_SETFOCUS` hook with nothing stopping an owner's reaction: one that moves the focus on `WM_KILLFOCUS` (`kill-moves-focus` injection, as Advanced Settings' `SetFocusTo` does) nested a focus change and activated the first frame inside Windows' `SetFocus`; the contents edit's posted commit (`RestoreCanvasFocus`) took the focus back from the other window, after a plain click there too; a restore without activation gave the popup its focus back while another app was active (`SetFocus` activates); and a focus moved by activating another frame without a `SetFocus()` (the frame skips `DefWindowProc` on `WM_ACTIVATE`) was never seen, so only the restore's steal hid it. Delivery stays in the hook, before the new focus's `WM_SETFOCUS`, so the Edit's `DestroyCaret` takes its own caret (a posted delivery would take the new one's); while delivering, the hook vetoes (`return 1`) `HCBT_SETFOCUS`/`HCBT_ACTIVATE` and logs it, so the focus goes where Windows was moving it, once. `HCBT_ACTIVATE` of another of the app's registered windows counts as a focus move. A restored popup keeps its hold until its frame (or a window it owns) is the active window: the hook's `HCBT_ACTIVATE` posts `PopupRefocus`. `RestoreCanvasFocus` moves the focus only from the toolbar. A failed `SetWindowsHookEx` is logged. Tests: `away` now activates a never-shown `STATIC` window (another app's stand-in: no `SetFocus`, not the app's class) and the restore must leave it active; `TestMinimizeFrame restore last` (another window takes the focus before the layer's sync), `TestFocusState kill-moves-focus` / `detail` (`killMoved`, `caret`) / `page-edit-last`; the command palette joins the floating popups. Before the fix 33 steps failed in each layout (rightHalf, workArea): the restore took the focus from the stand-in, the contents edit's commit pulled the focus back to the canvas (also after a plain click into the other window), and `kill-moves-focus` took (`killMoved=1`); the caret steps passed before and after                                                                                                                                                                                                                                                                                                                                                                                                                                                                   | done — Deliver held focus losses without moving the focus (E142)                                                                                                                                                                        |
| E143 | E140 follow-up. Win.h's routing macros missed files without Win.h (`Dpi.cpp`), and `ShowWindowAsync`, `SetWindowPlacement`, `AnimateWindow`, `ShowOwnedPopups` and raw `DeferWindowPos` were unrouted hide paths. The macros moved to the end of `Base.h`, every translation unit's first include (every target compiles or links Win.cpp): `ShowWindow`, `ShowWindowAsync`, `SetWindowPos`, `IsWindowVisible` go to the layer; `SetWindowPlacement`, `AnimateWindow`, `ShowOwnedPopups` and `DeferWindowPos` become `dont_use_*` and don't build (unused, so poisoning is simpler than routing; only Win.cpp `#undef`s them; `DeferWinPosHelper::SetWindowPos` is `SetPos`). `HwndSetWindowStyle()` `ReportIf`s a `WS_VISIBLE` flip of an owned top-level window. The layer's focus rules sit in a `WH_CBT` hook, so any activation or focus API reaches them. New minimize steps for the windows E140 covered untested found a bug: the layer found a popup's frame with `GA_ROOTOWNER`, which follows `GetParent()` and skips an overlapped window's owner, so Merge PDF and the PDF tool dialogs didn't come back on restore and stayed on screen when shown while minimized; `HwndRootOwner()` walks `GW_OWNER`. A dialog of a class not the app's (MessageBox, file dialog) is now like another app, owned or not: the hold stays, no loss, the refocus waits for a window of the app's in the frame to be active; before, the restore took the focus from a frame-owned one and an unowned one got the loss (the contents edit committed). Before the fix 37 steps failed in each layout (rightHalf, workArea): 25 Merge PDF / Compress PDF, 12 dialog. Keyboard help, Document Properties (not owned: stays on screen) and the AI chat splitter's resize overlay passed. Overlay scrollbars are child windows (E97), not registered. `AnnotEditToolbarStateTemp` reports on-screen state                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                | done — Seal the owned popups layer against bypasses (E143)                                                                                                                                                                              |
| E144 | E142 follow-up. Focus moves the app makes on its own behalf (posted, deferred, or in a focus-loss handler) moved the focus wherever it had gone meanwhile. `HwndMoveFocus(from, to)` (Win.cpp) gives `to` the focus only if it is in `from`, the mover's window; a null `from` is no focus on the thread (or the on-screen keyboard's) while to's frame stays active. Used by `HideFindBar`/`HideFindWindow` (also the anchor layer's deferred dismiss), the annotation list's Esc, `RestoreCanvasFocus`, the contents edit's and Advanced Settings' posted OSK refocus, Advanced Settings' posted `KeepFocus` (now from the main window only) and `CancelEditValue`, the free text box's end, Navigate Files' `EndEditPath` and posted list focus, `RestoreFindFocusAfterHelp`, and the layer's `RefocusWhenActive` (from the frame, the popup or no focus). The moves that end an edit run before the edit is hidden or destroyed. The layer marks a held focus Windows moved off (`lost`); a hold that ends without the focus coming back (popup hidden by its owner before the frame is active, dismissed, hidden while minimized, a new focus inside the minimized popup) delivers that loss (`DropHold`), so the Edit destroys its caret; `NoteFocusMoving` delivers by the mark instead of comparing with the focus Windows moves from. No real owned popup moves the focus synchronously on a loss: Advanced Settings and Navigate Files aren't owned by a frame, so the layer never holds their focus; the free text box (a canvas child) and Advanced Settings' edit did move it from a focus-loss handler and now don't. New `tests/ad-hoc-e144-focus-restores.ts` (`TestFocusState away` / `none` / `click-frame` / `click-last`): 6 of 11 steps failed before the fix in each layout (rightHalf, workArea): the find bar's hide took the focus from another app, the find box kept its caret after its hold ended, the contents edit and Advanced Settings edit refocused from another app, the free text box's end and Advanced Settings' commit pulled the focus back from the window a caption click activated. Without `DropHold` the `frame` caret step fails. The click on the canvas while the restore waits (refocus, then click-away commit), the keyboard refocus and Navigate Files passed before and after                                                                                                                                                                                                                                                                             | done — Move the focus only from the mover's windows (E144)                                                                                                                                                                              |
| E145 | E143 follow-up. While a popup waits for the restore only the layer sets its `WS_VISIBLE`: its subclass drops `WM_SETREDRAW TRUE` (DefWindowProc sets `WS_VISIBLE`, putting it on screen with the frame minimized) and clears `WS_VISIBLE` from `WM_STYLECHANGING`'s new style. The one top-level `WM_SETREDRAW` sender, Run PDF Script's example switch (it reads the window shown while minimized), needs input the hidden dialog can't get, and every raw `GWL_STYLE` write changes other bits of the style it just read: no real path today. A style write clearing `WS_VISIBLE` on a hidden window can't be seen (old and new style alike, as hiding a hidden window). `Base.h` renames the routed and poisoned window APIs before `<windows.h>`, so winuser.h declares them under names no import library has and an `#undef` leaves nothing to call; the routing macros are object-like, so `(ShowWindow)(...)` and `&ShowWindow` reach the layer; Win.cpp declares the six Win32 functions it calls; `<windows.h>` before `Base.h` is an `#error` (no lint). Audit, also by listing a running app's windows: no modeless user32/comctl32 window is owned by a frame (dialogs, TaskDialog, file/print dialogs, menus are modal; `tooltips_class32` and `ComboLBox` are unowned; the sidebar trees are `VirtTree`), so none is registered. New `ad-hoc-e98-anchored-popups` steps (WM_SETREDRAW, style write; 4 minimize ways each): 8 of 8 failed before the fix in each layout (rightHalf, workArea)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                     | done — Keep hidden popups off screen and seal #undef (E145)                                                                                                                                                                             |
| E146 | E144 follow-up. The remaining deferred focus moves took the focus wherever it had gone. Advanced Settings' `KeepFocus` (drop-down close-up, posted `CheckDropDownClosed` and `PostedKeepFocus`) and Change Theme's (after the debounced preview) take it only from the main window or with no focus and the dialog active, raising only then; `CloseEnumEdit` moves the combo's focus to the list before destroying it. `LoadModelIntoTab` focuses the frame only from the frame, with no focus and the frame active, or with nothing active (startup); the favorites tab's search box likewise. `FocusFrame(false)` (CHM/Markdown `OnBeforeNavigate`) moves only with no focus and the frame active. The command palette and Navigate Files move the focus in them to the picked frame before deleting themselves, replacing a foreground check and a `RaiseAppWindow` that was a no-op under -for-testing. `UpdateSidebarOverlay` moves from the frame. Hold until active: `HwndRefocusWhenActive(to)` (Win.cpp) refocuses now if the frame is still active (on-screen keyboard), else holds the focus in the owned popups layer as for a minimize until its frame, or the popup itself if unowned, is active; used by the contents edit and Advanced Settings value edit; no loss is delivered when such a hold ends (the owner saw it); an unowned popup's own activation focus doesn't end it (`refocusPosted`). Guard: `lint-posted-tasks` walks posted tasks and timer handlers 3 calls deep in their file and rejects raw focus or activation calls before `HwndMoveFocus`/`HwndRefocusWhenActive`; it flags the pre-fix code (not the CHM path, a virtual call into another file). Not by construction: whether a call is deferred is known only to its caller. Why E144's find bar `frame` caret step passed before: moving the focus to the iconic frame activates it, so the restore found the frame active and the old `RefocusWhenActive` gave the box its focus back at once; the owner's hide then moved it off with a real `WM_KILLFOCUS`, not the old `SetFocus(frame)`. New `ad-hoc-e144-focus-restores` steps (`TestFocusState click-hwnd` / `page-navigating`): 6 of 19 failed before the fix in each layout (rightHalf, workArea): the contents and Advanced Settings edits did not get the focus back, the drop-down and the Change Theme preview took it from another app, as did a tab shown and a page navigating. Palette steps passed before and after (the raise was a no-op)                                                                                                      | done — Move the remaining deferred focus only from the mover's windows (E146)                                                                                                                                                           |
| E149 | E146 follow-up. A held refocus (minimize hold, or the deactivation hold of the contents, find and Advanced Settings edits) was posted at the activation, so it ran after the click that activated the window: a click on the canvas left the focus on the frame and the refocus took it back to the edit (the canvas click's `SetFocus(frame)` is a no-op, no `HCBT_SETFOCUS` to see). The owned popups layer now runs a pending refocus before the first input message the thread takes after the activation (`RefocusInputHook`, a `WH_GETMESSAGE` hook installed only while one is pending; the post stays for activations with no input), so the click then moves the focus as on an active window: the contents edit commits as for a click away, the find box loses its caret. `refocusPosted` became `refocusPending`, ending at that input: a click on an unowned dialog's virtual control (Advanced Settings list) no longer leaves the dialog-window focus to the later refocus. A deactivation hold (`sawLoss`, the owner saw the loss) survives another app window's activation: Advanced Settings' edit gets the focus back when the user returns through the main window. A document loaded into a new tab (`LoadDocumentFinish`, DDE `Open(...,0,0,0)`) gives the active frame with no focus the focus, as `LoadModelIntoTab` does; before, nothing took it. New `TestFocusState activating-click` posts the click, then activates its root, the order Windows takes it in; Advanced Settings `geom` reports `editRow`. `ad-hoc-e144-focus-restores`: 6 of 25 steps failed before the fix in each layout (rightHalf, workArea): find bar and contents edit (restored, and after another app) clicks, Advanced Settings back through the frame and its list click, the DDE load. New Markdown steps navigate a three-page document for real (done once the page's url is served); with E146's `FocusFrame` reverted the `away` step fails. `lint-posted-tasks` still doesn't follow calls into other files, COM callbacks or hand-posted messages (stated in the lint and architecture.md)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                        | done — Let the reactivating click decide the focus (E149)                                                                                                                                                                               |
| E148 | CI red since E145: Run PDF Script's minimize steps read "focus=none active=none" after the restore and, with `away`, "the restore took the focus from another app: focus=owned active=owned", only on the runner's interactive desktop. The dialog is modal (`RunModalWindow` disables the frame). Windows hides it with the frame (`SW_PARENTCLOSING`, logged on the hidden desktop; E145's "the layer's sync hides it" was wrong, its `frame` way failed on the disabled frame) and, on the foreground queue, activates the next window, which can't be a disabled frame: another app takes the activation and the app stays in the background, where Windows moves no activation off a hidden window and `SetActiveWindow()` (the `away` stand-in) doesn't activate. The hidden desktop has no foreground and keeps the dialog active. `TestMinimizeFrame`'s `frame` way now models the move: to the frame, or out of the app when it is disabled (`leftApp=1`; `away` takes it at the hide), and the control layer keeps the app in the background until `activate` / new `activate-owned`. The old steps in CI's order reproduced both messages. No app change: the restore leaves the activation where it is and the dialog's edit gets the focus back once the user activates the app. Dialog steps start with `activate-owned` and run the `frame` and `away` ways; no kept way (in the foreground Windows never leaves the dialog active)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                              | done — Model the activation a modal dialog loses (E148)                                                                                                                                                                                 |
| E147 | E145 follow-up. Tips (`Tooltip`, unowned topmost `tooltips_class32` windows) stayed on screen over the desktop with their frame minimized: the bookmarks tree's tip, and the link tip of Home's About hover (the hover hid with the frame, its tip didn't); the toolbar's went already, by its own leave handling. `Tooltip` now anchors itself to its window (`AnchorPopup`, `AnchorMinimize::Dismiss`) whenever it shows a tip, so the owned popups layer takes it down when the window hides or the frame is minimized, moves it with the window, and doesn't bring it back on restore; `CreateArgs::dismiss` resets the owner's state (`VirtRoot::HideTooltip`, `SidebarTree::HideTip`; default `Delete()`). Run PDF Script examples: `TestPdfScript load-examples` takes them from a bundle the test writes (`LoadPDFScriptsForTest`), so E145's step picks an example for real (`OnExample`'s `WM_SETREDRAW` TRUE); with the layer's `WM_SETREDRAW` guard removed its 4 steps fail. New minimize steps for modal Add Favorite and Zoom (Go to page opens no dialog with the toolbar shown). E149 follow-ups: a reactivating click on the page box keeps its focus and caret; `TestMarkdownServed` also lists a CHM document's urls and `tests/chm-fixture.ts` writes a three-page CHM, navigated as the Markdown one. `ad-hoc-e98-anchored-popups` tip steps: 6 of 8 failed before the fix in each layout (rightHalf, workArea)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                           | done — Take tips down with their window (E147)                                                                                                                                                                                          |
| E93  | Hovering a Home entry moved the keyboard selection to it (upstream), so the mouse took it from the arrow keys. Now a hovered entry gets a `ThemeHoverColorOn` fill (list row; thumbnail cell and caption, under the page) and the outline stays on the entry chosen by click, keys or filter; it hides while the search box has the focus, as upstream. The thumbnail tip follows the mouse or the keys, whichever moved last. Checked by `ad-hoc-e88-home-focus-hover` (Light/Dark)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                            | done — Give Home hover its own fill (E93)                                                                                                                                                                                               |
| E90  | E88's type-to-search moved any character typed on Home to its search box, so single-letter shortcuts (T, Vim keys) stopped working there. Removed: plain keys run their shortcuts; clicking the box, Ctrl+F or `/` with Vim keys starts a search. Checked by `ad-hoc-e88-home-focus-hover`                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                      | done — Run plain-key shortcuts on Home again (E90)                                                                                                                                                                                      |
| E88  | Opening Home from "+", Ctrl+T or Home focused its search box (as upstream), hiding the selection and hover outline. Now the list keeps the focus, typing goes to the box, and a hovered entry shows its outline even with the box focused. Checked by `ad-hoc-e88-home-focus-hover`                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                             | done — Unfocus Home search on open, show hover (E88)                                                                                                                                                                                    |
| E89  | Selection colors, 32 themes, 100/200%: Home and F12 outlines (text color) 4.65–20.1:1; toolbar card 1.14–1.55 on themed pages, border 1.61–2.09, hover 1.14–1.18, icons ≥ 3.9:1. No change; shadow, F12 hover for owner. [Results](#e89-selection-colors-review-2026-11-17)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                     | no defect — Close E89 selection color review as no defect                                                                                                                                                                               |
| E87  | E85's line-drawn tree chevrons looked crude; now Segoe Fluent Icons chevrons (MDL2 fallback, `<` in RTL), sized and centered like upstream's Explorer glyphs, in the row text color: softened at rest, full when hovered. Checked by `ad-hoc-tree-chevrons` (100/150/200%, Light/Dark)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                          | done — Draw tree expanders as Segoe icon chevrons (E87)                                                                                                                                                                                 |
| E86  | After a ✕ close, remaining tabs kept their frozen width until a tab was hovered (owner report): the click's capture cancels leave tracking and the unfreeze did not repaint. `CloseTab` re-arms tracking; unfreeze repaints. Not reproducible by synthetic input; owner confirmed 2026-11-17                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                    | done — Unfreeze tab widths when the mouse leaves (E86)                                                                                                                                                                                  |
| E85  | Bookmarks/Favorites virtual tree drew expanders as text `+` / `-`; now 1 DIP chevrons (`>` collapsed, mirrored in RTL, `v` expanded) like upstream's Explorer TreeView, gray at rest and full text color while hovering the tree. Checked by `ad-hoc-tree-chevrons` (100/200%, Light/Dark)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                      | done — Draw virtual tree expanders as chevrons (E85)                                                                                                                                                                                    |
| E84  | Hovered caption ✕ stopped 2 px short of the outer edge and 1 px short of the top (red fill inset by `kFrameBorderSize` twice); now fills to both edges when not maximized, RTL too, resize hit-testing unchanged. Checked by `ad-hoc-caption-close-edge` (125%/150%, RTL)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                       | done — Fill hovered caption close to window edge (E84)                                                                                                                                                                                  |
| E79  | Light find box was two-tone (`f2` edit, white native ring and button) and the Advanced Settings, Shortcuts, Zoom and palette filters were borderless (E77-2/3); Light keeps the native white edit, filters get the sidebar search border. Checked by `ad-hoc-field-visibility`                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                  | done — Give query fields a visible box (E79)                                                                                                                                                                                            |
| E83  | Floating Find window after a theme switch: its find box went two-tone (Light: `f2` edit in a white ring; Light → Dark: white ring; Dark → Light: dark ring). Now as a fresh window in each theme. Checked by `ad-hoc-field-visibility`                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                          | done — Keep the Find window box one color (E83)                                                                                                                                                                                         |
| E82  | Zoom field text looked close to the border at Light 200%: no defect. Light 100/150/200%: Zoom, Advanced Settings, Shortcuts, palette all 1px border, margins 6/9/12 px, selection at 7/10/13 px, glyph ±1 px; sidebar search text 1–2 px further in                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                             | no defect — Close E82 as no defect                                                                                                                                                                                                      |
| E81  | ≡ menu button hover went lighter in Light (`e3` on strip `d0`) and darker in Dark while tabs and caption buttons went the other way (E77-4, upstream alpha overlay); now `ThemeHoverColorOn` / `ThemeSelectedColorOn` like the caption buttons. Checked by `ad-hoc-menu-button-hover`                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                           | done — Match the menu button hover to the caption (E81)                                                                                                                                                                                 |
| E80  | Caption minimize/maximize/restore glyphs blurred (E77-1, upstream outlines at unsnapped offsets); now filled integer rects with a `max(1, round(dpi / 96))` stroke, same size, crisp at 100/150/200%; ✕ unchanged. Checked by `ad-hoc-caption-glyphs-crisp`                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                     | done — Draw caption glyphs on the pixel grid (E80)                                                                                                                                                                                      |
| E77  | UI polish audit: 15 findings (7 medium, 8 low, no high) across 100/150/200%, 32 themes, hover states, 24 dialogs; audit only, fixes left to the owner                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                           | done — Record the E77 UI polish audit; [results](#e77-ui-polish-audit-2026-11-16)                                                                                                                                                       |
| E76  | Tab ✕ sat 19 px from the tab's right edge at 100% (circle margin plus half the circle, upstream); the circle's outer margin is now 4 DIP, so the gap is 12 px. Hover circle and hit area unchanged; checked by screenshot and `issue-6464`                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                      | done — Move the tab close button toward the edge (E76)                                                                                                                                                                                  |
| E75  | Tab bar "+" looked blurred: 2px anti-aliased strokes at integer coordinates covered 3 rows at 50/100/50% (upstream `98f82c6d6`); now two filled 2px bars, checked by `ad-hoc-tab-plus-crisp`                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                    | done — Draw the tab bar plus on the pixel grid (E75)                                                                                                                                                                                    |
| E74  | Monkey test crash: `--seed 7` crashed at op 296 (`TestCurrentPdf search-first`)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                 | done — Clear find callback on the tab it started (E74); [results](#e74-find-callback-after-tab-switch-2026-11-16)                                                                                                                       |
| E73  | Monkey test form ops reached the form only when its tab was current                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                             | done — Target the form tab in monkey form ops (E73); [results](#e73-monkey-form-targeting-2026-11-16)                                                                                                                                   |
| E72  | `-dbg-control` Quit showed "Unsaved changes" with an uncommitted in-place FreeText or form edit                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                 | done — Commit pending input before Quit discards (E72); [results](#e72-quit-with-pending-input-2026-11-16)                                                                                                                              |
| E71  | Monkey test: seeded random UI operation sequences via `-dbg-control` (crash/hang/ASan)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                          | done — Add seeded monkey test of UI operations (E71); [results](#e71-monkey-test-2026-11-16)                                                                                                                                            |
| E70  | Scheduled full suite 43763953763: ten failing tests (both engines, `issue-6055` MuPDF, `issue-2423` PDFium)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                     | done — Record E70 scheduled-suite triage (E70); [results](#e70-scheduled-suite-failures-2026-11-15)                                                                                                                                     |
| E69  | Push CI 43758848700: `ad-hoc-pdfium-palette-editor` finds the editor loaded after opening the palette                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                           | done — Skip annotation hit tests without annotations (E69); [results](#e69-palette-hit-test-on-the-runner-2026-11-16)                                                                                                                   |
| E68  | Opening the command palette loads the hidden MuPDF editor on PDFium tabs to list annotations (UI thread, file-sized memory)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                     | done — Skip the editor for unannotated PDFs (E68); [results](#e68-annotation-lists-without-the-editor-2026-11-16)                                                                                                                       |
| E64  | Measure virtual-tree rows lazily                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                | done — Measure virtual-tree rows when first shown (E64); [results](#e64-lazy-tree-row-measuring-2026-11-16)                                                                                                                             |
| E65  | Share the file buffer between a PDFium engine and its clones                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                    | done — Share the PDFium file buffer with clones (E65); [results](#e65-shared-file-buffer-2026-11-16)                                                                                                                                    |
| E67  | `ad-hoc-pdfium` auto-link check gets `https://example.com/wrapped/`, not the joined URL; fails before E60 too                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                   | done — Join soft-wrapped URLs in auto-links (E67); [results](#e67-soft-wrapped-urls-2026-11-16)                                                                                                                                         |
| E63  | Query MuPDF links through the probe, not a new open under the lock                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                              | done — Read MuPDF links from the render probe (E63); [results](#e63-mupdf-links-from-the-probe-2026-11-16)                                                                                                                              |
| E62  | Reuse one MuPDF document for MuPDF-route tiles                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                  | done — Draw MuPDF-route tiles from the render probe (E62); [results](#e62-mupdf-route-tiles-from-the-probe-2026-11-16)                                                                                                                  |
| E66  | Keep the themed snapshot document and page between tiles (smart colors)                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                         | done — Keep themed snapshot pages parsed (E66); [results](#e66-themed-snapshot-pages-2026-11-16)                                                                                                                                        |
| E61  | Keep recently used PDFium page handles instead of reparsing per call                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                            | done — Keep recently used PDFium pages parsed (E61); [results](#e61-pdfium-page-handles-2026-11-16)                                                                                                                                     |
| E60  | Read the catalog (open action, layout) once on the loader thread                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                | done — Read the PDF catalog from the render probe (E60); [results](#e60-catalog-read-at-load-2026-11-16)                                                                                                                                |
| E59  | Keep the startup default-app log off the launch path                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                            | done — Log non-default file types off the launch path (E59); [results](#e59-startup-default-app-log-2026-11-16)                                                                                                                         |
| E58  | Open flat outlines in linear time                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                               | done — Count tree children once per item (E58); [results](#e58-flat-outline-open-2026-11-15)                                                                                                                                            |
| E57  | Measure large outlines in the virtual tree                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                      | done — Record E56 and E57 measurements; [results](#e57-large-outlines-in-the-virtual-tree-2026-11-15)                                                                                                                                   |
| E56  | Measure smart-theme tile cost                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                   | done — Record E56 and E57 measurements; [results](#e56-smart-theme-tile-cost-2026-11-15)                                                                                                                                                |
| E55  | Document gPdfiumLock serialization                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                              | done — Document PDFium lock waits (E55); [results](#e55-pdfium-lock-serialization-2026-11-15)                                                                                                                                           |
| E54  | Bound PDFium form value reads                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                   | done — Bound PDFium form value reads (E54); [results](#e54-form-value-reads-2026-11-15)                                                                                                                                                 |
| E53  | Stop re-extracting partial text after an editor failure                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                         | done — Keep partial page text once full text fails (E53); [results](#e53-partial-page-text-2026-11-15)                                                                                                                                  |
| E52  | Keep auto-scroll keys to the document                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                           | done — Keep auto-scroll keys to the document (E52); [results](#e52-auto-scroll-key-target-2026-11-15)                                                                                                                                   |
| E51  | End key capture when focus moves                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                | done — Stop key capture when focus leaves it (E51); [results](#e51-shortcut-key-capture-focus-2026-11-15)                                                                                                                               |
| E50  | Scroll trees on small wheel deltas                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                              | done — Scroll trees on small wheel deltas (E50); [results](#e50-small-tree-wheel-deltas-2026-11-15)                                                                                                                                     |
| E49  | Keep a shortcut's name and toolbar text when its key changes                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                    | done — Keep named shortcuts when their key changes (E49); [results](#e49-named-shortcut-keys-2026-11-15)                                                                                                                                |
| E48  | Keep shortcut dialog changes without a saved file                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                               | done — Apply shortcut changes in memory (E48); [results](#e48-shortcuts-dialog-ok-2026-11-15)                                                                                                                                           |
| E47  | Refresh hidden page thumbnails                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                  | done — Mark hidden page thumbnails stale (E47); [results](#e47-hidden-page-thumbnails-2026-11-15)                                                                                                                                       |
| E46  | Recolor reflowable home thumbnails once                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                         | done — Keep theme-styled ebook thumbnails as drawn (E46); [results](#e46-reflowable-thumbnail-colors-2026-11-15)                                                                                                                        |
| E45  | Navigate once per favorite click                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                | done — Navigate once per favorite click (E45); [results](#e45-favorite-click-navigation-2026-11-15)                                                                                                                                     |
| E44  | Toggle tree nodes on expander clicks without navigating                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                         | done — Toggle tree nodes without selecting them (E44); [results](#e44-tree-expander-click-2026-11-15)                                                                                                                                   |
| E43  | Read PDFium outlines past 4096 items                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                            | done — Read PDFium outlines without an item limit (E43); [results](#e43-pdfium-outline-limit-2026-11-15)                                                                                                                                |
| E42  | Bound retired page text while editing                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                           | done — Reuse unchanged page text after edits (E42); [results](#e42-retired-page-text-2026-11-15)                                                                                                                                        |
| E41  | Keep Vim counts and prefixes across modifier keydowns                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                           | done — Keep Vim counts across modifier keys (E41); [results](#e41-vim-modifier-keys-2026-11-15)                                                                                                                                         |
| E40  | Drop a prepared signature's pending signer on Undo                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                              | done — Undo prepared signatures with their signers (E40); [results](#e40-signature-undo-2026-11-15)                                                                                                                                     |
| E39  | Preserve originals during non-incremental in-place PDF saves                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                    | done — Preserve full PDF saves atomically (E39); [results](#e39-full-pdf-saves-2026-11-15)                                                                                                                                              |

### F. Manual acceptance

The owner removed F1 physical printing and F3 physical keyboard testing from
active work on 2026-11-10. Physical printing and spooler behavior remained
unverified. F3's unverified cases included real Japanese IME, AltGr and dead
keys, hardware key repeat, focus transitions and OS hotkey conflicts.

| ID  | Item                                                                                    | Status                                                                                                                                         |
| --- | --------------------------------------------------------------------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------- |
| F2  | Virtual-tree screen readers, monitor DPI changes, native thumb and real smart-bar hover | done — owner reported all checks OK, 2026-11-09; [results](#virtual-sidebar-acceptance-2026-11-09); build and environment details not provided |

### November 18 review fixes

#### Repository review implementation

The work proceeded in six steps.

1. Preserve image selection across engines.
2. Read the edited page after Apply Redactions.
3. Keep measurement hover responsive under engine contention (E130).
4. Move the acceptance criteria for 14 locally referenced specifications into the tracked backlog.
5. Validate the extracted portable ZIP before CI upload.
6. Use one PDFium pin for dependency retrieval, build identity and log-based checks.

The hidden-desktop Debug image test first returned the wrong bitmap and JPEG
bytes for overlapping images. After matching image placement and paint order,
all six selections passed, including coincident and form-clipped images. The
CMYK, orientation and `issue-6441` checks passed. The Save menu wrote the
original JPEG on both an ordinary page and a page with an applied redaction.

After Apply Redactions, measurement originally snapped to a removed line and
a forced editor page-load failure returned a removed link. The regression now
checks edited geometry, failed element reads, Undo and Redo. It passed on
PDFium and MuPDF, as did `issue-750`. `redact-partial` also passed.

E130 moved hover's snap-point collection off the UI thread and indexed nearest-point
lookups. In the final hidden-desktop Debug sample, UI waits fell from about 800 ms
to 1.4 ms on PDFium and 1.5 ms on MuPDF. For 440,000 points and 200 queries, linear lookup took
464–510 ms and indexed lookup 8.9–11.3 ms across three runs per engine, with
zero differing results. The final E130 test passed on both engines in Debug
and ASan, including a page switch and window close during point collection.
The stationary preview snapped after lock release, and the rotation, trim
and resize checks passed. The ASan redaction Undo test also passed.

The portable ZIP check launched a fresh extraction of the 64-file Debug ZIP,
opened page 1 with PDFium and exited cleanly. Replacing `pdfium.dll` with an
invalid DLL still allowed MuPDF to open the sample, and the check rejected
that archive. Packaging tests also rejected missing runtime or license files.

The pin regression exercised an upgrade with a populated flat cache, concurrent
publication and recovery from a missing header, an altered DLL and a bad archive.
The production pin stayed at `158.0.8111.0`. The existing local archive supplied
the new cache layout offline. Both native probes compiled with the pinned headers.
Quick, Debug and ASan builds passed. The final Debug ZIP passed the extraction
check. Three font-cache samples produced identical pixels with caching off,
cold and warm. Two independent processes repaired the synthetic cache in
three consecutive runs.

#### Earlier fixes

| ID   | Commit                                                     | Verification                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                 |
| ---- | ---------------------------------------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| E131 | `8471a3d26` Keep keyboard link hints during renders (E131) | Both engines recover link hints after activation and scrolling with a busy render or an unprepared page. MuPDF publishes page readiness after text-link extraction and clears the released text pointer before retrying a canceled load. E131 and E128 passed in Debug and ASan, including PDFium with and without its editor.                                                                                                                                                                                               |
| E116 | `723ea95c7` Bound crash reporting and shutdown (E116)      | Debug crash-dump and TTS recovery tests passed. Coverage includes a stalled reporter, a stalled helper with the faulting thread suspended, a missing helper while the loader is held, and restoration of the previous exception filter. The fallback test checks the faulting thread, instruction address and CPU context.                                                                                                                                                                                                   |
| B77  | `7aeb82059` Run SolokPDF unit tests from its build (B77)   | The hidden-desktop Debug unit command passed 106,007 tests. Git status and hashes of all 71 tracked vs2022 files matched before and after.                                                                                                                                                                                                                                                                                                                                                                                   |
| E119 | 2026-11-18 documentation audit                             | Recorded the [MuPDF merge procedure](upstream-merges.md#merging-mupdf-error-handlers) and corrected the scope of [theme refresh and owned-popup handling](architecture.md#ui-と入力). Added the [review criteria](architecture.md#レビューの評価観点) to tracked docs. `lint-fz-catch` and `lint-app-input` passed.                                                                                                                                                                                                          |
| E152 | Win32 and shared lint scope                                | `lint-fz-catch` prunes `src/ng` before recursion. `lint-control-ids` compares Win32 and its test client in SolokPDF runs. `-ng` and macOS runs also compare the ng tables. An isolated fixture failed on ng-only violations before the change and passed after it. Shared raw catches and Win32 wire-ID mismatches still fail. Both lints passed on the checkout.                                                                                                                                                            |
| E115 | MuPDF context logging                                      | All app contexts use `NewMupdfContext`, including image/icon decoders, the document engine, PDFium render probes and the auxiliary geometry, theme, export and inspection paths. The document and image clone sites inherit both callbacks. The lint rejects direct creation. The probe's warning and error reached stderr only before the change. Both reached the app log afterward and 105,843 Debug assertions passed. The theme-cancel fixture passed for theme conversion and uncolored pattern strokes.               |
| E134 | Annotation edit lock waits                                 | Color and contents updates waited about 3.35 s each for the parked render to expire before the change. Afterward they took 16–22 ms, canceled the render, and redrew on both engines. Edit lock acquisition handles the direct MuPDF engine and PDFium's MuPDF editor. The parked-render action and form Tab tests, cross-window PDFium contention, `annot-undo-one-step`, and `pdf-edit-toolbar-interaction` also passed in Debug. `form-text-cache` covered form edits and Undo/Redo on both engines. E128 passed in ASan. |
| E132 | Typed hover results                                        | Win32 display and citation hover return an explicit result whose value is available after a successful read. Shared engine internals still use their wait mode. Compiler probes rejected a hover result at an action call and detected a discarded read status. Both engines passed E120, E123, E128 and `form-text-cache` in Debug, and E128 and E131 in ASan.                                                                                                                                                              |
| E129 | Nonblocking citation previews                              | The show timer reads the hover cache and retries while extraction runs on a worker. The hover and tab-lifetime checks passed on both engines in Debug and ASan. See the [timings and failure test](#e129-citation-preview).                                                                                                                                                                                                                                                                                                  |

## Hosted validation and status review (2026-11-18)

At `4751ec07a`, the Debug build, cache migration, unit tests and feature
tests passed. Release built, opened a PDF with PDFium from the extracted
portable ZIP and uploaded the artifact. Job and step results were available.
[Debug job](https://github.com/elle-et-noire/solokpdf/actions/runs/44310309155/job/134822409345)
[Release job](https://github.com/elle-et-noire/solokpdf/actions/runs/44310309155/job/134822409704)

At `f2a55e754`, the E128 link click during another window's PDFium render
stayed on page 1. The portable ZIP check also failed before the upload step.
`4751ec07a` sets the test cursor before the click, injects a stray move to
check that the press survives, and resolves Windows' short TEMP path before
extraction. Both checks passed on the next hosted run.
[Earlier run](https://github.com/elle-et-noire/solokpdf/actions/runs/44304399388)

The last scheduled full suite failed nine tests per engine at `b12535517`.
E70 records fixes and targeted rechecks at `e6c106699`. The November 16 manual
dispatches both built Debug at `542cc4098` and failed in `Run tests` with an empty
test filter. Both jobs uploaded their test output.
[E70 record](#e70-scheduled-suite-failures-2026-11-15)

| Run                                                                                                | Engine | Result                                                                                                                                                         |
| -------------------------------------------------------------------------------------------------- | ------ | -------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| [43835410857](https://github.com/elle-et-noire/solokpdf/actions/runs/43835410857/job/133190682159) | PDFium | 1 of 622 failed, 13 excluded. `selection-noop-colors` expected an annotation editor in its PDFium case and got `editor=none`.                                  |
| [43835416476](https://github.com/elle-et-noire/solokpdf/actions/runs/43835416476/job/133190699941) | MuPDF  | 2 of 625 failed, 10 excluded. The PDFium case of `selection-noop-colors` also got `editor=none`. `tts-engine-crash-recovery` hit the five-minute test timeout. |

The latest scheduled ASan run passed at `1ffb2fae1`, before the repository-review
changes. D15 tracks verification on the current code.
[ASan run](https://github.com/elle-et-noire/solokpdf/actions/runs/44203231694)

The current Debug build passed `selection-noop-colors` and
`tts-engine-crash-recovery` individually on the hidden desktop. TTS also
passed with `SOLOKPDF_ENGINE=mupdf`. `8223cc79a` already made the selection
test load the annotation editor explicitly.

### E150 modal restore and E151 navigation

- Run 44274089888 captured the style-write case. The simulated handoff
  destroyed its stand-in, leaving no foreground window. Windows then activated
  the restored frame. [Run](https://github.com/elle-et-noire/solokpdf/actions/runs/44274089888)
- Run 44278206810 passed all Run PDF Script handoffs with another process in
  the foreground. Add Favorite still used the stand-in and failed.
  [Run](https://github.com/elle-et-noire/solokpdf/actions/runs/44278206810)
- At `e415e93a4` the external-foreground check covered all three modal dialogs
  and the full anchored-popup test passed. The E144 test failed separately
  after activating the frame and clearing focus. Neither Markdown nor CHM
  reported a page-c request. Both navigation checks had passed in the two
  preceding runs. The latest regular run passed the feature suite.
  The cause of the missed requests remains open (E151).
  [Run](https://github.com/elle-et-noire/solokpdf/actions/runs/44280943472)

If E150 recurs, trace the foreground HWND and process separately from the
thread-local active window and focus. Check that restore leaves the other
process in the foreground and that the reactivating click reaches its target.

Both layouts of the E98 test and the E144 focus test passed locally on the
hidden desktop. The Run PDF Script fixture exercises example selection while
the dialog is hidden, where the code skips the top-level redraw toggle. A
separate test sends the top-level redraw and style messages directly.

The E151 trace now records Next Page command receipt, logical page changes,
browser navigation and served URLs alongside foreground, activation and focus.
The instrumented E144 case passed in `rightHalf` with both engine settings and
in `workArea`. The browser requested page c after reaching logical page 3,
and each frame regained focus. The hosted failure still needs a trace from the
interactive desktop.

### Backlog follow-up (2026-11-19)

- **D15.** The latest hosted full and ASan results are still the runs above.
  At `039e4ec60`, the regular CI Debug build and unit tests passed, feature
  tests failed, and Release passed. The failed cases were the E128 PDFium
  link menu (E155) and the E144 CHM page transition (E151).
  GitHub still reports `039e4ec60` as the latest regular CI revision.
  It has no run for the local E151 fix.
  [Run 44469257975](https://github.com/elle-et-noire/solokpdf/actions/runs/44469257975)
- **E155.** The hosted failure lists no menu items. The log omits the
  delivery result and popup handle. The test artifact requires GitHub
  authentication to download, so the available log cannot establish where
  the menu path stopped.
  [Run 44469257975](https://github.com/elle-et-noire/solokpdf/actions/runs/44469257975)
- **E151.** In run 44469257975, CHM reached logical page 2 and served page b.
  A late successful completion for page a then reset the page to 1. The next
  command requested b again. Run 44284454164 also timed out on CHM page c.
  Replaying that callback locally reset both Markdown and CHM to page 1 and
  prevented the next command from reaching c. WebView2 document views now
  discard completions for older navigation IDs. In Debug, both formats kept
  page b during the replay, then served c and restored frame focus in both
  hidden layouts with both engine settings. The test also saves navigation
  traces in the CI failure artifact. The fixed revision awaits hosted CI.
  [Trace run](https://github.com/elle-et-noire/solokpdf/actions/runs/44469257975)
  [Earlier run](https://github.com/elle-et-noire/solokpdf/actions/runs/44284454164)
- **E133.** A click during a parked cold MuPDF display-list build waited
  10,002 ms and the park expired. With the tile's cookie passed into the build,
  the click took 18 ms in Debug and 29 ms in ASan. The build cancelled and
  the missing tile rendered again. The rest of `ad-hoc-e128-busy-render`
  passed in both builds. The timing measures the injected cancellation
  boundary. MuPDF's interval between checks during page processing varies.
- **E133 background renders.** A 10-second hold in the sidebar thumbnail,
  citation preview or single Home cover delayed the action until expiry on both
  engines. These renders now use the engine's cancellation cookie and retry
  unfinished work. `ad-hoc-e128-busy-render` verified the four sidebar pages,
  the citation popup and the saved Home PNG without further input.

  | Action during render  | Debug PDFium / MuPDF | ASan PDFium / MuPDF |
  | --------------------- | -------------------- | ------------------- |
  | Sidebar click         | 11 / 8 ms            | 21 / 8 ms           |
  | Citation context menu | 163 / 163 ms         | 327 / 245 ms        |
  | Home cover click      | 31 / 19 ms           | 33 / 25 ms          |

  Menu timings include the test's window poll. The remaining lock producers are
  tracked in the [lock inventory](limitations.md#engine-contention-e133).
  Debug also passed `sidebar-thumbnails`, `ad-hoc-pdfium-thumb-theme`,
  `ad-hoc-e120-busy-hover` and `issue-6252`.

- **E133 bulk Home regeneration.** A parked PDFium cover held the click for
  9,932 ms until the park expired. The worker now cancels via the render cookie
  and retries the cover after the UI action. Both covers saved without further
  input. The click took 6 ms in Debug and 31 ms in ASan. MuPDF kept rendering its
  separate document while the click took 3 ms in Debug and 6 ms in ASan.
  Debug passed `ad-hoc-e128-busy-render` and `issue-5817`. ASan passed
  `ad-hoc-e128-busy-render --bulk-home-only` on both engines.

- **E117.** The simulated click on the selection toolbar ran Copy and
  wrongly made the toolbar active. The input helper now moves the test
  cursor, verifies the client hit and honors `WM_MOUSEACTIVATE`. In both
  hidden layouts, Copy reached the toolbar and left activation with the
  other window. The canvas and page-box reactivation cases also passed.
  The Go to page modal restored its geometry and focus in both minimize
  orders in both layouts. A reactivating click also reached the restored page edit
  and collapsed its text selection in both layouts. The real-foreground branch
  awaits hosted Windows.
- **E112.** Moving the toolbar alone by 40 pixels left the find bar at its
  previous position. The anchor layer now watches the toolbar's position and
  visibility. `ad-hoc-e98-anchored-popups` passed in both hidden layouts in
  Debug and in `workArea` in ASan. The find bar followed the move,
  used frame placement while the toolbar was hidden, and returned to the
  search button when the toolbar reappeared. The bar kept its position through
  zoom, page scrolling and continuous view changes in both hidden layouts in
  Debug. Dismissal counts and placement timing remain open.

### Backlog verification (2026-11-20)

- **D15 and E151.** Hosted CI at `8d2acf324` passed Release, the Debug build
  and unit tests, and 118 of 119 Debug feature tests. Markdown and CHM both
  navigated through page c in `ad-hoc-e144-focus-restores`. The only failure
  was the E117 Go to page edit selection check. The hosted full and ASan runs
  listed above still cover older revisions.
  [Run 44538783397](https://github.com/elle-et-noire/solokpdf/actions/runs/44538783397)
- **E112.** Opening the next PDF in the same tab previously left the compact
  find bar visible. The test now records one hide in both Debug layouts and in
  ASan `workArea`. In each Debug layout, 33 scroll commands made zero find bar
  placements. The 11 placements measured per layout during the surrounding
  geometry checks took 0.023–1.457 ms.
- **E117.** The hosted log showed `DelayedEditSelectAll` after activation.
  The edit can select all when it regains focus. The revised regression checks
  focus in the page edit and uses a reactivating button click to navigate to
  the requested page. It passed in both Debug layouts, including a repeat in
  `workArea`, and in ASan `workArea`. The revised test awaits hosted Windows.
- **E118.** Styled buttons now resolve colors from their host surface, style
  and enabled state. Selected native controls use the Main surface selection
  color. The compact find bar refreshes through `WindowBase` with its window,
  input and anchor intact. The unit tests, `theme-open-windows`,
  `control-color-roles`, `find-ui-state` and `find-bar-dpi` passed in Debug.
  Before and after PNGs for Change Theme and Command Palette matched byte for
  byte in both Light and Dark. Other main-window parts still use explicit refresh calls.
- **E133.** An injected pause at the PDFium widget draw boundary held a form
  click for 974–987 ms in Debug (1,000 ms hold) and 3,985 ms in ASan (4,000 ms
  hold). The click opened the correct editor, the render saw cancellation at
  the boundary, and the visible tiles recovered. The injected pause measures
  the boundary, while the native call duration varies.
- **E154.** Theme cycling previously replaced a visible zoom notification.
  The notification layer now closes one visible target on Esc and preserves
  replacement within each group. Debug verified zoom replacement, theme
  cycling in both directions, Find before page information, one dismissal per
  key press, page-info state, another window and a hidden tab. The stack and
  window/tab cases also passed in ASan.
- **E155.** At `8d2acf324` the parked-render PDFium menu contained Copy Link
  Address and the test reported 976 ms. The earlier failure artifact lacked
  command and popup details. The regression now limits popup lookup to the
  app's process and saves the command, popup owner and menu listing. The
  PDFium ASan trace shows `WM_CONTEXTMENU`, the frame passed to `TrackPopupMenu`,
  a popup from the app's process with no `GW_OWNER`, and Copy Link Address.
  The new trace awaits hosted Windows.
  [Passing run](https://github.com/elle-et-noire/solokpdf/actions/runs/44538783397)
  [Failed run](https://github.com/elle-et-noire/solokpdf/actions/runs/44469257975)

### Backlog follow-up (2026-11-20)

- **D15.** Hosted CI still ends at `8d2acf324`. The Go to page and menu
  diagnostics are in local commit `dbcbc7350`. The latest full runs cover
  `542cc4098` and the latest ASan run covers `1ffb2fae1`.
  [PDFium full](https://github.com/elle-et-noire/solokpdf/actions/runs/43835410857)
  [MuPDF full](https://github.com/elle-et-noire/solokpdf/actions/runs/43835416476)
  [ASan](https://github.com/elle-et-noire/solokpdf/actions/runs/44203231694)
- **E117.** The Go to page edit and button received reactivating clicks in
  both hidden desktop layouts in Debug and in `workArea` in ASan. The
  separate-process foreground check awaits hosted Windows.
- **E118.** The main toolbar, selection and annotation popups, AI panel, Home
  search edit, sidebar and layered scrollbars register their own theme refresh.
  Destroying the HWND removes the registration. The main window updates the
  frame and its splitters. A settings reload still refreshes the sidebar colors
  when the selected theme is unchanged. The targeted Debug checks passed for
  open windows, color roles, overlay and bookmark scrollbars, bookmark hover,
  favorites, Home and external settings reload, Find and annotation toolbars.
  Open window and overlay scrollbar checks also passed in ASan.
- **E133.** With a 1,000 ms text prefetch hold, the link click took about 1 s on
  both engines. It reached page 2 and the worker published the expected text.
  With a 2,000 ms print band hold, the PDFium click took 1,939–1,963 ms and the
  MuPDF click took 8–14 ms. Both workers painted ink in memory. ASan measured
  3,994–4,010 ms for prefetch with a 4,000 ms hold. With an 8,000 ms print
  hold, the click took 7,957 ms on PDFium and 14 ms on MuPDF.
  The 20 atomic-save cases and both engines' print-close cases passed in
  Debug and ASan. Annotation saves and snapshots of the live document serialize
  on the UI thread. Timing an actual PDF write and verifying input queued
  behind it remain open.
- **E155.** The link menu showed Copy Link Address on both engines on the
  hidden desktop in Debug and ASan. The new diagnostics await a hosted run.

### Hosted backlog verification (2026-11-20)

- **E155.** At `962e827b4`, hosted `ad-hoc-e128-busy-render` passed. The
  artifacts contain Copy Link Address in the menu and record its process ID,
  popup, command and timestamps. The menu took 1,137 ms on PDFium and 163 ms
  on MuPDF. [Run 44560012960](https://github.com/elle-et-noire/solokpdf/actions/runs/44560012960)
- **E117.** The same run passed the Go to page edit and button reactivation
  and the owned dialog cases with a separate process in the foreground. Two
  Debug runs of the popup test on a hidden desktop in `workArea` also passed.
- **E125.** The only failure in the 119 feature tests was the annotation
  toolbar still visible at `433,232` after Page Down in a `1024x720` window.
  Suspending canvas redraw reproduced it locally with page 2 already active.
  The toolbar now follows viewport updates. The regression checks that Page
  Down hides it before the next paint and that returning to page 1 restores
  the click position. Both Debug engines passed at `1024x720`, as did
  `issue-6111` and `pdf-edit-toolbar-interaction`. The full popup test passed
  in Debug `workArea`. The annotation case passed in ASan `workArea` on both
  engines. Hosted verification of the fix remains open.
- **D15.** The same run passed Release, the portable ZIP smoke test, the
  Debug build and unit tests. The most recent full Debug runs still cover
  `542cc4098`, and the most recent ASan run covers `1ffb2fae1`.

### Hosted verification at `6c8946da4`

- **E125 complete.** The hosted Debug feature step passed on Windows. It runs
  `ad-hoc-e98-anchored-popups` in `workArea` with the default PDFium engine.
  The annotation toolbar case checks that Page Down hides the toolbar while
  canvas redraw is suspended and that returning to page 1 restores its
  click position. The job log reports the E125 case and all 119 feature tests passed.
  [Debug job](https://github.com/elle-et-noire/solokpdf/actions/runs/44584401119/job/135773311875)
- **D15 open.** Regular CI at this revision passed both builds, the portable
  ZIP smoke test, and the Debug unit and feature steps. The full Debug and
  ASan workflows have no runs at this revision. The latest results and full
  suite exclusions are in the [November 18 record](#hosted-validation-and-status-review-2026-11-18).
  [Regular CI](https://github.com/elle-et-noire/solokpdf/actions/runs/44584401119)

### D15 hosted verification at `c1f07fea0` (2026-11-20)

All three manual runs use `c1f07fea0`, which changes only documentation
since the passing regular CI run at `6c8946da4`.
[Regular CI](https://github.com/elle-et-noire/solokpdf/actions/runs/44584401119)

| Check         | Result                                                                                                                                                                                                                                     |
| ------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| Debug, PDFium | Build passed. 36 of 627 tests failed, including 34 process detections. The suite excluded 13 tests and took 23m 13.3s. [Run 44597677524](https://github.com/elle-et-noire/solokpdf/actions/runs/44597677524/job/135820290607)              |
| Debug, MuPDF  | Build passed. 51 of 630 tests failed, including 49 process detections. The suite excluded 10 tests and took 23m 53.0s. [Run 44597684214](https://github.com/elle-et-noire/solokpdf/actions/runs/44597684214/job/135820309413)              |
| ASan          | Build, atomic PDF save and shutdown, tree lifetime and PDFium fallback passed. The prebuilt PDFium DLL has no ASan instrumentation. [Run 44597692905](https://github.com/elle-et-noire/solokpdf/actions/runs/44597692905/job/135820340445) |

Both engines failed `issue-6151` with 20,943 gray pixels in the initial
125% capture and `issue-6194` because the annotation never entered the
hover state. The other failures were `left app process(es)` reports from
the runner's PID snapshots. The reports give the PID and test name. How
long each process stayed alive remains unknown. Both runs uploaded failure
artifacts. `selection-noop-colors` and `tts-engine-crash-recovery`, which
failed in the November 16 runs, passed on both engines.

Both runs excluded `issue-6279`, `issue-2254`, `issue-6323`, `issue-6025`,
`issue-4967`, `issue-5065`, `issue-5353`, `print-auto-rotate`, `issue-6150`,
and `issue-5040`. PDFium also excluded `issue-5937`, `issue-3731`, and
`issue-6361`. See the [runner](../../tests/run-github-ci.ts) for the reasons.

### D15 targeted rechecks (2026-11-20)

- The gray pixels in `issue-6151` followed the overlay scrollbars.
  With a 1024×720 window, hiding the bars yielded zero gray pixels at every
  zoom, rotation and margin-trimming step. The test now hides scrollbars
  for its tile capture.
- In `issue-6194`, queuing a mouse move away from the annotation before
  reading its hover state reproduced the hosted failure. The test now sets
  the app-local cursor before sending each move. The hover assertions passed
  with the extra move queued.
- Both tests passed three individual hidden-desktop Debug runs per engine.
  They run directly after `issue-5978` in the suite.
- One of 32 instrumented `issue-6144` runs reported a different PID after
  the test's app had exited. A follow-up identified the extra process by its
  parent PID and `-crash-dump-helper` argument. The helper exited within
  30 ms of parent cleanup in the probe. The runner now gives new app PIDs
  one 250 ms deadline. The delayed-exit probe failed with zero wait and
  passed with the deadline. An app deliberately left running still failed.
  After the change, `issue-6144` passed 32 MuPDF runs and eight PDFium runs
  through the CI runner on the hidden desktop.

D15 remains open for hosted verification of these changes.

### D15 regular CI follow-up at `1a2d483c7` (2026-11-20)

The Debug build and unit tests passed. Release built and passed the extracted
ZIP smoke test. The Debug feature step passed 117 of 119 tests.
[Regular CI](https://github.com/elle-et-noire/solokpdf/actions/runs/44612148249)

- `ad-hoc-e98-anchored-popups` lost the annotation toolbar before Page Down.
  `WM_SETREDRAW` can clear the canvas's `WS_VISIBLE` flag while a popup sync
  is pending. The test now sends Page Down and samples the toolbar in the
  same UI request, before the queued canvas repaint.
- `ad-hoc-pdfium-review` received `kind=none` at a comment. Holding the
  PDFium lock reproduced that result. The element probe now reports a busy
  lookup, and the test retries that result after confirming it under lock.

The Debug build and hover lookup lint passed locally. On the hidden desktop,
the popup test passed three times per engine in `workArea`. Its annotation
case also passed in `rightHalf` and at 1024×720 on both engines. The PDFium
review test passed three runs with the final lock contention check.

The previous D15 fixes passed hosted Debug at `1a2d483c7`. Both engines ran
`issue-6151`, `issue-6194` and `issue-6144` at 1024×720 without a process leak
report. Same-revision full Debug and ASan verification remains open.
[PDFium run](https://github.com/elle-et-noire/solokpdf/actions/runs/44629587531) ·
[MuPDF run](https://github.com/elle-et-noire/solokpdf/actions/runs/44629592648)

### D15 regular CI at `fd669ab17` (2026-11-20)

The Debug build, unit tests and feature tests passed after the popup and PDFium
review fixes. Release built and passed the extracted ZIP smoke test. GitHub
Actions uploaded `SolokPDF-experimental-x64`. The most recent complete hosted
Debug suites and ASan still cover `c1f07fea0`.
[Regular CI](https://github.com/elle-et-noire/solokpdf/actions/runs/44633456280)

### D15 hosted verification at `82f8882c1` (2026-11-20)

| Check         | Result                                                                                                                                                              |
| ------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Debug, PDFium | 626 of 627 passed. `issue-6167` opened six rows where the test expected nine. [Run 44704796601](https://github.com/elle-et-noire/solokpdf/actions/runs/44704796601) |
| Debug, MuPDF  | All 630 passed. [Run 44704821895](https://github.com/elle-et-noire/solokpdf/actions/runs/44704821895)                                                               |
| ASan          | Save/shutdown, tree lifetime and PDFium fallback passed. [Run 44704820223](https://github.com/elle-et-noire/solokpdf/actions/runs/44704820223)                      |

The full runs used the same 13 PDFium and 10 MuPDF exclusions as
[the previous pair](#d15-hosted-verification-at-c1f07fea0-2026-11-20).
The local Debug reproduction showed that the separate select and key messages
could expand the wrong root after a tab switch. The test now clicks the target
root's expander and checks the restored grandchild. It passed 20 Debug runs
per engine through the CI test runner on the hidden desktop.

### D15 hosted verification at `3a2c34ac0` (2026-11-20)

| Check         | Result                                                                                                                                                                                                     |
| ------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Debug, PDFium | 626 of 627 passed. `issue-6140` timed out with `scrollY=-1` on the Unicode filename in WebView2. [Run 44740526224](https://github.com/elle-et-noire/solokpdf/actions/runs/44740526224)                     |
| Debug, MuPDF  | All 630 passed. [Run 44740531079](https://github.com/elle-et-noire/solokpdf/actions/runs/44740531079)                                                                                                      |
| ASan          | Build, save/shutdown, tree lifetime and PDFium fallback passed. The prebuilt PDFium DLL has no ASan instrumentation. [Run 44740536377](https://github.com/elle-et-noire/solokpdf/actions/runs/44740536377) |

Both Debug runs passed `issue-6167` and used the same 13 PDFium and 10
MuPDF [runner exclusions](#d15-hosted-verification-at-c1f07fea0-2026-11-20).
The logs also show runtime skips for unavailable IME, manual, fixtures and
mutool, and ng-only cases.

A filtered PDFium rerun reproduced the same timeout.
[Run 44745923799](https://github.com/elle-et-noire/solokpdf/actions/runs/44745923799)

At 1024×720 on the hidden desktop, the first WebView2 tab still reported
`scrollY=-1` when the test was about to request the TOC jump. The test now
waits for the tab's initial scroll report, as `issue-5842` does, before
requesting the heading. The 1024×720 check then passed, as did four filtered
Debug runs per engine.

### D15 hosted verification at `114a39233` (2026-11-20)

| Check         | Result                                                                                                                                                                                                     |
| ------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Debug, PDFium | All 627 passed in 28m 46.9s. [Run 44747903044](https://github.com/elle-et-noire/solokpdf/actions/runs/44747903044)                                                                                         |
| Debug, MuPDF  | All 630 passed in 29m 1.8s. [Run 44746803954](https://github.com/elle-et-noire/solokpdf/actions/runs/44746803954)                                                                                          |
| ASan          | Build, save/shutdown, tree lifetime and PDFium fallback passed. The prebuilt PDFium DLL has no ASan instrumentation. [Run 44746808978](https://github.com/elle-et-noire/solokpdf/actions/runs/44746808978) |

Both Debug runs used an empty `tests` input and matched the previous
[runner exclusions and runtime skips](#d15-hosted-verification-at-3a2c34ac0-2026-11-20).
`issue-6140` and `issue-6167` passed on both engines. D15 is complete.

### E133 input queued behind a PDF write

The two-page fixture queues Page Down at the write boundary while the UI
thread holds the document lock. All four cases saved the edited annotation
and reached page 2 in Debug and ASan. Measured write times exclude the test
pause and the in-place reload. The full copy includes atomic publication.

| Engine | Debug incremental | Debug copy | ASan incremental | ASan copy |
| ------ | ----------------- | ---------- | ---------------- | --------- |
| PDFium | 6.374 ms          | 7.221 ms   | 6.677 ms         | 7.652 ms  |
| MuPDF  | 6.205 ms          | 6.037 ms   | 5.892 ms         | 7.695 ms  |

The final combined change passed again, measuring 6.4–8.8 ms per write.
All 20 existing `atomic-pdf-save` cases also passed in both builds.
[Test procedure](testing.md#pending-input-and-failed-saves-sol1sol3-e39)

### E125 annotation toolbar position

Scrolling away and back moved the toolbar 126 pixels left of the original
click. Switching tabs cleared the selection. The tab now retains the selection
and its page-coordinate click. The toolbar uses that position again when it
reappears. A different selection uses its own bounds.
`ad-hoc-e98-anchored-popups --annotation-anchor-only` passed on both engines in
both Debug layouts and in ASan `workArea`. `pdf-edit-toolbar-interaction` passed
on both engines in Debug.

### E126 Home keyboard tooltip

The keyboard selection stayed visible after restore, but its tooltip remained
hidden. Home now restores the tooltip for the same selection while its frame is
active. A changed selection discards the old tooltip. Minimize clears the
hovered entry so the next mouse movement can show its tooltip again.
`ad-hoc-e98-anchored-popups --home-tip-only` passed in both Debug layouts,
including both minimize orders, selection change and cursor leave.
`ad-hoc-e88-home-focus-hover` also passed in Debug.

### E129 citation preview

With a cold destination and its engine lock held, the old show timer waited
for release. In the hidden-desktop Debug test the updated timer returned in
0.1 ms on PDFium and 0.5 ms on MuPDF. The 50-page plain-text case displayed
54 ms and 81 ms after the reference appeared in the text cache, respectively.
The run kept the PDFium editor unloaded and showed no stale popup after tab
switch or document close with extraction pending. A unit fixture confirmed
that a failed background extraction is terminal until the cache is invalidated.
ASan passed both engines with the standard slow-build timeout multiplier.
The popup appeared 55 ms and 54 ms after the reference was observed in the
cache on PDFium and MuPDF, respectively. The final Debug unit run passed
105,991 assertions.

### Popup and theme baselines

The current hidden-desktop Debug run passed `ad-hoc-e98-anchored-popups` in
`rightHalf` and `workArea`, including the separate Run PDF Script example
selection, redraw and style-write cases. `theme-open-windows` and
`control-color-roles` passed as the baseline for E118.

### E135 link-menu latency

One action took 1,938 ms. Two hidden-desktop Debug series of 30 attempts per
engine passed all 120 attempts. In the instrumented series, median, 95th
percentile and maximum were 82/83/166 ms on PDFium and 82/83/163 ms on
MuPDF, including the test's 80 ms poll. Observed lock waits were at most
16 ms at roughly 16 ms clock resolution. The outlier's cause remains unknown.
If it recurs, trace action dispatch, render cancellation, lock acquisition
and menu construction. Reproduce the delay before tightening the timing bound.

## SOL1–SOL3 corrections (2026-11-11)

Implemented on `4d68e2f69` after the independent review; not committed.
Windows save/reload/close now commits target input before inspecting dirty state.
PDFium source copies and Merge stage beside the destination before replacing it.
Print-close confirmation checks the owner again after modal reentry; Exit checks
its window snapshot before closing.

The [correction record](archive/full-review-sol-results.md#sol1sol3-修正検証2026-11-11)
and [evidence](data/sol-review-fixes-2026-11-11.json) preserve initial failures,
final Debug/ASan results and limits. The corrections were committed in
`febc58f07`. New targeted tests cover 56 pending-input,
14 save-failure and six print-confirmation cases. Existing reload, cache, source
lifetime, Merge and dialog-reentry tests passed. Shared-file unit tests passed
in Debug/ASan; ng Windows Debug test_util compiled without running it.

A separate intermittent ASan shutdown failure remains open as E38. Native exit
`0xC0000409` and a debugger stack place the failure in the MSCTF/ASan heap path
during OS DLL shutdown. Its root cause is unconfirmed. Passing retries do not
cancel the failed observations; no suppression or exit-code exemption was added.
No local Release build, full GUI suite or commit was run.

## E38 shutdown investigation (2026-11-11)

SOL1–SOL3 were committed as `febc58f07`.
E38's [follow-up](asan-shutdown.md) resolves the native stack with Microsoft
PDBs and preserves an independent EXE/DLL probe. The installed MSVC ASan runtime
bypasses allocation ownership during process termination; the probe's ASan-owned
block then fails reallocation through the original Windows heap function.
Explicit DLL unload and non-ASan controls succeed. Legacy hooks do not correct
this path. E38 remains open pending a runtime correction; no product workaround
or failure exemption was added.

## E38 runtime correction (2026-11-11)

SolokPDF ASan builds now pin Microsoft's `14.52.37029` compiler, CRT and runtime
packages in `.work/msvc-asan`, verifying catalog SHA-256 digests. The installed
Visual Studio is unchanged. MSBuild and runtime staging use the same tools;
Dav1d's Clang-only preprocessor check was made compatible with the new MSVC.

The independent probe passes with ASan `19.52.37029.0` and fails with installed
`19.51.36256.0`: three runs per runtime, legacy-hook setting and plain/ASan mode.
The replacement preserves data, zeros the extension and detects the negative
heap-overflow test. Debug ASan `atomic-pdf-save` passed the original shutdown
case 40 times and all 14 save cases. The ASan workflow now runs that test.
No local Release build, full suite, suppression or exit exemption was added.
Hosted run [43725820411](https://github.com/elle-et-noire/solokpdf/actions/runs/43725820411) passed it at
`1ed7b7f33` with the pinned toolset (2026-11-15).
[Details](asan-shutdown.md), [evidence](data/e38-correction-2026-11-11.json).

## E39 full PDF saves (2026-11-15)

Commit subject: `Preserve full PDF saves atomically (E39)`.
The pre-fix Debug regression applied redactions to a generated 33 MiB PDFium
PDF, injected a partial-output failure and failed: the original bytes were gone.

Full MuPDF outputs now stage beside the destination, close and flush, then
publish through the atomic file helper. In-place full saves retain the editor's
input bytes before publication. Windows replacement preserves open readers;
a backup protects the original if replacement fails partway through. If even
restoring that backup fails, it is retained and its path is logged.
Incremental saves and the from-memory append path are unchanged. No vendored
MuPDF changes or PDFium rendering changes were needed.

The caller audit also covered `EngineMupdfSaveCopy`, Merge, EPUB conversion,
image collections and OFD conversion. These full-rewrite callers now stage
output; EPUB conversion no longer deletes an existing destination
when conversion fails.

Final local Debug checks ran outside the sandbox on hidden desktops:

- `ad-hoc-pdfium-full-save`: all four engine/size cases passed. Both failures
  preserve original bytes, report failure and keep edits dirty; retry, reopened
  redacted text, another page and a second edit/save pass. The small PDFium
  case is registered in SolokPDF CI. App caches live below a separate fixture
  directory so they are not mistaken for staged outputs.
- `atomic-pdf-save`: 20/20 cases passed, including full copies with pending
  annotations on both engines, existing-output preservation and temp cleanup.
- `redact-partial`, `redact-no-journal`, `ad-hoc-pdfium-redactions` and
  `ad-hoc-pdfium-redaction-undo`: passed their built-in cases for both engines.
- `annot-undo-one-step`, `convert-epub-to-pdf`, `issue-1930` and the
  `Square-save` case of `pending-document-input`: passed once per engine.
- `issue-1909`: passed, including OFD-to-PDF conversion. The writer must be
  dropped after closing it and before flushing/publishing its output.
- Debug unit tests: 105124 passed, including replacement while a reader keeps
  reading the original bytes. `solok-build.ts -dbg` and final quick builds passed.

No local Release build, ASan run, ng build, full GUI suite or hosted CI run was performed.

## E40 signature undo (2026-11-15)

Commit subject: `Undo prepared signatures with their signers (E40)`.
`tests/sign-undo.ts` failed before the fix on both engines: after signing and
Undo, the pending signer remained and the signature widget, `/V` and SigFlags
stayed in the document. A pending signature makes MuPDF start a new increment,
so `pdf_undo` swapped the step's objects into it instead of reverting them.

Undo now forbids new increments while it runs, drops pending signers whose field
lost `/V`, and drops an increment Undo emptied (`solok-0023`); otherwise an
incremental save after undoing every edit made after signing wrote nothing, not
even the signature. Redo of a prepared signature is unavailable, since its
signer is gone. Undo of a signature that was already saved stays unavailable.

Checks (Debug, hidden desktop): `sign-undo` (both engines; new and existing
fields; Undo, blocked Redo, edit, save and re-sign; Undo through a later edit;
save after an undone later edit), `sign-rollback`, `ad-hoc-sign-document`,
`ad-hoc-pdfium-signing`, `annot-undo-one-step` and
`ad-hoc-pdfium-redaction-undo`. Without the increment flag or the empty
increment drop, `sign-undo` fails. No ASan, Release, ng or hosted CI run.

## E41 Vim modifier keys (2026-11-15)

Commit subject: `Keep Vim counts across modifier keys (E41)`.
Shift and Ctrl send keydowns of their own. The Vim prefix branch consumed them
and cleared the prefix, the Ctrl branch took the count, and unhandled keydowns
cleared the count, so `5` Shift+G went to the last page and `g` Shift+T was
not `gT`. Vim key handling now ignores modifier keydowns.

`ad-hoc-vim-keys` now posts Shift and Ctrl keydowns after a count and after
`g`; it failed before the fix and passes after. `keyboard-input-targets`,
`keyboard-ime` and `issue-6169` pass. Debug, hidden desktop; no ASan or hosted CI run.

## E42 retired page text (2026-11-15)

Commit subject: `Reuse unchanged page text after edits (E42)`.
An annotation edit bumps the editor's text generation, and a PDFium tab then
invalidates every cached page. Invalidated text must outlive its readers, so it
was kept until the engine closed: search all, edit, search again added a copy
of every page's text per edit. The cache now keeps a page's invalidated text
and reuses it when extraction gives identical text and boxes; only text that
changed is retired.

The new `EngineBase_UnitTestTextReuse` failed before the fix (Debug unit tests
then passed: 105292). `form-text-cache`, `ad-hoc-pdfium-try-reads`,
`ad-hoc-pdfium-redaction-undo` and `redact-partial` pass. Debug, hidden
desktop; no ASan or hosted CI run.

## E43 PDFium outline limit (2026-11-15)

Commit subject: `Read PDFium outlines without an item limit (E43)`.
PDFium tabs stopped reading bookmarks after 4096 items, a budget that guarded
against outlines linking back to an earlier item. The outline is now read once
per bookmark, tracked in a set of visited handles, so long outlines are complete
and a loop ends at the first repeated item. MuPDF drops a looping outline
entirely; PDFium tabs list each item once.

`ad-hoc-virtual-toc-large` now uses 5,000 bookmarks and failed before the fix
(4096 rows); `ad-hoc-pdfium-outline` adds a `/Next` loop, which listed 4096
items before. Both pass, and `ad-hoc-pdfium-fuzz` (300 inputs, 144 outline
reads) found nothing. Debug, hidden desktop; no ASan or hosted CI run.

## E44 tree expander click (2026-11-15)

Commit subject: `Toggle tree nodes without selecting them (E44)`.
A click on a node's expander selected the node first, so the TOC navigated to
its destination (and followed external links). Like the native TreeView's
button, an expander click now only expands or collapses; a collapse that moves
the selection to the parent reports it as not by mouse, which the TOC ignores.

`ad-hoc-tree-double-click` now checks that expander clicks keep the selection
and page, including a collapse over the selected child; it failed before the
fix and passes after. `ad-hoc-virtual-toc` passes. The test is registered in
the SolokPDF tree runner. Debug, hidden desktop; no ASan or hosted CI run.

## E45 favorite click navigation (2026-11-15)

Commit subject: `Navigate once per favorite click (E45)`.
A mouse click on a favorite navigated on the selection change and again on the
click that follows, adding a second navigation point, so Back stayed on the
favorite. The favorites tree now skips the click after a selection change that
navigated, as the TOC does; a tree rebuild clears that state.

The new `ad-hoc-favorites-click` failed before the fix (Back stayed on page 3)
and passes after; `ad-hoc-virtual-favorites` and `edit-favorites` pass. It is
registered in the SolokPDF tree runner. Debug, hidden desktop; no ASan or hosted CI run.

## E46 reflowable thumbnail colors (2026-11-15)

Commit subject: `Keep theme-styled ebook thumbnails as drawn (E46)`.
`GetPageColorPass` recolored cached thumbnails of reflowable documents, which
are drawn with the theme CSS already, so an EPUB without a cover was recolored
twice in a dark theme. Thumbnails of reflowable documents are now left as
drawn; brightness, contrast and grayscale still apply. A thumbnail keeps the
theme it was drawn in until it is regenerated.

The new `PdfDarkMode_UnitTestThumbnailPass` failed before the fix and passes
after; Debug unit tests pass (105107) and `ad-hoc-pdfium-thumb-theme` passes.
No ASan or hosted CI run.

## E47 hidden page thumbnails (2026-11-15)

Commit subject: `Mark hidden page thumbnails stale (E47)`.
Re-renders refreshed the page thumbnails only while they were shown, and
showing them again reused the cache, so thumbnails hidden by switching the
sidebar view kept old brightness, contrast and annotation edits. Re-renders now
mark hidden thumbnails stale; showing them renders those pages again.

The new `ad-hoc-thumbnails-hidden` (brightness change while hidden) failed
before the fix and passes after; it is registered in SolokPDF CI.
`sidebar-thumbnails`, `sidebar-thumbnails-close` and
`ad-hoc-pdfium-thumb-theme` pass. Debug, hidden desktop; no ASan or hosted CI run.

## E48 shortcuts dialog OK (2026-11-15)

Commit subject: `Apply shortcut changes in memory (E48)`.
The Keyboard Shortcuts dialog's OK scheduled a save and then reloaded the
settings file, so the new bindings were lost whenever the file was not
written: under `-for-testing`, after a failed save, or without a settings
file. OK now applies the bindings in memory with `ApplySettingsChanges`, as
E11 did for the settings dialog, and the save follows on the UI queue.

`ad-hoc-shortcuts-dialog` gained a `-for-testing` phase that failed before the
fix ("key unbound") and passes after; its saved-file checks now wait for the
queued save. `ad-hoc-keyboard-help-content`, `issue-6464` and
`ad-hoc-b70-settings` pass. Debug, hidden desktop; no ASan or hosted CI run.

## E49 named shortcut keys (2026-11-15)

Commit subject: `Keep named shortcuts when their key changes (E49)`.
Reassigning a key or removing a binding in the Keyboard Shortcuts dialog
deleted the whole `Shortcut`, including its command-palette name and toolbar
button. Such a shortcut now only loses its key; one without a name, toolbar
text or icon is still deleted.

`ad-hoc-shortcuts-dialog` gained reassign and remove phases on a named toolbar
shortcut (and a `remove` action in the dialog's test hook); the reassign phase
failed before the fix and both pass after. Debug, hidden desktop; no ASan or hosted CI run.

## E50 small tree wheel deltas (2026-11-15)

Commit subject: `Scroll trees on small wheel deltas (E50)`.
The virtual tree divided a vertical wheel delta by `WHEEL_DELTA` before scaling
it, so deltas a precision touchpad sends (well below 120) scrolled 0 rows.
Both axes now scale first and carry the rest below a pixel to the next message;
a full notch still scrolls three rows.

`ad-hoc-virtual-toc-large` sends ten -4 wheel deltas; it failed before the fix
and passes after. `ad-hoc-virtual-toc`, `ad-hoc-virtual-favorites-large` and
`ad-hoc-tree-double-click` pass. Debug, hidden desktop; no ASan or hosted CI run.

## E51 shortcut key capture focus (2026-11-15)

Commit subject: `Stop key capture when focus leaves it (E51)`.
After Add key, the Keyboard Shortcuts dialog captured the next keydown from any
of its controls, so typing in the argument or filter edit bound that key. Add
key focuses the dialog itself; a keydown aimed at another control now ends the
capture and reaches that control.

`ad-hoc-shortcuts-dialog` posts F23 to a dialog edit after Add key; it failed
before the fix and passes after, as does the existing capture of F20 sent to
the dialog. Debug, hidden desktop; no ASan or hosted CI run.

## E52 auto-scroll key target (2026-11-15)

Commit subject: `Keep auto-scroll keys to the document (E52)`.
Automatically Scroll took its keys (arrows, digits, Esc, Space) from any
window, so Down in the Vim `:` line changed the speed and Esc there stopped
scrolling. It now takes only keys aimed at the document frame or canvas.

The new `ad-hoc-auto-scroll-vim-line` failed before the fix (Esc stopped
scrolling) and passes after; it is registered in SolokPDF CI.
`auto-scroll-extras` and `ad-hoc-vim-keys` pass. Debug, hidden desktop; no ASan or hosted CI run.

## E53 partial page text (2026-11-15)

Commit subject: `Keep partial page text once full text fails (E53)`.
When the hidden MuPDF editor could not load, a PDFium page that needs it got
only partial text, and the cache left the page pending, so every search or
selection update extracted it again. A blocking read that gets partial text now
keeps it until the page is invalidated.

The new `EngineBase_UnitTestPartialTextFinal` failed before the fix (two
extractions) and passes after; Debug unit tests pass (105130).
`ad-hoc-pdfium-try-reads`, `form-text-cache`, `ad-hoc-pdfium-redaction-undo`
and `ad-hoc-pdfium-text` pass. No ASan or hosted CI run.

## E54 form value reads (2026-11-15)

Commit subject: `Bound PDFium form value reads (E54)`.
Form field highlighting and the widget-text check read a field's value (and
appearance stream) whole, at any size, on every pass over a page. PDFium can
only read such strings whole, so values and appearance streams above 1 MiB (the
cap annotation contents use) are no longer read: a field holding one counts as
filled, and such a widget as having text. The 64 KiB tooltip cap was too small
for multi-line field values.

No failing test: showing the unbounded read needs a fixture of hundreds of
megabytes, and a whitespace-only value just over the cap would only codify the
cap. `ad-hoc-pdfium-form-highlight`, `ad-hoc-pdfium-forms`,
`ad-hoc-pdfium-form-hover` and `ad-hoc-pdfium-text` pass. Debug, hidden desktop;
no ASan or hosted CI run.

## E55 PDFium lock serialization (2026-11-15)

Commit subject: `Document PDFium lock waits (E55)`.
Recorded in [limitations.md](limitations.md#responsiveness): one lock serializes
PDFium calls for all documents; hover, link and text queries skip a page while a
tile draws, while `GetElements`, `PageContentBox` and `GetNamedDest` wait for it.
Documentation only.

## E56 smart-theme tile cost (2026-11-15)

Measured with the Release ZIP of SolokPDF CI 43614563296 (`b0d0787f9`),
`SOLOKPDF_PROFILE=1`, on `.work/corpus/phase4/attention-vector-300.pdf`
(41 MiB, 300 vector pages), fit page, opened at pages 1, 150 and 290. The
`page` phase of `DrawPage`, which includes reopening the themed PDF for each
tile, averaged 11.5 ms with the Light theme and 12.5 ms with Solarized Dark
(smart colors) at page 150; medians were within 1 ms at all three pages, and
`draw` stayed at 4.5–6.3 ms. Pages are converted once and cached, so the
per-tile reopen costs about 1 ms here. A large attachment or a huge xref was
not measured. No code change.

## E57 large outlines in the virtual tree (2026-11-15)

Measured with the Debug build (Release builds compile out the tree's test
messages), opening generated outlines with `-for-testing` and timing until the
tree holds every item, then six font/DPI changes (`Measure` over every node):

| Outline               | Items   | Open to populated  | Font/DPI change (median) |
| --------------------- | ------- | ------------------ | ------------------------ |
| flat                  | 5,000   | 675 ms             | 121 ms                   |
| flat                  | 20,000  | 3,428 ms           | 500 ms                   |
| flat                  | 50,000  | 20,878 ms          | 1,242 ms                 |
| flat                  | 100,000 | UI hung over 120 s | —                        |
| nested (100 per part) | 5,000   | 656 ms             | 118 ms                   |
| nested                | 20,000  | 1,157 ms           | 505 ms                   |
| nested                | 50,000  | 2,413 ms           | 1,297 ms                 |
| nested                | 100,000 | 4,005 ms           | 2,565 ms                 |

Font and DPI changes grow linearly (about 25 µs per node in Debug). Opening a
flat outline grows quadratically and is the same on MuPDF tabs (flat 50,000:
19,274 ms), so it is app-side; `TocItem::ChildCount` walks the sibling list and
`ChildAt` is constant only for sequential access. Filed as E58.

## E58 flat outline open (2026-11-15)

`TreeModelItems` asked `ChildCount` of the current parent on every step;
`TocItem::ChildCount` walks the child list, so walking a flat outline was
quadratic. `SetTocMultiHighlight` walks every item on each selection update.
The iterator now asks once per item. `TreeModelItemsTest` (unit test) counts the
calls on a 1,000-item flat model; it failed before the fix.

Debug, same script as E57:

| Outline | Items   | Before (E57)       | After    |
| ------- | ------- | ------------------ | -------- |
| flat    | 5,000   | 675 ms             | 1,083 ms |
| flat    | 20,000  | 3,428 ms           | 2,150 ms |
| flat    | 50,000  | 20,878 ms          | 2,271 ms |
| flat    | 100,000 | UI hung over 120 s | 3,893 ms |
| nested  | 100,000 | 4,005 ms           | 3,993 ms |

Small outlines vary by startup noise. Font/DPI changes are unchanged.
Checked with `bun cmd/run-unit-tests.ts -dbg` and `tests/ad-hoc-virtual-toc.ts`.

## E59 startup default-app log (2026-11-16)

`LogNonDefaultRegisteredExtensions` ran on the UI thread before the first window: up to
three registry reads per supported type plus an `AssocQueryStringW` for each type another
app owns, only to write log lines. It now runs on its own thread, counted as a dangerous
thread so Debug/ASan shutdown waits for it. Timed in Debug (OS calls, so Release-like), three
launches each: 9.6–16.0 ms removed from launch; `DetectExternalViewers` (1.8–2.2 ms) and
`ReRegisterFileAssociations` (0.0–0.1 ms) stay. The log keeps the same 27 lines on this
machine. Checked with `tests/render-cache-shutdown.ts`.

## E60 catalog read at load (2026-11-16)

When the byte scan found a catalog key, `GetOpenActionPageNo` opened the file in MuPDF
from `LoadDocumentFinish` on the UI thread to read `/OpenAction`, `/PageLayout` and
`/Direction`; the first tile then opened it a second time for the render probe. Engine
creation now opens the probe (the first tile needs it anyway) and reads the catalog from
its parse; `GetOpenActionPageNo` returns the cached page. Debug, `SOLOKPDF_PROFILE=1`,
`profile-ui.ts` (PDFium phases are Release code):

| PDF       | Before: UI-thread query | Before: MuPDF opens | After: probe + read at load | After: MuPDF opens |
| --------- | ----------------------- | ------------------- | --------------------------- | ------------------ |
| BERT      | 1.23 ms                 | 2                   | 1.07 + 0.20 ms              | 1                  |
| Attention | 1.47 ms                 | 2                   | 2.22 + 0.16 ms              | 1                  |

The UI-thread query is gone. The probe's open moved from the first tile to engine
creation: the loader thread for asynchronous opens, the UI thread for the profile
script's startup open. Rendering is unchanged. `ad-hoc-pdfium-catalog-layout` and
`issue-2022` pass on PDFium. `ad-hoc-pdfium`, including `/OpenAction`, passes with its
auto-link assertion skipped; that assertion also fails without this change
(`https://example.com/wrapped/` instead of the joined `tail-part` URL).

## E61 PDFium page handles (2026-11-16)

Each tile, link scan, text extraction, annotation check, form/widget read, content box,
page boxes, path points and destination rectangle loaded and closed its own `FPDF_PAGE`,
so a shown page was parsed once per tile plus once per query. `AcquirePage` now keeps the
last three pages of the document parsed, under `gPdfiumLock`. A drawn page registers its
form view once (`FORM_OnAfterLoadPage`) and drops it when the page leaves the cache. A
thread-pool timer closes the pages 1.5 s after their last use; it only `TryLock`s and
retries 250 ms later when the lock is busy. The destructor stops the timer, then closes
the pages before the form environment and the document. Themed snapshot documents and
`Page()`'s one-time rotation fix still load and close their page per call.

Debug (`pdfium.dll` is Release), zoom 250 % in a 900×1000 window: open, two hovers,
a text selection on page 1, pages 4 and 2, then pages 1–5 exported at 150 and 50 DPI.
`PDFium page loads` counts `FPDF_LoadPage` calls; the `page` phase is per tile.

| PDF, theme       | Page loads | Later tiles of a page, `page` phase | Links `page` phase |
| ---------------- | ---------- | ----------------------------------- | ------------------ |
| BERT, Light      | 27 → 14    | 0.5–1.4 ms → 0.00 ms                | 0.61 → 0.00 ms     |
| Attention, Light | 27 → 14    | 0.2–1.0 ms → 0.00–0.01 ms           | 0.36 → 0.00 ms     |
| BERT, smart      | 25 → 20    | unchanged (themed snapshot)         | 0.94 → 0.01 ms     |
| Attention, smart | 26 → 22    | unchanged (themed snapshot)         | 1.08 → 0.00 ms     |

The first tile of a page still parses it (2–12 ms), as does a page evicted by three
others. The idle release took 0.8 ms and freed 9.7 MiB of private memory on Attention
(decoded figures), none on BERT. The 20 exported pages per PDF and theme hash identically before and after. Passing on PDFium:
`ad-hoc-pdfium` (auto-link assertion skipped, see E60), `-tiles`, `-links`, `-text`,
`-forms`, `-form-highlight`, `-form-hover`, `-form-js`, `-hover`, `-try-reads`,
`-fit-content`, `-page-boxes`, `-theme`, `-images`, `-source-lifetime`, `-memory`,
`-leak`, `-scroll` and `render-cache-shutdown`.

## E66 themed snapshot pages (2026-11-16)

With smart colors, every tile of a themed page opened the snapshot in PDFium
(`FPDF_LoadCustomDocument`), set up its form environment, parsed the page, drew it and
closed all three. Each theme cache entry now keeps its snapshot document, form and drawn page,
with the file access PDFium reads through. They change only under `gPdfiumLock`: evicting
an entry (`themeLock`, then `gPdfiumLock`), the E61 idle timer and the destructor close them.
A tile that needs widgets drawn and finds the document opened without a form (or the
reverse) reopens it.

Debug, the E61 script with canvas captures after opening and after pages 4 and 2:

| PDF, theme       | Page loads | Themed document loads        | Later tiles of a page, `page` phase |
| ---------------- | ---------- | ---------------------------- | ----------------------------------- |
| BERT, smart      | 21 → 14    | 11 (one per themed tile) → 4 | 2.4–6.5 ms → 0.00 ms                |
| Attention, smart | 23 → 17    | 12 → 7                       | 2.8–4.8 ms → 0.00 ms                |
| BERT, Light      | 14 → 14    | 0                            | unchanged                           |
| Attention, Light | 14 → 14    | 0                            | unchanged                           |

Documents reopen after the idle release. While pages are shown, the kept snapshots cost
private memory (Attention +8.7 MiB, BERT +2.8 MiB before the idle release); the idle
release closes them in 3.0–4.8 ms on the thread pool. Canvas captures and the 20 exported
pages hash identically before and after in both themes. Passing on PDFium:
`ad-hoc-pdfium-theme`, `-theme-switch`, `-thumb-theme`, `-tiles`, `-images`,
`render-cache-shutdown`, `theme-pdfium-cache`, `theme-pdfium-fallback`,
`theme-render-cancel`, `theme-dynamic-widget`, `theme-encrypted`, `theme-state-widget`
and `theme-annotation-failure`.

## E62 MuPDF-route tiles from the probe (2026-11-16)

`PdfRenderMupdf` created a MuPDF context, opened the file (xref, page tree), loaded the page,
fonts and images, drew one tile and dropped everything, for every tile of a page routed to
MuPDF (colored Type 3 glyphs under fill alpha, uncolored tiling patterns). A MuPDF-route
tile now draws from the render probe's parse, which every such page already has. The
probe gets its own `probeLock` instead of `themeLock`: route checks take it after
`themeLock`, `DrawMupdf` holds no other lock and only `TryLock`s it, and a tile that finds
it busy opens the file as before, so render threads never wait for each other. Its reads
ignore cancellation, so a canceled tile can't leave the kept parse half-read; the draw
device still stops on it. The probe's store is 32 MiB instead of MuPDF's 256 MiB default,
and a sibling of the E61 idle timer empties it and the glyph cache 1.5 s after the last
use; the parse stays (B73).

Debug, `SOLOKPDF_PROFILE=1`, the E66 script on a generated 5-page PDF whose pages all take
the MuPDF route (Helvetica text, a 400×2000 JPEG, an uncolored tiling pattern stroke and a
colored Type 3 glyph under `ca 0.5`): open, pages 4 and 2 at 250 %, then pages 1–5 exported
at 150 and 50 DPI.

| Theme | MuPDF-route tiles | File opens for them |
| ----- | ----------------- | ------------------- |
| smart | 24                | 24 → 7              |
| Light | 24                | 24 → 7              |

The 7 remaining opens are tiles drawn while another thread held the probe. Canvas captures
and the exported pages hash identically before and after in both themes, so cached
fonts and decoded images at other scales don't change the output. Trimming the probe took
0.3–0.5 ms. Passing on PDFium: `pdfium-type3-alpha`, `pdfium-pattern-strokes`,
`pdfium-pattern-rendering`, `theme-type3`, `theme-pattern-colors`, `theme-render-cancel`,
`render-cache-shutdown`, `ad-hoc-pdfium-catalog-layout`, `issue-2022` and
`ad-hoc-pdfium-tiles`.

## E63 MuPDF links from the probe (2026-11-16)

PDFium reports Named actions only as unsupported and can't read a GoToR's named `/D` or a
push button's navigation, so `LoadLinks` asked MuPDF for such pages: `PdfLinksMupdf` created a
context and opened the whole file while `gPdfiumLock` was held, stalling every PDFium call in
the app for the open. It now reads the links from the render probe's parse when `LoadLinks`
gets `probeLock` with `TryLock` (gPdfiumLock → probeLock; nothing holding `probeLock` waits for
`gPdfiumLock` or `themeLock`). A busy probe, e.g. a MuPDF-route tile drawing from it (E62), or
an engine that has not opened one yet, keeps the one-shot open. The probe's idle timer also
covers these queries.

Debug, the E66 script on a generated 8-page Beamer-like PDF (First/Prev/Next/LastPage Named
links and a GoToR link on every page): open, hovers on pages 1, 4, 2, 6 and 8, then
`TestPageLinks` on pages 1, 3 and 8, each in a new engine that has no probe yet.

| Engine                  | MuPDF opens under `gPdfiumLock` | `load-and-scan` phase (Debug MuPDF) |
| ----------------------- | ------------------------------- | ----------------------------------- |
| Viewer, 5 link queries  | 5 → 0                           | 1.21–1.38 → 0.57–0.98 ms            |
| `TestPageLinks` engines | 3 → 3                           | unchanged                           |

The saving grows with the file: an open parses the xref and page tree, which the probe
already holds. The reported links, canvas captures and exported pages are unchanged.
Passing on PDFium: `ad-hoc-pdfium-links`, `ad-hoc-pdfium` (auto-link assertion skipped,
see E67), `issue-1914`, `ad-hoc-pdfium-outline`, `ad-hoc-pdfium-hover` and
`render-cache-shutdown`.

## E67 soft-wrapped URLs (2026-11-16)

Auto-linking joins a URL that wraps onto the next line (#2239) only at a `
` in the page
text. Copy joins soft-wrapped lines with a space (#5793); upstream `6c96027be` extended that
to short lines of ragged-right text, and D14 (`e57e701ae`) applied it to PDFium page text. So
in tightly set text the URL stopped at the line end on both engines: the fixture's
`https://example.com/wrapped/` + `tail-part` gave `https://example.com/wrapped/` on MuPDF
too. With D14's soft break turned off, PDFium gave the joined link again.
`LinkifyCheckMultiline` now also accepts a space when the next glyph starts a lower line, to
its left; the other #2239 checks are unchanged. Both engines report the joined URL once per
line, as `ad-hoc-pdfium` expects. Passing: `ad-hoc-pdfium` (it failed before),
`issue-2239` on PDFium and MuPDF, `ad-hoc-pdfium-links`. `ad-hoc-pdfium` stays out of
`run-solokpdf-ci.ts` (excluded there: mouse messages and pixel checks).

## E65 shared file buffer (2026-11-16)

A PDFium engine reads a file under 32 MiB into memory and closes the handle, and each
`Clone()` (thumbnails palette, printing) copied that buffer. An engine and its clones now
share one reference-counted buffer, freed with the last of them; it is never written after
load. Files of 32 MiB or more keep reopening the handle as before.

Debug, private bytes after the thumbnails palette rendered both pages of a generated
2-page PDF with a 30 MiB comment, minus before opening it: 66.5 → 36.4 MiB (three launches
each, within 0.2 MiB). The same PDF without the comment adds 6.1 MiB.

The remaining 30 MiB over the small file is the hidden MuPDF editor: opening any command
palette lists annotations, which loads it on the UI thread (`editor loaded=254.8 ms`,
private bytes 102.6 → 135.7 MiB). Filed as E68. Passing on PDFium:
`command-palette-thumbnails`, `ad-hoc-pdfium-thumb-theme`, `ad-hoc-thumbnails-hidden`,
`ad-hoc-pdfium-source-lifetime`, `render-cache-shutdown`, `print-auto-rotate` and
`ad-hoc-pdfium` (small and 33 MiB overwrite reloads).

## E64 lazy tree row measuring (2026-11-16)

`VirtTree::Measure` asked every node for its font and measured its title (about 25 µs per node,
E57) on each model change (every document open and tab switch) and font/DPI change, collapsed
branches included. A node is now measured when it first becomes a row; a model, font or DPI
change forgets the measurements and measures the rows only. The horizontal extent still covers
every row, updated when rows are expanded; expanding everything pays the full cost once.
`ad-hoc-virtual-toc` checks the measured count (it measured the collapsed bookmark before)
and that expanding a long child title widens the extent.

Debug, the E57 script (`.work/measure/measure-toc.ts`); nested outlines have collapsed parts
of 100 items:

| Outline | Items   | Open to populated | Font/DPI change (median) |
| ------- | ------- | ----------------- | ------------------------ |
| nested  | 5,000   | 474 → 309 ms      | 145.1 → 4.2 ms           |
| nested  | 20,000  | 1,076 → 549 ms    | 548.8 → 7.4 ms           |
| nested  | 50,000  | 2,243 → 965 ms    | 1,400.5 → 15.2 ms        |
| nested  | 100,000 | 3,919 → 1,286 ms  | 2,935.2 → 30.0 ms        |

Flat outlines have every node as a row, so they are unchanged: flat 100,000 in the same
session, before 4,529–4,868 ms open and 3,162–3,222 ms font/DPI change (2 runs), after
4,291–4,515 ms and 3,074–3,149 ms (3 runs).
Passing: `ad-hoc-virtual-toc`, `ad-hoc-virtual-favorites`, `ad-hoc-virtual-tree-focus`,
`ad-hoc-tree-lifetime`, `ad-hoc-tree-double-click`, `ad-hoc-favorites-click`, `ad-hoc-tree-uia`,
`ad-hoc-virtual-favorites-large`, `ad-hoc-favorites-filter-scroll`, `issue-3560` and
`ad-hoc-pdfium-outline`; `bun cmd/run-unit-tests.ts -dbg` passes.

## E68 annotation lists without the editor (2026-11-16)

Opening the command palette, the annotation list or Edit PDF mode called
`StartLoadingAnnotationsForUi`, which loads the hidden MuPDF editor to list annotations, also
for files without any. The open's byte scan (`ScanPdfKeys`) now also looks for `/Annots` and
a `/Subtype` other than a link, widget, font, XObject or metadata, inflating object streams as
for the catalog keys. Without both, `MayHaveAnnotations` is false and the lists stay empty
without the editor; once the editor is loaded (an edit) they load as before. A file that has
annotations lists the same entries. Files of 32 MiB or more aren't scanned and still load it.

Earlier Debug measurements on corpus papers put editor loading at 38–98 ms.

Debug, the E65 2-page PDF with a 30 MiB comment, three launches each
(`.work/measure/measure-palette-editor.ts`): opening the palette took 273–314 ms and raised
private bytes by 35.4–35.6 MiB, with `editor loaded=250.7–265.9 ms`; after, 19–40 ms and
4.3–4.4 MiB, with no editor.

`ad-hoc-pdfium-palette-editor` opens the palette on a PDF with only a link and a Type1 font
(it loaded the editor before) and on one whose note sits in a compressed object stream (listed,
editor loaded). Passing on PDFium: `command-palette-annotations`, `command-palette-external-reload`,
`command-palette-thumbnails`, `command-palette-typing`, `annot-filter-toolbar`,
`annot-list-placement`, `annot-filter-syntax`, `ad-hoc-pdfium-annotations`, `ad-hoc-pdfium-annots`,
`ad-hoc-pdfium-hover`, `ad-hoc-pdfium-catalog-layout`, `issue-6287`, `issue-6406` and
`render-cache-shutdown`; on MuPDF: `command-palette-annotations` and `annot-list-placement`.

## E69 palette hit test on the runner (2026-11-16)

Push CI [43758848700](https://github.com/elle-et-noire/solokpdf/actions/runs/43758848700) (`b12535517`)
failed `ad-hoc-pdfium-palette-editor`: `links: editor=loaded after opening the palette`.
Opening the palette builds the command context from the cursor position, and
`AnnotationUnderCursor` → `EngineGetAnnotationAtPos` loads the editor when the cursor is on a
page. The runner's pointer sits on the page; on the local hidden desktop it did not, so the
test passed. With the test cursor moved to the canvas center, the test failed locally too.
`EngineGetAnnotationAtPos` now returns no annotation without loading the editor when
`MayHaveAnnotations()` is false (E68's gate), which also covers context menus. Passing:
`ad-hoc-pdfium-palette-editor` (now with the cursor on the page), `ad-hoc-pdfium-hover`,
`command-palette-annotations`, `ad-hoc-pdfium-annotations`.

## E70: Scheduled-suite failures (2026-11-15)

Scheduled run [43763953763](https://github.com/elle-et-noire/solokpdf/actions/runs/43763953763)
(`SolokPDF full tests`, `b12535517`) failed 9 of 622 tests on PDFium and 9 of 625 on MuPDF.
No full suite had run since D9's `99ba47b52`; D14 and E10–E68 landed in between.

| Engines     | Failing tests                                                                                                                                                                   |
| ----------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Both        | `session-restore-search`, `pdf-only-menu-items`, `issue-6236`, `selection-mouse-colors`, `overlay-scrollbar-theme`, `codex-provider`, `issue-6314`, `smart-scrollbars-autohide` |
| PDFium only | `issue-2423`                                                                                                                                                                    |
| MuPDF only  | `issue-6055`                                                                                                                                                                    |

### Local triage

Debug quick build with E69, 120 DPI, hidden desktop; each test alone, three runs per
`SOLOKPDF_ENGINE`. Before → after the changes (pass counts):

| Test                        | PDFium  | MuPDF   | Cause                                                                                                                      |
| --------------------------- | ------- | ------- | -------------------------------------------------------------------------------------------------------------------------- |
| `pdf-only-menu-items`       | 0 → 3   | 0 → 3   | stale: EPUBs offer Extract Pages since upstream #6509 (`dabe4e4cd`)                                                        |
| `issue-6314`                | 0 → 3   | 0 → 3   | stale: upstream #6512 (`fa651624f`) added a fifth AI chat backend                                                          |
| `smart-scrollbars-autohide` | 0 → —   | 0 → —   | stale: virtual trees (`3412a2174`) own four more overlay bars; got 6, want 2                                               |
| `overlay-scrollbar-theme`   | 0 → —   | 0 → —   | stale: same; the first "vertical" bar was a zero-width tree bar, so the capture failed                                     |
| `issue-6236`                | 0 → 3   | 0 → 3   | app: upstream `fb8abfba2` renders an open tab's thumbnail from its engine and skipped the EPUB's declared cover            |
| `session-restore-search`    | 0 → 3   | 0 → 3   | app: opening the find window hides the bar (upstream `fc0b3b8b0`), which aborted a running `-search`                       |
| `issue-6055`                | 0 → 3   | 1 → 3   | app: same; it passed only when the search finished before the window opened                                                |
| `selection-mouse-colors`    | 0 → 3   | 0 → 3   | app: after an edit, PDFium page text waited for a mouse move, so a press panned (likely since E29); also E69's editor rule |
| `codex-provider`            | — → 4   | — → 1   | runner: no `cl` on PATH; the test now uses vcvarsall through vswhere (passed without `cl` on PATH)                         |
| `issue-2423`                | not run | not run | app: PDFium kept a page-final space; e57e701ae made the test selection include the last character                          |

The two scrollbar tests now pick the two bars over the canvas (a probe listed four
zero-size, hidden tree bars beside them). Their pixel checks read the screen, which fails
on the hidden desktop ("capture failed" in all six runs after the change); the runner's
screen captures work (`taskbar-icon-contrast` passes there).

`selection-mouse-colors` failed at the drag after `CmdCreateAnnotUnderline`, as in the
artifact: the press started no selection. With control requests between the moves (they
read page text) it passed. Visible pages now re-extract text when the text generation
changes. E69 left the editor unloaded on the plain mouse-down, so the test expects it only
for the annotated file.

`issue-2423` writes the clipboard and was not run locally. `-extract-text` of
`tests/issue-2423.pdf` ended in `hello_world()` plus a space on PDFium and a line break on
MuPDF; after the change PDFium ends in `hello_world()`. `copy-join-lines` and `issue-2239`
pass on both engines.

Also passing once per engine after the last change: `form-text-cache`, `issue-6055`,
`session-restore-search`, `issue-6236`, `ad-hoc-pdfium-palette-editor`; `jbig2-resize-overflow`
passes with the shared vcvars helper. The fixed suite entries moved below `issue-5978` in
`run-almost-all.ts`; `issue-6314` and `smart-scrollbars-autohide` stay in `run-all.ts`'s
slow list. No full suite was run.

### Hosted recheck

`smart-scrollbars-autohide`, `overlay-scrollbar-theme`, `issue-2423` and `codex-provider`
passed on both engines at `e6c106699`: runs
[43817490905](https://github.com/elle-et-noire/solokpdf/actions/runs/43817490905) (PDFium) and
[43817494165](https://github.com/elle-et-noire/solokpdf/actions/runs/43817494165) (MuPDF).
Push CI [43817491272](https://github.com/elle-et-noire/solokpdf/actions/runs/43817491272) passed.

## E71: Monkey test (2026-11-16)

`tests/ad-hoc-monkey.ts` (usage in [testing.md](testing.md#monkey-test-e71)) generates
weighted op sequences from a seed: over half of them tab lifetime and editor work
(open, close with an answered prompt, reload, annotation creation, undo, forms,
saves). Synthetic fixtures: an 8-page text PDF with outline and links, an
annotated PDF, a form PDF with a calculated field, a PNG and the last saved copy.
Each run's succeeded-request counts show the ops reach their code.

| Build | Engine | Seeds | Ops per run | Result                                                       |
| ----- | ------ | ----- | ----------- | ------------------------------------------------------------ |
| Debug | PDFium | 1–14  | 300         | seed 6: shutdown hang (E72); earlier seeds 1, 3: harness bug |
| Debug | MuPDF  | 1–5   | 300         | none                                                         |
| ASan  | PDFium | 1–2   | 500         | none                                                         |
| ASan  | MuPDF  | 1     | 500         | none                                                         |

Harness bugs found and fixed:

- `TestCurrentPdf search-next` without a prior search fired `ReportIf(len(findText) == 0)`
  in `TextSearch::FindNext` (seeds 1 and 3). The UI never calls it without a term; the
  op was removed and `CmdFindNext` covers the real path.
- `WaitRenderIdle` with no document waits its whole timeout (`timeout-notready no-doc`),
  which made seeds 5, 10, 12 and 13 take 60–150 s; the op now skips when no tab is open.
- Seed 6 hung at Quit: the app showed "Unsaved changes" while closing. It replayed and
  shrank to 42 ops ending in an in-place FreeText and a save. The harness now answers
  dialogs during shutdown and prints a `quit: dialog` note; the cause is E72.

App findings: E72 (Quit's discard precedes the close-time commit of pending input).
No crash, assert or ASan report was found. The seed-6 hang replayed, and 30 shrink
attempts cut it from 300 to 42 ops; render timing still varies between runs, so a
finding that does not replay is kept unshrunk. A hang finding also keeps cdb thread
stacks through `startup-diagnostics.ts` (`hang/` in the finding); no hang occurred
after that was added.
No smoke variant joined `run-solokpdf-ci.ts`: outcomes depend on render timing, so
the test is in its skipped map.

## E72: Quit with pending input (2026-11-16)

`ControlCmd::Quit` discarded each tab before closing, but `ResolveUnsavedChanges`
skipped a tab that was not yet dirty. An uncommitted in-place FreeText or form text
edit was committed later by `CloseWindow`, which made the tab dirty and showed the
prompt. The test hook `ResolveUnsavedChanges` now commits pending input first, as
the real prompt (`MaybeSaveAnnotations`) does; user-facing close and quit are
unchanged.

`tests/ad-hoc-quit-pending-input.ts` starts an in-place FreeText and a form text
edit in both engines and sends Quit: all four cases showed "Unsaved changes" before
the fix and exit without a dialog after it (7 s; in `run-solokpdf-ci.ts`). The
seed-6 shrunk replay and `--seed 6` (300 ops) now pass with no note. The monkey test
reports a dialog during shutdown as a `dialog` finding again; it still answers it so
the app can exit.

## E73: Monkey form targeting (2026-11-16)

`form` and `toggle` ops acted on whatever tab was current. They now select the tab
of `form.pdf` or a copy saved from it (Save As and Save Copy from a form tab add the
copy), opening `form.pdf` when no tab shows one. `TestSelectTab` also reports each
tab's path (`tab=<i> path=<path>` lines). The op JSON is unchanged; older logs replay
with the new targeting.

Succeeded form requests, Debug, 300 ops, before → after:

| Engine | Seed | Form field   | Form button |
| ------ | ---- | ------------ | ----------- |
| PDFium | 1    | 7/17 → 11/17 | 2/10 → 5/10 |
| PDFium | 2    | 2/11 → 5/11  | 2/10 → 3/10 |
| PDFium | 3    | 1/12 → 6/12  | 1/9 → 5/9   |
| PDFium | 4    | 3/12 → 7/12  | 0/2 → 0/2   |
| PDFium | 5    | 1/10 → 5/10  | 0/2 → 0/2   |
| MuPDF  | 1    | 7/17 → 11/17 | 2/10 → 5/10 |

The remaining failures are the generator's out-of-range targets, kept as negative
cases: page 2 has one field (`no-widget`), the form has one button (`no-button
idx=1`), and a text value set on the checkbox is rejected. No finding or note in any
run.

## E74: Find callback after tab switch (2026-11-16)

Symbolized minidump (cdbX64, `out/dbg64` symbols): AV reading `0x6f0` in
`FindThreadData::WasCanceled` (the `logf` line) ← `ForwardProgress` ←
`TextSearch::FindStartingAtPage` ← `FindFirst` ← `TestCurrentPdf search-first`,
inside the Add Favorite dialog's modal loop.

A find sets `progressCb` on its document's `TextSearch` to its `FindThreadData`.
`FindEndTask` dropped it only on the current tab's document, so a find whose tab
stopped being current before its end task ran (tab switch, E73's form-tab
selection) left that document calling the deleted data. The next search on it
that does not set its own callback read freed memory: the test hook, or DDE
`GotoPageWord` when page text is not cached. `WasCanceled` also read
`win->findCancelled` for an invalid window. Both are upstream code (2026-10-11,
"Share find and match-count workers with ng"), not E72/E73: the ASan build from
before E72 reports the same heap-use-after-free with the new test (freed by
`FindEndTask`, allocated by `FindTextOnThread` from DDE `Search`).

The callback is now dropped on the document the find started on, in whichever
window tab holds it, and `WasCanceled` reads the window only when it is valid. The
`search-first`/`search-next` test hook joins a running find first, as the UI's
direct searches do.

`tests/ad-hoc-find-tab-switch.ts` runs DDE `[Search(A)][Open(B)]`, returns to A
and searches it. Before: Debug got `found=0` and logged the stale callback; ASan
aborted with heap-use-after-free. After: passes in Debug (5 s, in
`run-solokpdf-ci.ts`) and ASan. Monkey (300 ops): Debug `--seed 7` 3/3, `--seed 6
--runs 2`, seeds 1–5 and ASan `--seed 7` pass with no finding or note.

## E77: UI polish audit (2026-11-16)

Debug app at `b1ef4e0e7` (PDFium), Windows build 26300, system DPI 120.
Captured with `PrintWindow` on the hidden desktop under `-for-testing` and
`-dbg-control`. Scales are `SUMATRA_DPI_OVERRIDE` 100/150/200. Hover uses the
test cursor and `WM_MOUSEMOVE`. Drivers and crops are in the ignored
`.work/e77-ui-audit/`; paths below are relative to it. Measurements are
8-bit gray (or hex RGB) at device pixels. Origin is from `git blame` and
`git diff b1a8e2257` (the merged upstream head). No app code changed.

### Findings

No finding is high (broken or unreadable). Medium findings are noticeable,
like E75/E76. Low findings are nits.

| ID     | Surface                                                                             | Condition                              | Screenshot                                                                                                 | Measurement                                                                                                                                                                                                | Cause                                                                                                                                                                                                                                                                                 | Origin                                                               | Severity | Suggested fix                                                                                                                       |
| ------ | ----------------------------------------------------------------------------------- | -------------------------------------- | ---------------------------------------------------------------------------------------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | -------------------------------------------------------------------- | -------- | ----------------------------------------------------------------------------------------------------------------------------------- |
| E77-1  | Caption minimize / maximize glyphs                                                  | 100% and 200%, every theme, all states | `findings/E77-1-caption-{min,max}-{100,200}.png`                                                           | 100% active: the 1 px minimize bar is two rows of `68` on `d0` (no black row); maximize edges are 2 px at 50% with `14` corners. 200%: each stroke is `b5 99 b5` (one full row, two half rows), as E75 was | `src/SumatraPDF.cpp:13556` `DrawCaptionSysButtonGlyph` fills the Segoe Fluent outline scaled by `iconPx / em` at unsnapped offsets (`:13563`–`:13564`) with anti-aliasing                                                                                                             | upstream (`24505a008`, `5d879fca2`)                                  | medium   | Draw minimize/maximize/restore as filled integer rectangles with a stroke of `max(1, round(dpi / 96))`, or snap the path to pixels  |
| E77-2  | Find bar query box                                                                  | Light (the default theme), 100%        | `findings/E77-2-findbar-light-100.png`                                                                     | Edit area `f2f2f2`; the combobox's 2 px inner ring and drop-down button stay `ffffff`. Every other theme draws one color                                                                                   | Light lost `ControlBackgroundColor = #ffffff` in `6c21b2d75`, so `ThemeControlBackgroundColor` falls back to the canvas (`src/shared/Theme.cpp:1092`); `FindBar.cpp:182`/`:212` color only the edit, and Light's `ColorizeControls = false` leaves comctl's white                     | SolokPDF                                                             | medium   | Paint the editable combobox in one field color (colorize it, or keep the native white for the edit when controls are not colorized) |
| E77-3  | Filter / query fields: Advanced Settings, Keyboard Shortcuts, Zoom, command palette | All themes, focused and empty          | `findings/E77-3-advsettings-filter-100.png`, `E77-3-shortcuts-filter-100.png`, `E77-3-zoom-dialog-100.png` | Advanced Settings: no ink in the 848×28 field band (field `f2` on `f2`, no border); the cue is hidden while focused. Shortcuts and palette the same; Zoom shows only the selected text                     | Borderless edits (`AdvancedSettingsDialog.cpp:1383`, `ShortcutsDialog.cpp:411`–`416`) whose background equals the dialog's since `6c21b2d75` removed `ControlBackgroundColor` from all built-in themes (upstream had 22, e.g. Light `#ffffff`); `Edit.cpp:142` hides the cue on focus | SolokPDF (upstream Dark, Charcoal and Dark from 3.5 already matched) | medium   | Give these fields the sidebar search's `EdgeColor` border or underline, or keep the cue visible while focused                       |
| E77-4  | Menu (hamburger) button                                                             | Light and Dark, 100%, hover            | `findings/E77-4-menu-hover-{light,dark}-100.png`, `E77-4-plus-hover-light-100.png`                         | Light: hover `e3e3e3` (lighter) on strip `d0d0d0`, while tab and "+" hover go darker (`c6c6c6`). Dark: `0e0e0e` (darker) on `191919` vs "+" `232323`. Bars are 3 px (`rc.dy / 8`) beside 1 px icon strokes | `src/SumatraPDF.cpp:13662`–`13689` overlays black/white at an alpha instead of `ThemeHoverColorOn`                                                                                                                                                                                    | upstream code, left out of SolokPDF's hover unification              | medium   | Use `ThemeHoverColorOn` / `ThemeSelectedColorOn` on the strip color, as the caption buttons do                                      |
| E77-5  | Merge PDF status ("6 pages, 1 selected")                                            | 100%, Light                            | `findings/E77-5-merge-status-100.png`                                                                      | The `g` descender stops at row 943; row 944 is cut, so "pages" reads "paqes"                                                                                                                               | `src/MergePdf.cpp:2074` sizes the box to `MeasureText("M").dy`; `PaintMergeInfo` (`:1496`) clips to it                                                                                                                                                                                | upstream (`1ca5e85e7`, `d0fd5511e`)                                  | medium   | Size to `PlatformFontLineHeight`, or do not clip                                                                                    |
| E77-6  | Annotation edit toolbar icons (note, delete)                                        | 100%, Light                            | `findings/E77-6-annot-toolbar-100.png`                                                                     | 13×15 px icons; verticals split over two columns (`9d`/`ac`, `a4`/`a4` on `d0`, about 1.4:1); darkest pixel `51`                                                                                           | `src/AnnotEditToolbar.cpp:205`–`214` renders the 24-unit, stroke-1 SVG at chip − 2×3 DIP (≈12 px), so strokes are ≈0.5 px                                                                                                                                                             | upstream (`cfac05fd1`)                                               | medium   | Render at the toolbar icon size, or thicken strokes so they cover whole pixels                                                      |
| E77-7  | Home thumbnails                                                                     | 200% (and 150%)                        | `findings/E77-7-home-{100,200}.png`                                                                        | Cards stay 212×150 px at 100% and 200% while the header, file names and tip double                                                                                                                         | `src/shared/FileThumbnailsCommon.cpp:218` returns `kThumbnailLegacyDx` 212 (`FileThumbnails.h:7`) unscaled                                                                                                                                                                            | upstream (`95ff43c98`)                                               | medium   | Scale the frame size by DPI and render thumbnails at that size                                                                      |
| E77-8  | Sidebar header (view buttons, ✕)                                                    | All scales                             | `findings/E77-8-sidebar-header-100.png`                                                                    | 100%: the bookmark button's box starts at panel x 0 and the ✕ box ends at 270 of 270, while the search field and tree span 6..264                                                                          | `src/SidebarPanel.cpp:494`–`505` pads the field and tree by `kItemPadX`; the header (`:557`–`575`) is unpadded                                                                                                                                                                        | SolokPDF (item padding `c90d688c9`, `ea8cd5b9e`; header upstream)    | low      | Pad the header row by `kItemPadX` too                                                                                               |
| E77-9  | Keyboard Shortcuts dialog lists                                                     | 100%                                   | `findings/E77-9-shortcuts-left-100.png`                                                                    | Command and binding rows start at client x 0 (text at 5); hint, argument row and buttons start at 8                                                                                                        | `src/ShortcutsDialog.cpp:425`, `:438` add the lists without the 8 DIP `Padding` the other rows get                                                                                                                                                                                    | SolokPDF                                                             | low      | Give both lists the same horizontal padding                                                                                         |
| E77-10 | Rotate Left/Right toolbar icons                                                     | 100%                                   | `findings/E77-10-rotate-icons-100.png`                                                                     | The dotted half of the arc renders `ce`–`dd` on `f2` (≤1.3:1); the icon reads as a broken "C"                                                                                                              | `src/shared/SvgIcons.cpp:151`–`169`: five dots of `r=0.15` at stroke 1                                                                                                                                                                                                                | upstream (`24505a008`)                                               | low      | Larger dots, or a dashed arc at the full stroke width                                                                               |
| E77-11 | Toolbar icons in light themes                                                       | 100%                                   | `findings/E77-11-toolbar-icons-100.png`, `E77-11-themes-sheet4-100.png`                                    | Darkest icon pixel: Light 101, Catppuccin Latte 126, Rose Pine Dawn 133, Everforest Light 136 (≈3.0–3.6:1 to the bar) while text reaches 0–104. The continuous-view divider is two rows `b8`/`c2`          | Stroke-1 SVGs (`src/shared/SvgIcons.cpp`) at `ToolbarSize` 18 px give ≈0.75 px strokes off the pixel grid                                                                                                                                                                             | upstream                                                             | low      | Snap horizontal and vertical icon strokes, or use a 1.5 stroke at 100%                                                              |
| E77-12 | Notifications                                                                       | Light, 100%                            | `findings/E77-12-notification-100.png`                                                                     | Box `fafafa` on canvas `f2f2f2` (1.07:1), no border or shadow; the ✕ is `a0` and 7 px                                                                                                                      | `NotificationBackgroundColor = #fafafa` (`src/shared/Theme.cpp:51`); the toast is a borderless child window (`src/Notifications.cpp:421`–`425`)                                                                                                                                       | upstream colors; SolokPDF's themed pages put it on `f2` everywhere   | low      | 1 px `EdgeColor` border                                                                                                             |
| E77-13 | Home header "Open..."                                                               | 100%                                   | `findings/E77-13-home-header-100.png`                                                                      | "O" spans rows 107..115 (center 111); the folder and view icons center at 109                                                                                                                              | `src/HomePage.cpp:1623` centers the text box by line height, which sits below the cap center                                                                                                                                                                                          | upstream (`b5d702647`)                                               | low      | Center on the cap height                                                                                                            |
| E77-14 | Extract Pages / Encrypt / Decrypt "From" path                                       | 100%                                   | `findings/E77-14-extract-from-100.png`                                                                     | 8 blank columns between `tmp\` and `e77-audit.pdf`; the same path under "Save as" has 1                                                                                                                    | `src/PdfTools.cpp:326`–`333` places the name after the directory's measured width, which includes measurement padding                                                                                                                                                                 | upstream (`956085d48`)                                               | low      | Measure without padding, or draw the path as one string with a muted prefix                                                         |
| E77-15 | Sidebar and notification ✕                                                          | 100%                                   | `findings/E77-15-sidebar-close-100.png`, `E77-15-tab-close-100.png`                                        | The sidebar ✕ is 7×8 px of 2 px strokes in a 26×16 box and reads as a blob; the tab ✕ is 9×10                                                                                                              | `src/gui/VirtCtrl.cpp:3231`–`3233`: inset `r.dx / 3`, fixed 2.0 px stroke                                                                                                                                                                                                             | upstream                                                             | low      | Match the tab ✕ size and scale the stroke with DPI                                                                                  |

Looked at and not reported: page and canvas share the theme color, so pages
have no edge (deliberate, [features](features.md#chrome-style-tabs)); the
thumbnail page-number pill matches the page in smart mode (deliberate);
ClearType fringes on dark backgrounds (Windows); the sidebar width does not
scale with DPI (a quarter of the frame by design); the toolbar wraps at 200%
in a 1100 px window; "Ctrl + B" shortcut text (upstream style); the floating
Find window's caption and native menus are drawn by Windows.

### Coverage

Covered:

- Main window (tab bar, toolbar, Bookmarks sidebar, canvas): Light 100/150/200%,
  Dark 100%, all 32 built-in themes at 100% (chrome and find bar).
- Hover: inactive tab, tab ✕, "+", toolbar button, caption close/maximize, menu
  button, bookmark row (Light 100/200%, Dark 100%).
- Find bar (Light 100/200%, Dark 100%, all themes 100%), floating Find window
  (Light 100%), command palette (Light 100/200%, Dark 100%), notifications and
  page info (notification mode), Thumbnails view, hovered overlay scrollbars
  (Light 100%), Home page (Light 100/200%, Dark 100%).
- Menu bar, File and third menus, canvas context menu (Light and Dark 100%;
  native, drawn at the system DPI).
- Dialogs, Light 100%: Settings/Advanced Settings, Change Theme, Zoom,
  Properties, About, Add Favorite, Change Scrollbar, Document Colors, Brightness /
  Contrast, Tab Color, Language, Extract Pages, Page Grid, Edit Favorites,
  Keyboard Shortcuts, Merge PDF, Run PDF Script, Open from URL, Inverse Search,
  Encrypt PDF, PDF Info, Navigate Files in Folder. Dark 150%: Advanced
  Settings, Change Theme, Zoom, Add Favorite, Extract Pages, Keyboard
  Shortcuts, About, Brightness / Contrast.
- Annotation editing: Edit PDF toolbar and the selected-annotation toolbar
  (Light 100%).

Not covered or not observed:

- Native 125% (the system DPI) was not captured on its own; real per-monitor DPI
  changes were not exercised. Under the override, native title bars, menus and
  common dialogs stay at the system DPI; that mismatch is a test artifact.
- Pressed states, keyboard focus rings, tooltips and drag feedback.
- The command palette's selected row: code selects row 0, but the inactive
  hidden-desktop window drew none. Caption glyphs were inactive gray in most runs.
- Favorites, Signatures and Layers views, the AI chat panel, read-aloud and
  auto-scroll bars, selection toolbar, presentation/fullscreen, ebook/CHM views.
- Go To Page, Change Background Color and Help: Keyboard Shortcuts opened
  no top-level window; file pickers and print dialogs are Windows'.
- High contrast; dialogs and menus at 200%; annotation UI beyond 100% Light.

## E89: Selection colors review (2026-11-17)

Debug app at `a93c8da28` (PDFium), hidden desktop, `PrintWindow`, all 32
built-in themes at `SUMATRA_DPI_OVERRIDE` 100 and 200 (both give the same
ratios). Contrast is WCAG. The toolbar was shown by keyboard selection over
a themed page (`smart`), a white page (`off`) and a full-page image of eight
saturated bands; hover uses the test cursor on its first button. Drivers,
tables (`*.tsv`) and crops are in the ignored `.work/e89-captures/before/`.

| Element                    | Current                                                                  | Measured (min–max over themes)                                                                                                                                                                               | Verdict                                                                                                                                                                                  |
| -------------------------- | ------------------------------------------------------------------------ | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Home list row outline      | 2 DIP rounded ring in `TextColor`; hover selects (E88)                   | Ring 4.65 (Greeny) – 20.1 (Dark) to the canvas                                                                                                                                                               | Passes 1.4.11 (3:1). Same stroke and color as the Fluent focus visual. One state: hover moves the selection, so selected and hovered never differ (upstream, E88)                        |
| Home thumbnail outline     | Same ring, 4 DIP outside the page                                        | Ring 4.65–20.1; page frame (`EdgeColor`) 1.61–2.09 inside the gap                                                                                                                                            | Passes. The gap and the page frame keep the ring apart from the page's text                                                                                                              |
| F12 page thumbnail outline | Same ring, 4 DIP outside the page frame, current page only               | Ring 4.65–20.1; frame 1.61–2.09                                                                                                                                                                              | Passes. No hover state (upstream had none)                                                                                                                                               |
| Selection toolbar card     | Tab strip color (`ThemeCardColorOn`), `EdgeColor` 1 px border, no shadow | Themed page: card 1.14 (Solarized Dark) – 1.55 (GitHub Dark), border 1.61–2.09. White page: light themes card 1.38–1.82, border ≥ 1.82; dark themes card ≥ 9.4. Bands: light themes 1.02–1.09 on yellow/teal | Reads as a separate surface on every page tried; on the bands by hue, not luminance. A gray image near the card's lightness would leave only the border; a shadow would fix that (owner) |
| Selection toolbar hover    | `ThemeHoverColorOn(card)`, half the selection step                       | 1.14 (Purpy) – 1.18 (Dracula) to the card, every theme                                                                                                                                                       | Visible and uniform; stronger than Fluent's subtle fill (about 1.05)                                                                                                                     |
| Selection toolbar icons    | `TextColor` on the card                                                  | 3.90 (Everforest Light) – 17.2 to the card, 3.38–14.7 to hover; Solarized Dark 4.18 / 3.57                                                                                                                   | Icons pass 3:1. The lows are each theme's own text on its own tab strip, as on inactive tabs                                                                                             |

No color changed. Left to the owner: a drop shadow under the selection
toolbar (Fluent elevation; neither upstream nor SolokPDF has one), and a
hover state for F12 thumbnails.

The owner overruled the outline verdict the same day: E94 draws the
selection in the selection color instead of a text-color ring. E91 gave the
toolbar card a raised surface, shared with the command palette, and a drop
shadow.

## Win32 menu reorganization (2026-11-20)

The baseline was `82f8882c1`. Git retains the original plan at `5822a840c`.
The migration table and native menu trees are in the ignored
`.work/menu-plan/` directory.

| Surface        | Before                                                                    | After                                                                                                       |
| -------------- | ------------------------------------------------------------------------- | ----------------------------------------------------------------------------------------------------------- |
| Menu bar       | File, View, Go To, Zoom, Selection, Read Aloud, Favorites, Settings, Help | File, View, Go To, Favorites, Tools, Settings, Help                                                         |
| Page margin    | Selection and Lens submenus appeared ahead of page favorites              | The page favorite comes first. Annotations, read aloud and page Lens remain available for the clicked page. |
| Text selection | Copy under Selection, Highlight under Annotations > Create From Selection | Copy and Highlight are the first two commands.                                                              |
| PDF image      | Copy and Save under Selected Image                                        | Copy Image and Save Image are the first two commands. Image Actions contains the editor and Lens commands.  |

The Win32 regression test failed on the old hierarchy before implementation.
The PDF/EPUB test checks the PDF Operations submenu after a tab switch. The
menu now reads the active document when File, View, Go To, Favorites, Tools
or Help opens. Read Aloud distinguishes the application menu from the canvas
menu. Picking an image, link or snippet still passes the original page or
canvas point.

PDFium and MuPDF both copied the link address, selected word and 2 × 2 red
image, saved that image as PNG and inserted a highlight and snippet at the
expected page or point. MuPDF exposed PDF image replacement and external
editing. PDFium hid both. File and Favorites rebuilds kept the custom viewer,
email, history and favorite routes.

Debug checks covered English and Japanese menus at 750 and 430 pixels.
The Japanese run used a local fixture for menu labels because the local
translation catalog was empty. The build inputs were restored afterward.
The native menu tests exercised Right Arrow, Enter, Esc, the hidden-bar
keyboard route and the Home and bookmark keyboard context menus. Both
engines opened attached PDFs.
A non-active tab kept its own Close target and offered a destination picker
when it had unsaved annotations.

The system-clipboard check in `issue-6360` skipped on the hidden desktop.
The menu test read and checked the pixels copied to the app-local clipboard.
Both engines opened the attachment save dialog, which the probe canceled. Email and
external viewers were checked through their entries in the rebuilt File menu.

The planned Debug tests passed on both engines. Targeted ASan runs passed
`solok-menu-layout`, `tab-menu-close`, `ctx-menu-reload` and
`ad-hoc-b65-menu-owner` on both engines.

## PDFium backlog fixes (2026-11-20)

### B78 Save As over a replaced source

The small and 33 MiB fixtures first returned success while leaving the
replacement PDF at the source path. Save As now uses PDFium's retained input
for that destination too. Debug passed `ad-hoc-pdfium-source-lifetime`,
`ad-hoc-pdfium-saveas` and `atomic-pdf-save`.

### B79 Escaped PDF names

The escaped layout fixture first opened in continuous view with `r2l=0`.
The scanner now decodes PDF name escapes for catalog, geometry and annotation
keys. Debug passed `ad-hoc-pdfium-catalog-layout`, including escaped and
compressed catalogs, escaped annotations and two cases that skip the catalog
query. The layout cases left the editor unloaded.

### E156 Retained encrypted PDF fingerprint

The 33 MiB fixture first saved the replacement PDF's fingerprint after its
path changed during the password prompt. PDFium now hashes the retained
input outside the global lock in 64 KiB chunks and uses that digest for both
credential formats. Debug verified the saved key against the original digest,
reopened the original in both engines and reused a previously saved DPAPI
password. A byte-range lock forced a fingerprint read failure and manual
opening still worked. A second tab acquired the PDFium lock during a paused
fingerprint.

ASan passed the password, source-lifetime and catalog-layout tests.

### D16 Concurrent PDFium cache repair

Both offline repair workers reproduced `EPERM` at the DLL rename when a
Windows handle shared reads and writes during publication. A worker now
rechecks the pinned bytes after a sharing error and retries for up to four
seconds. The Windows pin test passed 12 consecutive runs, restoring the DLL
and missing header while preserving an unchanged header's timestamp.

### R01 Unsaved edits in page-range output

At `6328b5fff`, extracting pages 1–2 kept an unsaved annotation edit, while
deleting page 3 brought back the saved annotation. Debug reproduced the
difference with both PDFium and MuPDF in the two page-range dialogs.

`b60944c3a` uses the live copy for both operations when the document is dirty.
The expanded [pdf-tools-encrypted test](../../tests/pdf-tools-encrypted.ts)
passed in Debug on both engines through the hidden desktop. It reopened plain
and AES-256 output to verify page count, text order, and annotation contents.
The original password opened the encrypted output, the source bytes were
unchanged, and the plain source tab retained its dirty and Undo state.

### R02 Applied redactions in tool output

At `17f4c84d2`, PDFium testing found five tools that reopened the saved PDF
and reproduced the redacted marker. Save Trimmed Pages As left the marker in
an obsolete PDF stream after removing it from the visible page.

`24c7c7000` uses a copy of the edited source tab when it has unsaved edits.
After redaction, the copy and trimmed export discard obsolete streams. MuPDF
keeps the live document's incremental xrefs so Undo can restore the edited
page. Trimming leaves text outside the CropBox in the PDF.

| Output                            | Input                    | Marker before the fix | Encryption after the fix |
| --------------------------------- | ------------------------ | --------------------- | ------------------------ |
| Compress, Decompress              | Open tab                 | Extractable           | Preserved                |
| Encrypt                           | Open tab                 | Extractable           | AES-256                  |
| Decrypt                           | Open tab                 | Extractable           | Removed                  |
| Extract Text                      | Open tab                 | In the text file      | Plain text               |
| Save Trimmed Pages As             | Open tab                 | In an obsolete stream | Preserved                |
| Bake, Extract Pages, Delete Pages | Open tab                 | Absent                | Preserved                |
| Merge                             | Open tab and added files | —                     | Preserved from first PDF |
| Convert to Images, print bitmap   | Open tab                 | —                     | Raster                   |

The [output test](../../tests/pdf-tools-encrypted.ts) passed in Debug and ASan
on PDFium and MuPDF. It verified that the marker was absent from extracted text
and decoded PDF streams. It also checked the unchanged source bytes and dirty
state, then restored the marker with Undo. The print bitmap, remembered-key
decryption and crop geometry tests passed in Debug.

### R03 Save As input selection

Started at `d3c056b50` with `CmdSaveAs` and `TestSaveFileAs`.
Adopted in `9c5fa91cb`. The controller supplies the suggested name, extension
and original input for both entry points. `CmdSaveAs` sends edited PDFs through
the annotation save API and rechecks the target after the file dialog.

Hidden-desktop Debug passed `ad-hoc-pdfium-memory`, `ad-hoc-pdfium-saveas`,
`ad-hoc-pdfium-source-lifetime`, `dialog-target-reentry`,
`pending-document-input` (Save As), `atomic-pdf-save` and `issue-6216`.
The tests covered attachment bytes, renamed and replaced sources, hard-link
destinations, committed edits, previous output on failure, and the PostScript
source copy and PDF conversion. Windows denied rename and deletion of the
large MuPDF source while it was open, so those two cases skipped.

ASan passed `ad-hoc-pdfium-memory` and `ad-hoc-pdfium-source-lifetime`.
`dialog-target-reentry` passed twice consecutively after its first run failed
to find the password edit control during MuPDF reload.

### R04 Page image export failures

Started at `42b542440` with `CmdConvertPdfToImages` and the conversion,
overwrite and output-folder tests (`issue-5991`, `issue-6439`, `issue-6424`).
The [regression test](../../tests/convert-images-partial.ts) reproduced a
silent partial export by blocking one of two PNG paths with a directory.

Adopted in `4e85c079b`. The warning reports the number saved and the failed
page ranges. Successful images stay on disk. If every page fails, the
conversion dialog stays open for retry.

Hidden-desktop Debug and ASan verified full success, partial success and
total failure with PDFium and MuPDF. The tests checked the warning text and
the output files. Debug also passed `issue-5991`, `issue-6422`, `issue-6424`,
`issue-6439` and `issue-6505`.

### R05 PDF tool source tabs

Started at `0310a8b62` with the Win32 PDF tool dialogs and the existing
`convert-images-partial`, `dialog-target-reentry` and `pdf-tools-encrypted`
tests. Before the fix, Convert to Images opened on page 2 of A and saved page
1 of B when B was selected.

Adopted in `4eb370bdf`. The dialogs resolve the load of the tab that opened
them. Page and selection image exports use its renderer and rotation.

Hidden-desktop Debug and ASan passed
[`convert-images-partial`](../../tests/convert-images-partial.ts) on PDFium and
MuPDF. With B selected and rotated, the exported PNG matched A's page 2
byte for byte. Reloading or closing A, reopening the same path, and keeping a
same-path duplicate after closing A all warned and produced no files.

Debug also passed `pdf-tools-encrypted` on both engines, `dialog-target-reentry`,
`issue-6439`, `issue-6505`, `issue-6127`, `convert-epub-to-pdf`, `issue-1930`
and `issue-6459`.

### R06 PDF tool pending input

Started at `4b6587c5d` with Bake and Extract Pages and the existing
`pending-document-input` and `pdf-tools-encrypted` tests. Both engines lost
a pending form choice when the tool took focus. Bake omitted the selected
value and page extraction kept the original value.

Adopted in `06e0080b1`. The Win32 file-tool dialogs commit input in
their source PDF before taking focus. A commit that closes or replaces the
source aborts the tool.

Hidden-desktop Debug and ASan passed
[`pdf-tools-pending-input`](../../tests/pdf-tools-pending-input.ts) with both
engines. The test checks export values and unchanged source files for
text fields, choices, FreeText and annotation comments. It also checks tab
closure during commit and a pending choice in another window.

Debug also passed `pdf-tools-encrypted` on both engines and
`convert-images-partial`.

### R07 R08 R29 PDF tool output

Started at `700129614` with the Extract Pages and Merge PDF input copies,
the Win32 tool dialogs, and `atomic-pdf-save`, `pdf-tools-encrypted` and
`pdf-tools-pending-input`.

Both engines left an empty input copy when the annotated PDF failed to save.
Extract Text also truncated an existing output when the source could not be
reopened. MuPDF's Bake and Clean writers remove the output before writing it.

Implemented in `4989aa7dd`.

- R07 adopted. Extract Pages and Merge own temporary input copies through
  every exit from the operation.
- R08 adopted. Single-file PDF and text tools stage their output beside the
  destination, then flush and replace it after the write succeeds. Extraction
  from XPS and EPUB uses the same full-save path as other generated PDFs.
- R29 adopted. The existing [atomic save test](../../tests/atomic-pdf-save.ts)
  now checks previous bytes, temporary inputs and outputs, the reopened PDF's
  text and annotation, and the original tab's dirty and Undo state. The
  encrypted and pending-input tests cover page selection, edit contents,
  password handling and source identity.

Hidden-desktop Debug passed all 28 cases of `atomic-pdf-save`,
`pdf-tools-encrypted` on both engines, `pdf-tools-pending-input` and
`issue-6509` (XPS and EPUB). ASan passed all eight `atomic-pdf-save`
PDF tool cases and `pdf-tools-pending-input` on both engines. The ASan
run completed after Debug released the shared test directory.

### R18 R19 palette and trimmed pages

Started at `fd02533ca`. The PDFium palette test reproduced R18 on an annotated
PDF. Opening the reverse tab switcher changed the editor state from `none` to
`loaded` before the user chose a tab.

Both changes were adopted in `7f3de27e5` and verified on one hidden-desktop
Debug build.

- R18. [The palette editor test](../../tests/ad-hoc-pdfium-palette-editor.ts)
  passed forward and reverse selection in strip and MRU order, including
  closing a candidate and selecting the next tab on Ctrl release. The editor
  stayed unloaded. Both the ordinary palette and an explicit annotation search
  from the tab switcher found the compressed note.
- R19. The native menu, command palette and save action share the same
  trimmed-PDF check. [The availability test](../../tests/palette-command-availability.ts)
  passed for whole pages, a manual crop and automatic margins on PDFium and
  MuPDF. It checked the menu checkmark, command availability and whether a
  file was written. [The export test](../../tests/issue-6520.ts) reopened
  the output on each engine and verified both pages' crop dimensions.

### R15 R30 R31 R32 reload CI and decrypt

Started on 2026-11-21 at `0db2295fb`. The entry points were tab selection
and the canvas timer, the hosted test runner and the Decrypt PDF command.
The product and runner changes landed in `b7d3dcd82`.

- R15 adopted. The previous build lost an external write immediately after
  saving annotations on both engines. Tab selection and the timer now share
  the file-stability, save-notification and password rules. Debug passed
  [auto-reload-unsaved](../../tests/auto-reload-unsaved.ts),
  [background-tab-reload](../../tests/background-tab-reload.ts),
  [reload-debounce](../../tests/reload-debounce.ts) and
  [ctx-menu-reload](../../tests/ctx-menu-reload.ts) with both engines.
  The targeted save-notification test also passed on both engines after
  restricting the saved-version match to one notification. It reproduced the
  loss of a later replacement that preserved size and modification time.
- R30 adopted. An intercepted timeout in the previous runner tried to kill by
  executable name while the next test started before the timed-out body ended.
  [The runner test](../../tests/github-ci-runner.ts) verified that a timeout
  now stops the worker, child and grandchild before the next test starts.
  A same-name process outside the job survived. The visible-window probe
  verified that a child job inherits the local hidden desktop.
- R31 adopted. Runtime skip and partial results have their own counts.
  The runner test exercised both outcomes, a pass and a failure.
  The named `keyboard-ime` run passed with Japanese IME available.
- R32 adopted. [Decrypt PDF](limitations.md#decrypt-pdf) records the menu
  and palette entries, the credentials used by each engine and the output
  encryption state. [The remembered-key test](../../tests/pdf-decrypt-remembered-key.ts)
  passed. A pinned Home tab in the initial build directory invalidated the
  encrypted-tools test's tab-zero assumption. [The encrypted-tools test](../../tests/pdf-tools-encrypted.ts)
  passed on both engines from a clean Debug stage.

### R09 R10 signature lookup and redacted page bounds

Started at `f51599fe6` on 2026-11-21. The batch covered the signature bar and
document information, and the page bounds used by content-based zoom. Both
changes landed in `56e5d43d8` and shared one Debug and one ASan build.

- R09 adopted. PDF signature detection and source selection use the engine's
  signature queries. The worker borrows the selected source while retaining
  its owning engine. The signature-status test passed on PDFium and MuPDF in
  Debug and ASan. Unsigned PDFs kept the editor unloaded. PDFium's fixture
  also covers a signature dictionary with no contents. Debug `sig-validation`
  passed on both engines, and `issue-1909` passed the separate OFD verdicts and
  trust checks. [Signature status](../../tests/ad-hoc-pdfium-sig-status.ts) ·
  [PDF verdicts](../../tests/sig-validation.ts) · [OFD](../../tests/issue-1909.ts)
- R10 adopted. The pre-fix Debug build applied the markup but left Fit
  Visible at 347.389%. PDFium now asks the edited page for its content box.
  Apply, Undo and Redo refresh the layout cache. The zoom regression passed
  on both engines in Debug and ASan. Debug redaction tests checked rendering,
  search, links, print clones, unchanged pages and partial failures. The form
  cache test passed on both engines. [Zoom](../../tests/ad-hoc-pdfium-fit-content.ts) ·
  [Redaction and Undo](../../tests/ad-hoc-pdfium-redaction-undo.ts) ·
  [Partial failures](../../tests/redact-partial.ts) · [Forms](../../tests/form-text-cache.ts)

R11 is next. The existing print and thumbnail callers can retain a live
redacted engine. Undo during an active print job still needs verification.

### R11 R12 R16 R17 print, reads and input

Started at `20e7581b0` on 2026-11-21. Entry points are classic and Windows 11
printing, the thumbnail worker, hover/paint and link actions, pending document
input, and Win32 key dispatch. Existing coverage includes redaction Undo,
sidebar close, busy renders, PDFium Try reads, pending document input, and
keyboard input targets. R11 and R16 landed together in `298659fed`.

- R11 adopted. In the pre-fix Debug build, Undo restored `SECRETWORD`
  in the engine already acquired for printing. Both print paths now take
  an independent in-memory copy when there are applied redactions. The
  redaction regression compares print pixels and extracted text before and
  after Undo and checks the tab's journal, dirty state and original file.
  Sidebar thumbnails need the open document and use a generation to
  reject superseded results. The palette needs a retained engine while
  its worker runs and can share the edited document for redactions.
  Debug and ASan passed the redaction, print-band and sidebar close checks
  on both engines. Debug also passed the print confirmation and close test.
  The print probes use in-memory output. Physical printing and the
  Windows 11 preview remain unverified.
  [Redaction and Undo](../../tests/ad-hoc-pdfium-redaction-undo.ts) ·
  [Engine ownership](architecture.md#状態遷移)
- R12 held. PDFium link hover and outlines can parse a cold page after
  acquiring the lock. Text hover uses the cache and starts background
  extraction when needed. Explicit link actions may wait for a complete
  decision. Pending/partial text and the test that holds the editor lock
  passed. Citations on cold text returned in 0.1 ms on PDFium and 0.3 ms
  on MuPDF on the local fixtures. Reopen with a document and a timing
  that identifies synchronous cold-page work delaying hover or paint.
  [Try reads](../../tests/ad-hoc-pdfium-try-reads.ts) ·
  [Hover](../../tests/ad-hoc-e120-busy-hover.ts) ·
  [Read contracts](architecture.md#読み取り-api-の契約)
- R16 adopted. The registration for form input, in-place FreeText and
  annotation contents supplies both auto-reload deferral and ordered
  commits. Each commit verifies the original tab, controller and engine.
  Debug passed all 56 pending-input cases, automatic reload, PDF tools
  and Quit with pending input. ASan passed the eight tab-close cases.
  [Pending input](../../tests/pending-document-input.ts) ·
  [Auto reload](../../tests/auto-reload-unsaved.ts) ·
  [PDF tools](../../tests/pdf-tools-pending-input.ts)
- R17 retained the existing routing. The posted message's HWND selects
  the accelerator table. A Vim/count prefix needs a document message
  and actual document focus. The distinction lets a find edit retain
  text input when a key is posted to its combo or popup and lets toolbar
  focus use normal document shortcuts without starting a prefix.
  The keyboard targets and Japanese IME tests passed in Debug.
  [Keyboard targets](../../tests/keyboard-input-targets.ts) ·
  [IME](../../tests/keyboard-ime.ts)

| Message target      | Actual focus    | Accelerator table | Vim/count  |
| ------------------- | --------------- | ----------------- | ---------- |
| Frame or canvas     | Frame or canvas | Document          | Eligible   |
| Frame or canvas     | Another control | Document          | Ineligible |
| Find combo or popup | Find edit       | Edit              | Ineligible |
| Bookmarks tree      | Bookmarks tree  | Tree              | Ineligible |
| Toolbar             | Toolbar         | Document          | Ineligible |

The Debug batch passed all 14 invocations. The ASan batch passed all five
after the Debug run released the shared test staging directory.

### R20 settings across windows

Started at `782608c83` with Advanced Settings, palette value changes and the
file watcher. The [E11 results](#e11-settings-application-2026-11-09) cover
in-memory application and persistence.

The dialog and palette value path rebuilt menus and toolbars twice per window.
The external reload path rebuilt menu items but skipped showing or hiding the
menu bar. The common window refresh now applies visibility before replacing the
menu and updates layout once. The existing external reload test checks that
two open windows hide and show their title-bar menus after file edits.

R20 adopted in `a5dd0505f`. Hidden-desktop Debug passed
`adv-settings-external-reload`, `adv-settings-home-reload`,
`command-palette-settings`, `ad-hoc-b70-settings` on both engines,
`ad-hoc-shortcuts-dialog` and `ad-hoc-pdfium-theme-switch`.
B70 skipped translated labels because the build has no translation assets.
External reload still regenerates commands and their menu IDs. Further
setting-specific refresh changes would need evidence of a remaining cost.

### R23 R24 recoloring and thumbnail publication

Started at `a5dd0505f`. The [color policy](#e21-color-stage-policy-2026-11-10),
[reflowable thumbnails](#e46-reflowable-thumbnail-colors-2026-11-15) and
`ad-hoc-pdfium-thumb-theme` cover the document, F12 and Home paths.

- R23. The Home key mapped adjustments `(0, 0)` and `(1, -31)` to the
  same value. Home compares the captured view options by value, including
  file-specific brightness and contrast. The document cache compares those
  same color input fields for its generation.
- R24. The PNG writer removed the old sidecar before attempting to replace
  the PNG. Win32 now stages a neutral PNG containing the color metadata and
  publishes it with one rename. Older cache entries can still use a sidecar.

Both adopted in `f2ecf8b72`. Hidden-desktop Debug passed seven invocations.
`ad-hoc-pdfium-thumb-theme` passed on both engines, including the adjusted
photo pixels, a rejected read-only PNG replacement, preservation of the old
PNG and sidecar bytes, retry, and a dark/light switch after restart.
`theme-pdfium-cache`, `f12-gray-thumbnail` and `epub-theme-restyle` passed.
The single-cover and bulk Home regression runs passed on both engines.

### R12 R13 R14 R21 R22 PDF open and reads

Started at `f2ecf8b72` with the PDFium open path, `PageTextCache` and the
render lock. Prior coverage includes [retired text](#e42-retired-page-text-2026-11-15),
[catalog loading](#e60-catalog-read-at-load-2026-11-16),
[shared file buffers](#e65-shared-file-buffer-2026-11-16) and
[engine contention](limitations.md#engine-contention-e133).

- R13 held. PDFium skips enumeration for unlabeled files. For labeled files
  it caches strings under the PDFium lock and derives the largest numeric
  label. Reverse lookup returns the first matching label. The existing
  `ad-hoc-pdfium` label case checks roman and decimal toolbar labels and a
  jump by label. Reopen when a labeled document shows a material first-display
  cost that this pass accounts for.
- R14 held. The small-file scan can suppress unnecessary catalog and editor
  queries. File-backed inputs from 32 MiB keep conservative defaults
  for those queries and PDFium geometry. E60, E65, E68 and the catalog fixture
  cover the existing design. Reopen with matched inputs that show a cost or a
  feature discrepancy attributable to the shared cutoff.
- R21 adopted for text lifetime. Replacing a second partial extraction with
  full text freed the previous partial extraction despite outstanding borrows.
  The document's retired list now owns replaced partial text until engine
  destruction. The existing lifetime unit test keeps a borrow through two
  refreshes. E42's unchanged-text reuse remains in effect. Reconsider earlier
  release after measuring retention in a long-running editing session.
- R22 held. Action reads cancel work sharing the lock and resume canceled
  renders. Some PDFium text and widget API calls have no cancellation point.
  Reopen with a real wait attributed to a producer whose scheduling can change.

R21 landed in `f0ee85358`. The SolokPDF unit runner passed in Debug and ASan.
Hidden-desktop Debug passed `form-text-cache` on both engines, including search,
selection and Undo/Redo, and `ad-hoc-pdfium-try-reads`.

R12 remains held. `ad-hoc-e120-busy-hover` passed on both engines, including
cold citation text, a busy link, and retry after lock release. The cold read
and paint probes did not reproduce a stop on these fixtures. Reopen with a
document that reproduces a hover or paint stall during cold page analysis.

### R25 multiple-page image export

Reviewed at `f0ee85358`. `ConvertPdfToImagesDialog::DoIt` resolves the source
tab, captures its rotation, then renders and writes each page on the UI
thread. PNG recompression already uses a worker. The
[R04](#r04-page-image-export-failures) and [R05](#r05-pdf-tool-source-tabs)
Debug and ASan runs verify partial output, retry and the source tab. Those
two-page checks provide no evidence about how long a typical batch blocks input.

R25 held. An asynchronous render needs source ownership, cancellation and
safe completion after the dialog or tab closes. Reopen with a representative
export that demonstrates a material input delay. This review changed no code.

### R26 R27 R28 build and distribution

Started at `f0ee85358` with the SolokPDF build wrapper, the loose portable
folder and the [existing ZIP smoke test](../../tests/ad-hoc-solok-portable.ts).

- R26 retains the current product configuration. The wrapper always enables
  `SOLOKPDF_PDFIUM`. It selects SolokPDF's identity, menu policy and disabled
  updater at compile time. Runtime engine selection works within that same
  build. A separate build flag would serve a product variant that is outside
  the current build matrix. See [portable identity](#phase-5-portable-development-identity).
- R27. The loose folder used to overwrite files in place without retiring old
  ones. Its staging manifest keeps track of managed names, including the
  optional PDB. Restaging removes retired managed files and preserves other
  entries. The first tracked build also preserves files left by an older
  untracked build. The ZIP uses this run's runtime and notice list.
- R28. [Debug build selection](testing.md#choose-a-debug-build) records which
  path runs asset generation and stages the portable outputs. Quick remains
  available for app tests.

R27 and R28 landed in `15f2231ef`. Normal Debug built the app, DLLs and tools
and staged a 64-file ZIP. On the hidden desktop, the existing smoke test
opened a sample PDF from a fresh extraction. Its new restaging case removed
an obsolete nested notice and PDB, preserved local settings and notes, and
checked the ZIP contents. `ad-hoc-solok-coexist` passed on both engines.
The normal build reached asset generation. The missing website checkout
left the manual and PDF examples unverified locally.

### E157 closure

Rechecked the remaining items at `aadc657b1`. Git retains the completed
review plan at `77cbdd1ee`.

- R12 retains the existing hover and paint reads. They skip a busy lock.
  PDFium's first link lookup can do page analysis on the calling thread.
  Later reads reuse the page's element list. Text hover uses background
  extraction, and explicit actions can wait for a complete result.
- R13 retains eager labels. Unlabeled documents skip enumeration. The
  labeled path computes the toolbar's logical total and supports reverse
  lookup from the first display.
- R14 fixes the geometry discrepancy reproduced by the 33 MiB `/UserUnit`
  fixture. PDFium reads geometry from the existing catalog/render probe when
  the small-file scan cannot rule out an override. Small files with no
  relevant keys still skip the probe at open.
- R21 retains replaced buffers until engine destruction. Callers borrow text
  and coordinates without a release operation, so earlier reclamation would
  require changing the borrow contract.
- R22 retains serialized PDFium calls and cancellation of competing renders
  for complete action reads. The pinned PDFium API requires serialization.
  [Engine contention](limitations.md#engine-contention-e133) records the calls
  without cancellation points.
- R25 moves DPI checks, rendering and writing to a worker that retains the
  starting engine and rotation. Closing the dialog cancels the remaining
  pages. The existing image-export test parks the second page and closes the
  dialog while the render is still parked. Documents with multiple chapters
  still export synchronously because layout updates can renumber pages.

Hidden-desktop Debug passed `ad-hoc-pdfium-pagebox` (17 cases at two zooms),
`ad-hoc-pdfium-catalog-layout`, `convert-images-partial`, `issue-6439` and
`issue-6505`. The source-tab check compares decoded pixels so background PNG
recompression can finish independently of the test.
Hidden-desktop ASan passed `convert-images-partial` on both engines.
`lint-posted-tasks` also passed.

## E158 reader review

The review examined Windows revision `91f27f5d9`. At `38b0a3ccd`, all six
findings still applied. Git retains the original report at `38b0a3ccd`.

The baseline PDFium Debug run completed 314 rounds in two minutes on the
hidden desktop. Each round opened two small PDFs, zoomed, scrolled, searched,
switched tabs and closed all tabs. Across 12 samples at 10-second intervals,
GDI objects stayed at 262 and handles fell from 517 to 514. Private bytes
passed the test's growth check. Long sessions and shutdown resource release
were outside this check. [Repeat test](../../tests/ad-hoc-pdfium-leak.ts)

At 750 px wide, the baseline menu checks passed link copying, image saving,
zoom changes and opening a file from Home. [Menu test](../../tests/solok-menu-layout.ts)

| Item | Commit      |
| ---- | ----------- |
| 1A   | `ea62f30f9` |
| 1B   | `0a324fe81` |
| 2A   | `e911a1685` |
| 2B   | `95c058aba` |
| 3A   | `34b196a1d` |
| 2C   | `78535b9d8` |

### 1A — Preserve existing images on save failure

Fixed. Image encoders write to a staged file in the destination directory.
Publication follows a successful write and flush. PNG recompression starts
after publication.

Hidden-desktop Debug passed `convert-images-partial` and `issue-6127`.
On both engines, blocking replacement preserved the original PNG and BMP
fixture bytes and left no staging files. Allowing deletion while denying
writes produced complete images. Intentional replacements matched reference
dimensions and pixels. Partial failures still reported the failed pages and
kept the successful output.

### 1B — Honor the image overwrite preview

Fixed. The worker receives the overwrite decision for each previewed output.
It publishes new files with a rename that fails on collision. A changed page
selection refreshes the preview before the button can start an export.

Hidden-desktop Debug passed `convert-images-partial` on both engines and
`issue-6439`. The actual Convert and Overwrite buttons kept page 2's late
arrival byte-for-byte and reported “Saved 1 of 2 images. Failed pages: 2”.
Page 1 matched the reference pixels and dimensions, including when its
replacement was approved. Use New Names preserved the old bytes and wrote
two images matching the references.

### 2A — Keep search progress in its window

Fixed. Count batches retain the last progress page of their own window.
Starting a new count resets the page, and both update paths check the epoch.
Hidden-desktop Debug passed `find-ui-state` and `ad-hoc-find-tab-switch` with
PDFium and MuPDF. With the callbacks delivered as A-2, B-80, then A's partial
count, A displayed `4 A-2` and B kept `B-80`. B finished with 80 matches. A's
replacement term finished with two matches and rejected the old partial update.

### 2B — Expose Home history to UI Automation

Fixed. Home exposes file entries with folder-qualified names, selection and
invocation, plus the Open link. The provider resolves each item against the
current Home results and invalidates references when those results change
or the Home canvas is left.

Hidden-desktop Debug and ASan passed `ad-hoc-home-uia` in list and thumbnail
views. The external client selected one of two same-named PDFs without
moving focus from the search edit, found the Open hyperlink and opened the
intended PDF. References held across filtering, switching to a document and
closing the original window returned `UIA_E_ELEMENTNOTAVAILABLE`. The process
remained alive in a second window for the close check.
The existing `ad-hoc-uia` document text and point queries passed in Debug.

### 3A — Preserve the About links

Fixed. The upstream source row explicitly requests build metadata. SolokPDF
uses its static labels and link targets.

Hidden-desktop Debug passed `ad-hoc-about-links` on the first display and
after closing and reopening About. The displayed source linked to the fork,
licenses linked to the fork's AUTHORS, and the footer linked to the upstream
website and manual. The test read each rendered link's target without
opening a browser.

### 2C — Explain an empty Home search

Adopted. The 820 × 640 Debug capture before the change showed a blank result
area and an unrelated navigation tip. The revised list and thumbnail
screens show “No matching files” at the start of the results area, with
Open still visible. The general tip returns when the filter clears.
The first-run screen keeps its tip and has no search failure message.

One history collection per layout supplies the unfiltered count, ordered
matches and filter words. The cue, layout cache, visible entries and UIA
use that result. The unfiltered count still controls header alignment.

Hidden-desktop Debug passed `ad-hoc-home-empty-search`, `home-two-windows`,
`home-tip-double-click` and `ad-hoc-e88-home-focus-hover`. Captures and
assertions covered first-run empty, one match, no matches and Esc in both
views. Filtering and clearing the first window left the second window's
filtered entry and selection intact.
`ad-hoc-home-uia` also passed on the resulting layout.

The visual checks used English. Japanese UI and screen-reader speech were
outside this verification, as were ng and hosted Release.

## B80 Favorites context menu (2026-11-29)

The Debug regression test reproduced the deletion of both Alpha and Beta from
Alpha's filtered row. The revised menu removes Alpha alone. The document group
has its own removal label. Adding a favorite while that menu is open cancels
the stale removal. Reopening the menu removes the current group.

Hidden-desktop `ad-hoc-favorites-context-menu` passed in Debug with PDFium and
in ASan with PDFium and MuPDF. Debug also passed `ad-hoc-favorites-filter-scroll`
and `edit-favorites`.

## B80 Home context menu (2026-11-29)

The Debug regression test reproduced file removal commands on blank Home
space with a selected row. Hidden-desktop Debug and ASan passed
`ad-hoc-home-context-menu` in both Home views. The margin and heading offered
no file removal. The keyboard menu opened beside Alpha and removed Alpha
from history after the selection moved to Beta. Both files stayed on disk.

## B80 virtual buttons and custom colors (2026-11-29)

The toolbar's Open button originally launched the file picker on right-button
release. Ordinary virtual buttons now act on left-click. The toolbar keeps
its right-click drop-downs. The color dialog opens **Remove this color** from
a custom swatch. Esc retains the colors. Choosing the item removes the
clicked color.

Hidden-desktop Debug passed `toolbar-hover-dropdown`, `annot-color-dropdown`,
`ad-hoc-toolbar-dropdown`, `ad-hoc-color-context-menu`,
`ad-hoc-virtual-tree-focus` and `find-history-alt-down`.
A Debug probe opened Read Aloud with the right button and turned back a page
with the right button in presentation mode.

## B80 annotation context menus (2026-11-29)

The page menu uses the clicked annotation. Blank space cannot act on the
selection. Highlight annotations offer Delete but have no Cut or Copy action.
Deleting the clicked annotation while its menu is open cancels the pending
action. The annotation list captures its target set when it opens the menu.

Debug reproduced Cut targeting the selection from blank space and Delete
targeting the newly selected row after filtering the annotation list. The
final `annot-cut-paste` and `issue-6365` tests passed with actual right-button
messages. `issue-5933`, `ctx-menu-reload` and `solok-menu-layout` also passed.

The final ASan build passed `annot-cut-paste`, `issue-6365`,
`ad-hoc-favorites-context-menu`, `ad-hoc-home-context-menu` and
`ad-hoc-color-context-menu` on the hidden desktop with PDFium and MuPDF.

## B80 bookmark highlight menu (2026-11-29)

The F12 Bookmarks row, blank space and header menus offer **Highlight Only
the Current Item**. The checkmark reads `TocHighlightAllMatches = false`.
The command uses the settings apply path shared with Advanced Settings and
the `=` palette.

On the hidden desktop, Debug `ad-hoc-toc-highlight-menu` passed with PDFium
and MuPDF. Selecting the real popup item in both directions removed and
restored the ancestor and same-page peer fills in both open windows. The
current row stayed highlighted. Page position, expanded and collapsed rows,
and the bookmark query stayed in place after menu, settings and palette
changes. Both saved values produced the matching checkmark and row fills
after restarting with disposable app data.

Debug also passed `toc-highlight-all`, `toc-expand-chapter`,
`ad-hoc-virtual-tree-focus` and `command-palette-settings`.

## B80 bookmark row and blank-space menus (2026-11-29)

With another row selected, the Win32 popup copied the clicked bookmark's
title, navigated to its page and removed its favorite. The chapter commands
and **Collapse Same Level** used the clicked row. Blank space offered
whole-tree expansion and collapse, levels 1–3, the current page's bookmark
and bookmark search. The search command focused the edit box. Clearing the
search restored the tree, including from zero matches. Changing the search
while a row menu was open canceled the old row action.

The Menu key and Shift+F10 used the selected row in the focused tree. The URL
copied correctly and Open Link reached the test shell-launch block. The text
attachment saved byte-for-byte and the PDF attachment opened in the app.

Hidden-desktop `ad-hoc-toc-context-menu` passed in Debug and ASan with PDFium
and MuPDF. Debug also passed `ad-hoc-toc-highlight-menu` in both engines,
including switching the highlight from the row, blank space and header.
`toc-expand-chapter`, `ad-hoc-virtual-tree-focus` and `keyboard-input-targets`
passed with both engines.

Bookmark page numbers and title wrapping need virtual-tree rendering
support. [B81](backlog.md#open)

## B80 thumbnail context menus (2026-11-29)

On the hidden desktop in Debug, PDFium and MuPDF both used thumbnail 2
while page 1 was displayed, in the sidebar and thumbnail navigation.
**Go to Page** opened page 2. Adding and removing Beta affected page 2 and
kept the page 1 favorite. The PNG was 900 × 600 with the green page 2
content. The extraction dialog started at page 2 and wrote a one-page
PDF containing `PAGE BETA`. The source PDF bytes matched the original.

**Close** in blank space dismissed the sidebar view or the navigation
window. The Menu key and Shift+F10 targeted the selected thumbnail while
the pointer was over another page. Changing the current page with the
popup open kept the clicked page as its target. Switching tabs canceled
the previous document's action. Hit testing uses the visible thumbnail
bounds, including when the trailing row gap is clipped in the grid.

The menu offered image export for a single-page PDF and a CBZ. It offered
extraction for a multi-page EPUB handled by MuPDF. In restricted mode the
PDF row offered **Go to Page** only.

The thumbnail menu regression passed on the hidden desktop in Debug
and ASan with both engines.
Debug also passed `sidebar-thumbnails`, `sidebar-thumbnails-wheel`,
`command-palette-thumbnails`, `ad-hoc-toc-context-menu`,
`pdf-tools-pending-input`, `pdf-tools-encrypted` and `issue-6509`.

[Regression test](../../tests/ad-hoc-thumbnail-context-menu.ts)

## B80 Favorites menu actions (2026-11-29)

The Favorites sidebar and tab share the same row and blank-space menus.
The Menu key went to the selected favorite on page 2. Shift+F10 opened it
in a new tab, and the original tab kept page 1. Right-clicking a document
group expanded and collapsed it. The blank-space menu cleared the filter,
toggled sorting and opened Edit Favorites.

Deleting filtered Alpha kept Beta. Adding a favorite while the document
group menu was open canceled the stale deletion.

The hidden-desktop regression passed in Debug and ASan with PDFium and
MuPDF. Debug with PDFium also passed `edit-favorites`,
`ad-hoc-virtual-favorites`, `ad-hoc-toc-context-menu` and `solok-menu-layout`.
[Regression test](../../tests/ad-hoc-favorites-context-menu.ts)

## B80 sidebar header, signature and layer menus (2026-11-29)

The header menu switches views, closes the panel, toggles auto-hide and
shows the settings for the current view. The scrollbar entry identifies its
app-wide scope and opens the existing dialog.

On the hidden desktop in Debug, both engines switched views, changed the
thumbnail fallback and Favorites sort checks, opened the scrollbar dialog,
toggled auto-hide and closed the panel. Right-clicking a signature left the
current page in place and opened Signature Properties for the clicked row.
The Menu key opened the selected signer's certificate.

On MuPDF, clicking one layer and selecting another with the keyboard affected
the intended rows. Restoring default visibility restored the original page
colors and cleared the saved override. A changed layer list invalidated the
open menu's row action.

The menu probe passed in ASan on both engines, including switching away from a
signed document with its menu open. Debug also passed
`ad-hoc-toc-highlight-menu`, `ad-hoc-thumbnail-context-menu` and `issue-6486`.

## B80 page and outside-page menus (2026-11-29)

`solok-menu-layout` passed on the hidden desktop with Debug PDFium at 750 px
and MuPDF at 430 px. It selected text on the other page of a book spread,
verified the active-page command still used the active page, and chose Fit
Width from outside the page. It also checked that Count Words is absent when
nothing is selected. The Japanese run lacked bundled translations and failed
the existing Tools label check.

## B81 virtual bookmark labels and wrapping (2026-11-29)

The F12 row, blank space and header menus expose `ShowTocPageNumbers` and
`TocWrapText`. The tree aligns printed page labels and uses the same row heights
for drawing, scrolling, hit testing, keyboard navigation and accessibility.

`issue-1139` and `toc-native-scroll` passed with Debug PDFium and MuPDF on
the hidden desktop. They cover the roman and prefixed page labels, row heights
at different widths, vertical scrolling, clicking a wrapped child title,
keyboard navigation and changing the settings from the bookmark menu.
`ad-hoc-toc-highlight-menu`, `ad-hoc-virtual-toc-large` and `toc-selection-visible`
also passed in Debug. `toc-native-scroll` passed with both engines in ASan,
and `ad-hoc-tree-lifetime` passed in ASan.

## B80 selection and object context menus (2026-11-29)

The canvas menu puts selection actions first only over that selection. The
keyboard opens the menu for the selected text or region, then the active page.
The menu can follow the clicked link, open a file attachment and edit the
clicked annotation. It rechecks the page element before opening or editing it.

`solok-menu-layout`, `attachment-open-external`, `annot-cut-paste`,
`ctx-menu-reload` and `text-snippets` passed with both engines in Debug.
`ad-hoc-e123-busy-actions` passed with both engines, and `ctx-menu-reload`
passed with both engines in ASan.

## B80 tab and menu bar actions (2026-11-29)

The tab menu offers movement, reload, rename and close for the clicked tab.
Empty tab bar space shares the tab actions in File → Tabs. View → Window
Layout includes the sidebar views and app-wide scrollbar control.

`tab-menu-close` passed in Debug and ASan. It checked moving, reloading and
closing an inactive tab, reopening it, adding and closing an extra Home tab,
and closing the window while its tab menu was open. `solok-menu-layout`
checked File and View, hidden menus and fullscreen recovery in Debug.

## B80 Home row and view actions (2026-11-29)

`ad-hoc-home-context-menu` passed on the hidden desktop with Debug PDFium.
It exercised list and thumbnail views, view and sort changes, the reading
progress check, copying a selected path, and opening the same file in a new
window and a new tab. The explicit new-tab action preserved the extra Home tab.

## B80 toolbar and find menus (2026-11-29)

The toolbar menus expose display and button settings. The compact find bar
offers history, search options and the floating Find window. Its result menu
copies the clicked excerpt or moves to that match.

`toolbar-hover-dropdown`, `selection-toolbar-stays`, `find-history-alt-down`,
`find-window-layout` and `find-float-switch-results` passed in Debug.

## B80 list and auxiliary-view menus (2026-11-29)

`annot-filter-toolbar` deleted the two selected annotations. `issue-6372`
removed the keyboard selection, restored the selected pages from a row
and inspected the blank grid menu. `hex-view` checked the visible bytes
and the mouse and keyboard offsets. All three passed in Debug with PDFium
and MuPDF, and again in ASan with both engines.

Debug also passed `navigate-files-delete-selection` with path copy,
`tab-group-autosync` with restore, `ad-hoc-b70-settings` with a single-setting
reset, and `ad-hoc-shortcuts-dialog` with a command-row copy.

A disposable Markdown document in WebView2 verified selection and link copying,
opening an in-document link, and suppressing these actions under `-restrict`.
An embedded test page exercised the manual host under ASan, including local
link navigation. An offline AI chat replay checked copying the selected text
and link. The published manual and Japanese labels need a build with the
website checkout and translations.
