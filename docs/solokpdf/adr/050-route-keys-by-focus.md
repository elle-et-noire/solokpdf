---
id: "050"
status: Accepted
date: "2026-12-15"
---

# ADR-050 キーはフォーカス中の領域から処理する

## 背景

同じキーが、本文ではページ送り、検索欄では候補の選択、AI Chat では文章編集に使われる。Win32 の入力欄、所有ポップアップ、WebView2、仮想部品で処理経路が異なる。開いたウィンドウが元の入力先を失わせると、注釈や検索を中断したあとにキーボードで作業を続けにくい。

## 決定

キーはフォーカス中の部品とその一時状態に先に渡す。部品が扱わなかったキーを、所属の領域とフレームの順で扱う。ポップアップは開いた領域を覚え、閉じる時点で自分がフォーカスを持ち、元の領域を操作できる場合に戻す。領域間の移動には明示的な巡回を使う。Esc の順序と巡回順は閲覧画面の操作仕様に置く。

仮想のボタンは、マウスでクリックしたときも操作のフォーカスを受け取る。キーボードで移動したときは共通の処理でフォーカス枠を表示する。

## 影響

IME、候補、Vim とフレームが一回のキーを重ねて処理しない。フォーカスの記録には対象の寿命と表示状態の確認が要る。隠れたペインや終了中の窓は候補から外す。UI Automation にはフォーカスと現在の選択を個別に示す。

## 関連 ADR

- [ADR-021「決定」](021-separate-chat-vim-editing.md#決定) の AI Chat の入力状態を使う。
- [ADR-031「決定」](031-annotate-without-mode.md#決定) の配置の取り消しと [ADR-043「決定」](043-name-every-control-for-screen-readers.md#決定) の部品の役割・名前を使う。

## 参照

- 2026-12-16 に現行実装と照合して採用を確認。 [ペイン巡回と Find を閉じた後のフォーカス復帰](https://github.com/elle-et-noire/solokpdf/commit/69d1664835ac17b675256354e4b24a1dfacd3b66) · [IME と UI Automation の実装・検証](https://github.com/elle-et-noire/solokpdf/commit/548fc0435657724faaf5b592915dc59dd26299dc)
- 2026-12-15 確認。`AdvanceFocus`、`OnFrameKeyEsc`、`HwndMoveFocus`、Find の `OnKeyDown` に既存の経路がある。 [SumatraPDF.cpp](../../../src/SumatraPDF.cpp) · [Win.cpp](../../../src/base/Win.cpp) · [FindBar.cpp](../../../src/FindBar.cpp) · [FindWindow.cpp](../../../src/FindWindow.cpp)
- 2026-12-17 に `WindowBase::RememberOwnerFocus` と `RunModalWindow` にツールダイアログのフォーカス復帰を適用した。 [WindowBase.cpp](../../../src/gui/win/WindowBase.cpp)
- 2026-12-17 に所有者の依頼で、仮想コントロールのフォーカス枠を入力方法に応じて表示するようにした。 [VirtCtrl.cpp](../../../src/gui/VirtCtrl.cpp)
- 2026-12-23 に AI Chat の回答欄も共通のキー割り当てから `SafeAcceleratorCmd` で解決し、回答欄が使うコピー・文字選択のキーを除いてフレームに渡すようにした。 [AIChatPanel.cpp](../../../src/AIChatPanel.cpp)
- [閲覧画面の操作仕様「キーボードと通知」](../reader-ux.md#キーボードと通知)
