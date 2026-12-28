/* Copyright 2022 the SumatraPDF project authors (see AUTHORS file).
   License: Simplified BSD (see COPYING.BSD) */

// those are defined in SumatraConfig.cpp
// those are set based on various pre-processor defines
// but we prefer to use variables. this way ensure
// the code compiles
extern bool gIsDebugBuild;
extern bool gIsAsanBuild;
extern bool gIsPreReleaseBuild;
extern bool gIsStoreBuild;
extern bool gDisableDocumentRestrictions;
// set by -for-testing cmd-line flag, used for ad-hoc testing by humans
// or agents. Always starts a new instance, doesn't restore a session and
// doesn't save settings
extern bool gForTesting;
TempStr BuiltOnDate();
extern Str currentVersion; // e.g. "3.2.1138"
extern Str gitCommidId;

#if defined(SOLOKPDF_PDFIUM)
#define kSolokRepoUrl "https://github.com/elle-et-noire/solokpdf"
#define kSourceRepoUrl kSolokRepoUrl
#define kSolokBlobUrl kSolokRepoUrl "/blob/solokpdf-dev/"
#define kSolokManualUrl kSolokBlobUrl "docs/solokpdf/manual/"
constexpr const char* kExeName = "SolokPDF.exe";
constexpr bool kUseSystemPrintDialog = true;
constexpr bool kHasChatVimEditing = true;
#else
#define kSourceRepoUrl "https://github.com/sumatrapdfreader/sumatrapdf"
constexpr const char* kExeName = "SumatraPDF.exe";
constexpr bool kUseSystemPrintDialog = false;
constexpr bool kHasChatVimEditing = false;
#endif

int GetAppIconID();
