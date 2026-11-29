/* Copyright 2022 the SumatraPDF project authors (see AUTHORS file).
   License: GPLv3 */

#define kLegacyPdfFilterClsid "{55808EA8-81FE-43c6-AAE8-1D8149F941D3}"
#define kLegacyPdfFilterHandler "{26CA6565-F22A-4f5e-B688-0AD051D56E96}"
#define kLegacyTexFilterClsid "{AF57F784-ED93-4f2c-8C1D-CCDCB6E27CA6}"
#define kLegacyTexFilterHandler "{3FAB27F8-08EC-4b9e-9EEE-181A6E846B8D}"
#define kLegacyEpubFilterClsid "{FE4C7847-4260-43e3-A449-08ED76009F94}"
#define kLegacyEpubFilterHandler "{FF68D1A0-DA54-4fbf-A406-06CFDB764CA9}"

#if defined(SOLOKPDF_PDFIUM) || defined(SOLOKPDF_SHELL)
#define kPdfFilterClsid "{BF378491-D810-4F17-8F51-22CCE9D715E4}"
#define kPdfFilterHandler "{5532312D-9096-4076-964A-84389B71227C}"
#define kTexFilterClsid "{ADECBF93-05D6-442E-AAB5-4C57981EB525}"
#define kTexFilterHandler "{F56FADCB-0CB5-4E11-8150-99A6A083565F}"
#define kEpubFilterClsid "{4D59095F-01B2-4418-B91C-7E3874BD2A1D}"
#define kEpubFilterHandler "{FB8B3CED-167E-4E64-B292-85661AFA2828}"
#else
#define kPdfFilterClsid kLegacyPdfFilterClsid
#define kPdfFilterHandler kLegacyPdfFilterHandler
#define kTexFilterClsid kLegacyTexFilterClsid
#define kTexFilterHandler kLegacyTexFilterHandler
#define kEpubFilterClsid kLegacyEpubFilterClsid
#define kEpubFilterHandler kLegacyEpubFilterHandler
#endif

enum class ShellHandlerChoice;
#if defined(SOLOKPDF_PDFIUM) || defined(SOLOKPDF_SHELL)
bool InstallSearchFilter(Str dllPath, bool allUsers, ShellHandlerChoice choice, Str previousDll = {},
                         Str retiringMachineDll = {});
bool UninstallSearchFilter(Str dllPath, HKEY root, bool keep = false);
bool IsOwnedSearchFilter(Str dllPath, HKEY root);
#else
bool InstallSearchFilter(Str dllPath, bool allUsers);
bool UninstallSearchFilter();
#endif
bool IsSearchFilterInstalled();
