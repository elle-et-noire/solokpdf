---
id: "020"
status: Proposed
date: "2026-12-01"
---

# ADR-020 文書 AI Chat の診断ログを既定で実行情報に絞る

## 背景

SolokPDF は CLI の質問、応答、作業フォルダーなどをプロバイダー別の診断ログに追記する。会話を切り替えた後も診断ログには内容が残る。接続や中断の不具合を調べるために、質問や PDF の内容を通常利用のたびに保存する必要はない。

## 決定

SolokPDF Win32 の文書 AI Chat では、診断に必要な実行状態、処理段階、終了結果を既定で記録する。質問、応答、添付資料、文書パスなどの会話を特定できる情報は、利用者が用途と保存範囲を確認して詳細ログを有効にした場合だけ保存する。認証情報はどの診断モードでも記録しない。

診断ログの保存場所と保持期間を利用者に示し、既存の詳細ログも削除できるようにする。この方針は SolokPDF が管理する診断ログに適用する。プロバイダー自身が管理する会話履歴の保存・削除は、そのプロバイダーの仕組みに従う。

## 影響

- 通常利用で残る会話データを減らせる。会話内容が必要な不具合調査では、利用者が詳細ログを有効にして再現する。
- プロバイダー由来のコマンドやエラーに会話内容やパスが入る場合も、既定の診断ログには処理段階と結果を記録する。

## 検討した案

- すべての会話の詳細を常時記録する案。再現なしで調査できる一方、利用者が選んでいない内容と保存期間が診断の都合で決まる。

## 関連 ADR

- 会話と文書資料を管理する責務。 [ADR-018 の決定](018-own-document-chat-interaction.md#決定)

## 参照

2026-12-01 に `a6868b12f` の Win32 実装を確認した。

- `SendAIChatMessage`、`LaunchChatTurn`、`ApplyAIChatUpdate`、`AIChatLog`。 [AIChatPanel.cpp](../../../src/AIChatPanel.cpp) · [AIChatPanelCommon.cpp](../../../src/shared/AIChatPanelCommon.cpp) · [AIChatCommon.cpp](../../../src/shared/AIChatCommon.cpp)
- 診断ログの修正と確認項目。 [Issue #1](https://github.com/elle-et-noire/solokpdf/issues/1)
