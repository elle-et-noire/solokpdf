---
id: "040"
status: Accepted
date: "2026-12-07"
---

# ADR-040 Codex がサンドボックスの外で動く前に会話の中で尋ねる

## 背景

文書 AI Chat は Codex を app-server として起動し、承認方式 `never` で動かしていた。Codex は Windows ではサンドボックスの中でコマンドを実行する。`\\wsl.localhost\…` にある PDF は、どのサンドボックスの方式でも読めなかった。

- 既定の elevated では専用の利用者 `codexsandboxoffline` で動き、アクセスを拒否される。
- unelevated でもアクセスを拒否される。
- mxc ではネットワークへのアクセスとして拒否される。書き込みを許し、ネットワークを有効にしても変わらない。

サンドボックスを使わなければ読める。Sandbox を Full access にすると、すべての操作がサンドボックスの外で動く。利用者は WSL の PDF を読ませるためだけに、すべての操作を許したくない。

承認方式 `on-request` では、Codex はサンドボックスで失敗した操作を外で実行してよいか、クライアントに尋ねる。利用者の `config.toml` が審査役に `auto_review` を指定していると、その問いは利用者に届かない。

## 決定

文書 AI Chat の Codex に、Sandbox とは別に承認方式を選ぶ欄を置く（[ADR-022 の決定](022-resolve-chat-permissions.md#決定)）。

- 選択肢は「Never ask」（`never`、既定）と「Ask on request」（`on-request`）の二つ。
- Ask on request では、審査役に利用者を指定して `config.toml` の指定を上書きする。
- Codex の問いは、会話の中に要求の内容と「Allow once」「Deny」を示すカードとして出す。応答は答えを待つ。
- Allow once はその一件だけを許す。会話全体には広げない。
- Esc は Deny と同じ。Stop は待っている問いを取り消し、応答を止める。
- 答えられない種類の問いは、待たずに断る。
- Ask on request では app-server の応答で承認方式と審査役を確認してから質問を送る。確認できない場合は理由を会話に示し、入力を下書きに戻す。exec は利用者が Never ask を選んだ場合に使える。

## 影響

- WSL の PDF は、Ask on request で Allow once を選べば、Sandbox を広げずに読める。
- 答えるまで応答が止まる。答えずに放置した問いは Stop で取り消す。
- 許した操作はサンドボックスの外で動く。カードに示すコマンドや場所を確かめてから許す必要がある。
- サンドボックスの中から何に届くかは「Check Codex access」（`CmdAIChatCheckCodexAccess`、Details… からも開ける）で確かめられる。会話の設定でサンドボックスを作り、動作する利用者、WSL の一覧、表示中の PDF の読み取りの結果を示す。WSL の PDF が読めず承認方式が Never ask なら、Ask on request を勧める。

## 検討した案

- Sandbox を Full access にする案は、WSL のファイルを読むためにすべての操作を許すことになる。
- Windows のサンドボックスの方式を替える案は、2026-12-07 の確認ではどの方式でも WSL のファイルを読めなかった。
- 一度の許可を会話全体に広げる案は、許した範囲が見えなくなる。必要になれば別に選択肢を設ける。

## 関連 ADR

- [ADR-022 文書 AI Chat の権限表示を起動時の判定にそろえる](022-resolve-chat-permissions.md)
- [ADR-018 文書チャットの責務と配置](018-own-document-chat-interaction.md)

## 参照

- 2026-12-07 に Codex CLI 0.174.0 で `codex sandbox -c windows.sandbox="<方式>" -- cmd /c type \\wsl.localhost\…` を elevated、unelevated、mxc で実行し、いずれも読めないことを確かめた。
- 同日、app-server に `approvalPolicy: "on-request"`、`approvalsReviewer: "user"`、`sandbox: "read-only"` で WSL のファイルを読ませた。Codex は `item/commandExecution/requestApproval` で尋ね、`accept` と答えるとサンドボックスの外で読めた。
- 同日、Win32 Debug 版の「Check Codex access」を実際の Codex CLI で `\\wsl.localhost` の PDF に対して実行した。既定（elevated）では利用者が `codexsandboxoffline`、unelevated では本人になり、どちらも WSL の一覧と PDF の読み取りが拒否された。`CodexAccessReportTemp`、`CheckCodexAccess`。
- 問いへの応答 `AnswerCodexRequest`、待機 `WaitCodexAnswer`。 [Codex](../../../src/shared/AICodexBuild.cpp)
- カードの表示と答え `ShowChatApproval`、`AnswerChatApproval`、`EndChatApproval`。 [Win32 の表示](../../../src/AIChatPanel.cpp)
- 模擬 CLI での確認。 [回帰試験](../../../tests/ai-chat-codex-access.ts)
- [Codex App Server の承認要求](https://github.com/openai/codex/blob/main/codex-rs/app-server-protocol/schema/json/ServerRequest.json)
