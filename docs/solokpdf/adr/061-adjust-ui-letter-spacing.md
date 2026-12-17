---
id: "061"
status: Proposed
date: "2026-12-17"
---

# ADR-061 UI の字間を調整できるようにする

## 背景

同じフォントを指定しても、SolokPDF のファイル名は Obsidian より詰まって見えると所有者が報告した。SolokPDF の UI は自前で描く文字と、Windows が描く編集欄やポップアップを含む。所有者はファイル名だけでなくアプリ全体の字間を調整したい。

## 決定案

まずアプリが描く UI で字間を共通に調整できるようにする。SolokPDF のテーマに一つの値を持たせ、タブ、Home、ツールバー、サイドバー、設定画面の描画と幅の計測に使う。WebView には CSS の `letter-spacing` で渡す。設定値が 0 のときは既存の描画経路を使う。標準の編集欄とメニューは、入力・フォーカス・読み上げを維持するために Windows の描画を使う。

Obsidian のテーマやスニペットも CSS の `letter-spacing` を指定できる。公式の文字組み変数一覧には、UI 全体の字間専用の変数は掲載されていない。

## 影響

- 字間を広げると、同じ幅でも省略や折り返しの位置が変わる。日本語、結合文字、右から左に書く言語と、100% および拡大 DPI で計測と描画を確かめる。
- 既存の DirectWrite と WebView を使う案を、同じ文書と表示条件で比較する。起動時間、メモリ使用量、Home やサイドバーのスクロール時の描画時間を測る。
- Windows 標準の編集欄やメニューまでそろえる場合は、IME、選択、元に戻す操作、キーボード操作とスクリーンリーダーを個別に検証する費用がかかる。

## 検討した案

- GDI の `SetTextCharacterExtra` を全画面に適用する案。文字の並び替えや字形の結合が必要な言語を壊すため採らない。文字の組版と間隔を扱える DirectWrite を候補とする。
- UI 全体を CSS で描く案。現在の既定描画は GDI であり、CSS に統一すると既存のコントロールやナビゲーションの置き換えが必要になる。
- 標準の編集欄とメニューを一度に置き換える案。字間以外の操作に影響するため、別の判断とする。

## 関連 ADR

- [ADR-024「決定」](024-align-reader-controls.md#決定) のフォント設定と表示基準を引き継ぐ。

## 参照

- 2026-12-17 に対象範囲を所有者に確認した。 [現在の文字描画](../../../src/gui/Gfx.cpp) · [Home の文字設定](../../../src/HomePage.cpp)
- [DirectWrite の字間調整](https://learn.microsoft.com/en-us/windows/win32/directwrite/justification--kerning--and-spacing) · [GDI の複雑な文字体系への対応](https://learn.microsoft.com/en-us/windows/win32/gdi/complex-scripts) · [Windows の編集コントロール](https://learn.microsoft.com/en-us/windows/win32/controls/about-edit-controls)
- [Obsidian の UI スタイルと CSS 変数](https://docs.obsidian.md/css/about) · [公式の文字組み変数一覧](https://github.com/obsidianmd/obsidian-developer-docs/blob/main/en/Reference/CSS%20variables/Foundations/Typography.md) · [CSS の `letter-spacing`](https://developer.mozilla.org/en-US/docs/Web/CSS/Reference/Properties/letter-spacing)
