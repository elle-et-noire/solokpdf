# SolokPDF 製品整合性の一次監査

2026-12-29、[84fea19401](https://github.com/elle-et-noire/solokpdf/tree/84fea1940152e7445352718c7c18dfde4208a670) が対象。通常の ZIP 利用で最初に直すのは、PDFium が使えないときの復旧案内。インストーラーでは、更新失敗時に旧版を復元できない可能性があり、利用を勧める前に対処が必要。外部通信では、アプリの更新停止と、文書を開いた際に起こりうる取得処理を分けて案内したい。

この記録は調査結果と提案。アプリの動作、配布物、既定値は変更していない。

## 判定と範囲

- **再現** は Windows の非表示デスクトップで Debug 版の表示や出力を確認したもの。**実装** はコード上の経路。**配布物** は同じコミットの CI 成果物を展開して確認したもの。文字列の存在だけで利用者への表示や送信を判定していない。
- **P1** は復旧やデータの扱いに関わるため最初に修正または検証する。**P2** は操作や問い合わせ先を誤りうるもの。**P3** は診断、出力、まれな経路の整合性。
- A 製品名・アイコン・リンク、B エラー・通知、C 外部通信、D 設定・共存、E 導入・削除、F コマンド・言語・ヘルプ、G PDF エンジン、H AI・外部ツール、I ZIP・同梱物を調査した。ID の先頭は主な該当分野を示す。

## 優先する問題

### B1 · P1 · PDFium の読み込み失敗時に開発用コマンドを案内する

**再現・配布物**。Debug 版の別フォルダーに `SolokPDF.exe` と `libsumatrapdf.dll` を置き、`pdfium.dll` を含めずに [テスト PDF](../../tests/issue-1809.pdf) を開く。`CmdShowErrors` で Windows エラー 126 とともに `Run bun cmd/solok-build.ts.` と表示された。MuPDF で閲覧を続けられる。CI 版の EXE にもこのコマンドがある。

![MuPDF で開いた文書のエラー詳細に開発用コマンドが残る](data/product-audit/pdfium-errors.png)

[読み込み処理](../../src/solokpdf/PdfiumRuntime.cpp#L21-L35) → [代替エンジンの選択](../../src/shared/EngineCreate.cpp#L418-L455) → [エラー表示](../../src/SumatraPDF.cpp#L12688)。ファイル名とエラー番号を残し、MuPDF で開けた場合はその旨を先に伝える。PDFium を戻す手順は同じ ZIP 全体の再展開とする。両方で開けない場合には成功を示す文言を出さない。

`libsumatrapdf.dll` の読み込み失敗では起動自体が止まる。こちらは [起動時の案内](manual/Portable-use.md#startup-errors) を維持する。確認した EXE に新しい起動文言があり、以前のウイルス対策ソフトの無効化を促す文言は見つからなかった。

### E1 · P1 · インストーラーが退避した EXE と別の名前で復元する

**実装・未再現**。[製品別の EXE 名](../../src/shared/SumatraConfig.h#L21-L26) を使い、[更新前の退避](../../src/Installer.cpp#L913-L938) で `SolokPDF.exe.copy` を作る。[成功時の削除と失敗時の復元](../../src/Installer.cpp#L941-L998) は `SumatraPDF.exe.copy` を探す。[コピーや展開が失敗したとき](../../src/Installer.cpp#L1932-L1979) に旧 EXE が戻らず、成功時も退避ファイルが残りうる。同じ場所に他製品の同名退避ファイルがある場合も影響を調べる。実際の消失は確認していない。

更新ごとに退避したファイルを記録し、復元と削除の対象をその集合に限定する。使い捨ての Windows 環境で上書き成功、EXE コピー失敗、途中の展開失敗を確認する。失敗時は旧版が起動し、成功時は今回の退避分だけが消え、別に置いた `SumatraPDF.exe.copy` は常に変わらないことを確認する。

### E2 · P1 · ZIP とインストーラーで PDFium の配置方法が異なる

**実装・配布物**。ZIP には [別途追加する](../../cmd/helper/solok-portable.ts#L109) `pdfium.dll` がある。[EXE に埋め込むファイル](../../premake5.lua#L1591) に同 DLL がなく、[インストーラーの展開先](../../src/Installer.cpp#L1022) にも別途コピーする処理を確認できなかった。空のフォルダーに `-install` や `-x` で展開すると、隣の DLL が見つからず MuPDF で表示される可能性がある。通常の ZIP 展開では CI が PDFium での表示を確認済み。

[現行の案内](manual/Portable-use.md#install-instead) はインストーラーを未検証としている。対応範囲を決め、提供する経路では DLL と必要な同梱文書を確認する。空の展開先からサンプルを開き、実際に使ったエンジンまで記録する。

## C・H 外部通信とデータの範囲

**C1 · P1 · 要検証**。更新停止だけではオフライン動作を判断できない。下表の条件を利用者向けにまとめる。最初にインターネット利用を制限した状態でのフォント取得を確認する。下表はコードと対象テストの結果で、全通信の記録ではない。

| 経路                     | 契機と対象                                                                                                                                                  | 確認結果・残る確認                                                                                                                                                            |
| ------------------------ | ----------------------------------------------------------------------------------------------------------------------------------------------------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| アプリ更新               | [ビルドで無効](../../src/shared/UpdateCheck.h#L7)                                                                                                           | 設定を有効にしてもコマンドが隠れ、直接実行しても更新開始ログが出ない。                                                                                                        |
| クラッシュ報告           | [送信設定](../../src/SumatraPDF.cpp#L17446-L17495) と [処理側](../../src/base/CrashHandler.cpp#L363)                                                        | 上流の署名条件を満たさない非 Debug 版は送信を無効化する。対象 EXE の埋め込み署名領域は空。上流への送信を示す証拠はない。将来の署名変更に備え、SolokPDF の送信方針を明示する。 |
| MuPDF フォント           | [同梱・システム・キャッシュで不足](../../src/shared/EmbeddedResources.cpp#L441-L545) すると [配布元](../../src/shared/mupdf/fonts_map.c#L16) から取得しうる | ローカルサーバーで EPUB の取得と再利用を確認。制限時の未取得フォントは未検証。文書そのものの送信を示す結果ではない。                                                          |
| CAJ 変換                 | [初回の導入確認と更新](../../src/shared/EngineCaj.cpp#L257-L306)                                                                                            | 導入済みの環境で CAJ を開くと、通信許可と約 24 時間の再確認間隔に応じて変換ツールを更新しうる。                                                                               |
| 電子署名の検証           | [署名検証](../../src/SumatraPDF.cpp#L6578-L6607) から [EU 信頼リスト](../../src/shared/EutlTrust.cpp#L414-L478) を取得しうる                                | 通信許可、キャッシュの有無と 7 日の期限などに依存。`-for-testing` で抑止されるため通常時の通信は未確認。                                                                      |
| SumatraPDF Web・外部検索 | [アップロード操作](../../src/SumatraPDFWebDialog.cpp#L564-L593) や [選択テキストの処理](../../src/shared/SelectionHandlers.cpp#L191)                        | サービス名と、利用者が渡すファイルや選択範囲を明示する。実サービスに文書は送っていない。                                                                                      |

**H1 · P1 · 説明の確認**。[AI Chat](manual/AI-Chat.md#L59-L75) では、保存済みでコピー可能な PDF を CLI に追加すると [Path が初期選択](../../src/AIChatPanel.cpp#L2157-L2174) される場合がある。ページ範囲を指定しても Path は PDF 全体の一時コピーを渡す。[折りたたみ表示](../../src/AIChatPanel.cpp#L2088-L2097) の `Full PDF` とマニュアルはこの挙動に一致する。意図しない送信は確認していない。展開時にも送信前に全体と範囲の違いが読み取れるか確認する。CLI の Path と [Custom AI の API](../../src/shared/AIChatAPI.cpp#L526-L592) は分けて検証する。

### C1・H1 の追試（2026-12-29）

- **C1**。Debug 版でテスト用 EPUB を開き、ローカルサーバーでフォント要求を計測した。修正前は `InternetAccess = 0` と `-restrict` でも各 1 件。修正後は両方とも 0 件。通信禁止時は正常なキャッシュを保持し、破損時にも再取得しなかった。通信許可時の初回取得は 1 件。[通信の契機と設定](manual/Settings.md#network-access) と [クラッシュ報告の方針](adr/074-keep-crash-reports-local.md#決定) を記載した。
- **H1**。4 ページの合成 PDF で 2 ページ目の Text を選択した。模擬 Codex CLI には Path オンで原本と同一のコピーと指定ページのテキスト、オフで指定ページのテキストだけが渡った。ローカルの Custom AI には PDF パスが含まれず、本文は指定ページだけだった。Path オンでは添付行の開閉にかかわらず [Full PDF](manual/AI-Chat.md#add-pdfs-to-a-question) を表示する。

## A・D・F・G ほかの修正候補

| ID      | 根拠と影響                                                                                                                                                                                                                                                                                                         | 修正後の確認                                                                                                                                                   |
| ------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ | -------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| D1 · P2 | **再現**。空の専用 `-appdata` で設定を保存すると、`SolokPDF-settings.txt` の先頭が `www.sumatrapdfreader.org/settings/settings3-7.html` を案内する。[生成元](../../cmd/gen-settings.ts#L3312) と [設定画面のヘルプ](../../src/AdvancedSettingsDialog.cpp#L2054) が異なる。                                         | 生成元を修正し、新規設定のリンクと画面から同じ SolokPDF の説明に着くことを確認。[制限設定のコメント](../../src/shared/RestrictedUseConfig.cpp#L112) も見直す。 |
| D2 · P2 | **配布物・実装**。ZIP の README は Program Files 外で常に同じフォルダーに設定を置くと読める。[実装](../../src/shared/AppTools.cpp#L140-L164) は書き込めない場合に `%LOCALAPPDATA%\SolokPDF` を使う。                                                                                                               | [マニュアル](manual/Portable-use.md#find-your-settings) に合わせ、書き込み不可の場合と `-appdata` 指定時を区別する。                                           |
| A1 · P2 | **再現**。`CmdListPrinters` は [SumatraPDF - Printers](../../src/SumatraPDF.cpp#L10435)、Debug のフォント一覧は [SumatraPDF - Fonts](../../src/SumatraPDF.cpp#L11742) と表示。                                                                                                                                     | 同じコマンドを開き、タイトルが SolokPDF を示すことを確認。                                                                                                     |
| F1 · P2 | **実装・既存記録**。[メニュー](../../src/shared/MenuDefs.cpp#L54-L62)、[コマンド生成元](../../cmd/gen-commands.ts#L278)、[一覧](manual/Commands.md#L263)、[過去の調査](data/phase10a/inventory.csv#L111) の `SumatraPDF File Picker` と [設定](../../src/SettingsPage.cpp#L554) の `Built-in file picker` が混在。 | 表示名を設定に合わせる。既存のコマンド ID、ショートカット、設定値 `sumatrapdf` を保つ。                                                                        |
| B2 · P2 | **実装**。SumatraPDF Web で 50 MiB を超えると [アップロード](../../src/SumatraPDFWebDialog.cpp#L829)・[ダウンロード](../../src/SumatraPDFWebDialog.cpp#L897) を行わない主体が SumatraPDF と表示される。                                                                                                            | サービス名を残し、操作を止めたアプリと上限を明確にする。                                                                                                       |
| G1 · P2 | **実装・配布物**。[マニュアル](manual/PDFium-and-MuPDF.md#L9) と ZIP は PDFium が開けなければ MuPDF に切り替わると読める。[パスワード入力のキャンセル](../../src/solokpdf/EnginePdfium.cpp#L2348-L2369) などは再試行せず終了する。                                                                                 | 起動不能、代替表示、利用者による中止の 3 通りを分ける。                                                                                                        |
| A2 · P3 | **実装**。[画像からの PDF 作成](../../src/ImageEditHostSumatra.cpp#L59) と [複数画像の変換](../../src/shared/PdfToolsCommon.cpp#L338) で作成アプリや Producer に SumatraPDF を使う。                                                                                                                               | 新規 PDF の文書情報を両経路で確認。既存文書の作成元は維持する。                                                                                                |
| C2 · P3 | **実装**。[診断情報](../../src/SumatraPDF.cpp#L17311) はコミット ID があると上流リポジトリの URL を組み立てる。                                                                                                                                                                                                    | SolokPDF のコミットへ到達できることを確認。                                                                                                                    |
| E3 · P3 | **実装**。[一時アンインストーラー](../../src/shared/InstallerUtil_win.cpp#L558-L570) と [ログ](../../src/shared/InstallerUtil_win.cpp#L361) に上流と同じ名前が残る。衝突は未確認。                                                                                                                                 | 両製品の導入・削除を別々に行い、一時ファイルの使用先とログの帰属を確認。                                                                                       |

### A1・F1・B2 の追試（2026-12-29）

- **A1**。Debug 版でプリンター一覧とフォント一覧を開き、タイトルがそれぞれ `SolokPDF - Printers`、`SolokPDF - Fonts` になることを確認した。
- **F1**。パレットと[コマンド一覧](manual/Commands.md)で `built-in file picker` と `Windows file picker` を使い分けた。パレットの 3 項目は既存のコマンド ID に一致した。SolokPDF の File メニューは従来どおり `Open...` を表示し、`FilePicker = sumatrapdf` で内蔵の選択画面が開いた。
- **B2**。合成 PDF とローカルサーバーで、50 MiB を 1 バイト超えるとアップロード・ダウンロードの要求を出さず、SolokPDF の上限を示すことを確認した。一覧で上限を超えた行は `(over limit)` で区別できる。一覧のサイズが 50 MiB でも実際の応答が上限を超えれば停止した。続く 50 MiB ちょうどのダウンロードでは全バイトを保存し、前のエラーが消えた。

### A2・C2 の追試（2026-12-29）

- **A2**。同じ Debug プロセスで PNG、[5 ページの CBZ](../../tests/issue-1201.cbz)、PNG の順に PDF を作成した。修正前は最後の PNG に直前の変換の `Producer` が残り、PDFium では文書情報が空欄だった。修正後は SolokPDF と `pdfinfo` の両方で、前後の PNG は `Creator` が `SolokPDF`、CBZ は `Producer` が `SolokPDF 3.7` で、元のタイトルも残った。[既存 PDF](../../tests/issue-6101.pdf) の作成元とファイル内容は変わらなかった。
- **C2**。テスト用に [65513aeb17](https://github.com/elle-et-noire/solokpdf/commit/65513aeb175679fcb857ff920d48d278a700539b) の ID を指定した Debug 版で、ローカルダンプの `Git` 行が GitHub の返すコミット URL と一致した。ID を指定しない通常の Debug 版ではこの行がないことを確認した。

### 維持するもの

- [メインアイコン](../../src/SumatraPDF.rc#L79-L81) と [GitHub への表示名](../../src/shared/Commands.cpp#L544)・[遷移先](../../src/SumatraPDF.cpp#L12564) は SolokPDF 用。翻訳協力と更新コマンドは非表示を確認。[英語 UI の方針](adr/017-use-english-ui.md) を維持する。
- [登録名](../../src/shared/RegistryInstaller.cpp#L148-L174) と設定名は製品別。疑似 SumatraPDF ウィンドウとの共存テストは通過した。Windows の既定アプリ変更や Explorer 拡張の登録・解除は未実施。
- `libsumatrapdf.dll`、`sumatrapdf-tool.exe`、`sumatrapdfrestrict.ini` は読み込みや互換性に使う。上流の著作権表示、サービス固有名、依存 DLL の製品情報も一括置換の対象から外す。

## I 配布物の照合

[CI 52334500160](https://github.com/elle-et-noire/solokpdf/actions/runs/52334500160) の `SolokPDF-experimental-x64.zip` は 20,650,734 バイト、SHA-256 は `D947AA791DD6109BAB8FA1C3A7F33A1BC7CA15105B573739F24B1E94CD238C7D`。

- 直下 8 ファイルは EXE 2 個、DLL 2 個、README.txt、AUTHORS、COPYING、COPYING.BSD。主 EXE の製品名は SolokPDF 3.7。README のソースと文書リンクは対象コミットを指す。
- `licenses/` の 57 ファイルは空でなく、PDFium 関連 20 件と上流関連 37 件。MuPDF の COPYING を含む。同梱の `solok-pin.json` は [固定値](../../cmd/solok-pdfium-pin.json) とタグ、版、取得アーカイブのハッシュが一致。PDFium DLL の製品版は 158.0.8111.0。ライセンスの法的評価は範囲外。
- CI の機能テスト 149/149 と、展開した ZIP で `sample.pdf` を PDFium で開いた記録を確認。ローカルでは Release のビルド・実行を行っていない。

## 検証記録と次の手順

[非表示デスクトップ](testing.md) の Debug 版で以下の既存テストがすべて通過した。AI は模擬 CLI とローカルサーバーを使用。全画面・全ショートカットの再走査、実サービスへの送信、実環境の更新失敗・クラッシュの誘発は行っていない。

| 対象                      | 実行した tests/ 配下のスクリプト                       |
| ------------------------- | ------------------------------------------------------ |
| 共存・更新                | `ad-hoc-solok-coexist.ts`、`ad-hoc-no-update-check.ts` |
| 代替表示・フォント        | `ad-hoc-pdfium.ts --fallback-only`、`font-download.ts` |
| AI のページ指定・アクセス | `ai-chat-page-text.ts`、`ai-chat-codex-access.ts`      |

1. **通常の ZIP**。B1 と G1 を合わせて修正し、DLL あり・なしとパスワード中止の表示を照合する。次に D1・D2 を直し、初回起動で書かれる文書と配布 README を確認する。
2. **復旧と共存**。E1 を隔離環境で再現・修正する。E2 と E3 を同環境で確認し、導入・削除後の DLL、登録先、旧版の起動可否を記録する。それまでは ZIP を推奨する。
3. **外部通信**。C1 と H1 を優先し、通信許可の有無、キャッシュの有無、Path のオン・オフ別に、説明と実際の取得・受け渡しが一致するか照合する。
4. **残る表示と再発防止**。A1・F1・B2、次いで A2・C2 を扱う。上流取り込み時には変更された表示文字列、生成元、リンクを点検する。配布前には ZIP の正常起動と、主要 DLL を 1 つずつ欠いた場合の復旧案内を確認する。自動化する場合は文言の完全一致を避け、復元対象や使用エンジンなどの挙動を判定する。
