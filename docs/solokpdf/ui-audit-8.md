# Phase 8 設定画面の再評価

2026-12-27、Windows Debug 版 `029dd64fad`。**Commonly used の 8 項目を維持し、設定画面の高さと検索を優先して直す。** 項目名が分かれば、折りたたまれた設定も検索で見つかる。一方、選択肢やカテゴリの名前を入力しても、目的の設定が候補に出ない場合がある。

[画面を比較する](data/phase8/preview.html)（ローカルで開く） · [初期配置](data/phase8/layout.csv) · [再表示時の位置](data/phase8/bounds.csv) · [検索結果](data/phase8/search.csv)

## 1. 作業領域に収まる高さで開く

作業領域が 1920 × 1140 px、表示倍率が 200% の 4 条件すべてで、設定画面は 1298 × 1207 px になった。下端が 67 px はみ出し、左下の Help ボタンは高さ 52 px のうち 34 px が作業領域外に出た。Light と Dark で 1 条件ずつ高さを 1140 px に縮めると Help 全体が収まったが、同じ起動中に開き直すと 1207 px に戻った。

[AdvancedSettingsWnd::Create](../../src/AdvancedSettingsDialog.cpp) は前回の寸法を [LayoutAndSizeToContent](../../src/gui/Layout.cpp) に最小値として渡す。`PositionDialog` は位置だけを変える。次の修正では、枠を含めて作業領域に収め、入り切らないカテゴリは既存の一覧内でスクロールできるようにする。初回と再表示の両方で確認する。

## 2. 検索語から目的の設定に案内する

| 入力                                                                          | 現在の結果                               | 改善候補                                        |
| ----------------------------------------------------------------------------- | ---------------------------------------- | ----------------------------------------------- |
| [hotkeys](data/phase8/Dark-150-660-grid-hotkeys.png)                          | 0 件。左に同名のカテゴリがある           | Hotkeys を開く入口を示す                        |
| [keyboard shortcuts](data/phase8/Light-125-1280-query-keyboard-shortcuts.png) | 先頭は Vim、次は設定ファイルの Shortcuts | キー割り当てを編集できる Hotkeys を先に案内する |
| [dark](data/phase8/Light-150-660-grid-dark.png)                               | 0 件                                     | Theme を示す                                    |
| [fit width](data/phase8/Light-125-1280-query-fit-width.png)                   | Fit width percent だけ                   | Default Zoom から選べることも示す               |
| fit page                                                                      | コミックの倍率と印刷の自動回転           | Default Zoom も示す                             |

検索結果が 0 件だと右側が空白になる。該当なしと、検索語を消してカテゴリに戻れることを示したい。`keyboard shortcuts` を入力して Enter を押すと、別起動で確認した 4 条件すべてで `VimKeys` がオフからオンになった。設定はその場で反映されるため、候補の順序は操作結果にも影響する。

[RowMatches と BuildSearchRows](../../src/SettingsPage.cpp) は設定名、表示名、説明を照合し、カテゴリ順に結果を並べる。[Hotkeys](adr/037-edit-hotkeys-in-settings.md#決定) には独立したコマンド検索がある。設定検索にはこのページへの入口があればよく、個々のコマンドを並べる必要はない。

## 維持する点

- 初期表示の 8 項目と、展開後に加わる Vim、ファイル選択、LaTeX の計 11 項目は、表示名と設定名のどちらで検索しても対象が先頭に出た。調べた 72 通りの入力で、同じ設定名が結果に重複した例はなかった。
- 初回に 8 項目すべてが一覧内に収まったのは 16 条件中 10 条件。最小サイズでは全条件で先頭 5 項目が完全に見えた。末尾までスクロールして展開でき、カテゴリを切り替えた後も検索語を消した後も 11 項目が残った。

## 測定範囲

[非表示デスクトップ](testing.md#local-windows-runs)で `-for-testing` と専用の設定フォルダーを使用。既定配置、英語 UI、本体 660 × 760 または 1280 × 900 px、Light・Dark、100・125・150・200%（`SUMATRA_DPI_OVERRIDE`）。倍率は Windows の表示倍率相当。実機のモニター間移動とカスタムフォントは未確認。

配置 CSV の `fullRows` は設定一覧の表示領域に完全に収まる設定行数。作業領域からのはみ出しは `overhang` に別記した。位置 CSV は画面左上基準の px。検索 CSV は Light・125% で左上の検索欄に入力した文字列と結果の設定名を表示順に記録した。大文字小文字の違いと、該当なしを確認するための `nohitxyz` を含む。利用頻度や検索成功率の推定には使えない。
