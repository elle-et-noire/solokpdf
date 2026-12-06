---
id: "035"
status: Accepted
date: "2026-12-06"
---

# ADR-035 文書の目次を Outline と呼ぶ

## 背景

上流の SumatraPDF と Acrobat は、文書の目次を Bookmarks と呼ぶ。SolokPDF にはページを保存する Favorites もあり、ブラウザのブックマークとも紛らわしい。EPUB や CHM の目次を Bookmarks と呼ぶのも内容に合わない。参照先の Zotero と Obsidian（ADR-029）は Outline と表示し、PDF の仕様も document outline と呼ぶ。

一方、コマンド名、設定のキーと値、ショートカットは、既存の設定ファイルや利用者のキー割当が参照している。

## 決定

利用者に見える英語の表示では、文書の目次を Outline と呼ぶ。メニュー、サイドバーのビュー名、ツリーの名前、検索欄の案内、行のメニュー、コマンドパレットの名前、設定の説明が対象である。

互換性のため、識別子、コマンドの ID（`CmdToggleBookmarks` など）、設定のキーと値、ショートカットは変えない。同じビューを開く別名 `CmdToggleTableOfContents` は、ショートカットと設定からは使えるまま、コマンドパレットから外す。日本語の表示（目次）は変えない。

## 影響

- Favorites と区別しやすくなり、EPUB や CHM の目次にも合う。
- 古い英語の文字列をキーとする翻訳は使えなくなる。ローカルの Debug 版は翻訳を含まないため影響しない。
- 上流の名前と内部の識別子が Bookmarks のまま残るため、コードと表示で呼び名が異なる。
- SolokPDF の Web サイトの文書は別のリポジトリにあり、まだ Bookmarks と書いている。

## 検討した案

- Bookmarks を残す案。Favorites やブラウザのブックマークと紛らわしい問題が残る。
- Table of Contents と呼ぶ案。参照先の Zotero、Obsidian と PDF の仕様の用語にそろわない。

## 関連 ADR

- 参照先とする Zotero と Obsidian の見た目。 [ADR-029 の決定](029-follow-zotero-and-obsidian.md#決定)
- UI を英語で提供する方針。 [ADR-017 の決定](017-use-english-ui.md#決定)

## 参照

2026-12-06 に `80002ab95` と `95788fa9d` の実装を確認した。

- メニューとサイドバーの表示。`solokView`、`ViewName`。 [Menu.cpp](../../../src/Menu.cpp) · [SidebarPanel.cpp](../../../src/SidebarPanel.cpp)
- コマンドの名前と設定の説明。 [gen-commands.ts](../../../cmd/gen-commands.ts) · [gen-settings.ts](../../../cmd/gen-settings.ts)
- パレットから外す別名。`gBlacklistCommandsFromPalette`。 [CommandAvailability.cpp](../../../src/shared/CommandAvailability.cpp)
- 利用者向けの説明。 [features.md の Windows menus](../features.md#windows-menus)
