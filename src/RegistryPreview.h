/* Copyright 2022 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

#define kLegacyPdfPreviewClsid "{3D3B1846-CC43-42AE-BFF9-D914083C2BA3}"
#define kLegacyXpsPreviewClsid "{D427A82C-6545-4FBE-8E87-030EDB3BE46D}"
#define kLegacyDjVuPreviewClsid "{6689D0D4-1E9C-400A-8BCA-FA6C56B2C3B5}"
#define kLegacyEpubPreviewClsid "{80C4E4B1-2B0F-40D5-95AF-BE7B57FEA4F9}"
#define kLegacyFb2PreviewClsid "{D5878036-E863-403E-A62C-7B9C7453336A}"
#define kLegacyMobiPreviewClsid "{42CA907E-BDF5-4A75-994A-E1AEC8A10954}"
#define kLegacyCbxPreviewClsid "{C29D3E2B-8FF6-4033-A4E8-54221D859D74}"
#define kLegacyTgaPreviewClsid "{CB1D63A6-FE5E-4DED-BEA5-3F6AF1A70D08}"
#define kLegacyOfdPreviewClsid "{2E2D1999-4830-4C98-A584-99886AA68D41}"

#if defined(SOLOKPDF_PDFIUM) || defined(SOLOKPDF_SHELL)
#define kPdfPreviewClsid "{981F96FC-E1F5-4203-802E-8D4CA3AF9530}"
#define kXpsPreviewClsid "{0148210D-36EE-4B59-89EB-E4A49BB631AA}"
#define kDjVuPreviewClsid "{4F790865-10B4-4362-A510-0975ECE0771B}"
#define kEpubPreviewClsid "{03A1A47C-1CCD-44EF-821E-91AFEA1E1BD2}"
#define kFb2PreviewClsid "{7CE002B3-E2F8-48E4-B7DA-48C7A6C4CD87}"
#define kMobiPreviewClsid "{08D68C54-C39F-4126-AB88-F0176022B8A6}"
#define kCbxPreviewClsid "{04EB7700-AE95-4843-AFE5-35C2D2160BB0}"
#define kTgaPreviewClsid "{B1E3F6E7-997B-4751-9622-5C46EC9C896E}"
#define kOfdPreviewClsid "{2142198A-1A72-447A-9999-94FE53DF8380}"
#else
#define kPdfPreviewClsid kLegacyPdfPreviewClsid
#define kXpsPreviewClsid kLegacyXpsPreviewClsid
#define kDjVuPreviewClsid kLegacyDjVuPreviewClsid
#define kEpubPreviewClsid kLegacyEpubPreviewClsid
#define kFb2PreviewClsid kLegacyFb2PreviewClsid
#define kMobiPreviewClsid kLegacyMobiPreviewClsid
#define kCbxPreviewClsid kLegacyCbxPreviewClsid
#define kTgaPreviewClsid kLegacyTgaPreviewClsid
#define kOfdPreviewClsid kLegacyOfdPreviewClsid
#endif

// Explorer handlers of PdfPreview.dll, a bit per extension (see gPreviewers)
struct PreviewHandlers {
    u32 preview = 0;
    u32 thumbnails = 0;
};

constexpr u32 kAllPreviewExts = 0xffffffff;

enum class ShellHandlerChoice;
#if defined(SOLOKPDF_PDFIUM) || defined(SOLOKPDF_SHELL)
bool InstallPreviewDll(Str dllPath, bool allUsers, PreviewHandlers which, ShellHandlerChoice choice,
                       Str previousDll = {}, Str retiringMachineDll = {});
bool UninstallPreviewDll(Str dllPath, HKEY root, PreviewHandlers keep = {}, Str updatedDll = {});
PreviewHandlers GetOwnedPreviewHandlers(Str dllPath, HKEY root);
#else
bool InstallPreviewDll(Str dllPath, bool allUsers, PreviewHandlers which);
bool UninstallPreviewDll();
PreviewHandlers GetOurPreviewHandlers();
PreviewHandlers GetForeignPreviewHandlers();
#endif
void DisablePreviewInstallExts(Str cmdLine);
bool IsPreviewInstalled();

// opt-in file logging for the preview handler (PdfPreview.dll), controlled by a
// registry value so it can be toggled (via CmdTogglePdfPreviewLogging) without a
// rebuild. Files are written to the per-build data dir (keyed on the sibling
// SumatraPDF.exe's sha1) so they land next to the app's other logs/crash info.
#define kPdfPreviewLogPrefix "pdfpreview.log."

bool IsPdfPreviewLoggingEnabled();
void SetPdfPreviewLoggingEnabled(bool enable);
TempStr GetPdfPreviewLogDirTemp();
void StartPdfPreviewLoggingIfEnabled();
