# ip2region (PHP C extension)

[![License](https://img.shields.io/badge/license-Apache--2.0-blue.svg)](LICENSE)

将 Packagist [`zoujingli/ip2region` v3.0.12](https://packagist.org/packages/zoujingli/ip2region)（底层为 `lionsoul2014/ip2region` XDB v3 格式）改写为纯 C PHP 扩展。不依赖 Composer autoload，直接在 C 层解析 XDB 向量索引，支持 IPv4 / IPv6、三种缓存策略与上游全部查询/工具 API。

- 扩展名：`ip2region`（默认启用，无需 `--enable-ip2region`）
- 版本：`1.1.0`
- 协议：Apache-2.0（上游同源，详见 [LICENSE](LICENSE) 与 [NOTICE](NOTICE)）
- PHP 要求：`>= 8.0`（NTS / ZTS 均支持）
- 仓库：<https://github.com/linjuchen/ip2region>

## 功能与等价性

- XDB v3 文件头解析、IPv4/IPv6 向量索引二分查找，与上游 `Searcher` 完全一致
- 纯 C IP 解析（含 IPv4 内嵌 IPv6、`::` 压缩）及 RFC 5952 格式化（与 `inet_pton` / `inet_ntop` 对齐）
- `file` / `vectorIndex` / `content` 三种缓存策略，进程级 DB 句柄缓存与 IO 统计
- 零 INI 配置：XDB 默认放在**当前工作目录** `./data/`，MINIT 自动创建该目录
- Windows 下使用 UTF-8→UTF-16 `_wfopen` / `_wmkdir` 封装，支持中文路径
- 与上游 36,253 组对照用例 100% 等价，见 `tests/verify_equivalence.php`

## PHP API

### 类 `Ip2Region`

```php
$o = new Ip2Region(string $cachePolicy = 'file', ?string $dbPathV4 = null, ?string $dbPathV6 = null);

$o->search(string $ip): string;              // 查询 region 字符串，无效 IP 抛 RuntimeException
$o->simple(string $ip): ?string;             // 简化格式：中国广东省中山市电信【CN】
$o->memorySearch(string $ip): array;         // ['city_id' => int, 'region' => string]
$o->binarySearch(string $ip): array;         // memorySearch 别名
$o->btreeSearch(string $ip): array;          // memorySearch 别名
$o->searchIPv6(string $ip): string;          // 仅接受 IPv6
$o->searchByBytes(string $ipBytes): string;  // 4 字节 IPv4 或 16 字节 IPv6
$o->getIpInfo(string $ip): ?array;           // country/province/city/isp/ip/version/region
$o->batchSearch(array $ips): array;          // ip => region，无效项为 ''
$o->getProtocolVersion(string $ip): string;  // 'v4' | 'v6' | 'unknown'

$o->getStats(): array;
$o->getIOCount(): array;
$o->getMemoryUsage(): array;
$o->getDatabaseInfo(): array;
$o->getCustomDbInfo(): array;
$o->setCustomDbPaths(?string $v4Path = null, ?string $v6Path = null): void;
$o->isUsingCustomDb(): array;
$o->isIPv4Supported(): bool;
$o->isIPv6Supported(): bool;

Ip2Region::down(string $version = 'v4', ?string $targetDir = null, bool $force = false): array; // 静态方法，下载 XDB
```

### 过程函数

所有过程函数内部走进程级 `content` 快路径，无需构造 PHP 对象，适合常驻内存高并发热路径。

```php
ip2region(string $ip, string $method = 'simple'): string|array|null  // 兼容上游全局 helper；method: simple/search/memory/binary/btree
ip2region_version(): string
ip2region_simple(string $ip): ?string
ip2region_search(string $ip): string
ip2region_memory_search(string $ip): array
ip2region_get_ip_info(string $ip): ?array
ip2region_batch_search(array $ips): array
ip2region_search_by_bytes(string $ipBytes): string
ip2region_search_ipv6(string $ip): string
ip2region_is_ipv4(string $ip): bool
ip2region_is_ipv6(string $ip): bool
ip2region_get_ip_version(string $ip): int        // 0=非法, 4, 6
ip2region_parse_ip(string $ip): ?string          // 二进制 IP 字节
ip2region_ip_to_string(string $ipBytes): string
ip2region_verify(string $dbFile): ?string        // null=有效，否则返回错误原因
ip2region_load_header(string $dbFile): ?array
ip2regionDown(string $version = 'v4', ?string $targetDir = null, bool $force = false): array  // 下载 XDB（别名 ip2region_down）
ip2region_down(string $version = 'v4', ?string $targetDir = null, bool $force = false): array
```

常量：`IP2REGION_VERSION`。

### 运行时下载 XDB 数据（v1.1.0+）

在 PHP 中直接下载对应版本的 XDB 到 `<当前工作目录>/data/`（或指定 `$targetDir`）：

```php
print_r(ip2regionDown('v4'));  // 下载 ip2region_v4.xdb（约 11MB）
print_r(ip2regionDown('v6'));  // 下载 ip2region_v6.xdb（约 36MB）
// 等价写法：ip2region_down('v4')、Ip2Region::down('v4')
// 参数 'v4'/'4'/'ipv4'、'v6'/'6'/'ipv6' 均可；文件已存在时跳过下载，$force=true 覆盖并刷新已缓存句柄
```

返回数组：`version`（`v4`/`v6`）、`file`（目标绝对路径）、`url`（下载地址）、`size`（字节数）、`downloaded`（本次是否实际下载）。依赖 `allow_url_fopen` 与 `openssl`；下载完成后会校验 XDB 文件头（非法内容抛 `RuntimeException`），非法版本抛 `InvalidArgumentException`。

可通过环境变量覆盖下载地址：`IP2REGION_DOWNLOAD_BASE`（镜像前缀，默认 `https://github.com/linjuchen/ip2region/releases/download`）与 `IP2REGION_RELEASE_TAG`（默认 `v1.0.0`）。

## 零配置设计

- **不需要任何 `[ip2region]` INI 段**：php.ini 只需 `extension=ip2region`（Windows 为 `extension=php_ip2region.dll`）。
- **数据默认位置**：**当前工作目录**下的 `./data/ip2region_v4.xdb` 与 `./data/ip2region_v6.xdb`。扩展在 MINIT 时自动创建 `./data`；只要在该目录启动 PHP（CLI / php-fpm / Web 服务）即可查询，与 `extension_dir` 无关。
- **缓存策略由代码控制**：默认 `file`，通过 `new Ip2Region('vectorIndex')` 或 `new Ip2Region('content')` 切换，不提供 INI 开关。
- 覆盖默认位置可用构造参数 `$dbPathV4` / `$dbPathV6` 或 `setCustomDbPaths()`；另支持环境变量 `IP2REGION_V4_DB` / `IP2REGION_V6_DB` 与向上查找目录兜底。

> XDB 数据文件体积较大（v4 约 11MB、v6 约 36MB），**不随源码入库**，由 `install.sh` / `install.bat` 首次运行时从 [GitHub Release](https://github.com/linjuchen/ip2region/releases) 自动下载到 `<当前目录>/data/`。也可手动下载放置，或用 `IP2REGION_DATA_DIR` 指定本地 XDB 目录。

## 安装

### Linux / macOS（一键脚本）

前置依赖：`php-dev`（提供 `phpize`）、`build-essential`、`autoconf`、curl 或 wget。在**业务运行目录**（启动 PHP 时所在目录）下执行：

```bash
cd /path/to/your/app
sudo bash /path/to/ip2region/install.sh
```

脚本自动完成：`phpize` → `./configure` → `make && make install` → 创建 `<当前目录>/data` 并准备 XDB → 在 php.ini 追加 `extension=ip2region`（若缺失）→ 验证。

手动编译同理：

```bash
cd ip2region
phpize && ./configure && make -j$(nproc) && sudo make install
```

### PIE 安装

在 Packagist 收录后（或直接使用 VCS 仓库）：

```bash
pie install linjuchen/ip2region
```

PIE 只负责编译安装 `.so`/`.dll` 和 INI，不放 XDB；安装后需在业务工作目录放置 `data/*.xdb`（运行一次 `install.sh` 即可）。

### Docker（官方 php 镜像）

```dockerfile
COPY . /tmp/ip2region
RUN cd /tmp/ip2region \
 && phpize \
 && ./configure \
 && make -j$(nproc) \
 && make install \
 && docker-php-ext-enable ip2region \
 && mkdir -p /app/data \
 && curl -fL https://github.com/linjuchen/ip2region/releases/download/v1.0.0/ip2region_v4.xdb -o /app/data/ip2region_v4.xdb
WORKDIR /app
```

只查 IPv4 时仅下载 v4 即可（11MB/worker）。

### Windows (MSVC, PHP SDK)

```bat
cd C:\path\to\your\app
C:\path\to\ip2region\install.bat
```

脚本自动完成编译、复制 DLL 到 `extension_dir`、准备 `<当前目录>\data\` 下的 XDB、在 `php.ini` 追加 `extension=php_ip2region.dll` 并验证。

## Hyperf / Swoole 常驻内存最佳实践

扩展在 PHP 对象上缓存已解析的 DB 句柄（进程级持久化缓存 + 对象级索引缓存），查询路径完全在内存中完成，无系统调用、无协程切换，天然协程安全。实测 10 万次查询（Windows ZTS，Linux NTS 通常更快）：

| 调用方式 | 单次耗时 | 说明 |
| --- | --- | --- |
| `(new Ip2Region('content'))->search($ip)` | **0.17 µs** | 最快：XDB 全量常驻内存，零文件 IO |
| `(new Ip2Region('content'))->simple($ip)` | 0.55 µs | 额外做简化格式拼接 |
| `(new Ip2Region('vectorIndex'))->search($ip)` | 8.09 µs | 512KB 向量索引常驻，每次 2 次 fread |
| `(new Ip2Region('file'))->search($ip)` | 10.94 µs | 每次 3 次 fread |
| `ip2region($ip)` / `ip2region_simple($ip)` / `ip2region_search($ip)` 过程函数 | **0.57 µs** | 进程级 `content` 快路径，无 PHP 对象创建与路径解析 |
| `Ip2RegionLocator::simple($ip)` | 0.53 µs | 静态单例 + `content` 策略，推荐框架内热路径使用 |

要点：

1. **对象路径用 `content` 策略 + 复用同一个 `Ip2Region` 对象**；显式 `new Ip2Region()` 仍保持默认 `file` 策略不变。过程函数（含全局 `ip2region($ip, $method = 'simple')`）内部固定走 `content` 快路径，兼容上游 helper 签名，旧调用无需改动即可提速。
2. **XDB 放在业务工作目录 `./data/`**：Hyperf 启动时工作目录通常是项目根目录；只查 IPv4 时只需 `ip2region_v4.xdb`，v6 按需加载。
3. **WorkerStart 预热**：避免首个请求承担加载耗时；换库后需重启 worker（`content` 策略不会热重载）。

```php
// app/Helper/Ip2RegionLocator.php
namespace App\Helper;
use Ip2Region;

final class Ip2RegionLocator
{
    private static ?Ip2Region $instance = null;
    public static function get(): Ip2Region { return self::$instance ??= new Ip2Region('content'); }
    public static function warmup(): void
    {
        $instance = self::get();
        foreach (['0.0.0.0', '::1'] as $ip) {
            try { $instance->simple($ip); } catch (\Throwable $e) {}
        }
    }
}
```

注册 `Hyperf\Framework\Event\BeforeWorkerStart` 监听器（Hyperf 3.x；2.x 用 `WorkerStart`）预热 `Ip2RegionLocator::warmup()`，并在 `config/autoload/dependencies.php` 绑定 `\Ip2Region::class => static fn () => \App\Helper\Ip2RegionLocator::get()`。业务中：

```php
$ip = $request->server['remote_addr'] ?? '';
$region = ip2region_get_ip_version($ip) !== 0
    ? \App\Helper\Ip2RegionLocator::simple($ip)
    : '';
// 或直接使用 C 原生全局函数：ip2region($ip)
```

## 测试

```bash
# 1) 编译后运行 PHPT（6 个用例）
phpize && ./configure && make
NO_INTERACTION=1 make test

# 2) 与上游 zoujingli/ip2region 等价性验证（36,253 项）
composer require --dev zoujingli/ip2region
php -d extension=modules/ip2region.so tests/verify_equivalence.php
```

## 目录结构

- `ip2region.c` / `php_ip2region.h` / `ip2region_arginfo.h` / `ip2region.stub.php`：PHP 层类、函数、MINIT/MINFO
- `ip2region_xdb.c` / `ip2region_xdb.h`：XDB v3 解析、二分查找、缓存、IP 格式化
- `config.m4` / `config.w32` / `composer.json`：构建与 PIE 元数据（默认启用）
- `install.sh` / `install.bat`：一键编译安装与 XDB 下载
- `tests/`：PHPT 与上游等价验证脚本
- `.github/workflows/build.yml`：Linux 多版本 PHP 编译与测试 CI

## 致谢与许可证

基于 [zoujingli/ip2region](https://github.com/zoujingli/Ip2Region) 与 [lionsoul2014/ip2region](https://github.com/lionsoul2014/ip2region)（均为 Apache-2.0）改写，按 Apache License 2.0 开源，详见 [LICENSE](LICENSE) 与 [NOTICE](NOTICE)。
