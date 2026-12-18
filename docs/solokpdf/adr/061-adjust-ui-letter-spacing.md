---
id: "061"
status: Accepted
date: "2026-12-17"
---

# ADR-061 UI の字間を調整できるようにする

## 背景

同じフォントを指定しても、SolokPDF のファイル名は Obsidian より詰まって見えると所有者が報告した。SolokPDF の UI は自前で描く文字と、Windows が描く編集欄やポップアップを含む。所有者の要望は、入力欄やタブを含むアプリ全体の既定表示を読みやすくすること。テーマの追加字間は、この課題を調べる中で採用した任意の調整手段である。

比較開始時は、Home のファイル名とタブを GDI+ の `DrawString` で描いていた。同じフォントとサイズでも、DirectWrite に切り替えると字形の間に見える隙間が変わる。文字列の幅に現れる差は小さい。

## 決定

Home 一覧のファイル名は、追加字間が 0 でも DirectWrite で計測して描く。隣の列とクリップを分け、背景と検索の強調表示を保つ。

Home 検索、タブ、サイドバーのツリーは、役割に応じて既定の文字サイズに下限を設ける。下限は DPI に追従し、明示的なフォントサイズ指定を優先する。

テーマの `LetterSpacing` は 0〜3 DIP の追加字間を指定する。既定値は 0。字間を設定すると、Home、タブ、ツールバー、サイドバー、設定画面では、文字の計測と描画に同じ DirectWrite 組版を使う。GDI+ の描画順を保ち、重ならない文字はまとめて背景に重ねる。右から左へ読む文字のまとまりは既定の間隔を使い、字形の接続を保つ。

AI Chat とマニュアルの WebView では CSS の `letter-spacing` を使う。標準の編集欄とメニューは Windows が描く。

Obsidian のテーマやスニペットも CSS の `letter-spacing` を指定できる。公式の文字組み変数一覧には、UI 全体の字間専用の変数は掲載されていない。

## 影響

- 字間を広げると、同じ幅でも省略や折り返しの位置が変わる。日本語、結合文字、右から左に書く言語と、100% および拡大 DPI で計測と描画を確かめる。
- 字間を指定したテーマでは、文字の組版と描画に DirectWrite の処理時間とメモリが加わる。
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
- 2026-12-18 にテーマの字間設定を採用した。計測条件と結果は実装コミットに記載した。 [共通の文字組版](../../../src/gui/GfxDirect2D.cpp) · [GDI+ の描画順](../../../src/gui/GfxGdiplus.cpp)
- 2026-12-18 に Home 一覧のファイル名を DirectWrite に切り替えた。追加字間 0 での 96・120・144 DPI の比較結果は実装コミットに記載した。 [Home 一覧の描画](../../../src/HomePage.cpp)
- 2026-12-18 に AI Chat の入力文字を本文向けのサイズにし、Home と AI Chat の入力案内に背景に応じた文字色を使うようにした。複数行の入力案内はアプリが描く。 [AI Chat の入力欄](../../../src/AIChatPanel.cpp) · [入力案内の描画](../../../src/gui/win/Edit.cpp) · [Windows の文字組み](https://learn.microsoft.com/en-us/windows/apps/design/style/typography) · [複数行 Edit の入力案内に関する制約](https://learn.microsoft.com/en-us/windows/win32/controls/em-setcuebanner)
- 2026-12-18 に Home 検索、タブ、目次の既定文字を 96・120・144 DPI で比較した。目次の長い見出しは折り返し行が増える。 [画面ごとのフォント下限](../../../src/shared/AppSettings.cpp) · [タブの高さとフォント](../../../src/Tabs.cpp) · [Home 検索の配置](../../../src/HomePage.cpp)
- [DirectWrite の字間調整](https://learn.microsoft.com/en-us/windows/win32/directwrite/justification--kerning--and-spacing) · [GDI の複雑な文字体系への対応](https://learn.microsoft.com/en-us/windows/win32/gdi/complex-scripts) · [Windows の編集コントロール](https://learn.microsoft.com/en-us/windows/win32/controls/about-edit-controls)
- [Obsidian の UI スタイルと CSS 変数](https://docs.obsidian.md/css/about) · [公式の文字組み変数一覧](https://github.com/obsidianmd/obsidian-developer-docs/blob/main/en/Reference/CSS%20variables/Foundations/Typography.md) · [CSS の `letter-spacing`](https://developer.mozilla.org/en-US/docs/Web/CSS/Reference/Properties/letter-spacing)
