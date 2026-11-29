---
id: "008"
status: Accepted
date: "2026-11-29"
---

# ADR-008 PDF の読み取りで許す待機を用途で決める

## 背景

Win32 版では UI とワーカーが PDF の読み取りと描画で同じエンジンを使う。競合を空の結果として扱うと、ポインターを動かすまでリンクや入力欄が見つからないことがある。クリックや検索は利用者が要求した結果を返す必要があり、常時発生する hover や paint とは待機の要件が異なる。

## 決定

- PDF の hover と paint はページ・文書の読み取りロックが使用中なら今回の取得を見送る。hover は保留を扱い、利用できるキャッシュを使うか、後続の取得で結果を更新する。PDFium の遅延編集エンジンは生成済みのものだけを参照する。
- テキストの先読みはワーカーでロックを待てる。遅延編集エンジンは生成せず、部分取得は完全な検索結果と区別する。
- クリックやキー操作の照会は競合時に同じロックを使う中断可能な描画を取り消し、待機して照会をやり直せる。完全な検索や編集・添付先の解決など、編集エンジンを必要とする操作は生成を許す。クリック時の文字の当たり判定やリンクヒントなど、生成済みの情報で行う照会は現行設計の契約に従う。

待機の方針は PDF の読み取り競合に適用する。ロック取得後の初回解析や処理間の中断点には時間上限を設けていない。非 PDF で基底実装に委譲する読み取りは従来の同期処理を使う。

## 影響

- 通常のポインター操作が描画ロックの解放を待たずに済む。遅延編集エンジンの生成は必要な入口に限られる。
- 呼び出し側は保留、部分取得、空の確定結果を区別する。明示操作は中断した描画を再要求し、中断点のない処理や印刷の終了を待つ場合がある。

## 参照

2026-11-29 に `3b5522fb5` の Win32 実装を照合し、採用済みの判断を記録した。

- E18 の `fcaec8179`、操作側の読み取りを分けた `0d28f2ec0`、描画中断を広げた `b9fc2db89` と `d7adcbf5f`、既存の方針を維持した R12/R22。 [E18](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#e18-read-contracts-2026-11-10) · [E157](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#e157-closure)
- `ForAction`、`KeyboardLinkFollowingRecompute`、`CachedTextForPage` と `TextForAction`、PDFium の `ReadOwnElements` と `TryFormHighlightRects`。 [DisplayModel.cpp](../../../src/shared/DisplayModel.cpp) · [LinkFollow.cpp](../../../src/shared/LinkFollow.cpp) · [EngineBase.cpp](../../../src/shared/EngineBase.cpp) · [EnginePdfium.cpp](../../../src/solokpdf/EnginePdfium.cpp)
- 読み取り API の詳細、ロックの中断点、試験で確認した範囲。 [現行設計](../architecture.md#読み取り-api-の契約) · [競合の記録](../limitations.md#engine-contention-e133) · [読み取りの照合](inventory.md#読み取りで許す待機の照合) · [追加計測](inventory.md#読み取り待機の追加計測)
