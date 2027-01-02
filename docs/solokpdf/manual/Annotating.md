# Annotating

Highlight, underline, add notes, draw and stamp on a PDF. Pick a tool to start placing an annotation.

**Select text and click Highlight to mark it.**

- Select text and press `A` to highlight it.
- **Underline:** select text, then `U`.
- Open **Annotation Tools** for Text, Free Text and Ink. **Tools → Annotations** offers shapes, stamps and redaction.
- **Delete:** select an annotation, then `Ctrl + Delete`.
- **Undo:** `Ctrl + Z`; redo `Ctrl + Shift + Z`.
- **Save:** the toolbar's Save button or `Ctrl + Shift + S`.

## Highlight text

- Select text. Click **Highlight** on the selection toolbar, or use its arrow to choose a color.
- Or press `A` (highlight) or `U` (underline). `Shift + A` and `Shift + U` also select the new annotation.
- Or right-click the selection and choose **Highlight**. Open **More Annotations** for **Underline**, **Squiggly** and **Strike Out**.
- Or pick the Highlighter on the toolbar and select text: each selection becomes a highlight.

Right-click selected text and open **More Annotations** to add a note, underline or strike out text. **Translate with**, **Search with** and **Read Aloud** are on the same right-click menu.

## Use the annotation tools

Click the arrow next to Highlighter to open **Annotation Tools**. The tool you choose takes Highlighter’s place until you finish. In narrow windows, look for the **Annotation Tools** icon or **More actions → Annotations**.

**Tools → Annotations** has the rest: **Shapes** (Line, Polyline, Square, Circle, Polygon), Stamp, Caret, File Attachment, Redact and Apply Redactions.

- Click a tool, then click or drag on the page to place it.
- While a tool is being placed its button shows selected. Click it again or press `Esc` to stop.

## Select, move and delete annotations

- Click an annotation to select it. A drag that starts on a highlight or other text markup selects text instead.
- Drag shapes, notes, stamps and ink to move them.
- Over a link, a click goes to the annotation; `Ctrl` + click follows the link.
- `Esc` deselects. With one selected, a click elsewhere only deselects.
- Right-click an annotation to edit its comment, change its color or attach its text to AI Chat when available.
- Right-click a text markup and choose **Change Type** to switch between **Highlight**, **Underline**, **Squiggly** and **Strike Out**. The check mark shows the current type. The text range, color, comment, author and creation date stay the same.
- Delete the selected annotation with `Ctrl + Delete`, the annotation toolbar's Delete or the context menu.
- `Ctrl + X` cuts an annotation; the context menu also copies it.

## Edit a comment

- In the [Annotations view](Sidebar.md#list-annotations), click the comment or press `F2`.
- Or right-click the annotation and choose **Show Comment**.

## Change colors

- Right-click a tool on the toolbar to change its color.
- The highlight arrow on the selection toolbar offers colors from `Annotations.PresetColors`.
- **Custom...** in the palette picks any color. Right-click a custom swatch and choose **Remove this color** to drop it.

## Undo and save

- `Ctrl + Z` undoes an edit, `Ctrl + Shift + Z` redoes it.
- While there are edits, hover over **Save** to check the destination file. If the button doesn't fit on the default toolbar, open **More actions** and choose the save command showing the filename. `Ctrl + Shift + S` saves to the same PDF.
- `Ctrl + S` saves a copy with the edits instead.
- Closing a document with unsaved edits asks before discarding them.

## Add an image

- `Ctrl + V` pastes an image from the clipboard onto the page.
- **Tools → PDF Operations → Insert Image…** adds an image file.

## Tips

- Use `*` in the command palette to find an annotation by its text.
- Use the color dots to keep a color code, such as yellow for key points and red for questions.
- Annotations, forms and redaction on PDFium tabs go through MuPDF, loaded only when you edit; see [PDFium and MuPDF](PDFium-and-MuPDF.md).

## See also

- [Outline and sidebar](Sidebar.md#list-annotations): list and filter annotations.
- [PDF tools](PDF-tools.md): redact, sign and fill forms.
