# データモデル設計書

## 1. 目的

本書は、Argus Phase 1（v0.1.0）におけるネットワーク情報のスナップショットデータモデルを定義する。
OS 固有の構造体（`struct sockaddr`、`struct ifaddrs`、`struct if_data`、`MIB_IF_ROW2` 等）を完全に隠蔽し、C11 標準型のみで構成されたプラットフォーム非依存のデータモデルを設計する。

---

## 2. 概念データモデル（ER 関係）

ネットワーク情報は、ある一時点の状態を切り出した「スナップショット」をルートとし、1つのスナップショットが複数の「ネットワークインターフェース」を保持し、各インターフェースが複数の「IP アドレス」を保持する **1対多（1:N）** の階層構造をとる。

```text
+---------------------------+
|     argus_snapshot_t      |  (不透明ハンドル / ライフサイクル管理単位)
|---------------------------|
| - captured_at_unix_ms     |  取得時刻 (UNIX Epoch ミリ秒, UTC)
| - interface_count         |  インターフェース数
+-------------+-------------+
              | 1
              |
              | * (0..N)
+-------------v-------------+
|    argus_interface_t      |  (インターフェース情報)
|---------------------------|
| - index                   |  OS インターフェースインデックス (uint32_t)
| - name                    |  インターフェース名 (例: "en0", "lo0")
| - type                    |  種別 (Ethernet, Wi-Fi, Loopback, Tunnel 等)
| - flags                   |  状態フラグビットマスク (UP, RUNNING, LOOPBACK 等)
| - mtu                     |  MTU (バイト)
| - mac_address             |  MAC アドレス (6バイト + 有効フラグ)
| - stats                   |  通信統計 (送受信バイト数・パケット数・エラー等)
| - ip_address_count        |  紐づく IP アドレス数
+-------------+-------------+
              | 1
              |
              | * (0..N)
+-------------v-------------+
|    argus_ip_address_t     |  (IP アドレス情報)
|---------------------------|
| - family                  |  アドレスファミリ (IPv4 / IPv6)
| - addr                    |  アドレス本体 (バイナリ + 文字列表現)
| - prefix_length           |  サブネットプレフィックス長 (0..32 / 0..128)
| - netmask                 |  ネットマスク / プレフィックス表現
| - broadcast_or_peer       |  ブロードキャストまたは P2P 対向アドレス (任意)
| - scope_id                |  IPv6 Scope ID (IPv4 では 0)
+---------------------------+
```

---

## 3. 詳細データ型定義（C11 設計）

すべての公開型は `core/include/argus/argus.h` に定義し、`<stdint.h>`, `<stddef.h>`, `<stdbool.h>` のみに依存する。

### 3.1 定数定義

| 定数名               | 値（案） | 説明                                                                                                                     |
| :------------------- | :------- | :----------------------------------------------------------------------------------------------------------------------- |
| `ARGUS_IF_NAME_MAX`  | `64`     | インターフェース名の最大バッファ長（NUL 終端含む）。POSIX `IFNAMSIZ`(16) より余裕を持たせ、将来の Windows/長大名に対応。 |
| `ARGUS_MAC_ADDR_LEN` | `6`      | IEEE 802 MAC アドレスのバイト長。                                                                                        |
| `ARGUS_MAC_STR_MAX`  | `18`     | `"aa:bb:cc:dd:ee:ff\0"` の文字列表現最大長。                                                                             |
| `ARGUS_IP_STR_MAX`   | `46`     | IPv6 最大長（`INET6_ADDRSTRLEN` 相当）の NUL 終端含む文字列表現長。                                                      |

> **Swift 連携上の配慮**: C の構造体内に固定長 `char[]` 配列を含めると Swift ではタプル（例: `(CChar, CChar, ...)`）としてインポートされ扱いにくくなるため、公開アクセサ関数では `const char *`（スナップショット所有の文字列ポインタ）を返す設計を基本とする。定数は主に内部実装およびバッファサイズ参照用として定義する。

### 3.2 列挙型（Enums）

#### アドレスファミリ (`argus_ip_family_t`)

```c
typedef enum argus_ip_family {
    ARGUS_IP_FAMILY_UNKNOWN = 0,
    ARGUS_IP_FAMILY_IPV4    = 4,
    ARGUS_IP_FAMILY_IPV6    = 6
} argus_ip_family_t;
```

#### インターフェース種別 (`argus_if_type_t`)

```c
typedef enum argus_if_type {
    ARGUS_IF_TYPE_UNKNOWN   = 0,
    ARGUS_IF_TYPE_LOOPBACK  = 1,
    ARGUS_IF_TYPE_ETHERNET  = 2,
    ARGUS_IF_TYPE_WIFI      = 3,
    ARGUS_IF_TYPE_TUNNEL    = 4,
    ARGUS_IF_TYPE_BRIDGE    = 5,
    ARGUS_IF_TYPE_CELLULAR  = 6,
    ARGUS_IF_TYPE_OTHER     = 99
} argus_if_type_t;
```

### 3.3 インターフェースフラグ (`argus_if_flags_t`)

OS 固有の `IFF_*` マクロを直接使わず、移植可能なビットマスク（`uint32_t`）として定義する。

| ビットマスク定数            | 値        | 意味                          | macOS (`<net/if.h>`) 対応 |
| :-------------------------- | :-------- | :---------------------------- | :------------------------ |
| `ARGUS_IF_FLAG_UP`          | `1u << 0` | 管理上有効 (Up)               | `IFF_UP`                  |
| `ARGUS_IF_FLAG_RUNNING`     | `1u << 1` | リンク稼働中 / リソース割当済 | `IFF_RUNNING`             |
| `ARGUS_IF_FLAG_LOOPBACK`    | `1u << 2` | ループバックインターフェース  | `IFF_LOOPBACK`            |
| `ARGUS_IF_FLAG_BROADCAST`   | `1u << 3` | ブロードキャスト対応          | `IFF_BROADCAST`           |
| `ARGUS_IF_FLAG_POINTOPOINT` | `1u << 4` | Point-to-Point リンク         | `IFF_POINTOPOINT`         |
| `ARGUS_IF_FLAG_MULTICAST`   | `1u << 5` | マルチキャスト対応            | `IFF_MULTICAST`           |
| `ARGUS_IF_FLAG_SIMPLEX`     | `1u << 6` | 自送信パケットを受信不可      | `IFF_SIMPLEX`             |

### 3.4 MAC アドレス (`argus_mac_address_t`)

ループバック（`lo0`）やトンネル（`utun0`）等、MAC アドレスを持たないインターフェースが存在するため、有無を表すフラグを明示的に保持する。

```c
typedef struct argus_mac_address {
    uint8_t bytes[6];   /* ネットワークバイトオーダ (6バイト) */
    bool    has_address;/* true の場合のみ bytes が有効 */
} argus_mac_address_t;
```

- 文字列フォーマット（例: `"00:1a:2b:3c:4d:5e"`）はアクセサ関数またはユーティリティ関数で提供可能とする。

### 3.5 通信統計 (`argus_if_stats_t`)

カウンタのオーバーフローや将来の 64bit 統計 API との互換性のため、すべて `uint64_t` で統一する。

```c
typedef struct argus_if_stats {
    uint64_t rx_bytes;      /* 受信総バイト数 */
    uint64_t tx_bytes;      /* 送信総バイト数 */
    uint64_t rx_packets;    /* 受信総パケット数 */
    uint64_t tx_packets;    /* 送信総パケット数 */
    uint64_t rx_errors;     /* 受信エラー数 */
    uint64_t tx_errors;     /* 送信エラー数 */
    uint64_t rx_dropped;    /* 受信ドロップ数 (取得不可時は 0) */
    uint64_t tx_dropped;    /* 送信ドロップ数 (取得不可時は 0) */
    bool     is_available;  /* 統計情報が取得できた場合 true */
} argus_if_stats_t;
```

### 3.6 IP アドレス情報 (`argus_ip_addr_bytes_t` / `argus_ip_address_t`)

バイナリ表現（ネットワークバイトオーダ）と文字列表現の両方を内部保持し、IPv6 の Scope ID を明示的に保持する。

```c
typedef struct argus_ip_address_view {
    argus_ip_family_t family;          /* IPv4 または IPv6 */
    uint8_t           addr[16];        /* IPv4 は先頭4バイト使用、IPv6 は16バイト使用 */
    uint8_t           prefix_length;   /* IPv4: 0..32, IPv6: 0..128 */
    uint32_t          scope_id;        /* IPv6 Scope ID (fe80:: 等で使用。IPv4 は 0) */
    const char       *address_str;     /* 例: "192.168.1.10" または "fe80::1" (Scope ID 除外の純粋アドレス) */
    const char       *netmask_str;     /* 例: "255.255.255.0" または "ffff:ffff:ffff:ffff::" (任意/NULL 可) */
    const char       *peer_or_bcast_str;/* ブロードキャスト/P2P 対向アドレス文字列 (該当なし時は NULL) */
} argus_ip_address_view_t;
```

#### IPv6 Scope ID の扱いに関する設計方針

- macOS の `getifaddrs()` では、リンクローカルアドレス（`fe80::/10`）の `struct sockaddr_in6` において `sin6_scope_id` にインターフェースインデックスが格納される場合と、KAME 形式（アドレスの 3〜4 バイト目に埋め込まれる形式）が混在する歴史的経緯がある。
- プラットフォーム層（`darwin`）は、埋め込みスコープ ID を検出・正規化し、`addr[16]` には純粋な 128bit IPv6 アドレスを格納した上で、独立した `uint32_t scope_id` フィールドに正しいインターフェースインデックスを抽出して設定する。
- `address_str` は `%en0` 等のゾーン識別子を含まない純粋な文字列表現とし、表示時のゾーン付加は上位層の責務とする（`scope_id` とインターフェース名が別途取得可能であるため）。

### 3.7 インターフェースビュー (`argus_interface_view_t`) と不透明型

- スナップショット本体 `argus_snapshot_t` および内部のインターフェース配列・IP アドレス配列は **不透明型（Opaque Type）** とする。
- 公開 API からは、スナップショット内の要素を読み取るための軽量な **読み取り専用ビュー構造体** または **不透明ハンドル + 個別ゲッター** を提供する（詳細は `public_api.md` を参照）。

---

## 4. 未確定事項・OS 依存の制約・想定される問題点

### 4.1 未確定事項

1. **インターフェース種別 (`argus_if_type_t`) の判定粒度**:
   - macOS の `if_data.ifi_type`（`IFT_ETHER`, `IFT_LOOP` 等）のみでは Ethernet と Wi-Fi（`en0` 等）を厳密に区別できない。`IFT_ETHER` をすべて `ETHERNET` とするか、名前や別 API を参照するかは実装フェーズまでに確定する必要がある。
2. **IPv6 アドレスのフラグ（一時アドレス、Deprecated、Anycast 等）の保持**:
   - Phase 1 では最小限の属性に留めるが、将来的に `SIOCGIFAFLAG_IN6` 等を用いた IPv6 固有フラグを構造体に追加する余地を残すか検討が必要。

### 4.2 OS 依存の制約

1. **macOS `struct if_data` の 32bit 制限**:
   - `getifaddrs()` 経由の `if_data` では送受信バイト数・パケット数が 32bit（`u_int32_t`）であるため、`uint64_t` フィールドに格納しても 4GiB ごとにラップアラウンドが発生する（`sysctl(NET_RT_IFLIST2)` を使えば `if_data64` で 64bit 取得可能）。
2. **送信ドロップ数 (`tx_dropped`)**:
   - macOS の `struct if_data` には受信ドロップ数（`ifi_iqdrops`）は存在するが、標準的な送信ドロップ数フィールドが存在しないため、macOS では `tx_dropped = 0` 固定となる。
3. **KAME 形式の IPv6 埋め込み Scope ID**:
   - macOS（BSD 系）カーネルはリンクローカル IPv6 アドレスの `sin6_addr.s6_addr[2..3]` に Scope ID を埋め込んで返すことがある。これを除去せずに文字列化すると `fe80:1::...` のような不正なアドレス表記になるため、必ずプラットフォーム層で除去・正規化する必要がある。

### 4.3 想定される問題点

1. **MTU が 0 または未設定の仮想インターフェース**:
   - 一部の仮想インターフェースでは `AF_LINK` エントリが存在しない、または `ifi_mtu == 0` の場合がある。データモデル上は `0` を「未設定/不明」として許容する設計とする。
2. **複数 IP アドレスの順序不定性**:
   - OS が返す IP アドレスの順序は固定ではないため、スナップショット間での差分比較を行う場合、利用側またはコア層でのソート規約が必要になる場合がある。
