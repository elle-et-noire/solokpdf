# Outline and sidebar

The sidebar on the left shows one view at a time: the document's Outline, page Thumbnails, Annotations, Favorites, Signatures or Layers. Use it to jump through a document and to review what you marked.

**Press `F12` to show the Outline.** At a glance:

- **Sidebar:** `Ctrl + Shift + B` or the toolbar's sidebar button.
- **Outline:** `F12`; search it with `Ctrl + Shift + O`.
- **Thumbnails:** **View → Show Thumbnails**.
- **Annotations:** **Tools → Annotations → Find Annotation**.
- **Favorites:** add with `Ctrl + B`; **Favorites → Show Favorites**.

## Show or hide the sidebar

- Press `Ctrl + Shift + B` or click the toolbar's sidebar button.
- Click a view icon at the top of the sidebar to switch views. Running the command of the view on show (`F12` for the Outline) closes the sidebar.
- Right-click the sidebar header to switch views, set the view's options or turn on **Auto-hide Sidebar** (also in **View → Window Layout**).
- If a shortcut requests an unavailable view, a notification explains why.
- Drag the sidebar's edge to resize it. In a narrow window it narrows to leave the document room, and gets your width back when the window grows.
- **Settings → Toolbar and sidebar → Compact Reader Lists** fits more Outline and Find results on screen.

## Dock document properties

Press `Ctrl + D` and choose **Dock in Sidebar** to follow the active document. Select and copy any of the displayed properties. Press `Ctrl + D` again to open the floating window with details such as fonts and certificates.

## Use the outline

- `F12` (**View → Show Outline**) shows the document's table of contents. Click an entry to go there.
- Right-click an entry to copy its title, act on its destination or expand or collapse its chapter.
- Choose **Outline Expansion** to expand or collapse the whole tree, choose a depth or reveal the current page.
- Choose **Display Options** for **Show Page Numbers**, **Wrap Outline Titles** and **Highlight Only the Current Item** (`ShowTocPageNumbers`, `TocWrapText`, `TocHighlightAllMatches`).
- Right-click blank space to access all expansion and display options directly. The header menu also lists the display options.
- `%` or `Shift + F12` opens the outline in the [command palette](Hotkeys-and-command-palette.md).

## Search the outline

Click the magnifier at the header's top right, press `Ctrl + Shift + O` or choose **Search Outline** in the outline menu. Type to filter the entries.

The Outline reports when it is being built and when the search has no matches. If docked Find or Properties covers the Outline, closing the dock brings back the search and its results.

`Esc` clears the text, then hides the field. Clicking the magnifier again hides it too, and hiding clears the filter.

## Browse thumbnails

**View → Show Thumbnails** shows the pages as thumbnails; the current page is framed. `&` opens them in the command palette.

Right-click a thumbnail to go to its page, add or remove a favorite, save the page as an image, or extract pages starting from it.

## List annotations

The Annotations view lists every annotation as a card, in reading order: its color, type, page, marked text and comment.

Cards appear as their pages are indexed. You can search the cards already shown, choose **Stop annotation scan**, or continue with **Resume annotation scan**.

- Click the Annotations icon to browse the cards. **Tools → Annotations → Find Annotation** opens the list with the search field focused.
- Click a card to go to the annotation and select it.
- Click the comment, or press `F2`, to edit it in place. `Enter` commits, `Shift + Enter` adds a line, `Esc` reverts.
- `Delete` removes the selected cards. Right-click for **Go to Annotation Page** and **Copy Marked Text**.
- **Copy as Markdown** copies the selected cards with their marked text, comments, and page links. Paste the result into your notes app.
- Right-click the sidebar header and choose **Compact Annotation Cards** to show a one-line quote and comment on unselected cards. Select a card to see more. The same option is in **Settings → Toolbar and sidebar**.

## Filter annotations

Click the magnifier at the top right to search comments and marked text. If the annotations use two or more colors, click the dots to filter by color.

In the search field, press `Esc` to clear both filters, then `Esc` again to close the field. Clicking the magnifier again clears and closes both filters.

You can also enter conditions in the search field.

| Filter         | Keeps                                              |
| -------------- | -------------------------------------------------- |
| `todo`         | annotations whose text contains "todo"             |
| `:a=name`      | annotations by that author (`:a!=name` drops them) |
| `:t=highlight` | annotations of that type (`:t!=line` drops a type) |
| `:c+`          | annotations with a comment (`:c-`: without)        |

Repeating `:a=` or `:t=` keeps either value; everything else must all match. `*` in the command palette searches annotations too.

## Add a favorite

- Press `Ctrl + B` or choose **Favorites → Add to favorites** to remember the current page.
- **Favorites → Show Favorites** shows them in the sidebar, **Show Favorites in Tab** in a tab of their own.
- Click the search button at the top right, or choose **Search Favorites** in the list's context menu, to open the search field. Click the button again to close it and clear the filter.
- The list tells you when you have no favorites yet or when none match the search.
- Click a favorite to go there. Right-click it to open it in a new tab, edit or remove it.
- **Favorites → Edit Favorites…** edits them all. `$` opens them in the command palette.

## Show layers

**View → Window Layout → Show Layers** lists the document's optional content layers. Right-click a layer to show or hide it (MuPDF tabs), or restore the default visibility from the header.

## Check signatures

**View → Window Layout → Show Signatures** lists the document's digital signatures. A bar below the toolbar also shows their status. Right-click a signature for its properties and the signer's certificate.

## Tips

- Use `Ctrl + Shift + O` from any view to search the outline.
- Use Favorites on Home to jump into a document at a saved page.
- Use **Change Scrollbars (App-wide)…** in **View → Window Layout** to change the sidebar's scrollbars along with the document's.

## See also

- [Annotating](Annotating.md): make the annotations listed here.
- [Hotkeys and command palette](Hotkeys-and-command-palette.md): the palette's modes.
