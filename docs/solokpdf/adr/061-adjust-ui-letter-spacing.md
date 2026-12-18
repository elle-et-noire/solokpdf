---
id: "061"
status: Proposed
date: "2026-12-17"
---

# ADR-061 UI の字間を調整できるようにする

## 背景

同じフォントを指定しても、SolokPDF のファイル名は Obsidian より詰まって見えると所有者が報告した。SolokPDF の UI は自前で描く文字と、Windows が描く編集欄やポップアップを含む。所有者はファイル名だけでなくアプリ全体の字間を調整したい。

Home のファイル名とタブは既定で GDI+ の `DrawString` を使う。同じフォントとサイズでも、DirectWrite に切り替えると字形の間に見える隙間が変わる。文字列の幅に現れる差は小さい。

## 決定案

字間の調整値を決める前に、共通の文字計測と描画で DirectWrite の組版を使う案を検証する。Home とタブを代表例に、文字の見え方、省略、描画時間、メモリを確認する。

Home とタブの試作では、GDI+ が描いた背景に、クリップを指定した DirectWrite の文字を一描画につきまとめて重ねる方式を候補とする。描画順が異なる他の UI への適用は別途確かめる。

まずアプリが描く UI で字間を共通に調整できるようにする。SolokPDF のテーマに一つの値を持たせ、タブ、Home、ツールバー、サイドバー、設定画面の描画と幅の計測に使う。WebView には CSS の `letter-spacing` で渡す。設定値が 0 のときは既存の描画経路を使う。標準の編集欄とメニューは、入力・フォーカス・読み上げを維持するために Windows の描画を使う。

Obsidian のテーマやスニペットも CSS の `letter-spacing` を指定できる。公式の文字組み変数一覧には、UI 全体の字間専用の変数は掲載されていない。

## 影響

- 字間を広げると、同じ幅でも省略や折り返しの位置が変わる。日本語、結合文字、右から左に書く言語と、100% および拡大 DPI で計測と描画を確かめる。
- 既存の DirectWrite と WebView を使う案を、同じ文書と表示条件で比較する。起動時間、メモリ使用量、Home やサイドバーのスクロール時の描画時間を測る。
- Windows 標準の編集欄やメニューまでそろえる場合は、IME、選択、元に戻す操作、キーボード操作とスクリーンリーダーを個別に検証する費用がかかる。

## 検討した案

- GDI の `SetTextCharacterExtra` を全画面に適用する案。文字の並び替えや字形の結合が必要な言語を壊すため採らない。文字の組版と間隔を扱える DirectWrite を候補とする。
- 既存の Direct2D と DirectWrite に描画全体を切り替える案。比較では 100% 表示の Home で文字間の隙間が見えやすくなった。効果はタブと拡大 DPI でそろわず、プライベートメモリも増えたため、共通の文字描画に絞った検証を優先する。
- GDI+ 上でファイル名だけを DirectWrite にする案。既存の強調表示と同じ方法で各ラベルを別のビットマップに描いて重ねると、指定した字間は広がったが、Home の描画時間が増え、選択枠の一部が隠れた。この合成方法は採らない。
- 透明なビットマップに文字だけを一括で描いて合成する案。背景と選択枠は維持できた。描画済みのバッファに直接重ねる方式でも選択枠は維持でき、追加のメモリが少なかった。
- UI 全体を CSS で描く案。既存のコントロールやナビゲーションの置き換えが必要になる。
- 標準の編集欄とメニューを一度に置き換える案。字間以外の操作に影響するため、別の判断とする。

## 関連 ADR

- [ADR-024「決定」](024-align-reader-controls.md#決定) のフォント設定と表示基準を引き継ぐ。

## 参照

- 2026-12-17 に対象範囲を所有者に確認した。 [現在の文字描画](../../../src/gui/Gfx.cpp) · [Home の文字設定](../../../src/HomePage.cpp)
- 2026-12-18 に `GfxCreate` の切り替えを使った Debug 版で、Home とタブを 96・120 DPI で比較した。計測値と条件はこの比較を記録したコミットに記載した。 [GDI+ の文字描画](../../../src/gui/GfxGdiplus.cpp) · [DirectWrite の文字描画](../../../src/gui/GfxDirect2D.cpp) · [Home の描画時間](../../../src/CanvasAboutUI.cpp) · [タブの描画](../../../src/gui/win/TabsCtrl.cpp)
- 2026-12-18 に GDI+ を使う Debug 版で、Home とタブのファイル名だけを DirectWrite で描く試作を比較した。字間は 0 と +0.6 DIP を使い、同じ組版方式で幅も計測した。90 件の履歴を使った描画時間と画像の比較条件は、この検証を記録したコミットに記載した。 [既存の文字合成 `D2DDrawBoldText`](../../../src/gui/GfxDirect2D.cpp)
- 2026-12-18 に Home とタブのファイル名を +0.6 DIP で一括描画する二つの試作を確認した。選択枠のピクセル比較、狭い窓の省略表示、90 件の履歴を使った描画時間とメモリは、この検証を記録したコミットに記載した。 [GDI+ の HDC 取得](https://learn.microsoft.com/en-us/windows/win32/api/gdiplusgraphics/nf-gdiplusgraphics-graphics-gethdc) · [Direct2D の透過描画](https://learn.microsoft.com/en-us/windows/win32/direct2d/supported-pixel-formats-and-alpha-modes)
- [DirectWrite の字間調整](https://learn.microsoft.com/en-us/windows/win32/directwrite/justification--kerning--and-spacing) · [GDI の複雑な文字体系への対応](https://learn.microsoft.com/en-us/windows/win32/gdi/complex-scripts) · [Windows の編集コントロール](https://learn.microsoft.com/en-us/windows/win32/controls/about-edit-controls)
- [Obsidian の UI スタイルと CSS 変数](https://docs.obsidian.md/css/about) · [公式の文字組み変数一覧](https://github.com/obsidianmd/obsidian-developer-docs/blob/main/en/Reference/CSS%20variables/Foundations/Typography.md) · [CSS の `letter-spacing`](https://developer.mozilla.org/en-US/docs/Web/CSS/Reference/Properties/letter-spacing)
