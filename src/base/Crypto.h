/* Copyright 2022 the SumatraPDF project authors (see AUTHORS file).
   License: Simplified BSD (see COPYING.BSD) */

void CalcMD5Digest(Str data, u8 digest[16]);
void CalcSHA1Digest(Str data, u8 digest[20]);
void CalcSHA2Digest(Str data, u8 digest[32]);
bool CalcSHA2DigestOfFile(Str path, u8 digest[32]);
#if OS_WIN
bool CalcSHA2DigestOfFile(HANDLE file, u8 digest[32], HANDLE cancel = nullptr);
#endif

Str ExtractP7m(Str d);

bool IsPEFileSigned(Str filePath);
TempStr GetExecutableSignerTemp(Str exePath);
