# Portable use

SolokPDF runs from a folder without installing. It keeps its settings apart from SumatraPDF's, so both can run side by side.

**Extract the ZIP to a writable folder and run `SolokPDF.exe`.** At a glance:

- **Run:** keep the DLLs beside `SolokPDF.exe`.
- **Settings:** [Find your settings](#find-your-settings) if `SolokPDF-settings.txt` isn't next to the EXE.
- **Separate from SumatraPDF:** its own settings, data folder and window names.
- **Updates:** SolokPDF doesn't check for or install app updates. See [Network access](Settings.md#network-access) for font and converter downloads and other online features.

## Run SolokPDF

For the Windows x64 ZIP, open the [SolokPDF CI runs](https://github.com/elle-et-noire/solokpdf/actions/workflows/solokpdf-ci.yml). Choose a successful push to `solokpdf-dev` and download `SolokPDF-experimental-x64` under **Artifacts**.

1. Extract the whole ZIP to a folder you can write to.
2. Run `SolokPDF.exe`. Keep `pdfium.dll`, `libsumatrapdf.dll` and the other files beside it.
3. To make it open PDFs from Explorer, right-click a PDF, choose **Open with → Choose another app** and pick `SolokPDF.exe`.

## Startup errors

If SolokPDF starts but reports a problem with `pdfium.dll`, see [If PDFium is unavailable](PDFium-and-MuPDF.md#if-pdfium-is-unavailable).

If SolokPDF cannot load `libsumatrapdf.dll`, note the error code. This DLL is part of SolokPDF.

- **Access denied (5).** Check that your account can read the files and run programs in the folder. Check Windows Security for a blocked file.
- **Windows policy.** On a managed PC, give your administrator the error code and the names `SolokPDF.exe` and `libsumatrapdf.dll`.
- **File in use.** Close other SolokPDF windows and File Explorer previews, then try again.
- **Missing or incompatible files.** [Extract the whole ZIP](#run-solokpdf) to a new writable folder. Keep all files from the same build together.

## Find your settings

- The portable app saves `SolokPDF-settings.txt` and its data beside `SolokPDF.exe` when the folder is writable.
- Installed copies, copies in Program Files and copies in read-only folders use `%LOCALAPPDATA%\SolokPDF`.
- [`-appdata <folder>`](Command-line-arguments.md) overrides these locations.

**Settings → Open Settings File** opens the file.

## Run beside SumatraPDF

SolokPDF and SumatraPDF don't share settings, history or the running instance: SolokPDF neither reads nor changes SumatraPDF's settings. Its LaTeX DDE server is `SOLOKPDF`; see [LaTeX](LaTeX.md).

## Install instead

Keep SolokPDF and SumatraPDF in separate folders. They use some of the same DLL names. The ZIP is the recommended way to run SolokPDF.

To extract the app without registering it in Windows, run `SolokPDF.exe -x -d "C:\Tools\SolokPDF"`. Choose a dedicated folder. Both extraction and installation place the matching `pdfium.dll` and `SolokPDF-notices.txt` beside the EXE.

If the installer cannot replace a file, close the programs listed in the dialog and any File Explorer previews. The installer retries automatically. If Windows denies access, cancel and choose a writable folder or ask your administrator.

If an update fails while writing files, the installer tries to restore the previous files. Keep any remaining `.copy` files until you have confirmed the app works. For an installation log, add `-log` and check `%TEMP%\solokpdf-install-log.txt`.

The installer is not validated for SolokPDF. It can register Explorer previews, thumbnails and the search filter: choose them in the installer, or run it with `-with-preview`, `-with-thumbnails` or `-with-filter`. **Replace existing handlers for selected features** (`-replace-shell-handlers`) lets it take over those already registered by another app.

## Tips

- Copy the whole folder to move SolokPDF with its settings and history.
- Use `-for-testing` to try a new build without touching your settings.
- AUTHORS, COPYING and `licenses\` hold the license notices.

## See also

- [PDFium and MuPDF](PDFium-and-MuPDF.md): the PDF engines.
- [Settings](Settings.md): the settings page.
