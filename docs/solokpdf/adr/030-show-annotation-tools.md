---
id: "030"
status: Superseded
date: "2026-12-06"
---

# ADR-030 注釈ツールを常に示し、操作の領域を増やさない

2026-12-06 に [ADR-031](031-annotate-without-mode.md) が置き換えた。Edit PDF モードをなくし、ツールを選んでもモードに入らない規則に改めた。この記録のほかの規則は ADR-031 が引き継いだ。

## 背景

[ADR-027](027-swap-chrome-content.md) は、画面の状態が変わっても操作の領域を増やさないと決めた。サイドバーは一つのパネルでビューを切り替え、Edit PDF の注釈ツールはその間だけツールバーの段の中に表示し、Home ではツールバーの段を残す。

所有者は 2026-12-06 に、ツールバーを Zotero 7 のリーダーにそろえると決めた（[ADR-029](029-follow-zotero-and-obsidian.md)）。Zotero のリーダーは注釈ツールと色の選択を常に中央に表示し、ツールを選ぶだけで注釈を始められる。ADR-027 の「Edit PDF の間だけ表示する」規則と両立しないため、規則を置き換える。

制約として、ADR-013 の狭い窓での優先順位と、ADR-002 の未保存の編集を保存・破棄する規則を保つ。注釈の編集機能の読み込みは、閲覧だけの操作で始めない。

## 決定

画面の状態が変わるときは、既存の操作領域の中身を入れ替え、領域を増やさない。注釈ツールは編集中でなくても示す。

- サイドバーは一つのパネルとし、ビュー（目次、サムネイル、お気に入りなど）を一つの切り替え部品で選ぶ。ビューを選ぶとパネルの中身が替わる。
- 注釈ツールは、文書が注釈を受け付ける間、ツールバーの段の中に表示し、段を増やさない。ツールを選ぶと Edit PDF に入る。Edit PDF の切り替えは残し、入っている間はその状態を示す。
- 保存のボタンは編集中か未保存の編集がある間だけ表示し、保存・別名保存・破棄に一度で届く。
- 閲覧中の注釈ツールは主なボタンが残した幅だけを使う。Edit PDF の間は ADR-013 の優先順位で主なボタンを譲らせて注釈ツールの幅を作る。入りきらないツールはドロップダウンに回し、ドロップダウンのボタンは主なボタンを譲らせてでも表示する。
- Home ではツールバーの段を残し、文書がなくても使える操作だけを表示する。

## 影響

- 閲覧中から一度の操作で注釈を始められる。編集の開始は従来どおり Edit PDF への切り替えで、未保存の編集を守る規則（ADR-002）は変わらない。
- 文書を開いたときに注釈ツールが表示され、狭い窓では主なボタンが残した幅の分だけ示される。
- モード、ビュー、タブを切り替えても、本文とサイドバーの位置が動かない。目次とサムネイルなど、複数のビューは同時に表示できない。
- 複数のパネルを表示した状態で保存された設定も読み込め、そのうち一つのビューを表示する。ビューごとの表示切り替えコマンドとキー割当、利用者が定義したツールバーの配置は引き続き使える。

## 検討した案

- ADR-027 の規則のまま、注釈ツールを Edit PDF の間だけ表示する案。Zotero のリーダーと同じ一度の操作で注釈を始められない。
- 注釈ツールを常に表示し、選んでも Edit PDF に入らない案。編集の開始が配置から読み取れず、保存・破棄の操作に届く時点がはっきりしない。
- パネルの積み重ねを残す案、Home でツールバーの段を隠す案。ADR-027 で見送った理由（各ビューの行数の減少、段の増減による画面のずれ）は変わらない。

## 関連 ADR

- この記録を置き換えた判断。 [ADR-031 の決定](031-annotate-without-mode.md#決定)
- 置き換えた記録。 [ADR-027](027-swap-chrome-content.md)
- 閲覧画面の見た目とツールバーの構成。 [ADR-029 の決定](029-follow-zotero-and-obsidian.md#決定)
- 操作のまとまりと、狭い画面での優先順位。 [ADR-013 の決定](013-group-controls-by-task.md#決定)
- ファイル履歴と Home の役割。 [ADR-016 の決定](016-browse-file-history-on-home.md#決定)
- 注釈編集を保存・破棄するときの規則。 [ADR-002 の決定](002-protect-unsaved-pdf-edits.md#決定)

## 参照

2026-12-06 に `3d10e1e51` で実装し、Win32 Debug 版を非表示デスクトップで Light と Dark、幅 1400 と 430 DIP で、閲覧中と、ツールバーでツールを選んだ編集中を撮影した。次のテストが成功することを確かめた。 [toolbar-wrap.ts](../../../tests/toolbar-wrap.ts) · [annot-undo-redo.ts](../../../tests/annot-undo-redo.ts) · [annot-color-dropdown.ts](../../../tests/annot-color-dropdown.ts) · `create-annot-enters-edit-mode.ts`（ADR-031 で削除） · [toolbar-hover-dropdown.ts](../../../tests/toolbar-hover-dropdown.ts)

- 注釈ツールの表示と編集の開始。`ToolbarUpdateStateForWindow`、`SetPdfAnnotationsToolbarVisible`、`PickAnnotTool`、`FitAnnotationTools`。 [Toolbar.cpp](../../../src/Toolbar.cpp)
- サイドバーのパネル。`sidebarPanel`、`ShowSidebarView`。 [SidebarPanel.cpp](../../../src/SidebarPanel.cpp)
- Home のツールバー。`IsHomeToolbar`。 [Toolbar.cpp](../../../src/Toolbar.cpp)
