# Themes

A theme sets the colors of the window, the toolbar, the sidebar and, by default, the pages. SolokPDF has over 30 built-in themes and reads your own from the settings file.

**Choose a theme in Settings or the command palette.**

- **Pick a theme:** **Theme** under **Settings → Commonly used**, or type `theme` in the command palette.
- **Follow Windows:** choose **Follow Windows**.
- **Page colors:** `DocumentColorsFollowTheme`; `Shift + I` swaps them for the session.

## Change the theme

- Pick one under **Settings → Commonly used → Theme**; it applies at once.
- In the command palette (`Ctrl + K`), every theme is a "Set theme '…'" command.
- The Change Theme dialog (`CmdChangeTheme`) previews themes with the arrow keys. Press `Enter` to apply or `Esc` to cancel.
- **Switch to Next Theme** and **Switch to Previous Theme** cycle through themes in menu order. Assign a shortcut under **Settings → Hotkeys**.

Built-in themes: Light, Dark, Light Warm, Light Gray, Dark from 3.5, Charcoal, Solarized Light, Solarized Dark, Dracula, Nebula, Greeny, Choco, Choco Navy, Purpy, Purpy Slate, One Dark, Monokai, Nord, GitHub Dark, Catppuccin Mocha, Tokyo Night, Gruvbox, Night Owl, Ayu, Palenight, Catppuccin Latte, Catppuccin Frappe, Catppuccin Macchiato, Gruvbox Light, Everforest Light, Rose Pine Dawn and Sepia.

## Follow Windows light and dark

Choose **Follow Windows** (`Theme = System`). SolokPDF switches between the light and the dark theme you used last as Windows changes between light and dark mode.

## Recolor pages

`DocumentColorsFollowTheme` (**Settings → Appearance**) sets how pages take the theme's colors:

- `smart` (default): text and page background take the theme's colors; photos and other images keep theirs.
- `legacy`: images are recolored too.
- `off`: pages keep the document's own colors.

`Shift + I` (**Invert Colors**) swaps the page colors for the session, whatever the setting.

## Make your own theme

Open **Settings → Appearance → Themes → Edit Themes...** to copy the current theme. Enter a new name and adjust the canvas, accent and text colors using `#RRGGBB`. Set **Letter Spacing** to add space between letters in app-drawn text, AI Chat and the manual. Enter `0` for the default or a value up to `3` in device-independent pixels. The preview also shows the UI font, font size, chat line spacing and compact list options. Font size and chat spacing take `0` for the default, or `9`–`96` pixels and `1`–`3` times the normal line height, respectively.

Use **Apply Theme Colors** and **Apply Display Settings** to choose what **Apply** saves. **Cancel** discards the draft. **Export...** saves the draft as a versioned `.soloktheme` file. **Import...** opens it in the editor for review. If the name is taken, give the theme a new one before applying its colors.

To edit the complete palette, open **Settings → Open Settings File** and add or update an entry in `Themes`:

```
Themes [
    [
        Name = My Dark
        TextColor = #d0d0d0
        BackgroundColor = #1e1e1e
        AccentColor = #4c9ee8
        LetterSpacing = 0.6
    ]
]
```

Then pick it like a built-in theme. Most colors you leave out are derived from the others. `LetterSpacing` follows the selected theme.

| Key                                                                 | Colors                                                                     |
| ------------------------------------------------------------------- | -------------------------------------------------------------------------- |
| `TextColor`                                                         | text of menus, toolbar, tabs and sidebars                                  |
| `BackgroundColor`                                                   | the window around the page and the toolbar. Side panels use a subtle tint  |
| `ControlBackgroundColor`                                            | dialogs and search fields                                                  |
| `AccentColor`                                                       | selections, toggled buttons and focus rings                                |
| `SelectionBackgroundColor`, `SelectionTextColor`                    | selected items in lists                                                    |
| `InactiveTabBackgroundColor`, `ActiveTabBackgroundColor`            | the tab strip and title bar, the active tab                                |
| `TextSelectionColor`, `SearchMatchColor`, `CurrentSearchMatchColor` | selected text and search matches on the page; `#aarrggbb` sets the opacity |
| `EdgeColor`                                                         | borders and dividers                                                       |
| `ScrollbarColor`, `ScrollbarThumbColor`                             | scrollbar track and thumb                                                  |
| `LinkColor`                                                         | links in the UI                                                            |

## Tips

- Use `Light Gray` for gray pages with a light window.
- The manual follows the app's theme; the switch at its top right picks light or dark instead (`HelpTheme`).

## See also

- [Settings](Settings.md): colors and fonts.
- [Search](Search.md): match colors.
