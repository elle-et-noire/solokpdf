/* Copyright 2022 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

enum class FileType : u8;
struct Annotation;
enum class AnnotationType;
struct PasswordUI;
struct FileArgs;
struct AnnotCreateArgs;
struct PropValue;
struct djvu_text_zone;
struct DarkModeProfile;
struct PageLayout;

struct PdfRenderSource {
    void* user;
    u32 size;
    int (*read)(void* user, u32 offset, u8* data, u32 count);
    void* cancelData;
    bool (*isCanceled)(void* user);
};

enum class PdfRenderRoute {
    Unchecked,
    Pdfium,
    Mupdf,
    Failed,
};

struct PdfRenderProbe;
struct PdfPageGeometry;
struct PdfRenderCheck {
    PdfRenderRoute route = PdfRenderRoute::Failed;
    bool scannedContents = false;
};

PdfRenderProbe* NewPdfRenderProbe(const PdfRenderSource& source, Str password);
void DeletePdfRenderProbe(PdfRenderProbe* probe);
void TrimPdfRenderProbe(PdfRenderProbe* probe);
PdfRenderCheck PdfPageRenderRouteMupdf(PdfRenderProbe* probe, const PdfRenderSource& source, int pageNo);
int PdfOpenActionPageMupdf(PdfRenderProbe* probe, PageLayout* layout);
void PdfPageGeometryMupdf(PdfRenderProbe* probe, int pageCount, Vec<PdfPageGeometry>& out);
enum class PdfThemeLayout {
    Incremental,
    Rewritten,
};

enum class PdfThemeStatus {
    Failed,
    Empty,
    Ready,
};

struct PdfThemeSnapshot {
    Str data;
    PdfThemeLayout layout = PdfThemeLayout::Incremental;
    PdfThemeStatus status = PdfThemeStatus::Failed;
};

PdfThemeSnapshot PdfThemePageMupdf(const PdfRenderSource& source, Str password, int pageNo,
                                   const DarkModeProfile& profile);
enum class PdfRenderParts {
    Contents,
    ContentsAndAnnotations,
};

enum class PdfRenderAntialias {
    Enabled,
    Disabled,
};

bool PdfRenderMupdf(PdfRenderProbe* probe, const PdfRenderSource& source, Str password, int pageNo, const float m[6],
                    Pixmap* pixmap, const DarkModeProfile* profile, PdfRenderParts parts, RenderTarget target,
                    PdfRenderAntialias antialias);

bool IsEngineDjVuSupportedFileType(FileType kind);
EngineBase* CreateEngineDjvuDecFromFile(Str path);
EngineBase* CreateEngineDjvuDecFromData(Str data);
int EngineDjvuDecPageDpi(EngineBase* engine, int pageNo);
PageText DjvuZonesToPageText(djvu_text_zone* root, float dpiF);
extern bool gMemoryMapLargeFiles;

EngineBase* CreateEngineEpubFromFile(Str fileName);
EngineBase* CreateEngineEpubFromData(Str data);
EngineBase* CreateEngineFb2FromFile(Str fileName);
EngineBase* CreateEngineFb2FromData(Str data);
EngineBase* CreateEngineMobiFromFile(Str fileName);
EngineBase* CreateEngineMobiFromData(Str data);
Str ExtractPdfFromPrintReplicaFile(Str path);
Str ExtractPdfFromPrintReplicaData(Str data);
EngineBase* CreateEnginePdbFromFile(Str fileName);
EngineBase* CreateEngineChmFromFile(Str fileName);
EngineBase* CreateEngineHtmlFromFile(Str fileName);

void SetDefaultEbookFont(Str name, float size);
void SetDefaultChmFont(Str name);
// Reject characters that would break out of a quoted CSS font-family value.
inline bool IsSafeEbookFontName(Str name) {
    if (len(name) == 0) {
        return false;
    }
    for (int i = 0; i < len(name); i++) {
        unsigned char c = (unsigned char)name.s[i];
        if (c < 32 || c == '"' || c == '\'' || c == ';' || c == '{' || c == '}' || c == '\\') {
            return false;
        }
    }
    return true;
}
// Drop one matching pair of wrapping ' or " quotes, then check IsSafeEbookFontName.
inline Str EbookFontNameFromSetting(Str name) {
    int n = len(name);
    if (n >= 2) {
        char q = name.s[0];
        if ((q == '"' || q == '\'') && name.s[n - 1] == q) {
            name = Str(name.s + 1, n - 2);
        }
    }
    if (!IsSafeEbookFontName(name)) {
        return {};
    }
    return name;
}
void EngineEbookCleanup();

// the ebook font this reflowable document asked for and we couldn't load, so
// the text came out in the default font; null if that didn't happen (#4600)
Str EngineEbookFontUnavailable(EngineBase* engine);

// the user CSS generated from ebook settings (font family + line height), so
// the Ebook Settings dialog can show exactly what the engine will apply
TempStr EbookGeneratedCssTemp(Str fontName, const Vec<float>* margin, float lineSpacing, int displayDPI);

/* EngineImages.cpp */

// how many leading bytes of an image file are enough, in practice, to parse the
// image size out of its header (JPEG SOF can sit past EXIF / ICC segments)
constexpr int kImageSizeFromDataPartialSize = 64 * 1024;

bool IsEngineImageSupportedFileType(FileType);
EngineBase* CreateEngineImageFromFile(Str path);
EngineBase* CreateEngineImageFromData(Str data);

bool IsEngineImageDirSupportedFile(Str fileName, bool sniff = false);
EngineBase* CreateEngineImageDirFromFile(Str fileName);

bool IsEngineCbxSupportedFileType(FileType kind);
EngineBase* CreateEngineCbxFromFile(Str path, PasswordUI* pwdUI = nullptr, FileType hintType = FileType::Unknown,
                                    Str realPath = {});
EngineBase* CreateEngineCbxFromData(Str data);
bool EngineCbxHasComicInfoToc(EngineBase*);

bool IsEngineImages(EngineBase*);
void EngineImagesGetImageProperties(EngineBase*, int pageNo, Vec<PropValue>& propsOut);
bool EngineImagesGetPageFileInfo(EngineBase*, int pageNo, TempStr* nameOut, i64* sizeOut);
// Non-owning raw image bytes for a page (valid until engine is destroyed). Empty if
// not an image-collection engine or the page has no extractable file data.
Str EngineImagesGetImageData(EngineBase*, int pageNo);

/* EngineMupdf.cpp */

using ShowErrorCb = Func1<Str>;

bool IsEngineMupdfSupportedFileType(FileType);
int EngineMupdfCount();
EngineBase* CreateEngineMupdfFromFile(Str path, FileType kind, int displayDPI, PasswordUI* pwdUI = nullptr);

// an engine that converts its document to a PDF file and renders that (CAJ, DVI)
class EngineCachedPdf : public EnginePdfProxy {
  public:
    EngineBase* Clone() override;
    bool SaveFileAs(Str dstPath) override;

  protected:
    Str cachedPdf;

    ~EngineCachedPdf() override;
    virtual EngineCachedPdf* NewEmpty() = 0;
    bool OpenCachedPdf(Str pdfPath);
};
EngineBase* CreateEngineMupdfFromData(Str data, Str nameHint, PasswordUI* pwdUI, const EngineBase* source = nullptr);
#if OS_WIN && defined(SOLOKPDF_PDFIUM) && !defined(SUMATRA_NG)
namespace file {
struct Version;
}
EngineBase* CreateEngineMupdfFromHandle(HANDLE file, Str path, PasswordUI* pwdUI, const file::Version&);
struct PdfImagePlacement {
    QuadF corners;
    SizeF tolerance;

    bool Matches(QuadF) const;
};
IPageElement* EngineMupdfImageOccurrence(EngineBase*, int pageNo, const PdfImagePlacement&, int occurrence, int count);
#endif
bool EngineMupdfDrawAnnotations(EngineBase* engine, int pageNo, const float m[6], Pixmap* pixmap, RenderTarget target,
                                const DarkModeProfile* profile, AbortCookie* cookie);
AbortCookie* NewMupdfAbortCookie();
Str LoadEmbeddedPDFFile(Str path);
TempStr ParseEmbeddedStreamNumber(Str path, int* streamNoOut);
Annotation* EngineMupdfCreateAnnotation(EngineBase*, int pageNo, PointF pos, AnnotCreateArgs* args);
void EngineMupdfGetLoadedAnnotations(EngineBase*, Vec<Annotation*>&);
bool EngineMupdfTryGetLoadedAnnotations(EngineBase*, Vec<Annotation*>&);
bool EngineMupdfVisitAnnots(EngineBase*, const Func1<Vec<Annotation*>*>&);
bool EngineMupdfAnnotsLoadDone(EngineBase*);
void EngineMupdfStartLoadAllAnnotations(EngineBase*, const Vec<int>& firstPages, u64 loadId, const Func1<u64>&);
void EngineMupdfCancelLoadAllAnnotations(EngineBase*);
bool EngineMupdfApplyRedactions(EngineBase*, Vec<Annotation*>& deletedOut, Vec<int>& failedPages);
bool EngineMupdfPageRedacted(EngineBase*, int pageNo);
EngineBase* EngineMupdfRedactedEngine(EngineBase*);
#if OS_WIN && defined(SOLOKPDF_PDFIUM) && !defined(SUMATRA_NG)
EngineBase* EngineMupdfCopyForPrint(EngineBase*);
EngineBase* EngineMupdfPrintSource(EngineBase*);
#endif
enum class MupdfLock {
    Doc,
    Pages,
    Render
};
bool EngineMupdfHoldLock(EngineBase*, MupdfLock, int ms);
void SetMupdfEditWaitHook(void (*hook)(EngineBase*));
bool EngineMupdfBeginOperation(EngineBase*, const char* name);
void EngineMupdfEndOperation(EngineBase*);
enum class UndoDir {
    Undo,
    Redo
};
bool EngineCanUndoRedo(EngineBase*, UndoDir, EngineWait);
bool EngineUndoRedo(EngineBase*, UndoDir, Vec<Annotation*>& removedOut);
void EngineMupdfRefreshModifiedState(EngineBase*);
// a PDF EngineMupdfMergePdfs() reads pages from
struct PdfMergeSource {
    Str path;
    Str password;
};
// page pageNo (1-based) of source src
struct PdfMergePage {
    int src = 0;
    int pageNo = 0;
    // degrees clockwise, on top of the page's own /Rotate
    int rotation = 0;
};
enum class PdfMergeResult {
    Failed,
    Saved,
    NeedsEncryptedBase,
};
PdfMergeResult EngineMupdfMergePdfs(const Vec<PdfMergeSource>& srcs, const Vec<PdfMergePage>& pages, Str destPath);

bool EngineMupdfIsPdf(EngineBase* engine);
bool EngineMupdfIsEncrypted(EngineBase* engine);
bool EngineMupdfHeadingTocPending(EngineBase* engine);
TocTree* EngineMupdfGetHeadingToc(EngineBase* engine);
// IfEnabled: only when the AutoGenerateTOC setting is on; Always: on demand
enum class HeadingTocStart {
    IfEnabled,
    Always
};
void EngineMupdfStartHeadingToc(EngineBase* engine, const Func0& onDone, HeadingTocStart start);
void EngineMupdfCancelHeadingToc(EngineBase* engine);
TempStr EngineMupdfToolPasswordTemp(EngineBase* engine, Str srcPath);
#if OS_WIN && defined(SOLOKPDF_PDFIUM) && !defined(SUMATRA_NG)
bool MatchEncryptedToolInput(EngineBase*, Str source, Str copy, TempStr& password);
#endif
bool EngineMupdfSaveUpdated(EngineBase* engine, Str path, const ShowErrorCb& showErrorFunc);
bool EngineMupdfCanSave(EngineBase* engine);
bool EngineMupdfSaveCopy(EngineBase* engine, Str path, TempStr* password = nullptr);
bool EngineMupdfSaveCropped(EngineBase* engine, Str path, const Vec<RectF>& cropBoxes);

// digitally signing a PDF (SignDocumentDialog.cpp drives this)
// appearance flag bits match mupdf's PDF_SIGNATURE_SHOW_* (logo is never used)
constexpr int kPdfSignShowLabels = 1;
constexpr int kPdfSignShowDN = 2;
constexpr int kPdfSignShowDate = 4;
constexpr int kPdfSignShowTextName = 8;
constexpr int kPdfSignShowGraphicName = 16;
constexpr int kPdfSignDefaultAppearance =
    kPdfSignShowLabels | kPdfSignShowDN | kPdfSignShowDate | kPdfSignShowTextName | kPdfSignShowGraphicName;

struct PdfSignArgs {
    Str certPath;             // .pfx / .p12 holding the certificate + private key
    Str certPassword;         // password protecting it, may be empty
    Str certThumbprint;       // SHA-1 of a CurrentUser\MY cert; if set, used instead of certPath
    Str reason;               // optional, shown in the signature
    Str location;             // optional, shown in the signature
    Str fieldName;            // existing unsigned signature field to fill in
    int pageNo = 1;           // page for a new field, when fieldName is empty
    RectF rect;               // where the new field goes; empty uses mupdf's default box
    int appearanceFlags = -1; // -1 = kPdfSignDefaultAppearance
    Str imagePath;            // optional PNG/JPEG drawn on the left of the appearance
    // 0: approval signature; else a certifying signature with this DocMDP
    // permission (kPdfCertify*), which must be the document's first signature
    int certifyLevel = 0;
    // the field's /Lock /Action /All: form fields can't change after signing
    bool lockFields = false;
    // PDF 2.0 "lock document after signing": /Lock /P 1 and /P 1 in the
    // FieldMDP transform; the last signer's counterpart of certifying
    bool lockDocument = false;
};

// DocMDP /P: what a certified document still allows
constexpr int kPdfCertifyNoChanges = 1;
constexpr int kPdfCertifyFormsAndSigning = 2;
constexpr int kPdfCertifyFormsSigningAndAnnots = 3;

void EngineMupdfGetUnsignedSignatureFields(EngineBase*, StrVec& names, Vec<int>& pageNos);
int EngineMupdfCountSignedSignatures(EngineBase*);
bool EngineHasPdfSignatures(EngineBase*);
bool EngineMupdfHasOfdSignatures(EngineBase*);
bool EngineMupdfIsOfd(EngineBase*);
bool EngineMupdfSaveAsPdf(EngineBase*, Str destPath);
bool EngineMupdfExtractPagesToPdf(EngineBase*, const Vec<int>& pages, Str destPath);
bool IsUnsignedSignatureWidget(Annotation*, TempStr* fieldNameOut);
bool EngineMupdfSignDocument(EngineBase*, const PdfSignArgs&, Str* errOut);
void ListWindowsSigningCertificates(StrVec& thumbprints, StrVec& labels);

enum class SigVerdict {
    ValidQualified,
    Valid,
    Unknown,
    Invalid,
};
// one signature, for showing without going back to the engine
struct PdfSigEntry {
    SigVerdict verdict = SigVerdict::Unknown;
    bool isDocTimestamp = false;
    int pageNo = 0;
    // in page coordinates; empty for a signature that isn't visible
    RectF rect;
    Str signer;
    Str status;
    // the lines of details that say why that's the status
    Str validity;
    Str details;
    Str certDer;
    ~PdfSigEntry();
};
struct PdfSigSummary {
    // not counting document timestamps
    int nSigned = 0;
    int nQualified = 0;
    bool anyInvalid = false;
    bool anyUnknown = false;
};
struct PdfSigResult {
    PdfSigSummary sum;
    Vec<PdfSigEntry*> entries;
    // closed for this tab
    bool barDismissed = false;
    ~PdfSigResult();
};

#if OS_WIN
struct EutlLookup;
void SetEutlLookup(const EutlLookup* lookup);
EngineBase* EngineMupdfSignatureSource(EngineBase*);
void EngineMupdfFetchRevocation(EngineBase* engine);
PdfSigResult* EngineMupdfCheckSignatures(EngineBase* engine, const Vec<Str>* trustedCerts = nullptr);
struct PdfSigCert {
    PdfSigCert* next = nullptr;
    Str label;
    Str der;
    ~PdfSigCert();
};
PdfSigCert* EngineMupdfGetSignatureCerts(EngineBase*);
void FreePdfSigCerts(PdfSigCert*);
#endif
IPageElement* EngineMupdfElementAtPosWait(EngineBase* engine, int pageNo, PointF pt);
bool EngineMupdfGetPageWidgets(EngineBase*, int pageNo, Vec<Annotation*>& out);
// Tab or Shift+Tab between form fields
enum class FieldStep {
    Next,
    Prev
};
AnnotationAt EngineAdjacentWidget(EngineBase*, Annotation* cur, FieldStep, EngineWait);
#if defined(SUMATRA_NG)
Annotation* EngineMupdfGetAdjacentWidget(EngineBase*, Annotation* cur, bool forward);
#endif
void EngineMupdfGetFormFieldHighlightRects(EngineBase*, int pageNo, Annotation* skip, Vec<RectF>& out);
void EngineMupdfSetDisableJavaScript(bool disable);
bool MupdfJavaScriptEnabled();
void EngineMupdfStopJs(EngineBase* engine);
void EngineMupdfRebuildAnnotTips(EngineBase* engine);
float EngineMupdfSetEbookLayoutAspect(float dyOverDx);
void EngineMupdfSetAllowExternalImages(bool allow);
void EngineMupdfSetAutoHeadingToc(bool enable);
enum class AnnotAuthorVisibility {
    Hide,
    Show
};
void EngineMupdfSetAnnotAuthorInTooltip(AnnotAuthorVisibility);
bool AnnotAuthorInTooltip();
void EngineMupdfToggleCadEnhance(EngineBase* engine);
void EngineMupdfDetectCad(EngineBase* engine);
bool EngineMupdfCadEnhanceActive(EngineBase* engine);
void EngineMupdfInvalidateDarkMode(EngineBase* engine);

// a row in the Layers sidebar view: a layer (optional content group) to turn on
// or off, or a label grouping the layers under it
enum class PdfLayerKind : u8 {
    Label,
    Checkbox,
    Radio
};
struct PdfLayerRow {
    Str text; // owned
    int depth = 0;
    PdfLayerKind kind = PdfLayerKind::Checkbox;
    bool on = false;
    bool locked = false;
    ~PdfLayerRow() { str::Free(text); }
};
bool EngineMupdfHasLayers(EngineBase*);
void EngineMupdfGetLayerRows(EngineBase*, Vec<PdfLayerRow*>& out);
bool EngineMupdfToggleLayerRow(EngineBase*, int row);
TempStr EngineMupdfChangedLayerStatesTemp(EngineBase*);
bool EngineMupdfResetLayerStates(EngineBase*);
bool EngineMupdfPagePathPoints(EngineBase*, Location, Vec<PointF>& out);
Str EngineMupdfImageAsPng(EngineBase*, int pageNo, int imageIdx);
bool EngineMupdfReplaceImage(EngineBase*, int pageNo, int imageIdx, Str imageData);
void EngineMupdfSetLayerStates(EngineBase*, Str states);
Str EngineMupdfLoadAttachment(EngineBase*, int attachmentNo);
TocTree* EngineMupdfAttachmentToc(EngineBase*);
void EngineMupdfAttachmentLinks(EngineBase*, int pageNo, Vec<IPageElement*>& out);
Str EngineMupdfLoadAnnotAttachment(EngineBase*, int objNum);
Str EngineMupdfLoadEmbedded(EngineBase*, PageDestination*);
TempStr EngineMupdfGetPdfInfo(Str path, Str password);
TempStr EngineMupdfGetPdfOutline(Str path);
int EngineMupdfEbookToPdf(Str srcPath, Str dstPath, float pageDx, float pageDy, float fontSize);
#if !OS_WIN
struct Pixmap;
struct IPageElement;
Pixmap* EngineMupdfPageImagePixmap(EngineBase*, IPageElement*);
#endif

bool IsEnginePsAvailable();
bool IsEnginePsSupportedFileType(FileType);
EngineBase* CreateEnginePsFromFile(Str fileName);
TempStr GetGhostscriptPathTemp();

bool IsEngineDviAvailable();
bool IsEngineDviSupportedFileType(FileType);
EngineBase* CreateEngineDviFromFile(Str fileName);
void DeleteStaleDviCache();

/* EngineCaj.cpp */
enum class CajError {
    None,
    NoConverter,
    DownloadFailed,
    ConverterDidNotRun,
    ConversionFailed,
    TimedOut,
};

bool IsEngineCajAvailable();
bool IsEngineCajSupportedFileType(FileType);
CajError GetCajError(Str path, u32* codeOut);
bool ConvertCajToPdf(Str src, Str dst);
EngineBase* CreateEngineCajFromFile(Str fileName, PasswordUI* pwdUI);
void DeleteStaleCajCache();

bool IsSupportedFileType(FileType kind, bool enableEngineEbooks);

EngineBase* CreateEngineFromFile(Str filePath, PasswordUI* pwdUI, bool enableChmEngine);
EngineBase* CreateEngineFromData(Str data, Str nameHint, PasswordUI* pwdUI);
#if IS_DEBUG
TempStr TestCbxCacheCopyTemp(Str path, Str signal);
#endif

bool IsOpenCachePath(Str path);
TempStr MaybeCopyEphemeralHostFile(Str path);
void DeleteOpenCacheCopy(Str path);
bool IsTemporaryFile(Str path);
TempStr TemporaryFileDestDirTemp();
TempStr TemporaryFileCopyPathTemp(Str src, Str dir, bool* reuse);
TempStr CopyTemporaryFileTo(Str src, Str dir);
TempStr MaybeAutoCopyTemporaryFile(Str path);

bool EngineSupportsAnnotations(EngineBase*);
bool IsPdfPageEngine(Kind kind);
bool LinkContainsPoint(IPageElement* el, PointF pt);
bool EngineGetAnnotations(EngineBase*, Vec<Annotation*>&);
bool EngineHasUnsavedAnnotations(EngineBase*);
bool EngineHasRedactMarks(EngineBase*);
bool EngineHasRedactMarksNoWait(EngineBase*);
bool EngineHasUserRedactMarks(EngineBase*);
AnnotationAt EngineAnnotationAtPos(EngineBase*, int pageNo, PointF pos, float padding, Annotation*, EngineWait);
AnnotationAt EngineWidgetAtPos(EngineBase*, int pageNo, PointF pos, EngineWait);
