---
id: "002"
status: Accepted
date: "2026-11-29"
---

# ADR-002 未保存の PDF 編集を破棄から守る

## 背景

フォームや注釈の入力欄には、PDF の変更状態にまだ反映されていない値がある。自動再読み込みや終了が先に進むと、その値や Undo 履歴を失う。元ファイルが消えた場合も、編集中の文書を新しい PDF に保存できることがある。

## 決定

Win32 の保存・手動再読み込み・閉じる操作は、対象タブの入力を確定してから未保存状態を判定する。対象のタブや文書が再入で変わった場合は、元の操作を続けない。文書の入れ替えや終了に保存確認が必要な場合は、保存成功または利用者による明示的な破棄を待つ。

外部変更による自動再読み込みは、入力中または未保存の対象タブを保持し、更新を保留する。利用者による手動操作を入力確定の契機とする。

## 影響

- 保存の取消・失敗後は編集を保持して再試行できる。元パスが使えない場合も確認を省かず、元入力を読める場合は新規 PDF への保存を選べる。
- 外部版の表示が遅れる。入力確定や保存確認が処理を再入させるため、続行前に対象を照合する責務がある。

## 関連 ADR

- [ADR-003 の決定](003-publish-complete-pdf-saves.md#決定) — 全体保存の失敗時に既存ファイルを保護する。
- [ADR-005 の決定](005-retain-open-pdf-source.md#決定) — 元パス変更後も PDFium が開いた実体を保持する。

## 参照

2026-11-29 照合。採用済みの判断を遡って記録した。

- `CommitTabInput`、`ReloadDocument`、`MaybeSaveAnnotations` と呼び出し側。 [SumatraPDF.cpp](../../../src/SumatraPDF.cpp)
- 入力確定の漏れと修正結果。 [独立レビューと SOL1 修正検証](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/archive/full-review-sol-results.md#sol1sol3-%E4%BF%AE%E6%AD%A3%E6%A4%9C%E8%A8%BC2026-11-11)
- 外部更新時の保留、元パス消失時の選択、入力の再検証。 [E26](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#e26-automatic-reload-2026-11-10) · [E27](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#e27-missing-source-2026-11-10) · [R16](https://github.com/elle-et-noire/solokpdf/blob/9410699ed8a24b24917bcc289a315586fcb7f290/docs/solokpdf/history.md#r11-r12-r16-r17-print-reads-and-input)
- 状態遷移と再現手順。 [現行設計](../architecture.md#状態遷移) · [保存・終了のテスト手順](../testing.md#pending-input-and-failed-saves-sol1sol3-e39)
