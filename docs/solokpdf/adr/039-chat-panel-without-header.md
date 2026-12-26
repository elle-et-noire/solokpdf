---
id: "039"
status: Accepted
date: "2026-12-07"
---

# ADR-039 AI Chat のパネルに見出しの行を置かない

## 背景

AI Chat のパネルは上端に見出しの行を置いていた。行にはアイコンのタブ一つ、「AI Chat · 会話の題名」の文字、パネルを閉じる ✕ を並べ、その下に AI の種類と会話を選ぶ欄があった。会話の題名は見出しと会話の欄に二度表示されていた。タブは一つしかなく、押すと入力欄にフォーカスを移すだけだった。✕ はツールバーの AI Chat のボタンと `CmdToggleAIChat` と同じ操作だった。

所有者は 2026-12-07 に「「AI Chat ・ (タイトル)」の欄は不要。始めから AI の種類と会話タイトルが一つづつあればいい」と指示した。サイドバーは同じ理由で見出しの ✕ を外している（[ADR-032 の決定](032-show-outline-search-on-request.md#決定)）。

制約として、見出しが担っていた操作に別の経路で届かなければならない。

## 決定

AI Chat のパネルに見出しの行を置かない。パネルは AI の種類の欄から始まり、次の行に会話の欄と会話の操作を置く。会話の題名は会話の欄にだけ表示する。

2026-12-26 の配置変更では、狭いパネルでも題名を読めるように、名前の変更と詳細表示を会話欄の隣のメニューにまとめた。名前の編集中は同じ位置に保存ボタンを置く。操作の詳細は[閲覧画面の操作仕様](../reader-ux.md#ai-chat-と出典)に置く。

- パネルはツールバーの AI Chat のボタン、`CmdToggleAIChat` とメニューで開閉する。
- 入力欄へのフォーカスは `CmdAIChatFocusInput` とクリックで移す。
- 最初の質問で会話に題名が付いたら、すぐに会話の欄に表示する。
- 最初の行の上端はサイドバーの最初の行の上端にそろえる。

[ADR-029 の決定](029-follow-zotero-and-obsidian.md#決定)のうち、AI Chat のパネルの上端にアイコンのタブと見出しを置く部分はこの ADR で置き換える。ng は凍結しており、従来の見出しを残す。

## 影響

- パネルの縦の領域が一行分広がり、会話の題名が一度だけ表示される。
- 題名のある会話ではボタン一つ分だけ表示幅が広がる。名前の変更と詳細表示にはメニューを開く手間が増える。既存のコマンドとキー割り当ては使い続けられる。
- パネル自体に閉じる操作がなくなる。閉じるにはツールバーのボタンかキーを使う。
- パネルにタブがないため、サイドバーのビューのタブと見た目はそろわない。

## 関連 ADR

- [ADR-029 閲覧画面を Zotero と Obsidian の見た目にそろえる](029-follow-zotero-and-obsidian.md)
- [ADR-032 サイドバーの目次検索は求めたときだけ表示する](032-show-outline-search-on-request.md)
- [ADR-036 AI Chat の資料を 1 PDF 1 行で示し、送信を入力欄に置く](036-chat-pdf-rows.md)

## 参照

- 2026-12-26 に [AIChatPanel.cpp](../../../src/AIChatPanel.cpp) の `CreateAIChatPanel`、`RunSessionAction`、`UpdateRenameSession`、`RunAIChatCommand` で会話行の配置とコマンドの経路を確認した。

2026-12-07 に Win32 Debug 版を非表示デスクトップで Light、100%、サイドバーと AI Chat を開いた状態で撮影し、両パネルの最初の行の上端がそろうことを確かめた。

- パネルの組み立て `CreateAIChatPanel`、閉じる操作 `ToggleDocumentChat`、題名の表示 `AddChatQuestion`、`PopulateSessionCombo`。 [AIChatPanel.cpp](../../../src/AIChatPanel.cpp)
