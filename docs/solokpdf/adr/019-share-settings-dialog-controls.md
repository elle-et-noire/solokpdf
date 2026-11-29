---
id: "019"
status: Proposed
date: "2026-11-30"
---

# ADR-019 設定ダイアログの部品を共有する

## 背景

Win32 の Keyboard Shortcuts と Advanced Settings は、入力欄、一覧、ボタンの土台を共有している。検索欄には左右の内側余白を設定する処理があるが、Keyboard Shortcuts のコマンド引数欄では呼ばれず、プレースホルダーが枠に寄る。Keyboard Shortcuts の一覧は標準描画の左余白 4 DIP を使う。Advanced Settings は一覧の左右に 8 DIP、各行の内側に 8 DIP を取り、選択行を角丸で描く。

## 決定

Keyboard Shortcuts と Advanced Settings は、Advanced Settings を基準に、入力欄の内側余白、一覧の外側余白と行内の余白・行高・選択表示、ボタンのスタイルとフッターの間隔を共通部品で揃える。まずコマンド引数欄にも、検索欄と同じ左右の余白を適用する。コマンド一覧と割り当てキー一覧には、同じ行のスタイルを適用する。

共通部品は DPI、テーマ、キーボードフォーカスに応じて表示する。共通部品を使う画面がこのスタイルを選ぶ。設定の見出し、名前と値の列、キー割り当てと引数の編集、保存と取り消しの処理は各画面が担当する。

## 影響

- 余白や選択表示の調整は共通部品に適用できる。画面ごとに、行の選択、スクロール、右クリックの対象と表示が一致することを確認する。
- 実装の受け入れ時に、Light と Dark、100% と 200% の DPI で、検索欄と引数欄のプレースホルダー・入力文字の余白、両一覧の文字位置と選択表示、フッターの間隔を確認する。

## 検討した案

- Advanced Settings の描画と余白の値を Keyboard Shortcuts にコピーする案。次にテーマや DPI 対応を変更するたびに、両方の調整が必要になる。

## 関連 ADR

- 操作のまとまりと空間の使い方。 [ADR-013 の決定](013-group-controls-by-task.md#決定)
- アプリ全体の設定への入口。 [ADR-015 の決定](015-centralize-app-settings.md#決定)

## 参照

2026-11-30 に `fa08c3e0d` の Win32 実装と、利用者が示したコマンド引数欄の画像を照合した。

- `ShortcutsWnd::Create` と `EditSetFieldMargins`。 [ShortcutsDialog.cpp](../../../src/ShortcutsDialog.cpp) · [Edit.cpp](../../../src/gui/win/Edit.cpp)
- `VirtListBox::Paint`、`AdvSettingsItemColumns`、`AdvancedSettingsWnd::DrawListBoxItem` と `Create`。 [VirtCtrl.cpp](../../../src/gui/VirtCtrl.cpp) · [AdvancedSettingsDialog.cpp](../../../src/AdvancedSettingsDialog.cpp)
- `NewDlgButton` と `NewDlgFooter`。 [SumatraDialogs.cpp](../../../src/SumatraDialogs.cpp)
- 共通スタイル導入は `b30f5de86`。引数欄の余白、一覧の行高とキー割り当て。 [Keyboard Shortcuts の回帰試験](../../../tests/ad-hoc-shortcuts-dialog.ts)
