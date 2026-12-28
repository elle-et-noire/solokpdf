# Phase 10A コマンドパレットの検索順位と重複

**最優先は、開く・閉じる操作を探したときの初期選択。** PDF を開いて `open file` と入力すると、選択されるのは **Delete File And Open Next**。通常の **Open File...** は 7 件中 5 番目だった。Phase 10A は調査のみで、アプリの動作は変更していない。

[全候補の順位と右欄](data/phase10a/results.csv) · [入力途中の先頭候補](data/phase10a/typing.csv) · [未入力時の一覧](data/phase10a/inventory.csv)

## 1. 開く・閉じる対象を区別する

| 入力                                                  | 現在の先頭                | Phase 10B で先頭にしたい操作 | 現在の順位 |
| ----------------------------------------------------- | ------------------------- | ---------------------------- | ---------: |
| `open`                                                | Delete File And Open Next | Open File...                 |     8 / 11 |
| [open file](data/phase10a/open-file.png)              | Delete File And Open Next | Open File...                 |      5 / 7 |
| [open next file](data/phase10a/open-next-file.png)    | Delete File And Open Next | Open Next File In Folder     |      2 / 2 |
| `close`                                               | Close All Tabs            | Close Document（Ctrl + W）   |      3 / 6 |
| [close tab](data/phase10a/close-tab.png)（文書 2 枚） | Close All Tabs            | Close Document（Ctrl + W）   |   候補なし |

1 文字ずつ入力しても `ope` から `open file` まで削除を伴う操作が選択された。文書 2 枚でも `open file` の順位は同じ。ホームでは削除操作は出ず、**Open File...** は 4 件中 4 番目だった。

[Enter は選択中の実行可能なコマンドを呼ぶ](../../src/CommandPalette.cpp)。[次の文書の読み込みに成功すると](../../src/SumatraPDF.cpp)、[元の文書を履歴から外し](../../src/shared/SumatraPDFCommon.cpp)、[ごみ箱への移動を要求する](../../src/base/File.cpp)。この経路はコードで確認し、削除や一括終了は実行していない。

**提案。** 削除や一括終了を明示しない検索では、通常の操作を優先する。`close tab` は現在のタブを閉じる操作の別名にする。`delete file and open next` と `close all tabs` の明示検索、既存のキー割り当ては維持する。

## 2. 名前とショートカットの一致を優先する

[候補の収集](../../src/CommandPalette.cpp)では名前順に並べ、実行可能、条件付き、開発用の順に分ける。[検索](../../src/shared/CommandPaletteCommon.cpp)は[入力を空白で分け](../../src/shared/FilterUtil.cpp)、全単語を含む名前かキー表示を残す。完全一致や先頭一致でも順位は上がらない。

| 入力                                 | 現在の先頭                        | 探した操作        |    順位 |
| ------------------------------------ | --------------------------------- | ----------------- | ------: |
| [find](data/phase10a/find.png)       | Find Annotation                   | Find...           |  5 / 11 |
| `print`                              | List Printers...                  | Print Document... |   2 / 2 |
| `go to page`                         | Go To Home Page                   | Go to Page...     |   2 / 2 |
| `ai chat`                            | AI Antigravity chat with document | AI Chat           |  2 / 15 |
| [ctrl + f](data/phase10a/ctrl-f.png) | AI Chat                           | Find...           |  4 / 17 |
| `ctrl + s`                           | AI Chat                           | Save File As...   | 12 / 16 |
| `ctrl + p`                           | Browse Files In Folder...         | Print Document... |   3 / 3 |

`find...` と `open file...` は各 1 件。末尾の省略記号を入力しない場合も、実行可能な候補の中で名前の完全一致、先頭一致、その他の順にする案が有効。

`ctrl+f`、`ctrl+s`、`ctrl+p` は各 0 件。空白を入れると `f` は `Shift` にも、`p` は `Up` にも一致する。キーの組み合わせは区切りの空白を無視し、修飾キーと主キーが一致する操作を優先したい。`F12` はすでに目次の切り替えだけを返す。

## 3. 同じ操作の別名と、異なる操作の似た名前

- **重複。** PDF の未入力時は開発用の 13 件を除く 282 行に 281 種類のコマンドがあった。重複は [Browse Files In Folder... と Navigate Files in Folder...](data/phase10a/files-in-folder.png) の 1 組。どちらも `CmdNavigateFilesInFolder` でキーも同じ。[両方の名前での検索](../../tests/command-palette-alt-names.ts)を保ち、同時に一致したら 1 行にまとめる。
- **目次。** [outline](data/phase10a/outline.png) でサイドバーの切り替えは 5 件中 5 番目。[View メニュー](../../src/Menu.cpp)の `show outline` で出るのは別ウィンドウを開く **Show Document Outline...** だけ。サイドバーと別ウィンドウの対象を名前で区別したい。`toc` と `table of contents` は各 0 件。
- **設定。** `hotkeys`、`preferences`、`advanced settings` は各 0 件。設定画面に合わせて `hotkeys` は **Customize Keyboard Shortcuts...**、ほかの 2 語は **Settings...** の検索用別名にする。`keyboard shortcuts` で出る編集、ヘルプ、一覧表示は別のコマンド。
- **目次内で使う操作。** `expand all` や `expand to level 2` は[パレットの対象外](../../src/shared/CommandAvailability.cpp)。別名だけでは見つからない。表示設定 3 件は `=ShowTocPageNumbers`、`=TocWrapText`、`=TocHighlightAllMatches` で各 1 件。コマンドと設定のモードは区別する。

## 維持したい挙動

- 選択なしの `highlight` は **Highlighter** が先頭で、**Highlight** には選択が必要な理由が出る。1 行選択中は **Highlight** が先頭になる。全選択は 1 行選択と同じ扱いにならなかった。
- `save annotations` では編集前の 2 件に **No unsaved edits** が出て、ハイライトを追加すると消える。順位変更後も実行条件と案内を維持する。
- `close other tabs` は文書 1 枚では 0 件、2 枚では 1 件。対象のない操作を検索に追加しない。

## 測定方法

2026-12-28、Win32 Debug 版 `ac1d4d5e15`、英語、Light、既定のキー割り当て。非表示デスクトップで専用設定と一時 PDF を使用した。コマンド検索 269 通り（入力と状態の組み合わせ）と設定検索 4 通りを記録した。順位は先頭を 1 とし、件数には無効な候補と開発用の項目も含む。検索語は操作名、別名候補、キー表記から選んだ。利用頻度や誤操作の発生率は測定していない。

| CSV の状態 | 操作時の条件                           | コマンド検索数 |
| ---------- | -------------------------------------- | -------------: |
| pdf        | 目次付き 2 ページ PDF、目次を表示      |            129 |
| multi      | 同じ内容の文書 2 枚を別タブで表示      |             32 |
| home       | 文書なし                               |             63 |
| select-all | 2 ページ PDF で全選択                  |             15 |
| line       | 1 ページ PDF でキーボードから 1 行選択 |             15 |
| edited     | 同じ 1 行にハイライトを追加、未保存    |             15 |

通常のコマンドモードで検索欄を置き換え、下矢印で全行の名前、コマンド、右欄を読み取った。設定検索の `=` は CSV では `mode=settings` で表した。未入力時のテーマ別コマンドは `Theme` と表示名で区別する。

別途、目次を閉じた PDF で 29 語を 1 文字ずつ入力した。通常測定と共通する 20 語は、入力完了時の件数と先頭のコマンド ID がすべて一致した。既存の[別名](../../tests/command-palette-alt-names.ts)、[キー検索](../../tests/command-palette-shortcut-filter.ts)、[実行条件](../../tests/palette-command-availability.ts)のテストも成功した。
