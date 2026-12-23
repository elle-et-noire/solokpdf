---
id: "033"
status: Accepted
date: "2026-12-06"
---

# ADR-033 設定画面を分類と行で示し、変更をその場で適用する

## 背景

SolokPDF Win32 の設定画面は、よく使う設定の表と、全設定を名前と値で並べる一覧を一つの画面に置いていた。値は一覧の中で編集し、下部の Save で適用と保存、Cancel で破棄した。テーマはプレビューし、Save で確定した（[ADR-015](015-centralize-app-settings.md)）。設定ファイルの名前で並ぶため、項目の意味は説明の行を読まないと分からず、変更が保存されたかは Save を押すまで決まらなかった。

所有者は 2026-12-06 に、設定画面を Obsidian の設定画面に似せるよう求めた（ADR-029 と同じ参照先）。あわせて、変更は Save や Cancel を介さずその場で適用すること、すべての設定を新しい画面に載せることを決めた。

制約として、設定ファイルの形式と項目名を変えない。テーマ、DPI、右から左の表示を保ち、すべてのテーマで読めるようにする。新しいネイティブの UI 部品は加えず、既存の一覧、入力欄、ドロップダウンとボタンを使う。

## 決定

設定画面は分類の一覧と設定の行で示し、変更は操作したときに適用して保存する。

- 左に分類の一覧を置き、Commonly used を先頭にする。上に検索欄を置く。検索中は右側にすべての分類から一致した設定を分類の見出しの下に並べる。
- 右側は分類名の下に、設定ごとに一行を置く。行には名前、控えめな色の説明、右端の操作部品を置く。名前は設定ファイルの名前から読みやすい語にする。
- 説明は平易な一文（必要なときだけ二文）にする。単位、形式、キー名などの技術的な補足と対応バージョンは設定の文書にだけ載せ、画面には出さない。
- 再起動するまで効かない設定は、説明の下に小さく控えめな色で Restart required と示す。開いている文書には効かず、次に開く文書から効く設定は、同じ形で Applies to documents opened after the change と示す。保存していない注釈を失わないよう、文書を自動では開き直さない。
- 窓の題名は Settings とする。Advanced Settings の名前はコマンド名にだけ残す。
- 行と操作部品は UI オートメーションの要素にする。行は名前と値、スイッチとドロップダウンは名前と状態を示す。分類の一覧、検索欄、ボタンも名前を持つ。
- 操作部品は値の種類で決める。真偽値はスイッチ、選択肢のある値・テーマ・ファイル選択はドロップダウン、文字列と数値は入力欄、色は見本と入力欄とする。配列は件数の要約と Edit in settings file にし、設定ファイルで編集する。
- スイッチと選択はその場で、入力欄は Enter かフォーカスを外したときに適用して保存する。Esc は入力を元に戻す。受け付けない入力は前の値を保ち、理由を行の下に示す。
- Save と Cancel は置かない。編集中でなければ Esc で画面を閉じる。テーマは選んだ時点で適用し、プレビューと取り消しの段階を設けない。
- Commonly used のテーマ選択、Follow Windows、Open Settings File と Configure Restricted Use… の入口は ADR-015 から引き継ぐ。入口のボタンは左側の分類の下に置く。
- キーボードでは Tab が分類、検索欄、行、ボタンの順に移る。分類は上下キーで切り替え、行のスイッチは Space で切り替える。

ng は凍結しており、従来の画面を残す。

## 影響

- 設定の意味を名前と説明で読め、分類から探せる。変更は画面を閉じても失われない。
- 操作した値はすぐに保存されるため、試しに変えて元に戻すには、値を戻すか行のメニューの既定値に戻す操作を使う。テーマの試し見はできなくなる。
- `-for-testing` の実行は従来どおり適用だけ行い、設定ファイルを書かない。設定ファイルの外部変更は開いている画面に反映する。
- 再起動が必要か、開き直しが必要かは設定の生成器の印で決まる。再起動の印は、開いている部品が設定を読み直さないことをコードで確かめた設定にだけ付け、次に開く文書や起動時にだけ読む設定には付けない。開き直しの印は、開いている文書に適用できないことを確かめた設定にだけ付ける。
- 仮想の部品は窓ごとに UI オートメーションの要素を集めて示す。要素は問い合わせのたびに画面の状態から作るため、表示と食い違わない。
- 入力欄とボタンの部品は ADR-019 のものを使う（[ADR-019](019-share-settings-dialog-controls.md)）。キー割り当ては Hotkeys 分類で編集する（[ADR-037](037-edit-hotkeys-in-settings.md)）。設定の行は高さが説明に合わせて変わるため、共有の行の高さを使わない。

## 検討した案

- 従来の一覧を残し、分類だけ足す案。名前と値の表では意味が読めない問題が残る。
- Save と Cancel を残し、画面の見た目だけ変える案。所有者は変更をその場で適用する形を求めた。
- 配列も画面で編集する案。配列ごとに専用の編集画面が要る。設定ファイルを開く入口で足りる。

## 関連 ADR

- この記録が置き換えた判断。テーマの選択と設定ファイルへの入口を引き継ぐ。 [ADR-015 の決定](015-centralize-app-settings.md#決定)
- 参照先とする Obsidian の見た目。 [ADR-029 の決定](029-follow-zotero-and-obsidian.md#決定)
- 共有する入力欄とボタンの部品。 [ADR-019 の決定](019-share-settings-dialog-controls.md#決定)
- スイッチの点灯と選択の色。 [ADR-026 の決定](026-mark-states-with-accent.md#決定)

## 参照

2026-12-06 に `9075c67ed` で実装し、Win32 Debug 版を非表示デスクトップで Light と Dark、100% で、Commonly used、Appearance と検索結果を撮影した。次のテストが成功することを確かめた。 [ad-hoc-settings-obsidian.ts](../../../tests/ad-hoc-settings-obsidian.ts) · [ad-hoc-b70-settings.ts](../../../tests/ad-hoc-b70-settings.ts) · [control-color-roles.ts](../../../tests/control-color-roles.ts) · [adv-settings-external-reload.ts](../../../tests/adv-settings-external-reload.ts) · [settings-restore-default.ts](../../../tests/settings-restore-default.ts) · [theme-control-background.ts](../../../tests/theme-control-background.ts) · [ad-hoc-e144-focus-restores.ts](../../../tests/ad-hoc-e144-focus-restores.ts)

- 分類、ラベル、操作部品の選択、入力の検査と適用。`kCatEntries`、`SettingCtrlFor`、`ParseSettingText`、`ApplySettingItems`。 [SettingsPage.cpp](../../../src/SettingsPage.cpp)
- 行の配置と描画。`LayoutPageRow`、`DrawPageRow`。 [SettingsPageDraw.cpp](../../../src/SettingsPageDraw.cpp)
- 画面とキー操作。`AdvancedSettingsWnd::ApplyPending`、`HandleEnterKey`。 [AdvancedSettingsDialog.cpp](../../../src/AdvancedSettingsDialog.cpp)
- 2026-12-07 に題名、説明、並び、再起動の表示と UI オートメーションを加えた。説明、技術的な補足と再起動の印は `Field.docNote`、`Field.restart`、`gSettingsNeedingRestart`。開き直しの印は `Field.reopen`、`gSettingsNeedingReopen`、`SettingNoteFor`。 [gen-settings.ts](../../../cmd/gen-settings.ts) · 仮想の部品の要素は `EnableVirtUia`、`SettingsUia`。 [VirtUia.cpp](../../../src/VirtUia.cpp)
- 可変の行の高さとスイッチ。`VirtListBox::SetRowHeights`、`PaintCtrlSwitch`。 [VirtCtrl.cpp](../../../src/gui/VirtCtrl.cpp) · [ChromeCtrl.cpp](../../../src/gui/win/ChromeCtrl.cpp)
- 2026-12-07 にフォントの設定（`UIFontName`、`TreeFontName`、`AIChat.FontName`、`EBookUI.FontName`、`ChmUI.FontName`）を、Default とインストール済みのフォントを並べ、入力で絞り込むドロップダウンにした。UI と目次のフォントは開いている窓にその場で適用し、再起動の印を外した。`SettingChoices::Font`、`AdvancedSettingsWnd::FilterChoices`、`UiFontsSnapshotTemp`。 [SettingsPage.cpp](../../../src/SettingsPage.cpp) · [AdvancedSettingsDialog.cpp](../../../src/AdvancedSettingsDialog.cpp) · [settings-live-apply.ts](../../../tests/settings-live-apply.ts)
- 2026-12-23 に `UIFontName`、`TreeFontName`、`AIChat.FontName` を優先順の一覧で編集できるようにした。`FontListWnd`。 [AdvancedSettingsDialog.cpp](../../../src/AdvancedSettingsDialog.cpp)
- 2026-12-07 に色の設定のスウォッチをクリックすると、注釈と同じ色パレットと **Custom...**（アプリ自前の色ダイアログ。Windows の ChooseColor はテーマに従わないため使わない）を開くようにした。`#aarrggbb` の設定はパレットの色でも透明度を保つ。`ShowColorSettingPopup`、`AdvancedSettingsWnd::OpenColorPicker`。 [Toolbar.cpp](../../../src/Toolbar.cpp) · [AdvancedSettingsDialog.cpp](../../../src/AdvancedSettingsDialog.cpp)
