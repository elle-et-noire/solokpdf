---
id: "054"
status: Accepted
date: "2026-12-15"
---

# ADR-054 本文検索は同じ Find をサイドバーと浮動表示で使う

## 背景

本文の Find 結果を紙面に重ねずに確認したい。検索の途中で表示場所を変えても、入力、注目している結果、進行中の検索を引き継ぐ必要がある。

## 決定

浮動 Find とサイドバーは同じ検索欄と結果一覧を使う。ドックは開いている検索に属し、元のサイドバービューは解除時に復帰する。検索結果は文書に属するため、タブを離れると従来どおり Find を閉じる。

## 影響

表示場所を変えても検索をやり直す必要がない。Find をドックしている間は、サイドバーを自動で隠す設定でも紙面の隣に結果を表示する。既存の Find の表示設定は次に開くときに使う。

## 関連 ADR

- [ADR-038「決定」](038-list-annotations-in-sidebar.md#決定) のサイドバーの配置を使う。
- [ADR-050「決定」](050-route-keys-by-focus.md#決定) のフォーカス順を使う。

## 参照

- 2026-12-16 に現行実装と照合して採用を確認。 [Find のドックと検索状態の保持](https://github.com/elle-et-noire/solokpdf/commit/edee4eb06e59e50d031b1643ebf045993fd64e22)
- 2026-12-15 確認。[閲覧画面の操作仕様](../reader-ux.md#外観と状態) · [FindWindow.cpp の `ToggleDock`](../../../src/FindWindow.cpp) · [UI Automation の回帰試験](../../../tests/uia-names.ts)
