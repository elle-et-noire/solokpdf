---
id: "066"
status: Superseded
date: "2026-12-19"
---

# ADR-066 本文とサイドパネルの地色を揃える

## 背景

目次や AI Chat の文章を PDF と並べて読むとき、両側のパネルに色を付けると画面が三つに分かれて見える。同じ色にすると、目次のページ番号と本文の境目やドラッグできる位置が分かりにくい。

## 決定

SolokPDF はテーマを適用した用紙、周囲の余白、サイドバー、AI Chat の地色を揃える。パネルと本文の間に細い線を引き、マウスを置くと幅を変えられる範囲を示す。本文の下に移った AI Chat にも同じ規則を適用する。

ツールバーと選択中のタブは同じ地色を使い、本文と明暗差を付ける。文書の原色表示と反転、明示したテーマ色とチャット背景、署名の警告色、Windows のハイコントラストを維持する。

## 影響

パネルの内側の余白と境界線で領域を識別できる。境界線を細くしてもドラッグできる範囲は狭めない。テーマを追加するときは、本文の地色の上でパネルの文字と選択状態も確認する。

## 関連 ADR

- [ADR-068「決定」](068-unify-reader-backgrounds.md#決定) がこの判断を置き換えた。

- [ADR-065「決定」](065-reader-surfaces.md#決定) を置き換える。
- [ADR-042「決定」](042-chat-below-in-narrow-window.md#決定) の配置に従う。

## 参照

2026-12-19 に所有者が採用。[ThemePanelColor と ThemeChromeColor](../../../src/shared/Theme.cpp)、[UpdateChromeSplitters](../../../src/SumatraPDF.cpp)、[VirtSplitter::Paint](../../../src/gui/VirtCtrl.cpp)、[AIChatBgColor](../../../src/shared/AIChatCommon.cpp)、[配色試験](../../../tests/sidebar-theme-colors.ts) を照合した。
