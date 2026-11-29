---
id: "015"
status: Proposed
date: "2026-11-29"
---

# ADR-015 アプリの設定は Settings に集約する

## 背景

SolokPDF Win32 の Settings メニューでは、設定画面、テーマ一覧、設定ファイルへの入口が別々に並ぶ。設定画面にもテーマ名の入力欄と設定ファイルを開くボタンがある。テーマメニューはカスタムテーマも一覧に出すので、現状の入力欄だけでは選べるテーマが分かりにくい。

## 決定

保存されるアプリ全体の設定は、Settings… をメニューからの主な入口にする。テーマをよく使う設定に置き、標準テーマ、登録済みのカスタムテーマ、Follow Windows から選べるようにする。選択中は配色をプレビューし、Save で確定、Cancel で元の設定に戻す。選択欄がそろったら Theme サブメニューを外す。

設定ファイルを直接開く入口は、Settings 画面下部の Open Settings File に集約する。カスタムテーマの定義や外部ビューアーの登録など、設定一覧で編集できない項目に使う。

## 影響

- 設定を探す場所が一つになる。メニューからテーマを即時に切り替える経路はなくなるため、既存のテーマ切替コマンド、パレットからの実行、キー割当を保つ。
- プレビューの取り消しでは、配色と Follow Windows の選択を元に戻す。保存済みのテーマ名とカスタムテーマの定義は引き続き読み込む。

## 検討した案

- 現行の手入力欄を残して Theme サブメニューだけ外す案。正確なテーマ名を利用者が調べる必要があり、カスタムテーマや Follow Windows を選びにくい。
- 設定ファイルを全面的に画面で編集する案。配列やカスタム定義用の編集画面が必要で、入口の集約には既存の Open Settings File で足りる。

## 関連 ADR

- 操作の対象に応じた配置と、既存のキー割当との互換性。 [ADR-013 の決定](013-group-controls-by-task.md#決定) · [ADR-013 の影響](013-group-controls-by-task.md#影響)

## 参照

2026-11-29 に `3df241765` のメニュー定義と設定画面を照合した。

- `solokSettings`、`solokAdvanced`、`AppendThemesToMenu`、`Theme` の設定定義。 [Menu.cpp](../../../src/Menu.cpp) · [gen-settings.ts](../../../cmd/gen-settings.ts)
- `OpenSettingsFileInEditor` と設定画面下部のボタン、`CollectSettingFieldsInStruct` の編集対象。 [AdvancedSettingsDialog.cpp](../../../src/AdvancedSettingsDialog.cpp) · [AppSettings.cpp](../../../src/shared/AppSettings.cpp)
- `CreateThemeCommands` のテーマ一覧と `ChangeThemeWnd::ApplyPreview`、`OnCancel`。 [Theme.cpp](../../../src/shared/Theme.cpp) · [ChangeThemeDialog.cpp](../../../src/ChangeThemeDialog.cpp)
