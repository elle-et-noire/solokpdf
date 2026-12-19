---
id: "029"
status: Accepted
date: "2026-12-06"
---

# ADR-029 閲覧画面を Zotero と Obsidian の見た目にそろえる

## 背景

所有者は 2026-12-06 に「UI がまだ安っぽい」として、Microsoft Edge の PDF ビューアーのツールバーを真似る案を示した。この ADR の最初の版はその案を `Proposed` で記録し、`e8cb0d14f`、`34211ea0f`、`db3da7beb` で一段三群のツールバー、Fluent UI System Icons、ボタンの下に浮かぶ検索欄を実装した。

同日、所有者は参照先を Edge から Zotero 7 の PDF リーダーと Obsidian に替え、ツールバー、アイコン、パネル、全体の雰囲気をそれらに寄せると決めた。Zotero 7 のリーダーは、一段のツールバーの左にサイドバーの開閉、ズーム、ページ送りとページ番号欄、中央に注釈ツールと色の選択、右に検索と右パネルの開閉を置き、注釈ツールを常に表示する。元に戻す・やり直すのボタンは置かない。Obsidian は Lucide のアイコンを細い線で、普段は控えめな灰色で描き、ホバーと選択で本文の色にする。パネルは上端のアイコンのタブでビューを切り替え、項目の行はホバーと選択を角の丸い淡い塗りで示す。

制約として、ADR-013 の操作のまとまりと狭い窓での優先順位、ADR-002 の未保存の編集を守る規則、ADR-026 の選択と使用中を強調色で示す規則、ADR-028 の操作面を本文と同じ色で描き境界線を引かない規則を保つ。文字と記号は `ThemeAllColors_UnitTest` が確かめるコントラストの下限を満たさなければならない。保存済みの `ToolbarCustomLayout` と独自ボタンも従来どおり使えなければならない。Zotero（AGPL）と Obsidian のコードと画像は使えず、両者の名称も UI に表示できない。参照は公開されている画面とドキュメントに限る。

## 決定

SolokPDF Win32 の閲覧画面を、ツールバーは Zotero 7 のリーダー、アイコンとパネルと全体の雰囲気は Obsidian にそろえる。

- ツールバーは一段三群とする。左群はサイドバーの開閉 | ズームアウト、倍率入力欄、ズームイン、Fit Page、Fit Width | ページの表示、読み上げ | 前のページ、次のページ、ページ番号欄と総ページ数とする。中央群は注釈ツール、色のボタンとし、左群と右群の間の中央に置く。右群は Open、Print、Show in folder、Properties | 検索、右パネル（AI Chat）の開閉とする。検索ボタンはボタンの下に浮かぶ検索欄を開く。ツールバーと本文の間には線を引かない（ADR-028）。
- 倍率入力欄は Enter で確定し、Esc またはフォーカスが離れたときは表示中の倍率に戻す。Fit Page と Fit Width はページの表示形式を保つ。幅が足りないときはフィット操作と入力欄を順にツールバーのメニューへ譲る。
- 余裕があるときは、左群のページ表示の隣に Trim Empty Margins、ページ番号欄の後ろに閲覧履歴の戻る・進む、右群の検索の隣に Command Palette を表示する。幅が足りなくなると、余白を詰める、コマンドパレット、閲覧履歴の順で譲る。戻る・進むは一組として扱う。
- 注釈ツールは、文書が注釈を受け付ける間、中央群に表示する。ツールを選ぶと注釈を付けられる。色のボタンは使用中のツールの色を丸で示し、そのツールの色を選ぶドロップダウンを開く。保存のボタンは未保存の編集がある間だけ表示し、保存・別名保存・破棄に一度で届く。元に戻す・やり直すはツールバーから外し、Edit メニューとキー割当に残す。表示の規則は [ADR-031 の決定](031-annotate-without-mode.md#決定) で定める。
- 選択範囲へのハイライト、下線、波線、取り消し線は右クリックメニューから作成できる。中央群には、先にツールを選んで連続でマークできる蛍光ペンを置く。
- 狭い窓では ADR-013 に従い、使う頻度の低いボタンからメニューへ譲る。閲覧中の注釈ツールは主なボタンが残した幅だけを使い、入りきらないものはドロップダウンに回す。ツールが一つでも隠れる間はドロップダウンのボタンを表示し、入らなければ主なボタンを譲らせる。主なボタンを譲らせるのは、配置中のツールか表示中の保存のボタンのためだけとする（ADR-031）。
- 操作のアイコンは Lucide（ISC）を、使う図柄だけ `ext/` に取り込み、Obsidian と同じ 24 単位で線幅 1.75 で描く。タイトルバーの窓のボタンと、Lucide に対応する図柄がない操作は図柄を保ち、同じ線幅で描く。上流の構成は従来のアイコンを保つ。
- アイコンは普段は控えめな文字色で描き、ホバーで本文の文字色にする。タイトルバー、タブ、パネルの閉じるボタンと追加ボタンも同じにする。押されている状態と選択中は ADR-026 の強調色の塗りとする。
- 閲覧画面、Home の文書項目、タブ、AI Chat の回答欄を含む WebView の右クリックメニューは、共通の処理で操作のアイコンを付ける。項目と順序は操作の対象で決める。描画とキーボード操作は Win32 メニューに従う。Home の検索欄など Windows 標準の編集欄のメニューは、Windows の操作と言語に従う。
- パネル（サイドバーのビュー）は上端にアイコンのタブを置く。タブと項目の行は、ホバーと選択を角の丸い塗りで示し、行の間隔を広げる。パネルの見出しは控えめな文字色にする。AI Chat のパネルは見出しの行を置かない（2026-12-07 に [ADR-039](039-chat-panel-without-header.md) で置き換え）。
- タブは、選択中のタブを角の丸い上端で帯から立ち上げ、ほかのタブは帯に置いて題名を控えめな文字色にする。ホバーは角の丸い淡い塗りとする。スクロールバーのつまみは、普段はバーの中央の角の丸い細い棒とし、ホバーで Windows の太いバーにする。
- 固定した文書タブにはピンを表示し、まとめて閉じる操作から外す。固定状態はセッションに保存する。個別のタブを閉じる操作は固定中も使える。
- タブ切り替えでは次のページや読み込み表示を描くまで描画面を保つ。Markdown や CHM の表示面は、開く直前に背景を描く。

`ToolbarCustomLayout` が指定されている場合は、利用者の並びと折り返しを従来どおり保つ。既定の並びを書き出せるよう、群の間の伸びる空き `Spacer` とページの表示 `PageView` を名前に加え、`Spacer` を含む並びは既定と同じ形と寸法で一段に保つ。

## 影響

- 注釈ツールと色に閲覧中から一度で届く。保存・破棄の規則（ADR-002）は従来どおり働く。注釈の編集機能の読み込みは、ツールを選ぶか注釈を操作するまで行わない。
- 狭い窓では閲覧中の注釈ツールがドロップダウンに回り、主なボタンはドロップダウンのボタンの分だけ譲る。
- 普段のアイコンと見出しが控えめになるため、ホバーしたものと選択中のものが目立つ。控えめな文字色も文字のコントラストの下限を満たす。
- 行の高さが増えるため、目次とお気に入りに一度に表示できる行が減る。
- Lucide の出典、版、ライセンスを `ext/lucide/` と `ext/versions.txt` に残す。Fluent UI System Icons は使わなくなったため取り除いた。

## 検討した案

- Edge の PDF ビューアーにそろえる案（この ADR の最初の版）。所有者が参照先を Zotero と Obsidian に替えた。
- 注釈ツールを従来どおり Edit PDF の間だけ表示する案。Zotero のリーダーと同じ一度の操作で注釈を始められない。
- 元に戻す・やり直すをツールバーに残す案。Zotero のリーダーは置いておらず、注釈の編集にしか効かないボタンが閲覧中も場所を取る。
- Obsidian のようにスクロールバーを普段は隠す案（`Scrollbars = smart`）。既定値を変えると位置を示す表示が消え、既存の設定とテストの前提も変わる。

## 関連 ADR

- 既定配置は [ADR-062「決定」](062-stable-reader-toolbar.md#決定)、サイドパネルの色は [ADR-064「決定」](064-tint-side-panels.md#決定) で更新した。

- 操作のまとまりと、狭い画面での優先順位。 [ADR-013 の決定](013-group-controls-by-task.md#決定)
- 未保存の編集を守る規則。 [ADR-002 の決定](002-protect-unsaved-pdf-edits.md#決定)
- アイコンの系統と寸法の基準のうち、ツールバーとアイコンについてはこの ADR で定める。 [ADR-024 の決定](024-align-reader-controls.md#決定)
- 選択と使用中の状態の色。 [ADR-026 の決定](026-mark-states-with-accent.md#決定)
- 注釈ツールを表示する条件。 [ADR-031 の決定](031-annotate-without-mode.md#決定)（[ADR-030](030-show-annotation-tools.md) と [ADR-027](027-swap-chrome-content.md) を置き換え）
- 操作面の色と境界線。 [ADR-028 の決定](028-draw-chrome-as-canvas.md#決定)
- サイドバーの見出しの閉じるボタンと目次の検索。 [ADR-032 の決定](032-show-outline-search-on-request.md#決定)
- AI Chat のパネルの見出し。 [ADR-039 の決定](039-chat-panel-without-header.md#決定)

## 参照

2026-12-06 に所有者の依頼を、Zotero 7 のリーダーの公開ソース（`zotero/reader` の `toolbar.js`、参照のみ）、Obsidian の公開画面とドキュメントと照合した。

2026-12-06 に `588fa68a1`、`3d10e1e51`、`86b91b1d7`、`b8fbace53` で実装し、Win32 Debug 版を非表示デスクトップで Light と Dark、100%、幅 1400 と 430 DIP で、閲覧画面（サイドバーと AI Chat を開いた状態）、ツールを選んだ編集中、Home を撮影した。次のテストが成功することを確かめた。 [toolbar-wrap.ts](../../../tests/toolbar-wrap.ts) · [annot-undo-redo.ts](../../../tests/annot-undo-redo.ts) · [annot-color-dropdown.ts](../../../tests/annot-color-dropdown.ts) · [toolbar-hover-dropdown.ts](../../../tests/toolbar-hover-dropdown.ts) · `create-annot-enters-edit-mode.ts`（ADR-031 で削除） · [ad-hoc-caption-glyphs.ts](../../../tests/ad-hoc-caption-glyphs.ts) · [ad-hoc-e101-physical-moves.ts](../../../tests/ad-hoc-e101-physical-moves.ts) · [toc-hover-colors.ts](../../../tests/toc-hover-colors.ts) · [sidebar-theme-colors.ts](../../../tests/sidebar-theme-colors.ts) · [overlay-scrollbar-theme.ts](../../../tests/overlay-scrollbar-theme.ts)

2026-12-11 に所有者の依頼で Show in folder と Properties を右群に加えた。狭い窓ではこの二つが先に幅を譲る。 [ツールバーの配置](../../../src/shared/ToolbarCommon.cpp) · [回帰試験](../../../tests/toolbar-wrap.ts)

2026-12-15 に所有者が選択範囲に付ける四つの注釈ボタンを外し、空いた幅に閲覧操作を置くと決めた。 [ツールバーの配置](../../../src/shared/ToolbarCommon.cpp) · [右クリックメニュー](../../../src/Menu.cpp) · [回帰試験](../../../tests/toolbar-wrap.ts)

2026-12-17 に、初表示の PDF への切り替えでページの描画より先に背景色が出ることを、キャンバスの画素と描画ログで確認した。 [タブ切り替え](../../../src/SumatraPDF.cpp) · [キャンバス描画](../../../src/Canvas.cpp)

2026-12-17 に、所有者の依頼で、Win32 の操作を保ったまま WebView と閲覧画面の表示処理を `TrackContextMenu` にまとめた。 [メニューの表示](../../../src/Menu.cpp) · [WebView の項目判定](../../../src/gui/win/WebView.cpp)

2026-12-17 に所有者が提案した倍率入力欄とフィット操作を追加した。 [ツールバー](../../../src/Toolbar.cpp) · [既定の配置](../../../src/shared/ToolbarCommon.cpp)

- Lucide。 [lucide-icons/lucide](https://github.com/lucide-icons/lucide) · [LucideIcons.h](../../../ext/lucide/LucideIcons.h)
- 既定の並び `gSolokToolbarButtons`、注釈ツール `gPdfAnnotationButtons`、色のボタン `AnnotColorMenuId`。 [ToolbarCommon.cpp](../../../src/shared/ToolbarCommon.cpp)
- 注釈ツールの表示と編集の開始、色のボタン、狭い窓で譲るボタン。`SetPdfAnnotationsToolbarVisible`、`PickAnnotTool`、`ToolbarColorButton`、`FitAnnotationTools`。 [Toolbar.cpp](../../../src/Toolbar.cpp)
- アイコン。 [SvgIcons.cpp](../../../src/shared/SvgIcons.cpp)
- パネル。`UpdateViewIcons`。 [SidebarPanel.cpp](../../../src/SidebarPanel.cpp) · `VirtTree::Paint`。 [VirtTree.cpp](../../../src/VirtTree.cpp)
- タブとスクロールバー。`TabCtrl::Paint`。 [TabsCtrl.cpp](../../../src/gui/win/TabsCtrl.cpp) · `DrawRestingThumb`。 [OverlayScrollbar.cpp](../../../src/OverlayScrollbar.cpp)
