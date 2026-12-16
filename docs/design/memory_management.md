# メモリ管理設計書

## 1. 目的

本書は、Argus Phase 1（v0.1.0）におけるスナップショットおよび関連データのメモリ所有権、ライフサイクル、ポインタの有効期間、エラー時のロールバック規約、および Swift との FFI 境界における安全性規約を明文化する。

---

## 2. 基本原則：単一所有者（Single Owner）モデル

Argus のメモリ管理は、**「`argus_snapshot_t` が配下のすべてのリソースを所有する」** という単一所有者（アリーナ/ツリー所有）モデルを採用する。

- **生成**: `argus_snapshot_create(&snapshot)` によって `argus_snapshot_t` がヒープ上に確保され、配下のインターフェース配列、IP アドレス配列、文字列バッファすべてが構築される。
- **破棄**: `argus_snapshot_destroy(snapshot)` を呼び出すことで、スナップショットに属するすべてのメモリが一括で解放される。
- **個別解放の禁止**: `argus_interface_t *`、`argus_ip_address_t *`、およびアクセサが返す `const char *` に対して、呼び出し側が `free()` を呼ぶことは禁止する（また、個別の `destroy` 関数も設けない）。

---

## 3. 所有権とポインタ有効期間の一覧

| データ / ポインタ種別                                                                | 取得元                                                       | 所有者                       | 有効期間                                | 呼び出し側での変更可否 |
| :----------------------------------------------------------------------------------- | :----------------------------------------------------------- | :--------------------------- | :-------------------------------------- | :--------------------- |
| `argus_snapshot_t *`                                                                 | `argus_snapshot_create()`                                    | **呼び出し側**               | `argus_snapshot_destroy()` 呼び出しまで | 不可（不透明型）       |
| `const argus_interface_t *`                                                          | `argus_snapshot_interface_at()` / `find_interface_by_name()` | `argus_snapshot_t`           | 親 `snapshot` が `destroy` されるまで   | 不可（`const`）        |
| `const argus_ip_address_t *`                                                         | `argus_interface_ip_at()`                                    | `argus_snapshot_t`           | 親 `snapshot` が `destroy` されるまで   | 不可（`const`）        |
| `const char *` (インターフェース名、IP 文字列等)                                     | `argus_interface_name()`, `argus_ip_address_string()` 等     | `argus_snapshot_t`           | 親 `snapshot` が `destroy` されるまで   | 不可（`const`）        |
| `const char *` (`argus_version()`, `argus_platform_name()`, `argus_status_string()`) | 静的領域                                                     | ライブラリ（静的記憶域期間） | プロセス終了まで永続                    | 不可（`const`）        |
| `argus_mac_address_t`, `argus_if_stats_t`, `uint8_t[]`                               | `argus_interface_mac_address()` 等の out 引数                | **呼び出し側**               | 呼び出し側の変数寿命に従う              | 可（値コピー）         |

---

## 4. 内部メモリレイアウトと再配置耐性

### 4.1 構築フェーズと確定フェーズの分離

`argus_snapshot_create()` の実行中（構築フェーズ）は、インターフェース数や IP アドレス数が事前に不明であるため、内部の動的配列（`realloc` 等）が拡張・再配置される可能性がある。

- **構築フェーズ**: `argus_snapshot_builder_t`（内部構造体）が動的配列を管理する。この間、外部へ要素ポインタを公開しない。
- **確定フェーズ**: プラットフォーム層からの収集完了後、不要な余剰キャパシティを切り詰めるか、確定した配列を `argus_snapshot_t` へ移譲する。
- **読み取りフェーズ**: `argus_snapshot_create()` が `ARGUS_STATUS_OK` を返した後は、スナップショット内部の配列は一切再配置（`realloc`）されず、イミュータブルとなる。これにより、取得したポインタは `argus_snapshot_destroy()` まで常に安定して有効である。

### 4.2 文字列の保持方式

- インターフェース名、IP アドレス文字列、ネットマスク文字列等は、各内部構造体の固定長バッファ（例: `char name[ARGUS_IF_NAME_MAX]`, `char address_str[ARGUS_IP_STR_MAX]`）に直接格納するか、スナップショット専属の文字列プールに格納する。
- 固定長バッファを内部構造体に埋め込む方式を採用した場合、個別の `strdup()` / `free()` が不要となり、ヒープ断片化とメモリリークのリスクを大幅に低減できる。
  - **注意**: 構築フェーズ中に動的配列が `realloc` される場合、内部でポインタ参照（例: 文字列プールへのポインタ）ではなく「オフセット」または「インライン配列」を用いることで、再配置時のポインタ陳腐化を防ぐ。

---

## 5. エラー処理とリーク防止規約

1. **`argus_snapshot_create()` 失敗時の保証**:
   - メモリ不足（`ARGUS_STATUS_ERR_NO_MEMORY`）や OS API 失敗（`ARGUS_STATUS_ERR_SYSTEM`）が発生した場合、途中まで確保した内部メモリおよび OS リソース（例: `freeifaddrs()`）をすべて解放した上でエラーを返す。
   - 出力引数 `*out_snapshot` には必ず `NULL` を設定する。
2. **`argus_snapshot_destroy(NULL)` の安全性**:
   - `NULL` を渡しても安全に無視する（C 標準の `free(NULL)` と同様のセマンティクス）。
3. **二重解放の防止**:
   - 呼び出し側は `argus_snapshot_destroy(snapshot)` 呼び出し後、速やかに `snapshot = NULL;` とすることを推奨する。

---

## 6. Swift 6 FFI 境界におけるメモリ安全性

Swift から `ArgusCore` を利用する場合、以下のパターンを推奨規約とする。

1. **RAII ラッパークラスによる所有権管理**:
   - `final class ArgusSnapshot` のようなクラス（または `~Copyable` 構造体）で `OpaquePointer` を保持し、`deinit` 内で確実に `argus_snapshot_destroy(rawPointer)` を呼ぶ。
2. **値の即時コピー**:
   - スナップショットから取得した文字列（`String(cString: ...)`）や数値データは、即座に Swift の値型（`struct NetworkInterface` 等）へコピーする。
   - `UnsafePointer<CChar>` 等の生ポインタを `ArgusSnapshot` のスコープ外へ持ち出さない。

---

## 7. 未確定事項・想定される問題点

### 7.1 未確定事項

1. **カスタムアロケータ対応の要否**:
   - Phase 1 では標準の `malloc` / `calloc` / `realloc` / `free` を使用する。将来的に組み込み用途等でカスタムアロケータ（`argus_allocator_t`）が必要になるかは未定。

### 7.2 想定される問題点

1. **多数インターフェース環境でのメモリ消費**:
   - 構造体内に `ARGUS_IF_NAME_MAX` や `ARGUS_IP_STR_MAX` をインライン保持する場合、1 IP エントリあたり約 150〜200 バイト程度を消費する。通常の端末（数〜数十インターフェース）では数 KB であり問題にならないが、数千の仮想インターフェースを持つ特殊なサーバー環境（将来の Linux 対応時等）ではメモリ使用量が増加する。その場合も `realloc` の倍増戦略により計算量 $O(N)$ で収まる。
2. **プラットフォーム層とコア層でのアロケータ混在リスク**:
   - 「システムアーキテクチャ設計書」で定義した通り、メモリ確保はコア層に一元化し、プラットフォーム層が確保したメモリをコア層が `free` しない設計を厳守することでこの問題を回避する。
