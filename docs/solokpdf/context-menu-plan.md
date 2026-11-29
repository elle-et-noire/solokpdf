# SolokPDF のコンテキストメニュー改善計画

SolokPDF Win32 の右クリックを、押した行・ページ・タブの操作と、その部品の表示設定への入口にする。
お気に入りの誤削除と右クリックによる通常操作の発火を先に直し、次に F12 目次から
「現在の項目だけをハイライト」を切り替えられるようにする。残りは以下の順で進める。

## 新しいセッションでの進め方

1. [agents.md](../../agents.md)、[SolokPDF の文書案内](README.md)、[バックログ B80](backlog.md#open)、
   [テスト手順](testing.md#local-windows-runs)を読む。棚卸し時の HEAD は `08904f155`。
   現在の HEAD と作業ツリーを確認し、既に取り込まれた変更は再現試験で確認する。
2. 下の未完了工程の先頭から着手する。各項目について、現行の表示・実行対象を確認し、既存コマンドと
   テストを再利用して実装する。修正後は実際にポップアップを開き、項目を選んだ結果まで確かめる。
   通常の実装判断はコードと受け入れ条件から決めて進む。
3. 工程内で独立して検証できる変更は分けてコミットする。確認結果はこの計画のチェック欄と
   該当コミットまたはテスト実行に残す。環境や製品判断で止まる項目は、再現条件・残作業・必要な判断を
   B80 に記録し、続行できる項目を進める。コミットと通常 push はリポジトリの規約に従う。

対象は [SolokPDF の Win32 構成](README.md)と、その動作に必要な共通コード。PDFium と MuPDF の既存の
対応差、文書形式ごとの制約、権限、ユーザー設定の保存形式、キーバインドを保つ。既存の
[メニュー再編](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#win32-menu-reorganization-2026-11-20)で短くした操作経路を基準にする。
長期に維持する責務・互換性・所有権の判断が変わる場合は、[ADR ガイド](adr/README.md)に従う。

## メニューの共通仕様

- マウスではヒットした対象、メニューキーと `Shift+F10` ではフォーカス中の対象を使う。
  余白は部品全体の操作を開く。複数選択の内側を押したときはその選択を使い、外側の行を押したときは
  その行を使う。削除や置換には、対象名や件数を表示できる経路を選ぶ。
- 対象に直接作用する操作を先頭に置く。パネルや文書全体の操作は区切って示す。
  チェックは現在の設定と同期し、使える対象がない項目と空のサブメニューは整理する。
  同じ操作には既存の名称、翻訳キー、アクセラレーターを使う。
- 再読み込み、タブ切替、一覧の再構築、ウィンドウ終了がポップアップ中に発生しても、
  実行時に元の対象が有効か確認する。ポインターだけで寿命を保証できない箇所は安定した識別子を
  保持する。クリック座標が必要な操作には、ポップアップが開く前の位置を渡す。
- 既存メニューの表示・権限条件は [CommandAvailability.cpp](../../src/shared/CommandAvailability.cpp)、
  座標の引き渡しは [MenuCommon.cpp](../../src/shared/MenuCommon.cpp)、本体の構築は
  [Menu.cpp](../../src/Menu.cpp)から追う。別の面に同じ操作を足す場合も既存の実行処理を使う。
  コマンド追加や生成コードの更新は [agents.md](../../agents.md) に従う。

## 1. 誤操作を防ぐ

- [x] **お気に入りの削除対象。** 同一 PDF の1ページ目を Alpha、2ページ目を Beta として登録する。
      Alpha で検索した結果から「お気に入りから削除」を選ぶと、棚卸し時は2件とも消えた。
      検索結果の最上位行も個別のお気に入りとして扱い、Beta が残ることを確認する。未検索の文書グループ
      には「この文書のお気に入りをすべて削除」を表示し、個別行と区別する。削除時は一覧が更新されて
      いても対象を再確認する。 [行の生成](../../src/shared/FavoritesCommon.cpp) · [実行処理](../../src/Favorites.cpp) ·
      [検証結果](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#b80-favorites-context-menu-2026-11-29)
- [x] **Home の余白。** 行を選び、一覧とサムネイルの両方で余白・見出しを右クリックする。
      棚卸し時は選択行のファイル削除まで表示された。マウスの行メニューは当たったファイルに限定する。
      キーボード起動では選択行の脇に行メニューを出す。メニューを開いた後に選択を変えても、
      既に開いたメニューの対象は維持する。 [Home の入力](../../src/CanvasAboutUI.cpp) · [実行処理](../../src/Menu.cpp) ·
      [検証結果](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#b80-home-context-menu-2026-11-29)
- [x] **右ボタンによる通常操作。** ツールバーの「開く」の右クリックでファイル選択が起動する現象を
      再現する。共通の仮想ボタンと各ハンドラーを確認し、左クリックの通常操作と、右クリック専用の
      ドロップダウンを区別する。ツールバー、サイドバー、検索、選択・注釈ツールバー、ダイアログの
      通常ボタンを対象にする。ズーム、読み上げ、注釈色、注釈保存の既存ドロップダウン、右ドラッグや
      プレゼンテーションのページ送りなど、専用に割り当てられた動作を確認する。
      [共通入力](../../src/gui/VirtCtrl.cpp) · [ツールバー](../../src/Toolbar.cpp) ·
      [検証結果](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#b80-virtual-buttons-and-custom-colors-2026-11-29)
- [x] **本文の注釈。** 別の注釈が選択中でも、切り取り・コピー・削除は右クリックで指定した注釈だけに
      作用する。余白、コピー非対応の注釈、対象が消えた場合も確認する。キーバインドで呼ぶ既存操作は
      その経路の対象規則を保つ。注釈一覧でポップアップ中に一覧が更新された場合も同様に確かめる。
      [本文の実行処理](../../src/SumatraPDF.cpp) · [注釈一覧](../../src/AnnotFilterToolbar.cpp) ·
      [検証結果](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#b80-annotation-context-menus-2026-11-29)
- [x] **カスタム色見本。** 右クリックで開くメニューに「この色を削除」を置く。Esc で閉じても色が
      残り、項目を選ぶと押した色だけ消えることを確認する。 [色見本](../../src/ChangeColorDialog.cpp) ·
      [検証結果](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#b80-virtual-buttons-and-custom-colors-2026-11-29)

## 2. F12 目次とサイドバー

- [x] **ハイライト設定。** 目次の行・余白・見出しから「現在の項目だけをハイライト」を選べるように
      する。チェックは既存設定 `TocHighlightAllMatches = false` のときに点灯する。保存形式と既定値は
      現行どおり。設定画面・`=` パレットから変えた場合も同じ値を表示する。切り替えたその場と
      他の開いているウィンドウで、同一ページの別項目と祖先の追加ハイライトが消える／戻ることを確認する。
      ページ位置、展開状態、検索語は保つ。既存の設定適用処理と目次の再描画を使う。
      非表示デスクトップの Debug 版で PDFium・MuPDF ともに、実メニューでの両方向の切替、2 窓の描画、
      設定画面とパレットからの反映、閲覧状態の保持、再起動後のチェックと描画を確認した。
      [目次](../../src/TableOfContents.cpp) · [設定適用](../../src/shared/AppSettings.cpp) ·
      [検証結果](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#b80-bookmark-highlight-menu-2026-11-29)
- [x] **目次の行と余白。** 行では移動・見出しのコピーと、対象に応じた章操作・お気に入り・リンク・添付を
      提供する。「同じ階層を折りたたむ」は行のみ。余白から全体の展開・折りたたみ、階層指定、現在ページの
      項目への移動、検索欄へのフォーカス、検索解除を実行できる。非表示デスクトップの Debug 版で実メニューを
      開き、クリックした別行、余白、メニューキーと `Shift+F10` の対象を確認した。行・余白・見出しの
      ハイライト切替も確認した。目次再構築中の取り消しは ASan でも確認した。ページ番号と折り返しの
      表示対応は [B81 の検証記録](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#b81-virtual-bookmark-labels-and-wrapping-2026-11-29) を参照する。
      [目次メニュー](../../src/TableOfContents.cpp) · [検証結果](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#b80-bookmark-row-and-blank-space-menus-2026-11-29)
- [x] **サムネイル。** 右クリックしたページに移動、お気に入り追加・削除、画像として保存、PDF の
      ページ抽出を、既存処理が対応する形式で出す。アクティブページと別のサムネイルで実行対象を確認する。
      サイドバーとサムネイルナビゲーションで共通操作の名称とページの選び方をそろえる。
      非表示デスクトップの Debug 版で PDFium と MuPDF を使い、両方の画面で表示中の 1 ページ目とは別の
      2 ページ目を右クリックした。移動先、お気に入り、PNG の寸法と色、抽出 PDF のページ数と本文が一致した。
      余白は「閉じる」、メニューキーと `Shift+F10` は選択中のサムネイルを対象とすることも確認した。
      [ページサムネイル](../../src/PageThumbnails.cpp) · [既存 PDF ツール](../../src/PdfTools.cpp) ·
      [検証結果](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#b80-thumbnail-context-menus-2026-11-29)
- [x] **お気に入り。** 行に移動・別タブで開く、文書グループに展開・折りたたみ、余白に
      並べ替え・検索解除・管理を出す。サイドバー版とタブ版で共有する。
      [お気に入り](../../src/Favorites.cpp) · [検証結果](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#b80-favorites-menu-actions-2026-11-29)
- [x] **サイドバー見出し。** 利用可能なビューの切替、閉じる、自動で隠す、表示中のビューの設定を置く。
      スクロールバー表示方式の適用範囲を明記する。署名行は詳細と利用可能な証明書、
      レイヤー行は表示・非表示、レイヤーパネルには既定表示への復帰を用意する。
      [サイドバー](../../src/SidebarPanel.cpp) ·
      [署名](../../src/SignatureUI.cpp) · [レイヤー](../../src/LayersUI.cpp) ·
      [検証結果](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#b80-sidebar-header-signature-and-layer-menus-2026-11-29)

## 3. 本文の対象別メニュー

- [x] **ページ内とページ外。** ページ内ではクリックしたページの操作、ページ外では合わせ方・倍率・
      表示形式を出す。右クリックのページ選択は押したページのテキストに作用するようにし、既存の
      「現在のページを選択」のショートカットはアクティブページに作用させる。選択がないときに
      「選択の操作」から文書全体の単語集計が始まる経路を整理する。 [本文](../../src/Menu.cpp) ·
      [選択](../../src/shared/Selection.cpp) · [検証結果](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#b80-page-and-outside-page-menus-2026-11-29)
- [x] **テキストと矩形。** 選択の上では、テキストのコピー・ハイライト、矩形の画像コピー・保存を
      先頭にする。選択外では押したリンク・画像・注釈などを優先する。「選択範囲を画像として保存」と
      埋め込み画像の「画像を保存」を区別する。読み上げは選択範囲・クリック位置・現在の表示位置を
      項目名と条件で区別し、カスタム選択ハンドラーや注釈スニペットを使える条件で表示する。
      [選択メニュー](../../src/Menu.cpp) · [読み上げ](../../src/ReadAloud.cpp) ·
      [検証結果](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#b80-selection-and-object-context-menus-2026-11-29)
- [x] **リンク・添付・画像・フォーム・注釈。** 外部リンクは開く・アドレスをコピー、内部リンクは
      リンク先へ移動、添付は対応する開く・保存を出す。画像の編集項目とフォーム操作は、エンジン・
      対象・権限で絞る。フォームの強調表示はページ側、テキスト欄の操作は標準の編集メニューに置く。
      注釈を押したときはコメントの編集・削除など対象操作を上段に、新規作成と文書全体の保存・破棄を
      別の段に置く。全画面からの復帰経路は維持する。 [本文の実行処理](../../src/Menu.cpp) ·
      [検証結果](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#b80-selection-and-object-context-menus-2026-11-29)

## 4. タブ、Home、ツールバーとメニューバー

- [x] **タブ。** 非アクティブタブの閉じる・複製・プロパティ等の対象を保ち、そのタブの移動・
      再読み込み・名前変更への入口を加える。空き領域に新しいタブ、閉じたタブを開き直す、タブグループの
      保存・復元を出す。閉じられる特殊タブに閉じるを出す。未保存・ファイル消失・異なるウィンドウでの
      利用条件を確認する。 [タブ](../../src/Tabs.cpp) · [メニュー定義](../../src/Menu.cpp) ·
      [検証結果](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#b80-tab-and-menu-bar-actions-2026-11-29)
- [x] **Home。** 行に新しいタブ／ウィンドウで開く、パスをコピーを加え、履歴削除とファイル削除を
      区別する。余白と表示切替には一覧／サムネイル、並べ替え、読書進捗の表示を置く。
      [Home](../../src/HomePage.cpp) · [行メニュー](../../src/Menu.cpp) ·
      [検証結果](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#b80-home-row-and-view-actions-2026-11-29)
- [x] **ツールバーと検索。** ツールバーの余白に表示方式・位置・サイズ・ボタン構成への入口を置く。
      検索バーには履歴・検索条件・独立ウィンドウへの切替、検索結果の行には一致箇所へ移動・抜粋を
      コピー、選択ツールバーには表示とボタン構成への入口を置く。入力欄は標準の編集メニューを使う。
      [ツールバー](../../src/Toolbar.cpp) · [検索バー](../../src/FindBar.cpp) ·
      [検索結果](../../src/FindWindow.cpp) · [選択ツールバー](../../src/SelectionToolbar.cpp) ·
      [検証結果](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#b80-toolbar-and-find-menus-2026-11-29)
- [x] **メニューバー。** 「表示 → 画面構成」からサイドバーの各ビューとスクロールバーの設定に
      到達できるようにする。タブグループをお気に入りから「ファイル → タブ」へ移し、タブバーの
      空き領域からも同じ操作を出す。既存のトップレベル順序を保ち、再表示時の動的項目、メニューバー
      非表示時のキーボード経路、全画面版、タイトルバーのシステムメニューを確認する。 [構築処理](../../src/Menu.cpp) ·
      [検証結果](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#b80-tab-and-menu-bar-actions-2026-11-29)

## 5. 一覧と補助ビュー

- [x] **注釈一覧と PDF 結合。** 注釈一覧にページへ移動と複数削除の対象件数を出す。結合の
      ページ行では除外・復元・回転等を選択ページに作用させ、余白ではファイル追加・貼り付けなどを
      出す。メニューキーと `Shift+F10` でも同じ対象を使う。 [注釈一覧](../../src/AnnotFilterToolbar.cpp) ·
      [結合](../../src/MergePdf.cpp)
- [x] **ファイル選択と管理画面。** ファイル行には開く・別タブで開く・パスのコピー・場所を表示・
      削除、フォルダー行には開く、余白には更新・上の階層へ移動を、実行条件に応じて出す。
      タブグループ一覧には復元・削除、設定とショートカット一覧には行単位のコピー・編集・既定値への
      復元を用意する。全体リセットしかない画面では、個別リセットの表示と実行範囲が一致する場合に出す。
      [ファイル選択](../../src/NavFilesInFolder.cpp) · [タブグループ](../../src/TabGroupsManage.cpp) ·
      [設定](../../src/AdvancedSettingsDialog.cpp) · [ショートカット](../../src/ShortcutsDialog.cpp)
- [x] **Hex 表示。** 押した位置のオフセットと表示中のバイトをコピーできるようにする。
      [Hex 表示](../../src/HexView.cpp)
- [x] **WebView。** マニュアル、ブラウザー表示の文書、AI チャットで、選択テキストの
      コピーとリンクの操作を、対象・権限に応じて出す。既存のホストと URL 判定を使う。対象や権限を
      ホストから取得できない場合は、使える操作と残る依存を記録する。マニュアルのウィンドウは
      埋め込みの試験ページで確認した。実マニュアルの確認には `sumatra-website` が必要。
      [WebView](../../src/gui/win/WebView.cpp) · [文書ビュー](../../src/gui/win/BrowserDocView.cpp)
      · [WebView2 のメニューイベント](https://learn.microsoft.com/en-us/microsoft-edge/webview2/how-to/context-menus)
      · [検証結果](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#b80-list-and-auxiliary-view-menus-2026-11-29)

## 工程ごとの検証

[ローカル試験手順](testing.md#local-windows-runs)に従い、変更した C/C++ と TS を指定の書式で整える。
ローカルでは Debug と、対象の寿命を変えた場合の ASan を使う。アプリを起動する試験はサンドボックス
外の専用非表示デスクトップで実行する。通常は `-for-testing` を使い、永続化だけを検証する場合は
使い捨ての `-appdata` を使う。関連するテストを個別に実行し、Release ビルドは GitHub Actions に任せる。

```powershell
. ./tools/solokpdf/env.ps1
bun cmd/solok-build.ts -quick
bun tools/solokpdf/run-hidden.ts -- bun tests/solok-menu-layout.ts --no-build
```

| 工程 | 既存テストの起点                                                                                                                        | 実際に確認する結果                                                                                                                           |
| ---- | --------------------------------------------------------------------------------------------------------------------------------------- | -------------------------------------------------------------------------------------------------------------------------------------------- |
| 1    | `ad-hoc-favorites-filter-scroll`、`solok-menu-layout`、`toolbar-hover-dropdown`、`annot-cut-paste`、`ctx-menu-reload`                   | Alpha だけ消える。Home 余白に別行の削除が出ない。右ボタンが通常操作を実行しない。注釈・色見本は選んだ対象だけ変わる。                        |
| 2    | `toc-highlight-all`、`toc-expand-chapter`、`ad-hoc-virtual-tree-focus`、`sidebar-thumbnails`、`command-palette-thumbnails`              | メニューでハイライトを両方向に切替。チェック・描画・設定値を照合し、検索中・複数窓・再起動後も確認。別ページのサムネイルを押して対象を照合。 |
| 3    | `solok-menu-layout`、`ctx-menu-pick`、`ad-hoc-e123-busy-actions`、`annot-cut-paste`、`text-snippets`                                    | 選択の内外、見開きの非アクティブページ、リンク・画像・注釈の重なり、レンダー中と再読み込み中。クリック先とコピー・保存・編集の結果を照合。   |
| 4    | `tab-menu-close`、`solok-menu-layout`、`favorites-menu`、`toolbar-hover-dropdown`、`find-history-alt-down`、`find-float-switch-results` | 非アクティブタブ、特殊タブ、ウィンドウ全体のタブ操作、Home 二表示、検索結果、通常／非表示／全画面のメニューを確認。                          |
| 5    | `annot-filter-toolbar`、`tool-merge`、`navigate-files-delete-selection`、`ad-hoc-shortcuts-dialog`                                      | 行・余白・複数選択とキーボード起動を比較。未カバーのビューでは対象と結果を手動または小規模な検証スクリプトで確認。                           |

テスト名は `tests/<名前>.ts`。既存の [Win32 テストヘルパー](../../tests/win-automation.ts)と
[`readMenuTree`](../../tests/winapi.ts)で実際の階層・状態を確認する。誤削除・対象の取り違えなど
既存試験が拾わない不具合には、使い捨ての文書で修正前に失敗する回帰試験を追加する。ボタンの誤発火は
`WM_CONTEXTMENU` と実際の右ボタンの押下・解放を区別する。アプリのクリップボードを使う既存の
テスト経路があれば使い、環境による skip と合格を区別する。

## 完了条件

- [ ] 各工程で、表示項目・適用条件・実行結果を照合した。メニュー表示中の対象消失とフォーカス復帰も
      確認し、必要な箇所は [ASan](testing.md#asan-builds) で検証した。
- [ ] 本文と PDF 固有操作は PDFium と MuPDF で確認した。必要に応じて
      `SOLOKPDF_ENGINE=mupdf` を設定し、試験後に元へ戻した。非 PDF、利用制限、未保存、検索中の
      ケースを該当工程で確認した。項目名、アクセスキー、狭いウィンドウでの展開を確認した。
- [ ] 現行の操作経路を [features.md](features.md)、必要な制約を [limitations.md](limitations.md)、
      検証結果を該当コミットまたはテスト実行に、残作業を [backlog.md](backlog.md) に反映した。
      B80 の全項目が完了したらバックログから外し、この計画を閉じる。
