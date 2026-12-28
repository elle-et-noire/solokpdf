---
id: "074"
status: Proposed
date: "2026-12-29"
---

# ADR-074 配布版のクラッシュ報告を端末内に留める

## 背景

上流のクラッシュ処理には SumatraPDF 宛ての送信機能がある。監査時の SolokPDF 配布版は署名条件を満たさないため送信しなかったが、署名者によって報告先の扱いが変わると、利用者に送信範囲を説明できない。

## 決定

SolokPDF の非 Debug 版では署名や通信許可にかかわらず、クラッシュダンプと診断報告の自動送信を無効にする。送信処理の検証用に、Debug 版で通信が許可された場合に限り、端末内のテストサーバーを送信先にできる。

## 影響

署名を変更しても上流へ診断情報は渡らない。ローカルダンプの保存は維持する。調査でダンプが必要な場合は利用者に提供を依頼する。

## 関連 ADR

- [ADR-048 の決定](048-defer-crash-symbols.md#決定) はダンプの生成とシンボル初期化を扱う。

## 参照

2026-12-29 確認。

- [製品監査の C1](../product-audit.md) のクラッシュ報告と署名条件。
- [SumatraPDF.cpp](../../../src/SumatraPDF.cpp) の `kMinidumpSubmitUrl`、`CanUploadCrashReports`、`InstallSumatraCrashHandler`。
- [CrashHandler.cpp](../../../src/base/CrashHandler.cpp) の `UploadMinidump`、`_uploadDebugReport`。
