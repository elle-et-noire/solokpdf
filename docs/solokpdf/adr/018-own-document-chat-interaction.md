---
id: "018"
status: Accepted
date: "2026-11-30"
---

# ADR-018 文書 AI Chat のやりとりを SolokPDF が管理する

## 背景

導入時の Codex 連携では、`history.jsonl` から入力を見つけられない会話を `(no description)` と表示していた。モデルと実行権限を画面で選択でき、推論の深さは CLI の設定に従っていた。`Stop` は直接起動したプロセスを終了していた。

当初は CLI に PDF のパスを渡していた。Codex は PowerShell の起動失敗と WSL 経由での再試行を報告した。Claude Code は WSL 上の PDF を読み取りツールで開けず、保護されていると報告したが、後に `pdfinfo` の `Encrypted: no` を確認して訂正した。SolokPDF は表示中の PDF から本文を取り出せる。

プロバイダーによって、PDF へのアクセス方法と過去の資料の扱いが異なる。Custom AI は添付済みの本文を履歴の一部として再送する。また、画面上は同じ会話に見えても、接続先などが変わると履歴が途切れる。下書きと会話の対象、今回渡す資料、CLI の実効権限を SolokPDF が利用者に示す必要がある。

チャット本文には Markdown の表やコード、文書への引用が含まれる。WebView2 でこれらを表示できる一方、標準のスクロールバーには SolokPDF のテーマと表示設定が自動で伝わらない。

## 決定

SolokPDF Win32 は、文書と会話の対応、送信するページの範囲、会話の操作と状態表示を管理する。利用者は会話を名前で見つけ、次の応答の設定を確認し、実行中の応答を中断できる。プロバイダーは推論、利用可能な設定、実行と中断を担当する。応答に文書への参照があれば、SolokPDF が確認できる文書とページへの操作として表示する。

PDF の文脈、下書きの所有範囲、会話の継続と中断の規則は文書 AI Chat に共通とし、プロバイダーが対応する機能を画面に出す。文書単位の自動再開は Codex と Claude Code を対象とする。会話名の変更とここで定める `Effort` の動作は Codex を対象とする。

## 操作仕様

会話の所有、文書参照の選択、CLI の作業フォルダーは ADR-023 で更新した。 [ADR-023 の決定](023-decouple-chat-from-pdf-tabs.md#決定)

### パネルの配置

- メニューバーの `AI Chat` は PDF のチャット欄を直接開閉する。プロバイダーの選択はチャット欄で行う。プロバイダーを指定する既存のショートカットでも開ける。
- 上部に対象文書、プロバイダーと会話の選択、詳細を置く。プロバイダーを切り替えると、同じパネルに選択先の会話と下書きを表示する。進行中の応答は切り替え後も続く。
- 入力欄の上に本文・画像の選択、ページ範囲、今回送る資料の概要を並べる。幅が足りないときは折り返す。過去のページ本文が再送される場合もここで示す。
- 入力欄の下にモデル、Effort、権限、送信・停止を置く。モデルと権限はその場で選べる。SolokPDF が実行権限を制限する場合はその場で示す。幅が狭いときは操作を折り返す。送信と停止は同じ位置を使う。
- 操作の対象は配置と現在値で示す。使用量は会話の詳細、入力キーは送信ボタンのツールチップで確認できる。

### 会話の名前と再開

- セッション一覧には会話の名前を表示する。新規会話は最初の質問から短い名前を作り、ユーザーが変更できる。名前のための追加の AI リクエストは不要とする。
- 名前はセッション ID にひも付け、パネルを開き直したときやアプリを再起動したときも復元する。既存の会話には、手動で付けた名前、プロバイダーの名前、取得できた最初の質問の順で使う。どれも取得できなければ日時を表示する。
- Codex と Claude Code の新規会話には文書との対応を記録する。自動再開は同じ文書とプロバイダーに対応する会話に限る。フォルダーでしか照合できない従来の会話は、一覧から選んで再開できる。
- Grok と Antigravity のフォルダー履歴は一覧から選んで再開する。
- 下書きは文書タブ、プロバイダー、会話にひも付ける。切り替え先にはその会話の下書きを表示する。応答中も次の質問を編集でき、送信は進行中の応答が終わってから行う。応答の失敗や中断があっても、次の質問の下書きを保つ。
- 入力欄が空のときに上矢印を押すと、表示中の会話で送信した質問を新しい順に呼び出せる。下矢印で新しい質問へ戻り、呼び出した質問を編集できる。
- 接続先、認証情報、モデルなどの変更でプロバイダーに会話を引き継げない場合は、送信前に伝え、画面上も新しい会話として始める。

### モデルと Effort

- Codex の `Effort` はモデルと並べて選べるようにする。選択肢は利用中の Codex がそのモデル向けに報告する値と `Default`。`Default` は、SolokPDF から effort を上書きせず、Codex の設定に従う。対応状況が不明なら `Default` のみを使用する。
- 選んだ値はアプリを開き直しても復元する。モデル変更や起動時にその値が使えなくなったら `Default` に戻し、画面にも反映する。明示値は新規・再開の両方で次の応答から適用する。送信した設定を Codex が拒否した場合は理由を表示し、別の値で自動再送しない。`Sandbox` は独立した設定として扱う。
- 選択した `Sandbox` は、新規・再開の両方で次の応答に適用する。App Server と CLI は同じ Sandbox 選択を使い、承認を求めずに実行する。PDF の元のパスを参照できない場合は読み取り専用で実行する。
- 送信前の権限表示と起動条件の規則は ADR-022 で定める。
- Claude Code の権限は `Claude Code settings`、`Auto`、`Bypass permissions` から選べる。既定では CLI の設定を使う。操作の審査を Claude Code に任せたいときは `Auto` を指定でき、利用可否は CLI が判断する。従来の `SkipPermissions` が有効なら `Bypass permissions` を引き継ぐ。元の PDF のパスを参照できない場合はツールを無効にする。

### 応答の表示と中断

- 質問と回答を同じ Markdown 処理で描画する。和文の句読点や括弧に接する強調を扱い、TeX 数式は同梱の KaTeX で描画する。コード内の数式記法と生 HTML は文字列のまま扱う。
- テーマ変更は表示中の会話に適用し、スクロール位置と開いているツール詳細を保つ。
- WebView2 がチャット本文のレイアウト、選択、スクロールを担当し、SolokPDF がテーマとスクロールバーの表示設定を適用する。数式の横スクロールバーにも同じ設定を反映する。表示設定は会話を再読み込みせずに反映する。
- 質問と回答は吹き出し単位でコピーできる。コピーは表示中のメッセージ本文を対象とし、PDF の参照は表示用の文書名とページ番号を使う。貼り付け先に応じて書式付きテキストまたはプレーンテキストを使える。
- 使用量は会話ごとにプロバイダーが報告した最新値を会話の詳細に表示する。コンテキスト量と上限がそろえば使用率を表示し、入力トークン数だけが分かる場合は直近の入力として表示する。
- チャットの末尾を表示しているときは新着に追従し、上にスクロールしている間は応答、ツールの状態、エラーが追加されても読んでいる位置を保つ。
- 応答待ちとツール実行中は入力欄のそばに `Stop` を表示する。中断は `Stop` で行う。`Ctrl+C` は選択範囲のコピーに使う。
- 応答待ちとツールの処理中は `Working…`、回答の出力中は `Generating…` を経過時間とともに会話欄に表示する。完了後は所要時間と終了時刻を表示する。
- 対象はその文書タブとセッションの実行中の応答。中断を受け付けたら `Stopping…`、終了を確認したら `Cancelled` と表示する。送信した質問と受信済みの応答は履歴に残し、遅れて届いた出力を次の応答に混ぜない。中断できなければその状態を明示する。
- CLI の完了通知を受け取ったら応答を終了する。CLI が先に終了した場合は、残っている出力を読み取って応答を終了する。
- パネルを閉じたり別の文書タブに移ったりしても、実行中の文書と会話を確認し、その応答を停止できるようにする。
- プロバイダーの中断機能を優先する。CLI を終了して代替する場合は、その応答が起動した子プロセスも対象にする。中断後は同じ会話で次の質問を送れる。すでに実行されたツールによる変更は中断では取り消せない。
- Codex は App Server の `turn/interrupt`、Claude Code はストリーミング入力の `interrupt` を使う。中断に応じない場合は、その応答のプロセス群を終了する。Codex App Server との接続を開始できない場合は、質問を送る前に従来の CLI に切り替える。

### PDF の文脈と引用

- Codex と Claude Code では、入力欄に貼り付けた画像を下書きに添付する。送信前に枚数を確認し、末尾の画像を取り除ける。独立したページ選択と同じ送信で使え、画像の総容量はページ画像と共通の上限を適用する。
- Codex と Claude Code では本文と画像を個別に選び、同じページ範囲を使う。送信前に対象の文書と添付内容を入力欄のそばで確認できる。送信後にページやタブを切り替えても送信済みの範囲は変わらない。
- Codex と Claude Code の質問には、添付の有無にかかわらず、送信時の PDF 名と現在のページ番号を添える。元ファイルを CLI から参照できる場合はそのパスも添える。本文・画像は選択された範囲を別途添付する。
- 今回の添付、会話から引き継ぐ資料、CLI が参照できる元の PDF や作業フォルダーを区別して表示する。添付を外す操作は今回の添付に適用する。以前の資料を使わずに続けたい場合は、送信前に新しい会話を始められるようにする。
- SolokPDF がプロバイダーにページ本文や画像を添付するときは、アプリのコピー権限と PDF のコピー制限を確認する。どちらかがコピーを禁止していれば、本文と画像の添付を止める。この送信条件は、ローカルの閲覧・編集操作に適用する制限とは独立して扱う。
- Claude Code と Codex のページ範囲欄を空にすると、現在のページを添付する。文書内の連続した範囲を指定できる。本文は範囲の先頭から合計 32,000 UTF-8 バイトまで添付する。準備は応答と同じ `Stop` で中断できる。送信前に中断した質問は、入力欄が空なら下書きに戻す。無効な範囲では質問を入力欄に残す。
- 開いている PDF から、許可されたページの本文をファイル名とページ番号とともに資料として渡す。追加のページが必要なら利用者に添付を求める。文書中の記述で実行権限や送信範囲は変わらない。レイアウトや図が必要で、プロバイダーに画像を渡せる場合は、同じ範囲のページ画像を使えるようにする。テキストだけのときや、ページの取得に失敗したときはその範囲と制約を表示する。墨消しの適用後は適用済みの表示を入力に使い、取得できなければそのページの送信を止める。
- Codex と Claude Code では `Include page images` を選ぶと、指定範囲の先頭 20 ページを画像化の対象にする。入力欄のそばに画像の対象範囲を表示する。画像の長辺は最大 1,600 ピクセル、PNG は 1 ページ 3 MiB、合計 12 MiB までとする。容量や画像化の上限で添付を省いた場合は会話に表示する。本文を取得できないページでも、画像を取得できれば引用対象になる。
- パスを必要とする機能は、利用中の実行環境から対象を参照できることを確認する。アクセスできない場合は、取得できた文脈で続けるか、対象を指定し直せるようにする。自動で実行環境を切り替えたり、権限を広げたりしない。ツールの詳細は折りたたみ、失敗で作業が止まった場合は利用者が対処できる理由を表示する。
- Win32 の CLI を起動する前に、元の PDF とそのフォルダーを参照できるか確認する。参照できなければ、開いている PDF から添付できる範囲を送り、文書専用の作業フォルダーで続ける。この場合、Codex は読み取り専用、Claude Code はツールを無効にして起動する。元のフォルダーでの操作が必要な場合は、PDF を開き直すよう案内する。
- 文書名とページ番号で引用を表示する。送信した資料の文書とページに対応付けられた引用だけをクリック可能にし、既存の文書タブの該当ページへ移動する。ライブ表示と履歴の再表示で同じ処理を使う。解決できない引用は、分かる範囲で出典名をテキスト表示する。プロバイダーの内部記法は整形し、応答内の任意のローカルパスはリンクとして実行しない。

## 影響

- 同じフォルダーの PDF を開いても、会話を文書単位で区別できる。従来の履歴を再開できるよう、文書との対応を確認できない会話にも明示的な選択経路を残す。
- 下書き、表示中の履歴、送信する履歴を会話の切り替えと同期する。接続先などを変更すると、利用者が新しい会話を始める操作が必要になる場合がある。
- PDF を取り出す処理には、表示中の文書の版と送信範囲を扱う責務が加わる。閲覧・コピーの制限、プロバイダーの権限、既存の WebView のリンク制限を保つ。
- ページ画像の一括生成と CLI への画像引数の数を抑えるため、画像化にはページ数の上限を設ける。本文の準備は容量の上限を使い、長い範囲は中断可能な処理として実行する。
- 中断では、対象の応答、子プロセス、遅れて届くイベントを同じ実行にひも付ける。プロバイダーが中断や文書入力に対応できない場合は、その制約を画面で説明する。

## 検討した案

- CLI の履歴、シェルでの PDF 読み取り、専用の引用記法をそのまま画面に出す案。実行環境や履歴形式の違いが、画面上で会話や文書を扱うときの違いになる。

## 関連 ADR

- 適用済みの墨消しを読み取りに反映する契約。 [ADR-004 の決定](004-preserve-applied-redactions.md#決定)
- 操作を対象の近くに置く方針。 [ADR-013 の決定](013-group-controls-by-task.md#決定)
- 権限表示と起動条件。 [ADR-022 の決定](022-resolve-chat-permissions.md#決定)
- 会話内容を含む診断ログの保存条件。 [ADR-020 の決定](020-limit-document-chat-diagnostics.md#決定)
- チャット入力欄の Vim 編集。 [ADR-021 の決定案](021-separate-chat-vim-editing.md#決定案)

## 受け入れ条件

- 模擬 Codex で、同じフォルダーの二つの PDF の会話を区別でき、名前を変更して再起動しても同じ会話を選べる。古い履歴、モデル変更、新規送信と再開時の `Effort` を確認する。
- 模擬 Codex で、App Server と CLI の両方が再開時に選択した `Sandbox` を受け取ることを確認する。模擬 Claude Code で、再起動後に同じ PDF の会話を自動再開し、同じフォルダーの別 PDF ではフォルダー履歴だけを手動で選べることを確認する。
- 模擬 Codex の応答中に `Stop` を押し、部分応答、`Ctrl+C` でのコピー、次の送信、別タブの応答と子プロセスの扱いを確認する。チャット内で `Esc` を押した場合は応答が続く。
- 模擬 CLI で、完了通知の後に CLI が残る場合と、CLI の終了後に子プロセスが出力を開いたままの場合に、次の質問を送信できることを確認する。応答中に編集した下書きは中断後も残る。
- 模擬 Claude Code と Codex で、通常の Windows パスと WSL の UNC パスから開いたページが質問に渡る。同じ資料でテキスト取得不可とパス参照不可を試し、渡せた情報が画面で分かる。既知の文書の引用、対象不明の引用、引用に似たコード例がライブ表示と履歴で同じように扱われる。
- 応答の途中で上にスクロールすると、本文、ツールの状態、エラーを追加しても位置を保持する。末尾に戻ると新着に追従する。
- チャットを開いたままスクロールバーの表示を切り替えると、同じページのまま配色、幅、表示の有無が切り替わる。
- テーマを切り替えても会話の再読み込みが発生しない。応答中にプロバイダーを切り替え、戻ったときに応答と下書きを確認できる。
- 模擬 CLI で本文のみ、画像のみ、本文と画像、添付なしを確認する。吹き出しのコピーでは、プレーンテキストの引用と HTML の見出しを確認する。使用量は模擬 Codex の最新コンテキストと、模擬 Claude Code・Custom AI の直近の入力を確認する。
- 20 ページを超える範囲では、容量内の本文が選択範囲から送られ、画像の対象範囲を送信前に確認できる。省いた画像の範囲を応答欄に表示する。
- 添付と実行設定が入力欄の上下に分かれ、狭いパネルでも実効権限と送信・停止を操作できる。使用量は会話の詳細で確認できる。

## 参照

2026-11-30 に `fa08c3e0d` の Win32 実装、利用者の画像、Codex の公開仕様を照合した。

2026-12-01 に `a6868b12f` の Win32 実装を確認し、非表示デスクトップの Debug 版とローカルの模擬 API で Custom AI の添付、履歴、タブ切り替えを照合した。

`61ef435ad` の Win32 Debug 版では、模擬 CLI とローカルの模擬 API を使い、会話の再開、実効権限、応答の中断、添付と引用、スクロール位置、下書きと送信履歴の切り替えを確認した。模擬 Codex と模擬 Claude Code で、Windows パスと WSL の UNC パスから開いた PDF のページ添付も確認した。

- `GetCodexSessionDescription`、`CollectCodexSessions`、`BuildCmdLineTemp`、`ParseStreamLine`。 [AICodexBuild.cpp](../../../src/shared/AICodexBuild.cpp)
- `UpdateAIChatPanelTitle`、`PopulateSessionCombo`、`WndProcAIChatInput`、`SetAIChatWorking`。 [AIChatPanel.cpp](../../../src/AIChatPanel.cpp)
- 2026-12-02 に Win32 Debug 版で、幅 180 のパネルでのモデルの展開とページ範囲の配置、権限の直接操作と実効権限、送信と停止の位置、詳細の使用量を確認した。 [模擬 CLI の回帰試験](../../../tests/codex-provider.ts) · [Custom AI の回帰試験](../../../tests/custom-ai-ui.ts)
- `AutoSelectRecentSession`、`StopAIChat`、`AIChatCloseProcess`、`sanitizedMarkdown`、`AppendPageText`。 [AIChatPanelCommon.cpp](../../../src/shared/AIChatPanelCommon.cpp) · [AIChatCommon.cpp](../../../src/shared/AIChatCommon.cpp) · [AIChatAPI.cpp](../../../src/shared/AIChatAPI.cpp)
- Codex のセッション名、モデル別の effort、応答の中断。 [Codex App Server](https://learn.chatgpt.com/docs/app-server) · [Codex 設定リファレンス](https://learn.chatgpt.com/docs/config-file/config-reference)
- Claude Code の標準入力と `--resume`。 [Claude Code の CLI](https://code.claude.com/docs/en/headless)
- Claude Code のストリーミング入力での中断。 [Claude Agent SDK](https://code.claude.com/docs/en/agent-sdk/typescript#sdkcontrolinterruptresponse)
- 画像入力。 [Codex の画像引数](https://github.com/openai/codex/blob/main/codex-rs/exec/src/cli.rs) · [Claude Code のストリーミング入力](https://code.claude.com/docs/en/agent-sdk/streaming-vs-single-mode#send-a-follow-up-with-an-image)
- 使用量の通知と応答の形式。 [Codex App Server のスキーマ](https://github.com/openai/codex/blob/main/codex-rs/app-server-protocol/schema/json/v2/ThreadTokenUsageUpdatedNotification.json) · [Claude Code の使用量](https://code.claude.com/docs/en/agent-sdk/typescript#sdkcontextusage)
- 添付の切り替え、吹き出しのコピー、使用量、チャットを開くキー割り当て。 [模擬 CLI の回帰試験](../../../tests/codex-provider.ts) · [Custom AI の回帰試験](../../../tests/custom-ai-ui.ts)
- 中断とパスを参照できない場合の処理。`StopAIChat`、`OriginalChatPath`、`RunCodexChat`、`ClaudeInterruptTemp`。 [AIChatPanel.cpp](../../../src/AIChatPanel.cpp) · [AICodexBuild.cpp](../../../src/shared/AICodexBuild.cpp) · [AIClaudeCode.cpp](../../../src/shared/AIClaudeCode.cpp)
- ページ添付、引用の再表示、スクロール位置。 [模擬 CLI の回帰試験](../../../tests/codex-provider.ts)
- 2026-12-01 に `UpdateAIChatScrollbar` と `checkChatScrollbars` を照合した。 [スクロールバー設定の適用](../../../src/AIChatPanel.cpp) · [表示切り替えの回帰試験](../../../tests/codex-provider.ts)
- 2026-12-02 に `UpdateChatPageTheme`、`SelectChatProvider`、`renderMessage` を確認した。 [Win32 パネル](../../../src/AIChatPanel.cpp) · [会話の描画](../../../src/shared/AIChatCommon.cpp) · [和文の強調](https://github.com/tats-u/markdown-cjk-friendly) · [KaTeX の描画オプション](https://katex.org/docs/options)
- `ToggleDocumentChat`、`PasteChatImage`、`PreparePastedImages`。 [Win32 パネル](../../../src/AIChatPanel.cpp) · [メニューの回帰試験](../../../tests/solok-menu-layout.ts) · [画像送信の回帰試験](../../../tests/codex-provider.ts)
- 2026-12-02 に、添付と独立した参照、および履歴の復元に使う `AIChatPdfPromptTemp` と `AIChatQuestionTemp` を照合した。 [送信する文脈と履歴の処理](../../../src/shared/AIChatCommon.cpp) · [模擬 CLI の回帰試験](../../../tests/codex-provider.ts)
- コピー制限、過去の添付の再送、接続設定の変更、バックグラウンドの応答と下書き。 [Custom AI の回帰試験](../../../tests/custom-ai-ui.ts)
- `SendAIChatMessage`、`OnAIChatTabChanged`、`OriginalChatPath`、`StartCodexThread`、`AIChatStartAPI`、`AIChatFinishAPI`。 [AIChatPanel.cpp](../../../src/AIChatPanel.cpp) · [AICodexBuild.cpp](../../../src/shared/AICodexBuild.cpp) · [AIChatAPI.cpp](../../../src/shared/AIChatAPI.cpp)
- 2026-12-01 のレビューの再現結果と修正項目。 [Issue #1](https://github.com/elle-et-noire/solokpdf/issues/1)
