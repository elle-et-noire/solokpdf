---
id: "004"
status: Accepted
date: "2026-11-29"
---

# ADR-004 墨消し適用後の内容を出力に反映する

## 背景

墨消しを適用しても、保存前のファイルには元の内容がある。PDF ツールが元ファイルを開き直したり、書き出した PDF に使われなくなったストリームを残したりすると、その内容を取り出せる。また、印刷が編集中の文書を共有していたときは、印刷用エンジンの取得後に Undo すると元の内容が印刷側に戻った。

## 決定

適用済みの墨消しを含むタブから出力するときは、編集後の内容を使う。PDF の書き出しでは、墨消しで不要になったストリームを除く。印刷ジョブは取得時点の独立したコピーを使い、その後の Undo で内容を変えない。墨消しを反映した印刷用コピーを作れなければ、印刷用エンジンの取得を失敗とする。

編集中の文書では Undo に必要な履歴を保持する。表示や検索は、その時点の編集状態に追従する。

## 影響

- 利用者は墨消しを適用した状態で出力し、元のタブでも編集を続けられる。出力経路には編集結果の参照と不要ストリームの除去が必要になる。
- 印刷用コピーには時間とメモリがかかる。下書きの墨消し注釈や CropBox によるトリミングでは本文が残る。

## 関連 ADR

- [ADR-001 の決定](001-pdfium-default-renderer.md#決定) — 遅延編集を含むエンジンの役割分担。
- [ADR-003 の決定](003-publish-complete-pdf-saves.md#決定) — PDF の全体書き出しを完成後に公開する。

## 参照

2026-11-29 照合。採用済みの判断を遡って記録した。

- `PdfCopyOptions`、`EngineMupdfSaveCopy`、`EngineMupdfCopyForPrint` と、従来印刷・Windows 11 印刷が使う `CreatePrintEngine`。 [EngineMupdf.cpp](../../../src/shared/EngineMupdf.cpp) · [Print.cpp](../../../src/shared/Print.cpp) · [PrintWin11.cpp](../../../src/shared/PrintWin11.cpp)
- 元ファイルの再読込と不要ストリームからの再現、Undo と出力の検証。採用コミットは `24c7c7000` と `298659fed`。 [R02](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#r02-applied-redactions-in-tool-output) · [R11](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#r11-r12-r16-r17-print-reads-and-input)
- ツール出力と印刷用ビットマップの回帰試験、現行機能の範囲。 [PDF ツールの試験](../../../tests/pdf-tools-encrypted.ts) · [墨消し・Undo の試験](../../../tests/ad-hoc-pdfium-redaction-undo.ts) · [PDF ツール](../limitations.md#pdf-tools) · [印刷](../limitations.md#printing)
