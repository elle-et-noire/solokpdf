# PDFium forms and signing

## External updates

Automatic reload waits while the current document has unsaved edits or an
active text/choice editor. The pending update survives tab switches. Canceling
the editor lets the update run on the next tab selection. Reloading another
window leaves the editor intact.

Reload Document commits active form input, then offers Save, Discard or Cancel
for unsaved changes. A failed save or Cancel keeps the document and Undo history.
Save's intentional reload and Discard Changes still proceed.
`tests/auto-reload-unsaved.ts` covers both engines on Windows.

## Text and search after edits

Form edits invalidate cached text on all acquired pages, including fields
changed by JavaScript on other pages. PDFium follows its MuPDF editor's text
generation; fields that were empty in the source also become searchable.
Search skips, current matches, counts, snippets and selection coordinates
refresh after edits and Undo/Redo. Borrowed text and glyph data stay alive
until the engine closes.

Validation rejection can still change other fields through JavaScript, so
text invalidation runs after every setter attempt. Committed changes are
tracked separately from acceptance, including JavaScript side effects and
calculations during appearance refresh. A failed refresh reports a warning
and keeps the committed edit. Without a journal, edits are conservatively
marked modified because their changes cannot be inspected.
Choice fields return validation rejection rather than reporting success.
`tests/form-text-cache.ts` covers both engines, in-place text entry, choice,
checkbox, empty fields, cross-page calculations and rejected-input side effects.

## Document JavaScript

PDFium reports document JavaScript but does not run MuPDF's scripts itself.
When `DisableJavaScript` is off and PDFium finds a document-level action, the
engine opens its existing MuPDF annotation editor before the first render.
MuPDF runs the scripts there, and its widget drawing shows initialized values
over PDFium's page. The check is a PDFium action count; files without actions
and runs with JavaScript disabled do not load the editor on open. This keeps
ordinary files on the PDFium-only path. Deferring the editor until after the
first render would need a second render and could show stale field values.
`tests/ad-hoc-pdfium-document-js.ts` checks the behavior in both engines.

## Digital signing

Sign Document uses the PDFium document's lazy MuPDF annotation editor. Opening
the dialog loads it only when needed to list unsigned fields and count existing
signatures. A click on an unsigned signature field uses the same editor and
preselects that field. Ordinary PDF opens and renders do not load MuPDF.

`PdfSign.cpp` signs the editor, including `CmdSignDocument certify` and its
DocMDP permissions. The existing save path writes the signed file with MuPDF's
incremental save, then reloads it through the configured engine. PDFium's save
is avoided because it can copy every parsed object. Reload retains the current
display state, including the page position.

Annotation and form edits already live in that editor. Signing adds its change
there, so Save As or overwrite saves those edits and the signature together.
Canceling the save leaves them unsaved, as in the MuPDF document path. The
existing unsaved-changes prompt handles them on close or reload.

Failed signature preparation restores the field, lock/certification settings,
Undo/Redo history, pending signers and loaded widgets. Existing edits and
signatures survive. Certificate and image inputs are read before editing;
preparation requires an idle Undo journal. A successful preparation is one
Undo step. Canceling the save dialog or failing to open the output keeps the
prepared signature and its signer pending. Undo removes both and disables
Redo for that signature. A saved signature cannot be undone. The regression
coverage and later save failure cases are in the [signature audit](adr/inventory.md#署名の保存と-undo-の照合).

`tests/ad-hoc-pdfium-signing.ts` signs and certifies through both engines,
verifies the saved bytes, and reopens the result. `tests/issue-5964.ts` covers
the signature-field click; `tests/ad-hoc-sign-document.ts` covers the dialog.
