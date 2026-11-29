---
id: "005"
status: Accepted
date: "2026-11-29"
---

# ADR-005 PDFium で開いた PDF の入力実体を保持する

## 背景

PDFium は閲覧を始めてから遅延編集や印刷設定の読み取りを行う。これらの操作がパスから開き直すと、元ファイルの名前変更や削除で失敗し、同名ファイルへの差し替えでは表示と異なる文書を読むことがあった。

## 決定

開いた PDFium 文書は、読み込み済みのバイト列または開いたファイル実体を保持する。遅延編集、元データからの複製、補助読み取り、元データの別名保存は、その入力を同じタブの元データとして使う。大きい PDF はファイル実体を基にストリーミングを続ける。別名保存で保持中のファイル実体を指す保存先は、ハードリンクを含めて自己コピーとして扱う。

## 影響

- 名前変更・削除・同名ファイルへの差し替え後も、再読み込みで文書を切り替えるまで、元の入力を使う。大きい PDF を同じファイル実体に直接上書きした場合は再読み込みが必要になる。
- バイト列やハンドルを利用者の寿命まで保持する。遅延編集が PDFium の所有者より長く生存する場合も、入力を読めるようにする。MuPDF 単独経路や他形式の元入力の扱いは各エンジンの契約に従う。

## 関連 ADR

- [ADR-001 の決定](001-pdfium-default-renderer.md#決定) — 同じ元入力を複数のエンジンで扱う背景。
- [ADR-002 の決定](002-protect-unsaved-pdf-edits.md#決定) — 外部更新で開いているタブを切り替える条件。

## 参照

2026-11-29 照合。採用済みの判断を遡って記録した。

- `EnginePdfium::Clone`、`ReadSource`、`SaveFileAs`、`CreateEngineMupdfFromHandle` と保持中の入力を使う編集エンジン生成。 [EnginePdfium.cpp](../../../src/solokpdf/EnginePdfium.cpp) · [EngineMupdf.cpp](../../../src/shared/EngineMupdf.cpp)
- 小・大サイズでの名前変更、差し替え、削除、ハードリンクと借用寿命の検証。採用コミットは `7d107cea8`。 [E20 の記録](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#e20-document-lifetime-2026-11-10) · [入力実体の回帰試験](../../../tests/ad-hoc-pdfium-source-lifetime.ts)
- 元データと編集結果の区別、ファイル保持と借用の契約。 [現行設計](../architecture.md#元データと借用の寿命) · [R03 の保存経路の確認](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#r03-save-as-input-selection)
