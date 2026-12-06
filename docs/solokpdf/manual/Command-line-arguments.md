# Command-line arguments

Start SolokPDF with arguments to open a document at a place, print without the window, set up LaTeX search or try settings without saving them.

**Run `SolokPDF.exe -page 5 file.pdf` to open a document at page 5.** At a glance:

- **Open at a place:** `-page`, `-named-dest`, `-search`, `-zoom`, `-view`.
- **Print:** `-print-to-default`, `-print-to`, `-print-settings`.
- **LaTeX:** `-forward-search`, `-inverse-search`.
- **Try things out:** `-for-testing`, `-appdata`.

Arguments that take a value are followed by it: `-zoom "fit width"`. Everything else on the command line is a file to open.

## Open a document

| Argument                      | Does                                                                                               |
| ----------------------------- | -------------------------------------------------------------------------------------------------- |
| `-page <n>`                   | open at page `n`                                                                                   |
| `-named-dest <name>`          | open at a named destination                                                                        |
| `-search <text>`              | open and search for `text`                                                                         |
| `-view <layout>`              | `single page`, `facing`, `book view`, `continuous`, `continuous facing` or `continuous book view`  |
| `-zoom <zoom>`                | `fit page`, `fit width`, `fit height`, `fit content`, `fit visible`, or a percentage such as `150` |
| `-scroll <x>,<y>`             | scroll to that point                                                                               |
| `-pwd <password>`             | the password of an encrypted PDF                                                                   |
| `-new-window`                 | open in a new window                                                                               |
| `-reuse-instance`             | open in the running SolokPDF                                                                       |
| `-presentation`               | start in presentation                                                                              |
| `-fullscreen`                 | start in fullscreen                                                                                |
| `-invert-colors`              | recolor pages to the theme                                                                         |
| `-manga-mode <true or false>` | read comics right to left                                                                          |
| `-window-pos <w>x<h>@<x>x<y>` | the window's size and position                                                                     |

## Print

| Argument                 | Does                                                                                                                                                                                                                    |
| ------------------------ | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `-print-to-default`      | print to the default printer and exit                                                                                                                                                                                   |
| `-print-to <printer>`    | print to the named printer and exit                                                                                                                                                                                     |
| `-print-settings <list>` | pages and options, comma separated: page ranges (`1-3,5`; `last` or `-1` for the last page), `even` or `odd`, `noscale`, `shrink` or `fit`, `portrait` or `landscape`, `color` or `monochrome`, `duplex`, `<n>x` copies |
| `-print-dialog`          | show the print dialog; add `-exit-when-done` to exit after printing                                                                                                                                                     |
| `-silent`                | don't report printing errors                                                                                                                                                                                            |

For example: `SolokPDF.exe -print-to-default -print-settings "1-3,fit" file.pdf`.

## LaTeX

| Argument                                                                                                     | Does                                                                   |
| ------------------------------------------------------------------------------------------------------------ | ---------------------------------------------------------------------- |
| `-forward-search <source> <line>`                                                                            | show the place built from that source line                             |
| `-inverse-search <command>`                                                                                  | the editor command for inverse search; `%f` is the file, `%l` the line |
| `-fwdsearch-offset <n>`, `-fwdsearch-width <n>`, `-fwdsearch-color <color>`, `-fwdsearch-permanent <0 or 1>` | the forward search highlight                                           |

See [LaTeX](LaTeX.md).

## Run SolokPDF

| Argument            | Does                                                                              |
| ------------------- | --------------------------------------------------------------------------------- |
| `-for-testing`      | start a separate instance that doesn't restore the session or save settings       |
| `-appdata <folder>` | keep settings and data in `folder`                                                |
| `-restrict`         | start with restricted use; see [Settings](Settings.md#restrict-what-users-can-do) |
| `-esc-to-exit`      | `Esc` closes the window when there is nothing else to close                       |
| `-console`          | open a console window for the app's output                                        |

## Tips

- Use `-for-testing` to try a setting or a theme without changing your own settings.
- Use `-appdata` to keep separate settings for separate uses.
- Quote values with spaces: `-view "continuous facing"`.

## See also

- [Getting started](Getting-started.md): opening documents.
- [Portable use](Portable-use.md): where settings live.
