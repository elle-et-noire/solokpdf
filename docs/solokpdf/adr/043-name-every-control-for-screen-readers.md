---
id: "043"
status: Accepted
date: "2026-12-07"
---

# ADR-043 操作できる部品はすべてスクリーンリーダーに名前で示す

## 背景

SolokPDF Win32 のツールバー、サイドバーの見出し、タブ、検索バー、通知、選択ツールバー、注釈の一覧は、一つの窓に描く仮想の部品（`VirtCtrl`）でできている。UI Automation（UIA）の要素を持つのは、窓ごとに `EnableVirtUia` を呼んだ設定画面と AI Chat だけだった。ほかの窓はスクリーンリーダーには空の枠に見え、ボタンを名前で探せなかった（ADR-032 の残件）。

Win32 の入力欄とコンボボックスは、隣のラベルから名前を得る。SolokPDF の入力欄にはラベルがなく、プレースホルダー（cue banner）だけを持つため、検索バー、ページ番号、AI Chat の入力欄と選択欄は名前のない要素だった。

所有者は 2026-12-07 に、スクリーンリーダーで全ての操作要素に名前が付くようにするよう指示した。

## 決定

操作できる部品は、作った時点で UIA の要素と名前を持つ。部品ごとに登録する方式は取らない。

- 仮想の部品を置く窓（`VirtRoot`）は、どれも最初の UIA の問い合わせで要素を示す。設定画面のように独自の要素を示す窓だけが `EnableVirtUia` で示し方を差し替える。
- クリックで動く仮想の部品は、役割を指定しなくてもボタンとする。選択の状態を持つアイコンボタン（ツールバーの Sidebar、Find、サイドバーのビュー、Match Case など）はトグルとし、オンとオフを示す。タブはタブの項目として、選択中かどうかを示す。表に示さない部品は役割 `Hidden` を指定する。
- 名前は、UIA 用に指定した名前、部品の文字、ツールチップの順に取る。✕ は名前がなければ Close とする。
- 入力欄とコンボボックスのプレースホルダーは、その欄の名前を兼ねる。プレースホルダーのない欄は、作る側が `HwndSetUiaName` で名前を付ける。

## 影響

- 新しい仮想の部品は、ツールチップか文字を持てば名前の付いた要素になる。名前のない部品は `uia-names.ts` が Home、文書、Annotations、AI Chat、タブ、Settings の状態で見つける。
- 入力欄とコンボボックスの UIA の要素は SolokPDF のプロバイダーが示すため、Win32 の既定のプロキシーが持つ種類とパターンのうち、値と開閉以外は示さない。
- ツールバーのボタンの名前にはツールチップのショートカット（`Open (Ctrl + O)`）が含まれる。
- 新しいタブの + にツールチップ New Tab が付く。

## 検討した案

- 窓ごとに `EnableVirtUia` を呼ぶ従来の方式。窓を足すたびに呼び忘れが起き、ツールバーやタブがそうなっていた。
- 部品ごとに役割と名前を指定する案。指定を忘れた部品が黙って見えなくなり、テストで全ての部品を列挙しなければ見つからない。

## 関連 ADR

- サイドバーの目次検索。この ADR が見出しのボタンの UIA の残件を扱う。 [ADR-032 の決定](032-show-outline-search-on-request.md#決定)
- 設定画面の UIA。 [ADR-033 の決定](033-apply-settings-at-once.md#決定)

## 参照

2026-12-07 に Win32 Debug 版を非表示デスクトップで動かし、ネイティブの UIA クライアント（[uia-names.cpp](../../../tests/uia-names.cpp)）で要素を列挙した。変更前は、ツールバー、サイドバーの見出し、検索バー、タブ、通知、注釈の一覧が要素を持たず、Home の検索欄、検索バーの入力欄、ページ番号、注釈の検索欄、AI Chat の入力欄と 3 つの選択欄に名前がなかった。変更後は [uia-names.ts](../../../tests/uia-names.ts) が成功し、名前のない要素がないことを確かめた。

- 要素の収集と役割 `CtrlRole`、名前 `CtrlName`、入力欄と選択欄のプロバイダー `NativeUiaProvider`。 [VirtUia.cpp](../../../src/VirtUia.cpp)
- 問い合わせの受け口 `VirtTreeOnMessage`、部品の既定 `VirtCtrl::UiaName`・`UiaIsOn`・`UiaActivate`。 [VirtCtrl.cpp](../../../src/gui/VirtCtrl.cpp)
- プレースホルダーと名前 `EditSetCueText`、`CbSetCueBanner`、`HwndSetUiaName`。 [Win.cpp](../../../src/base/Win.cpp)
- タブ `TabCtrl::UiaActivate`。 [TabsCtrl.cpp](../../../src/gui/win/TabsCtrl.cpp)
