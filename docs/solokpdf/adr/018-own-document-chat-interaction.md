---
id: "018"
status: Proposed
date: "2026-11-30"
---

# ADR-018 文書 AI Chat のやりとりを SolokPDF が管理する

## 背景

Codex のパネル見出しはプロバイダー名と文書名を表示する。ドロップダウンのセッション名は Codex の `history.jsonl` に一致する入力が見つからないと `(no description)` になる。画面で選べるのはモデルと実行権限で、推論の深さは指定できない。実行中には `Stop` ボタンが出るが、専用の中断キーはなく、Win32 の停止処理は直接起動したプロセスを終了する。

現在の Codex 連携が文書について渡す情報はファイルパスである。利用者の画面では、PowerShell の起動失敗と WSL 経由での再試行を AI が報告し、回答に `:codex-file-citation{…}` がそのまま表示された。この画面からは、起動失敗の原因や PDF の本文を実際に取得できたかは確認できない。文書が画面に表示されていても、Codex の実行環境で同じパスを開けるとは限らない。

## 決定

SolokPDF Win32 は、文書と会話の対応、送信するページの範囲、会話の操作と状態表示を管理する。利用者は会話を名前で見つけ、次の応答の設定を確認し、実行中の応答を中断できる。プロバイダーは推論、利用可能な設定、実行と中断を担当する。応答に文書への参照があれば、SolokPDF が確認できる文書とページへの操作として表示する。

セッション名、`Effort`、中断、PDF の渡し方と引用の仕様は[文書 AI Chat の仕様案](../ai-chat-spec.md)に置く。PDF の文脈と中断の UI は文書 AI Chat に共通とし、プロバイダーが対応する機能を画面に出す。セッションの再開と `Effort` の詳細は、まず Codex を対象とする。

## 影響

- 同じフォルダーの PDF を開いても、会話を文書単位で区別できる。従来の履歴を再開できるよう、文書との対応を確認できない会話にも明示的な選択経路を残す。
- PDF を取り出す処理には、表示中の文書の版と送信範囲を扱う責務が加わる。閲覧・コピーの制限、プロバイダーの権限、既存の WebView のリンク制限を保つ。
- 中断では、対象の応答、子プロセス、遅れて届くイベントを同じ実行にひも付ける。プロバイダーが中断や文書入力に対応できない場合は、その制約を画面で説明する。

## 検討した案

- CLI の履歴、シェルでの PDF 読み取り、専用の引用記法をそのまま画面に出す案。実行環境や履歴形式の違いが、画面上で会話や文書を扱うときの違いになる。

## 関連 ADR

- 適用済みの墨消しを読み取りに反映する契約。 [ADR-004 の決定](004-preserve-applied-redactions.md#決定)
- 操作を対象の近くに置く方針。 [ADR-013 の決定](013-group-controls-by-task.md#決定)

## 参照

2026-11-30 に `fa08c3e0d` の Win32 実装、利用者の画像、Codex の公開仕様を照合した。

- `GetCodexSessionDescription`、`CollectCodexSessions`、`BuildCmdLineTemp`、`ParseStreamLine`。 [AICodexBuild.cpp](../../../src/shared/AICodexBuild.cpp)
- `UpdateAIChatPanelTitle`、`PopulateSessionCombo`、`WndProcAIChatInput`、`SetAIChatWorking`。 [AIChatPanel.cpp](../../../src/AIChatPanel.cpp)
- `AutoSelectRecentSession`、`StopAIChat`、`AIChatCloseProcess`、`sanitizedMarkdown`、`AppendPageText`。 [AIChatPanelCommon.cpp](../../../src/shared/AIChatPanelCommon.cpp) · [AIChatCommon.cpp](../../../src/shared/AIChatCommon.cpp) · [AIChatAPI.cpp](../../../src/shared/AIChatAPI.cpp)
- Codex のセッション名、モデル別の effort、応答の中断。 [Codex App Server](https://learn.chatgpt.com/docs/app-server) · [Codex 設定リファレンス](https://learn.chatgpt.com/docs/config-file/config-reference)
