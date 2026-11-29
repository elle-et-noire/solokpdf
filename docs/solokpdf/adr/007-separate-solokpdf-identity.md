---
id: "007"
status: Accepted
date: "2026-11-29"
---

# ADR-007 SolokPDF のアプリ識別子を分離する

## 背景

Win32 版の SolokPDF は、SumatraPDF と同じ Windows ユーザーで使える必要がある。フレームクラスを共有すると、ファイルやコマンドの転送先を取り違え、SumatraPDF のインストーラーが SolokPDF の窓を終了対象にすることがある。設定の保存や上流の更新先も製品を区別する必要がある。

## 決定

SolokPDF は独自のアプリ名、実行ファイル名とフレームクラスを持つ。インスタンス再利用と DDE の宛先、QuickLook の識別子、プレビューのログ、アプリ単位のシェル登録も SolokPDF の名前に結び付ける。

設定・データの既定の保存先には SolokPDF の名前を使う。ポータブル版では実行ファイルの隣に SolokPDF の設定ファイルを置ける。SumatraPDF の設定の自動移行は行わない。同じ製品の設定は従来の形式で読み込める。SolokPDF から SumatraPDF の更新確認と更新適用を無効にする。

適用範囲は製品ごとに持てるアプリ識別子と保存先。Explorer 拡張の登録は ADR-011 で扱う。

## 影響

- 両アプリの設定を個別に保持でき、通常の転送先をフレームとサービス名で区別できる。
- 配布名、アプリの識別子、登録・解除側の名前をそろえる必要がある。SolokPDF の更新には SolokPDF の配布物を使う。
- 拡張子ごとの Explorer ハンドラーの競合や、実際のインストール・更新・削除での影響は個別に確認する。

## 参照

2026-11-29 に `3b5522fb5` の Win32 実装を照合し、採用済みの判断を記録した。

- C1 の `a582567e7`、更新停止の `491184874`、製品構成を維持した R26。 [C1](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#c-coexistence-with-sumatrapdf) · [R26–R28](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#r26-r27-r28-build-and-distribution)
- `kAppName`、`kExeName`、`kFrameClassName`、`kSumatraDdeServer`、`FindExistingSumatraProcessHwnd`。 [Version.h](../../../src/shared/Version.h) · [SumatraConfig.h](../../../src/shared/SumatraConfig.h) · [SumatraPDF.h](../../../src/SumatraPDF.h) · [SearchAndDDE.h](../../../src/SearchAndDDE.h) · [SumatraPDF.cpp](../../../src/SumatraPDF.cpp)
- `GetSettingsFileNameTemp`、`GetAppDataDirTemp`、`CopySettingsFile`、`RegisterForOpenWith`、`kUpdateCheckEnabled`。 [AppSettings.cpp](../../../src/shared/AppSettings.cpp) · [AppTools.cpp](../../../src/shared/AppTools.cpp) · [InstallerUtil_win.cpp](../../../src/shared/InstallerUtil_win.cpp) · [RegistryInstaller.cpp](../../../src/shared/RegistryInstaller.cpp) · [UpdateCheck.h](../../../src/shared/UpdateCheck.h)
- 操作ごとの対象、既存試験の範囲と未確認点。 [共存の照合](inventory.md#sumatrapdf-との共存の照合) · [現行設計](../architecture.md#sumatrapdf-との共存)

## 関連 ADR

- [ADR-011 の決定](011-own-explorer-handler-registrations.md#決定) — Explorer 拡張の登録範囲と所有権。
