/* Copyright 2022 the SumatraPDF project authors (see AUTHORS file).
   License: Simplified BSD (see COPYING.BSD) */

#include "base/Base.h"

#if OS_WIN

#include <wincrypt.h>
#include <wintrust.h>
#include <softpub.h>

#include "base/File.h"
#include "base/Crypto.h"

#ifndef DWORD_MAX
constexpr DWORD DWORD_MAX = 0xffffffffUL;
#endif

// TODO: could use CryptoNG available starting in Vista
static NO_INLINE void CalcDigestWin(Str d, u8* digest, DWORD digestSize, const WCHAR* provider, DWORD type,
                                    ALG_ID alg) {
    const void* data = d.s;
    int dataSize = d.len;
    HCRYPTPROV hProv = 0;
    HCRYPTHASH hHash = 0;
    BOOL ok = CryptAcquireContextW(&hProv, nullptr, provider, type, CRYPT_VERIFYCONTEXT);
    ReportIf(!ok);
    ok = CryptCreateHash(hProv, alg, 0, 0, &hHash);
    ReportIf(!ok);

    // Hash in DWORD-sized chunks when the payload is larger than DWORD_MAX
    // (only possible with size_t-sized lengths; our API uses int).
    const BYTE* p = (const BYTE*)data;
    size_t remaining = (size_t)(dataSize < 0 ? 0 : dataSize);
    while (remaining > (size_t)DWORD_MAX) {
        ok = CryptHashData(hHash, p, DWORD_MAX, 0);
        ReportIf(!ok);
        p += DWORD_MAX;
        remaining -= (size_t)DWORD_MAX;
    }
    ok = CryptHashData(hHash, p, (DWORD)remaining, 0);
    ReportIf(!ok);

    DWORD hashLen = 0;
    DWORD argSize = sizeof(DWORD);
    ok = CryptGetHashParam(hHash, HP_HASHSIZE, (BYTE*)&hashLen, &argSize, 0);
    ReportIf(sizeof(DWORD) != argSize);
    ReportIf(!ok);
    if (digestSize != hashLen) {
        ReportIf(digestSize != hashLen);
    }
    ok = CryptGetHashParam(hHash, HP_HASHVAL, digest, &hashLen, 0);
    ReportIf(!ok);
    ReportIf(digestSize != hashLen);
    CryptDestroyHash(hHash);
    CryptReleaseContext(hProv, 0);
}

void CalcMD5Digest(Str data, u8 digest[16]) {
    CalcDigestWin(data, digest, 16, MS_DEF_PROV, PROV_RSA_FULL, CALG_MD5);
}

void CalcSHA1Digest(Str data, u8 digest[20]) {
    CalcDigestWin(data, digest, 20, MS_DEF_PROV, PROV_RSA_FULL, CALG_SHA1);
}

void CalcSHA2Digest(Str data, u8 digest[32]) {
    CalcDigestWin(data, digest, 32, MS_ENH_RSA_AES_PROV, PROV_RSA_AES, CALG_SHA_256);
}

constexpr u32 kFileDigestChunk = 256 * 1024;

// SHA-256 of a file read in chunks: a document may not fit in memory.
bool CalcSHA2DigestOfFile(Str path, u8 digest[32]) {
    file::FileHandle f = file::OpenReadOnly(path);
    if (f == file::kInvalidFileHandle) {
        return false;
    }
    defer {
        file::Close(f);
    };
    return CalcSHA2DigestOfFile(f, digest);
}

bool CalcSHA2DigestOfFile(HANDLE f, u8 digest[32], HANDLE cancel) {
    LARGE_INTEGER size{};
    HCRYPTPROV hProv = 0;
    if (!GetFileSizeEx(f, &size) ||
        !CryptAcquireContextW(&hProv, nullptr, MS_ENH_RSA_AES_PROV, PROV_RSA_AES, CRYPT_VERIFYCONTEXT)) {
        return false;
    }
    defer {
        CryptReleaseContext(hProv, 0);
    };
    HCRYPTHASH hHash = 0;
    if (!CryptCreateHash(hProv, CALG_SHA_256, 0, 0, &hHash)) {
        return false;
    }
    defer {
        CryptDestroyHash(hHash);
    };

    u8* chunk = AllocArrayTemp<u8>(kFileDigestChunk);
    if (!chunk) return false;
    u64 total = (u64)size.QuadPart;
    for (u64 at = 0; at < total;) {
        if (cancel && WaitForSingleObject(cancel, 0) == WAIT_OBJECT_0) return false;
        u32 n = (u32)std::min<u64>(kFileDigestChunk, total - at);
        if (!file::ReadAt(f, at, chunk, n) || !CryptHashData(hHash, chunk, n, 0)) {
            return false;
        }
        at += n;
    }
    DWORD digestSize = 32;
    return CryptGetHashParam(hHash, HP_HASHVAL, digest, &digestSize, 0) && digestSize == 32;
}

// extracts the content (e.g. PDF) from a PKCS#7 / .p7m wrapper using Win32 crypto APIs
Str ExtractP7m(Str d) {
    if (len(d) == 0) {
        return {};
    }
    const u8* data = (u8*)d.s;
    DWORD dataLen = (DWORD)d.len;

    HCRYPTMSG hMsg = CryptMsgOpenToDecode(X509_ASN_ENCODING | PKCS_7_ASN_ENCODING, 0, 0, 0, nullptr, nullptr);
    if (!hMsg) {
        return {};
    }

    BOOL ok = CryptMsgUpdate(hMsg, data, dataLen, TRUE);
    if (!ok) {
        CryptMsgClose(hMsg);
        return {};
    }

    DWORD cbContent = 0;
    ok = CryptMsgGetParam(hMsg, CMSG_CONTENT_PARAM, 0, nullptr, &cbContent);
    if (!ok || cbContent == 0) {
        CryptMsgClose(hMsg);
        return {};
    }

    u8* content = AllocArray<u8>((int)cbContent);
    ok = CryptMsgGetParam(hMsg, CMSG_CONTENT_PARAM, 0, content, &cbContent);
    CryptMsgClose(hMsg);
    if (!ok) {
        free(content);
        return {};
    }
    return Str((char*)content, (int)cbContent);
}

// Authenticode / PE signature helpers (Windows only; stubs return false/null on POSIX)
bool IsPEFileSigned(Str filePath) {
    WCHAR* ws = CWStrTemp(filePath);
    WINTRUST_FILE_INFO fileInfo = {};
    fileInfo.cbStruct = sizeof(WINTRUST_FILE_INFO);
    fileInfo.pcwszFilePath = ws;
    fileInfo.hFile = nullptr;
    fileInfo.pgKnownSubject = nullptr;

    GUID actionGUID = WINTRUST_ACTION_GENERIC_VERIFY_V2;
    WINTRUST_DATA trustData = {};

    trustData.cbStruct = sizeof(WINTRUST_DATA);
    trustData.pPolicyCallbackData = nullptr;
    trustData.pSIPClientData = nullptr;
    trustData.dwUIChoice = WTD_UI_NONE;
    trustData.fdwRevocationChecks = WTD_REVOKE_NONE;
    trustData.dwUnionChoice = WTD_CHOICE_FILE;
    trustData.dwStateAction = WTD_STATEACTION_IGNORE;
    trustData.hWVTStateData = nullptr;
    trustData.pwszURLReference = nullptr;
    trustData.dwProvFlags = WTD_SAFER_FLAG;
    trustData.dwUIContext = 0;
    trustData.pFile = &fileInfo;

    LONG status = WinVerifyTrust(nullptr, &actionGUID, &trustData);

    if (status == ERROR_SUCCESS) {
        return true; // File is signed and signature is valid
    }
    return false; // File is not signed or signature is not valid
}

TempStr GetExecutableSignerTemp(Str exePath) {
    WCHAR* ws = CWStrTemp(exePath);

    HCERTSTORE hStore = nullptr;
    HCRYPTMSG hMsg = nullptr;
    BOOL ok = CryptQueryObject(CERT_QUERY_OBJECT_FILE, ws, CERT_QUERY_CONTENT_FLAG_PKCS7_SIGNED_EMBED,
                               CERT_QUERY_FORMAT_FLAG_BINARY, 0, nullptr, nullptr, nullptr, &hStore, &hMsg, nullptr);
    if (!ok) {
        return {};
    }

    DWORD signerInfoSize = 0;
    CryptMsgGetParam(hMsg, CMSG_SIGNER_INFO_PARAM, 0, nullptr, &signerInfoSize);
    if (signerInfoSize == 0) {
        CryptMsgClose(hMsg);
        CertCloseStore(hStore, 0);
        return {};
    }

    auto* signerInfo = (CMSG_SIGNER_INFO*)AllocZero(GetTempArena(), signerInfoSize);
    ok = CryptMsgGetParam(hMsg, CMSG_SIGNER_INFO_PARAM, 0, signerInfo, &signerInfoSize);
    if (!ok) {
        CryptMsgClose(hMsg);
        CertCloseStore(hStore, 0);
        return {};
    }

    CERT_INFO certInfo = {};
    certInfo.Issuer = signerInfo->Issuer;
    certInfo.SerialNumber = signerInfo->SerialNumber;

    PCCERT_CONTEXT certCtx = CertFindCertificateInStore(hStore, X509_ASN_ENCODING | PKCS_7_ASN_ENCODING, 0,
                                                        CERT_FIND_SUBJECT_CERT, &certInfo, nullptr);
    TempStr res = {};
    if (certCtx) {
        char buf[512];
        DWORD n = CertGetNameStringA(certCtx, CERT_NAME_SIMPLE_DISPLAY_TYPE, 0, nullptr, buf, dimof(buf));
        if (n > 1) {
            res = str::DupTemp(Str(buf));
        }
        CertFreeCertificateContext(certCtx);
    }

    CryptMsgClose(hMsg);
    CertCloseStore(hStore, 0);
    return res;
}

#endif // OS_WIN
