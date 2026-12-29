# SolokPDF docs

SolokPDF is a Windows fork of SumatraPDF that renders PDFs with PDFium. MuPDF
remains as the fallback (`SOLOKPDF_ENGINE=mupdf` selects it for comparison)
and as a hidden editor of the same file, loaded only for annotations, forms,
signatures, redaction, document JavaScript and data PDFium lacks.

## Priority

The move to PDFium is for its current text appearance: the user wants to avoid
MuPDF's thinner-looking text. Preserve current display quality; changes to
rendering output require checking their purpose and visual impact. Do not switch the default to MuPDF to
meet memory/startup targets. Font-info v2 remains probe-only because it changes
rendered output.

UI chrome follows the active theme's colors. Where upstream draws OS theme parts
or fixed grays, keep its shape, size and position but take colors from the
theme (owner, 2026-11-17); record the difference in [features.md](features.md).

## Scope

SolokPDF is Win32 only. Upstream's `src/ng/` app and its tooling were
removed on 2026-12-07 ([ADR-041](adr/041-remove-ng.md)).

Explorer thumbnails and preview require DLL registration. Default-app
association works through `Applications\SolokPDF.exe`.

GitHub Releases, update checks, release criteria, crash-recovery verification,
inactive-tab allocation attribution and Chrome/Edge rendering comparisons
are outside the current scope.

## Status

See the [reader UI audit](ux-audit.md) for the command, menu and settings inventories and the changes to the default layout.
The [Phase 5A measurements](performance-5a.md) cover startup, reading latency and memory use.
[Phase 5B](performance-5b.md) compares tab close times and memory use before and after deferring PDFium cleanup.
[Phase 5C](performance-5c.md) measures the first search highlight and Find Next while matches are being counted.
[Phase 5D](performance-5d.md) separates UI waits from highlight latency when navigating or changing the query during counting.
[Phase 5E](performance-5e.md) compares short Japanese and alphanumeric queries, CPU time and searches during IME conversion.
[Phase 6](ui-audit-6.md) checks the reader, Find and annotation controls at five window sizes and display scales in both themes.
[Phase 12](ui-audit-12.md) reviews six workflows and compares the reading area and search results with Phase 6.
The [product audit](product-audit.md) covers the reader, recovery paths, external services and the Windows ZIP at `84fea19401`.
The [interaction audit plan](interaction-audit-plan.md) covers shortcuts, focus changes and command behavior across windows and controls.
The [first interaction audit](data/interaction-audit/abe229c5d1/findings.md) records hidden chat focus, shortcut persistence and outstanding checks.
The [follow-up audit](data/interaction-audit/41809604b6/findings.md) checks the fixes, approval requests, focus changes and all default shortcut assignments.

Current behavior and its limits are in [features.md](features.md) and
[limitations.md](limitations.md). The last upstream merge incorporated
`b1a8e2257` (D14). [Merge record](upstream-merges.md#current-status-2026-11-15)

### Validation

The [PDFium pin](../../cmd/solok-pdfium-pin.json) selects the shipped version.
See [GitHub Actions](https://github.com/elle-et-noire/solokpdf/actions) for
CI results and [testing.md](testing.md) for coverage and procedures.

## Resuming work

Read [agents.md](../../agents.md), [readme.md](../../readme.md) and this file,
then the documentation for the area at hand.

- For design work, read the [current architecture](architecture.md), including
  its review criteria and structural notes. Record lasting decisions using the
  [ADR guide and template](adr/README.md).
- For a code change, select the affected tests in [testing.md](testing.md).
  Run full suites only when explicitly requested.

Build instructions are in the root readme. All local app-launching tests use
the [hidden-desktop runner](testing.md#local-windows-runs).
Release builds run only in GitHub Actions; use Debug/ASan locally.

## Source map

Responsibilities, state and API contracts are in [architecture.md](architecture.md).

| Area           | Entry points                                                                                                                                           |
| -------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------ |
| PDF engine     | [EnginePdfium.cpp](../../src/solokpdf/EnginePdfium.cpp), [engine selection](../../src/shared/EngineCreate.cpp)                                         |
| PDFium runtime | [PdfiumRuntime.cpp](../../src/solokpdf/PdfiumRuntime.cpp) (DLL lifetime and font-cache setup)                                                          |
| Sidebar trees  | [SidebarTree.cpp](../../src/SidebarTree.cpp), [VirtTree.cpp](../../src/VirtTree.cpp), [tree state](../../src/gui/win/VirtTreeState.cpp)                |
| Keyboard input | [MainWindow.cpp](../../src/MainWindow.cpp), [VimKeys.cpp](../../src/VimKeys.cpp), [KeyInputState.cpp](../../src/KeyInputState.cpp)                     |
| Settings       | [AppSettings.cpp](../../src/shared/AppSettings.cpp) (`ApplySettingsToOpenWindows`), [AdvancedSettingsDialog.cpp](../../src/AdvancedSettingsDialog.cpp) |
| Build          | [solok-build.ts](../../cmd/solok-build.ts); delegates to the original build entry point                                                                |
| GUI tests      | [Hidden-desktop runner](../../tools/solokpdf/run-hidden.ts), [sidebar test helpers](../../tests/sidebar-tree.ts); follow [testing.md](testing.md)      |

## Document map

| Purpose          | Documents                                                                                                                                   |
| ---------------- | ------------------------------------------------------------------------------------------------------------------------------------------- |
| Current behavior | [Features](features.md), [limitations](limitations.md)                                                                                      |
| Reader UI        | [Reader interaction specification](reader-ux.md), [verification record](testing.md#reader-ui-verification)                                  |
| Scope            | [Scope and exclusions](#scope)                                                                                                              |
| Design           | [Current architecture and review criteria](architecture.md), [ADRs and review guide](adr/README.md), [decision inventory](adr/inventory.md) |
| Test procedures  | [Local tests](testing.md#local-windows-runs)                                                                                                |
| Upstream         | [Merge records and procedure](upstream-merges.md)                                                                                           |

## Keeping docs current

Track open work in issues. Keep behavior in [features.md](features.md) and
[limitations.md](limitations.md), contracts in [architecture.md](architecture.md),
design decisions in [ADR](adr/README.md) and test procedures in [testing.md](testing.md).
Record verification with the change in Git, its PR or CI. Link to a specific
revision or run when later work needs the evidence. Remove completed plans
after updating the current docs.
