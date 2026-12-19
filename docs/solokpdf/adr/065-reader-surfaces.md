---
id: "065"
status: Superseded
date: "2026-12-19"
---

# ADR-065 閲覧領域と操作領域を地色で分ける

## 背景

サイドパネルだけの地色を変えると、ツールバーと本文が同じ面に見える。用紙だけの色を変えると、連続表示でページの間に色の帯が入る。文書を読む範囲をひと続きに見せながら、操作する範囲を識別できるようにしたい。

## 決定

SolokPDF はテーマを適用した用紙と周囲の余白に同じ地色を使う。ツールバー、選択中のタブ、サイドバー、AI Chat はもう一つの地色を共有する。組み込みテーマでは通常文字とのコントラスト比を 4.5 以上に保つ。境界線やページの影は追加しない。

文書の原色表示と反転、非選択タブの配色、明示したテーマ色とチャット背景、署名の警告色、Windows のハイコントラストを維持する。

## 影響

パネルの開閉にかかわらず閲覧領域を識別できる。新しいテーマでは操作領域の文字の読みやすさも確認する。カスタムテーマに追加の設定は要らない。

## 関連 ADR

- [ADR-066「決定」](066-match-panel-backgrounds.md#決定) がこの判断を置き換えた。
- [ADR-064「決定」](064-tint-side-panels.md#決定) を置き換える。
- [ADR-026「決定」](026-mark-states-with-accent.md#決定) の状態表示を維持する。

## 参照

2026-12-19 に所有者が採用。[ThemePanelColor と ThemeChromeColor](../../../src/shared/Theme.cpp)、[StripSelectedColor](../../../src/SumatraPDF.cpp)、[AIChatBgColor](../../../src/shared/AIChatCommon.cpp)、[操作領域の配色試験](../../../tests/sidebar-theme-colors.ts) を照合した。
