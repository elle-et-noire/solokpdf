---
id: "027"
status: Superseded
date: "2026-12-05"
---

# ADR-027 画面の状態が変わっても操作の領域を増やさない

2026-12-06 に [ADR-030](030-show-annotation-tools.md) が置き換えた。注釈ツールを Edit PDF の間だけ表示する規則を、常に表示する規則に改めた。

## 背景

SolokPDF Win32 のサイドバーは、上・中・下の三つのパネルを縦に積める。目次を開いたままサムネイルを開くと二つ目のパネルが加わり、ビューを選ぶアイコン列と閉じるボタンが各パネルに一組ずつ並ぶ。

Edit PDF を有効にすると、注釈ツールがツールバーの 2 段目として現れ、サイドバーと本文が下がる。

文書のない Home にも閲覧用のツールバーが表示され、ページ番号欄、ページ送り、ズーム、検索が無効のまま残る。

いずれも、画面の状態が変わると操作の列や枠が増え、いま使う操作を配置から読み取りにくい。

## 決定

画面の状態が変わるときは、既存の操作領域の中身を入れ替え、領域を増やさない。

- サイドバーは一つのパネルとし、ビュー（目次、サムネイル、お気に入りなど）を一つの切り替え部品で選ぶ。ビューを選ぶとパネルの中身が替わる。
- Edit PDF の注釈ツールはツールバーの段の中に表示し、段を増やさない。幅が足りないときの優先順位は ADR-013 に従う。
- Home ではツールバーの段を残し、文書がなくても使える操作だけを表示する。

## 影響

- モード、ビュー、タブを切り替えても、本文とサイドバーの位置が動かない。
- 目次とサムネイルなど、複数のビューを同時には表示できなくなる。
- 複数のパネルを表示した状態で保存された設定も読み込め、そのうち一つのビューを表示する。ビューごとの表示切り替えコマンドとキー割当は引き続き使える。
- 利用者が定義したツールバーの配置と、注釈の保存・破棄の規則を保つ。

## 検討した案

- パネルの積み重ねを残し、切り替え部品だけを一つにまとめる案。狭い列を分け合うため各ビューの表示行数が減り、切り替える先のパネルを指定する操作が要る。
- Home でツールバーの段を隠す案。Home タブと文書タブを行き来するたびに段が増減し、画面が上下にずれる。

## 関連 ADR

- この記録を置き換えた判断。 [ADR-030 の決定](030-show-annotation-tools.md#決定)
- 操作のまとまりと、狭い画面での優先順位。 [ADR-013 の決定](013-group-controls-by-task.md#決定)
- ファイル履歴と Home の役割。 [ADR-016 の決定](016-browse-file-history-on-home.md#決定)
- 注釈編集を保存・破棄するときの規則。 [ADR-002 の決定](002-protect-unsaved-pdf-edits.md#決定)

## 参照

2026-12-05 に Win32 Debug 版の Home、閲覧画面、サムネイル表示、Edit PDF を撮影し、`79eed5dd7` の実装と照合した。

2026-12-05 に `73fa0d77b`、`2c9091dcb`、`8da37c7bf`、`b88be6fb4`、`18459ee4d`、`fc9c64f0b` で実装し、Win32 Debug 版を非表示デスクトップで Light と Dark で撮影した。目次→サムネイル→お気に入りの切り替え、幅 960 と 430 での Edit PDF の切り替えと配置中の注釈ツール、Home と文書のツールバーで、本文の上端が動かないことを確かめた。各変更を戻した版で次のテストが失敗し、戻さない版で成功することを確かめた。 [toolbar-wrap.ts](../../../tests/toolbar-wrap.ts) · [text-annotation-placement.ts](../../../tests/text-annotation-placement.ts) · [toolbar-tab-switch-pos.ts](../../../tests/toolbar-tab-switch-pos.ts) · [side-panels-narrow.ts](../../../tests/side-panels-narrow.ts) · [ai-chat-narrow-wrap.ts](../../../tests/ai-chat-narrow-wrap.ts)

- サイドバーのパネル。`sidebarPanel`、`ShowSidebarView`、`ToggleSidebarViewCmd`。 [SidebarPanel.cpp](../../../src/SidebarPanel.cpp) · [SumatraPDF.cpp](../../../src/SumatraPDF.cpp)
- 狭い窓でのサイドバーと AI Chat。`ShareSidePanelsDx`（後から開いたパネルを残す `SidePanelGivingWay` は ADR-042 で廃止）。 [SumatraPDF.cpp](../../../src/SumatraPDF.cpp)
- 積み重ね時代の保存項目。読み込み専用の `SidebarBottomView`、`ShowFavorites`、`ShowSidebarMiddle`。 [gen-settings.ts](../../../cmd/gen-settings.ts)
- 注釈ツールと Home のツールバー。`FitAnnotationTools`、`IsHomeToolbar`。 [Toolbar.cpp](../../../src/Toolbar.cpp)
