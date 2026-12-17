---
id: "024"
status: Accepted
date: "2026-12-05"
---

# ADR-024 閲覧画面の部品の表示基準を揃える

## 背景

SolokPDF Win32 の既定ツールバーは、幅 430 ピクセルでも主要操作が 1 段に収まる。ページ番号欄と目次の検索欄は高さや内側余白が異なり、隣接する操作に共通の寸法基準がない。同じ幅で目次を開くとサイドバーが窓のほぼ半分を占め、本文が狭くなる。

AI Chat パネルの選択欄、ボタン、入力欄は Windows 標準のコントロールで、枠と角、スクロールバーの形が自前で描くツールバーや目次と異なる。検索バーの入力欄は既定の Light テーマで Windows 標準の白い地と枠のままで、ツールバーのページ番号欄と揃わない。ツールバーのアイコンは線幅 1 の線画だが、タイトルバーのメニュー、タブやパネルを閉じるボタンは別々に描いており、線の太さが揃わない。タイトルバー左端のアプリアイコンは 125% 表示で約 17×13 ピクセルで、図柄の「PDF」を判読できない。目次のページ番号は章名と同じ色で、主従の差がない。

## 決定

PDF 閲覧時のツールバー、検索バー、サイドバー、AI Chat パネルに、部品の役割ごとに共通の表示基準を適用する。入力欄、選択欄、ボタンは高さ、内側余白、枠、角の丸みを揃える。操作のアイコンは、タイトルバーのメニューと閉じるボタンを含めて、線幅と表示サイズを揃えた一つの系統にする。タイトルバーにアプリアイコンは置かない。ボタンや行の間隔も揃える。ホバー・押下・選択・キーボードフォーカスは、ライトとダークの両方で状態を見分けられるようにする。寸法は論理単位で定め、DPI に合わせて拡大する。

文字の大きさは Windows の既定と利用者の設定に従う。ページ番号などの補助情報は、主となる文字より弱い色で示す。UI フォントと AI Chat の回答には、優先順にフォントを指定できる。Win32 の UI は最初のインストール済みフォントを選び、文字の補完は Windows に委ねる。AI Chat の回答は文字ごとに指定順で補完する。

窓が狭いときは、本文の表示幅を確保するよう目次の幅を調整する。章名は折り返しで読めるようにし、窓を広げれば利用者が指定した目次幅に戻す。AI Chat の置き場所は 2026-12-07 に [ADR-042](042-chat-below-in-narrow-window.md) で置き換えた。

## 影響

- 共通の表示基準を変えたときは、適用先の画面部品すべてで見え方を確認する。配置とサイズの変更では、保存済みのツールバー設定、入力中の値、選択とフォーカスを保つ。
- AI Chat の部品を揃える際は、キーボード操作、日本語入力、チャットの Vim 編集を保つ。
- 利用者がツールバーに指定した SVG アイコンは、そのまま描く。タスクバー、Alt+Tab、ダイアログのアプリアイコンは現行の図柄を保つ。システムメニューはタイトルバーの右クリックで開く。
- 補助情報の色は、読み取れるコントラストを下限として保つ。
- 実装の受け入れ時に、通常幅と狭い幅、ライトとダーク、標準と拡大 DPI で確認する。既定ツールバーの 1 段表示、目次を開いた状態の本文幅、章名の折り返し、Tab キーで移動した先のフォーカス表示を確認する。

## 検討した案

ツールバーと目次を個別に調整する案では、テーマや DPI の変更ごとに同じ調整が必要になり、部品間の差が再発しやすい。

## 関連 ADR

- 操作の順序とまとまり、狭い画面での優先順位。 [ADR-013 の決定](013-group-controls-by-task.md#決定)
- 設定画面での入力欄と一覧の表示基準。 [ADR-019 の決定](019-share-settings-dialog-controls.md#決定)
- チャット入力の Vim 編集。 [ADR-021 の決定](021-separate-chat-vim-editing.md#決定)
- 操作面の色。 [ADR-028 の決定](028-draw-chrome-as-canvas.md#決定)
- 選択と使用中の状態の色。 [ADR-026 の決定](026-mark-states-with-accent.md#決定)
- ツールバーとアイコンの系統と線幅、寸法と群の配置。 [ADR-029 の決定](029-follow-zotero-and-obsidian.md#決定)
- 狭い窓での AI Chat の置き場所。 [ADR-042 の決定](042-chat-below-in-narrow-window.md#決定)

## 参照

2026-12-05 に Win32 Debug 版の閲覧画面、検索バー、Edit PDF、AI Chat を Light と Dark で撮影し、`79eed5dd7` の実装と照合した。狭い窓での表示は 2026-11-29 の確認を参照した。 [B82 の検証](../testing.md#reader-controls-b82)

2026-12-05 に part A（タイトルバーのアイコン、操作用の記号、目次のページ番号、狭い窓）を `27850e995`、`122230bd4`、`08b2af92b`、`f8cae4812`、`0f3733d0e` で実装し、Win32 Debug 版を非表示デスクトップで Light と Dark、100% と 150%、幅 960 と 430 DIP、目次を開いた状態で撮影した。各変更を戻した版で次のテストが失敗し、戻さない版で成功することを確かめた。 [issue-6261.ts](../../../tests/issue-6261.ts) · [ad-hoc-caption-glyphs.ts](../../../tests/ad-hoc-caption-glyphs.ts) · [sidebar-theme-colors.ts](../../../tests/sidebar-theme-colors.ts) · [issue-1139.ts](../../../tests/issue-1139.ts)

2026-12-05 に part B（入力欄・選択欄・ボタンの共通基準、検索バーと AI Chat の部品、閉じるボタン、目次と AI Chat の幅の分け合い、章名とページ番号の間隔）を `14825f58b`、`c824dadd3`、`0af04ba48` で実装し、Win32 Debug 版を非表示デスクトップで Light と Dark、100% と 150%、幅 1100 と 430 DIP、目次・検索バー・AI Chat を開いた状態と、Tab キーでページ番号欄へ移したフォーカスを撮影した。検索バーの入力欄、AI Chat の選択欄、ページ番号欄と目次検索欄の高さ、章名の行の高さと間隔を、それぞれ戻した版でテストが失敗し、戻さない版で成功することを確かめた。チャット入力の日本語入力と Vim 編集は既存テストで確かめた。 [theme-control-background.ts](../../../tests/theme-control-background.ts) · [ad-hoc-toc-wrap-fit.ts](../../../tests/ad-hoc-toc-wrap-fit.ts) · [custom-ai-ui.ts](../../../tests/custom-ai-ui.ts)

- 役割ごとの寸法、色、描画。`GetCtrlMetrics`、`PaintCtrlFrame`、`kCtrlGapDip`。 [ChromeCtrl.cpp](../../../src/gui/win/ChromeCtrl.cpp) · [ChromeCtrl.h](../../../src/gui/win/ChromeCtrl.h)
- ページ番号欄とツールバーの寸法。`BuildToolbarLayout`。 [Toolbar.cpp](../../../src/Toolbar.cpp)
- 目次検索欄と章名の折り返し。`Search Bookmarks` の入力欄、`SidebarTree::SetWrapText`。 [TableOfContents.cpp](../../../src/TableOfContents.cpp) · [SidebarTree.cpp](../../../src/SidebarTree.cpp)
- 目次と本文の幅の制約。`RelayoutFrame`。 [SumatraPDF.cpp](../../../src/SumatraPDF.cpp)
- 検索バーの入力欄の現行仕様。 [Chrome-style tabs](../features.md#chrome-style-tabs)
- AI Chat の `DropDown`、`Edit`、ChromeCtrl のボタン（`NewCtrlButton`、`ApplyCtrlStyle`）。 [AIChatPanel.cpp](../../../src/AIChatPanel.cpp) · [DropDown.cpp](../../../src/gui/win/DropDown.cpp) · [ChromeCtrl.cpp](../../../src/gui/win/ChromeCtrl.cpp)
- ツールバーのアイコン（24 単位の枠、68 個中 64 個が線幅 1）、`DrawCaptionButton`、`VirtCloseButton`。システムメニューは `CB_SYSTEM_MENU` と `WM_NCRBUTTONUP` の処理。 [SvgIcons.cpp](../../../src/shared/SvgIcons.cpp) · [SumatraPDF.cpp](../../../src/SumatraPDF.cpp) · [VirtCtrl.cpp](../../../src/gui/VirtCtrl.cpp)
- 文字の大きさ。`GetAppFontSizeForDpi` と `UIFontSize`、`TreeFontSize`。 [AppSettings.cpp](../../../src/shared/AppSettings.cpp)
- アプリアイコンの図柄。 [Theme-colored icon](../features.md#theme-colored-icon)
