---
id: "056"
status: Accepted
date: "2026-12-16"
---

# ADR-056 コマンドの利用条件を各表示面で共有する

## 背景

パレットで操作名を探しても、選択や保存が必要なときに候補が消えると、操作を有効にする方法が分からない。メニューとツールバーも同じ文書状態を扱う。

## 決定

コマンドの表示可否と理由を一緒に判定する。文書形式や編集状態が理由の操作は、パレットに無効な候補として表示する。メニューとツールバーは表示する項目に同じ理由を使う。権限のない機能や右クリック位置だけで対象が決まる操作は、従来の表示条件に従う。共通名とキー割り当てはコマンド定義から取得する。

## 影響

- パレットに候補が増える。実行できる操作を先に並べ、無効な候補にも名前と理由を示す。
- 実行経路でも操作の前提を確認する。`Run PDF Script` はディスク上の PDF を使うため、入力を確定してから未保存編集を確認する。

## 関連 ADR

- [ADR-002 の決定](002-protect-unsaved-pdf-edits.md#決定)
- [ADR-037 の決定](037-edit-hotkeys-in-settings.md#決定)

## 参照

- 2026-12-16 に現行実装と照合して採用を確認。 [コマンドの利用条件と理由の共通化](https://github.com/elle-et-noire/solokpdf/commit/3f5970043eec5c9adcd87b8586196b5462d23121)
- [閲覧画面の仕様](../reader-ux.md#キーボードと通知)
- `GetCommandState` と `CommandBlockText`。 [CommandAvailability.cpp](../../../src/shared/CommandAvailability.cpp)
- [パレットとメニューの利用条件のテスト](../../../tests/palette-command-availability.ts) · [PDF 以外での表示のテスト](../../../tests/pdf-only-menu-items.ts)
