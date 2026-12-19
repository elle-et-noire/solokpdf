# Reading

Lay out pages, zoom, move through a document and read it full screen. Most of these are in the **View** and **Go To** menus and on the left of the toolbar.

**Press `Ctrl + 2` to fit the page width, `Ctrl + 0` to fit the whole page.** At a glance:

- **Layout:** single page `Ctrl + 6`, facing `Ctrl + 7`, book `Ctrl + 8`, continuous `C`.
- **Zoom:** `Ctrl + +` / `Ctrl + -`, cycle fit modes `Z`, custom `Ctrl + Y`.
- **Pages:** next `N`, previous `P`, go to page `G`, back `Backspace`.
- **Fullscreen:** `F11`; presentation `F5`. `Esc` leaves either.
- **Scroll automatically:** `Ctrl + Shift + H`.

## Change the page layout

- **View → Single Page**, **Facing**, **Book View** and **Show Pages Continuously**, or `Ctrl + 6`, `Ctrl + 7`, `Ctrl + 8` and `C`.
- The toolbar's Page View drop-down offers the layouts and rotation.
- When space permits, **Trim Empty Margins** is beside Page View. The button is highlighted while trimming is on.
- Rotate with `[` and `]` (**View → Rotate Left / Rotate Right**).
- **View → Page Display** has the rest: manga mode, uniform page width, trimming empty margins, reading columns, mirroring and the reading bar.
- Right-click outside the page for zoom and layout.

The default layout is **Default Layout** under **Settings → Commonly used**.

## Zoom in and out

- `Ctrl + +` and `Ctrl + -`, the toolbar's zoom buttons, or `Ctrl` + mouse wheel.
- In the default toolbar, type a percentage between the zoom buttons and press `Enter`. `Esc` restores the current value. **Fit Page** and **Fit Width** keep the current page layout. Use **More actions** for these commands when space is tight.
- Fit page `Ctrl + 0`, actual size `Ctrl + 1`, fit width `Ctrl + 2`, fit content `Ctrl + 3`, zoom to the selection `Ctrl + 4`.
- `Z` cycles through fit page, fit width, fit height, fit content, fit visible and shrink to fit; `Ctrl + Y` enters a zoom level.
- **View → Zoom** also has Fit Height, Fit by Orientation, Fit Visible and Shrink To Fit.

The default zoom is **Default Zoom** under **Settings → Commonly used**.

## Move through the document

- Scroll with the arrow keys or `J` / `K`; `Space` and `PageDown` scroll a screen.
- `N` and `P` go to the next and previous page, `Home` and `End` to the first and last.
- `G` or `Ctrl + G` goes to a page number; the toolbar's page box does too.
- **Go To → Next Chapter / Previous Chapter** move by chapter.
- `Backspace` and `Shift + Backspace` (or `Alt + Left` / `Alt + Right`) go back and forward through the places you jumped from.
- A wide toolbar also has **Previous Reading Position** and **Next Reading Position** buttons after the page display controls.
- Type a number before a scroll or page key to repeat it: `3J` scrolls three lines. The count shows at the bottom right; `Esc` clears it.

`KeyScrollLineAmount` sets how far one key press scrolls.

## Read in fullscreen or presentation

- Fullscreen: `F11`, `Ctrl + Shift + L`, `F` or **View → Fullscreen**.
- Presentation (one page, nothing else on screen): `F5`, `Ctrl + L`, `Shift + F11` or **View → Presentation**.
- In presentation, `W` and `.` show a white or black screen.
- `Esc` leaves fullscreen or presentation; so does **Exit Fullscreen** in the context menu.

A click turns the page in both. To select text and follow links instead, turn off **Full screen click turns page** under **Settings → Reading and navigation** (`FullScreenClickTurnsPage`); keys and the wheel still turn pages.

`Fullscreen.Toolbar`, `Fullscreen.ShowMenubar` and `Fullscreen.DisplayMode` set what fullscreen shows.

## Scroll automatically

Press `Ctrl + Shift + H` or choose **View → Automatically Scroll**. A bar appears with Pause, Reverse and Stop; the arrow keys change the speed.

`ReadingAutoScrollSpeed` sets the speed and `ReadingAutoScrollMinutes` pauses after a time.

## Keep your place with a reading bar

**View → Page Display → Reading Bar** highlights a band of lines across the page. Drag its top or bottom edge to change its height.

`ReadingBar.Background`, `ReadingBar.Invert` (dim everything else instead) and `ReadingBar.Height` change its look.

## Have the document read aloud

Use the toolbar's read aloud button or **Tools → Read Aloud**. A bar with Pause and Stop appears while it reads. `ReadAloudVoiceId` and `ReadAloudSpeed` set the voice and speed.

## Read comics and manga

- **View → Page Display → Manga Mode** reads right to left.
- In facing and book view, a landscape page fills both columns (`ComicBookUI.LandscapeAsSpread`).

## Preview a citation

Set `CitationHoverDelay` (for example to `300`) and hover over an internal link, such as a citation or a figure reference: a popup shows its target. `-1` turns it off.

Right-click a blank area of a page in a saved PDF and choose **Copy Page Link** to copy a file link to that page.
Choose **Copy Selection Link** to link to the selected area on its first page. In the Annotations sidebar, choose **Copy Annotation Location Link** to link to an annotation's position. Put these links in an app that opens `solokpdf:` links. The SolokPDF installer registers the link handler in Windows.

For a figure, paste the result of **Copy Image** or **Copy Selection as Image** first. Then copy and paste the page link as its source.

## Browse files in the folder

`Ctrl + Shift + Right` and `Ctrl + Shift + Left` open the next and previous file in the folder. `Ctrl + Shift + Up` (**File → Other Ways to Open → Browse Files In Folder…**) lists them to pick from.

## Overlay a page grid and measure

**Tools → Measurement** has **Page Grid**, **Configure Page Grid…** and **Measure**, for measuring distances on the page.

## Tips

- Press `I` to show the page number, `M` to show the cursor position in page units.
- Use `Shift + I` to swap page colors for the session; see [Themes](Themes.md#recolor-pages).
- Use Vim keys if you prefer them; see [Hotkeys and command palette](Hotkeys-and-command-palette.md#use-vim-keys).

## See also

- [Outline and sidebar](Sidebar.md): jump by chapter or thumbnail.
- [Search](Search.md): find text.
- [Keyboard shortcuts](Keyboard-shortcuts.md): every key.
