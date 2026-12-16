# システムアーキテクチャ設計書

## 1. 目的と位置づけ

本書は、Argus Phase 1（v0.1.0）におけるネットワーク情報取得機能の基本設計のうち、システム全体のアーキテクチャ、レイヤー分割、依存境界、プラットフォーム抽象化方針、および非機能要件の実現方式を定義する。

本設計は既存のディレクトリ構成、`CMakeLists.txt`、`core/include/argus/argus.h`、`core/include/argus/module.modulemap`、および CTest 基盤を尊重し、それらを破壊せずに拡張することを前提とする。

---

## 2. 設計原則

1. **C11 準拠と厳格な標準適合**
   - `CMAKE_C_STANDARD 11`、`CMAKE_C_STANDARD_REQUIRED ON`、`CMAKE_C_EXTENSIONS OFF` の下でコンパイル可能であること。
   - `-Wall -Wextra -Wpedantic -Werror=implicit-function-declaration` において警告ゼロを維持する。
2. **OS 固有構造体の完全隠蔽**
   - 公開ヘッダ（`core/include/argus/`）には C11 標準ヘッダ（`<stddef.h>`, `<stdint.h>`, `<stdbool.h>` 等）のみを含め、POSIX / BSD / Darwin / Linux / Win32 固有のヘッダや型を一切露出させない。
3. **スナップショット方式による一貫性確保**
   - ネットワークインターフェース一覧、IP アドレス、MAC アドレス、MTU、フラグ、通信統計を単一の取得トランザクションとして収集し、不変（イミュータブル）なスナップショットとして提供する。
4. **非特権・読み取り専用・非侵襲**
   - 管理者権限（`root` / `sudo` / Administrator）を要求しない。
   - ネットワーク設定の変更やパケット送受信、外部通信（テレメトリ含む）を一切行わない。
   - `ifconfig`、`ip`、`netstat`、`networksetup` 等の外部コマンドをサブプロセスで実行しない。
5. **Swift 6 との親和性**
   - `core/include/argus/module.modulemap` を通じて Swift から `ArgusCore` モジュールとして直接インポートし、安全に利用できる C API を提供する。

---

## 3. 全体レイヤー構成

Argus は以下の 4 層で構成される。上位層は下位層の公開インターフェースのみに依存し、逆方向の依存やプラットフォーム実装への直接依存を禁止する。

```text
+-------------------------------------------------------------------+
|                     Presentation / Consumer Layer                 |
|  +-----------------------------+  +----------------------------+  |
|  |   cli/ (argus-cli, C11)     |  | app/macOS/ (Swift 6 / UI)  |  |
|  +--------------+--------------+  +-------------+--------------+  |
|                 |                               |                 |
|                 | #include <argus/argus.h>      | import ArgusCore|
+-----------------|-------------------------------|-----------------+
                  v                               v
+-------------------------------------------------------------------+
|                       Public API Boundary                         |
|           core/include/argus/argus.h + module.modulemap           |
+-------------------------------------------------------------------+
                  |
                  v
+-------------------------------------------------------------------+
|                     Core Layer (core/src/)                        |
|  - スナップショットのライフサイクル管理 (生成・検証・破棄)          |
|  - 共通エラーハンドリング・引数バリデーション                       |
|  - OS 非依存のデータ正規化・検索・補助ユーティリティ                |
+-------------------------------------------------------------------+
                  |  PRIVATE include: argus_platform.h
                  v
+-------------------------------------------------------------------+
|                  Platform Layer (platform/<os>/)                  |
|  +------------------+  +------------------+  +-----------------+  |
|  | darwin/ (Phase1) |  | linux/ (Future)  |  | windows/(Future)|  |
|  | getifaddrs(),    |  | getifaddrs(),    |  | GetAdapters-    |  |
|  | AF_LINK, if_data |  | AF_PACKET, sysfs |  | Addresses(),    |  |
|  | sysctl()         |  | / netlink        |  | GetIfEntry2()   |  |
|  +------------------+  +------------------+  +-----------------+  |
+-------------------------------------------------------------------+
                  |
                  v
+-------------------------------------------------------------------+
|                      OS Kernel / System APIs                      |
+-------------------------------------------------------------------+
```

### 3.1 各ディレクトリの責務

| パス                  | 種別                      | 責務                                                                                                             |
| :-------------------- | :------------------------ | :--------------------------------------------------------------------------------------------------------------- |
| `core/include/argus/` | PUBLIC ヘッダ             | 利用者（CLI, Swift, Tests）に公開する C11 API 定義および Clang モジュールマップ。                                |
| `core/src/`           | 共通コア実装              | スナップショットのメモリ管理、プラットフォーム層からの収集結果の組み立て、検索・バージョン情報等の共通ロジック。 |
| `platform/darwin/`    | macOS 実装                | Darwin カーネル API（BSD ソケット/ルーティング/インターフェース API）を用いた読み取り専用情報収集。              |
| `platform/linux/`     | Linux 実装（将来）        | Linux 向け実装格納先。Phase 1 では未実装（プレースホルダ）。                                                     |
| `platform/windows/`   | Windows 実装（将来）      | Windows 向け実装格納先。Phase 1 では未実装（プレースホルダ）。                                                   |
| `cli/`                | CLI アプリ                | `Argus::Core` をリンクする C11 製コマンドラインツール（`argus-cli`）。                                           |
| `app/macOS/`          | GUI アプリ（将来/連携先） | `ArgusCore` モジュールを利用する Swift 6 / SwiftUI アプリケーション。                                            |
| `tests/`              | テストスイート            | `Argus::Core` の単体テスト（`tests/unit/`）および結合テスト（`tests/integration/`）。                            |

---

## 4. CMake ターゲットとヘッダ可視性境界

既存の `CMakeLists.txt` の定義に従い、`argus_core`（エイリアス `Argus::Core`）は静的ライブラリとして構築される。

- **`PUBLIC` インクルードディレクトリ**: `core/include`
  - 利用者は `<argus/argus.h>` のみを参照できる。
- **`PRIVATE` インクルードディレクトリ**: `core/src`, `platform/${ARGUS_PLATFORM}/include`
  - `argus_platform.h` は `core/src` からのみ参照可能であり、CLI や Swift、テストコードからは不可視とする。
- **プラットフォーム切り替え**:
  - `APPLE` → `platform/darwin`
  - `WIN32` → `platform/windows`
  - `UNIX` (非 Apple) → `platform/linux`
  - ソースコード中の `#ifdef __APPLE__` 等の条件コンパイルは極力排し、ビルドシステム単位でのファイル切り替えを基本とする。

---

## 5. コア層とプラットフォーム層の境界設計

プラットフォーム層（`platform/<os>/include/argus_platform.h`）は、OS ごとの差異を吸収するための内部 SPI（Service Provider Interface）を提供する。

### 5.1 内部インターフェースの責務分担

1. **コア層の責務**:
   - 公開 API 入口での `NULL` ポインタチェック等の入力検証（`ARGUS_STATUS_ERR_INVALID_ARG`）。
   - スナップショットコンテナ（`argus_snapshot_t`）の確保・所有・破棄。
   - プラットフォーム層から渡された生データ（正規化済み構造体またはコールバック経由の登録）をスナップショット内部ストレージへ格納・確定する。
   - スナップショット確定後の検索・カウント・アクセサ処理。

2. **プラットフォーム層の責務**:
   - OS 固有 API を呼び出し、現在のネットワークインターフェース情報、IP アドレス一覧、MAC アドレス、MTU、フラグ、統計情報を収集する。
   - OS 固有のフラグ値、インターフェース種別、アドレスファミリを Argus 共通の定義値へマッピングする。
   - コア層が提供する内部ビルダ（またはコールバックインターフェース）を通じてデータを登録し、収集完了後に OS 固有の一時リソース（例: `freeifaddrs()`）を確実に解放する。

### 5.2 コア層・プラットフォーム層間のデータ受け渡し方針

プラットフォーム層が `malloc` した個別の領域をコア層が直接 `free` する設計は、アロケータの不一致（特に将来の Windows CRT 境界）や所有権の曖昧さを招く。そのため、以下のいずれかの境界契約を採用する。

- **推奨方式（ビルダコールバック / 内部ビルダー API 方式）**:
  - コア層が内部ビルダコンテキスト（例: `argus_snapshot_builder_t`）を生成して `argus_platform_collect_snapshot(argus_snapshot_builder_t *builder)` へ渡す。
  - プラットフォーム層はインターフェースや IP アドレスを検出するたびにコア層提供の内部追加関数（例: `argus_builder_add_interface(...)`, `argus_builder_add_ip(...)`）を呼び出す。
  - メモリ確保・所有・解放はすべてコア層に一元化され、プラットフォーム層は一時的な OS リソースの解放のみに専念できる。

---

## 6. 対象プラットフォーム別の取得方式

### 6.1 macOS (arm64) — Phase 1 初期実装対象

外部コマンドを使用せず、すべて標準システムライブラリ（`libSystem`）内の C API で完結させる。

- **インターフェース一覧・IPv4/IPv6 アドレス・リンク層情報・基本統計**:
  - `getifaddrs()` / `freeifaddrs()` (`<ifaddrs.h>`) を使用する。
  - `ifa_addr->sa_family` に応じて処理を分岐する:
    - `AF_INET`: IPv4 アドレス、ネットマスク（`ifa_netmask`）、ブロードキャスト/P2P アドレス（`ifa_dstaddr`）。
    - `AF_INET6`: IPv6 アドレス、プレフィックス長（`ifa_netmask` のビットカウントにより算出）、Scope ID（`struct sockaddr_in6::sin6_scope_id`）。
    - `AF_LINK`: `struct sockaddr_dl`（`<net/if_dl.h>`）よりインターフェースインデックス（`sdl_index`）および MAC アドレス（`LLADDR(sdl)`, `sdl_alen`）を取得。また `ifa_data`（`struct if_data *`）より MTU（`ifi_mtu`）、通信統計（`ifi_ibytes`, `ifi_obytes`, `ifi_ipackets`, `ifi_opackets`, `ifi_ierrors`, `ifi_oerrors`, `ifi_iqdrops` 等）を取得する。
  - `ifa_flags`: `<net/if.h>` の `IFF_UP`, `IFF_RUNNING`, `IFF_LOOPBACK`, `IFF_BROADCAST`, `IFF_POINTOPOINT`, `IFF_MULTICAST` 等を共通フラグへ変換する。
- **補足情報の取得（必要に応じて）**:
  - `if_nametoindex()` / `sysctl`（`NET_RT_IFLIST2` 等）は、`getifaddrs()` の `AF_LINK` で情報が不足する場合（例: 64bit カウンタの厳密な取得やインターフェース種別 `ifi_type` の詳細判定）の補完手段として位置づける。
- **権限・制約**:
  - すべて非特権ユーザー権限で実行可能であり、App Sandbox 下での挙動も考慮しやすい。

### 6.2 Linux — 将来対応

- `getifaddrs()` により IPv4 / IPv6 アドレスおよび `AF_PACKET`（`struct sockaddr_ll`）による MAC アドレス・インデックスを取得する。
- 統計情報（64bit カウンタ）は `ifa_data`（`struct rtnl_link_stats64 *`、カーネル/glibc による）または `/sys/class/net/<ifname>/statistics/`、あるいは Netlink（`AF_NETLINK` / `NETLINK_ROUTE`）から取得する。
- MTU は `ioctl(SIOCGIFMTU)` または `/sys/class/net/<ifname>/mtu` / Netlink で取得する。

### 6.3 Windows — 将来対応

- IP Helper API（`iphlpapi.dll`）の `GetAdaptersAddresses()`（`AF_UNSPEC`, `GAA_FLAG_INCLUDE_PREFIX` 等）を用いてインターフェース、IPv4/IPv6 アドレス、Scope ID、MAC アドレス、MTU、状態を取得する。
- 64bit 通信統計は `GetIfEntry2()`（`MIB_IF_ROW2`）を使用して取得する。

---

## 7. ビルドとモジュール連携（Swift 対応）

- `core/include/argus/module.modulemap` により、`argus.h` が `ArgusCore` モジュールとして定義されている。
- Swift 側（`app/macOS/`）からは、ビルド設定のヘッダ検索パスに `core/include`、モジュールマップに `core/include/argus/module.modulemap` を指定し、`libargus_core.a` をリンクすることで `import ArgusCore` が可能になる。
- 将来公開ヘッダを分割する場合は、`module.modulemap` を更新（個別 `header` 追記または `umbrella` 宣言）する必要があるため、Phase 1 では `argus.h` を単一のエントリーポイントとして維持する方針とする。

---

## 8. 制約・未確定事項・想定される問題点

### 8.1 OS 依存の制約

1. **macOS `getifaddrs()` の `struct if_data` カウンタ幅**:
   - `struct if_data` のフィールド型は `u_int32_t` であり、長期間稼働したマシンや高速通信環境では 4GB / 4G パケットでオーバーフロー（ラップアラウンド）する可能性がある。64bit カウンタが必要な場合は `struct if_data64` を返す `sysctl(NET_RT_IFLIST2)` の利用を検討する必要がある。
2. **macOS App Sandbox との親和性**:
   - GUI アプリ（`app/macOS/`）で App Sandbox を有効化した場合、`getifaddrs()` は原則動作するが、`sysctl` の一部情報や特定デバイスへのアクセスが制限される場合がある。Phase 1 実装時にサンドボックス環境での実機検証が必要。
3. **同一インターフェースに対する複数エントリの順序**:
   - `getifaddrs()` はインターフェース単位ではなく「アドレス単位」のリンクリストを返すため、同一 `ifa_name` が複数回出現する（`AF_LINK`、IPv4、複数の IPv6）。コア/プラットフォーム層でインターフェース名（またはインデックス）をキーに集約する必要がある。
4. **インターフェース名と表示名の乖離**:
   - macOS では `en0` のような BSD 名とは別に、`SystemConfiguration.framework`（`SCNetworkInterfaceCopyAll`）で取得できる表示名（例: `"Wi-Fi"`）が存在する。純粋な C11 + `libSystem` のみでは BSD 名のみが取得可能であり、表示名取得には CoreFoundation / SystemConfiguration へのリンクが必要になる。

### 8.2 未確定事項

1. `sysctl(NET_RT_IFLIST2)` と `getifaddrs()` のどちらを macOS 統計取得の主系とするか（64bit 統計の必須度次第）。
2. `SystemConfiguration.framework` をリンクして人間向け表示名（例: "Wi-Fi", "Thunderbolt Bridge"）や物理メディア種別を取得対象に含めるか、Phase 1 は `libSystem` のみに留めるか。
3. 公開ヘッダを `argus.h` 単一ファイルに保つべきか、機能ごとに分割して `argus.h` からインクルードする構成にするか。

### 8.3 想定される問題点

1. **仮想インターフェースの大量出現**:
   - macOS では `lo0`, `gif0`, `stf0`, `awdl0`, `llw0`, `utun0..N`, `bridge0`, `anpi0` 等多数のシステム内部・仮想インターフェースが存在する。フィルタリング方針を誤ると有用なインターフェースが欠落し、無選別に表示すると UI/CLI が煩雑になる。Phase 1 ではコア層は「取得可能な全インターフェースを忠実に返す」方針とし、表示上のフィルタリングは上位層（CLI/GUI）の責務とすることを推奨する。
2. **スナップショット取得中の動的ネットワーク変更**:
   - `getifaddrs()` 呼び出し中にインターフェースの着脱や DHCP 更新が発生する可能性があるが、`getifaddrs()` 単体でカーネルから一括取得されるため、概ね一貫したスナップショットが得られる。ただし補助的に別 API（`sysctl` 等）を併用する場合は時刻ズレやインデックス不一致に注意が必要。
