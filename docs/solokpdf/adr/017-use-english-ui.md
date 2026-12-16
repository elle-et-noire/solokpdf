---
id: "017"
status: Accepted
date: "2026-11-29"
---

# ADR-017 SolokPDF の UI は英語で提供する

## 背景

SolokPDF のアプリ UI は英語のみを提供する方針。Win32 版には上流から引き継いだ Change Language と `UiLanguage` がある。言語ダイアログは組み込みの言語一覧を示す。翻訳リソースが空のローカル Debug 版では、日本語を選んでも表示は英語のままだった。

メニューから外した後も、言語ダイアログのコード（`ChangeLanguageDialog.cpp`）は PDFium を使わない上流構成のビルドのために残り、ダイアログ共通の変更のたびに保守が必要だった。SolokPDF の構成ではこのダイアログを開く経路がない。

## 決定

SolokPDF Win32 のアプリ UI は英語で提供する。Change Language をメニューとコマンドパレットから外し、`UiLanguage` を画面とパレットの設定一覧に出さない。既存の設定ファイルに言語値があっても読み込めるようにし、アプリ UI には英語を使う。Windows が提供する共通ダイアログの文言は Windows に委ねる。

言語ダイアログのコードは削除する。コマンドの番号は位置で決まるため `CmdChangeLanguage` は残し、どのビルドでもメニューとパレットに出さず、実行しても何もしない。翻訳データの読み込みは変えない。

## 影響

- メニューに出る言語機能と製品の提供範囲が一致する。ビルドに上流の翻訳データがあっても SolokPDF の UI 言語は変わらない。
- 言語切替に割り当てた既存のショートカットからも言語は変わらない。設定ファイルの形式は維持する。
- 言語ダイアログを保守する負担がなくなる。PDFium を使わない上流構成のビルドでも Change Language は表示されず、上流の更新を取り込むときは言語ダイアログへの変更を捨てる。

## 検討した案

- 翻訳データがあるビルドだけに言語切替を出す案。翻訳データの有無で操作と提供言語が変わり、英語のみという製品方針をビルドごとに変えることになる。

## 関連 ADR

- 製品として無効な機能を表示から外し、設定の読み取り互換性を保つ。 [ADR-014 の決定](014-show-solokpdf-capabilities.md#決定)

## 参照

2026-11-29 に依頼者から英語のみの方針を確認した。独日翻訳を埋め込んだ Win32 Debug を非表示デスクトップで実行し、旧設定や起動引数に言語の指定があっても英語になることを確認した。 [設定・履歴・英語 UI の検証](../testing.md#settings-home-history-and-english-ui)

- `SetCurrentLangByCode` の言語選択、`UiLanguage` の定義とパレットの `GetCommandVisibility`。 [Translations.cpp](../../../src/shared/Translations.cpp) · [gen-settings.ts](../../../cmd/gen-settings.ts) · [CommandAvailability.cpp](../../../src/shared/CommandAvailability.cpp)
- `translations.txt` の埋め込み。 [pack-embedded-prebuild.cmd](../../../cmd/pack-embedded-prebuild.cmd)
- 2026-12-17 に言語ダイアログのコードを削除した。それまで `CmdChangeLanguage` から開く処理は `SOLOKPDF_PDFIUM` のない構成だけにあった。 [SumatraPDF.cpp](../../../src/SumatraPDF.cpp) · [CommandAvailability.cpp](../../../src/shared/CommandAvailability.cpp)
