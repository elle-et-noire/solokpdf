---
id: "052"
status: Accepted
date: "2026-12-15"
---

# ADR-052 AI Chat の選択と引用を PDF の版に結び付ける

## 背景

チャットの Path 添付は検証済みの PDF の版を使い、引用を開く処理は対応する PDF とページを照合する。本文選択、注釈、画像の矩形を扱うと、同じパスでもページ内容、切り出し位置、未保存の注釈が送信時と異なることがある。回答に含まれる文言だけでは PDF 上の範囲を特定できない。

## 決定

選択から添付する資料には、利用者が確認した内容と、アプリが発行した出典参照を結び付ける。出典参照は PDF の版、ページ、アプリが確定した範囲を持つ。回答から参照を開く場合は、参照の発行元と版を照合する。照合できる精度に応じて範囲またはページを案内し、版が一致しない場合は利用者に伝える。提供する範囲は利用者が添付欄で確認できるようにする。

## 影響

同じパスに別版が現れても、古い引用が別の箇所を指すことを避けられる。複数ページの選択や、未保存の注釈を含む抜粋では版と範囲を保持する処理が追加で要る。現在の保存済み会話のページ参照は読み続ける。

## 関連 ADR

- [ADR-018「決定」](018-own-document-chat-interaction.md#決定) のアプリと AI プロバイダーの分担を使う。
- [ADR-036「決定」](036-chat-pdf-rows.md#決定) の添付欄と [ADR-046「決定」](046-prepare-verified-chat-pdf-copies.md#決定) の版の検証を使う。

## 参照

- 2026-12-16 に現行実装と照合して採用を確認。 [抜粋の作成、版の確認、出典のプレビューと移動](https://github.com/elle-et-noire/solokpdf/commit/c313be4e5f95fcc74cc38a01afb6b15b5f865510)
- 2026-12-15 確認。`CaptureChatExcerpt` と `PrepareChatExcerpt` が添付内容を開いている PDF の版に結び付ける。`ShowChatCitation` が対象の版と範囲を解決する。 [AIChatPanel.cpp](../../../src/AIChatPanel.cpp) · [AI Chat マニュアル](../manual/AI-Chat.md#follow-citations-and-links)
- [抜粋の送信と版が異なる出典の回帰試験](../../../tests/ai-chat-conversations.ts)
- [閲覧画面の操作仕様「AI Chat と出典」](../reader-ux.md#ai-chat-と出典)
