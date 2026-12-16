---
id: "053"
status: Accepted
date: "2026-12-15"
---

# ADR-053 ドックした Properties は現在の文書に追従する

## 背景

Properties の浮動ウィンドウは開いた文書の詳細を表示する。複数の文書を比べるときは、タブを切り替えるたびに現在の文書の情報を確認できる場所が必要になる。サイドバーにはすでに文書ごとのビューと開閉状態がある。

## 決定

ドックは現在のウィンドウの状態として持ち、サイドバーの場所にそのウィンドウで選択中の文書の概要を表示する。解除すると元のサイドバーの表示状態に戻る。証明書やフォントの詳細は浮動ウィンドウで確認できる。

## 影響

同じドックで複数の文書の情報を選択・コピーできる。タブごとのサイドバー設定はドックで上書きされず、新しい窓では通常のサイドバーから始まる。文書が表示されていない間はドックを隠す。

## 関連 ADR

- [ADR-038「決定」](038-list-annotations-in-sidebar.md#決定) のサイドバーの配置を使う。

## 参照

- 2026-12-16 に現行実装と照合して採用を確認。 [文書切り替えに追従する Properties ドック](https://github.com/elle-et-noire/solokpdf/commit/997b78c9753ab9a5447b35c675af361c043cd749)
- 2026-12-15 確認。[閲覧画面の操作仕様](../reader-ux.md#外観と状態) · [SidebarPanel.cpp の `ShowPropertiesDock`](../../../src/SidebarPanel.cpp) · [DocumentProperties.cpp の `DocumentPropertiesSummaryTemp`](../../../src/DocumentProperties.cpp)
- [ドックを維持したタブ切り替えの回帰試験](../../../tests/uia-names.ts)
