---
id: "028"
status: Superseded
date: "2026-12-06"
---

# ADR-028 操作面を本文と同じ色で描く

## 背景

ADR-025 により、SolokPDF Win32 はツールバーとサイドパネル（サイドバー、AI Chat）を、本文から一段離した操作面の色で描き、本文との境界に線を引いている。検索バー、署名バー、サイドパネルのスクロールバーの溝、選択中のタブも操作面の色に合わせた。

所有者は 2026-12-06 に、操作面の色の差と境界線がない元の見た目のほうが良いと判断した。面が分かれて線が増えた分、画面が細かく区切られて見える。

既定の Light テーマの本文の地は #f2f2f2 で、ページ、その周囲、ツールバー、サイドバーが薄い灰色になる。灰色の地は Light Gray テーマが別に提供している。

## 決定

ADR-025 を置き換え、ツールバー、サイドパネル、検索バー、署名バー、サイドパネルのスクロールバーの溝を、本文の周囲と同じ色で描く。操作面と本文の間に境界線を引かない。選択中のタブは直下の面の色とし、ツールバーがあれば本文の色になる。

テーマは操作面の色を個別に持たない。ADR-025 で追加したテーマのキー `ChromeBackgroundColor` は廃止し、利用者定義のテーマに残っていても読み込みを妨げず、無視する。

ページとその周囲は ADR-025 以前と同じく一つの面とし、枠も影も付けない。タイトルバーとタブの帯、コマンドパレットなどの浮いた部品は、従来どおり本文と別の色で描く。

Light テーマの地を #ffffff にする。ページ、その周囲、ツールバー、サイドバーが白になり、タブの帯は自身の色を保つ。Light Gray とその他のテーマの色は変えない。

## 影響

- 操作面と本文の境目は、色ではなく部品の配置と分割バーのホバー表示で示す。
- ツールバーやサイドバーの入力欄、選択欄、ボタンは、本文と同じ色の面の上でも枠で見分けられるようにする。選択、ホバー、フォーカス、スクロールバーの濃さは、白い地を含む全組み込みテーマで ADR-026 の下限を保つ。
- `ChromeBackgroundColor` を指定していた利用者定義のテーマは、操作面が本文の色になる。
- Light では、本文より明るく取る浮いた部品（コマンドパレット、ツールバーを隠したときの検索バー）の色も白になる。

## 検討した案

- ADR-025 を維持する案。所有者が、面の差と境界線のない見た目を選んだ。
- `ChromeBackgroundColor` を利用者定義のテーマ用に残す案。組み込みテーマが使わない分岐と、それに伴う境界線の要否の判断が残る。

## 関連 ADR

- [ADR-064「決定」](064-tint-side-panels.md#決定) がこの判断を置き換えた。

- 置き換えた判断。 [ADR-025 操作面を本文と別の色で示す](025-separate-chrome-surface.md)
- 操作面に置く部品の寸法と枠。 [ADR-024 の決定](024-align-reader-controls.md#決定)
- 操作面の上で選択と使用中の状態を示す色。 [ADR-026 の決定](026-mark-states-with-accent.md#決定)

## 参照

2026-12-06 に、所有者の判断を ADR-025 の実装（`ccc6daaa5`、`939e59008`、`f329278ac`）と照合した。

- 操作面の色 `ThemeChromeColor`、その上の入力欄 `ThemeChromeFieldColor`、部品の枠 `ThemeCtrlEdgeOn`。 [Theme.cpp](../../../src/shared/Theme.cpp)
- テーマのキーと組み込みテーマの色 `themesTxt`。 [gen-settings.ts](../../../cmd/gen-settings.ts) · [Theme.cpp](../../../src/shared/Theme.cpp)
- 選択中のタブとメニューバーのホバーの色 `StripSelectedColor`。 [SumatraPDF.cpp](../../../src/SumatraPDF.cpp)
- 操作面の色と境界線の試験。 [サイドバーの色の試験](../../../tests/sidebar-theme-colors.ts) · [入力欄の色の試験](../../../tests/theme-control-background.ts)
- タブ、ツールバー、サイドバーの色の現行仕様。 [Chrome-style tabs](../features.md#chrome-style-tabs)
- UI はテーマの色に従う。 [色の方針](../README.md#priority)

2026-12-06 の実装（`580150984` と、Light の地を白にした変更）で、Light、Dark、Dracula、Light Gray の 100% 表示を、目次と AI Chat と検索バーを開いた本文、ツールバーを隠して浮いた検索バー、Home で撮影した（Light はコマンドパレットも）。ツールバー、サイドバー、AI Chat、分割バーは本文と同じ色で、境界線はない。Light のコマンドパレットと浮いた検索バーは白い地の上で 1 px の枠だけで見分けられる。[sidebar-theme-colors](../../../tests/sidebar-theme-colors.ts)、[theme-control-background](../../../tests/theme-control-background.ts)、[theme-document-background](../../../tests/theme-document-background.ts)、[theme-type3](../../../tests/theme-type3.ts) が通った。単体テストは CI で確認する。
