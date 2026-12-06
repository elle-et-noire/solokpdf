---
id: "015"
status: Superseded
date: "2026-11-29"
---

# ADR-015 アプリの設定は Settings に集約する

2026-12-06 に [ADR-033](033-apply-settings-at-once.md) が置き換えた。変更をその場で適用して保存し、Save と Cancel、テーマのプレビューをなくした。テーマの選択肢と設定ファイルへの入口は ADR-033 が引き継いだ。

## 背景

SolokPDF Win32 の Settings メニューでは、設定画面、テーマ一覧、設定ファイルへの入口が別々に並ぶ。設定画面にもテーマ名の入力欄と設定ファイルを開くボタンがある。テーマメニューはカスタムテーマも一覧に出すので、現状の入力欄だけでは選べるテーマが分かりにくい。

## 決定

保存されるアプリ全体の設定は、Settings… をメニューからの主な入口にする。テーマをよく使う設定に置き、標準テーマ、登録済みのカスタムテーマ、Follow Windows から選べるようにする。選択中は配色をプレビューし、Save で確定、Cancel で元の設定に戻す。選択欄がそろったら Theme サブメニューを外す。

設定ファイルを直接開く入口は、Settings 画面下部の Open Settings File に集約する。カスタムテーマの定義や外部ビューアーの登録など、設定一覧で編集できない項目に使う。

## 影響

- 設定を探す場所が一つになる。メニューからテーマを即時に切り替える経路はなくなるため、既存のテーマ切替コマンド、パレットからの実行、キー割当を保つ。
- プレビューの取り消しでは、配色と Follow Windows の選択を元に戻す。保存済みのテーマ名とカスタムテーマの定義は引き続き読み込む。
- 旧 `CmdOpenSettingsFile` のキー割当からは Settings を開く。

## 検討した案

- 現行の手入力欄を残して Theme サブメニューだけ外す案。正確なテーマ名を利用者が調べる必要があり、カスタムテーマや Follow Windows を選びにくい。
- 設定ファイルを全面的に画面で編集する案。配列やカスタム定義用の編集画面が必要で、入口の集約には既存の Open Settings File で足りる。

## 関連 ADR

- この記録を置き換えた判断。 [ADR-033 の決定](033-apply-settings-at-once.md#決定)
- 操作の対象に応じた配置と、既存のキー割当との互換性。 [ADR-013 の決定](013-group-controls-by-task.md#決定) · [ADR-013 の影響](013-group-controls-by-task.md#影響)

## 参照

2026-11-29 に Win32 のメニューと設定画面を照合し、非表示デスクトップの Debug で設定とテーマ操作を確認した。

- `solokSettings` と設定画面の選択欄・下部ボタン。 [Menu.cpp](../../../src/Menu.cpp) · [AdvancedSettingsDialog.cpp](../../../src/AdvancedSettingsDialog.cpp)
- テーマ一覧の `CreateThemeCommands` とプレビューの `SetThemePreview`、`EndThemePreview`。 [Theme.cpp](../../../src/shared/Theme.cpp)
- [設定・履歴・英語 UI の検証](../testing.md#settings-home-history-and-english-ui)
