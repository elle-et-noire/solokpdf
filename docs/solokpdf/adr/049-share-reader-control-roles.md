---
id: "049"
status: Accepted
date: "2026-12-15"
---

# ADR-049 閲覧画面の部品は役割ごとの描画基準を共有する

## 背景

Win32 のツールバー、タブ、サイドバー、検索と AI Chat は個別に、アイコンの大きさ、角丸、余白、入力部品の状態を決めている。窓の幅、DPI、テーマが変わっても、同じ役割の操作は同じ手がかりで見つけられる必要がある。タブの閉じるボタンのように、図柄と押せる範囲が異なる操作もある。

## 決定

役割が同じ部品は、DPI に依存しない寸法と、通常・ホバー・選択／オン・無効・キーボードフォーカスの描画規則を共有する。クリック領域は図柄と独立した値を持つ。色は現在のテーマから取り、オンとフォーカスは同時に表示できるようにする。タイトルバーや密な一覧に必要な例外と寸法は閲覧画面の操作仕様に置く。

## 影響

同じ操作の見つけ方が画面をまたいで揃う。共有定義の変更は複数画面の描画に影響するため、幅と DPI を変えて表示とヒットテストを照合する。注釈の色と PDF のページ色は文書側の状態として扱う。

## 関連 ADR

- [ADR-024「決定」](024-align-reader-controls.md#決定) と [ADR-029「決定」](029-follow-zotero-and-obsidian.md#決定) の表示基準を、パレットと AI Chat を含む操作面へ適用する。
- [ADR-026「決定」](026-mark-states-with-accent.md#決定) の選択色を使う。

## 参照

- 2026-12-16 に現行実装と照合して採用を確認。 [共通のアイコン寸法とサイドバーの折り返し](https://github.com/elle-et-noire/solokpdf/commit/54cde596e031a80106cea431cc0222dfed64bb37) · [フォーカスと操作状態の実装・検証](https://github.com/elle-et-noire/solokpdf/commit/548fc0435657724faaf5b592915dc59dd26299dc)
- 2026-12-15 確認。`GetReaderIconMetrics` がアイコンと押せる領域を定義する。`StyleReaderIcon` がテーマ色を割り当て、`VirtIconButton::Paint` がオンの塗りとフォーカス枠を描く。 [ChromeCtrl.cpp](../../../src/gui/win/ChromeCtrl.cpp) · [DarkMode.cpp](../../../src/DarkMode.cpp) · [VirtCtrl.cpp](../../../src/gui/VirtCtrl.cpp)
- [閲覧画面の操作仕様「外観と状態」](../reader-ux.md#外観と状態)
