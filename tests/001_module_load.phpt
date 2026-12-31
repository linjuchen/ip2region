--TEST--
ip2region module load and API surface
--SKIPIF--
<?php if (!extension_loaded('ip2region')) die('skip ip2region extension not loaded'); ?>
--FILE--
<?php
var_dump(extension_loaded('ip2region'));
var_dump(IP2REGION_VERSION);
var_dump(class_exists('Ip2Region'));

$methods = [
    '__construct', '__destruct', 'simple', 'search', 'memorySearch',
    'binarySearch', 'btreeSearch', 'searchIPv6', 'searchByBytes',
    'getIpInfo', 'batchSearch', 'getProtocolVersion', 'getStats',
    'getIOCount', 'getMemoryUsage', 'getDatabaseInfo', 'getCustomDbInfo',
    'setCustomDbPaths', 'isUsingCustomDb', 'isIPv4Supported', 'isIPv6Supported', 'down',
];
sort($methods);
$actual = get_class_methods('Ip2Region');
sort($actual);
var_dump($actual === $methods);

$functions = [
    'ip2region_version', 'ip2region_simple', 'ip2region_search',
    'ip2region_memory_search', 'ip2region_get_ip_info', 'ip2region_batch_search',
    'ip2region_search_by_bytes', 'ip2region_search_ipv6',
    'ip2region_is_ipv4', 'ip2region_is_ipv6', 'ip2region_get_ip_version',
    'ip2region_parse_ip', 'ip2region_ip_to_string', 'ip2region_verify',
    'ip2region_load_header', 'ip2regionDown', 'ip2region_down',
];
$missing = [];
foreach ($functions as $fn) {
    if (!function_exists($fn)) $missing[] = $fn;
}
var_dump($missing);
var_dump(ip2region_version());
?>
--EXPECT--
bool(true)
string(5) "1.1.0"
bool(true)
bool(true)
array(0) {
}
string(5) "1.1.0"
