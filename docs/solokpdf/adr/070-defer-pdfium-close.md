---
id: "070"
status: Proposed
date: "2026-12-27"
---

# ADR-070 PDFium 文書を閉じ終わるまで入力を保持する

## 背景

多数のページを読み込んだ PDF では、タブを切り替えた後も PDFium が文書を閉じる間、UI スレッドが再描画や次の入力を処理できない。PDFium は文書を閉じるまで入力を借用する。文書が違っても PDFium の呼び出しは直列化する必要がある。

## 決定

閲覧中の UI スレッドでは、読み込みの多い文書の最終的な解放を別スレッドに委ねられるようにする。PDFium 文書、入力の読み取りに必要な情報と実体、ランタイムの参照を一緒に引き渡す。ページとフォームを先に閉じ、ウィンドウやエンジンへの参照は渡さない。

解放を始める前に短い猶予を設けて、直後の再描画や連続したタブ操作を優先する。連続操作でも無期限に先送りしない。

## 影響

タブが消えた後も、解放が終わるまで入力とメモリを保持する。保留は同時に 1 文書までとし、上限に達した場合やスレッドを開始できない場合は同期的に閉じる。解放中に別の操作が PDFium を必要とすると待ちが生じる。終了時は新たな委託を止め、進行中の処理を既存の終了管理に含める。

## 検討した案

コントローラーごと別スレッドで破棄すると、ウィンドウや描画キャッシュの後処理も移ってしまう。UI に依存しない PDFium 文書の解放だけを切り離す。

## 関連 ADR

- [ADR-005 の決定](005-retain-open-pdf-source.md#決定)で定めた、開いた入力を使い続ける保証を文書の解放完了まで保つ。

## 参照

2026-12-27 確認。

- [変更前の閲覧・診断計測](https://github.com/elle-et-noire/solokpdf/actions/runs/51980737551) の `Profile tab close`。
- [引き渡し直後に解放した計測](https://github.com/elle-et-noire/solokpdf/actions/runs/51983404502) の `Profile tab close` で、続けて閉じた別の文書にロック待ちが発生した。
- [猶予を設けた計測](https://github.com/elle-et-noire/solokpdf/actions/runs/51986046896) の `Measure PDF tabs` と [Phase 5B の結果](../performance-5b.md#結果)。
- [EnginePdfium.cpp](../../../src/solokpdf/EnginePdfium.cpp) の `EnginePdfium::~EnginePdfium`、`TryDeferClose`、`ClosePdfiumDocument`。
- [PdfiumRuntime.cpp](../../../src/solokpdf/PdfiumRuntime.cpp) の `gPdfiumLock` と `PdfiumRuntime::Release`。
- [SumatraPDF.cpp](../../../src/SumatraPDF.cpp) の `DeleteControllerAsync`、`RunMessageLoop` 前後と `AreDangerousThreadsPending` の終了判定。
