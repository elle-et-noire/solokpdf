---
id: "036"
status: Accepted
date: "2026-12-06"
---

# ADR-036 AI Chat の資料を 1 PDF 1 行で示し、送信を入力欄に置く

## 背景

ADR-018 は、AI Chat の入力欄の上に本文・画像の選択、ページ範囲、今回送る資料の概要を並べ、入力欄の下に送信・停止を置くと決めた。ADR-023 で資料を PDF ごとに選べるようにした後も、画面は資料のドロップダウンで一つを選び、そのチェックボックスとページ範囲を編集する形だった。複数の PDF を添付すると、ほかの PDF の選択はドロップダウンを切り替えるまで見えず、どの PDF に何を送るかを一目で確かめられなかった。

所有者は 2026-12-06 に、添付した PDF ごとに一行を置き、送信・停止を入力欄の中に置くと決めた。チャット欄は狭い幅でも使え、PDF を添付していないときに高さを使わないことを保つ。項目ごとの選択と CLI プロバイダーでパスだけを送る既定（ADR-023）は変えない。

## 決定

入力欄の上に、添付した PDF ごとに一行を置く。行にはファイル名、ページ範囲、パス・ページ番号・本文・画像の切り替え、取り除く × を並べる。

- 追加時は行を開く。設定を終えた PDF は個別に畳める。畳んでもファイル名と × を残し、切り替えの代わりに送る項目と対象ページを示す。PDF 全体のコピーとページ指定を区別し、選択が空なら送らないことを示す。送信時に範囲が不正ならその行を開き、範囲欄に戻す。
- 切り替えはアイコンで示し、オフは控えめな色、オンは強調色の塗りで示す（ADR-026）。ツールチップに名前と状態（`Text: on` など）を出す。プロバイダーが扱えない項目は表示しない。有効にできる条件は従来どおり。
- ページ範囲の欄は、ページ番号・本文・画像のいずれかがオンの間だけ表示する。空のときは追加時のページを使う。従来の概要の行は置かず、閉じた PDF や版が変わった PDF はファイル名のツールチップで示す。
- PDF の追加は入力欄の下の `+` だけで行い、従来と同じメニューから選ぶ。PDF がなければ行を置かない。行は資料ごとに一行とし、幅が足りないときは行の中で折り返す。
- 送信・停止は入力欄の右下に置くアイコンのボタンとし、本文はボタンの手前で折り返す。枠とフォーカスの表示はボタンを含む入力欄を囲む。ツールチップ、有効にできる条件、送信と停止が同じ位置を使うことは ADR-018 から引き継ぐ。
- キーボードでは Tab で各切り替えと × に移り、Space で切り替える。
- 行は四つまで示し、それより多いとホイールでスクロールする。Tab で移った行は見える位置に動かす。
- 行の名前、切り替え、×、`+`、送信・停止は UI オートメーションの要素にし、名前と状態を示す。

## 影響

- 添付したすべての PDF と送る項目を、切り替えずに確かめられる。
- 送信・停止の行がなくなり、入力欄の下にはモデルなどの実行設定と `+` が並ぶ。
- PDF が多くても会話欄は行四つ分より狭くならない。
- 行の部品は仮想の部品のまま、ADR-033 と同じ仕組みで UI オートメーションに示す。
- Custom AI の `IncludeCurrentPage` は追加時の既定として使い、画面の切り替えでは書き換えない。選ばれた一つの資料がなくなったためである。

## 検討した案

- ドロップダウンを残し、選んだ PDF の切り替えだけをアイコンにする案。ほかの PDF の選択が見えない問題が残る。
- 項目を文字のチェックボックスで並べる案。一行に収まらず、狭いチャット欄で折り返しが増える。
- 送信・停止を入力欄の横に置く案。入力欄の幅が常に減る。

## 関連 ADR

- この記録が置き換えた、入力欄の上下の配置。 [ADR-018 のパネルの配置](018-own-document-chat-interaction.md#パネルの配置)
- 資料ごとの選択と CLI プロバイダーの既定。 [ADR-023 の決定](023-decouple-chat-from-pdf-tabs.md#決定)
- オンの状態を強調色で示す方針。 [ADR-026 の決定](026-mark-states-with-accent.md#決定)
- 仮想の部品と UI オートメーション。 [ADR-033 の影響](033-apply-settings-at-once.md#影響)

## 参照

2026-12-06 に `d5d493d99` で実装し、Win32 Debug 版を非表示デスクトップで Light と Dark、100% で、二つの PDF を添付した待機中と応答中を撮影した。次のテストが成功することを確かめた。 [ad-hoc-aichat-rows.ts](../../../tests/ad-hoc-aichat-rows.ts) · [ai-chat-conversations.ts](../../../tests/ai-chat-conversations.ts) · [codex-provider.ts](../../../tests/codex-provider.ts) · [custom-ai-ui.ts](../../../tests/custom-ai-ui.ts) · [ai-chat-narrow-wrap.ts](../../../tests/ai-chat-narrow-wrap.ts) · [tooltip-click-through.ts](../../../tests/tooltip-click-through.ts)

- 行の作成と更新、項目の表示と有効の条件。`NewChatSourceRow`、`UpdateChatSourceRow`。 [AIChatPanel.cpp](../../../src/AIChatPanel.cpp)
- 2026-12-26 に行の開閉を追加した。複数の資料を見比べるとき、編集しない行のボタンを減らし、送る内容は見えるようにする。開閉状態は添付ごとにメモリにだけ保持する。`ToggleChatSourceRow`、`ChatSourceScope`。 [AIChatPanel.cpp](../../../src/AIChatPanel.cpp) · [ADR-046](046-prepare-verified-chat-pdf-copies.md)
- 入力欄の中の送信・停止。`PlaceSendInInput`、`CutSendHole`、`Edit::textReserveDx`。 [AIChatPanel.cpp](../../../src/AIChatPanel.cpp) · [Edit.cpp](../../../src/gui/win/Edit.cpp)
- 2026-12-07 に行の上限とスクロール、UI オートメーションの名前を加えた。`CapChatSourceRows`、`ChatRowsWheel`、`ScrollBox::maxDy`、`EnableVirtUia`、`HwndSetUiaName`。 [AIChatPanel.cpp](../../../src/AIChatPanel.cpp) · [VirtCtrl.cpp](../../../src/gui/VirtCtrl.cpp) · [VirtUia.cpp](../../../src/VirtUia.cpp)
- 利用者向けの説明。 [features.md の Windows menus](../features.md#windows-menus)
