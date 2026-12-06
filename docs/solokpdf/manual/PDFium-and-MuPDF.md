# PDFium and MuPDF

SolokPDF draws PDFs with PDFium, the engine of Chrome's PDF viewer, for its text appearance. SumatraPDF's engine, MuPDF, stays as the fallback and as the editor behind annotations and the PDF tools. Other formats keep the engines SumatraPDF uses.

**You don't need to choose: PDFs open in PDFium and fall back to MuPDF when PDFium can't open them.** At a glance:

- **Viewing PDFs:** PDFium draws pages, text, search, selection, links and thumbnails.
- **Editing PDFs:** annotations, forms, signatures, redaction, document JavaScript and the PDF tools load MuPDF for the same file, only when you use them.
- **Fallback:** a PDF PDFium can't open opens in MuPDF and says why.
- **Other formats:** EPUB, XPS, DjVu, comics, images and the rest use their usual engines.

## What PDFium opens

PDFium opens files on disk, password-protected PDFs (with the password dialog, `-pwd` or `DefaultPasswords`), PDFs attached to other PDFs, `.p7m` PDFs and Kindle Print Replica. Files over 4 GiB open in MuPDF.

## When MuPDF is loaded

Editing loads a MuPDF copy of the open file in the background: annotating, filling forms, signing, redacting, running document JavaScript, and the PDF tools. It costs memory and time only for the documents you edit. The page you see stays drawn by PDFium.

A few pages that PDFium draws differently are drawn by MuPDF automatically, such as pages with uncolored pattern strokes.

## Compare the two engines

Set the environment variable `SOLOKPDF_ENGINE=mupdf` before starting SolokPDF to open PDFs in MuPDF, with the same UI:

```
$env:SOLOKPDF_ENGINE = 'mupdf'; .\SolokPDF.exe file.pdf
```

## Known differences

Neither engine edits XFA forms (they show read-only) or follows GoToE links. For everything else that differs between PDFium and MuPDF tabs, see [limitations](https://github.com/elle-et-noire/solokpdf/blob/solokpdf-dev/docs/solokpdf/limitations.md).

## See also

- [Annotating](Annotating.md): edits that load MuPDF.
- [PDF tools](PDF-tools.md): tools that run through MuPDF.
