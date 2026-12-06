# LaTeX

Jump between your LaTeX source and the PDF it builds. Forward search shows the PDF at the line you edit; inverse search opens the editor at the line you double-click. Both use the SyncTeX file your TeX build writes (`-synctex=1`).

**Turn on Enable TeX enhancements, set the inverse search command, then double-click the PDF.** At a glance:

- **Inverse search:** double-click the page; needs `EnableTeXEnhancements` and `InverseSearchCmdLine`.
- **Forward search:** your editor runs `SolokPDF.exe -forward-search <source> <line> <pdf>`.
- **Settings:** **Settings → LaTeX**.

## Set up inverse search

1. Open **Settings → LaTeX** and turn on **Enable TeX enhancements** (`EnableTeXEnhancements`).
2. Set **inverse search command line** (`InverseSearchCmdLine`) to your editor's command. `%f` is replaced by the source file and `%l` by the line, for example:
   `"C:\Program Files\Microsoft VS Code\Code.exe" -g "%f:%l"`
3. Double-click a word in the PDF. The editor opens at that line.

`-inverse-search <command>` on the command line sets the same command. **Set Inverse Search Command Line…** and **Toggle Inverse Search** are in the command palette.

## Run forward search

Configure your editor to run:

```
SolokPDF.exe -reuse-instance -forward-search "<source.tex>" <line> "<file.pdf>"
```

SolokPDF opens or reuses the PDF and highlights the place built from that line. Editors that use DDE talk to server `SOLOKPDF`, topic `control`, with `[ForwardSearch("<file.pdf>","<source.tex>",<line>,0)]`.

The highlight's look is under **Settings → LaTeX**: `ForwardSearch.HighlightOffset`, `ForwardSearch.HighlightWidth`, `ForwardSearch.HighlightColor` and `ForwardSearch.HighlightPermanent`. `-fwdsearch-offset`, `-fwdsearch-width`, `-fwdsearch-color` and `-fwdsearch-permanent` set them for one run.

## Tips

- Use `-reuse-instance` so every forward search goes to the same window.
- SolokPDF's DDE server is `SOLOKPDF`, not SumatraPDF's `SUMATRA`: point an editor set up for SumatraPDF at the new name.
- Keep the `.synctex.gz` file next to the PDF: both searches need it.

## See also

- [Command-line arguments](Command-line-arguments.md#latex): all LaTeX arguments.
- [Settings](Settings.md): the LaTeX category.
