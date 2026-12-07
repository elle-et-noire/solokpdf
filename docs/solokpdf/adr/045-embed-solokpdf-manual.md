---
id: "045"
status: Accepted
date: "2026-12-07"
---

# ADR-045 SolokPDF のマニュアルをこのリポジトリに置き、アプリに埋め込む

## 背景

アプリはマニュアルを WebView2 で表示する。マニュアルの Markdown は上流の sumatra-website リポジトリにあり、ビルドがそれを `.work/docs` に集めて exe に埋め込む。このリポジトリにも CI にもその checkout はないため、SolokPDF の exe はマニュアルを持たず、表示できないときは sumatrapdfreader.org を開いていた。

上流のマニュアルは編集モード、設定ダイアログ、MuPDF だけの PDF 表示など、SolokPDF にない画面を説明する（ADR-014 の検討した案）。それでも Home のヒント、通知、AI Chat、PDF Script と LaTeX のダイアログは上流のページ名でマニュアルを開き、About も上流のマニュアルにリンクしていた。

所有者は 2026-12-07 に、SolokPDF のマニュアルをこのリポジトリに書き、Help から開けるよう指示した。

## 決定

SolokPDF のマニュアルは `docs/solokpdf/manual` の Markdown とし、ビルドがこれを exe に埋め込む。CI と -quick を含むすべてのビルドが同じ手順でこれを使う。

- Help の SolokPDF Manual、Keyboard Shortcuts のページ、設定画面の Help はこのマニュアルを開く。
- アプリが上流のページ名で開くリンクは、対応する SolokPDF のページと見出しに読み替える。上流のコードのページ名は変えない。
- WebView2 がないときは、同じページを GitHub で開く。Help と About から sumatrapdfreader.org のマニュアルへはリンクしない。上流の情報は About の上流ウェブサイトのリンクに残す。
- キーボードショートカットとコマンドのページは、コードから生成する。

## 影響

- マニュアルは SolokPDF の画面と機能を説明し、コードと同じコミットで更新できる。オフラインでも読める。
- 上流をマージしても、上流のマニュアルの変更は SolokPDF に入らない。上流が新しいページ名でリンクを足したら、読み替えの表に加える必要がある。`lint-manual.ts` がアプリの開くページ、ページ間のリンク、生成ページの鮮度を確かめ、CI で漏れを止める。
- 上流の PDF スクリプト例と LLM 向けの全文ページはマニュアルに入らない。
- About の上流マニュアルへのリンクはなくなる。上流の情報は上流ウェブサイトのリンクからたどる。

## 検討した案

- sumatra-website を取得して上流のマニュアルを埋め込む案。SolokPDF にない画面を説明し続け、非公開の checkout に CI が依存する。
- マニュアルを GitHub のページとしてだけ公開し、アプリはブラウザーで開く案。オフラインで読めず、アプリのテーマ、Ctrl+K の検索、コマンド一覧の検索が使えない。
- アプリの全てのリンクを SolokPDF のページ名に書き換える案。上流のマージのたびに多くのファイルで衝突する。

## 関連 ADR

- 設定とヘルプは SolokPDF の機能を示す。About の上流資料リンクはウェブサイトだけにする。 [ADR-014 の決定](014-show-solokpdf-capabilities.md#決定)
- 上流の ng を取り除く。 [ADR-041 の決定](041-remove-ng.md#決定)

## 参照

2026-12-07 に Debug 版（-quick）で、Help → SolokPDF Manual が埋め込みの索引を、Keyboard Shortcuts が生成ページを表示することを [solok-manual.ts](../../../tests/solok-manual.ts) で、About のリンクを [ad-hoc-about-links.ts](../../../tests/ad-hoc-about-links.ts) で確かめた。[lint-manual.ts](../../../tests/lint-manual.ts) は 17 ページとアプリの 41 か所のリンクを確かめた。

- マニュアル。 [SolokPDF-documentation.md](../manual/SolokPDF-documentation.md)
- 生成ページ `genManualPages`。 [solok-gen-manual.ts](../../../cmd/solok-gen-manual.ts)
- 埋め込みの準備 `writeManualPakFiles`。 [gen-docs.ts](../../../cmd/gen-docs.ts)
- ページ名の読み替え `gSolokManualPages`、`DocURIToWebUrlTemp`。 [SumatraPDFCommon.cpp](../../../src/shared/SumatraPDFCommon.cpp)
- `LaunchDocumentation`、`MaybeLaunchDocumentation`。 [SumatraPDF.cpp](../../../src/SumatraPDF.cpp)
