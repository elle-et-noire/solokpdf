---
id: "042"
status: Accepted
date: "2026-12-07"
---

# ADR-042 狭い窓では AI Chat を本文の下に置く

## 背景

SolokPDF Win32 の閲覧画面は、左にサイドバー、中央に本文、右に AI Chat のパネルを横に並べる。窓が狭いときは本文に 480 DIP を残し、サイドバーと AI Chat が残りを幅の比で分け合う。どちらも 150 DIP を下回るときは、後から開いたパネルを残し、もう一方を隠していた（[ADR-024 の決定](024-align-reader-controls.md#決定)の目次幅の調整に、AI Chat を加えた実装）。このため狭い窓では、Outline を見ながら AI Chat を使えなかった。

所有者は 2026-12-07 に、Zotero が狭い窓で右のペインを本文の下に開くのにそろえるよう指示した。この Zotero の挙動は所有者の説明によるもので、Zotero の文書では確かめていない。

制約として、本文は 480 DIP 未満にしない。窓の幅が境目で揺れても配置が行き来してはならない。配置を移しても、入力中の文、フォーカス、会話の表示位置を失ってはならない。

## 決定

AI Chat は、本文の 480 DIP と、AI Chat と表示中のサイドバーのそれぞれ 150 DIP が横に並ぶ間は本文の右に置く。並ばない窓では本文の下に、本文と同じ幅で置き、サイドバーは左に残す。窓を広げれば自動で右に戻す。

- 右に戻すのは、窓の幅が下に移った境目より 48 DIP 広くなってからとする。境目の幅で配置が行き来しないためである。
- 本文と下の AI Chat の間に横の分割線を置き、ドラッグで高さを変える。高さは設定 `AIChatPanelDy` に保存し、右に置くときの幅 `AIChatSidebarDx` とは別に保つ。AI Chat と本文は、それぞれ少なくとも 160 DIP の高さを残し、AI Chat にはその操作部品が収まる高さも残す。分割線は線を描かず、縦の分割線と同じくリサイズのカーソルとホバーの色で示す（[ADR-028 の決定](028-draw-chrome-as-canvas.md#決定)）。
- AI Chat は右でも下でも、操作部品と窓や本文との間に、すべての辺で同じ余白を置く。
- 回答領域を 80 DIP 取れるなら通常の配置を使う。高さが足りない場合は、質問欄を縮め、補助設定と PDF 添付一覧を開くための操作をまとめる。本文とチャットに 160 DIP ずつ取れない場合は、本文の一部を残してチャットの入力と回答に高さを回せる。
- 配置を移すときは同じパネルを動かし、入力中の文、フォーカス、会話を保つ。会話を末尾まで読んでいれば、移した後も末尾を表示する。
- サイドバーと AI Chat は幅を取り合わないため、後から開いたパネルを残してもう一方を隠す規則は廃止する。

[ADR-024 の決定](024-align-reader-controls.md#決定)のうち、狭い窓で本文の幅を確保する規則は目次（サイドバー）に引き続き適用する。AI Chat の置き場所はこの ADR で決める。

## 影響

- 狭い窓でも Outline と AI Chat を同時に表示できる。
- 下に置いた AI Chat は本文の高さを使うため、本文に見えるページの範囲は狭くなる。
- 右と下の大きさを別々に覚えるため、窓の幅を戻すと利用者が選んだ幅に戻る。
- 窓の大きさを変える処理では、配置の判定と各パネルの大きさを一つの配置計算で決め、境目付近での行き来を起こさない。

## 検討した案

- 従来の、後から開いたパネルを残す案。狭い窓では Outline と AI Chat の一方しか見られない。
- 狭い窓では AI Chat を本文に重ねる案。本文の一部を隠し、引用元のページを見ながら質問できない。
- 下に置く境目に余裕を設けない案。境目の幅でドラッグすると配置が交互に替わり、ちらつく。

## 関連 ADR

- 狭い窓で目次の幅を調整する規則。この ADR が AI Chat の部分を置き換えた。 [ADR-024 の決定](024-align-reader-controls.md#決定)
- 閲覧画面を Zotero と Obsidian にそろえる方針。 [ADR-029 の決定](029-follow-zotero-and-obsidian.md#決定)
- AI Chat のパネルの見出し。 [ADR-039 の決定](039-chat-panel-without-header.md#決定)
- 分割線を線で描かない方針。 [ADR-028 の決定](028-draw-chrome-as-canvas.md#決定)

## 参照

2026-12-07 に Win32 Debug 版を非表示デスクトップで Light、100%、Outline と AI Chat を開いた状態で幅 1300 と 760 px を撮影し、狭い幅で AI Chat が本文の下に、本文と同じ幅で置かれ、Outline が左に残ることを確かめた。次のテストが成功することを確かめた。 [side-panels-narrow.ts](../../../tests/side-panels-narrow.ts) · [ai-chat-narrow-wrap.ts](../../../tests/ai-chat-narrow-wrap.ts)

同日の撮影で、下の AI Chat の部品が窓の右端に接し、最小の高さでは下の行が窓の下端で切れていたため、余白と最小の高さを加えた。[side-panels-narrow.ts](../../../tests/side-panels-narrow.ts) が余白、分割線のホバー、縮めても会話の末尾を保つことを確かめる。

- 配置の判定と大きさ。`ChatGoesBelow`、`ChatBelowDy`、`ChatBelowMinDy`、`RelayoutFrame`、`OnAIChatBelowSplitterMove`。 [SumatraPDF.cpp](../../../src/SumatraPDF.cpp)
- 余白 `StyleChatControls`、操作部品の高さ `AIChatMinDy`、省スペース表示 `FitChatControls`。 [AIChatPanel.cpp](../../../src/AIChatPanel.cpp)
- 高さの保存 `AIChatUpdatePanelDy`、会話の末尾を保つ処理。 [AIChatCommon.cpp](../../../src/shared/AIChatCommon.cpp)
- 設定 `AIChatPanelDy`。 [gen-settings.ts](../../../cmd/gen-settings.ts)
- 現行仕様。 [features.md](../features.md)
