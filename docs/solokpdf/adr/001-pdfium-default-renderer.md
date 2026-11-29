---
id: "001"
status: Accepted
date: "2026-11-29"
---

# ADR-001 PDFium を標準の PDF 描画エンジンにする

## 背景

フォークの元になった SumatraPDF は MuPDF で PDF を描画する。SolokPDF では、MuPDF で文字が細く見えるという課題を解消しつつ、既存の PDF 編集機能を使い続ける必要があった。

## 決定

SolokPDF Win32 版は、通常の PDF 表示に PDFium を使う。PDFium で開けず代替可能な場合は MuPDF に切り替える。注釈やフォームの編集など、MuPDF が必要な操作は、同じ文書を必要に応じて MuPDF で開いて処理する。

表示では PDFium の文字の見え方を優先し、起動時間やメモリの改善もその見え方を保つ範囲で行う。個々の操作で使う描画経路や編集時の契約は現行設計書で扱う。

## 影響

標準表示の文字の見え方を保ちながら、既存の編集機能と代替経路を利用できる。両ライブラリの配布と検証が必要になり、同一文書を両エンジンで扱う場合は、文書の寿命や編集結果の整合を保つ必要がある。

PDFium の注釈編集を試した際は、増分保存で解析済みオブジェクト全体を書き出し、注釈一件で最大 35 MB 増えた。線の端点や頂点の設定と、一部の注釈の外観生成も別途実装する必要があった。

## 参照

2026-11-29 照合。既存の方針を遡って記録した。

- [SolokPDF の表示品質方針](../README.md#priority) — 文字の見え方を優先する理由
- [ベースラインのエンジン構成](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#engine-map-at-baseline-842ea1be5) — フォーク前の構成
- [EngineCreate.cpp](../../../src/shared/EngineCreate.cpp) の `CreatePdfFromData` と `CreateEngineForKind` — エンジンの選択と代替条件
- [PDFium の注釈編集の試作記録](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/annotations.md#why-not-pdfiums-annotation-api)
- [現行設計書の PDF エンジンの役割](../architecture.md#pdf-エンジンの役割) — 描画と遅延編集の分担
