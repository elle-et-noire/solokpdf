---
id: "003"
status: Accepted
date: "2026-11-29"
---

# ADR-003 全体保存では完成した PDF だけを公開する

## 背景

墨消し適用後などの全体保存では、書き出しが終わるまで元 PDF を参照する場合がある。出力先に直接書く方式では、途中の書き込み失敗で元ファイルを失った。別名保存でも、保存先に既存ファイルがあれば同じ問題が起きる。

## 決定

PDF の全体保存は保存先と同じディレクトリに一時出力し、書き出し・クローズ・フラッシュを終えてから公開する。同じパスへの全体保存では必要な元入力を置換前に保持する。既存先の置換は開いている読み取りを維持できる共通処理を使う。置換が途中で失敗し、元ファイルが退避済みの場合は復元を試みる。

全体書き出しと、準備済み署名を含む増分保存に適用する。署名付き増分保存の保証は [ADR-009 の決定](009-preserve-prepared-signatures.md#決定) に従う。

編集中の PDF と同じパスに保存するときは、保存先を開いて読込版と照合する。増分出力はそのハンドルに書く。全体保存と署名では、照合した元ファイルをハンドルで退避してから、完成した PDF を既存ファイルのないパスへ移す。公開時に別のファイルが到着していれば保存を失敗とし、元ファイルは退避先に残す。

## 影響

- 書き出し途中で失敗しても既存ファイルが残り、編集は再試行できる。置換の途中で元の位置への復元にも失敗した場合は、バックアップを残し、パスをログに記録する。
- 一時出力の容量と置換に必要な権限が要る。同じパスへの全体保存では、元入力の保持に追加のメモリが要る場合がある。
- 同じパスに全体保存や署名を公開するときは、退避と公開の間に元の名前から開けない時間がある。競合時は外部版と編集内容を保持し、別名で保存できる。

## 関連 ADR

- [ADR-002 の決定](002-protect-unsaved-pdf-edits.md#決定) — 保存失敗後も編集中の文書を保持する。
- [ADR-004 の決定](004-preserve-applied-redactions.md#決定) — 墨消し適用後の出力に含める内容を定める。

## 参照

2026-11-29 照合。採用済みの判断を遡って記録した。

- `SavePdfFile`、`PublishPdfFile`、`EngineMupdfSaveUpdated` と Windows の `file::RenameReplace`。 [EngineMupdf.cpp](../../../src/shared/EngineMupdf.cpp) · [File.cpp](../../../src/base/File.cpp)
- 33 MiB の PDF での元データ消失、部分書き込み・置換拒否、再試行の検証。採用コミットは `e7faacba2`。 [E39 の記録](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#e39-full-pdf-saves-2026-11-15) · [全体保存の回帰試験](../../../tests/ad-hoc-pdfium-full-save.ts)
- 別名保存や結合の既存出力保護と一時ファイルの後始末。 [SOL2 修正検証](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/archive/full-review-sol-results.md#sol1sol3-%E4%BF%AE%E6%AD%A3%E6%A4%9C%E8%A8%BC2026-11-11) · [保存失敗のテスト手順](../testing.md#pending-input-and-failed-saves-sol1sol3-e39)
