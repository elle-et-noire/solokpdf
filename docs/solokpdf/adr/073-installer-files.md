---
id: "073"
status: Proposed
date: "2026-12-29"
---

# ADR-073 インストーラーが管理するファイルを限定する

## 背景

SolokPDF の ZIP は PDFium を同梱していたが、EXE 単体から展開すると PDFium が欠け、表示が MuPDF に変わり得た。更新失敗時には、退避した SolokPDF の実行ファイルと復元対象の名前が異なっていた。導入先には利用者の設定や以前の退避ファイルも残り得る。

## 決定

Windows x64 のインストールと `-x` は同じ配布ファイルを管理する。実行ファイルから、ZIP と同じ版の PDFium とライセンス通知を含む一式を展開できるようにする。

展開失敗時には今回書き込んだファイルを片付け、今回退避したファイルの復元を試みる。復元できなかった退避ファイルは残す。アンインストールでは配布ファイルだけを削除し、空になった場合だけ導入先を削除する。

## 影響

EXE と ZIP は埋め込みデータの分だけ大きくなる。配布ファイルの追加時は展開と削除の対象を合わせて更新する。DLL 名を共有する他製品とはフォルダーを分ける。強制終了後の自動復旧と、レジストリ変更の取り消しはこの保証に含めない。

## 検討した案

EXE の隣から DLL をコピーする案では、単体で移動した EXE から同じ構成を再現できない。展開時にネットワークから取得する案ではオフラインの導入に対応できない。

## 関連 ADR

- [ADR-001 の決定](001-pdfium-default-renderer.md#決定) で PDFium を標準の PDF 描画エンジンにしている。
- [ADR-011 の決定](011-own-explorer-handler-registrations.md#決定) が Explorer 拡張の登録を扱う。

## 参照

2026-12-29 に確認。

- [製品監査の E1・E2](../product-audit.md#優先する問題)
- [動的ビルドの solokPayload](../../../premake5.lua) と [通知の collectSolokNotices](../../../cmd/helper/solok-portable.ts)
- [配布対象の kInstallerFiles](../../../src/shared/InstallerUtil.h)、[展開と復元の InstallChanges](../../../src/Installer.cpp)、[削除の RemoveInstalledFiles](../../../src/shared/InstallerUtil_win.cpp)
