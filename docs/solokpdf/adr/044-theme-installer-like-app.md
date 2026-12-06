---
id: "044"
status: Accepted
date: "2026-12-07"
---

# ADR-044 インストーラーとアンインストーラーをアプリのテーマで描く

## 背景

SolokPDF のインストーラーとアンインストーラーは、上流の黄色い背景と Impact 体の `SUMATRAPDF` の文字を描き、ボタンとチェックボックスは Windows のものだった。設定を読まないため現在のテーマがなく、`Theme*Color()` を呼べなかった。アプリの窓とダイアログはどれも一つのテーマと一つの部品の見た目（`ChromeCtrl`）で描く（ADR-026、ADR-028）が、この 2 つの窓だけが外れていた。

インストーラーは `libsumatrapdf.dll` を読み込む前に動き、設定を書いてはならない（`LoadSettings` は設定ファイルがなければ作り、移行も行う）。mupdf はその DLL にあるため、SVG の Lucide アイコンは描けない。ログビューアー logview は別のプロジェクトで、gui/ と base/ だけをリンクする。

所有者は 2026-12-07 に、インストーラー、アンインストーラー、logview をアプリと同じテーマ、部品、フォントで描くよう指示した。

## 決定

インストーラーとアンインストーラーは、インストール済みアプリの設定のテーマと UI フォントで描く。

- 設定は `-appdata` があればその場所、なければ `%LOCALAPPDATA%\SolokPDF` の `SolokPDF-settings.txt` を読むだけで、書かない。読めなければ既定値（Light）を使う。窓を作るときだけ読み、サイレントインストールは読まない。
- テーマの解決はアプリと同じ処理に任せる。Theme = System（Follow Windows）は Windows のアプリのモードに従い、窓を開いている間の切り替えとハイコントラストにも追従する。
- 窓はアプリのダイアログ（`WindowBase`）とし、ボタン、チェックボックス、入力欄は `ChromeCtrl` のダイアログ面の部品、文字はダイアログの UI フォントで描く。窓の大きさ、クラス名、手順、選択肢、コマンドラインの扱いは変えない。
- 上部には About と同じロゴと製品名 `SolokPDF`、その下にバージョンの行を置く。失敗の表示は通知の警告色、進捗は強調色（黄色）のバーで示す。
- 権限昇格が必要なとき、Install ボタンは Lucide の shield の形を線で描く（Windows の UAC の盾の代わり）。

logview はアプリの設定とテーマを読まない。gui/ の配色（システムの色から作る既定値）、`ChromeCtrl` の部品、アプリのダイアログの既定フォントで描き、検索の一致は強調色の黄色で示す。

## 影響

- インストーラーの見た目は、使っているアプリのテーマにそろう。テーマの色や部品を変えると、インストーラーも同じ変更を受ける。
- インストーラーは設定ファイルを読む。読めない値は既定値として扱い、ファイルには触れない。`installer-theme.ts` が、テーマの反映と設定ファイルが書き換わらないことを確かめる。
- 仮想のボタンに置き換えたため、Options と Install は子ウィンドウでなくなった。テストは `kWmAppShowOptions`（`WM_APP + 44`）で選択肢を開き、ボタンの行の位置を得る。Tab の順序はレイアウトの順になる。
- Windows のネイティブのボタン（`Button`）は使う箇所がなくなったため削除した。
- logview は Windows の色（ハイコントラストを含む）に従うが、アプリの Dark テーマや UIFontName には従わない。

## 検討した案

- インストーラーに Windows の部品と色を残す案。アプリの全ての窓を一つのテーマで描く方針に反する。
- `LoadSettings` を呼ぶ案。設定ファイルがなければ作り、移行処理も走るため、インストーラーが設定を書いてしまう。
- インストーラーが `libsumatrapdf.dll` を読み込み、SVG のアイコンを描く案。インストーラーが DLL を展開する前に窓を出すため使えない。
- logview にテーマの定義と設定の読み込みを持ち込む案。テーマはアプリの層（設定、コマンド、翻訳）に依存し、開発用のツールに見合わない。

## 関連 ADR

- 選択と状態の色。 [ADR-026 の決定](026-mark-states-with-accent.md#決定)
- 操作面を本文と同じ色で描く。 [ADR-028 の決定](028-draw-chrome-as-canvas.md#決定)
- SolokPDF のアプリ識別子と設定ファイル名。 [ADR-007 の決定](007-separate-solokpdf-identity.md#決定)

## 参照

2026-12-07 に Win32 Debug 版のインストーラー、アンインストーラー、logview を非表示デスクトップで起動し、Light と Dark の設定で撮影した（インストールとアンインストールは実行していない）。変更前は Theme に関係なく黄色の背景と Impact の文字、Windows のボタンだった。変更後は設定のテーマの背景と部品で描かれ、[installer-theme.ts](../../../tests/installer-theme.ts) が成功した。

- 書かずに設定を読む `LoadSettingsReadOnly`。 [AppSettings.cpp](../../../src/shared/AppSettings.cpp)
- 窓の作成とテーマ `CreateInstallerFrame`、`InstallerOnSettingChange`、上部と文言 `NewInstallerLayout`、`NewInstallerMessage`。 [InstallerCommon.cpp](../../../src/InstallerCommon.cpp)
- ロゴ `NewAppBrand`。 [HomePage.cpp](../../../src/HomePage.cpp)
- 盾 `ShieldButton`、進捗 `PaintProgress`、選択肢 `UpdateUIForOptionsState`。 [Installer.cpp](../../../src/Installer.cpp)
- アンインストーラー `CreateUninstallerWindow`。 [Uninstaller.cpp](../../../src/Uninstaller.cpp)
- logview の配色 `ColLogText`、部品 `NewToolButton`。 [logview.cpp](../../../src/tools/logview/logview.cpp)
