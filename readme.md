# SolokPDF (experimental Windows fork)

SolokPDF is derived from [SumatraPDF](https://github.com/sumatrapdfreader/sumatrapdf).
It retains the original Win32 UI and adds an independent PDFium PDF engine.
SolokPDF removed upstream’s cross-platform `src/ng/` application.

Build the portable development version:

```powershell
# Install Bun first. These build-only packages stay outside the source tree.
New-Item -ItemType Directory -Force .work/build-deps | Out-Null
. ./tools/solokpdf/env.ps1
bun add --cwd .work/build-deps minio@8.0.6 prettier@3.6.2
bun cmd/solok-build.ts -dbg
```

The wrapper verifies a pinned Windows x64 PDFium archive, regenerates projects
with official Premake into the ignored `vs2026/` (toolset v145), invokes the
original build script and stages a portable folder with license notices. Debug
output is `out/solokpdf-dev/`; release output is `out/solokpdf-portable/`. PDBs
are for development, not required to run.
Release builds run only in GitHub Actions; do not run `-rel` locally.
The release wrapper creates `out/SolokPDF-experimental-x64.zip`. Recorded build
and test results are in [history](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md).

For local test builds, `bun cmd/solok-build.ts -quick` updates
`out/dbg64/SumatraPDF.exe` and `pdfium.dll` without staging the portable folder.
For ASan, `bun cmd/solok-build.ts -asan` builds `SumatraPDF-static.exe` and
stages PDFium and the ASan runtime in `out/dbg64_asan/`; see the
[ASan test procedure](docs/solokpdf/testing.md#asan-builds).
Run app-launching tests through the [hidden-desktop runner](docs/solokpdf/testing.md).
Use the [SolokPDF unit-test command](docs/solokpdf/testing.md#unit-tests) for unit tests.
Keep `-for-testing` on ad-hoc launches.

PDFium is the default for PDFs in this build. Set `$env:SOLOKPDF_ENGINE='mupdf'`
to compare using the same UI. Non-PDF formats retain their existing engines.
PDFium failure reports its cause and falls back to MuPDF. PDFium normally draws the page. A separate MuPDF parse can be retained for page routing and link queries.

PDFium also opens password-protected PDFs, attached PDFs, `.p7m` and Kindle
Print Replica. Annotations, forms, document JavaScript, signatures, redaction,
attachments and the PDF tools work on PDFium tabs through a MuPDF editor of the
same file, loaded only when needed. XFA and GoToE are unsupported in both
engines. See [limitations](docs/solokpdf/limitations.md) for remaining gaps.

Settings use `SolokPDF-settings.txt`; local data uses `SolokPDF` / `SolokPDF-data`.
Upstream binary updates are disabled. Default-app association works through
`Applications\\SolokPDF.exe`; installer behavior remains unvalidated. Use the
portable build. Existing copyright and license terms remain, including MuPDF's
AGPL obligations; see `AUTHORS` and `COPYING`.

See the [SolokPDF docs index](docs/solokpdf/README.md) for project status,
architecture, test procedures and review reports.
Bookmarks and favorites use virtual trees in Debug
and Release, following the document's scrollbar mode. See the
[tree rollout results](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#virtual-sidebar-rollout-2026-11-09).

## Local workspace

Keep build outputs in `out/`. Put local logs, experiments, reports and backups
in `.work/logs/`, `.work/scratch/`, `.work/reports/` and `.work/backups/`.
Keep tools and build dependencies in `.work/tools/` and `.work/build-deps/`.

Run `./tools/solokpdf/clean.ps1` in PowerShell to preview cleanup. Stop builds
and tests before adding `-Apply`. This removes `.work/tests-tmp/` and the
`obj`, `obj-s`, `embedded` and `embedded-static` directories and embedded
`.lzsa` archives in `out/dbg64/` and `out/dbg64_asan/`. It keeps the runnable
builds and their debug symbols.

## Original SumatraPDF project

[![Build](https://github.com/sumatrapdfreader/sumatrapdf/actions/workflows/build.yml/badge.svg?branch=master)](https://github.com/sumatrapdfreader/sumatrapdf/actions/workflows/build.yml)

## SumatraPDF Reader

SumatraPDF is a multi-format (PDF, EPUB, MOBI, CBZ, CBR, FB2, CHM, XPS, DjVu) reader
for Windows under (A)GPLv3 license, with some code under BSD license (see
AUTHORS).

More Information:

- [Website](https://www.sumatrapdfreader.org/free-pdf-reader)
- [Manual](https://www.sumatrapdfreader.org/manual)
- [Developer Information](https://www.sumatrapdfreader.org/docs/Contribute-to-SumatraPDF)
