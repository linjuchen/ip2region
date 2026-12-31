<?php

/** @generate-class-entries */

final class Ip2Region
{
    public function __construct(string $cachePolicy = "file", ?string $dbPathV4 = null, ?string $dbPathV6 = null) {}

    public function __destruct() {}

    public function simple(string $ip): ?string {}

    public function search(string $ip): string {}

    public function memorySearch(string $ip): array {}

    public function binarySearch(string $ip): array {}

    public function btreeSearch(string $ip): array {}

    public function searchIPv6(string $ip): string {}

    public function searchByBytes(string $ipBytes): string {}

    public function getIpInfo(string $ip): ?array {}

    public function batchSearch(array $ips): array {}

    public function getProtocolVersion(string $ip): string {}

    public function getStats(): array {}

    public function getIOCount(): array {}

    public function getMemoryUsage(): array {}

    public function getDatabaseInfo(): array {}

    public function getCustomDbInfo(): array {}

    public function setCustomDbPaths(?string $v4Path = null, ?string $v6Path = null): void {}

    public function isUsingCustomDb(): array {}

    public function isIPv4Supported(): bool {}

    public function isIPv6Supported(): bool {}

    public static function down(string $version = "v4", ?string $targetDir = null, bool $force = false): array {}
}

function ip2region(string $ip, string $method = "simple"): string|array|null {}

function ip2region_version(): string {}

function ip2region_simple(string $ip): ?string {}

function ip2region_search(string $ip): string {}

function ip2region_memory_search(string $ip): array {}

function ip2region_get_ip_info(string $ip): ?array {}

function ip2region_batch_search(array $ips): array {}

function ip2region_search_by_bytes(string $ipBytes): string {}

function ip2region_search_ipv6(string $ip): string {}

function ip2region_is_ipv4(string $ip): bool {}

function ip2region_is_ipv6(string $ip): bool {}

function ip2region_get_ip_version(string $ip): int {}

function ip2region_parse_ip(string $ip): ?string {}

function ip2region_ip_to_string(string $ipBytes): string {}

function ip2region_verify(string $dbFile): ?string {}

function ip2region_load_header(string $dbFile): ?array {}

function ip2regionDown(string $version = "v4", ?string $targetDir = null, bool $force = false): array {}

function ip2region_down(string $version = "v4", ?string $targetDir = null, bool $force = false): array {}

const IP2REGION_VERSION = "1.1.0";
