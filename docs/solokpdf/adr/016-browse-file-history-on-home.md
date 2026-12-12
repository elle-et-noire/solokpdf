---
id: "016"
status: Accepted
date: "2026-11-29"
---

# ADR-016 ファイル履歴は Home から探して開く

## 背景

SolokPDF Win32 の Home は、開いたファイルの履歴を一覧・サムネイルで表示し、検索と並べ替えを提供する。File メニューにも同じ履歴の先頭最大 10 件が Exit の上に並ぶ。こちらはファイル名と数字のアクセスキーで、閲覧中の文書から直接開ける。

## 決定

アプリ内でファイル履歴を探して開く画面は Home にする。File メニューから個別の履歴項目を外し、Home は既存の Ctrl+T、タブバーの「+」、File → Tabs → New Tab から開けるようにする。

タブが有効で、開く文書も復元する文書もない起動時は、Home タブを 1 枚表示する。Home からファイルを開くと、そのタブが文書に切り替わる。固定の Home を制御していた `NoHomeTab` は廃止する。

Home の一覧にフォーカスがあるときは、文字を入力すると検索を始める。

## 影響

- File メニューの項目数が履歴の件数で変わらなくなる。履歴の検索、並べ替え、項目の管理は Home にまとまる。
- File を開いて数字キーで直近のファイルを選ぶ操作はなくなる。Home ではキーボードでファイルの選択と検索ができる。閉じた直後の文書には既存の Ctrl+Shift+T が使える。
- 起動直後に履歴が見える。文書を開いたあとも Ctrl+T で履歴に戻れる。

## 検討した案

- File に直近数件だけ残す案。閲覧中に直接開ける利点はあるが、履歴が二箇所に分かれる。直近に閉じた文書は既存のショートカットで開けるため、履歴を探す操作は Home に集約する。

## 関連 ADR

- Home の次の操作を優先し、キーボードからも操作できるようにする。 [ADR-013 の決定](013-group-controls-by-task.md#決定)

## 参照

2026-11-29 に Win32 のメニューと履歴の実装を照合した。非表示デスクトップの Debug で File から履歴が外れ、Home と Ctrl+Shift+T から文書を開けることを確認した。 [recent-files-menu.ts](../../../tests/recent-files-menu.ts)

- File と Tabs の `solokFile`、`solokTabBarMenu`。 [Menu.cpp](../../../src/Menu.cpp)
- `CollectHomePageFiles` と Home のキーボード操作。 [HomePageCommon.cpp](../../../src/shared/HomePageCommon.cpp) · [Home の機能](../features.md#chrome-style-tabs)
- 2026-12-11 に、`HomePageTypeSearch` と `T` で検索を始める回帰試験を照合した。 [HomePage.cpp](../../../src/HomePage.cpp) · [ad-hoc-e88-home-focus-hover.ts](../../../tests/ad-hoc-e88-home-focus-hover.ts)
- 2026-12-12 に、起動時の Home タブと `NoHomeTab` の廃止を決めた。 [Tabs.cpp](../../../src/Tabs.cpp) · [issue-6464.ts](../../../tests/issue-6464.ts)
