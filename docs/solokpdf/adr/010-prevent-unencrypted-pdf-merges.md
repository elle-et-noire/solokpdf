---
id: "010"
status: Accepted
date: "2026-11-29"
---

# ADR-010 暗号化 PDF のページを含む結合結果は暗号化する

## 背景

Win32 版の Merge PDF は、起点タブの PDF を基準にして、しおり、リンク、注釈を保持する。結合結果は一つの PDF で、基準文書の暗号化を引き継ぐ。対策前は、基準が平文の場合、暗号化された別の PDF から取り込んだページも平文で保存されていた。

起点を変えずに保存すれば、ページを並べ替えても出力の暗号化や開くためのパスワードが変わらない。混在時の挙動は、基準文書をそのまま保存する設計を暗号化にも適用した結果と推定する。導入時の履歴で確認できた基準文書の選定理由は、しおり、リンク、注釈の保持である。

## 決定

結合結果に暗号化された入力のページが一つでも含まれる場合、平文での保存を拒否する。判定には、保存処理が実際に開いた入力と、結合結果に含めるページを使う。パスワード入力を求めない暗号化 PDF も対象とする。

起点文書が平文の場合は理由を表示し、Encrypt PDF で暗号化した起点文書から結合をやり直せるよう案内する。起点文書が暗号化されている場合は、その暗号化で保存する。Save と Save As に同じ規則を適用する。

## 影響

- ページを追加するだけで暗号化された内容が平文になる経路を閉じる。保存を拒否した場合も既存の出力先を保持する。
- 平文を起点に暗号化されたページを取り込む操作は、起点の暗号化と結合のやり直しが必要になる。
- 結果全体は起点文書の資格情報で開く。追加元ごとのアクセス権は結合結果へ個別に引き継げない。

## 検討した案

- 警告を確認すれば平文で結合できるようにする案は、結合にも復号の入口を増やすため見送る。
- 結合ダイアログで出力用のパスワードを指定する案は、混在時の保存を一度で行える。今回は既存の Encrypt PDF を使い、結合が担当する範囲を絞る。

## 関連 ADR

- [ADR-006 の決定](006-preserve-pdf-tool-encryption.md#決定) — 出力は起点文書の暗号化を引き継ぐ。
- [ADR-003 の決定](003-publish-complete-pdf-saves.md#決定) — 失敗時の出力先の保護。

## 参照

2026-11-29 に `67c9db415` の実装と導入履歴を照合した。同日、対策を入れた Win32 Debug を非表示デスクトップで実行し、PDFium と MuPDF の両方で `pdf-tools-encrypted` が通過した。

- `de08bfda6` で基準文書の選定理由を、`7fc59b7cd` で PDF ツールが元の暗号化を保つ方針を確認した。 [暗号化の採用記録](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#r02-applied-redactions-in-tool-output)
- `MergePdfWnd::SaveTo`、`EngineMupdfMergePdfs`、`gPdfDefaultWriteOptions`、MuPDF の `do_encrypt == PDF_ENCRYPT_KEEP` 分岐。 [MergePdf.cpp](../../../src/MergePdf.cpp) · [EngineMupdf.cpp](../../../src/shared/EngineMupdf.cpp) · [pdf-write.c](../../../ext/mupdf/source/pdf/pdf-write.c)
- `checkMixedMerge` は Save と Save As の拒否、既存の保存先の保持、ページの並べ替え・除外、保存前の入力差し替えと空のユーザーパスワードをカバーする。暗号化された起点からは、元のパスワードで開ける結合結果とページの内容を確認する。 [暗号化ツール試験](../../../tests/pdf-tools-encrypted.ts)
