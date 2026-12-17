---
id: "037"
status: Accepted
date: "2026-12-07"
---

# ADR-037 キー割り当ては設定画面の Hotkeys で編集し、その場で適用する

## 背景

SolokPDF Win32 では、キー割り当てを別の Keyboard Shortcuts ダイアログで編集していた。コマンドの一覧と割り当ての一覧を並べ、Add key でキーを取り込み、OK で設定の `Shortcuts` に書いて適用し、Cancel で破棄した。既定のキーは外せなかった。

設定画面は分類と行で示し、変更をその場で適用する形になった（[ADR-033](033-apply-settings-at-once.md#決定)）。所有者は 2026-12-06 に、Obsidian と同じく各操作のショートカットを自分で設定できるよう求めた。Obsidian は設定画面の Hotkeys で、コマンドごとの行にキーを並べ、その場で追加、削除、既定への復元を行う。

制約として、設定ファイルの `Shortcuts` の形式を変えない。既存の設定ファイルはそのまま読め、新しい版が書いた設定も従来の読み方で同じ意味になる。

## 決定

キー割り当ては設定画面の Hotkeys 分類で編集し、追加、削除、復元のたびに適用して保存する。Keyboard Shortcuts ダイアログは削除する。

- Hotkeys はコマンドごとに一行を置き、名前、割り当てたキー、追加ボタン、既定に戻すボタンを並べる。既定に戻すボタンは、キーが既定と異なるときだけ示す。
- 分類の上に専用の検索欄を置く。検索はコマンド名とキー（`Ctrl+K` など）の両方に一致する。
- 検索欄のキーボードボタンでキーを取り込み、その組み合わせに一致する行を表示する。絞り込みメニューでは割り当て済み、未割り当て、変更済みを選べる。
- 追加ボタンは次に押したキーを取り込み、Press keys… を示す。Esc で取り消す。ほかのコマンドが使うキーは保留として保存し、両方の割り当てを示す。保留中は現在のコマンドが実行される。現在の割り当てを外すと、最初に保留した割り当てが有効になる。強調したキーをクリックすると、そのキーの行に絞り込む。
- 外した既定のキーは、そのキーを `CmdNone` に割り当てた `Shortcuts` の項目で記録する。利用者の項目は同じキーの既定の割り当てより優先され、`CmdNone` は何も実行しない。この読み方は従来の版と同じで、形式を変えずに済む。キーの付け替えは、そのキーを持つ項目を除いてから新しい項目を足す。既定に戻すと、そのコマンドの項目と、そのコマンドの既定のキーを持つ項目を除く。
- 名前やツールバーのボタンを持つ項目は、キーを外しても項目を残す。
- 設定ファイルに同じローカルキーが複数あれば、実行時と同じく最後の有効な項目を割り当て済みと表示する。
- Customize Keyboard Shortcuts（`CmdCustomizeShortcuts`）は設定画面を Hotkeys で開く。
- 行と各ボタンは UI オートメーションの要素にする。行は名前とキーを示す。キーボードでは Enter と Space で取り込みを始め、Delete で既定に戻す。

ng は凍結しており、変更しない。

## 影響

- キーの変更は設定画面を閉じなくても効き、設定ファイルに残る。既定のキーも外せる。
- Hotkeys の Undo で直前のキー編集を戻せる。外部から設定が変わった時点で履歴を捨てる。
- 保留のキーは加速キー表に載せない。以前の版で設定を読む場合も、現在の割り当てを使う。
- 引数付きのコマンド（`CmdScrollDown 4` など）の割り当ては、引数ごとの別の行（「Scroll Down 4」）に示す。引数を取るコマンドの **+** は記録中に引数の入力欄を出し、そこに書いた引数でキーを足す。設定ファイルの形式は変えない（2026-12-07 に改訂。以前は画面から足せなかった）。
- 一覧には、キーで呼べるコマンドだけを載せる。引数が必須のコマンドや、マウスで対象を選ぶコマンドは載せない。コマンドパレットから外したコマンドでも、キーで呼べるものは載せる。
- 既定のキーとの比較は、起動中に組み立てたキーの表で行う。既定のキーを変える更新では、利用者が外したキーは外れたまま残る。

## 検討した案

- Keyboard Shortcuts ダイアログを残し、設定画面から開く案。変更の適用が OK と Cancel の段階を持ち、ADR-033 の方針と食い違う。
- 外したキーを新しい設定項目で記録する案。設定ファイルの形式が変わり、従来の版で意味が変わる。`CmdNone` の項目で足りる。
- 引数を入力する欄を行に置く案。行の数だけ欄が要り、Obsidian の形から離れる。使う人は少なく、設定ファイルで足りる。

## 関連 ADR

- 設定画面の分類と行、その場での適用。 [ADR-033 の決定](033-apply-settings-at-once.md#決定)
- 参照先とする Obsidian の見た目。 [ADR-029 の決定](029-follow-zotero-and-obsidian.md#決定)
- 削除したダイアログが共有していた部品。 [ADR-019 の決定](019-share-settings-dialog-controls.md#決定)

## 参照

2026-12-07 に Win32 Debug 版を非表示デスクトップで動かし、Light と Dark、100% で Hotkeys、取り込み中と検索結果を撮影した。キーの追加、付け替えの確認、既定のキーの削除と再起動後の保持、既定への復元、名前付きの項目の保持を次のテストで確かめた。 [ad-hoc-hotkeys.ts](../../../tests/ad-hoc-hotkeys.ts)

- キーの集計、追加、削除、復元。`CollectHotkeyState`、`AddHotkey`、`RemoveHotkey`、`ResetHotkeys`。 [Hotkeys.cpp](../../../src/Hotkeys.cpp)
- 行の並びと検索。`BuildHotkeyRows`。 [SettingsPage.cpp](../../../src/SettingsPage.cpp) · 行の配置と描画。`LayoutCommandRow`、`DrawCommandRow`。 [SettingsPageDraw.cpp](../../../src/SettingsPageDraw.cpp)
- 取り込みと付け替えの確認。`AdvancedSettingsWnd::RecordKey`、`HandleRecordingKey`、`ShowHotkeysSettings`。 [AdvancedSettingsDialog.cpp](../../../src/AdvancedSettingsDialog.cpp)
- 一覧に載せるコマンド。`IsHotkeyCmd`。 [CommandAvailability.cpp](../../../src/shared/CommandAvailability.cpp)
- 既定のキーと `Shortcuts` の重ね方。`AccelTablesBuilder`。 [Accelerators.cpp](../../../src/shared/Accelerators.cpp)
