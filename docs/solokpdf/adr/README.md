# SolokPDF の ADR

ADR（Architecture Decision Record）は、将来の変更でも参照する設計判断と、その理由を残す文書です。
SolokPDF Win32 版のエンジンの役割分担、文書の所有権、互換性の保証などを対象にします。

## 一覧

| ADR                                                                                                            | 状態       |
| -------------------------------------------------------------------------------------------------------------- | ---------- |
| [ADR-001 PDFium を標準の PDF 描画エンジンにする](001-pdfium-default-renderer.md)                               | Accepted   |
| [ADR-002 未保存の PDF 編集を破棄から守る](002-protect-unsaved-pdf-edits.md)                                    | Accepted   |
| [ADR-003 全体保存では完成した PDF だけを公開する](003-publish-complete-pdf-saves.md)                           | Accepted   |
| [ADR-004 墨消し適用後の内容を出力に反映する](004-preserve-applied-redactions.md)                               | Accepted   |
| [ADR-005 PDFium で開いた PDF の入力実体を保持する](005-retain-open-pdf-source.md)                              | Accepted   |
| [ADR-006 PDF ツールは既定で入力の暗号化を維持する](006-preserve-pdf-tool-encryption.md)                        | Accepted   |
| [ADR-007 SolokPDF のアプリ識別子を分離する](007-separate-solokpdf-identity.md)                                 | Accepted   |
| [ADR-008 PDF の読み取りで許す待機を用途で決める](008-scope-pdf-read-waits.md)                                  | Accepted   |
| [ADR-009 PDF 署名の準備を一つの編集として扱う](009-preserve-prepared-signatures.md)                            | Accepted   |
| [ADR-010 暗号化 PDF のページを含む結合結果は暗号化する](010-prevent-unencrypted-pdf-merges.md)                 | Accepted   |
| [ADR-011 Explorer 拡張の登録を製品ごとに管理する](011-own-explorer-handler-registrations.md)                   | Accepted   |
| [ADR-012 プリンターの詳細設定を Windows に任せる](012-use-system-print-dialog.md)                              | Accepted   |
| [ADR-013 操作の対象を配置で示す](013-group-controls-by-task.md)                                                | Accepted   |
| [ADR-014 設定とヘルプは SolokPDF の機能を示す](014-show-solokpdf-capabilities.md)                              | Accepted   |
| [ADR-015 アプリの設定は Settings に集約する](015-centralize-app-settings.md)                                   | Superseded |
| [ADR-016 ファイル履歴は Home から探して開く](016-browse-file-history-on-home.md)                               | Accepted   |
| [ADR-017 SolokPDF の UI は英語で提供する](017-use-english-ui.md)                                               | Accepted   |
| [ADR-018 文書 AI Chat のやりとりを SolokPDF が管理する](018-own-document-chat-interaction.md)                  | Accepted   |
| [ADR-019 設定ダイアログの部品を共有する](019-share-settings-dialog-controls.md)                                | Accepted   |
| [ADR-020 文書 AI Chat の診断ログを絞る](020-limit-document-chat-diagnostics.md)                                | Accepted   |
| [ADR-021 チャットの Vim 編集を個別に設定する](021-separate-chat-vim-editing.md)                                | Accepted   |
| [ADR-022 文書 AI Chat の権限表示を起動時の判定にそろえる](022-resolve-chat-permissions.md)                     | Accepted   |
| [ADR-023 AI Chat の会話を PDF タブから独立させる](023-decouple-chat-from-pdf-tabs.md)                          | Accepted   |
| [ADR-024 閲覧画面の部品の表示基準を揃える](024-align-reader-controls.md)                                       | Accepted   |
| [ADR-025 操作面を本文と別の色で示す](025-separate-chrome-surface.md)                                           | Superseded |
| [ADR-026 選択と使用中の状態を強調色で示す](026-mark-states-with-accent.md)                                     | Accepted   |
| [ADR-027 画面の状態が変わっても操作の領域を増やさない](027-swap-chrome-content.md)                             | Superseded |
| [ADR-028 操作面を本文と同じ色で描く](028-draw-chrome-as-canvas.md)                                             | Superseded |
| [ADR-029 閲覧画面を Zotero と Obsidian の見た目にそろえる](029-follow-zotero-and-obsidian.md)                  | Accepted   |
| [ADR-030 注釈ツールを常に示し、操作の領域を増やさない](030-show-annotation-tools.md)                           | Superseded |
| [ADR-031 注釈の追加と編集にモードを設けない](031-annotate-without-mode.md)                                     | Accepted   |
| [ADR-032 サイドバーの目次検索は求めたときだけ表示する](032-show-outline-search-on-request.md)                  | Accepted   |
| [ADR-033 設定画面を分類と行で示し、変更をその場で適用する](033-apply-settings-at-once.md)                      | Accepted   |
| [ADR-034 Claude Code を pdftoppm のない PATH で起動する](034-hide-pdftoppm-from-claude.md)                     | Accepted   |
| [ADR-035 文書の目次を Outline と呼ぶ](035-name-toc-outline.md)                                                 | Accepted   |
| [ADR-036 AI Chat の資料を 1 PDF 1 行で示し、送信を入力欄に置く](036-chat-pdf-rows.md)                          | Accepted   |
| [ADR-037 キー割り当ては設定画面の Hotkeys で編集し、その場で適用する](037-edit-hotkeys-in-settings.md)         | Accepted   |
| [ADR-038 注釈の一覧をサイドバーの Annotations ビューに置く](038-list-annotations-in-sidebar.md)                | Accepted   |
| [ADR-039 AI Chat のパネルに見出しの行を置かない](039-chat-panel-without-header.md)                             | Accepted   |
| [ADR-040 Codex がサンドボックスの外で動く前に会話の中で尋ねる](040-ask-in-chat-before-codex-leaves-sandbox.md) | Accepted   |
| [ADR-041 上流の ng を SolokPDF から取り除く](041-remove-ng.md)                                                 | Accepted   |
| [ADR-042 狭い窓では AI Chat を本文の下に置く](042-chat-below-in-narrow-window.md)                              | Accepted   |
| [ADR-043 操作できる部品はすべてスクリーンリーダーに名前で示す](043-name-every-control-for-screen-readers.md)   | Accepted   |
| [ADR-044 インストーラーとアンインストーラーをアプリのテーマで描く](044-theme-installer-like-app.md)            | Accepted   |
| [ADR-045 SolokPDF のマニュアルをこのリポジトリに置き、アプリに埋め込む](045-embed-solokpdf-manual.md)          | Accepted   |
| [ADR-046 Chat の Path 添付には検証済みコピーを渡す](046-prepare-verified-chat-pdf-copies.md)                   | Accepted   |
| [ADR-047 印刷開始時の確定済み PDF 編集を出力する](047-print-committed-pdf-edits.md)                            | Accepted   |
| [ADR-048 シンボル初期化は診断で必要になるまで遅らせる](048-defer-crash-symbols.md)                             | Accepted   |
| [ADR-049 閲覧画面の部品は役割ごとの描画基準を共有する](049-share-reader-control-roles.md)                      | Accepted   |
| [ADR-050 キーはフォーカス中の領域から処理する](050-route-keys-by-focus.md)                                     | Accepted   |
| [ADR-051 テーマの色とアプリの表示設定を別々に適用する](051-separate-theme-and-layout-preferences.md)           | Accepted   |
| [ADR-052 AI Chat の選択と引用を PDF の版に結び付ける](052-bind-chat-excerpts-to-pdf-versions.md)               | Accepted   |
| [ADR-053 ドックした Properties は現在の文書に追従する](053-follow-active-document-in-properties-dock.md)       | Accepted   |
| [ADR-054 本文検索は同じ Find をサイドバーと浮動表示で使う](054-move-find-between-sidebar-and-window.md)        | Accepted   |
| [ADR-055 ツールバーの編集結果は並べた項目を保存する](055-save-explicit-toolbar-layout.md)                      | Accepted   |
| [ADR-056 コマンドの利用条件を各表示面で共有する](056-share-command-availability.md)                            | Accepted   |
| [ADR-057 注釈の索引は文書ごとに背景で更新する](057-scan-annotations-in-background.md)                          | Accepted   |
| [ADR-058 サイドバーの空の一覧に状態を表示する](058-show-sidebar-list-status.md)                                | Accepted   |
| [ADR-059 読書資料をノートアプリへ渡す](059-export-reading-material.md)                                         | Accepted   |
| [ADR-060 AI Chat の本文は会話を開くときに読む](060-load-chat-history-on-demand.md)                             | Accepted   |
| [ADR-061 UI の字間を調整できるようにする](061-adjust-ui-letter-spacing.md)                                     | Accepted   |
| [ADR-062 閲覧操作を固定順で畳む](062-stable-reader-toolbar.md)                                                 | Accepted   |
| [ADR-063 本文の右クリック位置でメニューを選ぶ](063-canvas-menu-targets.md)                                     | Accepted   |
| [ADR-064 サイドパネルだけに薄い色差を付ける](064-tint-side-panels.md)                                          | Superseded |
| [ADR-065 閲覧領域と操作領域を地色で分ける](065-reader-surfaces.md)                                             | Superseded |
| [ADR-066 本文とサイドパネルの地色を揃える](066-match-panel-backgrounds.md)                                     | Superseded |
| [ADR-067 注釈と範囲選択の操作を集約する](067-selection-actions.md)                                             | Accepted   |
| [ADR-068 閲覧画面の地色を統一する](068-unify-reader-backgrounds.md)                                            | Accepted   |
| [ADR-069 既定画面では閲覧操作を優先する](069-prioritize-reading.md)                                            | Proposed   |
| [ADR-070 PDFium 文書を閉じ終わるまで入力を保持する](070-defer-pdfium-close.md)                                 | Proposed   |
| [ADR-071 件数集計の停止中は最新の本文検索を保留する](071-queue-find-during-count.md)                           | Proposed   |
| [ADR-072 本文検索欄は一致箇所とサイドバーの操作を避ける](072-keep-find-match-visible.md)                       | Proposed   |
| [ADR-073 インストーラーが管理するファイルを限定する](073-installer-files.md)                                   | Proposed   |
| [ADR-074 配布版のクラッシュ報告を端末内に留める](074-keep-crash-reports-local.md)                              | Proposed   |
| [ADR-075 狭い閲覧画面でも注釈の保存を優先する](075-prioritize-annotation-save.md)                              | Proposed   |
| [ADR-076 Hotkeys の保存時に同じキーへ復元できることを確かめる](076-preserve-shortcut-identity.md)              | Proposed   |

既存判断の根拠、見送り理由、検証結果と残件は[設計判断の棚卸し](inventory.md)を参照してください。

## 作成とレビュー

1. [テンプレート](template.md)をコピーし、`NNN-short-title.md` として保存します。番号は既存の最大番号の次を使います。`date` は初回の記録日です。
2. 新規の判断は `Proposed` でレビューに出し、一覧にも追加します。既存の判断を遡って記録する場合は、採用記録と現行実装を照合できたものを `Accepted` とし、確認日と根拠を添えます。確認が必要な判断は `Proposed` にします。
3. 採用が確認できたら `Accepted` にします。後継の ADR があれば旧記録を `Superseded` にして相互にリンクします。後継を設けず撤回した場合は `Deprecated` と理由を記録します。旧記録は一覧に残します。

採用理由を推定する場合は、確認できた事実と推定を本文で区別します。

### 設計変更 PR のレビュー

- 書き手は、責務・所有権・障害時の保証・互換性など長期に保つ判断が変わる場合、PR 本文に該当 ADR と、変更する保証・適用範囲を書く。判断の新設や置換は実装と同じ PR に含め、一覧と現行設計の参照も更新する。実装の変更が既存の判断の範囲に収まる場合は、該当 ADR を示す。
- レビュアーは、変更後のコードと検証が ADR の保証を満たすか、採用根拠と本文・一覧・現行設計の参照がそろっているかを確認する。置換では新旧 ADR の状態と相互リンクを確認する。指摘には下記の規約 ID と該当箇所を添える。

## 執筆・レビュー規約

`MUST` は必須、`SHOULD` は原則です。`SHOULD` の例外はレビューで理由を説明します。

| ID  | 強度   | 規約                                                                                                                                     |
| --- | ------ | ---------------------------------------------------------------------------------------------------------------------------------------- |
| A-1 | MUST   | コード・仕様・PR・Issue などの根拠は「参照」に、関連 ADR と置換関係は「関連 ADR」に集める。                                              |
| B-1 | MUST   | 見出しやシンボル名で参照箇所を特定する。他の ADR の決定は ADR 番号と該当の見出しを示す。                                                 |
| C-1 | MUST   | 判断を支える事実をコード、仕様、測定結果などの一次資料と照合し、参照先と確認日を示す。                                                   |
| C-2 | MUST   | 他の文書を開く前に判断を理解できるよう、このプロジェクトの課題、判断が必要な理由、制約を「背景」に書く。                                 |
| D-1 | MUST   | ADR には設計判断を一件記録する。計画・進捗は Issue に、測定と検証結果は該当コミット、PR、テスト実行への参照で示す。                      |
| D-2 | SHOULD | 採用する方針、採用理由、適用範囲を書く。委ねる判断があれば、担当する仕様書や設計文書を示す。例外を認める場合は適用条件と終了条件を書く。 |
| D-3 | SHOULD | 実装方式を変えても判断が成立するなら、関数構成や設定値などの詳細はコード、仕様または PR に置く。                                         |
| D-4 | MUST   | 利点、負担、保つべき制約を「影響」に書く。比較した案があれば、見送った理由を添える。                                                     |
| E-1 | MUST   | 本文と一覧の状態をそろえ、置換時は両方の ADR と一覧を同じ変更で更新する。                                                                |
| F-1 | SHOULD | タイトルは採用する方針が伝わる短い文にする。本文は一つの用語を同じ意味で使う。                                                           |
| G-1 | MUST   | `Accepted` にする前に採用判断と根拠を確認し、判断に必要な未確定事項を解消する。                                                          |

D-3 の確認には「実装を差し替えても互換性や責務の境界を守れるなら、何が判断として残るか」と問います。
たとえば「保存済みの設定は更新後も読み込めるようにする」は ADR に残せます。移行処理を呼ぶ関数や作業の進捗は、それぞれコードと Issue に置きます。

運用中に同じ指摘が繰り返されたら、ここに規約や作例を追加します。現在の責務と API 契約は [architecture.md](../architecture.md) に記載します。

方針の出典は [TOKIUM の ADR 執筆ガイドライン紹介](https://zenn.dev/tokium_dev/articles/adr-authoring-guideline) です。
