---
id: "058"
status: Accepted
date: "2026-12-16"
---

# ADR-058 サイドバーの空の一覧に状態を表示する

## 背景

Outline と Favorites の一覧が空だと、絞り込みに一致しないのか、対象がまだないのかを判別しにくい。Find や Properties をドックして Outline が一時的に隠れる場合にも、絞り込みの状態が消えていた。

## 決定

Outline は生成中と一致する項目なしを示す。Favorites は登録なしと一致する項目なしを示す。状態は空のツリーに描画し、UI Automation の ItemStatus でも提供する。ドックを解除したときは同じ Outline の検索欄と一覧を表示する。

## 影響

- 利用者は一覧が空の理由を確認できる。絞り込み結果が空でも検索欄は操作できる。
- 別のサイドバービューを選ぶと、Outline の検索は従来の開閉規則に従う。ドックを解除すると、開いていた検索を再表示する。

## 関連 ADR

- [ADR-032 の決定](032-show-outline-search-on-request.md#決定)
- [ADR-054 の決定](054-move-find-between-sidebar-and-window.md#決定)

## 参照

- 2026-12-16 に現行実装と照合して採用を確認。 [空の一覧の状態表示と Outline 検索の復帰](https://github.com/elle-et-noire/solokpdf/commit/cd88a864347c6f865e10cf20ab4b76ac31d3ff78)
- `VirtTree::SetEmptyText` と `VirtTreeUia::GetPropertyValue`。 [VirtTree.cpp](../../../src/VirtTree.cpp) · [TreeUia.cpp](../../../src/TreeUia.cpp)
- [サイドバーの状態とドックの回帰試験](../../../tests/uia-names.ts)
