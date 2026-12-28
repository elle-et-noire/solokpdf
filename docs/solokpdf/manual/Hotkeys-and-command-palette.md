# Hotkeys and command palette

Run any command by name from the command palette, and assign your own keys under **Settings → Hotkeys**. Commands can take arguments, so one key can scroll four lines or highlight in a fixed color.

**Press `Ctrl + K` and type part of a command's name.** At a glance:

- **Command palette:** `Ctrl + K`, **Tools → Command Palette**, or the button beside Find when the toolbar has room.
- **Palette modes:** `@` tabs, `#` history, `$` favorites, `%` outline, `&` thumbnails, `*` annotations, `=` settings.
- **Change a key:** **Settings → Hotkeys** (also **Settings → Customize Keyboard Shortcuts…**).

Some commands stay in the results when they need a PDF, a selection, or saved edits. Their rows show what to do first. Enter runs available commands.

- **See the keys:** `F1` or `?`; the full list is in [Keyboard shortcuts](Keyboard-shortcuts.md).

## Run a command from the palette

Press `Ctrl + K`, type part of a command name and press `Enter`. Available commands come first. An exact name such as `find` ranks above longer names, even if you leave off the trailing dots. You can also type a shortcut such as `Ctrl+F` or `Ctrl + F`.

- Search for `close tab` to close the current document. Type `close all` to close all tabs.
- Search for `open next file` to move to the next file. Include `delete` to find **Delete File And Open Next**.
- Search for `hotkeys` to customize shortcuts or `toc` to toggle the Outline sidebar. Alternate names lead to one result per command.

Every theme is listed too, as "Set theme '…'". [Commands](Commands.md) lists every command.

## Switch palette modes

`Ctrl + Tab` and `Ctrl + Shift + Tab` move through tabs in tab-strip order.
Turn off `CtrlTabSimple` in Keyboard settings to open the tab switcher with those keys.

Start the query with a prefix. In the document, the prefix key (all but `*`) opens the palette in that mode:

| Prefix | Lists           |
| ------ | --------------- |
| `>`    | commands        |
| `@`    | open tabs       |
| `#`    | file history    |
| `$`    | favorites       |
| `%`    | the outline     |
| `&`    | page thumbnails |
| `*`    | annotations     |
| `=`    | settings        |

You can also select a mode above the results. **Compact Reader Lists** in Settings fits more results in the same space.

## Change a setting from the palette

Type `=` and part of a setting's name to change it without opening Settings.

## Assign a key

Open **Settings → Hotkeys**. Each command has one row: its name, its keys, **+** and, when its keys differ from the defaults, a reset icon.

- Search by name or by key (`ctrl+k`). Select the keyboard icon and press a key combination to find exact matches. Select the icon again to clear the key filter.
- Use the filter menu to show assigned, unassigned, or customized shortcuts.
- Click **+**, then press the key. `Esc` cancels. If another command uses the key, the new assignment waits and both are marked. Click a marked key to see the affected commands, or choose **Conflicts** to see them all. Removing the active assignment activates the oldest one waiting for that key.
- Hover a key and click its **x** to remove it. A removed default key stays removed.
- The reset icon, or `Delete` on the row, restores the defaults.
- `Enter` or `Space` on a selected row starts recording; its context menu has Copy Shortcuts, Add Shortcut, Remove and Restore Default Shortcuts.

Each change applies and is saved at once.
Use **Undo** above the list to reverse the last hotkey edit.

## Give a command an argument

Some commands take an argument. While **+** records a key for one of them, a box before **Press keys...** takes it: type `4`, press `Enter`, then the key. That key runs `CmdScrollDown 4` and shows on its own row, **Scroll Down 4**.

The same goes in the settings file's `Shortcuts` list:

```
Shortcuts [
    [
        Cmd = CmdCreateAnnotHighlight #ffcd45 openedit
        Key = Alt+H
        ToolbarText = Yellow
    ]
]
```

`Name` names the entry in the palette, `ToolbarText` or `ToolbarSvgIcon` adds a toolbar button. `Cmd = CmdNone` with a key removes that key.

| Command                                                                                                 | Argument                                                                                   | Example                                       |
| ------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------ | --------------------------------------------- |
| `CmdScrollUp`, `CmdScrollDown`, `CmdScrollLeft`, `CmdScrollRight`, `CmdGoToNextPage`, `CmdGoToPrevPage` | how many times                                                                             | `CmdScrollDown 4`                             |
| `CmdCreateAnnot…`                                                                                       | `color`, `opacity`, `openedit`, `copytoclipboard`, `setcontent`, `textsize`, `borderwidth` | `CmdCreateAnnotUnderline #ff0000`             |
| `CmdToggleFullscreen`, `CmdToggleToolbar` and other toggles                                             | `on` or `off`                                                                              | `CmdToggleToolbar off`                        |
| `CmdToggleBoolSetting`                                                                                  | a setting's name                                                                           | `CmdToggleBoolSetting Fullscreen.ShowMenubar` |
| `CmdCommandPalette`                                                                                     | the mode prefix                                                                            | `CmdCommandPalette @`                         |
| `CmdSetTheme`                                                                                           | a theme's name                                                                             | `CmdSetTheme Dark`                            |

## Repeat a command with a count

In the document, type a number before a scroll or page key: `3j` scrolls three lines down, `10k` ten up. The count multiplies a command's own argument, stops at 9999 and shows at the bottom right. `Esc`, the mouse or another command clears it.

## Use Vim keys

Search Settings for `VimKeys` and turn on **Vim-style keyboard shortcuts**, or enable them from the command palette. The keys work in the document. Text fields keep their usual keys and your own `Shortcuts` take priority.

| Keys                                             | Action                                             |
| ------------------------------------------------ | -------------------------------------------------- |
| `gg`, `G`, `{n}gg`, `{n}G`                       | first, last or numbered page                       |
| `/`, `n`, `N`                                    | find, next match, previous match                   |
| `Ctrl + O`, `Ctrl + I`                           | back, forward                                      |
| `f`                                              | label the visible links; type a label to follow it |
| `m{a-z}`, `'{a-z}`                               | set or jump to a mark                              |
| `''`                                             | back to where you were before the last jump        |
| `Ctrl + D` / `Ctrl + U`, `Ctrl + F` / `Ctrl + B` | half or full page down / up                        |
| `Ctrl + E` / `Ctrl + Y`                          | one line down / up                                 |
| `zz`, `zt`, `zb`                                 | center the page, align its top or bottom           |
| `yy`, `{n}yy`                                    | copy the page's text, or that of `n` pages         |
| `gt`, `gT`, `{n}gt`                              | next, previous or numbered tab                     |
| `:`                                              | command line                                       |

The command line takes a page number, `q` (close tab), `qa` (exit), `w` (Save As), `tabn`, `tabp`, `set vim` and `set novim`; other text opens a filtered command palette. Up and Down recall earlier commands.

Vim mode takes over `g`, `n`, `f`, `m`, `Ctrl + O`, `Ctrl + D`, `Ctrl + F`, `Ctrl + B` and `Ctrl + Y`; their usual commands stay in the menus.

## Tips

- Search Hotkeys for `AI Chat` to give the chat panel a different key.
- Use the palette's `#` mode to reopen a file you read last week.
- Use an argument key to scroll by more than one line per press.

## See also

- [Keyboard shortcuts](Keyboard-shortcuts.md): the default keys.
- [Commands](Commands.md): every command ID.
- [Settings](Settings.md): the settings page.
