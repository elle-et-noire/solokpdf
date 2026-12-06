# Portable use

SolokPDF runs from a folder without installing. It keeps its settings apart from SumatraPDF's, so both can run side by side.

**Extract the ZIP to a writable folder and run `SolokPDF.exe`.** At a glance:

- **Run:** keep the DLLs beside `SolokPDF.exe`.
- **Settings:** `SolokPDF-settings.txt`, next to the exe when it runs from outside Program Files.
- **Separate from SumatraPDF:** its own settings, data folder and window names.
- **Updates:** SolokPDF doesn't check for or install updates.

## Run SolokPDF

1. Extract the whole ZIP to a folder you can write to.
2. Run `SolokPDF.exe`. Keep `pdfium.dll`, `libsumatrapdf.dll` and the other files beside it.
3. To make it open PDFs from Explorer, right-click a PDF, choose **Open with → Choose another app** and pick `SolokPDF.exe`.

## Find your settings

- Outside Program Files, SolokPDF is portable: `SolokPDF-settings.txt` and its data sit next to `SolokPDF.exe`. If that folder isn't writable, they go to `%LOCALAPPDATA%\SolokPDF`.
- In Program Files, they are in `%LOCALAPPDATA%\SolokPDF`.
- `-appdata <folder>` puts them anywhere; see [Command-line arguments](Command-line-arguments.md).

**Settings → Open Settings File** opens the file.

## Run beside SumatraPDF

SolokPDF and SumatraPDF don't share settings, history or the running instance: SolokPDF neither reads nor changes SumatraPDF's settings. Its LaTeX DDE server is `SOLOKPDF`; see [LaTeX](LaTeX.md).

## Install instead

The installer is not validated for SolokPDF. It can register Explorer previews, thumbnails and the search filter: choose them in the installer, or run it with `-with-preview`, `-with-thumbnails` or `-with-filter`. **Replace existing handlers for selected features** (`-replace-shell-handlers`) lets it take over those already registered by another app.

## Tips

- Copy the whole folder to move SolokPDF with its settings and history.
- Use `-for-testing` to try a new build without touching your settings.
- AUTHORS, COPYING and `licenses\` hold the license notices.

## See also

- [PDFium and MuPDF](PDFium-and-MuPDF.md): the PDF engines.
- [Settings](Settings.md): the settings page.
