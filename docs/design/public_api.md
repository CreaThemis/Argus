# 公開 API 設計書

## 1. 目的

本書は、`core/include/argus/argus.h` に定義する Argus Phase 1（v0.1.0）の公開 C11 API 仕様を定義する。
既存の `argus_status_t`、`argus_version()`、`argus_platform_name()` との後方互換性を完全に維持しつつ、スナップショットベースのネットワーク情報取得 API を追加する。

---

## 2. API 設計方針

1. **既存 API の尊重**:
   - `argus_status_t` の既存値（`ARGUS_STATUS_OK = 0`, `ARGUS_STATUS_ERR_INVALID_ARG = -1`, `ARGUS_STATUS_ERR_UNSUPPORTED = -2`）を変更しない。
   - 新規エラーコードは `-3` 以降に割り当てる。
2. **不透明ポインタ（Opaque Pointer）によるカプセル化**:
   - `typedef struct argus_snapshot argus_snapshot_t;` のように前方宣言のみを公開し、内部メモリレイアウトを隠蔽する。
   - ABI 互換性の維持と、OS 固有型の完全隠蔽を両立する。
3. **Swift 6 からの呼び出しやすさ（Swift Interop）**:
   - 文字列は `const char *`（UTF-8 / ASCII, NUL 終端）で返し、Swift で `String(cString:)` として容易に変換可能にする。
   - C 構造体内の固定長 `char[]` 配列は原則避け、ポインタまたは不透明ハンドル経由のアクセサを提供する。
   - Nullability（`_Nullable` / `_Nonnull`、または Clang Nullability アノテーションの検討）や明確なエラーコード返却により Swift 側で安全なラッパーを書きやすくする。
4. **スレッド安全性**:
   - スナップショット取得関数（`argus_snapshot_create`）はスレッドセーフ（グローバル可変状態を持たない）とする。
   - 生成後の `const argus_snapshot_t *` は完全にイミュータブルであり、複数スレッドから同時に読み取りアクセスしても安全とする。

---

## 3. ステータスコード設計 (`argus_status_t`)

```c
typedef enum argus_status {
    ARGUS_STATUS_OK              =  0,  /* 成功 */
    ARGUS_STATUS_ERR_INVALID_ARG = -1,  /* NULL ポインタや範囲外インデックス等の不正引数 */
    ARGUS_STATUS_ERR_UNSUPPORTED = -2,  /* 現在のプラットフォームで未サポート */
    ARGUS_STATUS_ERR_NO_MEMORY   = -3,  /* メモリ確保失敗 */
    ARGUS_STATUS_ERR_SYSTEM      = -4,  /* OS API 呼び出し失敗 */
    ARGUS_STATUS_ERR_NOT_FOUND   = -5   /* 指定されたインターフェース等が見つからない */
} argus_status_t;
```

補助関数として、ステータスコードの説明文字列を返す関数を提供する：

- `const char *argus_status_string(argus_status_t status);`

---

## 4. 公開 API 関数一覧（Phase 1 追加分）

### 4.1 スナップショットの生成・破棄

| 関数シグネチャ                                                           | 説明                                                                                                                          |
| :----------------------------------------------------------------------- | :---------------------------------------------------------------------------------------------------------------------------- |
| `argus_status_t argus_snapshot_create(argus_snapshot_t **out_snapshot);` | 現在のネットワーク情報のスナップショットを取得し、`*out_snapshot` に格納する。失敗時は `*out_snapshot` を `NULL` に設定する。 |
| `void argus_snapshot_destroy(argus_snapshot_t *snapshot);`               | スナップショットとそれに紐づく全リソースを解放する。`snapshot == NULL` の場合は何もしない（No-op）。                          |

### 4.2 スナップショットメタ情報・インターフェース一覧アクセス

| 関数シグネチャ                                                                                                        | 説明                                                                                               |
| :-------------------------------------------------------------------------------------------------------------------- | :------------------------------------------------------------------------------------------------- |
| `uint64_t argus_snapshot_timestamp_ms(const argus_snapshot_t *snapshot);`                                             | スナップショット取得時刻（UTC UNIX Epoch ミリ秒）を返す。`snapshot == NULL` の場合は `0`。         |
| `size_t argus_snapshot_interface_count(const argus_snapshot_t *snapshot);`                                            | スナップショットに含まれるインターフェース数を返す。`snapshot == NULL` の場合は `0`。              |
| `const argus_interface_t *argus_snapshot_interface_at(const argus_snapshot_t *snapshot, size_t index);`               | インデックス指定でインターフェースハンドルを取得する。範囲外または `NULL` の場合は `NULL` を返す。 |
| `const argus_interface_t *argus_snapshot_find_interface_by_name(const argus_snapshot_t *snapshot, const char *name);` | インターフェース名（例: `"en0"`）で検索し、一致するハンドルを返す。見つからない場合は `NULL`。     |

### 4.3 インターフェース情報アクセサ (`argus_interface_t`)

`argus_interface_t` は不透明型とし、以下のアクセサ関数を通じて属性を取得する。

| 関数シグネチャ                                                                                              | 戻り値 / 説明                                                                                                                 |
| :---------------------------------------------------------------------------------------------------------- | :---------------------------------------------------------------------------------------------------------------------------- |
| `uint32_t argus_interface_index(const argus_interface_t *iface);`                                           | OS インターフェースインデックス（`if_nametoindex` 相当）を返す。                                                              |
| `const char *argus_interface_name(const argus_interface_t *iface);`                                         | インターフェース名（例: `"en0"`）へのポインタを返す。                                                                         |
| `argus_if_type_t argus_interface_type(const argus_interface_t *iface);`                                     | インターフェース種別を返す。                                                                                                  |
| `uint32_t argus_interface_flags(const argus_interface_t *iface);`                                           | `ARGUS_IF_FLAG_*` のビットマスクを返す。                                                                                      |
| `uint32_t argus_interface_mtu(const argus_interface_t *iface);`                                             | MTU 値（バイト）を返す。取得不可時は `0`。                                                                                    |
| `argus_status_t argus_interface_mac_address(const argus_interface_t *iface, argus_mac_address_t *out_mac);` | MAC アドレスを `*out_mac` にコピーする。MAC アドレスがない場合は `out_mac->has_address = false` で `ARGUS_STATUS_OK` を返す。 |
| `argus_status_t argus_interface_stats(const argus_interface_t *iface, argus_if_stats_t *out_stats);`        | 通信統計を `*out_stats` にコピーする。                                                                                        |
| `size_t argus_interface_ip_count(const argus_interface_t *iface);`                                          | このインターフェースに紐づく IP アドレス数を返す。                                                                            |
| `const argus_ip_address_t *argus_interface_ip_at(const argus_interface_t *iface, size_t index);`            | インデックス指定で IP アドレスハンドルを取得する。範囲外時は `NULL`。                                                         |

### 4.4 IP アドレス情報アクセサ (`argus_ip_address_t`)

`argus_ip_address_t` も不透明型とし、以下のアクセサを提供する。

| 関数シグネチャ                                                                                                               | 戻り値 / 説明                                                                    |
| :--------------------------------------------------------------------------------------------------------------------------- | :------------------------------------------------------------------------------- |
| `argus_ip_family_t argus_ip_address_family(const argus_ip_address_t *ip);`                                                   | `ARGUS_IP_FAMILY_IPV4` または `ARGUS_IP_FAMILY_IPV6` を返す。                    |
| `uint8_t argus_ip_address_prefix_length(const argus_ip_address_t *ip);`                                                      | プレフィックス長（CIDR 表記の `/24`, `/64` 等）を返す。                          |
| `uint32_t argus_ip_address_scope_id(const argus_ip_address_t *ip);`                                                          | IPv6 Scope ID を返す（IPv4 またはスコープ不要時は `0`）。                        |
| `const char *argus_ip_address_string(const argus_ip_address_t *ip);`                                                         | IP アドレスの文字列表現（NUL 終端）を返す。                                      |
| `const char *argus_ip_address_netmask_string(const argus_ip_address_t *ip);`                                                 | ネットマスク文字列表現を返す。取得不可時は `NULL`。                              |
| `const char *argus_ip_address_peer_or_broadcast_string(const argus_ip_address_t *ip);`                                       | ブロードキャストまたは P2P 対向アドレス文字列を返す。該当なし時は `NULL`。       |
| `argus_status_t argus_ip_address_bytes(const argus_ip_address_t *ip, uint8_t *out_bytes, size_t capacity, size_t *out_len);` | バイナリアドレス（IPv4: 4 バイト, IPv6: 16 バイト）を `out_bytes` にコピーする。 |

---

## 5. 利用イメージ

### 5.1 C11 (CLI / テスト) での利用例

```c
argus_snapshot_t *snapshot = NULL;
if (argus_snapshot_create(&snapshot) != ARGUS_STATUS_OK) {
    /* エラー処理 */
    return 1;
}

size_t if_count = argus_snapshot_interface_count(snapshot);
for (size_t i = 0; i < if_count; ++i) {
    const argus_interface_t *iface = argus_snapshot_interface_at(snapshot, i);
    printf("%s (MTU=%u)\n",
           argus_interface_name(iface),
           argus_interface_mtu(iface));

    size_t ip_count = argus_interface_ip_count(iface);
    for (size_t j = 0; j < ip_count; ++j) {
        const argus_ip_address_t *ip = argus_interface_ip_at(iface, j);
        printf("  %s/%u (scope=%u)\n",
               argus_ip_address_string(ip),
               argus_ip_address_prefix_length(ip),
               argus_ip_address_scope_id(ip));
    }
}

argus_snapshot_destroy(snapshot);
```

### 5.2 Swift 6 での連携イメージ

```swift
import ArgusCore

var snapshot: OpaquePointer?
let status = argus_snapshot_create(&snapshot)
guard status == ARGUS_STATUS_OK, let snapshot else {
    throw ArgusError(status: status)
}
defer { argus_snapshot_destroy(snapshot) }

let count = argus_snapshot_interface_count(snapshot)
for i in 0..<count {
    guard let iface = argus_snapshot_interface_at(snapshot, i),
          let cName = argus_interface_name(iface) else { continue }
    let name = String(cString: cName)
    // ...
}
```

---

## 6. 未確定事項・想定される問題点

### 6.1 未確定事項

1. **Clang Nullability アノテーション (`_Nullable` / `_Nonnull`) の導入**:
   - Swift との連携性をさらに高める場合、Clang の `_Nullable` / `_Nonnull` をマクロでラップして（非 Clang コンパイラ時は空展開）付与するか、Phase 1 では標準 C11 のみに留めるかを決定する必要がある。
2. **一括ビュー構造体 API の要否**:
   - 個別アクセサ関数（`argus_interface_name` 等）と並行して、`argus_interface_get_info(iface, &view)` のような一括コピー関数を提供するかどうか（FFI 呼び出しオーバーヘッド削減 vs ABI 拡張性）。

### 6.2 想定される問題点

1. **ダングリングポインタのリスク**:
   - `argus_snapshot_destroy(snapshot)` 呼び出し後に、取得済みの `argus_interface_t *` や `const char *` を参照すると未定義動作（Use-After-Free）となる。Swift 側では `Snapshot` クラス/アクターで `OpaquePointer` をラップし、値型（Swift `struct`）へ即座にコピー変換してから `destroy` する設計を推奨する。
2. **ヘッダ肥大化**:
   - すべてを `argus.h` に集約すると将来的に見通しが悪くなる可能性がある。ただし Phase 1 規模では単一ヘッダの方が `module.modulemap` 管理が単純であり、分割は Phase 2 以降の課題とする。
