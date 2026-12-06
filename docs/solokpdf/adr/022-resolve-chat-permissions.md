---
id: "022"
status: Accepted
date: "2026-12-02"
---

# ADR-022 文書 AI Chat の権限表示を起動時の判定にそろえる

## 背景

文書 AI Chat は CLI を非対話で起動する。承認方式はツール操作を誰が審査するかを決め、サンドボックスは操作できる範囲を決める。Antigravity の `Auto Approve` はツールの権限確認を省略する設定だった。プロバイダーが提供する Auto は安全性を審査する機能で、動作条件も異なる。利用者は、送るページと CLI に許す操作を送信前に把握できる必要がある。

## 決定

SolokPDF Win32 は、確定した選択、プロバイダー、会話の作業フォルダーを使って、送信前の表示と次の応答の起動条件を同じ判定から導く。入力欄のそばには CLI が提供する承認方式またはサンドボックスを置き、両方を使うプロバイダーの詳細には各値を示す。本文と画像の送信範囲は添付欄で示す。

Codex の Sandbox は、添付の有無や内容にかかわらず、利用者が選んだ値をそのまま使う。SolokPDF が黙って別の値に替えることはしない。Windows でサンドボックスをどう作るか（`windows.sandbox`）は設定で選べ、空なら Codex の `config.toml` に従う。選んだ方式は app-server と exec の両方に渡し、詳細に示す。

CLI に判断を委ねる選択はその旨を表示する。指定した値を示し、実際に有効になった値は CLI の報告から確認できたときに示す。SolokPDF が設定を制限する場合は送信前に理由を示す。CLI に新しい承認方式を指定する機能は、対応する非対話起動経路と利用できない場合の扱いを確認して提供する。Codex の承認方式はサンドボックスとは独立させる（[ADR-040 の決定](040-ask-in-chat-before-codex-leaves-sandbox.md#決定)）。

## 影響

- 権限確認を省略する選択にはその意味が分かる名前を使う。Antigravity の設定が未指定の場合は CLI の設定に従い、保存済みの明示値を引き継ぐ。
- 選んだ PDF のパスを参照できない場合は、会話の権限を変えずに送信を止めて下書きを残す。 [ADR-023 の決定](023-decouple-chat-from-pdf-tabs.md#決定)
- 新規・再開・代替起動のいずれでも、SolokPDF の判断による権限拡大には利用者の明示操作が必要になる。CLI が指定を受け付けない場合は理由を示す。

## 検討した案

全プロバイダーに同じモード一覧を出す案では、Auto とサンドボックスが保証する範囲の違いや、非対話モードで選べる機能の違いを表現できない。プロバイダーごとの選択肢を、共通の場所と表示規則で提供する。

## 関連 ADR

- 文書チャットの責務と配置。 [ADR-018 の決定](018-own-document-chat-interaction.md#決定)
- 会話単位の CLI 作業フォルダーと権限判定。 [ADR-023 の決定](023-decouple-chat-from-pdf-tabs.md#決定)
- Codex の承認方式と会話の中の問い。 [ADR-040 の決定](040-ask-in-chat-before-codex-leaves-sandbox.md#決定)

## 参照

- 2026-12-02 に権限の判定と呼び出しを照合した。`ResolveAIChatPermissions`、`ChatScopeTemp`、`SendAIChatMessage`。 [共通の判定](../../../src/shared/AIChatPanelCommon.cpp) · [Win32 の表示と送信](../../../src/AIChatPanel.cpp) · [模擬 CLI の回帰試験](../../../tests/codex-provider.ts)
- 2026-12-07 に、PDF の本文だけを添付した送信で Codex の Sandbox を読み取り専用に替えていた分岐（`AIChatSource::Attachments`）を確認した。記録された理由はなく、`c12ec22e0` 以降は Win32 版で使われていなかったため取り除いた。`ResolveAIChatPermissions`、`CodexSandboxName`。 [共通の判定](../../../src/shared/AIChatPanelCommon.cpp) · [Codex](../../../src/shared/AICodexBuild.cpp)
- 2026-12-07 に Codex CLI 0.174.0 の `codex app-server --help` で `-c` を受け付けることを確かめ、模擬 CLI で app-server と exec の両方に `windows.sandbox` が渡ることを確かめた。`CodexConfigArgsTemp`。 [Codex](../../../src/shared/AICodexBuild.cpp) · [回帰試験](../../../tests/ai-chat-codex-access.ts)
- 2026-12-02 に CLI ごとの承認方式と非対話実行の仕様を確認した。 [Claude Code](https://code.claude.com/docs/en/permission-modes) · [Grok Build](https://docs.x.ai/build/features/permissions) · [Antigravity](https://antigravity.google/docs/cli/headless/) · [Codex App Server](https://github.com/openai/codex/blob/main/codex-rs/app-server-protocol/schema/json/v2/ThreadStartParams.json)
