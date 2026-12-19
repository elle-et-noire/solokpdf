# PDF tools

Merge, split, redact, sign, fill, convert and script PDFs. The tools are under **Tools → PDF Operations** and **Tools → Annotations**, and in the command palette. They write new files and keep your unsaved edits.

**Choose Tools → PDF Operations, then the tool.** At a glance:

- **Merge PDF…:** combine PDFs and reorder their pages.
- **Extract Pages / Delete Pages From PDF:** split a PDF.
- **Redact / Apply Redactions:** remove text and images for good.
- **Sign Document… / Sign With Image:** sign a PDF.
- **Encrypt PDF / Decrypt PDF:** add or remove a password.
- **Convert to Images… / Convert to PDF…:** change the format.

## Merge PDFs and reorder pages

**Tools → PDF Operations → Merge PDF…** opens a grid of pages, starting with the current document.

- Right-click blank space to **Add Files**, **Paste** or **Select All**.
- Select pages and drag them to reorder, or right-click them for the page menu.
- **Save** or **Save As** writes the result. Unsaved edits of the document you started from are included.

If the result has pages from an encrypted PDF, it must start from an encrypted PDF too: use **Encrypt PDF** on the first document, then merge from the encrypted copy.

## Extract or delete pages

**Extract Pages** writes the pages you choose to a new PDF; **Delete Pages From PDF** writes one without them. Both keep the source's encryption.

**Save Trimmed Pages As…** writes the pages cropped to what you see after **View → Page Display → Trim Empty Margins** or **Trim Pages To Selection**.

## Redact a PDF

1. Choose **Tools → Annotations → Redact** and mark what to remove.
2. Choose **Apply Redactions**. The text and images under the marks are removed from the page.
3. Save. The saved file no longer contains what you redacted.

## Sign a PDF

- **Sign Document…** adds a digital signature with a certificate.
- **Sign With Image** places an image of your signature.
- **Insert Image…** adds any image to the page.

Signed documents show their status in a bar below the toolbar; see [Outline and sidebar](Sidebar.md#check-signatures).

## Fill PDF forms

Click a form field and type, or pick an option. **View → Page Display → Highlight Form Fields** shows where the fields are. Save the form like annotations: the toolbar's Save button or `Ctrl + Shift + S`.

## Extract text

**Tools → PDF Operations → Extract Text From Document** saves the document's text to a file. To copy one page's text, right-click it and choose **Select Page Text**, then `Ctrl + C`.

## Save a page region as an image

1. Hold `Ctrl` and drag over the page to select a rectangle.
2. Right-click it and choose **Copy Selection as Image** or **Save Selection as Image…**.

**More Selection Actions** in the same menu also prints, zooms to or trims pages to the rectangle. To save a whole page, right-click its thumbnail and save the page as an image.

## Print selected pages

Press `Ctrl + P` and choose the pages in the Windows print dialog. To print a region, select it with `Ctrl` + drag and choose **More Selection Actions → Print Selection…**. `-print-settings` sets pages on the command line; see [Command-line arguments](Command-line-arguments.md#print).

## Run a PDF script

**Tools → PDF Operations → Run PDF Script…** runs a JavaScript script on the document with MuPDF's PDF API. The dialog takes the script and its arguments and shows its output.

Save current edits before opening Run PDF Script. The script receives the path to the saved PDF.

## Convert, compress and encrypt

- **Convert to Images…** saves pages as images in the background; Cancel stops the rest.
- **Convert to PDF…**, **Convert EPUB to PDF…** and **Convert CAJ to PDF…** make PDFs from other formats.
- **Compress PDF** and **Decompress PDF** rewrite the file's streams.
- **Encrypt PDF** adds a password; **Decrypt PDF** writes a copy that opens without one.
- **Bake PDF** makes annotations and form entries part of the page.
- **Show PDF Info** and **Show Document Table Of Contents** show the file's structure.

## Tips

- Use Merge to reorder pages of a single PDF: open it, choose **Merge PDF…**, drag, save.
- Use **Decrypt PDF** before sending a file to a tool that can't open encrypted PDFs.
- PDFium tabs run these tools through MuPDF; see [PDFium and MuPDF](PDFium-and-MuPDF.md).

## See also

- [Annotating](Annotating.md): annotations and saving.
- [PDFium and MuPDF](PDFium-and-MuPDF.md): which engine does what.
