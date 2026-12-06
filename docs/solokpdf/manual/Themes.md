# Themes

A theme sets the colors of the window, the toolbar, the sidebar and, by default, the pages. SolokPDF has over 30 built-in themes and reads your own from the settings file.

**Press `T` to step to the next theme.** At a glance:

- **Next / previous theme:** `T` / `Shift + T`.
- **Pick a theme:** **Theme** under **Settings → Commonly used**, or type `theme` in the command palette.
- **Follow Windows:** choose **Follow Windows**.
- **Page colors:** `DocumentColorsFollowTheme`; `Shift + I` swaps them for the session.

## Change the theme

- Press `T` or `Shift + T` to step through the themes in menu order; the new theme's name shows briefly.
- Pick one under **Settings → Commonly used → Theme**; it applies at once.
- In the command palette (`Ctrl + K`), every theme is a "Set theme '…'" command.
- The Change Theme dialog (`CmdChangeTheme`) previews themes with the arrow keys; `Enter` applies, `Esc` cancels.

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

Open **Settings → Open Settings File** and add an entry to `Themes`:

```
Themes [
    [
        Name = My Dark
        TextColor = #d0d0d0
        BackgroundColor = #1e1e1e
        AccentColor = #4c9ee8
    ]
]
```

Then pick it like a built-in theme. Most colors you leave out are derived from the others.

| Key                                                                 | Colors                                                                     |
| ------------------------------------------------------------------- | -------------------------------------------------------------------------- |
| `TextColor`                                                         | text of menus, toolbar, tabs and sidebars                                  |
| `BackgroundColor`                                                   | the window around the page, the toolbar and the sidebar                    |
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
- Use `T` while reading in the evening to try darker themes quickly.
- The manual follows the app's theme; the switch at its top right picks light or dark instead (`HelpTheme`).

## See also

- [Settings](Settings.md): colors and fonts.
- [Search](Search.md): match colors.
