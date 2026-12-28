# Phase 10B コマンドパレットの初期選択

PDF を開いて `open file` と入力すると **Open File...** が、`close tab` では **Close Document** が先頭になる。[Phase 10A](ui-audit-10a.md) で先頭だった削除や一括終了は、該当する語を入力したときに表示する。

| 入力                                                  | 変更前の先頭                      | 変更後の先頭                    |
| ----------------------------------------------------- | --------------------------------- | ------------------------------- |
| [open file](data/phase10b/open-file.png)              | Delete File And Open Next         | Open File...                    |
| [open next file](data/phase10b/open-next-file.png)    | Delete File And Open Next         | Open Next File In Folder        |
| [close tab](data/phase10b/close-tab.png)（文書 2 枚） | Close All Tabs                    | Close Document                  |
| [find](data/phase10b/find.png)                        | Find Annotation                   | Find...                         |
| `print`                                               | List Printers...                  | Print Document...               |
| `go to page`                                          | Go To Home Page                   | Go to Page...                   |
| `ai chat`                                             | AI Antigravity chat with document | AI Chat                         |
| [outline](data/phase10b/outline.png)                  | Generate Outline                  | Toggle Outline Sidebar          |
| [ctrl + f](data/phase10b/ctrl-f.png)                  | AI Chat                           | Find...                         |
| `hotkeys`                                             | 該当なし                          | Customize Keyboard Shortcuts... |

## 検索の規則

- **対象を明示する。** コマンド名を絞り込むときは、ファイル削除には `delete`、全タブを閉じる操作には `all` が必要。他のタブ、左右のタブ、ファイルのないタブにはそれぞれ `other`、`left`、`right`、`missing` を使う。未入力の一覧とキー割り当てからも選べる。確認画面は追加していない。
- **名前を優先する。** 実行可能な候補、条件付きの候補、開発用の順を維持した。各グループで完全一致、先頭一致、全単語の部分一致の順に並べ、同順位では一致した名前が短いものを優先する。末尾の `...` は省略できる。
- **別名は検索だけに使う。** [files in folder](data/phase10b/files-in-folder.png) で同じコマンドが 2 行出ていた。変更後は `browse files in folder` でも `navigate files in folder` でも正式名の 1 行だけが出る。`show outline` はサイドバー操作を優先し、別ウィンドウは **Show Document Outline in Separate Window...** と表示する。
- **キーの組み合わせは右欄の表記と照合する。** `Ctrl+F` と `Ctrl + F` は同じ 1 件。割り当てを `Ctrl+F9` に変更した環境では新しいキーで検索でき、既定のキーでは出ない。`Ctrl++` と `Ctrl+-` は拡大と縮小に一致する。

## 確認範囲

2026-12-28、Win32 Debug 版、英語、Light、非表示デスクトップ。Phase 10A と同じ 6 状態で[コマンド検索 269 通りと設定検索 4 通り](data/phase10b/results.csv)を再測定した。設定検索の結果に差はなかった。[未入力時の一覧](data/phase10b/inventory.csv)は PDF で 295 行から 294 行、ホームで 103 行から 102 行になり、どちらもコマンド ID の欠落や重複はなかった。

別途、[29 語を 1 文字ずつ入力](data/phase10b/typing.csv)し、計 322 回の初期選択を記録した。`open file` は `ope` から入力完了まで **Open File...** が先頭だった。通常測定と共通する 20 語は、入力完了時の件数と先頭のコマンド ID がすべて一致した。削除や一括終了のコマンドは候補と選択位置までを調べ、実行していない。
