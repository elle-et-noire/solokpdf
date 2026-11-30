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

\u8A73\u7D30\u30ED\u30B0\u306F\u30A2\u30D7\u30EA\u306E\u5B9F\u884C\u4E2D\u3060\u3051\u6709\u52B9\u306B\u3067\u304D\u3001\u4F5C\u696D\u30D5\u30A9\u30EB\u30C0\u30FC\u3001\u30E1\u30C3\u30BB\u30FC\u30B8\u306E\u30D0\u30A4\u30C8\u6570\u3068\u51E6\u7406\u6BB5\u968E\u3092\u8A18\u9332\u3059\u308B\u3002
\u30D5\u30A1\u30A4\u30EB\u306F\u30A2\u30D7\u30EA\u30C7\u30FC\u30BF\u5185\u306E \u00B4ai-chat-details.txt\u00B4 \u306B\u4F5C\u308A\u3001\u4F5C\u6210\u304B\u3089 7 \u65E5\u7D4C\u3063\u305F\u30D5\u30A1\u30A4\u30EB\u306F\u6B21\u306E\u8D77\u52D5\u6642\u307E\u305F\u306F\u30ED\u30B0\u66F8\u304D\u8FBC\u307F\u6642\u306B\u524A\u9664\u3059\u308B\u3002
\u8A3A\u65AD\u753B\u9762\u3067\u8A18\u9332\u3092\u505C\u6B62\u3057\u3001\u73FE\u884C\u306E\u8A73\u7D30\u30ED\u30B0\u3068\u65E7\u7248\u306E\u30D7\u30ED\u30D0\u30A4\u30C0\u30FC\u5225\u8A3A\u65AD\u30ED\u30B0\u3092\u524A\u9664\u3067\u304D\u308B\u3002

## \u5F71\u97FF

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
