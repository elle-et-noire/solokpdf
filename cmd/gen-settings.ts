// gen-settings.ts - replaces Go "-gen-settings" flag
// Generates src/Settings.h, src/Settings.cpp, website HTML docs, and markdown docs from settings definitions

import { existsSync, readFileSync, writeFileSync, mkdirSync } from "node:fs";
import { join, dirname, resolve } from "node:path";
import { extractSumatraVersion, clangFormatFiles, runLogged, isGitClean, websiteDocsDir } from "./util";

async function runCapture(cmd: string, args: string[], cwd?: string): Promise<string> {
  const proc = Bun.spawn([cmd, ...args], { stdout: "pipe", stderr: "pipe", cwd });
  const exitCode = await proc.exited;
  if (exitCode !== 0) {
    throw new Error(`${cmd} failed with exit code ${exitCode}`);
  }
  return await new Response(proc.stdout).text();
}

function writeFileMust(path: string, data: string): void {
  mkdirSync(dirname(path), { recursive: true });
  writeFileSync(path, data, "utf-8");
}

interface Type {
  name: string;
  ctype: string;
}

class Field {
  Name: string;
  Type: Type;
  Default: any;
  Comment: string;
  NotSaved = false;
  CName: string;
  // saved & deserialized like any setting, but hidden from the advanced
  // settings dialog (app-managed / deprecated-for-migration values)
  Internal = false;
  InternalWhen: string | null = null;
  // a credential: left out of crash reports and not edited in the dialog
  Secret = false;
  // not written by genStructMarkdown or genStructHTML. .internal() does not do this
  OmitFromDocs = false;
  DocComment: string;
  // technical detail (units, formats, key names) for the docs; Settings doesn't show it
  DocNote = "";
  // takes effect after a restart; Settings says so under the description
  Restart = false;
  // reaches documents opened after the change; Settings says so too
  Reopen = false;
  Version = "2.3";
  StructName = "";
  // see enum() / emptyMeans()
  EnumValues: string[] | null = null;
  EnumEmpty: string | null = null;

  constructor(name: string, typ: Type, def: any, comment: string) {
    this.Name = name;
    this.Type = typ;
    this.Default = def;
    this.Comment = comment;
    this.CName = name !== "" ? toCName(name) : "";
    this.DocComment = comment;
  }

  // fluent modifiers, chainable: field(...).ver("3.6").internal()
  ver(v: string): this {
    this.Version = v;
    return this;
  }
  internal(): this {
    this.Internal = true;
    return this;
  }
  internalWhen(condition: string): this {
    this.InternalWhen = condition;
    return this;
  }
  secret(): this {
    this.Secret = true;
    return this;
  }
  omitFromDocs(): this {
    this.OmitFromDocs = true;
    return this;
  }
  notSaved(): this {
    this.NotSaved = true;
    return this;
  }
  doc(s: string): this {
    this.DocComment = s;
    return this;
  }
  docNote(s: string): this {
    this.DocNote = s;
    return this;
  }
  restart(): this {
    this.Restart = true;
    return this;
  }
  reopen(): this {
    this.Reopen = true;
    return this;
  }
  // a string setting restricted to these values; the docs list them and
  // loading replaces anything else with the default
  enum(values: string[]): this {
    this.EnumValues = values;
    return this;
  }
  // an enum that may also be empty; `meaning` says what empty stands for
  emptyMeans(meaning: string): this {
    this.EnumEmpty = meaning;
    return this;
  }
  structName(structName: string): this {
    this.StructName = structName;
    if (this.Type.name === "Array") {
      this.Type.ctype = `Vec<${structName}*>*`;
    }
    if (this.Type.name === "Struct" || this.Type.name === "Compact") {
      this.Type.ctype = structName;
    }
    if (this.Type.name === "StructPtr") {
      this.Type.ctype = `${structName} *`;
    }
    return this;
  }
}

const Bool: Type = { name: "Bool", ctype: "bool" };
const Color: Type = { name: "Color", ctype: "Str" };
const Float: Type = { name: "Float", ctype: "float" };
const Int: Type = { name: "Int", ctype: "int" };
const Str: Type = { name: "String", ctype: "Str" };
const Comment: Type = { name: "Comment", ctype: "" };

function toCName(name: string): string {
  if (name === "URL") return "url";
  // "AIChat..." -> "aiChat..." (not "aIChat...")
  if (name.startsWith("AI") && name.length > 2) {
    return "ai" + name.slice(2);
  }
  return name[0].toLowerCase() + name.slice(1);
}

function field(name: string, typ: Type, def: any, comment: string): Field {
  return new Field(name, typ, def, comment);
}

function struct(name: string, fields: Field[], comment: string): Field {
  const typ: Type = { name: "Struct", ctype: name };
  const res = field(name, typ, fields, comment);
  res.StructName = name;
  return res;
}

function compactStruct(name: string, fields: Field[], comment: string): Field {
  const res = struct(name, fields, comment);
  res.Type.name = "Compact";
  return res;
}

// an optional sub-struct: a pointer that is null until the user sets it, and
// isn't written out at all while it's null. use it for a block that only some
// instances of a much-repeated struct (e.g. FileState) ever have
function structPtr(name: string, structName: string, fields: Field[], comment: string): Field {
  const typ: Type = { name: "StructPtr", ctype: `${structName} *` };
  const res = field(name, typ, fields, comment);
  res.StructName = structName;
  return res;
}

function array(name: string, fields: Field[], comment: string): Field {
  let structName = name;
  if (structName.endsWith("s")) {
    structName = structName.slice(0, -1);
  }
  const ctype = `Vec<${structName}*>*`;
  const typ: Type = { name: "Array", ctype };
  const res = field(name, typ, fields, comment);
  res.StructName = structName;
  return res;
}

function compactArray(name: string, typ: Type, def: any, comment: string): Field {
  const typ2: Type = { name: `${typ.name}Array`, ctype: `Vec<${typ.ctype}>*` };
  return field(name, typ2, def, comment);
}

function comment(text: string): Field {
  return field("", Comment, null, text);
}

function emptyLine(): Field {
  return comment("");
}

// values of the DisplayMode settings; page aspect is a default-only choice
const kDisplayModes = [
  "automatic",
  "single page",
  "facing",
  "book view",
  "continuous",
  "continuous facing",
  "continuous book view",
];
const kDefaultDisplayModes = [...kDisplayModes, "page aspect"];
const kToolbarModes = ["show", "hide", "overlay"];

function rgb(r: number, g: number, b: number): string {
  const hex = (n: number) => n.toString(16).padStart(2, "0");
  return `#${hex(r)}${hex(g)}${hex(b)}`;
}

function rgba(r: number, g: number, b: number, a: number): string {
  const hex = (n: number) => n.toString(16).padStart(2, "0");
  return `#${hex(a)}${hex(r)}${hex(g)}${hex(b)}`;
}

function isComment(f: Field): boolean {
  return f.Type.name === "Comment";
}

const ebookUI: Field[] = [
  field("FontName", Str, "", "Font for ebook text; empty keeps the book's own fonts.")
    .docNote(
      "e.g. Segoe UI, Georgia, Microsoft YaHei. Applied as user CSS with !important, which beats the document's own font-family even when it comes from an inline style attribute. Wrapping quotes are stripped. A name that can't be loaded is reported with a notification when the document opens.",
    )
    .ver("3.7"),
  field("FontSize", Float, 0, "Font size of ebook text; 0 uses the default.").docNote("In points; the default is 8."),
  compactArray("Margin", Float, null, "White space around ebook text.")
    .docNote(
      "In points (not screen pixels), like LayoutDx. One number sets all four sides, two are top/bottom and left/right, four are top, right, bottom, left - the same order as in CSS. Empty keeps the default (3 em above and below, 2 em left and right, so it follows the font size); 0 leaves no margin at all. Each value can be up to 200.",
    )
    .ver("3.7"),
  field("LineSpacing", Float, 0, "Line spacing of ebook text, such as 1.5; 0 keeps the book's own.")
    .docNote("Values from 0.5 to 5 are accepted.")
    .ver("3.7"),
  field("LayoutDx", Float, 0, "Width of the page an ebook is laid out on; 0 uses the default.").docNote(
    "In points (not screen pixels); the default is 420.",
  ),
  field("LayoutDy", Float, 0, "Height of the page an ebook is laid out on; 0 follows the window's shape.").docNote(
    "In points (not screen pixels). 0 derives it from the window when the document is opened, so Fit Width shows a whole page.",
  ),
  field("IgnoreDocumentCSS", Bool, false, "Ignore the ebook's own styles and use only Custom CSS."),
  field("CustomCSS", Str, null, "Extra CSS applied to ebooks.").docNote(
    "Set IgnoreDocumentCSS = true if the document's own CSS overrides it.",
  ),
  field("WindowBgCol", Color, "", "Background color around ebook pages; empty uses the theme.").ver("3.7"),
  field("DefaultDisplayMode", Str, "", "Page layout for ebooks; empty uses the default layout.")
    .enum(kDefaultDisplayModes)
    .emptyMeans("the global DefaultDisplayMode")
    .ver("3.7"),
];

// the colors after LinkColor are optional: when empty they're derived from
// TextColor / BackgroundColor / ControlBackgroundColor. That's said in each of
// their doc comments because it's the main thing you need to know when writing
// a custom theme
const theme: Field[] = [
  field("Name", Str, "", "name shown in the theme picker"),
  field("TextColor", Color, "", "color of text in menus, toolbar, tabs and sidebars"),
  field(
    "BackgroundColor",
    Color,
    "",
    "background color of the window around the document, the toolbar, the sidebar, the active tab and the scrollbars",
  ),
  field("ControlBackgroundColor", Color, "", "background color of dialogs and search fields"),
  field(
    "ActiveTabBackgroundColor",
    Color,
    "",
    "background color of the active tab; if empty, the color around the document",
  ).ver("3.7"),
  field(
    "InactiveTabBackgroundColor",
    Color,
    "",
    "background color of inactive tabs and the title bar; if empty, derived from ControlBackgroundColor",
  ).ver("3.7"),
  field("LinkColor", Color, "", "color of clickable links in the UI"),
  field("SelectionBackgroundColor", Color, "", "background color of selected items; empty derives from the theme").ver(
    "3.7",
  ),
  field("SelectionTextColor", Color, "", "text color of selected items; empty derives from the theme").ver("3.7"),
  field(
    "AccentColor",
    Color,
    "",
    "color that marks selected items, toggled-on buttons and keyboard focus; if empty, a blue for a light or dark theme",
  ).ver("3.7"),
  field("TextSelectionColor", Color, "", "document text selection overlay, #aarrggbb; empty uses the default"),
  field("SearchMatchColor", Color, "", "search result overlay, #aarrggbb; empty uses the default"),
  field("CurrentSearchMatchColor", Color, "", "current search result overlay, #aarrggbb; empty uses the default"),
  field(
    "DisabledTextColor",
    Color,
    "",
    "color of disabled (grayed out) text; if empty, derived from the colors above",
  ).ver("3.7"),
  field(
    "DarkerTextColor",
    Color,
    "",
    "color of secondary / muted text like the page label; if empty, derived from the colors above",
  ).ver("3.7"),
  field(
    "HotBackgroundColor",
    Color,
    "",
    "background color of a control the mouse is over; if empty, derived from the colors above",
  ).ver("3.7"),
  field("EdgeColor", Color, "", "color of control borders and separators; if empty, derived from the colors above").ver(
    "3.7",
  ),
  field(
    "HotEdgeColor",
    Color,
    "",
    "border color of a control the mouse is over; if empty, derived from the colors above",
  ).ver("3.7"),
  field(
    "DisabledEdgeColor",
    Color,
    "",
    "border color of a disabled control; if empty, derived from the colors above",
  ).ver("3.7"),
  field(
    "ErrorBackgroundColor",
    Color,
    "",
    "background color of error messages; if empty, derived from the colors above",
  ).ver("3.7"),
  field(
    "NotificationBackgroundColor",
    Color,
    "",
    "background color of notification tips; if empty, derived from the colors above",
  ).ver("3.7"),
  field(
    "NotificationHighlightColor",
    Color,
    "",
    "background color of a highlighted notification tip; if empty, derived from the colors above",
  ).ver("3.7"),
  field(
    "NotificationHighlightTextColor",
    Color,
    "",
    "text color of a highlighted notification tip; if empty, derived from the colors above",
  ).ver("3.7"),
  field(
    "HoverPreviewBackgroundColor",
    Color,
    "",
    "background of the citation hover preview's frame; if empty, pale yellow in light themes, HotBackgroundColor in dark ones",
  ).ver("3.7"),
  field(
    "HoverPreviewEdgeColor",
    Color,
    "",
    "border color of the citation hover preview; if empty, uses HotEdgeColor",
  ).ver("3.7"),
  field(
    "ScrollbarColor",
    Color,
    "",
    "background of the overlay scrollbars (Scrollbars = smart or overlay); if empty, the surface the bar scrolls: the color around the document, or a list's own background",
  ).ver("3.7"),
  field(
    "ScrollbarThumbColor",
    Color,
    "",
    "thumb and arrows of the overlay scrollbars and lists; if empty, EdgeColor, or DisabledTextColor where EdgeColor is too close to ScrollbarColor",
  ).ver("3.7"),
  field("ColorizeControls", Bool, false, "if true, apply the theme colors to Windows controls and window areas too"),
  field("LetterSpacing", Float, 0, "Extra space between UI letters, from 0 to 3 device-independent pixels."),
];

const tabFile: Field[] = [field("Path", Str, "", "path of the document")];

const tabGroup: Field[] = [
  field("Name", Str, "", "name of the tab group, as shown when restoring it"),
  array("TabFiles", tabFile, "documents that belong to this tab group"),
  field(
    "AutoSync",
    Bool,
    false,
    "if true, the group follows the tabs of the window it was saved from or restored into",
  ).ver("3.7"),
];

// screen coordinates in real (already DPI-scaled) pixels: these are saved from
// the actual window, not authored by hand, so they must not be scaled again
const windowPos: Field[] = [
  field("X", Int, 0, "x coordinate of the top-left corner, in screen pixels"),
  field("Y", Int, 0, "y coordinate of the top-left corner, in screen pixels"),
  field("Dx", Int, 0, "width, in screen pixels"),
  field("Dy", Int, 0, "height, in screen pixels"),
];

const windowSize: Field[] = [
  field("Dx", Int, 0, "width, in screen pixels"),
  field("Dy", Int, 0, "height, in screen pixels"),
];

const pointPos: Field[] = [
  field("X", Int, 0, "x coordinate, in screen pixels"),
  field("Y", Int, 0, "y coordinate, in screen pixels"),
];

const keyboardShortcut: Field[] = [
  field(
    "Cmd",
    Str,
    "",
    "command to run, e.g. CmdOpenFile. See [the list of commands](https://www.sumatrapdfreader.org/docs/Commands)",
  ),
  field("Key", Str, "", "keyboard shortcut (e.g. Ctrl-Alt-F)"),
  field("PendingKey", Str, null, "conflicting shortcut awaiting removal of the active assignment"),
  field("Name", Str, null, "name shown in command palette").ver("3.6"),
  field("ToolbarText", Str, null, "if given, shows in toolbar").ver("3.6"),
  field(
    "ToolbarSvgIcon",
    Str,
    null,
    "optional SVG icon for toolbar button; if both ToolbarSvgIcon and ToolbarText are set, the icon is used",
  ).ver("3.7"),
  field("CmdId", Int, null, "command id").ver("3.6").notSaved(),
];

// fractions (0 to 1) of the page's media box
const userCrop: Field[] = [
  field("X", Float, 0, "left edge, as a fraction of the page width"),
  field("Y", Float, 0, "top edge, as a fraction of the page height"),
  field("Dx", Float, 0, "width, as a fraction of the page width"),
  field("Dy", Float, 0, "height, as a fraction of the page height"),
];

const scrollPos: Field[] = [
  field("X", Float, 0, "horizontal scroll offset, in document units"),
  field("Y", Float, 0, "vertical scroll offset, in document units"),
];

// -1 means "not stored" so old favorites without ScrollPos keep jumping to the
// top of the page (GetScrollState / SetScrollState use the same sentinel)
const favoriteScrollPos: Field[] = [
  field("X", Float, -1, "horizontal position on the page, in document units; -1 if not stored"),
  field("Y", Float, -1, "vertical position on the page, in document units; -1 if not stored"),
];

// a Windows FILETIME (100-nanosecond intervals since 1601-01-01), split in two
// because the settings file has no 64-bit integer type
const fileTime: Field[] = [
  field("DwHighDateTime", Int, 0, "high 32 bits of the FILETIME"),
  field("DwLowDateTime", Int, 0, "low 32 bits of the FILETIME"),
];

const printerDefaults: Field[] = [
  field("PrintScale", Str, "shrink", "How pages are scaled to the paper by default.").enum(["shrink", "fit", "none"]),
  field("Collate", Str, "default", "Whether printed copies are collated by default.")
    .enum(["default", "collate", "nocollate"])
    .ver("3.7"),
  field("PrintDpi", Float, 0, "Resolution to assume when printing at original size; 0 uses the file's.")
    .docNote("e.g. 300 for a 300 dpi scan whose file doesn't say.")
    .ver("3.7"),
  field("AutoRotate", Bool, true, "Turn wide pages to fit the paper by default.")
    .docNote(
      "The default of the Print dialog's Rotate wide pages to fit the paper: a page wider than tall is turned 90°.",
    )
    .ver("3.7"),
];

// HighlightOffset / HighlightWidth are in document units (multiplied by the
// current zoom when drawn), not screen pixels, so they must not be DPI-scaled
const forwardSearch: Field[] = [
  field(
    "HighlightOffset",
    Int,
    0,
    "Mark a forward search result with a bar this far from the page's left edge; 0 highlights the text instead.",
  ).docNote("In document units."),
  field("HighlightWidth", Int, 15, "Width of the forward search bar.").docNote(
    "In document units; only used when HighlightOffset is greater than 0.",
  ),
  field("HighlightColor", Color, rgb(0x65, 0x81, 0xff), "Color of the forward search highlight."),
  field(
    "HighlightPermanent",
    Bool,
    false,
    "Keep the forward search highlight until the next click instead of fading it out.",
  ),
];

// WindowMargin / PageSpacing are pixels at 100% display scaling: DisplayModel
// ::SetUiDpi() scales them to the dpi of the window showing the document
const windowMarginFixedPageUI: Field[] = [
  field("Top", Int, 2, "space between the top of the window and the document, in pixels at 100% display scaling"),
  field("Right", Int, 4, "space between the right of the window and the document, in pixels at 100% display scaling"),
  field("Bottom", Int, 2, "space between the bottom of the window and the document, in pixels at 100% display scaling"),
  field("Left", Int, 4, "space between the left of the window and the document, in pixels at 100% display scaling"),
];

const windowMarginComicBookUI: Field[] = [
  field("Top", Int, 0, "space between the top of the window and the document, in pixels at 100% display scaling"),
  field("Right", Int, 0, "space between the right of the window and the document, in pixels at 100% display scaling"),
  field("Bottom", Int, 0, "space between the bottom of the window and the document, in pixels at 100% display scaling"),
  field("Left", Int, 0, "space between the left of the window and the document, in pixels at 100% display scaling"),
];

const pageSpacing: Field[] = [
  field("Dx", Int, 4, "horizontal gap between two pages, in pixels at 100% display scaling"),
  field("Dy", Int, 4, "vertical gap between two pages, in pixels at 100% display scaling"),
];

const pageGrid: Field[] = [
  field("Width", Float, 72, "Distance between major vertical grid lines.")
    .docNote("In PDF points (1/72 inch).")
    .ver("3.7"),
  field("Height", Float, 72, "Distance between major horizontal grid lines.").docNote("In PDF points.").ver("3.7"),
  field("Subdivisions", Int, 4, "Number of minor lines in each major grid cell.").ver("3.7"),
  field("OffsetX", Float, 0, "How far the grid starts from the left edge of the page.")
    .docNote("In PDF points.")
    .ver("3.7"),
  field("OffsetY", Float, 0, "How far the grid starts from the bottom of the page.")
    .docNote("In PDF points.")
    .ver("3.7"),
  field("Slant", Float, 90, "Angle of the vertical grid lines in degrees; 90 is upright.")
    .docNote("Measured from the rightward horizontal; 52 to 60 leans right for calligraphy.")
    .ver("3.7"),
  field("Color", Color, rgb(128, 128, 255), "Color of the page grid.").ver("3.7"),
  field("Style", Str, "dots", "Draw the grid as dots at intersections, dotted lines or solid lines.")
    .enum(["dots", "dotted", "solid"])
    .ver("3.7"),
  field("Units", Str, "in", "Units used in the Configure Page Grid dialog.").enum(["pt", "in", "mm", "cm"]).ver("3.7"),
];

const fixedPageUI: Field[] = [
  field("Grayscale", Bool, false, "Show pages in grayscale.").docNote("CmdToggleGrayscale toggles it.").ver("3.7"),
  compactStruct("WindowMargin", windowMarginFixedPageUI, "Space between the window's edges and the pages.").docNote(
    "Top, right, bottom and left margin, in that order.",
  ),
  compactStruct("PageSpacing", pageSpacing, "Gap between pages.")
    .docNote("Horizontal and vertical: between columns in facing / book view, between rows in continuous view.")
    .structName("Size"),
  compactArray(
    "GradientColors",
    Color,
    null,
    "Background colors that fade from the top of the document to the bottom.",
  ).docNote(
    "Experimental; at most 3 colors, spread evenly. The shifting background is meant to give a sense of reading progress. Suggested values: #2828aa #28aa28 #aa2828.",
  ),
  struct(
    "PageGrid",
    pageGrid,
    "measurement grid overlay (View > Page Grid). Spacing, slant and style are saved; showing the grid is session-only. Drag a grid line while Configure Page Grid is open, or Alt+drag, to resize cells with equal width and height",
  ).ver("3.7"),
];

const comicBookUI: Field[] = [
  compactStruct("WindowMargin", windowMarginComicBookUI, "Space between the window's edges and the pages.").docNote(
    "Top, right, bottom and left margin, in that order.",
  ),
  compactStruct("PageSpacing", pageSpacing, "Gap between pages.")
    .docNote("Horizontal and vertical: between columns in facing / book view, between rows in continuous view.")
    .structName("Size"),
  field("CbxMangaMode", Bool, false, "Read right to left, as manga, unless the document says otherwise.").docNote(
    "A document that states a direction (PDF ViewerPreferences/Direction, or an EPUB with page-progression-direction) is shown the way it asks for.",
  ),
  field("WindowBgCol", Color, "", "Background color around comic book pages; empty uses the theme.").ver("3.7"),
  field("LimitToWindowWidth", Bool, false, "Never zoom a page wider than the window.")
    .docNote(
      "Each page is capped at Fit Width. Useful for comics with double-page spreads much wider than other pages (issue #2197).",
    )
    .ver("3.7"),
  field("LimitToWindowHeight", Bool, false, "Never zoom a page taller than the window.")
    .docNote("Each page is capped at Fit Height.")
    .ver("3.7"),
  field(
    "AutoRotateWidePages",
    Bool,
    false,
    "In single-page layouts, turn a double-page spread so it fills the window like the other pages.",
  )
    .docNote(
      "A page wider than tall is rotated so its long side follows the window's, and Fit Page shows it as large as the other pages. With the document rotated 90 degrees the spread shows upright (issue #6305).",
    )
    .ver("3.7"),
  field("DefaultDisplayMode", Str, "", "Page layout for comic books; empty uses the default layout.")
    .enum(kDefaultDisplayModes)
    .emptyMeans("the global DefaultDisplayMode")
    .ver("3.7"),
  field("DefaultZoom", Str, "", "Zoom for comic books; empty uses Fit Page.")
    .docNote(
      "Valid values: fit page, fit width, fit height, fit content, fit visible, shrink to fit or a percentage like 100%.",
    )
    .ver("3.7"),
  field("DefaultZoomFloat", Float, 0, "value of DefaultZoom for internal usage").notSaved(),
  field("LandscapeAsSpread", Bool, true, "In facing and book view, show a landscape page across both columns.")
    .docNote("For comics that store double-page spreads as one image (issues #1324, #872).")
    .ver("3.7"),
];

const imageUI: Field[] = [
  field("WindowBgCol", Color, "", "Background color around images; empty uses the theme.").ver("3.7"),
  field("DefaultZoom", Str, "shrink to fit", "Zoom used when an image opens.")
    .docNote(
      "Valid values: fit page, fit width, fit height, fit content, fit visible, shrink to fit or a percentage like 100%.",
    )
    .ver("3.7"),
  field("DefaultZoomFloat", Float, 0, "value of DefaultZoom for internal usage").notSaved(),
  field("LimitToWindowWidth", Bool, false, "Never zoom an image wider than the window.")
    .docNote("Each page is capped at Fit Width. Useful for image folders with mixed aspect ratios (issue #2197).")
    .ver("3.7"),
  field("LimitToWindowHeight", Bool, false, "Never zoom an image taller than the window.")
    .docNote("Each page is capped at Fit Height.")
    .ver("3.7"),
  field("LandscapeAsSpread", Bool, true, "In facing and book view, show a landscape image across both columns.")
    .docNote("Issues #1324, #872.")
    .ver("3.7"),
];

const chmUI: Field[] = [
  field("UseFixedPageUI", Bool, false, "Show CHM help files with the page view used for PDFs."),
  field("FontName", Str, null, "Font for CHM text in the page view; empty uses the ebook font.")
    .docNote(
      "e.g. Segoe UI, Georgia, Microsoft YaHei. Empty uses EBookUI.FontName or the engine default. Overrides fonts specified by the document; wrapping quotes are stripped.",
    )
    .ver("3.7"),
];

const markdownUI: Field[] = [
  field("UseFixedPageUI", Bool, false, "Show Markdown as pages instead of in the browser view.").docNote(
    "true renders with MuPDF (cmark-gfm); false uses the WebView2 browser view when available.",
  ),
  field("PreserveLineBreaks", Bool, false, "Keep the source's line breaks in the Markdown browser view.")
    .docNote("false uses standard Markdown paragraph wrapping.")
    .ver("3.7"),
];

const htmlUI: Field[] = [
  field("UseFixedPageUI", Bool, false, "Show HTML files as pages instead of in the browser view.").docNote(
    "true renders with MuPDF; false uses the WebView2 browser view when available.",
  ),
];

const codexBuild: Field[] = [
  field("Model", Str, "gpt-5.5", "Codex model to use, such as gpt-5.5.").docNote("Passed as -m."),
  field("Effort", Str, "", "How much reasoning Codex spends on a reply; empty follows Codex's own configuration."),
  field("Models", Str, "", "More Codex models to offer in the model list, separated by commas.").docNote(
    "In addition to the models Codex reports.",
  ),
  field("Sandbox", Int, 1, "What Codex may change on your computer.").docNote(
    "0 = read-only, 1 = workspace-write, 2 = danger-full-access.",
  ),
  field("SkipSandbox", Bool, false, "Let Codex run without approvals or a sandbox.").docNote(
    "Passes --dangerously-bypass-approvals-and-sandbox.",
  ),
  field("Approval", Str, "never", "Whether Codex may ask before acting outside its sandbox.")
    .enum(["never", "on-request"])
    .docNote("on-request shows each request in the chat to allow once or deny. The exec fallback can't ask."),
  field("WindowsSandbox", Str, "", "How Codex sandboxes commands on Windows.")
    .enum(["elevated", "unelevated", "mxc"])
    .emptyMeans("Codex's config.toml")
    .docNote("Passes -c windows.sandbox to Codex."),
  field("BgColor", Color, "#ffffff", "Background color of the OpenAI Codex chat."),
];

const grokBuild: Field[] = [
  field("Model", Str, "grok-4.5", "Grok model to use, such as grok-4.5.").docNote("Passed as --model."),
  field("Models", Str, "", "More Grok models to offer in the model list, separated by commas.").docNote(
    "In addition to the models Grok reports.",
  ),
  field("Effort", Int, 1, "How much effort Grok spends on a reply.").docNote(
    "0 = Low, 1 = Medium, 2 = High, 3 = XHigh, 4 = Max.",
  ),
  field("AlwaysApprove", Bool, false, "Let Grok Build run tools without asking.").docNote("Passes --always-approve."),
  field("BgColor", Color, "#ffffff", "Background color of the Grok Build chat."),
];

const claudeCode: Field[] = [
  field("Model", Str, "sonnet", "Claude model to use, such as sonnet or opus.").docNote(
    "Passed as --model; a model not in the model list uses opus.",
  ),
  field("Models", Str, "", "More Claude models to offer in the model list, separated by commas.").docNote(
    "Documented Claude Code aliases are always included.",
  ),
  field("Effort", Int, 1, "How much effort Claude spends on a reply.").docNote(
    "0 = Low, 1 = Medium, 2 = High, 3 = Max, 4 = XHigh. Available levels depend on the model.",
  ),
  field("SkipPermissions", Bool, false, "Let Claude Code act without asking for permission.").docNote(
    "Passes --dangerously-skip-permissions.",
  ),
  field("PermissionMode", Str, "", "What Claude Code may do without asking.")
    .enum(["settings", "auto", "bypassPermissions"])
    .emptyMeans("the legacy SkipPermissions setting"),
  field("BgColor", Color, "#ffffff", "Background color of the Claude Code chat."),
];

const antiGravity: Field[] = [
  field("Model", Str, "gemini-3.8-flash-medium", "Antigravity model to use, such as gemini-3.8-flash-medium.").docNote(
    "Passed as --model.",
  ),
  field("Models", Str, "", "More Antigravity models to offer in the model list, separated by commas."),
  field("Effort", Int, 1, "How much effort Antigravity spends on a reply.").docNote(
    "0 = Low, 1 = Medium, 2 = High, 3 = Max.",
  ),
  field("AutoApprove", Bool, false, "Let Antigravity act without asking for permission.").docNote(
    "Passes --dangerously-skip-permissions.",
  ),
  field("BgColor", Color, "#ffffff", "Background color of the Antigravity chat."),
];

const customAI: Field[] = [
  field("Name", Str, "Custom AI", "Name shown for your own chat provider.").docNote(
    "An OpenAI-compatible Chat Completions provider.",
  ),
  field("BaseURL", Str, "", "Address of the provider's API, such as https://api.deepseek.com/v1.").docNote(
    "An OpenAI-compatible API base URL.",
  ),
  field("ApiKeyEnv", Str, "CUSTOM_AI_API_KEY", "Environment variable that holds the API key.").docNote(
    "Takes precedence over ApiKey.",
  ),
  field("ApiKey", Str, "", "API key; prefer ApiKeyEnv, which keeps it out of this file").secret(),
  field("Model", Str, "", "Model to use, as the provider names it."),
  field("Models", Str, "", "More models to offer in the model list, separated by commas."),
  field(
    "IncludeCurrentPage",
    Bool,
    false,
    "Send a PDF's text by default when you add it to a chat with your own provider.",
  ),
  field("BgColor", Color, "#ffffff", "Background color of your own provider's chat."),
];

const aiChat: Field[] = [
  field("VimEditing", Bool, false, "Edit the chat input with Vim keys.").internalWhen("!kHasChatVimEditing").ver("3.7"),
  field("FontName", Str, "", "Font of chat messages; empty uses Segoe UI. Separate fallback fonts with commas."),
  field("FontSize", Int, 0, "Font size of chat messages; 0 uses the default.").docNote("In pixels; the default is 13."),
  field("LineSpacing", Float, 0, "Line spacing of chat text, such as 1.6; 0 uses the default.").docNote(
    "The default is 1.5; values from 1 to 3 are accepted.",
  ),
  field("MessagePadding", Int, -1, "Space inside a message box; -1 uses the default.").docNote(
    "In pixels; the default is 8.",
  ),
  field("Bubbles", Bool, true, "Show your questions and the replies in boxes instead of as plain text between lines."),
];

const readingBar: Field[] = [
  field("Background", Color, rgba(255, 224, 130, 0x66), "Color of the reading bar.")
    .docNote("Used in highlight mode. #aarrggbb sets the opacity (00 = transparent, FF = opaque); #rrggbb is opaque.")
    .ver("3.7"),
  field("Invert", Bool, false, "Dim the page except the reading bar instead of highlighting the bar.").ver("3.7"),
  field("Height", Int, 0, "Height of the reading bar; 0 fits about three lines.")
    .docNote("In pixels at 96 DPI. Dragging the bar's top or bottom edge also changes it.")
    .ver("3.7"),
];

const fullscreen: Field[] = [
  field(
    "ShowToolbar",
    Bool,
    false,
    "legacy bool for fullscreen toolbar; if Fullscreen.Toolbar is empty, " +
      "derived as show/hide (internal; use Fullscreen.Toolbar instead)",
  ).internal(),
  field(
    "Toolbar",
    Str,
    "hide",
    "Toolbar in fullscreen: shown, hidden, or floating over the page when the mouse is near.",
  )
    .docNote(
      "show: pinned; hide: no toolbar; overlay: floats over the page, only shown when the mouse is near it. Empty derives it from Fullscreen.ShowToolbar.",
    )
    .enum(kToolbarModes)
    .emptyMeans("show or hide, from Fullscreen.ShowToolbar")
    .ver("3.7"),
  field("ShowMenubar", Bool, false, "Show the menu bar in fullscreen."),
  field("DisplayMode", Str, "", "Page layout in presentation and fullscreen; empty keeps the usual one.")
    .docNote(
      "Presentation is Ctrl+L, windowed fullscreen Shift+Ctrl+L / F11. Empty: presentation uses single page, windowed fullscreen keeps the existing layout.",
    )
    .enum(kDisplayModes)
    .emptyMeans("single page in presentation, the current layout in windowed fullscreen")
    .ver("3.7"),
];

const externalViewer: Field[] = [
  field(
    "CommandLine",
    Str,
    null,
    "command line with which to call the external viewer, may contain " +
      '%p for page number and "%1" for the file name (add quotation ' +
      "marks around paths containing spaces)",
  ),
  field("Name", Str, null, "name of the external viewer to be shown in the menu (implied by CommandLine if missing)"),
  field(
    "Filter",
    Str,
    null,
    "optional filter for which file types the menu item is to be shown; separate multiple entries using ';' and don't include any spaces (e.g. *.pdf;*.xps for all PDF and XPS documents)",
  ),
  field("Key", Str, null, "optional: keyboard shortcut e.g. Alt + 7").ver("3.6"),
  field("ToolbarText", Str, null, "if given, shows in toolbar").ver("3.7"),
  field(
    "ToolbarSvgIcon",
    Str,
    null,
    "optional SVG icon for toolbar button; if both ToolbarSvgIcon and ToolbarText are set, the icon is used",
  ).ver("3.7"),
];

const textSnippet: Field[] = [
  field("Name", Str, null, "name shown in the context menu and the command palette"),
  field("Text", Str, null, "text of the free text annotation it inserts; \\n starts a new line"),
  field("Key", Str, null, "keyboard shortcut"),
];

const selectionHandler: Field[] = [
  field(
    "URL",
    Str,
    null,
    "url to invoke for the selection. ${selection} is the selected text, ${userlang} the UI language (e.g. 'de'), ${selectionPosition} the selection's screen rect as x,y,dx,dy",
  ),
  field("Name", Str, null, "name shown in context menu"),
  field("Key", Str, null, "keyboard shortcut").ver("3.6"),
  field(
    "Exe",
    Str,
    null,
    "command line of a program to run instead of opening a URL. Use ${selectionfile} to pass " +
      "the selection as a temporary utf-8 file, which has no length limit, and ${selectionPosition} " +
      "for the selection's screen rect (x,y,dx,dy). If set, URL is ignored",
  ).ver("3.7"),
  field(
    "Method",
    Str,
    "GET",
    "how to send the selection. GET (default) puts it in the URL, which limits how much text " +
      "fits. POST sends it in the request body with no length limit and shows the response. " +
      "POST-VIA-BROWSER submits a form from your browser instead, so the service sees your " +
      "normal browser session (cookies, logins)",
  ).ver("3.7"),
  field(
    "Body",
    Str,
    null,
    "request body for POST / POST-VIA-BROWSER; the same ${selection}, ${selectionjson}, " +
      "${userlang} and ${selectionPosition} substitutions apply. If unset, the body is the raw selection",
  ).ver("3.7"),
  field(
    "ContentType",
    Str,
    null,
    "value of the Content-Type header for POST. Defaults to 'text/plain; charset=utf-8', which " +
      "matches the default raw-selection body. Use 'application/json' or " +
      "'application/x-www-form-urlencoded' when Body is in that format. Ignored by " +
      "POST-VIA-BROWSER, which always submits a form",
  ).ver("3.7"),
  field(
    "Headers",
    Str,
    null,
    "extra HTTP headers for POST, one per line as 'Name: value' (use \\n to separate them in " +
      "this file). Needed for services that authenticate with an api key, e.g. " +
      "'Authorization: Bearer sk-...'. Ignored by POST-VIA-BROWSER. Note that anything you put " +
      "here is stored in plain text in this settings file",
  ).ver("3.7"),
  field(
    "SelectToolbarNameOrSvg",
    Str,
    null,
    "if set, the handler also gets a button on the floating selection toolbar. " +
      "The value is the button's text, or, if it starts with '<svg', an icon to draw instead. " +
      "SVG buttons use Name as their tooltip and ToolbarSize as their icon size",
  ).ver("3.7"),
  field("ToolbarText", Str, null, "if set, the handler also gets a button on the main toolbar with this label").ver(
    "3.7",
  ),
  field(
    "ToolbarSvgIcon",
    Str,
    null,
    "optional SVG icon for that main-toolbar button; if both ToolbarSvgIcon and ToolbarText are set, the icon is used",
  ).ver("3.7"),
];

const annotations: Field[] = [
  field("HighlightColor", Color, rgb(0xff, 0xff, 0x0), "Color of new highlights.").docNote(
    "#aarrggbb sets the default opacity (00 = transparent, FF = opaque); #rrggbb is opaque.",
  ),
  field("UnderlineColor", Color, rgb(0x8b, 0xf0, 0x5d), "Color of new underlines.").docNote(
    "#aarrggbb sets the opacity, as for HighlightColor.",
  ),
  field("SquigglyColor", Color, rgb(0xf1, 0x99, 0xd2), "Color of new squiggly underlines.")
    .docNote("#aarrggbb sets the opacity, as for HighlightColor.")
    .ver("3.5"),
  field("StrikeOutColor", Color, rgb(0xe2, 0x47, 0x45), "Color of new strike-outs.")
    .docNote("#aarrggbb sets the opacity, as for HighlightColor.")
    .ver("3.5"),
  field("FreeTextColor", Color, "", "Text color of new free text annotations.").ver("3.5"),
  field("FreeTextBackgroundColor", Color, "", "Background color of new free text annotations.").ver("3.6"),
  field("FreeTextOpacity", Int, 100, "Opacity of new free text annotations, in percent.")
    .docNote("0 is fully transparent (invisible), 50 half transparent, 100 fully opaque.")
    .ver("3.6"),
  // sizes are in PDF user space units (points), not screen pixels: they're
  // part of the document, so they must not be DPI-scaled
  field("FreeTextSize", Int, 12, "Font size of new free text annotations.").docNote("In points.").ver("3.5"),
  field("FreeTextBorderWidth", Int, 1, "Border width of new free text annotations.").docNote("In points.").ver("3.5"),
  field("FreeTextAlignment", Str, "left", "Text alignment in new free text annotations.")
    .docNote(
      "Same as Text Alignment in the compact property row. Right-to-left scripts (Arabic, Hebrew, Persian) want right.",
    )
    .enum(["left", "center", "right"])
    .ver("3.7"),
  field(
    "PresetColors",
    Str,
    "#ffff00 #8bf05d #99defa #f199d2 #e24745 #ff0000 #0000ff #000000",
    "Colors offered by the drop-downs of the annotation toolbar's buttons.",
  )
    .docNote(
      "Separated by spaces. Picking one sets the color of new annotations of that type. The color a button currently uses is added when it is missing.",
    )
    .ver("3.7"),
  field("TextIconColor", Color, "", "Color of new sticky notes."),
  field("LineColor", Color, "", "Color of new lines; empty uses red.")
    .docNote("Empty uses the PDF engine's default (red).")
    .ver("3.7"),
  field("PolyLineColor", Color, "", "Color of new polylines; empty uses red.")
    .docNote("Empty uses the PDF engine's default (red).")
    .ver("3.7"),
  field("SquareColor", Color, "", "Color of new rectangles; empty uses red.")
    .docNote("Empty uses the PDF engine's default (red).")
    .ver("3.7"),
  field("CircleColor", Color, "", "Color of new ellipses; empty uses red.")
    .docNote("Empty uses the PDF engine's default (red).")
    .ver("3.7"),
  field("PolygonColor", Color, "", "Color of new polygons; empty uses red.")
    .docNote("Empty uses the PDF engine's default (red).")
    .ver("3.7"),
  field("InkColor", Color, rgba(0xff, 0xff, 0x0, 0x66), "Color of new ink drawings.")
    .docNote(
      "As #aarrggbb: the alpha is how translucent the stroke is (00 = transparent, FF = opaque), so the color is exactly what ends up on the page.",
    )
    .ver("3.7"),
  field(
    "InkColors",
    Str,
    "#66ffff00 #668bf05d #6699defa #66f199d2 #66e24745",
    "Colors offered by the ink button's drop-down.",
  )
    .docNote(
      "Separated by spaces. Use #aarrggbb values: the alpha is the stroke's opacity. The color ink currently draws in is added when it is missing.",
    )
    .ver("3.7"),
  field("InkBorderWidth", Int, 16, "Stroke width of new ink drawings.").docNote("In points.").ver("3.7"),
  field("StampColor", Color, "", "Color of new stamps; empty uses red.")
    .docNote("Empty uses the PDF engine's default (red).")
    .ver("3.7"),
  field("CaretColor", Color, "", "Color of new caret marks; empty uses red.")
    .docNote("Empty uses the PDF engine's default (red).")
    .ver("3.7"),
  field("FileAttachmentColor", Color, "", "Color of new file attachments; empty uses red.")
    .docNote("Empty uses the PDF engine's default (red).")
    .ver("3.7"),
  field("TextIconType", Str, "", "Icon of new sticky notes.")
    .docNote("If not set, note is used.")
    .enum(["comment", "help", "insert", "key", "new paragraph", "note", "paragraph"])
    .emptyMeans("note"),
  field("DefaultAuthor", Str, "", "Author recorded on new annotations; empty uses your Windows user name.")
    .docNote("Set it to (none) to leave the author out entirely.")
    .ver("3.4"),
  field(
    "SignatureImage",
    Str,
    null,
    "Image that Sign With Image places on the page, such as a transparent PNG of your signature.",
  )
    .docNote("If not set, or the file is missing, Sign With Image asks for an image.")
    .ver("3.7"),
  field("PopupFontSize", Int, 0, "Font size of the card that shows an annotation's text; 0 uses the UI font size.")
    .docNote("In pixels, not scaled by the display scaling; 0 uses UIFontSize.")
    .ver("3.7"),
];

const favorite: Field[] = [
  field("Name", Str, null, "name of this favorite as shown in the menu"),
  field(
    "PageNo",
    Str,
    "1",
    "number of the bookmarked page, or `bm:<bookmark>` for documents with chapters (see PagePosition.cpp)",
  ),
  field(
    "PageLabel",
    Str,
    null,
    "label for this page (only present if logical and physical page numbers are not the same)",
  ),
  compactStruct(
    "ScrollPos",
    favoriteScrollPos,
    "position on the page when the favorite was added (document units; -1 if not stored)",
  )
    .structName("PointF")
    .ver("3.7"),
  // search-start mark ("/") from Find; session-only. Field is in metadata so
  // SerializeStruct can skip array elements with IsTemporary=true; the field
  // itself is never written (SettingsUtil) (issue #5862)
  field("IsTemporary", Bool, false, "session-only favorite; omitted when serializing array elements")
    .internal()
    .ver("3.7"),
];

// per-document version of the EBookUI section. Every field means "unset" when
// it's empty / 0, in which case the global EBookUI value is used, so a document
// can override just the font and keep the rest.
const fileEBookUI: Field[] = [
  field(
    "FontName",
    Str,
    "",
    "font family for this document (e.g. Segoe UI, Microsoft YaHei); " + "empty uses EBookUI.FontName",
  ).ver("3.7"),
  field("FontSize", Float, 0, "font size in points for this document; 0 uses EBookUI.FontSize").ver("3.7"),
  compactArray(
    "Margin",
    Float,
    null,
    "white space around the text for this document, in points; one, two or four " +
      "values like EBookUI.Margin. empty uses EBookUI.Margin",
  ).ver("3.7"),
  field("LineSpacing", Float, 0, "line-height multiplier for this document (e.g. 1.5); 0 uses EBookUI.LineSpacing").ver(
    "3.7",
  ),
  field(
    "LayoutDx",
    Float,
    0,
    "width of the page this document is laid out into, in points; 0 uses EBookUI.LayoutDx",
  ).ver("3.7"),
  field(
    "LayoutDy",
    Float,
    0,
    "height of the page this document is laid out into, in points; 0 uses EBookUI.LayoutDy",
  ).ver("3.7"),
  field(
    "IgnoreDocumentCSS",
    Str,
    "",
    "whether the CSS in this document is ignored: true or false; " + "empty uses EBookUI.IgnoreDocumentCSS",
  ).ver("3.7"),
  field("CustomCSS", Str, "", "additional CSS applied to this document; empty uses EBookUI.CustomCSS").ver("3.7"),
];

const fileState: Field[] = [
  field("FilePath", Str, null, "path of the document"),
  array("Favorites", favorite, "pages of this document bookmarked in the Favorites menu"),
  field(
    "IsPinned",
    Bool,
    false,
    'if true, the document is "pinned" to the Frequently Read list, so that ' +
      "recently opened documents don't displace it",
  ),
  field(
    "IsMissing",
    Bool,
    false,
    "if true, the document can no longer be found. State worth keeping is still " +
      "remembered, so the entry is hidden rather than removed",
  ).doc("if true, the file is considered missing and won't be shown in any list"),
  field(
    "OpenCount",
    Int,
    0,
    "how often the document was opened, halved every week so that the Frequently Read " +
      "list reflects what's relevant now instead of what used to be opened a lot",
  ).doc("number of times this document has been opened recently"),
  field(
    "DecryptionKey",
    Str,
    null,
    "hex encoded MD5 fingerprint of the file content (32 chars) followed by the " +
      "crypt key (64 chars); only applies to PDF documents",
  ).doc("data required to open a password protected document without having to " + "ask for the password again"),
  field(
    "ProtectedPassword",
    Str,
    null,
    "PDF password protected for the current Windows user with DPAPI; only applies to SolokPDF PDFium documents",
  ).doc("data required to reopen a password protected PDF in PDFium"),
  structPtr(
    "EBookUI",
    "FileEBookUI",
    fileEBookUI,
    "reflowable (ebook) settings for just this document. The block is absent " +
      "until you add it; a field left empty or 0 uses the global EBookUI value. " +
      "The global section's WindowBgCol and DefaultDisplayMode are already " +
      "per-document as BgCol and DisplayMode below",
  ).ver("3.7"),
  field(
    "UseDefaultState",
    Bool,
    false,
    "if true, this document opens with the global defaults instead of the values below",
  ),
  field(
    "DisplayMode",
    Str,
    "automatic",
    "how pages are laid out for this document. The string is the persisted form of " +
      "DisplayModel::displayMode, so it's parsed after deserialization and written back " +
      "before serialization",
  )
    .enum(kDisplayModes)
    .doc("layout of pages"),
  compactStruct("ScrollPos", scrollPos, "how far this document has been scrolled (in x and y direction)").structName(
    "PointF",
  ),
  field(
    "PageNo",
    Str,
    "1",
    "number of the last read page, or `bm:<bookmark>` for documents with chapters (folds in ReparseIdx; see PagePosition.cpp)",
  ),
  field(
    "PageCount",
    Int,
    0,
    "number of pages in the document when it was last open; 0 if unknown. Used to show reading progress on the home page",
  ).ver("3.7"),
  field(
    "Zoom",
    Str,
    "fit page",
    "zoom (in %) or one of those values: fit page, fit width, fit height, fit content, fit visible",
  ),
  field("VimMarks", Str, null, "Vim letter marks as page and zoom-independent scroll coordinates").ver("3.7"),
  field("Rotation", Int, 0, "how far pages have been rotated as a multiple of 90 degrees"),
  field(
    "WindowState",
    Int,
    0,
    "state of the window. 1 is normal, 2 is maximized, " + "3 is fullscreen, 4 is minimized",
  ),
  compactStruct("WindowPos", windowPos, "default position (can be on any monitor)").structName("Rect"),
  field("ShowToc", Bool, true, "if true, show the table of contents (Outline) sidebar when the document has one"),
  field(
    "SidebarView",
    Str,
    null,
    "what the sidebar shows: bookmarks (the outline, the default), thumbnails, favorites, signatures, layers or annotations",
  )
    .enum(["bookmarks", "thumbnails", "favorites", "signatures", "layers", "annotations"])
    .emptyMeans("bookmarks")
    .ver("3.7"),
  field("SidebarDx", Int, 0, "width of the outline / favorites sidebar in screen pixels, as last resized"),
  field("DisplayR2L", Bool, false, "if true, the document is displayed right-to-left in facing and book view modes"),
  field(
    "UniformPageWidth",
    Bool,
    false,
    "if true, percentage zoom scales every page to the width page 1 has at that zoom level",
  ).ver("3.7"),
  field("TrimEmptyMargins", Bool, false, "if true, empty margins around page content are trimmed from display").ver(
    "3.7",
  ),
  compactStruct(
    "UserCrop",
    userCrop,
    "part of every page that is shown, set with CmdTrimPagesToSelection; all zeros shows whole pages",
  )
    .structName("RectF")
    .ver("3.7"),
  field(
    "FreePan",
    Bool,
    false,
    "if true, the view can be panned past the page edges, so any part of a page can be brought to the center of the window",
  ).ver("3.7"),
  field(
    "FacingStepOne",
    Bool,
    false,
    "if true, facing and book view move one page at a time: pages 1-2, then 2-3, then 3-4",
  ).ver("3.7"),
  field("Mirror", Bool, false, "if true, pages are shown (and printed) mirrored left to right").ver("3.7"),
  field(
    "ReadingAutoScrollSpeed",
    Float,
    0,
    "Automatically Scroll speed for this document, in pixels per second; 0 uses the global ReadingAutoScrollSpeed",
  ).ver("3.7"),
  field(
    "ReadColumns",
    Bool,
    false,
    "if true, scrolling reads a two-column page down its left column, then its right one (View / Read Columns)",
  ).ver("3.7"),
  field(
    "Brightness",
    Int,
    0,
    "brightness of rendered pages, -100 to 100; 0 leaves them unchanged. Set with CmdAdjustBrightness",
  ).ver("3.7"),
  field(
    "Contrast",
    Int,
    0,
    "contrast of rendered pages, -100 to 100; 0 leaves them unchanged. Set with CmdAdjustContrast",
  ).ver("3.7"),
  field("BgCol", Color, "", "if given, overrides the background color for this document").ver("3.7"),
  field("TabCol", Color, "", "if given, overrides the tab color for this document").ver("3.7"),
  field(
    "LayerStates",
    Str,
    null,
    "visibility of the PDF's layers (optional content groups), if changed: 1 (shown) or 0 (hidden) for each layer, in document order",
  ).ver("3.7"),
  field("MeasurementScale", Float, 0, "calibrated measurement units per document coordinate; 0 uses points"),
  field("MeasurementUnit", Str, null, "unit name for calibrated measurements"),
  compactArray(
    "TocState",
    Int,
    null,
    "tocState is an array of ids for ToC items that have been toggled by " +
      "the user (i.e. aren't in their default expansion state). - " +
      "Note: We intentionally track toggle state as opposed to expansion state " +
      "so that only a diff has to be saved instead of all states for the whole " +
      "tree (which can be quite large) (internal)",
  ).doc("data required to determine which parts of the table of contents have been expanded"),
  field(
    "Thumbnail",
    { name: "", ctype: "Pixmap *" },
    "NULL",
    "thumbnails are saved as PNG files in sumatrapdfcache directory",
  ).notSaved(),
  field("ThumbnailColorData", { name: "", ctype: "void *" }, "NULL", "cached thumbnail color data").notSaved(),
  field("ThumbnailPending", Bool, false, "a thumbnail render is queued or running").notSaved(),
  field("Index", Int, 0, "temporary value needed for FileHistory::cmpOpenCount").notSaved(),
  field("Himl", { name: "", ctype: "HIMAGELIST" }, "NULL", "image list holding the file's shell icon").notSaved(),
  field("IconIdx", Int, -1, "index of the file's shell icon in Himl, -1 if not loaded yet").notSaved(),
];

// Keep the frequently repeated FileState instances compact: pointers and
// strings first, followed by scalar values and finally the bools.
const fileStateLayout = [
  "Favorites",
  "EBookUI",
  "TocState",
  "Thumbnail",
  "ThumbnailColorData",
  "Himl",
  "FilePath",
  "DecryptionKey",
  "ProtectedPassword",
  "SidebarView",
  "DisplayMode",
  "Zoom",
  "VimMarks",
  "BgCol",
  "TabCol",
  "LayerStates",
  "MeasurementUnit",
  "MeasurementScale",
  "OpenCount",
  "PageNo",
  "PageCount",
  "Rotation",
  "Brightness",
  "Contrast",
  "WindowState",
  "SidebarDx",
  "Index",
  "IconIdx",
  "ScrollPos",
  "WindowPos",
  "IsPinned",
  "IsMissing",
  "UseDefaultState",
  "ShowToc",
  "DisplayR2L",
  "UniformPageWidth",
  "TrimEmptyMargins",
  "UserCrop",
  "FreePan",
  "FacingStepOne",
  "Mirror",
  "ReadingAutoScrollSpeed",
  "ReadColumns",
  "ThumbnailPending",
];
fileState.sort((a, b) => fileStateLayout.indexOf(a.Name) - fileStateLayout.indexOf(b.Name));

const tabState: Field[] = [
  field("FilePath", Str, null, "path of the document"),
  field("Pinned", Bool, false, "whether the tab is protected from bulk close commands"),
  field("DisplayMode", Str, "automatic", "layout of pages in this tab").enum(kDisplayModes),
  field(
    "PageNo",
    Str,
    "1",
    "number of the last read page, or `bm:<bookmark>` for documents with chapters (see PagePosition.cpp)",
  ),
  field(
    "Zoom",
    Str,
    "fit page",
    "zoom (in %) or one of those values: fit page, fit width, fit height, fit content, fit visible",
  ),
  field("Rotation", Int, 0, "how far pages have been rotated as a multiple of 90 degrees"),
  compactStruct("ScrollPos", scrollPos, "how far this document has been scrolled (in x and y direction)").structName(
    "PointF",
  ),
  field("ShowToc", Bool, true, "if true, the table of contents was shown when the document was closed"),
  field(
    "SidebarView",
    Str,
    null,
    "what the sidebar showed: bookmarks (the outline), thumbnails, favorites, signatures, layers or annotations",
  )
    .enum(["bookmarks", "thumbnails", "favorites", "signatures", "layers", "annotations"])
    .emptyMeans("bookmarks")
    .ver("3.7"),
  compactArray("TocState", Int, null, "which table of contents items were expanded (see FileStates -> TocState)"),
];

const sessionData: Field[] = [
  array(
    "TabStates",
    tabState,
    "a subset of FileState required for restoring the state of a single tab " +
      "(required for handling documents being opened twice)",
  ).doc("data required for restoring the view state of a single tab"),
  field("TabIndex", Int, 1, "index of the currently selected tab (1-based)"),
  field("WindowState", Int, 0, "state of the window. 1 is normal, 2 is maximized, 3 is fullscreen, 4 is minimized"),
  compactStruct("WindowPos", windowPos, "position of the window (can be on any monitor)").structName("Rect"),
  field("SidebarDx", Int, 0, "width of the favorites / outline sidebar in screen pixels (0 if it wasn't shown)"),
  field(
    "VirtualDesktopId",
    Str,
    null,
    "GUID of the virtual desktop the window was on; the window is restored there (Windows 10+)",
  ),
];

const settingsHelp = comment("");
const globalPrefs: Field[] = [
  settingsHelp,
  emptyLine(),

  field(
    "DefaultDisplayMode",
    Str,
    "automatic",
    "how pages are laid out by default. The string is the persisted form of " +
      "DefaultDisplayModeEnum, so it's parsed after deserialization and written back " +
      "before serialization",
  )
    .docNote(
      "page aspect: the first opening of a PDF, XPS, DjVu or PostScript file looks at page 1: taller than wide opens continuous with fit width, wider than tall opens single page with fit page. A document's remembered view still wins.",
    )
    .enum(kDefaultDisplayModes)
    .doc("How pages are laid out when a document opens."),
  field("DefaultZoom", Str, "fit page", "Zoom used when a document opens.").docNote(
    "Valid values: fit page, fit width, fit height, fit content, fit visible or a percentage like 100%.",
  ),
  field("DisableJavaScript", Bool, false, "Don't run JavaScript in PDF documents, such as form calculations.")
    .docNote("Turning it on also stops the scripts of open documents.")
    .ver("3.7")
    .reopen(),
  field("AllowExternalImages", Bool, false, "Let a PDF show images stored in separate files next to it.")
    .docNote(
      "The image is an external image stream referenced by file name. Off by default for security, as in Acrobat.",
    )
    .ver("3.7")
    .reopen(),
  field(
    "EnableTeXEnhancements",
    Bool,
    false,
    "Turn on inverse search, so a double-click in the document opens the source line in your LaTeX editor.",
  ).docNote("Uses SyncTeX and shows InverseSearchCmdLine in Settings."),
  field(
    "EscToExit",
    Bool,
    false,
    "Close the window with Esc. In presentation or fullscreen, Esc first leaves that mode.",
  ),
  field("VimKeys", Bool, false, "Use Vim-style keyboard shortcuts in documents.").ver("3.7"),
  field("FullPathInTitle", Bool, false, "Show the document's full path in the title bar.").ver("3.0"),
  field(
    "InverseSearchCmdLine",
    Str,
    null,
    "Command that opens your LaTeX editor at the line you double-click in the document.",
  ).docNote("%f is replaced by the source file's path and %l by the line number."),
  field(
    "LazyLoading",
    Bool,
    false,
    "When restoring a session, load each document only when its tab is first shown.",
  ).ver("3.6"),
  field(
    "NoCaj2pdfConverterDownload",
    Bool,
    false,
    "Don't offer to download the converter that opens CAJ files.",
  ).docNote("CAJ files then open only if caj2pdf is already downloaded."),
  field(
    "HomePageSortByFrequentlyRead",
    Bool,
    false,
    "List documents on Home by how often you open them, not by most recent.",
  ),
  field("HomePageViewMode", Str, "thumbnails", "Show your history on Home as thumbnails or as a list.")
    .enum(["thumbnails", "list"])
    .ver("3.7"),
  field("ThumbnailsType", Str, "legacy", "Whether Home thumbnails show the top of the first page or the whole page.")
    .docNote(
      "legacy: the top of the page, cropped to a 212x150 frame; full: the whole page, scaled into a 150x212 frame. Changing it re-creates the thumbnails of existing files in a background process.",
    )
    .enum(["legacy", "full"])
    .ver("3.7"),
  field("FilePicker", Str, "", "Dialog used to open files: the Windows one or the built-in one.")
    .docNote("Empty or os: the standard Windows file picker; sumatrapdf: Navigate Files in Folder.")
    .enum(["os", "sumatrapdf"])
    .emptyMeans("os")
    .ver("3.7"),
  field("PrinterUI", Str, "", "Which dialog Print (Ctrl+P) opens.")
    .docNote(
      "Empty or auto: the Windows 11 dialog with print preview where available, the classic one elsewhere; modern: the Windows 11 dialog, falling back to the classic one when Windows can't show it; classic: the classic dialog, whose Preferences button opens the printer driver's own settings.",
    )
    .enum(["auto", "modern", "classic"])
    .emptyMeans("auto")
    .internalWhen("kUseSystemPrintDialog")
    .ver("3.7"),
  field("ReloadModifiedDocuments", Bool, true, "Reload a document when its file changes.")
    .docNote("Doesn't work yet for documents shown in the ebook view.")
    .ver("2.5"),
  field(
    "ShowSignatureStatus",
    Bool,
    true,
    "When a PDF is digitally signed, show whether its signatures are valid.",
  ).ver("3.7"),
  compactArray(
    "OfdTrustedCertificates",
    Str,
    null,
    "certificate files (DER or PEM) trusted as roots for OFD signatures",
  )
    .docNote(
      "Paths of DER or PEM files, trusted as roots in addition to the Windows trusted root store. Quote paths containing spaces.",
    )
    .ver("3.7")
    .reopen()
    .doc("Extra certificates to trust when checking OFD signatures."),
  field(
    "TemporaryFileShowNotification",
    Bool,
    true,
    "When a file opens from a temporary folder, such as an email attachment, offer to copy it somewhere permanent.",
  )
    .docNote("Closing that notification sets this to false.")
    .ver("3.7"),
  field("TemporaryFileDestDir", Str, null, "Folder that files from temporary folders are copied to.")
    .docNote("When empty or not a folder, Copy Temporary File to Permanent Folder asks for one and remembers it here.")
    .ver("3.7"),
  field("DownloadDirectory", Str, null, "Folder where Open from URL saves downloaded files.")
    .docNote("When empty, the dialog offers the Downloads folder and remembers the folder used here.")
    .ver("3.7"),
  field(
    "TemporaryFileAutoMove",
    Bool,
    true,
    "Copy a file from a temporary folder to the permanent folder when it opens, and work on the copy.",
  )
    .docNote("Only when TemporaryFileDestDir is set.")
    .ver("3.7"),
  field("RememberOpenedFiles", Bool, true, "Keep a history of opened documents and how you viewed them.").docNote(
    "The history is FileStates; closing a document keeps it there. Also needed to save the session (SessionData).",
  ),
  field(
    "RememberStatePerDocument",
    Bool,
    true,
    "Remember the zoom, layout and position of each document separately.",
  ).docNote("Stored in FileStates: everything after UseDefaultState."),
  field("RestoreSession", Bool, true, "Reopen the documents that were open when you last closed the app.").docNote(
    "The session is stored as SessionData.",
  ),
  field(
    "KeepMissingSessionTabs",
    Bool,
    true,
    "Keep the tab of a restored document whose file is gone, marked as missing.",
  ).ver("3.7"),
  field("ReuseInstance", Bool, true, "Open documents in the running app instead of starting another one."),
  field("ShowMenubar", Bool, true, "Show the menu bar.").docNote("F9 toggles it; the choice is remembered.").ver("2.5"),
  field("ShowMenubarWithTabs", Bool, false, "Show the menu bar when tabs are on.")
    .docNote("Applies when UseTabs is true.")
    .ver("3.7"),
  field("ShowPageNumberInTabs", Bool, false, "Show the current page, as n/N, after the file name on tabs.").ver("3.7"),
  field("ShowHomePageReadingProgress", Bool, true, "Show how far you've read on Home thumbnails and list rows.").ver(
    "3.7",
  ),
  field(
    "ShowChaptersInEbooks",
    Bool,
    false,
    "In books with chapters, show your place as a chapter and a page instead of one page number.",
  )
    .docNote(
      "Applies to EPUB and MOBI in the toolbar, Go to Page and the page-info tip. The saved position stays a chapter bookmark either way, and next / previous page still cross chapters.",
    )
    .ver("3.7"),
  field("ShowTips", Bool, true, "Show tips on Home.").ver("3.7"),
  field(
    "CustomColors",
    Str,
    null,
    "up to 13 custom colors for the background color picker, separated by space (e.g. '#ff0000 #00ff00 #0000ff')",
  )
    .internal()
    .ver("3.7"),
  field(
    "ShowToolbar",
    Bool,
    true,
    "legacy bool for toolbar; if Toolbar is empty, derived as show/hide " + "(internal; use Toolbar instead)",
  ).internal(),
  field("Toolbar", Str, "show", "Show the toolbar, hide it, or let it float over the page when the mouse is near.")
    .docNote(
      "show: pinned; hide: no toolbar; overlay: floats over the page, centered at its natural width, shown when the mouse is near it. Empty derives it from ShowToolbar.",
    )
    .enum(kToolbarModes)
    .emptyMeans("show or hide, from ShowToolbar")
    .ver("3.7"),
  field("ToolbarPosition", Str, "top", "Put the toolbar at the top or bottom of the window.")
    .enum(["top", "bottom"])
    .ver("3.7"),
  field("PageInfoLocation", Str, "notification", "Where Toggle Page Info (i) shows details about the page and file.")
    .docNote(
      "notification (or legacy): a tip over the document; bottom: a bar below the document with more details; bottom-overlay: that bar drawn over the bottom of the document.",
    )
    .enum(["notification", "legacy", "bottom", "bottom-overlay"])
    .ver("3.7"),
  field(
    "SearchUIFloating",
    Bool,
    false,
    "Search in a movable window with a list of results instead of the find bar.",
  ).ver("3.7"),
  field(
    "ShowFavorites",
    Bool,
    false,
    "from settings with stacked sidebar panels: if true, documents of the next session whose sidebar " +
      "is hidden show SidebarBottomView; cleared when loaded",
  ).internal(),
  field(
    "SidebarBottomView",
    Str,
    null,
    "from settings with stacked sidebar panels: the view ShowFavorites shows: favorites (the default), " +
      "bookmarks (the outline) or thumbnails",
  )
    .enum(["favorites", "bookmarks", "thumbnails"])
    .emptyMeans("favorites")
    .ver("3.7")
    .internal(),
  field(
    "ShowSidebarMiddle",
    Bool,
    false,
    "from settings with stacked sidebar panels; ignored, the sidebar shows one view",
  )
    .ver("3.7")
    .internal(),
  field("SortFavoritesByName", Bool, false, "Sort each file's favorites by name instead of by page.").ver("3.7"),
  field(
    "FavoritesManualOrder",
    Bool,
    false,
    "Keep each file's favorites in the order you arrange them in Edit Favorites.",
  )
    .docNote("Set by moving a favorite there, cleared by Sort By Name. New favorites go to the end.")
    .ver("3.7"),
  field("ShowToc", Bool, true, "Show the Outline sidebar when a document has one."),
  field(
    "AlwaysShowSidebar",
    Bool,
    false,
    "Open every document that has an outline with the Outline sidebar, even if you hid it.",
  ).ver("3.7"),
  field("ShowThumbnailsIfNoToc", Bool, false, "Show page thumbnails in the sidebar for documents without an outline.")
    .docNote("Only for documents with more than one page.")
    .ver("3.7"),
  field("SidebarOnRight", Bool, false, "Put the sidebar on the right side of the window.")
    .docNote("Right-to-left UI languages already put it on the right.")
    .ver("3.7"),
  field(
    "SidebarAutoHide",
    Bool,
    false,
    "Let the sidebar slide over the document when the mouse reaches the window's edge, instead of taking space.",
  ).ver("3.7"),
  field("SidebarWindowSize", Str, "", "Whether showing the sidebar keeps the window's size or makes the window wider.")
    .docNote(
      "Empty or keep: the window keeps its size and position and the document area shrinks; grow: the window grows by the sidebar's width where the document can't spare it, and shrinks back on hide.",
    )
    .enum(["keep", "grow"])
    .emptyMeans("keep")
    .ver("3.7"),
  field("ShowLinks", Bool, false, "Draw a blue border around links.").ver("3.6"),
  field("HighlightFormFields", Bool, true, "Highlight empty form fields in pale blue so they are easy to find.").ver(
    "3.7",
  ),
  field(
    "ClickEdgeToTurnPage",
    Bool,
    false,
    "Click the left or right fifth of the page to go to the previous or next page.",
  )
    .docNote(
      "A drag doesn't count. Reversed in manga / right-to-left mode. Links, annotations and presentation-mode clicks are unchanged.",
    )
    .ver("3.7"),
  field(
    "FullScreenClickTurnsPage",
    Bool,
    true,
    "In full screen and presentation, a click turns the page. Turn off to select text and follow links instead.",
  )
    .docNote(
      "Off: presentation's left and right clicks no longer turn pages, a right click opens the context menu, and ClickEdgeToTurnPage doesn't apply in full screen or presentation. Keys and the wheel still turn pages.",
    )
    .ver("3.7"),
  field("DisableLinks", Bool, false, "Ignore links in documents, so clicking selects text instead of following them.")
    .docNote("Useful for drawings with many links.")
    .ver("3.7"),
  field(
    "DisableLeftDragPan",
    Bool,
    false,
    "Dragging with the left button over empty space selects text instead of moving the page.",
  )
    .docNote("Shift + left drag, right drag and the scrollbars still pan.")
    .ver("3.7"),
  field(
    "ExplorerQuickLook",
    Bool,
    false,
    "Press Space in File Explorer to preview the selected file, like Quick Look on macOS.",
  )
    .docNote(
      "Also works on the desktop. Esc or Space closes the preview; Left / Right open the previous / next file in the folder. Starts a small background helper at logon so it works even when SumatraPDF is not open.",
    )
    .ver("3.7"),
  field(
    "RememberViewOffsetOnPageTurn",
    Bool,
    false,
    "Keep your position on the page when turning pages instead of jumping to the top.",
  )
    .docNote("Useful when zoomed in on pages of the same size.")
    .ver("3.7"),
  field("MouseWheelTurnsPage", Bool, false, "One mouse wheel notch turns a page instead of scrolling.")
    .docNote(
      "Combine with RememberViewOffsetOnPageTurn to read zoomed-in pages without the keyboard. Alt + wheel still scrolls, Shift + wheel scrolls horizontally and Ctrl + wheel zooms.",
    )
    .ver("3.7"),
  field("InvertMouseWheel", Bool, false, "Reverse the mouse wheel's direction, as natural scrolling does.")
    .docNote("Ctrl + wheel zoom is unchanged.")
    .ver("3.7"),
  field(
    "ScrollEdgeTurnsPage",
    Bool,
    true,
    "Scrolling past the top or bottom of a page goes to the previous or next page.",
  )
    .docNote(
      "Applies to single page, facing and book view. When false, scrolling stops at the edge and only the keyboard, toolbar or scrollbar change the page. A page that fits the window turns with the wheel either way.",
    )
    .ver("3.7"),
  field(
    "ShowDocumentFocusIndicator",
    Bool,
    false,
    "Draw a focus ring around the document when it has keyboard focus.",
  ).ver("3.7"),
  // no longer read; kept so settings files still load
  field("ShowAnnotationNotification", Bool, true, "Show a tip when the mouse is over an annotation.")
    .ver("3.7")
    .internal(),
  field("ShowFileNavigateHint", Bool, true, "At the end of a document, offer to open the next file in the folder.")
    .docNote("Closing the hint sets this to false.")
    .ver("3.7"),
  field("ShowAnnotationAuthorInTooltip", Bool, false, "Show the author at the bottom of an annotation's tooltip.").ver(
    "3.7",
  ),
  field("ShowTocPageNumbers", Bool, true, "Show page numbers next to Outline entries.").ver("3.7"),
  field("TocWrapText", Bool, false, "Wrap long Outline entries instead of cutting them off.").ver("3.7"),
  field(
    "TocHighlightAllMatches",
    Bool,
    true,
    "Mark every Outline entry on the current page, and its parents, with a bar.",
  )
    .docNote("When false, only the selected entry shows the current page.")
    .ver("3.7"),
  field("AutoGenerateTOC", Bool, false, "Build an outline from numbered headings for PDFs that have none.")
    .docNote("The Generate Outline command does it on demand.")
    .ver("3.7"),
  field("ShowStartPage", Bool, true, "Show your recent documents when no document is open."),
  field(
    "SidebarDx",
    Int,
    0,
    "width of the favorites / outline sidebar in screen pixels, as last resized (0 means the default)",
  ).internal(),
  field("Scrollbars", Str, "overlay", "Use standard scrollbars, scrollbars over the page, or none.")
    .docNote(
      "windows: standard Windows scrollbars; smart: overlay scrollbars that hide when idle; overlay: overlay scrollbars always shown; hidden: no scrollbars.",
    )
    .enum(["windows", "smart", "overlay", "hidden"])
    .ver("3.7"),
  field("ScrollbarInSinglePage", Bool, false, "Show a scrollbar in single page view too.").ver("3.6"),
  field("SmoothScroll", Bool, true, "Scroll smoothly with the mouse wheel and arrow keys.").ver("3.6"),
  field("ScrollLineAmount", Int, 16, "How far one mouse wheel line or scroll arrow click moves.")
    .docNote("In screen pixels at 96 DPI; values below 1 use 16.")
    .ver("3.7"),
  field("KeyScrollLineAmount", Int, 48, "How far one press of Up, Down, j or k scrolls.")
    .docNote("In screen pixels at 96 DPI; Left / Right are not affected. Values below 1 use ScrollLineAmount.")
    .ver("3.7"),
  field("SaveMemory", Int, 50, "How eagerly to free unused page images to save memory, from 0 to 100.")
    .docNote("0 keeps them until an allocation fails; 100 drops them as soon as a page is off-screen.")
    .ver("3.7"),
  field(
    "PaddingAfterLastPage",
    Bool,
    false,
    "Add room after the last page so the end of the document can scroll to the top of the window.",
  )
    .docNote("In continuous view.")
    .ver("3.7"),
  field(
    "ContinuousScrollFollowsRotation",
    Bool,
    false,
    "In continuous view, place the next page where the bottom of a rotated page points.",
  )
    .docNote(
      "Left after Rotate Right, right after Rotate Left, up after a half turn. When false, the next page stays below.",
    )
    .ver("3.7"),
  field("IgnoreDestinationZoom", Bool, false, "Keep the current zoom when following a link or Outline entry.")
    .docNote(
      "It still goes to the page and position. Same as Adobe Reader's 'forbid the change of the current zoom factor during execution of Go to Destination actions'.",
    )
    .ver("3.7"),
  field("HighlightLinkDestination", Bool, false, "Briefly highlight where an internal link or Outline entry takes you.")
    .docNote("The color and fade match ForwardSearch. Not shown when the destination is only a page with no position.")
    .ver("3.7"),
  field(
    "CitationHoverDelay",
    Int,
    -1,
    "Milliseconds to hover over an internal link before a popup shows its target; -1 turns the popup off.",
  )
    .docNote("The popup renders the destination region (citation entry, figure, footnote). Try 300.")
    .ver("3.7"),
  field("ReadAloudVoiceId", Str, null, "Voice used by Read Aloud; empty uses the system default.")
    .docNote("Voice ids match those of the Read Aloud Voice menu (WinRT voice id or SAPI token id).")
    .ver("3.7"),
  field("ReadAloudSpeed", Float, 1, "Read Aloud speed, where 1 is normal.")
    .docNote("0.5 to 3.0; also changed from the Read Aloud playback bar.")
    .ver("3.7"),
  field("ReadingAutoScrollSpeed", Float, 40, "Speed of Automatically Scroll, in pixels per second.")
    .docNote(
      "1 to 320. Automatically Scroll is in the View menu (Ctrl+Shift+H); its bar and the arrow keys also change the speed while scrolling.",
    )
    .ver("3.7"),
  field(
    "ReadingAutoScrollMinutes",
    Float,
    0,
    "Automatically Scroll pauses after this many minutes; 0 scrolls to the end.",
  ).ver("3.7"),
  struct(
    "ReadingBar",
    readingBar,
    "reading bar (View menu): a horizontal band on the page to keep your place. Highlight fills the band; Invert dims everything else",
  ).ver("3.7"),
  field(
    "FastScrollOverScrollbar",
    Bool,
    false,
    "Scroll faster with the mouse wheel when the mouse is over a scrollbar.",
  ).ver("3.6"),
  field("PreventSleepInFullscreen", Bool, true, "Keep the screen on in fullscreen and presentation."),
  field("TabWidth", Int, 300, "Maximum width of a tab.").docNote("In pixels at 100% display scaling; at least 60."),
  field("TabsEqualWidth", Bool, true, "Make all tabs the same width.")
    .docNote("When false, a tab is as wide as its label needs, up to TabWidth.")
    .ver("3.7"),
  field("UsePdfTitleInTabs", Bool, false, "Use the PDF title as the tab label when available."),
  field("CompactReaderLists", Bool, false, "Fit more rows into the Outline, Find results, and command palette."),
  field("CompactAnnotationCards", Bool, false, "Show one line each of the quote and comment on unselected cards."),
  // Built-in names must stay in sync with themesTxt in src/Theme.cpp (plus System)
  field(
    "Theme",
    Str,
    "Light",
    "the name of the theme to use. System follows the Windows light/dark app mode " +
      "and switches between LastLightTheme and LastDarkTheme. Built-in themes: " +
      "Light, Dark, Light Warm, Light Gray, Dark from 3.5, Charcoal, Solarized Light, " +
      "Solarized Dark, Dracula, Nebula, Greeny, Choco, Choco Navy, Purpy, Purpy Slate, One Dark, Monokai, " +
      "Nord, GitHub Dark, Catppuccin Mocha, Tokyo Night, Gruvbox, Night Owl, Ayu, " +
      "Palenight, Catppuccin Latte, Catppuccin Frappe, Catppuccin Macchiato, " +
      "Gruvbox Light, Everforest Light, Rose Pine Dawn, Sepia, System (custom Themes[] entries can add more)",
  )
    .docNote(
      "Valid themes: Light, Dark, Light Warm, Light Gray, Dark from 3.5, Charcoal, Solarized Light, Solarized Dark, Dracula, Nebula, Greeny, Choco, Choco Navy, Purpy, Purpy Slate, One Dark, Monokai, Nord, GitHub Dark, Catppuccin Mocha, Tokyo Night, Gruvbox, Night Owl, Ayu, Palenight, Catppuccin Latte, Catppuccin Frappe, Catppuccin Macchiato, Gruvbox Light, Everforest Light, Rose Pine Dawn, Sepia, System.",
    )
    .ver("3.5")
    .doc("Colors of the window, menus and controls."),
  field("HelpTheme", Str, "app", "Colors of the manual (F1).")
    .docNote("app: follow the app's theme; light or dark. The switch in the manual's top-right corner changes it.")
    .enum(["app", "light", "dark"])
    .ver("3.7"),
  // remembered by the light/dark toggle and System theme; not user-facing knobs
  field("LastLightTheme", Str, "", "the light theme the light/dark toggle and the System theme switch to")
    .internal()
    .ver("3.7"),
  field("LastDarkTheme", Str, "", "the dark theme the light/dark toggle and the System theme switch to")
    .internal()
    .ver("3.7"),
  field("DocumentColorsFollowTheme", Str, "smart", "Recolor document pages to match the theme.")
    .docNote(
      "Applies to MuPDF-rendered documents (PDF, XPS, DjVu, EPUB, MOBI, FB2, CBZ, images, etc.). off: the document's own colors; smart (default): recolor text and page background, keep images as they are; legacy: also recolor images, as before 3.7. Menus and toolbars follow Theme instead. The CmdSetDocumentColorsFollowTheme command sets all three values. Shift+I (Invert Colors) is separate: it swaps the page colors for the session whatever this is set to.",
    )
    .enum(["off", "smart", "legacy"])
    .ver("3.7"),
  field("TocDy", Int, 0, "from settings with stacked sidebar panels; ignored, the sidebar shows one view").internal(),
  field(
    "SidebarMiddleDy",
    Int,
    0,
    "from settings with stacked sidebar panels; ignored, the sidebar shows one view",
  ).internal(),
  field("ToolbarCustomLayout", Str, "", "Toolbar buttons and their order; empty uses the standard layout.")
    .docNote(
      "Command names separated by spaces, e.g. CmdOpenFile CmdPrint PageInfo | CmdFindFirst. | is a separator and PageInfo the page number box; leave a button out to hide it. Buttons you added in Shortcuts still come last.",
    )
    .ver("3.7"),
  field("ToolbarShowReadAloud", Bool, false, "Show a Read Aloud button on the toolbar.")
    .docNote(
      "The button has a drop-down for voice, speed and what to read. Read Aloud stays in the Read Aloud menu either way.",
    )
    .ver("3.7"),
  field("ToolbarSize", Int, 18, "Size of the toolbar icons.")
    .docNote("In pixels at 100% display scaling, 8 to 64.")
    .ver("3.4"),
  field("TreeFontName", Str, "automatic", "Font of the Outline and Favorites lists.").docNote(
    "automatic uses UIFontName.",
  ),
  // font sizes are used as-is at every dpi (see GetAppMenuFontSizeForDpi):
  // a user who picks a size wants that size, not a scaled one
  field("TreeFontSize", Int, 0, "Font size of the Outline and Favorites lists; 0 uses the Windows default.")
    .docNote("In pixels, not scaled by the display scaling.")
    .ver("3.3"),
  field("UIFontSize", Int, 0, "Font size of menus, toolbar and dialogs; 0 uses the Windows default.")
    .docNote("In pixels, not scaled by the display scaling.")
    .ver("3.6"),
  field(
    "UIFontName",
    Str,
    "",
    "Font of menus, toolbar, dialogs, sidebars and tabs. Uses the first installed font in a comma-separated list; empty uses the Windows default.",
  )
    .docNote("A font family name such as Segoe UI or Meiryo UI.")
    .ver("3.7"),
  field("DisableAntiAlias", Bool, false, "Draw pages without smoothing, for sharper but jagged edges.")
    .docNote("Applies to MuPDF-rendered documents (PDF, XPS, DjVu, EPUB etc.).")
    .ver("3.6"),
  field("EngineeringDrawingEnhance", Str, "off", "Make thin lines in CAD drawings easier to see.")
    .docNote("off; auto: when a CAD drawing is detected; on.")
    .enum(["off", "auto", "on"])
    .ver("3.7"),
  field("DisableAutoLinks", Bool, false, "Don't turn web and email addresses in PDF text into links.")
    .ver("3.7")
    .reopen(),
  // no longer read; kept so settings files still load
  field("UseSysColors", Bool, false, "Use the Windows colors for the document's background and text.")
    .docNote("Overrides other color settings.")
    .internal(),
  field("UseTabs", Bool, true, "Open documents in tabs instead of separate windows.").ver("3.0"),
  field("ShowCaption", Bool, true, "Show the title bar; when hidden, point at the top of the window to reveal it.")
    .docNote("Shift+F8 toggles it.")
    .ver("3.7"),
  field(
    "SelectionToolbar",
    Bool,
    true,
    "Show a small toolbar with actions like copy and highlight after you select text.",
  ).ver("3.7"),
  field(
    "SelectionToolbarLayout",
    Str,
    "",
    "Buttons of the selection toolbar and their order; empty uses the standard set.",
  )
    .docNote(
      "e.g. CmdCopySelection Colors | CmdCreateAnnotUnderline. Colors inserts a dot per highlight color (Annotations.PresetColors) that highlights in that color in one click; | or Separator inserts a separator; leave a button out to hide it. The standard set shows common selection actions and an overflow menu. SelectionHandlers with SelectToolbarNameOrSvg still come last.",
    )
    .ver("3.7"),
  field("TabsMru", Bool, false, "Ctrl+Tab goes through tabs in the order you last used them.").ver("3.7"),
  field("CtrlTabSimple", Bool, true, "Ctrl+Tab switches to the next tab at once instead of showing the tab switcher.")
    .docNote("Uses tab-strip order, as before version 3.6.")
    .ver("3.7"),
  compactArray(
    "ZoomLevels",
    Float,
    "",
    "zoom levels which zooming steps through in addition to Fit Page and Fit Width. " +
      "The largest value is also the highest zoom that can be set at all, so listing " +
      "levels above 6400 (up to 1000000) is how you zoom further into e.g. a large map",
  )
    .docNote(
      "Values must lie between 8.33 and 1000000; the largest one becomes the maximum zoom, which is 6400 by default.",
    )
    .doc("Zoom levels that zooming in and out steps through."),
  compactArray("ZoomLevelsCmdIds", Int, "", "command id assigned to each entry of ZoomLevels").notSaved(),
  field(
    "ZoomIncrement",
    Float,
    0,
    "Percentage by which one zoom step changes the zoom; 0 steps through the zoom levels.",
  ).docNote("0 or negative uses ZoomLevels."),
  field("FitWidthPercent", Int, 100, "Fit Width uses this percentage of the window's width, centered.")
    .docNote("20 to 100, e.g. 40 to read in the middle of a wide screen. Fit Visible uses it too.")
    .ver("3.7"),

  emptyLine(),

  struct("FixedPageUI", fixedPageUI, "customization options for PDF, XPS, DjVu and PostScript UI"),
  emptyLine(),
  struct("EBookUI", ebookUI, "customization options for the ebook UI (EPUB, MOBI, FB2, PDB and plain text)"),
  emptyLine(),
  struct("ComicBookUI", comicBookUI, "customization options for Comic Book UI"),
  emptyLine(),
  struct("ImageUI", imageUI, "customization options for image files UI"),
  emptyLine(),
  struct(
    "ChmUI",
    chmUI,
    "customization options for CHM UI. UseFixedPageUI switches to the PDF-style view; FontName applies to that view",
  ),
  emptyLine(),
  struct(
    "MarkdownUI",
    markdownUI,
    "customization options for Markdown UI. If UseFixedPageUI is true, MuPDF is used; otherwise WebView2 browser view is used when available",
  ),
  emptyLine(),
  struct(
    "HtmlUI",
    htmlUI,
    "customization options for HTML UI. If UseFixedPageUI is true, MuPDF is used; otherwise WebView2 browser view is used when available",
  ).ver("3.7"),
  emptyLine(),
  struct("ClaudeCode", claudeCode, "settings for the Claude Code chat sidebar").ver("3.7"),
  emptyLine(),
  struct("GrokBuild", grokBuild, "settings for the Grok Build chat sidebar").ver("3.7"),
  emptyLine(),
  struct("CodexBuild", codexBuild, "settings for the OpenAI Codex chat sidebar").ver("3.7"),
  emptyLine(),
  struct("AntiGravity", antiGravity, "settings for the Antigravity chat sidebar").ver("3.7"),
  emptyLine(),
  struct("CustomAI", customAI, "settings for an OpenAI-compatible Chat Completions provider").ver("3.7"),
  emptyLine(),
  struct("AIChat", aiChat, "appearance and editing of the AI chat sidebar, shared by all backends").ver("3.7"),
  emptyLine(),
  field(
    "AIChatSidebarDx",
    Int,
    0,
    "width of the AI chat sidebar (0 = use default); shared by Claude Code, Grok Build, and OpenAI Codex (internal)",
  )
    .internal()
    .ver("3.7"),
  field(
    "AIChatPanelDy",
    Int,
    0,
    "height of the AI chat panel shown below the document in a narrow window (0 = use default) (internal)",
  )
    .internal()
    .ver("3.7"),
  emptyLine(),
  field(
    "TranslateToLang",
    Str,
    "",
    "remembered destination language for selection translation; empty uses OS UI language",
  )
    .internal()
    .ver("3.7"),
  field("TranslateFromLang", Str, "", "remembered source language for selection translation; empty means Auto")
    .internal()
    .ver("3.7"),
  field(
    "TranslateEngine",
    Str,
    "",
    "remembered engine for Translate Selection: Google, DeepL, Grok Build, Claude Code, OpenAI Codex or Antigravity",
  )
    .enum(["Google", "DeepL", "Grok Build", "Claude Code", "OpenAI Codex", "Antigravity"])
    .emptyMeans("the first available engine")
    .internal()
    .ver("3.7"),
  emptyLine(),
  struct("Annotations", annotations, "default values for annotations in PDF documents").ver("3.3"),
  emptyLine(),
  array("ExternalViewers", externalViewer, "Other programs that can open the current document.").docNote(
    "See [docs for more information](https://www.sumatrapdfreader.org/docs/Customize-external-viewers)",
  ),
  emptyLine(),
  struct(
    "ForwardSearch",
    forwardSearch,
    "customization options for how forward search results are shown (used from LaTeX editors)",
  ),
  emptyLine(),
  struct("PrinterDefaults", printerDefaults, "these override the default settings in the Print dialog"),
  emptyLine(),
  struct("Fullscreen", fullscreen, "options for fullscreen mode").ver("3.7"),
  emptyLine(),
  array(
    "SelectionHandlers",
    selectionHandler,
    "Web services the context menu offers for selected text, such as search or translation.",
  ).docNote(
    "See [docs for more information](https://www.sumatrapdfreader.org/docs/Customize-search-translation-services)",
  ),
  emptyLine(),
  array("TextSnippets", textSnippet, "Ready-made text to insert as a free text annotation.")
    .docNote("Inserted from the context menu or the command palette.")
    .ver("3.7"),
  emptyLine(),
  array("Shortcuts", keyboardShortcut, "Your own keyboard shortcuts."),
  emptyLine(),
  array("Themes", theme, "Your own color themes.").ver("3.6"),
  emptyLine(),
  array("TabGroups", tabGroup, "saved groups of tabs").ver("3.7"),
  emptyLine(),

  field(
    "CustomScreenDPI",
    Int,
    0,
    "Your screen's real resolution, to show documents at their physical size; 0 uses the one Windows reports.",
  )
    .docNote("In DPI; 0 or negative uses the resolution reported by Windows.")
    .ver("2.5"),
  emptyLine(),

  comment("You're not expected to change those manually"),
  compactArray("DefaultPasswords", Str, null, "passwords to try when opening a password protected document")
    .ver("2.4")
    .doc(
      "a whitespace separated list of passwords to try when opening a password protected document " +
        "(passwords containing spaces must be quoted)",
    ),
  field("UiLanguage", Str, null, "ISO code of the current UI language").doc(
    "[ISO code](langs.html) of the current UI language",
  ),
  field("VersionToSkip", Str, null, "SumatraPDF won't offer to update to this version again"),
  field("WindowState", Int, 1, "default state of new windows (same as the last closed)").doc(
    "default state of the window. 1 is normal, 2 is maximized, " + "3 is fullscreen, 4 is minimized",
  ),
  compactStruct("WindowPos", windowPos, "default position (can be on any monitor)")
    .structName("Rect")
    .doc("default position (x, y) and size (width, height) of the window"),
  compactStruct(
    "SearchUIWindowPos",
    windowPos,
    "position/size of the floating find window (see SearchUIFloating)",
  ).structName("Rect"),
  field(
    "AnnotationsWindowShowNote",
    Bool,
    false,
    "if true, the Annotations window shows the selected annotation's note under the list",
  ).ver("3.7"),
  compactStruct("HelpWindowPos", windowPos, "position/size of the in-app Help: Manual window")
    .structName("Rect")
    .ver("3.7")
    .internal(),

  array(
    "FileStates",
    fileState,
    "history of opened files, most recently used first. A closed file stays " +
      "here until it drops off the list or the history is cleared",
  ),
  array(
    "SessionData",
    sessionData,
    "windows and tabs still open when SumatraPDF was last closed; " + "reopened at startup if RestoreSession is true",
  ).ver("3.1"),

  compactArray(
    "ReopenOnce",
    Str,
    null,
    "a list of paths for files to be reopened at the next start " +
      'or the string "SessionData" if this data is saved in SessionData ' +
      "(needed for auto-updating)",
  )
    .ver("3.0")
    .doc("data required for reloading documents after an auto-update"),
  compactStruct("TimeOfLastUpdateCheck", fileTime, "timestamp of the last update check")
    .structName("FILETIME")
    .doc("data required to determine when SumatraPDF last checked for updates"),

  field("OpenCountWeek", Int, 0, 'week count since 2011-01-01 needed to "age" openCount values in file history').doc(
    "value required to determine recency for the OpenCount value in FileStates",
  ),
  field(
    "DefaultDisplayModeEnum",
    { name: "", ctype: "DisplayMode" },
    "DM_AUTOMATIC",
    "value of DefaultDisplayMode for internal usage",
  ).notSaved(),
  field("DefaultZoomFloat", Float, -1, "value of DefaultZoom for internal usage").notSaved(),
  compactStruct("PropWinPos", pointPos, "position of the document properties window").structName("Point"),
  // saved & honored, but hidden from the advanced settings dialog (edited via
  // the "Automatically check for updates" checkbox in Options instead)
  field("CheckForUpdates", Bool, true, "if true, check once a day whether an update is available").internal(),
  field(
    "OnlineApiKey",
    Str,
    null,
    "API key for SumatraPDF Web. Set from File / Link SumatraPDF Web. Do not share the settings file.",
  )
    .internal()
    .ver("3.7")
    .omitFromDocs(),
  field("OnlineServer", Str, null, "an empty value means the public SumatraPDF Web site. The dialog does not edit it.")
    .internal()
    .ver("3.7")
    .omitFromDocs(),
  emptyLine(),
  comment("Settings below are not recognized by the current version"),
];

const globalPrefsLayout = [
  "ZoomLevels",
  "ZoomLevelsCmdIds",
  "ExternalViewers",
  "Shortcuts",
  "Themes",
  "TabGroups",
  "DefaultPasswords",
  "FileStates",
  "SessionData",
  "ReopenOnce",
  "DefaultDisplayMode",
  "DefaultZoom",
  "InverseSearchCmdLine",
  "HomePageViewMode",
  "ThumbnailsType",
  "FilePicker",
  "CustomColors",
  "Toolbar",
  "ToolbarPosition",
  "PageInfoLocation",
  "Scrollbars",
  "ReadAloudVoiceId",
  "Theme",
  "LastLightTheme",
  "LastDarkTheme",
  "HelpTheme",
  "DocumentColorsFollowTheme",
  "ToolbarCustomLayout",
  "TreeFontName",
  "UIFontName",
  "EngineeringDrawingEnhance",
  "SelectionToolbarLayout",
  "TranslateToLang",
  "TranslateFromLang",
  "TranslateEngine",
  "UiLanguage",
  "VersionToSkip",
  "ChmUI",
  "PrinterUI",
  "PrinterDefaults",
  "ForwardSearch",
  "Fullscreen",
  "ImageUI",
  "ClaudeCode",
  "GrokBuild",
  "CodexBuild",
  "AntiGravity",
  "CustomAI",
  "AIChat",
  "EBookUI",
  "ComicBookUI",
  "FixedPageUI",
  "Annotations",
  "SidebarDx",
  "ScrollLineAmount",
  "KeyScrollLineAmount",
  "SaveMemory",
  "CitationHoverDelay",
  "ReadAloudSpeed",
  "ReadingAutoScrollSpeed",
  "ReadingAutoScrollMinutes",
  "ReadingBar",
  "TabWidth",
  "TabsEqualWidth",
  "UsePdfTitleInTabs",
  "CompactReaderLists",
  "CompactAnnotationCards",
  "TocDy",
  "SidebarMiddleDy",
  "ToolbarSize",
  "TreeFontSize",
  "UIFontSize",
  "ZoomIncrement",
  "FitWidthPercent",
  "AIChatSidebarDx",
  "AIChatPanelDy",
  "CustomScreenDPI",
  "WindowState",
  "OpenCountWeek",
  "DefaultDisplayModeEnum",
  "DefaultZoomFloat",
  "TimeOfLastUpdateCheck",
  "PropWinPos",
  "WindowPos",
  "SearchUIWindowPos",
  "HelpWindowPos",
  "DisableJavaScript",
  "AllowExternalImages",
  "EnableTeXEnhancements",
  "EscToExit",
  "VimKeys",
  "FullPathInTitle",
  "LazyLoading",
  "NoCaj2pdfConverterDownload",
  "HomePageSortByFrequentlyRead",
  "ReloadModifiedDocuments",
  "ShowSignatureStatus",
  "OfdTrustedCertificates",
  "TemporaryFileShowNotification",
  "TemporaryFileDestDir",
  "DownloadDirectory",
  "TemporaryFileAutoMove",
  "RememberOpenedFiles",
  "RememberStatePerDocument",
  "RestoreSession",
  "KeepMissingSessionTabs",
  "ReuseInstance",
  "ShowMenubar",
  "ShowMenubarWithTabs",
  "ShowTips",
  "ShowPageNumberInTabs",
  "ShowHomePageReadingProgress",
  "ShowChaptersInEbooks",
  "ShowToolbar",
  "SearchUIFloating",
  "ShowFavorites",
  "ShowSidebarMiddle",
  "SortFavoritesByName",
  "FavoritesManualOrder",
  "ShowToc",
  "AlwaysShowSidebar",
  "ShowThumbnailsIfNoToc",
  "SidebarOnRight",
  "SidebarAutoHide",
  "SidebarWindowSize",
  "ShowLinks",
  "HighlightFormFields",
  "ClickEdgeToTurnPage",
  "FullScreenClickTurnsPage",
  "DisableLinks",
  "DisableLeftDragPan",
  "ExplorerQuickLook",
  "RememberViewOffsetOnPageTurn",
  "MouseWheelTurnsPage",
  "InvertMouseWheel",
  "ScrollEdgeTurnsPage",
  "ShowDocumentFocusIndicator",
  "ShowAnnotationNotification",
  "ShowFileNavigateHint",
  "ShowAnnotationAuthorInTooltip",
  "ShowTocPageNumbers",
  "TocWrapText",
  "TocHighlightAllMatches",
  "ShowStartPage",
  "ScrollbarInSinglePage",
  "SmoothScroll",
  "PaddingAfterLastPage",
  "ContinuousScrollFollowsRotation",
  "IgnoreDestinationZoom",
  "HighlightLinkDestination",
  "FastScrollOverScrollbar",
  "PreventSleepInFullscreen",
  "ToolbarShowReadAloud",
  "DisableAntiAlias",
  "DisableAutoLinks",
  "UseSysColors",
  "UseTabs",
  "ShowCaption",
  "SelectionToolbar",
  "TabsMru",
  "CtrlTabSimple",
  "MarkdownUI",
  "HtmlUI",
  "CheckForUpdates",
  "OnlineApiKey",
  "OnlineServer",
];

const globalPrefsStruct = struct("Settings", globalPrefs, "Preferences are persisted in SumatraPDF-settings.txt");

const themes: Field[] = [array("Themes", theme, "color themes").ver("3.6")];
const themesStruct = struct("Themes", themes, "for parsing themes");

// ---------------------------------------------------------------------------
// C code generation
// ---------------------------------------------------------------------------

function formatComment(comment: string, start: string): string[] {
  const lines: string[] = [];
  const parts = comment.split(" ");
  let line = start;
  for (const part of parts) {
    if (line.length + part.length > 71) {
      lines.push(line);
      line = start;
    }
    line += " " + part;
  }
  if (line !== start) {
    lines.push(line);
  }
  return lines;
}

function formatArrayLines(data: string[][]): string[] {
  // trailing FieldInfo members (internal, enumValues, enumEmpty) are only
  // emitted when a field sets them; otherwise their defaults apply
  return data.map((ld) => `\t{ ${ld.join(", ")} },`);
}

// the C array of an enum field's values; empty is a value when emptyMeans() is set
function enumArrayName(fullName: string, field: Field): string {
  return `gEnum${fullName}${field.Name}`;
}

function enumArrayDef(fullName: string, field: Field): string {
  const values = field.EnumEmpty !== null ? ["", ...field.EnumValues!] : field.EnumValues!;
  const items = values.map((v) => `"${escapeCStr(v)}"`).join(", ");
  return `static const char* ${enumArrayName(fullName, field)}[] = { ${items}, nullptr };`;
}

// the docs list an enum's values after its description
function enumDoc(field: Field): string {
  if (!field.EnumValues) {
    return "";
  }
  let s = `valid values: ${field.EnumValues.join(", ")}`;
  if (field.EnumEmpty !== null) {
    s += `; empty means ${field.EnumEmpty}`;
  }
  return s;
}

// "a" + "b" as sentences: "Show it." + "F9 toggles it" => "Show it. F9 toggles it"
function joinDoc(a: string, b: string): string {
  if (a === "" || b === "") {
    return a + b;
  }
  return a.endsWith(".") ? `${a} ${b}` : `${a}. ${b}`;
}

// the docs' text: the description, its technical note, a restart or reopen and the valid values
function docWithEnum(field: Field): string {
  let when = field.Restart ? "Takes effect after a restart." : "";
  if (field.Reopen) when = "Applies to documents opened after the change.";
  return joinDoc(joinDoc(joinDoc(field.DocComment, field.DocNote), when), enumDoc(field));
}

// escape a string so it can be embedded in a C string literal
function escapeCStr(s: string): string {
  return s
    .replace(/\\/g, "\\\\")
    .replace(/"/g, '\\"')
    .replace(/\r/g, "\\r")
    .replace(/\n/g, "\\n")
    .replace(/\t/g, "\\t");
}

function cdefault(f: Field, built: Record<string, number>): string {
  if (f.Type === Bool) {
    if (f.Name === "TocWrapText") {
      return "kDefaultTocWrapText";
    }
    return `${f.Default}`;
  }
  if (f.Type === Color) {
    return `(intptr_t)"${f.Default}"`;
  }
  if (f.Type === Float) {
    return `(intptr_t)"${f.Default}"`;
  }
  if (f.Type === Int) {
    return `${f.Default}`;
  }
  if (f.Type === Str) {
    if (f.Default === null || f.Default === undefined) {
      return "0";
    }
    return `(intptr_t)"${escapeCStr(f.Default)}"`;
  }
  const typeName = f.Type.name;
  if (["Struct", "StructPtr", "Array", "Compact"].includes(typeName)) {
    let idStr = "";
    const id = built[f.StructName] || 0;
    if (id > 0) {
      idStr = `_${id}_`;
    }
    return `(intptr_t)&g${f.StructName}${idStr}Info`;
  }
  if (["ColorArray", "FloatArray", "IntArray"].includes(typeName)) {
    if (f.Default === null || f.Default === undefined) {
      return "0";
    }
    return `(intptr_t)"${f.Default}"`;
  }
  if (typeName === "StringArray") {
    if (f.Default === null || f.Default === undefined) {
      return "0";
    }
    return `(intptr_t)"${f.Default}"`;
  }
  if (typeName === "Comment") {
    if (f === settingsHelp) return "(intptr_t)kSettingsFileHelp";
    if (f.Comment === "") {
      return "0";
    }
    return `(intptr_t)"${f.Comment}"`;
  }
  throw new Error(`Unknown type name: '${typeName}'`);
}

function initDefault(f: Field): string {
  if (f.Type === Bool) {
    return `${f.Name} = ${f.Default}`;
  }
  if (f.Type === Color) {
    return `${f.Name} = ${f.Default as string}`;
  }
  if (f.Type === Float) {
    return `${f.Name} = ${f.Default}`;
  }
  if (f.Type === Int) {
    return `${f.Name} = ${f.Default}`;
  }
  if (f.Type === Str) {
    if (f.Default !== null && f.Default !== undefined) {
      return `${f.Name} = ${f.Default}`;
    }
    return ` ${f.Name} =`;
  }
  const typeName = f.Type.name;
  if (typeName === "Compact") {
    const fields = f.Default as Field[];
    const vals: string[] = [];
    for (const field of fields) {
      const v = initDefault(field);
      const parts = v.split(" = ");
      vals.push(parts.slice(1).join(" = "));
    }
    return `${f.Name} = ${vals.join(" ")}`;
  }
  if (["ColorArray", "FloatArray", "IntArray"].includes(typeName)) {
    if (f.Default !== null && f.Default !== undefined) {
      return `${f.Name} = ${f.Default}`;
    }
    return ` ${f.Name} =`;
  }
  if (typeName === "StringArray") {
    if (f.Default !== null && f.Default !== undefined) {
      return `${f.Name} = ${f.Default}`;
    }
    return ` ${f.Name} =`;
  }
  throw new Error(`initDefault: unknown type '${typeName}'`);
}

function buildStruct(struc: Field, built: Record<string, number>): string {
  const lines: string[] = [];
  const required: string[] = [];
  if (struc.Comment !== "") {
    const comments = formatComment(struc.Comment, "//");
    lines.push(...comments);
  }
  lines.push(`struct ${struc.StructName} {`);
  let fields = struc.Default as Field[];
  if (struc.StructName === "Settings") {
    fields = fields
      .filter((field) => !isComment(field))
      .sort((a, b) => globalPrefsLayout.indexOf(a.Name) - globalPrefsLayout.indexOf(b.Name));
  }
  for (const field of fields) {
    if (isComment(field)) continue;
    const comments = formatComment(field.Comment, "\t//");
    lines.push(...comments);
    if (field.Type.name === "Color") {
      // a color setting is its text plus the parse of it; see ParsedColor
      lines.push(`\tParsedColor ${field.CName};`);
    } else {
      lines.push(`\t${field.Type.ctype} ${field.CName};`);
    }
    if (["Struct", "Compact", "Array"].includes(field.Type.name)) {
      const name = field.Name;
      if (name === field.StructName || name === field.StructName + "s") {
        if (built[name] === undefined) {
          const s = buildStruct(field, built);
          required.push(s, "");
          built[name] = (built[name] || 0) + 1;
        }
      }
    } else if (field.Type.name === "StructPtr") {
      const name = field.StructName;
      if (built[name] === undefined) {
        const s = buildStruct(field, built);
        required.push(s, "");
        built[name] = (built[name] || 0) + 1;
      }
    }
  }
  lines.push("};", "");
  const s1 = required.join("\n");
  const s2 = lines.join("\n");
  return s1 + s2;
}

// Settings.cpp defines the metadata for (de)serializing the structs; the tables
// code outside it uses are declared extern in Settings.h, the rest stay static
const exportedMetadata = [
  "gSettingsInfo",
  "gThemesInfo",
  "gFileStateInfo",
  "gFileStateFields",
  "gSessionDataInfo",
  "gTabStateInfo",
  "gFavoriteInfo",
  "gFileEBookUIInfo",
];

// extern declarations of exportedMetadata, filled by buildMetaData
const metadataExterns: string[] = [];

function metadataStorage(name: string): string {
  return exportedMetadata.includes(name) ? "" : "static ";
}

function buildMetaData(struc: Field, built: Record<string, number>): string {
  const lines: string[] = [];
  const names: string[] = [];
  const comments: string[] = [];
  const data: string[][] = [];
  const enumArrays: string[] = [];
  let suffix = "";
  const n = built[struc.StructName] || 0;
  if (n > 0) {
    suffix = `_${n}_`;
  }
  const fullName = struc.StructName + suffix;
  const fields = struc.Default as Field[];
  // everything following the "You're not expected to change those manually"
  // marker comment is app-managed state; mark it internal so it's hidden from
  // the advanced settings dialog (without needing a runtime comment check)
  let internalRest = false;
  for (const field of fields) {
    if (field.NotSaved) continue;
    if (field.Type.name === "Comment" && field.Comment.startsWith("You're not expected to change")) {
      internalRest = true;
    }
    const dataLine: string[] = [];
    dataLine.push(`offsetof(${struc.StructName}, ${field.CName})`);
    dataLine.push(`SettingType::${field.Type.name}`);
    dataLine.push(cdefault(field, built));
    names.push(field.Name);
    // per-field doc comment, aligned with names; used by the advanced settings
    // dialog to describe the selected setting
    comments.push(field.DocComment || "");
    if (["Struct", "StructPtr", "Compact", "Array"].includes(field.Type.name)) {
      const sublines = buildMetaData(field, built);
      lines.push(sublines, "");
      built[field.StructName] = (built[field.StructName] || 0) + 1;
    } else if (field.Type.name === "Comment") {
      dataLine[0] = "(size_t)-1";
    }
    if (field.Internal || internalRest) {
      dataLine.push("true");
    } else if (field.InternalWhen) {
      dataLine.push(field.InternalWhen);
    }
    // positional FieldInfo initializers: internal, secret, enumValues, enumEmpty
    if (field.Secret) {
      while (dataLine.length < 4) dataLine.push("false");
      dataLine.push("true");
    }
    if (field.EnumValues) {
      if (field.Type !== Str) {
        throw new Error(`${field.Name}: only a string setting can be an enum`);
      }
      enumArrays.push(enumArrayDef(fullName, field));
      while (dataLine.length < 5) dataLine.push("false");
      dataLine.push(enumArrayName(fullName, field));
      dataLine.push(field.EnumEmpty !== null ? `"${escapeCStr(field.EnumEmpty)}"` : "nullptr");
    }
    data.push(dataLine);
  }
  const fieldsName = `g${fullName}Fields`;
  if (exportedMetadata.includes(fieldsName)) {
    // with its size: callers take dimof() of it
    metadataExterns.push(`extern const FieldInfo ${fieldsName}[${data.length}];`);
  }
  lines.push(...enumArrays);
  lines.push(`${metadataStorage(fieldsName)}const FieldInfo ${fieldsName}[] = {`);
  lines.push(...formatArrayLines(data));
  lines.push("};");
  const constStr = fullName !== "FileState" ? "const " : "";
  const namesStr = names.join("\\0");
  const commentsStr = comments.map(escapeCStr).join("\\0");
  // true if metadata includes Bool IsTemporary (SerializeStruct skips those array elements)
  let couldBeTemporary = false;
  for (const field of fields) {
    if (field.NotSaved || isComment(field)) {
      continue;
    }
    if (field.Name === "IsTemporary" && field.Type.name === "Bool") {
      couldBeTemporary = true;
      break;
    }
  }
  const infoName = `g${fullName}Info`;
  if (exportedMetadata.includes(infoName)) {
    metadataExterns.push(`extern ${constStr}StructInfo ${infoName};`);
  }
  lines.push(
    `${metadataStorage(infoName)}${constStr}StructInfo ${infoName} = { sizeof(${struc.StructName}), (u16)dimof(${fieldsName}), ${fieldsName}, "${namesStr}", "${commentsStr}", ${couldBeTemporary} };`,
    // the field names are walked fieldCount times: they must match the fields
    `static_assert(dimof(${fieldsName}) == ${names.length});`,
  );
  return lines.join("\n");
}

const settingsStructsHeader = `// !!!!! This file is auto-generated by cmd/gen-settings.ts

/* Copyright 2026 the SumatraPDF project authors (see AUTHORS file).
   License: Simplified BSD (see COPYING) */

struct Pixmap;

enum class DisplayMode {
\t// automatic means: the continuous form of single page, facing or
\t// book view - depending on the document's desired PageLayout
\tAutomatic = 0,
\tSinglePage,
\tFacing,
\tBookView,
\tContinuous,
\tContinuousFacing,
\tContinuousBookView,
};

constexpr float kZoomFitPage = -1.F;
constexpr float kZoomFitWidth = -2.F;
constexpr float kZoomFitContent = -3.F;
constexpr float kZoomShrinkToFit = -4.F;
constexpr float kZoomFitByOrientation = -5.F;
constexpr float kZoomFitHeight = -6.F;
constexpr float kZoomFitVisible = -7.F;
constexpr float kZoomActualSize = 100.0F;
constexpr float kZoomMaxDefault = 6400.F;     /* max zoom in %, unless ZoomLevels raises it */
constexpr float kZoomMaxAllowed = 1000000.F;  /* the highest ZoomLevels can raise it to */
extern float kZoomMax;                        /* the max zoom in % in force, see DisplayMode.cpp */
constexpr float kZoomMin = 8.33F;  /* min zoom in % */
constexpr float kInvalidZoom = -99.0F;

// NOLINTBEGIN(modernize-use-designated-initializers)

{{structDef}}

// NOLINTEND(modernize-use-designated-initializers)

// (de)serialization metadata, defined in Settings.cpp
struct FieldInfo;
struct StructInfo;
{{metadataExterns}}
`;

const settingsStructsCpp = `// !!!!! This file is auto-generated by cmd/gen-settings.ts

/* Copyright 2026 the SumatraPDF project authors (see AUTHORS file).
   License: Simplified BSD (see COPYING) */

#include "base/Base.h"
#include "base/SettingsUtil.h"

#include "SumatraConfig.h"
#include "Settings.h"

#if defined(SOLOKPDF_PDFIUM)
constexpr const char* kSettingsFileHelp = "For documentation, see " kSolokManualUrl "Settings.md";
constexpr bool kDefaultTocWrapText = true;
#else
constexpr const char* kSettingsFileHelp = "For documentation, see https://www.sumatrapdfreader.org/settings/{{settingsFileName}}";
constexpr bool kDefaultTocWrapText = false;
#endif

// NOLINTBEGIN(modernize-use-designated-initializers)

{{structMetadata}}

// NOLINTEND(modernize-use-designated-initializers)
`;

// returns [Settings.h, Settings.cpp]
// dotted paths of the settings `has` picks: "UseTabs", "FixedPageUI.Grayscale"
function settingPaths(fields: Field[], prefix: string, has: (f: Field) => boolean, out: string[]): void {
  for (const f of fields) {
    const path = prefix ? `${prefix}.${f.Name}` : f.Name;
    if (f.Type.name === "Struct") {
      settingPaths(f.Default as Field[], path, has, out);
    } else if (has(f)) {
      out.push(path);
    }
  }
}

// a C array of those paths, ending with nullptr
function pathsArray(name: string, has: (f: Field) => boolean): string {
  const paths: string[] = [];
  settingPaths(globalPrefs, "", has, paths);
  return `\nconst char* ${name}[] = {${paths.map((p) => `"${p}", `).join("")}nullptr};\n`;
}

function genSettingsStruct(settingsFileName: string): [string, string] {
  const builtDef: Record<string, number> = {};
  const builtMeta: Record<string, number> = {};
  metadataExterns.length = 0;
  let structDef = buildStruct(globalPrefsStruct, builtDef);
  let structMetaData = buildMetaData(globalPrefsStruct, builtMeta);

  structDef += buildStruct(themesStruct, builtDef);
  structMetaData += buildMetaData(themesStruct, builtMeta);

  if (metadataExterns.length !== exportedMetadata.length) {
    throw new Error(`exportedMetadata names tables that weren't generated: ${exportedMetadata.join(", ")}`);
  }
  structMetaData += pathsArray("gSettingsNeedingRestart", (f) => f.Restart);
  structMetaData += pathsArray("gSettingsNeedingReopen", (f) => f.Reopen);
  const externs = [
    ...metadataExterns,
    "extern const char* gSettingsNeedingRestart[];",
    "extern const char* gSettingsNeedingReopen[];",
  ];

  let header = settingsStructsHeader;
  header = header.replaceAll("{{structDef}}", structDef);
  header = header.replaceAll("{{metadataExterns}}", externs.join("\n"));
  const cpp = settingsStructsCpp
    .replaceAll("{{settingsFileName}}", settingsFileName)
    .replaceAll("{{structMetadata}}", structMetaData);
  return [header, cpp];
}

// ---------------------------------------------------------------------------
// HTML generation
// ---------------------------------------------------------------------------

const indentStr = "    ";

function escapeHTML(s: string): string {
  return s
    .replace(/&/g, "&amp;")
    .replace(/</g, "&lt;")
    .replace(/>/g, "&gt;")
    .replace(/"/g, "&quot;")
    .replace(/'/g, "&#39;");
}

function extractURL(s: string): string[] {
  if (!s.endsWith(")")) return [s];
  const wordEnd = s.indexOf("]");
  if (wordEnd === -1) throw new Error("extractURL: missing ]");
  const word = s.slice(0, wordEnd);
  if (s[wordEnd + 1] !== "(") throw new Error("extractURL: missing (");
  const url = s.slice(wordEnd + 2, s.length - 1);
  return [word, url];
}

function rstrip(s: string): string {
  return s.replace(/[\s]+$/, "");
}

function lstrip(s: string): string {
  return s.replace(/^[\s]+/, "");
}

function genCommentHTML(comment: string, fieldID: string, start: string, first: boolean): string {
  const lineLen = 100;
  let s = first ? "" : "\n";
  s = s + start + `<span class="cm" id="${fieldID}">`;
  let left = lineLen - start.length;
  let hrefText = "";
  comment = escapeHTML(comment);
  const words = comment.split(" ");
  for (let word of words) {
    if (word[0] === "[") {
      const wordURL = extractURL(word.slice(1));
      if (wordURL.length === 2) {
        s += `<a href="${wordURL[1]}">${wordURL[0]}</a>`;
        continue;
      }
      hrefText = wordURL[0];
      continue;
    } else if (hrefText !== "") {
      const wordURL = extractURL(word);
      hrefText = hrefText + " " + wordURL[0];
      if (wordURL.length === 2) {
        s += `<a href="${wordURL[1]}">${hrefText}</a> `;
        hrefText = "";
      }
      continue;
    }
    if (left < word.length) {
      s = rstrip(s) + "\n" + start;
      left = lineLen - start.length;
    }
    word += " ";
    left -= word.length;
    if (word === "color ") {
      word = `<a href="#color">color</a> `;
    } else if (word === "colors ") {
      word = `<a href="#color">colors</a> `;
    }
    s += word;
  }
  s = rstrip(s);
  s += `</span>`;
  return s;
}

function genStructHTML(struc: Field, indent: string): string {
  const lines: string[] = [];
  let first = true;

  const fields = struc.Default as Field[];
  for (const field of fields) {
    if (field.NotSaved || field.OmitFromDocs || isComment(field)) continue;
    let comment = docWithEnum(field);
    if (field.Version !== "2.3") {
      comment += ` (introduced in version ${field.Version})`;
    }
    let fieldID = field.Name;
    if (indent !== "") {
      fieldID = struc.Name + "_" + field.Name;
    }
    lines.push(genCommentHTML(comment, fieldID, indent, first));

    if (field.Type.name === "Array") {
      const indent2 = indent + indentStr.slice(0, indentStr.length / 2);
      const start = `${indent}${field.Name} [\n${indent2}[`;
      const end = `${indent2}]\n${indent}]`;
      const inside = genStructHTML(field, indent + indentStr);
      lines.push(start, inside, end);
    } else if (field.Type.name === "Struct" || field.Type.name === "StructPtr") {
      const start = `${indent}${field.Name} [`;
      const end = `${indent}]`;
      const inside = genStructHTML(field, indent + indentStr);
      lines.push(start, inside, end);
    } else {
      let s = initDefault(field);
      s = lstrip(s);
      lines.push(indent + s);
    }
    first = false;
  }
  return lines.join("\n");
}

// ---------------------------------------------------------------------------
// Markdown generation
// ---------------------------------------------------------------------------

function genCommentMarkdown(comment: string, indent: string, first: boolean): string {
  const lineLen = 80;
  let s = first ? "" : "\n";
  const prefix = indent + "; ";
  s = s + prefix;
  let left = lineLen - prefix.length;
  let hrefText = "";
  const words = comment.split(" ");
  for (let word of words) {
    if (word[0] === "[") {
      const wordURL = extractURL(word.slice(1));
      if (wordURL.length === 2) {
        s += `${wordURL[0]} (${wordURL[1]})`;
        continue;
      }
      hrefText = wordURL[0];
      continue;
    } else if (hrefText !== "") {
      const wordURL = extractURL(word);
      hrefText = hrefText + " " + wordURL[0];
      if (wordURL.length === 2) {
        s += `${hrefText} (${wordURL[1]}) `;
        hrefText = "";
      }
      continue;
    }
    if (left < word.length) {
      s = rstrip(s) + "\n" + prefix;
      left = lineLen - prefix.length;
    }
    word += " ";
    left -= word.length;
    s += word;
  }
  s = rstrip(s);
  return s;
}

function genStructMarkdown(struc: Field, indent: string): string {
  const lines: string[] = [];
  let first = true;

  const fields = struc.Default as Field[];
  for (const field of fields) {
    if (field.NotSaved || field.OmitFromDocs || isComment(field)) continue;
    let comment = docWithEnum(field);
    if (field.Version !== "2.3") {
      comment += ` (introduced in version ${field.Version})`;
    }
    lines.push(genCommentMarkdown(comment, indent, first));

    if (field.Type.name === "Array") {
      const indent2 = indent + indentStr.slice(0, indentStr.length / 2);
      const start = `${indent}${field.Name} [\n${indent2}[`;
      const end = `${indent2}]\n${indent}]`;
      const inside = genStructMarkdown(field, indent + indentStr);
      lines.push(start, inside, end);
    } else if (field.Type.name === "Struct" || field.Type.name === "StructPtr") {
      const start = `${indent}${field.Name} [`;
      const end = `${indent}]`;
      const inside = genStructMarkdown(field, indent + indentStr);
      lines.push(start, inside, end);
    } else {
      let s = initDefault(field);
      s = lstrip(s);
      lines.push(indent + s);
    }
    first = false;
  }
  return lines.join("\n");
}

// ---------------------------------------------------------------------------
// Templates
// ---------------------------------------------------------------------------

const tmplHTML = `<!doctype html>

<html>
<head>
<meta http-equiv="Content-Type" content="text/html; charset=utf-8" />
<title>Customizing SumatraPDF %VER%</title>
<style type="text/css">
body {
    font-size: 90%;
    background-color: #f5f5f5;
}

.desc {
    padding: 0px 10px 0px 10px;
}

.txt1 {
    /* bold doesn't look good in the fonts above */
    font-family: Monaco, 'DejaVu Sans Mono', 'Bitstream Vera Sans Mono', 'Lucida Console', monospace;
    font-size: 88%;
    color: #800; /* this is brown */
}

.txt2 {
    font-family: Verdana, Arial, sans-serif;
    font-family: serif;
    font-size: 90%;
    font-weight: bold;
    color: #800; /* this is brown */
}

.txt {
    font-family: serif;
    font-size: 95%;
    font-weight: bold;
    color: #800; /* this is brown */
    color: #000;
    background-color: #ececec;
    border: 1px solid #fff;
    border-radius: 10px;
    -webkit-border-radius: 10px;
    box-shadow: rgba(0, 0, 0, .15) 3px 3px 4px;
    -webkit-box-shadow: rgba(0, 0, 0, .15) 3px 3px 4px;
    padding: 10px 10px 10px 20px;
}

.cm {
    color: #800;   /* this is brown, a bit aggressive */
    color: #8c8c8c; /* this is gray */
    color: #555; /* this is darker gray */
    font-weight: normal;
}

</style>
</head>

<body>

<div class="desc">

<h2>Customizing SumatraPDF %VER%</h2>

<p>You can change the look and behavior of
<a href="https://www.sumatrapdfreader.org/">SumatraPDF</a>
by editing the file <code>SumatraPDF-settings.txt</code>. The file is stored in
<code>%LOCALAPPDATA%\\SumatraPDF</code> directory for the installed version or in the
same directory as <code>SumatraPDF.exe</code> executable for the portable version.</p>

<p>Use the menu item <code>Settings -> Advanced Settings...</code> to open the settings file
with your default text editor.</p>

<p>The file is in a simple text format. Below is an explanation of
what the different settings mean and what their default values are.</p>

<p>Highlighted settings can't be changed from the UI. Modifying other settings
directly in this file is not recommended.</p>

<p>If you add or remove lines with square brackets, <b>always add or remove the
brackets in pairs</b>. Otherwise you risk losing all the data that follows them.</p>

</div>

<pre class="txt">
%INSIDE%
</pre>

<div class="desc">
<h3 id="color">Syntax for color values</h3>

<p>
The syntax for colors is: <code>#rrggbb</code> or <code>#rrggbbaa</code>.</p>
<p>The components are hex values (ranging from 00 to FF) and stand for:
<ul>
  <li><code>rr</code> : red component</li>
  <li><code>gg</code> : green component</li>
  <li><code>bb</code> : blue component</li>
  <li><code>aa</code> : alpha (transparency) component</li>
  </ul>
For example #ff0000 means red color. You can use <a href="https://colorsphere.app/">Sphere</a> to pick a color.
</p>
</div>

</body>
</html>
`;

const tmplLangsHTML = `<!doctype html>

<html>
<head>
<meta http-equiv="Content-Type" content="text/html; charset=utf-8" />
<title>Languages supported by SumatraPDF %VER%</title>
<style type="text/css">
body {
    font-size: 90%;
    background-color: #f5f5f5;
}

.txt1 {
    /* bold doesn't look good in the fonts above */
    font-family: Monaco, 'DejaVu Sans Mono', 'Bitstream Vera Sans Mono', 'Lucida Console', monospace;
    font-size: 88%;
    color: #800; /* this is brown */
}

.txt2 {
    font-family: Verdana, Arial, sans-serif;
    font-family: serif;
    font-size: 90%;
    font-weight: bold;
    color: #800; /* this is brown */
}

.txt {
    font-family: serif;
    font-size: 95%;
    font-weight: bold;
    color: #800; /* this is brown */
    color: #000;
    background-color: #ececec;
}

.cm {
    color: #800;   /* this is brown, a bit aggressive */
    color: #8c8c8c; /* this is gray */
    color: #555; /* this is darker gray */
    font-weight: normal;
}
</style>
</head>

<body>

<h2>Languages supported by SumatraPDF %VER%</h2>

<p>Languages supported by SumatraPDF. You can use ISO code as a value
of <code>UiLanguage</code> setting in <a href="settings%VER_URL%">settings file</a>.
</p>

<p>Note: not all languages are fully translated. Help us <a href="http://www.apptranslator.org/app/SumatraPDF">translate SumatraPDF</a>.</p>

<table>
<tr><th>Language name</th><th>ISO code</th></tr>
%INSIDE%
</table>

</body>
</html>
`;

const tmplMarkdown = `Below is an explanation of what the different settings mean and what their default values are.

If you add or remove lines with square brackets, always add or remove the brackets in pairs. Otherwise you risk losing all the data that follows them.

\`\`\`
%INSIDE%
\`\`\`

## Syntax for color values

The syntax for colors is: \`#rrggbb\` or \`#aarrggbb\`.

The components are hex values (ranging from 00 to FF) and stand for:
- \`aa\` : alpha (opacity). \`00\` is fully transparent, \`FF\` is fully opaque, and \`7F\` is about 50% opaque
- \`rr\` : red component
- \`gg\` : green component
- \`bb\` : blue component

For example, \`#ff0000\` is opaque red, and \`#7fff0000\` is half-transparent red. \`#rrggbb\` (6 digits) is the same as \`#FFrrggbb\`. You can use [Sphere](https://colorsphere.app/) to pick a color. The same syntax applies to annotation colors too (\`Annotations.HighlightColor\`, underline, squiggly, strike-out).

`;

// ---------------------------------------------------------------------------
// Language list
// ---------------------------------------------------------------------------

const gLangs: string[][] = [
  ["af", "Afrikaans"],
  ["am", "Armenian (Հայերեն)"],
  ["ar", "Arabic (الْعَرَبيّة)"],
  ["az", "Azerbaijani (Azərbaycanca)"],
  ["bg", "Bulgarian (Български)"],
  ["bn", "Bengali (বাংলা)"],
  ["co", "Corsican (Corsu)"],
  ["br", "Portuguese - Brazil (Português)"],
  ["bs", "Bosnian (Bosanski)"],
  ["by", "Belarusian (Беларуская)"],
  ["ca", "Catalan (Català)"],
  ["ca-xv", "Catalan-Valencian (Català-Valencià)"],
  ["cn", "Chinese Simplified (简体中文)"],
  ["cy", "Welsh (Cymraeg)"],
  ["cz", "Czech (Čeština)"],
  ["de", "German (Deutsch)"],
  ["dk", "Danish (Dansk)"],
  ["el", "Greek (Ελληνικά)"],
  ["en", "English"],
  ["es", "Spanish (Español)"],
  ["et", "Estonian (Eesti)"],
  ["eu", "Basque (Euskara)"],
  ["fa", "Persian (فارسی)"],
  ["fi", "Finnish (Suomi)"],
  ["fr", "French (Français)"],
  ["fo", "Faroese (Føroyskt)"],
  ["fy-nl", "Frisian (Frysk)"],
  ["ga", "Irish (Gaeilge)"],
  ["gl", "Galician (Galego)"],
  ["he", "Hebrew (עברית)"],
  ["hi", "Hindi (हिंदी)"],
  ["hr", "Croatian (Hrvatski)"],
  ["hu", "Hungarian (Magyar)"],
  ["id", "Indonesian (Bahasa Indonesia)"],
  ["it", "Italian (Italiano)"],
  ["ja", "Japanese (日本語)"],
  ["jv", "Javanese (ꦧꦱꦗꦮ)"],
  ["ka", "Georgian (ქართული)"],
  ["kr", "Korean (한국어)"],
  ["ku", "Kurdish (كوردی)"],
  ["kw", "Cornish (Kernewek)"],
  ["lt", "Lithuanian (Lietuvių)"],
  ["lv", "Latvian (latviešu valoda)"],
  ["mk", "Macedonian (македонски)"],
  ["ml", "Malayalam (മലയാളം)"],
  ["mm", "Burmese (ဗမာ စာ)"],
  ["my", "Malaysian (Bahasa Melayu)"],
  ["ne", "Nepali (नेपाली)"],
  ["nl", "Dutch (Nederlands)"],
  ["nn", "Norwegian Neo-Norwegian (Norsk nynorsk)"],
  ["no", "Norwegian (Norsk)"],
  ["pa", "Punjabi (ਪੰਜਾਬੀ)"],
  ["pl", "Polish (Polski)"],
  ["pt", "Portuguese - Portugal (Português)"],
  ["ro", "Romanian (Română)"],
  ["ru", "Russian (Русский)"],
  ["sat", "Santali (ᱥᱟᱱᱛᱟᱲᱤ)"],
  ["si", "Sinhala (සිංහල)"],
  ["sk", "Slovak (Slovenčina)"],
  ["sl", "Slovenian (Slovenščina)"],
  ["sn", "Shona (Shona)"],
  ["sp-rs", "Serbian (Latin)"],
  ["sq", "Albanian (Shqip)"],
  ["sr-rs", "Serbian (Cyrillic)"],
  ["sv", "Swedish (Svenska)"],
  ["ta", "Tamil (தமிழ்)"],
  ["th", "Thai (ภาษาไทย)"],
  ["tl", "Tagalog (Tagalog)"],
  ["tr", "Turkish (Türkçe)"],
  ["tw", "Chinese Traditional (繁體中文)"],
  ["uk", "Ukrainian (Українська)"],
  ["uz", "Uzbek (O'zbek)"],
  ["vn", "Vietnamese (Việt Nam)"],
];

// ---------------------------------------------------------------------------
// Website update
// ---------------------------------------------------------------------------

function getWebsiteDir(): string {
  return join("..", "hack", "webapps", "sumatra-website");
}

async function getCurrentBranch(dir: string): Promise<string> {
  const out = await runCapture("git", ["branch"], dir);
  if (out.includes("(HEAD detached")) return "master";
  const lines = out.split("\n").map((l) => l.trim());
  for (const l of lines) {
    if (l.startsWith("* ")) return l.slice(2);
  }
  return "";
}

async function updateSumatraWebsite(): Promise<string> {
  let dir = resolve(getWebsiteDir());
  console.log(`sumatra website dir: '${dir}'`);
  if (!existsSync(dir)) {
    throw new Error(`directory for sumatra website '${dir}' doesn't exist`);
  }
  if (!(await isGitClean(dir))) {
    throw new Error(`github repository '${dir}' must be clean`);
  }
  const branch = await getCurrentBranch(dir);
  if (branch !== "master") {
    throw new Error(`github repository '${dir}' must be on master branch`);
  }
  await runLogged("git", ["pull"], dir);
  dir = join(dir, "www");
  if (!existsSync(dir)) {
    throw new Error(`directory for sumatra website '${dir}' doesn't exist`);
  }
  return dir;
}

// ---------------------------------------------------------------------------
// Main
// ---------------------------------------------------------------------------

export async function main(opts?: { formatOutput?: boolean }) {
  const timeStart = performance.now();
  const updateWebsite = process.argv.includes("-website");

  const ver = extractSumatraVersion();
  const verUrlized = ver.replaceAll(".", "-");

  const settingsFileName = `settings${verUrlized}.html`;
  const langsFileName = `langs${verUrlized}.html`;

  // Generate C header and its .cpp with the metadata
  const [header, cpp] = genSettingsStruct(settingsFileName);
  const settingsPath = join("src", "Settings.h");
  const settingsCppPath = join("src", "Settings.cpp");
  writeFileMust(settingsPath, header.replaceAll("\t", "    "));
  writeFileMust(settingsCppPath, cpp.replaceAll("\t", "    "));
  if (opts?.formatOutput !== false) {
    const rootDir = join(import.meta.dir, "..");
    await clangFormatFiles(rootDir, [settingsPath, settingsCppPath]);
  }
  console.log(`Wrote '${settingsPath}' and '${settingsCppPath}'`);

  // Generate settings markdown
  const mdPath = join(websiteDocsDir, "Advanced-options-settings.md");
  if (!existsSync(mdPath)) {
    console.log(`skipping settings markdown: '${mdPath}' missing (needs sumatra-website checkout)`);
  } else {
    const inside = genStructMarkdown(globalPrefsStruct, "");
    const mdContent = tmplMarkdown.replaceAll("%INSIDE%", inside);
    const existing = readFileSync(mdPath, "utf-8");
    const marker = "## Settings";
    const idx = existing.indexOf(marker);
    if (idx === -1) throw new Error(`marker '${marker}' not found in '${mdPath}'`);
    const prefix = existing.slice(0, idx + marker.length) + "\n\n";
    writeFileMust(mdPath, prefix + mdContent);
    console.log(`Wrote '${mdPath}'`);
  }

  if (updateWebsite) {
    const websiteDir = await updateSumatraWebsite();
    const websiteSettingsDir = join(websiteDir, "settings");

    // Generate settings HTML
    {
      const inside = genStructHTML(globalPrefsStruct, "");
      let html = tmplHTML.replaceAll("%INSIDE%", inside);
      html = html.replaceAll("%VER%", ver);
      html = html.replaceAll("langs.html", langsFileName);
      const path = join(websiteSettingsDir, settingsFileName);
      writeFileMust(path, html);
      console.log(`Wrote '${path}'`);
    }

    // Generate langs HTML
    {
      const langs = gLangs.map((el) => ({ name: el[1], code: el[0] }));
      langs.sort((a, b) => a.name.localeCompare(b.name));
      const rows = langs.map((l) => `<tr><td>${l.name}</td><td>${l.code}</td></tr>`);
      const inside = rows.join("\n");
      let html = tmplLangsHTML.replaceAll("%INSIDE%", inside);
      html = html.replaceAll("%VER%", ver);
      html = html.replaceAll("%VER_URL%", verUrlized);
      html = html.replaceAll("settings.html", settingsFileName);
      html = html.replaceAll("\n", "\r\n");
      const path = join(websiteSettingsDir, langsFileName);
      writeFileMust(path, html);
    }

    console.log("!!!!!! checkin sumatra website repo!!!!");
  }

  const elapsed = ((performance.now() - timeStart) / 1000).toFixed(1);
  console.log(`gen-settings finished in ${elapsed}s`);
}

if (import.meta.main) {
  await main();
}
