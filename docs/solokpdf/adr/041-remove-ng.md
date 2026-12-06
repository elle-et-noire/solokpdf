---
id: "041"
status: Accepted
date: "2026-12-07"
---

# ADR-041 上流の ng を SolokPDF から取り除く

## 背景

上流の SumatraPDF には、Win32 版とは別に macOS、Linux、WebAssembly 向けの ng（`src/ng/`）がある。ng は GPUI（`ext/gpui/`）で UI を描き、専用のビルド（`cmd/ng-build.ts` と `cmd/helper/ng-*.ts`）と試験を持つ。

SolokPDF は Win32 版だけを製品とする。所有者は 2026-11-17 に ng の開発を凍結し、SolokPDF の CI は ng をビルドしていない。それでも ng のコード（`src/ng/` 3.7 MB、`ext/gpui/` 13 MB）、ビルド、試験、手順書が残り、作業者は変更のたびに ng への影響を確かめるかどうかを判断していた。所有者は 2026-12-07 に「ngのsrc/ng/は削除していいです」と指示した。

制約として、Win32 版のビルドと上流の取り込みを妨げてはならない。共有コード（`src/shared/` など）は上流と同じ形で ng 向けの分岐を持つ。

## 決定

ng と、ng だけが使うものを SolokPDF から取り除く。

- `src/ng/`、`ext/gpui/`、`cmd/ng-*.ts`、`cmd/helper/ng-*.ts`、ng だけが使うビルド補助（Fedora、Linux のアイコン、埋め込みデータ）を削除する。
- ng の対象を動かす試験、wasm の試験、ng でだけ実行していた試験を削除する。Win32 も検査する試験（`build-cli`、`lint-control-ids`）は ng の部分だけを外す。
- wasm 向けの文書と、手順書の ng の節を削除する。
- `src/shared/` などの `#if defined(SUMATRA_NG)` の分岐、`*_posix.cpp` などの他の OS 向けのファイル、試験の `USE_NG` の分岐は残す。上流の変更をそのまま取り込めるようにするためである。試験の `-ng` は使えないことを示して終了する。
- 上流が ng の削除したパスを変更したら、取り込みでは削除のまま解決する（[upstream-merges.md](../upstream-merges.md#resolving-ng-changes)）。

## 影響

- 作業者は ng への影響を確かめずに変更できる。リポジトリは約 16 MB 小さくなる。
- macOS、Linux、WebAssembly 向けの SolokPDF は作れない。必要になったら上流の ng から改めて取り込む。
- 上流の取り込みでは、ng のパスの変更が削除との競合として現れる。解決は機械的に削除を選ぶ。
- 共有コードには使われない ng の分岐が残る。

## 検討した案

- 凍結したまま残す: 作業者が ng への影響を判断し続ける負担と、試験や手順書の分岐が残る。
- `SUMATRA_NG` の分岐も削除する: 76 ファイルが上流と食い違い、取り込みのたびに競合が増える。

## 参照

- 2026-12-07 に、Win32 の premake 対象が `ext/gpui/` と `src/ng/` を参照しないこと、`src/shared/` の GPUI の取り込みがすべて `SUMATRA_NG` の分岐の中にあることを確かめた。 [premake5.lua](../../../premake5.lua) · [premake5.files.lua](../../../premake5.files.lua)
- [試験の補助（`USE_NG`）](../../../tests/util.ts)
