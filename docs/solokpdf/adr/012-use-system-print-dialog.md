---
id: "012"
status: Proposed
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

2026-11-29 に印刷経路と Windows の API 仕様を照合した。

- `PrintCurrentFileCont` の `PrintDlgExW` 呼び出しと、旧経路の `TryPrintCurrentFileWin11`。 [Print.cpp](../../../src/shared/Print.cpp) · [PrintWin11.cpp](../../../src/shared/PrintWin11.cpp)
- Windows 標準の印刷プロパティシートと、アプリ独自のページを追加する `nPropertyPages`。 [Microsoft Learn](https://learn.microsoft.com/en-us/windows/win32/api/commdlg/ns-commdlg-printdlgexw)
