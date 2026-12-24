# Getting started

Open documents, move between them with tabs and Home, and save or print. SolokPDF opens PDF, EPUB, MOBI, FB2, XPS, DjVu, CHM, comic book archives (CBZ, CBR), images, Markdown and HTML.

**Press `Ctrl + O` to open a document.** At a glance:

- **Open:** `Ctrl + O`, **File → Open…** or **Open…** on Home.
- **Home:** your recent files; `Ctrl + T` opens it in a new tab.
- **Tabs:** `Ctrl + Tab` switches, `Ctrl + W` closes, `Ctrl + Shift + T` reopens the last closed document.
- **Command palette:** `Ctrl + K` runs any command by name.
- **Help:** `F1` shows the keys; **Help → SolokPDF Manual** opens this manual.

## Open a document

- Press `Ctrl + O` or choose **File → Open…**. When reading a document, you can also click Open on the toolbar.
- Drag a file onto the window.
- Open a file from Explorer: choose SolokPDF under **Open with**.
- **File → Other Ways to Open** opens from a URL, or the next, previous or any file in the same folder (`Ctrl + Shift + Right`, `Ctrl + Shift + Left`, `Ctrl + Shift + Up`).

`Ctrl + O` uses the Windows file picker. To use the built-in one, set **File picker** under **Settings → Commonly used**; the command palette offers either picker for one use.

## Use Home

Home lists the files you opened, with their reading progress.

- Open it with `Ctrl + T`, the **+** on the tab bar or **File → Tabs → New Tab**.
- Click a file to open it. The arrow keys move the selection.
- Start typing on Home to search its history, or press `Ctrl + F` to focus the search box. Press `Enter` in the search box to move to the results, then press it again to open the selected file. `Esc` clears the search.
- Right-click a file to open it in a new tab or window, copy its path, remove it from the history or delete it.
- Right-click blank space to change the view, the sort order and the progress display.

With tabs enabled, starting without documents opens a Home tab. Opening a file from Home takes its place. Home shows Favorites in the sidebar.

## Work with tabs

- `Ctrl + Tab` and `Ctrl + Shift + Tab` open the tab switcher; `Ctrl + PageDown` and `Ctrl + PageUp` go to the next or previous tab.
- `Ctrl + W` closes a tab; `Ctrl + Shift + T` reopens the last one you closed.
- The active tab shows its close button. Hover over another tab to show its close button.
- Right-click a tab to close, duplicate, move, reload or rename it. **Close Multiple Tabs** holds the bulk actions.
- Turn on **Use PDF Title In Tabs** under **Settings → Windows and tabs** to use PDF titles. Equal labels for different files show a folder or file name before the title.
- Hover over a document tab to see its path and current page.
- When the strip runs out of room, select the arrow beside New Tab to search open tabs.
- Right-click a document tab and choose **Pin Tab** to keep it open when closing tabs in bulk. Pinning is saved with the session, and you can close a pinned tab individually.
- **File → Tabs → Save Tab Group** keeps the open tabs; **Restore Tab Group** opens them again.
- `Ctrl + N` opens a new window; `Ctrl + Shift + N` opens the current document in one.

## Save and print

- `Ctrl + S` (**File → Save As…**) saves a copy.
- `Ctrl + P` (**File → Print…**) prints with the Windows print dialog, where you pick the printer, its options and the pages.
- Annotations and form entries are saved with the toolbar's Save button or `Ctrl + Shift + S`; see [Annotating](Annotating.md#undo-and-save).

## Keep a file from a temporary folder

A file opened from a temporary folder, such as an email attachment, shows a notification. Click **Copy to a permanent folder** to work on a copy that stays.

- `TemporaryFileDestDir` sets the folder; when it is empty, SolokPDF asks once and remembers it.
- With `TemporaryFileAutoMove` on and a folder set, the copy happens when the file opens.
- `TemporaryFileShowNotification` turns the notification off.

All three are under **Settings → Files and history**.

## Find your way around the window

- The menu bar: File, View, Go To, Favorites, Tools, Settings, Help and AI Chat. `F9` hides it.
- The toolbar groups reading controls on the left, annotation tools in the middle, and Open, Find, More actions and AI Chat on the right. `F8` hides it.
- **More actions** offers Page View, Properties, the command palette and controls that do not fit. The page box and search stay visible in narrow windows.
- Use **File → Print** or **File → File Management → Show in folder**. You can [add buttons to the toolbar](Settings.md#customize-the-toolbar).
- Notifications appear at the top right of the document. `Esc` closes one.

## Tips

- Press `?` or `F1` to see every key; see [Keyboard shortcuts](Keyboard-shortcuts.md).
- Press `Ctrl + K` and type a few letters of what you want.
- Use `-for-testing` on the command line to try something without touching your settings; see [Command-line arguments](Command-line-arguments.md).

## See also

- [Reading](Reading.md): layouts, zoom and fullscreen.
- [Settings](Settings.md): change defaults.
- [Portable use](Portable-use.md): where SolokPDF keeps its settings.
