---
id: "047"
status: Accepted
date: "2026-12-12"
---

# ADR-047 印刷開始時の確定済み PDF 編集を出力する

## 背景

フォーム値を確定して印刷しても、保存済み原本から作る印刷用コピーには確定値が入らなかった。墨消しには既に編集済みのコピーを使用していた。

## 決定

編集中の PDF は印刷開始時の確定済み状態から独立したコピーを作る。フォーム値と適用済み墨消しを反映し、通常注釈は PDF の印刷属性と既存の設定に従う。準備中の署名は印刷対象から外す。コピーを開くときにフォームの JavaScript を再実行しない。

## 影響

- 印刷開始後の編集と Undo は印刷中のデータに影響しない。元 PDF の保存、編集、Undo、署名の準備状態は維持する。
- 編集済み PDF の印刷開始時にコピーのメモリーと作成時間が必要になる。

## 関連 ADR

- [ADR-004 の決定](004-preserve-applied-redactions.md#決定) · [ADR-009 の決定](009-preserve-prepared-signatures.md#決定)

## 参照

2026-12-12 に両 PDF エンジンで、保存前のフォーム確定値が印刷画像に反映されないことを確認した。`CreatePrintEngine` と `EngineMupdfCopyForPrint`。 [印刷](../../../src/shared/Print.cpp) · [印刷用コピー](../../../src/shared/EngineMupdf.cpp) · [印刷と署名の試験](../../../tests/sign-rollback.ts)
