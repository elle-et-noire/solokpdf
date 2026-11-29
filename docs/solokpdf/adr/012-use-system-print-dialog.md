---
id: "012"
status: Accepted
date: "2026-11-29"
---

# ADR-012 プリンターの詳細設定を Windows に任せる

## 背景

SolokPDF のプレビュー付き印刷画面では、アプリが表示項目を指定する。用紙や両面印刷の選択肢があっても、機種固有の設定を含むドライバーのプロパティは開けない。従来の印刷画面にもアプリ独自の詳細設定タブがあり、どこで設定するかが分かりにくかった。

## 決定

SolokPDF の固定ページ文書では、Windows 標準の印刷ダイアログを直接開く。プリンター、用紙、給紙、両面印刷などは Windows とプリンタードライバーの画面で設定する。印刷ダイアログにアプリ独自の設定ページは追加しない。

## 影響

- 印刷画面と利用できる項目は Windows と選択したプリンターに従う。
- アプリによるプレビューと、印刷ごとに倍率や自動回転を変えるタブがなくなる。文書の配置には `PrinterDefaults` を使い、コマンドラインで印刷する場合は `-print-settings` も使える。
- 過去の設定ファイルはそのまま読み込める。`PrinterUI` の値にかかわらず Windows 標準の印刷ダイアログを開く。

## 検討した案

- プレビュー付き画面に選択肢を追加する方式では、ドライバーのプロパティを使えず、機種ごとの詳細設定を網羅できない。

## 参照

2026-11-29 に採用コミットと現行の印刷経路・設定定義を照合した。旧 `PrinterUI` は読み込み可能で、SolokPDF はその値にかかわらず追加ページなしで `PrintDlgExW` を呼ぶ。 [採用コミット `d19f1bf1c`](https://github.com/elle-et-noire/solokpdf/commit/d19f1bf1cc69de10cd3f122de859b369c6c4e44e)

- `PrintCurrentFileCont` の `PrintDlgExW` 呼び出し、`kUseSystemPrintDialog`、`PrinterUI` の設定定義。 [Print.cpp](../../../src/shared/Print.cpp) · [SumatraConfig.h](../../../src/shared/SumatraConfig.h) · [Settings.cpp](../../../src/Settings.cpp)
- Windows 標準の印刷プロパティシートは選択したプリンターのドライバー固有のページを扱う。`nPropertyPages` はアプリが追加するページ数を示す。 [Print Property Sheet](https://learn.microsoft.com/en-us/windows/win32/dlgbox/print-property-sheet) · [PRINTDLGEXW](https://learn.microsoft.com/en-us/windows/win32/api/commdlg/ns-commdlg-printdlgexw)
- 同日、非表示デスクトップ上の Win32 Debug で PDFium と MuPDF の両方が `print-dialog-multi-file` に合格した。単一・複数ファイルと旧 `PrinterUI = modern` のケースで、標準経路とアプリ追加ページ数が 0 であることをログで確認した。 [回帰テスト](../../../tests/print-dialog-multi-file.ts)
