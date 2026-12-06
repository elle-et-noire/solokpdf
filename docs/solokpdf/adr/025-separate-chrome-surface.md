---
id: "025"
status: Superseded
date: "2026-12-05"
---

# ADR-025 操作面を本文と別の色で示す

## 背景

SolokPDF Win32 は、ツールバー、サイドバー、選択中のタブ、ページの周囲を同じ色で描く。既定の `DocumentColorsFollowTheme = smart` ではページの地もその色になり、本文と周囲が一続きに見える。ページには枠も影もない。

サイドバーと本文、ツールバーと本文の間にも色の差や境界線がなく、どこまでが操作の領域かを色から読み取れない。タイトルバーとタブの帯、コマンドパレットなどの浮いた部品は、本文と別の色で描いている。

所有者は 2026-12-05 に、本文とその周囲は一体のまま保ち、ツールバーとサイドバーには面の差を付けると決めた。

## 決定

ページとその周囲は一つの面として同じ色で描き、ページに枠や影を付けない。Home も同じ面とする。

ツールバーとサイドパネル（サイドバー、AI Chat）は操作面として、本文から一段離した色で描き、本文との境界に線を引く。操作面の色はテーマごとに定め、テーマが指定しなければテーマの色から導く。

画面は、タイトルバーとタブの帯、操作面、本文の三つを色で区別する。選択中のタブは直下の面と同じ色にする。コマンドパレットなどの浮いた部品は、従来どおり最前面の色で描く。

## 影響

- 操作の領域と読む領域を色で見分けられる。本文の色とページの描画結果は変わらない。
- 組み込みテーマごとに操作面の色を確認する。操作面の上で、文字、選択、ホバー、境界線が読み取れること、タブの帯や浮いた部品との差が保たれることを確認する。本文が黒のテーマでは、操作面を明るい側に取る。
- 利用者定義のテーマは、操作面の色を指定しなくても読み込める。ハイコントラストでは Windows の色を使う。

## 検討した案

- ページを紙として、枠と影で周囲から分ける案。所有者が、本文と周囲を一体に保つ方針を選んだ。

## 関連 ADR

- この判断を置き換えた判断。 [ADR-028 操作面を本文と同じ色で描く](028-draw-chrome-as-canvas.md)
- 操作面に置く部品の寸法とアイコン。 [ADR-024 の決定](024-align-reader-controls.md#決定)
- 操作面の上で選択と使用中の状態を示す色。 [ADR-026 の決定](026-mark-states-with-accent.md#決定)

## 参照

2026-12-05 に Win32 Debug 版の Home と閲覧画面を Light と Dark で撮影し、`79eed5dd7` の実装と照合した。ツールバー、サイドバー、選択中のタブは本文の周囲と同じ `ThemeCanvasColor` だった。

2026-12-05 に、この ADR を Accepted にしたコミットの Win32 Debug 版を非表示デスクトップで撮影した。Light、Dark、Dracula、右サイドバーの Solarized Dark で、目次と AI Chat を開いて確認した。全組み込みテーマで、操作面と本文、タブの帯との比は 1.10 以上、浮いた部品との比は 1.06 以上だった。操作面上の文字の比は 4.65 以上、境界線と操作面の比は 1.50 以上だった。

同日、残りの操作面を実装したコミットの Win32 Debug 版を非表示デスクトップで Light、Dark、Dracula で撮影した。目次と AI Chat のスクロールバーの溝、検索バー、ツールバーを隠したときのメニューバーのホバーを確認した。

同日、署名バーとネイティブのメニューバーを Light と Dark で撮影した。ツールバーの下の署名バーでは境界線が一本、ツールバーを隠すと選択中のタブが署名バーの警告色、メニューバーがタブの帯の色だった。非表示デスクトップではメニューを開けず、メニューのホバーは撮影していない。

- 操作面の色 `ThemeChromeColor`、その上の入力欄 `ThemeChromeFieldColor`、境界線 `ThemeChromeEdgeColor`、選択中のタブ `ThemeActiveTabColorOn`。テーマのキーは `ChromeBackgroundColor`。 [Theme.cpp](../../../src/shared/Theme.cpp) · [gen-settings.ts](../../../cmd/gen-settings.ts)
- ツールバーの境界線 `PaintToolbarEdge`、分割バーの境界線 `VirtSplitter::Paint`、タブの色 `UpdateSelectedTabColor`。 [Toolbar.cpp](../../../src/Toolbar.cpp) · [VirtCtrl.cpp](../../../src/gui/VirtCtrl.cpp) · [SumatraPDF.cpp](../../../src/SumatraPDF.cpp)
- 選択中のタブとメニューバーのホバーが共有する直下の面 `StripSelectedColor`（署名バーは警告色も含む実際の色 `SigBarBgColor`）。 [SumatraPDF.cpp](../../../src/SumatraPDF.cpp) · [Menu.cpp](../../../src/Menu.cpp) · [SignatureUI.cpp](../../../src/SignatureUI.cpp)
- 本文の上に重なる操作面のうち、最も下の帯だけが境界線を引く `DrawsChromeEdge`。 [SumatraPDF.cpp](../../../src/SumatraPDF.cpp)
- タブがタイトルバーにないときのネイティブのメニューバー `NativeMenuBarOnMessage`。 [Menu.cpp](../../../src/Menu.cpp)
- スクロールバーの溝は走らせる面の色 `ThemeScrollbarColorOn`。目次とお気に入りは `VirtTree::GetBarSurface`、一覧は `ListScrollbarImpl::GetSurface`、サムネイルは `PaintThemedBar`、AI Chat は `UpdateAIChatScrollbar`。 [Theme.cpp](../../../src/shared/Theme.cpp) · [OverlayScrollbar.cpp](../../../src/OverlayScrollbar.cpp) · [AIChatPanel.cpp](../../../src/AIChatPanel.cpp)
- 署名バーの面と境界線 `PaintSigBarEdge`、検索バーの面 `PositionFindBar`（ツールバーの行では `WinSurface::Chrome`、ツールバーを隠すと `WinSurface::Raised`）。 [SignatureUI.cpp](../../../src/SignatureUI.cpp) · [FindBar.cpp](../../../src/FindBar.cpp)
- ページの枠と影を描かない `PaintPageFrameAndShadow`。 [Canvas.cpp](../../../src/Canvas.cpp)
- 操作面がテーマ切り替え後も本文の色と異なり、ツールバー、目次、お気に入り、選択中のタブ、目次のスクロールバーの溝で一致すること。 [サイドバーの色の試験](../../../tests/sidebar-theme-colors.ts) · [入力欄の色の試験](../../../tests/theme-control-background.ts)
- タブ、ツールバー、サイドバーの色の現行仕様。 [Chrome-style tabs](../features.md#chrome-style-tabs)
- ページと周囲の色の現行仕様。 [Theme page colors](../features.md#theme-page-colors)
- UI はテーマの色に従う。 [色の方針](../README.md#priority)
