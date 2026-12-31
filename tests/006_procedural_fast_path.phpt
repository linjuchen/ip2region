--TEST--
ip2region() native fast path (Hyperf / Swoole resident workers)
--SKIPIF--
<?php
if (!extension_loaded('ip2region')) die('skip ip2region extension not loaded');
if (!is_file(__DIR__ . '/../data/ip2region_v4.xdb')) die('skip ip2region_v4.xdb not found');
?>
--FILE--
<?php
chdir(__DIR__ . '/..');
$obj = new Ip2Region('content');
var_dump(ip2region('61.142.118.231') === $obj->simple('61.142.118.231'));
var_dump(ip2region('61.142.118.231', 'SIMPLE') === $obj->simple('61.142.118.231'));
var_dump(ip2region('61.142.118.231', 'search') === $obj->search('61.142.118.231'));
var_dump(ip2region('61.142.118.231', 'btree') === $obj->btreeSearch('61.142.118.231'));
var_dump(ip2region('61.142.118.231', 'memory') === $obj->memorySearch('61.142.118.231'));
var_dump(ip2region_simple('61.142.118.231') === $obj->simple('61.142.118.231'));
var_dump(ip2region_search('61.142.118.231') === $obj->search('61.142.118.231'));
var_dump(ip2region_get_ip_info('61.142.118.231') === $obj->getIpInfo('61.142.118.231'));
try {
    ip2region('bad-ip');
} catch (RuntimeException $e) {
    echo "exception\n";
}
?>
--EXPECT--
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
exception
