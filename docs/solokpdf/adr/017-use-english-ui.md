---
id: "017"
status: Proposed
date: "2026-11-29"
---

# ADR-017 SolokPDF の UI は英語で提供する

## 背景

SolokPDF のアプリ UI は英語のみを提供する方針。Win32 版には上流から引き継いだ Change Language と `UiLanguage` がある。言語ダイアログは組み込みの言語一覧を示す。翻訳リソースが空のローカル Debug 版では、日本語を選んでも表示は英語のままだった。

## 決定

SolokPDF Win32 のアプリ UI は英語で提供する。Change Language をメニューとコマンドパレットから外し、`UiLanguage` を画面とパレットの設定一覧に出さない。既存の設定ファイルに言語値があっても読み込めるようにし、アプリ UI には英語を使う。Windows が提供する共通ダイアログの文言は Windows に委ねる。

## 影響

- メニューに出る言語機能と製品の提供範囲が一致する。ビルドに上流の翻訳データがあっても SolokPDF の UI 言語は変わらない。
- 言語切替に割り当てた既存のショートカットからも言語は変わらない。設定ファイルの形式は維持する。

## 検討した案

- 翻訳データがあるビルドだけに言語切替を出す案。翻訳データの有無で操作と提供言語が変わり、英語のみという製品方針をビルドごとに変えることになる。

## 関連 ADR

- 製品として無効な機能を表示から外し、設定の読み取り互換性を保つ。 [ADR-014 の決定](014-show-solokpdf-capabilities.md#決定)

## 参照

2026-11-29 に依頼者から UI の英語のみの方針を確認した。同日にローカル Debug 版で日本語を選び、翻訳リソースが 0 バイトで、表示が英語のままであることを確認した。`3df241765` の Release CI 定義には翻訳取得の手順がない。

- `ChangeLanguageWnd::FilterList`、`SetCurrentLangByCode`、`UiLanguage` の定義。 [ChangeLanguageDialog.cpp](../../../src/ChangeLanguageDialog.cpp) · [Translations.cpp](../../../src/shared/Translations.cpp) · [gen-settings.ts](../../../cmd/gen-settings.ts)
- `translations.txt` の埋め込みと Release ビルド。 [pack-embedded-prebuild.cmd](../../../cmd/pack-embedded-prebuild.cmd) · [SolokPDF CI](../../../.github/workflows/solokpdf-ci.yml)
