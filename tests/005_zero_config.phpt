--TEST--
ip2region zero-config auto discovery from current directory ./data
--SKIPIF--
<?php if (!extension_loaded('ip2region')) die('skip ip2region extension not loaded'); ?>
--FILE--
<?php
var_dump(
    ini_get('ip2region.v4_db_file'),
    ini_get('ip2region.v6_db_file'),
    ini_get('ip2region.cache_policy')
);
$o = new Ip2Region();
var_dump($o->getDatabaseInfo()['cache_policy']);
var_dump($o->simple('61.142.118.231'));
var_dump(ip2region_search('2400:3200::1'));
$info = $o->getDatabaseInfo();
var_dump(
    realpath($info['v4_path']) === realpath('./data/ip2region_v4.xdb'),
    realpath($info['v6_path']) === realpath('./data/ip2region_v6.xdb'),
    basename($info['v4_path']),
    basename(dirname($info['v4_path'])),
    basename($info['v6_path'])
);
$c = new Ip2Region('content');
var_dump($c->getDatabaseInfo()['cache_policy'], $c->simple('61.142.118.231'));
?>
--EXPECT--
bool(false)
bool(false)
bool(false)
string(4) "file"
string(38) "中国广东省中山市电信【CN】"
string(36) "中国|浙江省|杭州市|阿里|CN"
bool(true)
bool(true)
string(16) "ip2region_v4.xdb"
string(4) "data"
string(16) "ip2region_v6.xdb"
string(7) "content"
string(38) "中国广东省中山市电信【CN】"
