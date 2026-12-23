---
id: "026"
status: Accepted
date: "2026-12-05"
---

# ADR-026 選択と使用中の状態を強調色で示す

## 背景

SolokPDF Win32 は、選択行、押し込まれたボタン、ホバーを、面の色を文字色へ寄せた濃淡で描く。色相は面と同じで、選択と面のコントラストは 1.35 である。ツールバーや目次の地と近く、状態が目に入りにくい。

目次は既定で、現在のページにある項目とその親を、選択と同じ塗りで示す。複数の行が選択されたように見え、現在位置と選択を区別できない。

面と異なる色相は、アプリアイコンの黄色だけである。読書の進捗と検索一致に使っている。

## 決定

テーマごとに強調色を一つ定める。一覧の選択とキーボードフォーカスは強調色の色相で示す。強調色は進捗と検索一致の黄色とは別の色相にする。

一覧の選択は同じ色相の塗りと縁で示し、テーマが選択色を指定していれば優先する。ホバーは面の濃淡で示す。

選択中のアイコンボタンは、面を文字色へ寄せた塗りで示す。塗りはホバーより一段濃くし、ホバー中も選択の表示を保つ。ツールバー、サイドバー、Home、検索、AI Chat に適用する。

目次の現在位置は、選択の塗りとは別の印で示す。

適用範囲は、操作面、一覧、ダイアログの部品とする。ページ上の文字選択、検索一致、注釈の色には適用しない。ハイコントラストでは Windows の色を使う。

AI Chat では常に表示される入力欄の枠が目立ちすぎるため、フォーカスを細い中間色の枠で示す。

## 影響

- 一覧の選択とフォーカスを強調色で見分けられる。目次では現在位置と選択を区別できる。
- 組み込みテーマごとに、配色に合う強調色を選ぶ。塗りの上の文字はコントラスト 4.5、縁は面に対して 3 を下限として保つ。彩度の高いテーマで、選択が周囲から浮きすぎないことを確認する。
- 利用者定義のテーマは、強調色を指定しなくても読み込める。
- 実装時に、選択色の現行仕様と、色を検査する既存テストを更新する。

## 検討した案

- アプリアイコンの黄色を選択にも使う案。検索一致やハイライト注釈と見分けにくい。
- Windows のアクセントカラーを使う案。UI はテーマの色に従う方針に反し、テーマの配色と合わない組み合わせが生じる。

## 関連 ADR

- 状態を見分けられる表示の基準。 [ADR-024 の決定](024-align-reader-controls.md#決定)
- 選択とホバーを載せる操作面の色。 [ADR-028 の決定](028-draw-chrome-as-canvas.md#決定)

## 参照

2026-12-05 に Win32 Debug 版の閲覧画面を Light と Dark で撮影し、`79eed5dd7` の実装と照合した。

2026-12-05 に、この ADR を Accepted にしたコミットの Win32 Debug 版を非表示デスクトップで Light、Dark、Solarized Dark、Dracula、Greeny で撮影した。目次の選択行と現在位置の帯、表示中のサイドバービュー、押し込まれた Edit PDF とズームのボタン、コマンドパレットと Advanced Settings の選択行、ボタンのフォーカス枠を確認した。全組み込みテーマで、操作面、本文の地、浮いた部品の上の選択の塗りは面との比 1.35 から 1.39、塗りの上の文字は 4.69 以上、縁は 3.00 以上だった。Win32 の Edit PDF の注釈ツールは、配置中は無効になり選択状態を持たないため、撮影していない。

- 強調色 `ThemeStateAccentColor`、選択の塗り `ThemeSelectedColorOn`、縁 `ThemeSelectionEdgeOn`、フォーカス枠 `ThemeFocusColorOn`、ホバーと押下の灰色の段 `ThemeHoverColorOn`・`ThemePressedColorOn`、組み込みテーマの `AccentColor`。テーマのキーは `AccentColor`。 [Theme.cpp](../../../src/shared/Theme.cpp) · [gen-settings.ts](../../../cmd/gen-settings.ts)
- 目次の現在位置の帯 `OnTocItemStyle` の `markColor`、帯の描画 `VirtTree::Paint`。 [TableOfContents.cpp](../../../src/TableOfContents.cpp) · [VirtTree.cpp](../../../src/VirtTree.cpp)
- ボタンと一覧のフォーカス枠 `kColWinFocus`。 [VirtCtrl.cpp](../../../src/gui/VirtCtrl.cpp) · [DarkMode.cpp](../../../src/DarkMode.cpp)
- 2026-12-11 に AI Chat の部品を `CtrlFocus::Neutral` に変更した。 [AIChatPanel.cpp](../../../src/AIChatPanel.cpp) · [ChromeCtrl.cpp](../../../src/gui/win/ChromeCtrl.cpp)
- 2026-12-12 に所有者の指示で、選択中のアイコンボタンを面の濃淡で示すようにし、強調色の下線を廃止した。 [DarkMode.cpp](../../../src/DarkMode.cpp) · [VirtCtrl.cpp](../../../src/gui/VirtCtrl.cpp) · [Home の試験](../../../tests/ad-hoc-e88-home-focus-hover.ts)
- 2026-12-23 に所有者の依頼で、選択中のボタンの塗りのコントラストを 1.28 に下げた。`kPressedContrast`。 [Theme.cpp](../../../src/shared/Theme.cpp)
- 2026-12-24 に通常からホバー、ホバーから選択中のコントラスト比を揃えるため、ホバーの目標値を選択中の目標値の平方根（約 1.13）とした。`ThemeHoverColorOn`。 [Theme.cpp](../../../src/shared/Theme.cpp)
- 全組み込みテーマの塗り、文字、縁の下限と、塗りが灰色の段と異なること。 [Sumatra_ut.cpp](../../../src/tests/Sumatra_ut.cpp)
- 現在位置の帯が選択の塗りと異なり、強調色を指定したテーマで選択が強調色の色相になること。 [目次の現在位置の試験](../../../tests/toc-highlight-all.ts)

- 選択とホバーの色の導出。`ThemeSelectedColorOn`、`ThemeSelectionBg`、`ThemeSelectionEdgeOn`、`ThemeHoverColorOn`、`kSelectedContrast`。黄色は `ThemeAccentColor`。 [Theme.cpp](../../../src/shared/Theme.cpp)
- 選択色、縁、フォーカスの現行仕様とコントラストの下限。 [Selection colors](../features.md#selection-colors)
- 目次の現在位置の表示。`TocHighlightAllMatches`。 [TableOfContents.cpp](../../../src/TableOfContents.cpp) · [gen-settings.ts](../../../cmd/gen-settings.ts)
- UI はテーマの色に従う。 [色の方針](../README.md#priority)
