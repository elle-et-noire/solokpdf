# Search

Find text in a document, list every match in the Find window, and send selected text to a web search or translation service.

**Press `Ctrl + F`, type, then `Enter`.** At a glance:

- **Find bar:** `Ctrl + F` or the toolbar's search button.
- **Next / previous match:** `F3` / `Shift + F3`.
- **Find the selected text:** `Ctrl + F3` / `Ctrl + Shift + F3`.
- **Find window:** `Ctrl + Shift + F` lists every match.
- **Search history:** `Alt + Down` in the search field.

## Find text

- Press `Ctrl + F`, click the toolbar's search button or choose **Go To → Find…**. The find bar opens below the search button.
- Type and press `Enter`; `F3` and `Shift + F3`, or the bar's arrows, go to the next and previous match. The bar shows the match count.
- The bar's buttons turn on match case and whole words.
- `Alt + Down` opens the search history, `Alt + Up` closes it.
- `Esc` closes an open search-history list first, then the bar. The bar's close button also returns focus to the control you used before Find, if it is still available.

Matches use `SearchMatchColor` and the current one uses `CurrentSearchMatchColor`. The current match also has an outline that stays visible over selected text. [Themes](Themes.md#make-your-own-theme)

## Use the Find window

`Ctrl + Shift + F`, the find bar's window button or its menu opens a floating window that lists every match with its excerpt. Click a match to go to it; right-click to copy its excerpt. Switching between the bar and the window keeps the query and the matches.

Choose **Dock Find in Sidebar** in the Find window to show the list beside the document. **Float Find** moves it back. Both positions keep the query, page range and selected match. Press `Esc` in Find to close it and return to the previous sidebar view. Switching document tabs also closes Find.

## Search or translate the selection

Select text, right-click and open **Search with** or **Translate with**. The same are in **Tools → Selection**.

- **Search with:** Google, Bing, Wikipedia, Google Scholar.
- **Translate with** lets you use **Default** or choose a provider such as Google or DeepL. Installed tools such as Grok Build, Claude Code, OpenAI Codex and Antigravity also appear here.
- **Visual Search With Google Lens** sends the selection, an image or the page as a picture.

To add a service of your own, add an entry to `SelectionHandlers` in the settings file (**Settings → Advanced**): a name and a URL in which `${selection}` stands for the selected text.

## Tips

- Use `-search <text>` to open a document with a search; see [Command-line arguments](Command-line-arguments.md).
- Use `/` to search when Vim keys are on.
- Search the outline and annotations from the sidebar; see [Outline and sidebar](Sidebar.md).

## See also

- [Outline and sidebar](Sidebar.md): search the outline and annotations.
- [Hotkeys and command palette](Hotkeys-and-command-palette.md): search commands, tabs and history.
