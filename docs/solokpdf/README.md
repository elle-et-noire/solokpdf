# SolokPDF docs

SolokPDF is a Windows fork of SumatraPDF that renders PDFs with PDFium. MuPDF
remains as the fallback (`SOLOKPDF_ENGINE=mupdf` selects it for comparison)
and as a hidden editor of the same file, loaded only for annotations, forms,
signatures, redaction, document JavaScript and data PDFium lacks. Only the
original Win32 application is in scope; `src/ng/` is not.

## Priority

The move to PDFium is for its current text appearance: the user wants to avoid
MuPDF's thinner-looking text. Preserve current display quality; changes to
rendering output require checking their purpose and visual impact. Do not switch the default to MuPDF to
meet memory/startup targets. Font-info v2 remains probe-only because it changes
rendered output.

UI chrome follows the active theme's colors. Where upstream draws OS theme parts
or fixed grays, keep its shape, size and position but take colors from the
theme (owner, 2026-11-17); record the difference in [features.md](features.md).

## Status

[Backlog](backlog.md) tracks open and excluded work.
Current behavior and its limits are in [features.md](features.md) and
[limitations.md](limitations.md). The last upstream merge incorporated
`b1a8e2257` (D14). [Merge record](upstream-merges.md#current-status-2026-11-15)

### Validation

The [PDFium pin](../../cmd/solok-pdfium-pin.json) selects the shipped version.
See [GitHub Actions](https://github.com/elle-et-noire/solokpdf/actions) for
CI results and [testing.md](testing.md) for coverage and procedures.

## Resuming work

Read [agents.md](../../agents.md), [readme.md](../../readme.md), this file and
[backlog.md](backlog.md), then the documentation for the area at hand.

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
| Work status      | [Open work and scope exclusions](backlog.md)                                                                                                |
| Design           | [Current architecture and review criteria](architecture.md), [ADRs and review guide](adr/README.md), [decision inventory](adr/inventory.md) |
| Test procedures  | [Local tests](testing.md#local-windows-runs), [physical tree checks](testing.md#physical-tree-checks)                                       |
| Upstream         | [Merge records and procedure](upstream-merges.md)                                                                                           |

## Keeping docs current

Keep behavior in [features.md](features.md) and [limitations.md](limitations.md),
open work in [backlog.md](backlog.md), contracts in [architecture.md](architecture.md),
design decisions in [ADR](adr/README.md) and test procedures in [testing.md](testing.md).
Record verification with the change in Git, its PR or CI. Link to a specific
revision or run when later work needs the evidence. Remove completed plans
after updating the current docs.
