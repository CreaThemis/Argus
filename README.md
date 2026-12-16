# Argus

CreaThemis プロジェクトにおける、macOS 向けネイティブネットワーク情報管理アプリケーション「Argus」のリポジトリです。

## 概要

Argus は、OS 固有のネットワーク情報を安全かつ読み取り専用で取得・管理するためのアプリケーションです。
将来的な Windows / Linux 対応を見据え、C11 による共通コアライブラリと OS 依存レイヤーを明確に分離した構成を採用しています。

### 設計方針

- **OS 依存処理と共通処理の分離**: `core/` と `platform/` を分離し、プラットフォーム差異を吸収します。
- **Swift との連携**: C11 の公開 API（`core/include/argus/`）を通じて Swift 6 / SwiftUI から呼び出せる構成にします。
- **インターフェースの分離**: コアライブラリ、CLI（`cli/`）、GUI（`app/macOS/`）を独立させています。
- **非侵襲・セキュア**: 外部ライブラリへの依存を極力避け、管理者権限不要・読み取り専用・テレメトリ無しで動作します。

## 技術スタック

| 項目           | 技術・バージョン          |
| -------------- | ------------------------- |
| コアライブラリ | C11                       |
| GUI            | Swift 6 / SwiftUI (macOS) |
| ビルドシステム | CMake 4.5.1 + Ninja       |
| コンパイラ     | Apple Clang 21.0.0        |
| Swift          | 6.4.2                     |
| アーキテクチャ | arm64 (Apple Silicon)     |
| デバッガ       | LLDB                      |
| テスト         | CTest                     |
| IDE            | Visual Studio Code        |

## ディレクトリ構成

```text
Argus/
├── .github/workflows/    # CI/CD ワークフロー定義
├── .vscode/              # VS Code ビルド・デバッグ設定
├── core/                 # 共通コアライブラリ (C11)
│   ├── include/argus/    # 公開ヘッダ (Swift 連携用)
│   └── src/              # 共通実装
├── platform/             # OS 依存実装
│   ├── darwin/           # macOS (初期対応)
│   ├── linux/            # Linux (将来対応)
│   └── windows/          # Windows (将来対応)
├── cli/                  # コマンドラインツール
├── app/macOS/            # macOS ネイティブ GUI アプリ (SwiftUI)
├── tests/                # テスト (CTest)
│   ├── unit/             # ユニットテスト
│   └── integration/      # 結合テスト
├── docs/                 # 設計・仕様ドキュメント
│   ├── architecture/
│   ├── design/
│   └── specifications/
└── scripts/              # ビルド・補助スクリプト
```

## ビルド・テスト方法

CMake Presets を使用してビルドおよびテストを実行します。

```bash
# Debug ビルドの設定とコンパイル
cmake --preset macos-arm64-debug
cmake --build --preset macos-arm64-debug

# テストの実行 (CTest)
ctest --preset macos-arm64-debug

# CLI の実行例
./build/macos-arm64-debug/argus-cli --version
```

Release ビルドを実行する場合は `macos-arm64-release` プリセットを使用してください。
