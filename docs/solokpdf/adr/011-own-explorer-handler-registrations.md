---
id: "011"
status: Accepted
date: "2026-11-29"
---

# ADR-011 Explorer 拡張の登録を製品ごとに管理する

## 背景

導入前の SolokPDF と SumatraPDF は共通の COM クラス ID（CLSID）を使っていた。プレビュー、サムネイル、検索フィルターを登録すると、その CLSID から読み込む DLL のパスを設定する。共通の CLSID では製品を区別できず、更新やアンインストールで相手の登録を上書き・削除し得た。

共通 ID は上流からの継承と推定する。C1 の識別子分離はプロセスや転送先を対象としていた。両方のレジストリ領域を掃除する処理には上流の 3.4 より前の版との互換性という理由があった。両製品で ID を共有し続ける理由は、照合した履歴から確認できなかった。

## 決定

Win32 版の SolokPDF はプレビュー、サムネイル、検索フィルターに独自の COM クラス ID を使う。更新とアンインストールは、自分のインストールが所有する登録だけを置換・削除する。拡張子ごとの関連付けに既存のハンドラーがあれば、利用者が切り替えを選んだ場合に変更する。

旧 SolokPDF からの移行は、登録された DLL パスと登録範囲からそのインストールの所有と確認できた項目を対象とする。所有を確認できない登録は保持する。新規登録後の更新・解除でもユーザー単位と全ユーザーの登録を区別する。

## 影響

- SolokPDF の通常の更新・解除で、SumatraPDF や他のアプリのハンドラーを削除する経路を閉じる。
- 拡張子ごとの関連付けでは同じ種類のハンドラーを一つ選ぶため、利用者による切り替えは引き続き必要になる。SumatraPDF 側の既存インストーラーが行う操作は個別に確認する。
- DLL 側のクラス識別、登録・解除、旧 SolokPDF の移行をそろえる必要がある。

## 検討した案

- ID を共有したまま DLL パスの確認だけを追加する案では、両製品が同じ登録範囲で同一の CLSID に別々の DLL を登録できない。

## 関連 ADR

- [ADR-007 の決定](007-separate-solokpdf-identity.md#決定) — アプリの識別子の分離を Explorer 拡張に広げる。

## 参照

2026-11-29 に `67c9db415` の実装と上流の変更履歴を照合した。

- C1 の `a582567e7`、3.4 より前の版からの更新を扱った `1efa6e5ff`、別の CLSID を持つプレビュー・サムネイルを保護する `ec4a9a5b6`。 [C1 の履歴](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#c-coexistence-with-sumatrapdf) · [上流取り込み](../upstream-merges.md)
- `kPdfPreviewClsid`、`kPdfFilterClsid`、`kPdfFilterHandler`、`InstallPreviewDll`、`UninstallPreviewDll`、`InstallSearchFilter`、`UninstallSearchFilter`。 [RegistryPreview.h](../../../src/RegistryPreview.h) · [RegistrySearchFilter.h](../../../src/RegistrySearchFilter.h) · [RegistryPreview.cpp](../../../src/RegistryPreview.cpp) · [RegistrySearchFilter.cpp](../../../src/RegistrySearchFilter.cpp)
- 2026-11-29 に Debug で `PreviewHandlersTest` を実行し、隔離した両登録範囲で、旧登録の移行、他製品の登録の保持、明示切り替えを確認した。 [Sumatra_ut.cpp](../../../src/tests/Sumatra_ut.cpp) · [UpdateShellExtensions](../../../src/InstallerCommon.cpp)
- 同日に、登録データを使わず Debug DLL が新しい PDF CLSID でオブジェクトを生成することを確認した。非表示デスクトップのインストーラー試験では置換オプションの既定値と明示指定を確認した。 [PdfPreviewDll.cpp](../../../src/previewer/PdfPreviewDll.cpp) · [SearchFilterDll.cpp](../../../src/ifilter/SearchFilterDll.cpp) · [issue-6442](../../../tests/issue-6442.ts)
