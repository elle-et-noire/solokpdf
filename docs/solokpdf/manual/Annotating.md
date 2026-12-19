# Annotating

Highlight, underline, add notes, draw and stamp on a PDF. There is no edit mode: the annotation tools are always in the middle of the toolbar while the document takes annotations, and picking one starts placing it.

**Select text and click a color dot to highlight it.** At a glance:

- **Highlight:** select text, then a color dot on the selection toolbar, or press `A`.
- **Underline:** select text, then `U`.
- **Tools:** Highlighter, Note, Free Text and Ink on the toolbar; shapes, stamps and redaction under **Tools → Annotations**.
- **Delete:** select an annotation, then `Ctrl + Delete`.
- **Undo:** `Ctrl + Z`; redo `Ctrl + Shift + Z`.
- **Save:** the toolbar's Save button or `Ctrl + Shift + S`.

## Highlight text

- Select text. The selection toolbar shows Copy and a dot per highlight color; click a dot to highlight in that color. That color becomes the highlight color.
- Or press `A` (highlight) or `U` (underline). `Shift + A` and `Shift + U` also select the new annotation.
- Or right-click the selection and choose **Highlight**, **Underline**, **Strike Out** or **More Annotations**.
- Or pick the Highlighter on the toolbar and select text: each selection becomes a highlight.

The selection toolbar's ⌄ menu has Underline, Squiggly, Strike Out, a text note, Translate and Read Aloud.

## Use the annotation tools

The toolbar holds Highlighter, Note (Text), Free Text and Ink, then the color button. The lines under Highlighter and Ink show their colors. Open **Annotation Tools** for hidden tools. In the narrowest windows, use **More actions → Annotations**.

**Tools → Annotations** has the rest: **Shapes** (Line, Polyline, Square, Circle, Polygon), Stamp, Caret, File Attachment, Redact and Apply Redactions.

- Click a tool, then click or drag on the page to place it.
- While a tool is being placed its button shows selected. Click it again or press `Esc` to stop.

## Select, move and delete annotations

- Click an annotation to select it. A drag that starts on a highlight or other text markup selects text instead.
- Drag shapes, notes, stamps and ink to move them.
- Over a link, a click goes to the annotation; `Ctrl` + click follows the link.
- `Esc` deselects. With one selected, a click elsewhere only deselects.
- Right-click an annotation to edit its comment, change its color or attach its text to AI Chat when available.
- Delete the selected annotation with `Ctrl + Delete`, the annotation toolbar's Delete or the context menu.
- `Ctrl + X` cuts an annotation; the context menu also copies it.

## Edit a comment

- In the [Annotations view](Sidebar.md#list-annotations), click the comment or press `F2`.
- Or right-click the annotation and choose **Show Comment**.

## Change colors

- The color button on the toolbar shows the color the current tool uses. Its drop-down sets it.
- The dots on the selection toolbar come from `Annotations.PresetColors`.
- **Custom...** in the palette picks any color. Right-click a custom swatch and choose **Remove this color** to drop it.

## Undo and save

- `Ctrl + Z` undoes an edit, `Ctrl + Shift + Z` redoes it.
- The Save button appears on the toolbar while there are edits; its tooltip names the file it writes. `Ctrl + Shift + S` saves to the same PDF.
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
