---
id: "006"
status: Accepted
date: "2026-11-29"
---

# ADR-006 PDF ツールは既定で入力の暗号化を維持する

## 背景

PDF の圧縮やページ抽出は別の PDF を作る。ツールは入力を開き直すため、入力の暗号化を維持しながら、履歴の復号キーだけで開いた PDF も扱う必要がある。未保存の編集があれば、出力にはその編集内容を含める。

## 決定

Win32 版の Bake、Compress、Decompress、Extract Pages、Delete Pages、Save Trimmed Pages As は、入力 PDF の暗号化の有無を引き継ぐ。暗号化された入力からの出力は、元のパスワードで開ける状態を保つ。Merge PDF は、結合を開始したタブの PDF を基準に出力全体の暗号化を決める。暗号化されたページを含む場合は [ADR-010 の決定](010-prevent-unencrypted-pdf-merges.md#決定) に従う。

Encrypt PDF は、非暗号化 PDF から指定したパスワードで開く AES-256 のコピーを作る。Decrypt PDF は、解除済みの PDF から暗号化のないコピーを作る。テキスト抽出と画像変換は、それぞれテキストと画像を出力する。

単一入力のファイルツールが暗号化 PDF をディスクから開き直すときは、タブで開いた版と照合した入力を使う。照合できなければ出力を作らない。ユーザーパスワードが空の暗号化 PDF も、通常ツールでは暗号化を維持し、Decrypt PDF では復号できる。未保存の編集をツールへ渡す一時 PDF も、編集元の暗号化を引き継ぐ。

## 影響

- 通常の PDF 変換で元のパスワードを使い続けられる。履歴の復号キーだけで開いた場合も、対象の入力に対してツールを実行できる。
- 出力経路には、入力と資格情報の対応付けと、一時 PDF を含む暗号化の維持が必要になる。暗号化された起点からの Merge では、その暗号化が追加ページにも適用される。

## 関連 ADR

- [ADR-004 の決定](004-preserve-applied-redactions.md#決定) — 出力に使う編集内容。
- [ADR-005 の決定](005-retain-open-pdf-source.md#決定) — PDFium が保持する元入力。
- [ADR-010 の決定](010-prevent-unencrypted-pdf-merges.md#決定) — 暗号化されたページを含む結合の平文保存を拒否する。

## 参照

2026-11-29 に `fe78a57a5` の実装を照合し、採用済みの判断を遡って記録した。

- 暗号化を維持する採用コミット `7fc59b7cd`、編集結果を使う `24c7c7000`、復号の採用記録。 [R02](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#r02-applied-redactions-in-tool-output) · [R32](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#r15-r30-r31-r32-reload-ci-and-decrypt)
- `PdfToolDialog::GetPdfInput` と各ダイアログの出力設定、`MergePdfWnd::SaveTo`、`MatchEncryptedToolInput`、`EngineMupdfSaveCopy`、`EngineMupdfSaveCropped`、`EngineMupdfMergePdfs`。 [PdfTools.cpp](../../../src/PdfTools.cpp) · [MergePdf.cpp](../../../src/MergePdf.cpp) · [EngineMupdf.cpp](../../../src/shared/EngineMupdf.cpp)
- 元のパスワードで開く出力、明示的な復号、記憶済みキーの再利用。2026-11-29 の追加試験で両エンジンの差し替え拒否と空のユーザーパスワードでの出力を確認した。 [暗号化ツール試験](../../../tests/pdf-tools-encrypted.ts) · [記憶済みキーの試験](../../../tests/pdf-decrypt-remembered-key.ts) · [追加検証の結果](inventory.md#暗号化-pdf-の追加検証)
- 出力と資格情報の契約、回帰試験の対象と未確認点。 [現行設計](../architecture.md#pdf-ツール出力の暗号化) · [暗号化 PDF の照合](inventory.md#暗号化-pdf-の出力の照合)
