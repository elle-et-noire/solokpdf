# ASan shutdown probe

Independent E38 reproducer. From an x64 Visual Studio Developer PowerShell
at the repository root, run both modes on the hidden desktop.

```powershell
. ./tools/solokpdf/env.ps1
$env:ASAN_OPTIONS = 'windows_hook_legacy_allocators=0'
bun cmd/solok-fetch-asan.ts
$tools = Join-Path $PWD '.work/msvc-asan/14.52.37029/Contents/VC/Tools/MSVC/14.52.37025'
bun tools/solokpdf/run-hidden.ts -- pwsh -NoProfile -File tools/solokpdf/asan-shutdown/run.ps1 -Mode plain -ToolsDir $tools
bun tools/solokpdf/run-hidden.ts -- pwsh -NoProfile -File tools/solokpdf/asan-shutdown/run.ps1 -Mode asan -ToolsDir $tools
```

Repeat with `windows_hook_legacy_allocators=1`. Both modes passed with the
pinned toolset. Omit `-ToolsDir` to compare the installed toolset. ASan
`19.51.36256.0` passed explicit unload and failed at process shutdown.
Outputs live in `.work/e38-repro/<compiler-version>`. ASan mode also requires
an intentional heap overflow to produce a diagnostic.

For the application check, run `atomic-pdf-save` using the
[ASan build procedure](../../../docs/solokpdf/testing.md#asan-builds).
[E38 investigation and results](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/asan-shutdown.md)
