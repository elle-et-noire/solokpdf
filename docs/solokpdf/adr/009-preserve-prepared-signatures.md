---
id: "009"
status: Accepted
date: "2026-11-29"
---

# ADR-009 PDF 署名の準備を一つの編集として扱う

## 背景

PDFium で表示する PDF も MuPDF の編集エンジンで署名する。フィールドの変更は Undo 履歴に入るが、保存時に署名値を作る署名者は履歴の外にいる。準備、保存、Undo の境界をそろえないと、先行する編集を失ったり、署名に使える署名者のないフィールドを残したりする。

## 決定

署名の準備は、署名欄、設定、未保存の署名者をまとめた一つの編集とする。準備できなければその操作を取り消し、先行する編集、Undo/Redo 履歴、既存の署名とその署名者を保持する。準備には変更を取り消せる履歴が必要となる。

準備に成功した署名は、既存の未保存編集とともに保存する。署名値は保存時に計算する。保存先の選択を取り消した場合や、出力を開けず保存を開始できなかった場合は、準備済み署名と署名者を保持し、同じ編集を保存し直せる。

未保存の署名を Undo したときは、フィールドの変更と対応する署名者を取り除く。その署名の Redo は無効にし、もう一度署名するには再度準備する。保存済みの署名を Undo で取り除くことはできない。

## 影響

- 署名準備の失敗から復帰しても既存の編集を続けられる。保存先の選択をやり直すために署名を準備し直す必要がない。
- Undo 履歴と保存待ちの署名者を同期させる必要があり、署名を取り消した後は通常の編集と同じようには Redo できない。署名値の書き込み失敗では増分出力の既存バイト列を守れず、全体保存の公開失敗では再試行に必要な署名者を失う。 [保存失敗の実測](inventory.md#署名保存の失敗時の結果)

## 関連 ADR

- [ADR-002 の決定](002-protect-unsaved-pdf-edits.md#決定) — 閉じる操作や再読み込みでの未保存編集。
- [ADR-003 の決定](003-publish-complete-pdf-saves.md#決定) — 全体保存における出力先の保護。

## 参照

2026-11-29 に `3b5522fb5` の Win32 実装を照合し、採用済みの判断を記録した。

- 準備失敗時の `575777b9b` と署名 Undo の `b0d0787f9`。 [E28](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#e28-signature-rollback-2026-11-10) · [E40](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#e40-signature-undo-2026-11-15)
- `EngineMupdfSignDocument`、`SignDocumentWnd::DoSign`、`SaveAnnotationsToMaybeNewPdfFile`、`DropUndoneSignatures`、`SignatureUndoBlocked`。 [PdfSign.cpp](../../../src/shared/PdfSign.cpp) · [SignDocumentDialog.cpp](../../../src/SignDocumentDialog.cpp) · [SumatraPDF.cpp](../../../src/SumatraPDF.cpp) · [EngineMupdf.cpp](../../../src/shared/EngineMupdf.cpp)
- 準備失敗、再試行と署名検証、Undo 後の再署名。 [準備と早期保存失敗の試験](../../../tests/sign-rollback.ts) · [署名 Undo 試験](../../../tests/sign-undo.ts) · [署名の照合](inventory.md#署名の保存と-undo-の照合)
