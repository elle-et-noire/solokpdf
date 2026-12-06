---
id: "034"
status: Accepted
date: "2026-12-06"
---

# ADR-034 Claude Code を pdftoppm のない PATH で起動する

## 背景

SolokPDF の AI Chat は、CLI のプロバイダーに PDF のパスを渡せる。パスを渡すのは、利用者が CLI に PDF そのものを読ませたいときである。

2026-12-06 に、TeX Live に含まれる poppler の `pdftoppm`（25.02）が `PATH` にあると、Claude Code の Read が暗号化されていない PDF を「password-protected」と報告した。Claude Code 2.1.337 で再現した。`pdftoppm` がなければ、Claude Code は組み込みの PDF 読み取りを使い、同じ PDF を読めた。この問題は 2026-12-06 に `/feedback` で Claude Code に報告した。

Claude Code の起動環境は SolokPDF の環境を引き継ぐ。SolokPDF は CLI の PDF 読み取りの実装を変えられない。

## 決定

Claude Code のプロバイダーだけを、`pdftoppm` または `pdftoppm.exe` を含むフォルダーを除いた `PATH` で起動する。除いたフォルダーは AI Chat の診断ログに記録する。ほかのプロバイダーは SolokPDF の環境をそのまま引き継ぐ。

この扱いは Claude Code の不具合を避けるための例外とする。Claude Code が `pdftoppm` のある `PATH` でもこのような PDF を読めるようになったら、この例外を取り除く。

## 影響

- Claude Code に渡した PDF を、Claude Code が PDF のまま読める。
- 除いたフォルダーにあるほかのツール（TeX Live の各コマンドなど）は、その会話の Claude Code から使えない。所有者はこの制約を受け入れた。
- ほかのプロバイダーの起動環境と、Claude Code のほかの環境変数は変わらない。

## 検討した案

- パスの代わりに SolokPDF が取り出した本文を渡す案。パスを渡す操作は PDF そのものを読ませる意図なので見送った。
- 「PDF は暗号化されていない」などの事実をプロンプトに加える案。読み取りが成功すれば不要と判断した。
- `pdftoppm` だけを隠し、TeX のツールを残した別のフォルダーを `PATH` に置く案。TeX Live の配置ごとに作る必要があり、今回は見送った。
- SolokPDF が PDF を読む MCP ツールを提供する案。CLI に PDF を読ませる経路が別に増える。

## 関連 ADR

- 当初 Claude Code が PDF を保護されていると報告した経緯と、資料の渡し方。 [ADR-018 の背景](018-own-document-chat-interaction.md#背景) · [ADR-018 の PDF の文脈と引用](018-own-document-chat-interaction.md#pdf-の文脈と引用)
- 会話ごとの作業フォルダーと資料の選択。 [ADR-023 の決定](023-decouple-chat-from-pdf-tabs.md#決定)

## 参照

2026-12-06 に `17a157be5` の実装を確認した。

- `PATH` から除くフォルダーの判定と起動環境。`AIChatPathWithoutTemp`、`AIChatEnvTemp`。 [AIChatCommon.cpp](../../../src/shared/AIChatCommon.cpp)
- 対象のプロバイダー。`ClaudeCodeProvider` の `hiddenTool`。 [AIClaudeCode.cpp](../../../src/shared/AIClaudeCode.cpp)
- 模擬 Claude Code の `PATH` に `pdftoppm` のフォルダーが残らず、ほかのフォルダーが残ることを確かめる。 [codex-provider.ts](../../../tests/codex-provider.ts) · [Sumatra_ut.cpp](../../../src/tests/Sumatra_ut.cpp)
- 利用者向けの説明。 [features.md の Windows menus](../features.md#windows-menus)
