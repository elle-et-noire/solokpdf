# Settings

One page holds every setting, grouped by category. A change applies at once and is saved; there is no Save or Cancel.

**Press `Ctrl + ,` to open Settings.** At a glance:

- Click the gear on the toolbar, press `Ctrl + ,` or choose **Settings → Settings…**.
- Use the search box above the categories to find a setting. Each matching setting appears once.
- **Restore a default:** right-click the row.
- **Keys:** the **Hotkeys** category; see [Hotkeys and command palette](Hotkeys-and-command-palette.md).
- **Quick change:** `=` in the command palette.

## Change a setting

The left pane lists the categories: **Commonly used**, Appearance, Windows and tabs, Toolbar and sidebar, Reading and navigation, Keyboard, Hotkeys, Files and history, Document types, Annotations, Printing, LaTeX, AI chat and Advanced.

Each setting is a row with its name, a description and a control:

- A switch for on/off; `Space` flips it.
- A drop-down for a choice, the theme, a font or the file picker.
- A text box for text and numbers. `Enter` or leaving the box applies it; `Esc` reverts. Refused text keeps the old value and shows why below the row.
- A swatch for a color: click it for the annotation palette and **Custom...**.
- Most lists show their item count and **Edit in settings file**. **Themes** and **Toolbar Custom Layout** open dedicated editors.

A row that says **Restart required** takes effect after a restart. One that says **Applies to documents opened after the change** leaves open documents as they are.

`Tab` moves through the categories, the search box, the rows and the buttons; the arrow keys change the category. `Esc` closes Settings when no editor is open.

## Find a setting

Type in the search box. It matches the label, the setting's name in the settings file and its description, in every category.

**Commonly used** opens with eight settings for reading, tabs and history. Select **Show Vim, file picker and LaTeX settings** to see the rest. Search finds these settings even when they're hidden.

## Set fonts

In **Settings → Appearance**, `UIFontName` sets the font of menus, the toolbar, tabs, sidebars, dialogs and the AI Chat controls. `TreeFontName` sets the Outline and Favorites font, which follows the UI font when `automatic`. `AIChat.FontName`, `EBookUI.FontName` and `ChmUI.FontName` set the others.

Open `UIFontName`, `TreeFontName` or `AIChat.FontName` to add installed fonts, remove them and move them up or down in priority. Apply saves the list. An empty list uses Default. The Windows controls use the first installed font and let Windows choose a fallback for missing characters. In `AIChat.FontName`, the transcript tries the listed fonts in order for each character. The settings file stores the list with commas, for example `Segoe UI, Yu Gothic UI`.

The ebook and CHM font settings take **Default** or one installed font. Type to filter the list. Font changes apply to open windows at once.

## Set colors

Colors of the app and the page come from the theme; see [Themes](Themes.md). Color settings such as `TextSelectionColor` take `#rrggbb`, or `#aarrggbb` for a color with opacity; an opacity slider appears for those in the color dialog.

## Customize the toolbar

- Right-click the toolbar's blank area for its display, position, size and button settings.
- In **Toolbar and sidebar → Toolbar Custom Layout → Edit Buttons…**, check the items to show. Drag a row, use **Move Up** and **Move Down**, or press `Alt + Up` and `Alt + Down` to reorder it. Use **Add Another** to repeat a button, separator or space. **Restore Default** brings back the standard toolbar.
- The editor applies changes as you make them. Each unavailable entry stays in the saved layout so it can work again when its command becomes available.
- `ToolbarCustomLayout` stores command names separated by spaces. Use `|` for a separator, `PageInfo` for the page box, `PageView` for the layout drop-down and `Spacer` for a flexible gap. An empty value uses the standard layout. The editor writes `@Explicit` before the chosen items. It uses `Custom/…` references for configured buttons, including their command arguments. Layouts without `@Explicit` still append configured buttons.
- A `Shortcuts` entry with `ToolbarText` or `ToolbarSvgIcon` adds a button for its command; see [Hotkeys and command palette](Hotkeys-and-command-palette.md#give-a-command-an-argument).

## Edit the settings file

**Open Settings File**, below the categories, opens `SolokPDF-settings.txt` for entries such as complete theme palettes and external viewers. SolokPDF reloads the file when you save it.

Where the file lives: see [Portable use](Portable-use.md#find-your-settings).

## Restrict what users can do

**Configure Restricted Use…**, below the categories, edits `sumatrapdfrestrict.ini` next to `SolokPDF.exe`. You can control internet access, opening and saving files, saving settings, printing, copying text, fullscreen and AI chat. Missing permissions in this file are disabled. The `-restrict` command-line argument disables all these permissions for that run, overriding the file.

## Network access

To disable online features in the reader, clear **InternetAccess** in **Configure Restricted Use…**, save and restart SolokPDF. This setting applies to the reader. Browsers and external tools have their own network settings.

SolokPDF releases skip app update checks and keep crash dumps local. With internet access enabled, opening a document can still trigger downloads.

- **Missing fonts.** If a font is unavailable locally, MuPDF can request the font by file name from `files.sumatrapdfreader.org`. The request contains no document content. Cached fonts still work offline. Some characters may be missing without a download.
- **CAJ, KDH and NH files.** SolokPDF asks before downloading the caj2pdf converter from `files.sumatrapdfreader.org`. After installation, opening these files can trigger a converter update check once a day. Conversion runs locally.
- **Digital signatures.** Signature verification can download EU trust lists when the cache is missing or more than seven days old.

These actions share content you choose.

- **SumatraPDF Web** uploads the file you select to that service.
- [Web search and translation](Search.md#search-or-translate-the-selection) send selected text to the chosen service.
- [AI Chat](AI-Chat.md) gives your question and attachments to the chosen CLI or Custom AI endpoint. The CLI may forward them to its service. **Path** gives the CLI the entire PDF even when you specify pages. AI Chat also requires **AIChat** and **DiskAccess**.

## Tips

- Use `=` in the command palette to change a setting without opening Settings.
- Use **Customized only** under Hotkeys to see the keys you changed.
- Use `-for-testing` to try settings without saving them.

## See also

- [Themes](Themes.md): colors.
- [Hotkeys and command palette](Hotkeys-and-command-palette.md): keys and commands.
