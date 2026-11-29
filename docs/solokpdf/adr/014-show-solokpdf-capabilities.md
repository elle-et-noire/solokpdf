---
id: "014"
status: Accepted
date: "2026-11-29"
---

# ADR-014 設定とヘルプは SolokPDF の機能を示す

## 背景

SolokPDF の更新チェックはビルドで無効だが、設定画面では「Automatically check for updates」が `true` と表示される。ヘルプの「Manual」と「Manual On Website」は上流 SumatraPDF の資料を開く。共通操作の説明は参照できるが、資料の対象が項目名から分からず、SolokPDF 独自の機能や設定の説明として読まれやすい。

## 決定

SolokPDF Win32 の設定とコマンドの表示には、この製品が提供する機能を出す。製品として無効にした機能は表示から除き、保存値の読み取り互換性を保つ。現在の文書や選択によって一時的に使えない操作は、普段の場所で無効状態を示してよい。

ヘルプの入口は、アプリ内のキーボードショートカットと SolokPDF の案内にする。上流資料へのリンクは、About の上流情報に出典が分かる名前で置く。基本操作の案内は画面の配置と操作名で伝える。

## 影響

- 表示した設定値と製品の機能が食い違わなくなる。メニュー、パレット、設定の検索で、製品として使える機能の判定をそろえる。
- 保存済み設定の読み取り互換性を保つ。既存のヘルプキーはアプリ内の参照先につなげ、上流を確認したい人は About からたどれるようにする。

## 検討した案

- 無効な製品機能に理由を補記する案。操作できない設定のために利用者に読む手間が増える。
- 上流マニュアルを SolokPDF の既定ヘルプにする案。別製品の設定や表示を説明するため、上流更新のたびに差分を確認する必要がある。

## 参照

2026-11-29 に `60952f468` 相当の英語 Debug 版で、設定の更新チェック表示とヘルプの項目名を確認し、機能の有効条件とリンク先をコードで照合した。

2026-11-29 に、Debug 版で実装と設定の読み取り互換性を確認した。 [現行の機能](../features.md#windows-menus)

- `kUpdateCheckEnabled` と `CommonItemEnabled`。 [UpdateCheck.h](../../../src/shared/UpdateCheck.h) · [AdvancedSettingsDialog.cpp](../../../src/AdvancedSettingsDialog.cpp)
- `CmdHelpOpenManual`、`CmdHelpOpenManualOnWebsite` と About の上流リンク。 [Menu.cpp](../../../src/Menu.cpp) · [SumatraPDF.cpp](../../../src/SumatraPDF.cpp) · [ポータブル版の識別](../features.md#portable-identity)
