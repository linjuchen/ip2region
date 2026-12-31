--TEST--
ip2region IPv4 search across file / vectorIndex / content policies
--SKIPIF--
<?php
if (!extension_loaded('ip2region')) die('skip ip2region extension not loaded');
$db = __DIR__ . '/../data/ip2region_v4.xdb';
if (!is_file($db)) die('skip ip2region_v4.xdb not found');
?>
--FILE--
<?php
$db = __DIR__ . '/../data/ip2region_v4.xdb';
$ips = ['61.142.118.231', '114.114.114.114', '8.8.8.8', '192.168.1.1', '0.0.0.0'];
foreach (['file', 'vectorIndex', 'content'] as $policy) {
    $o = new Ip2Region($policy, $db);
    echo "== $policy ==\n";
    var_dump($o->search('61.142.118.231'));
    var_dump($o->simple('61.142.118.231'));
    var_dump($o->memorySearch('61.142.118.231'));
    var_dump($o->getIpInfo('61.142.118.231'));
    var_dump($o->simple('192.168.1.1'));
    var_dump($o->search('0.0.0.0'));
}
$o = new Ip2Region('content', $db);
var_dump($o->batchSearch(['61.142.118.231', '8.8.8.8', 'bad-ip']));
var_dump($o->searchByBytes(inet_pton('61.142.118.231')));
var_dump($o->getProtocolVersion('61.142.118.231'));
var_dump($o->getProtocolVersion('bad-ip'));
var_dump($o->isIPv4Supported(), $o->isIPv6Supported());
?>
--EXPECT--
== file ==
string(36) "中国|广东省|中山市|电信|CN"
string(38) "中国广东省中山市电信【CN】"
array(2) {
  ["city_id"]=>
  int(0)
  ["region"]=>
  string(36) "中国|广东省|中山市|电信|CN"
}
array(7) {
  ["country"]=>
  string(6) "中国"
  ["province"]=>
  string(9) "广东省"
  ["city"]=>
  string(9) "中山市"
  ["isp"]=>
  string(6) "电信"
  ["ip"]=>
  string(14) "61.142.118.231"
  ["version"]=>
  string(2) "v4"
  ["region"]=>
  string(0) ""
}
string(24) "ReservedReservedReserved"
string(30) "Reserved|Reserved|Reserved|0|0"
== vectorIndex ==
string(36) "中国|广东省|中山市|电信|CN"
string(38) "中国广东省中山市电信【CN】"
array(2) {
  ["city_id"]=>
  int(0)
  ["region"]=>
  string(36) "中国|广东省|中山市|电信|CN"
}
array(7) {
  ["country"]=>
  string(6) "中国"
  ["province"]=>
  string(9) "广东省"
  ["city"]=>
  string(9) "中山市"
  ["isp"]=>
  string(6) "电信"
  ["ip"]=>
  string(14) "61.142.118.231"
  ["version"]=>
  string(2) "v4"
  ["region"]=>
  string(0) ""
}
string(24) "ReservedReservedReserved"
string(30) "Reserved|Reserved|Reserved|0|0"
== content ==
string(36) "中国|广东省|中山市|电信|CN"
string(38) "中国广东省中山市电信【CN】"
array(2) {
  ["city_id"]=>
  int(0)
  ["region"]=>
  string(36) "中国|广东省|中山市|电信|CN"
}
array(7) {
  ["country"]=>
  string(6) "中国"
  ["province"]=>
  string(9) "广东省"
  ["city"]=>
  string(9) "中山市"
  ["isp"]=>
  string(6) "电信"
  ["ip"]=>
  string(14) "61.142.118.231"
  ["version"]=>
  string(2) "v4"
  ["region"]=>
  string(0) ""
}
string(24) "ReservedReservedReserved"
string(30) "Reserved|Reserved|Reserved|0|0"
array(3) {
  ["61.142.118.231"]=>
  string(36) "中国|广东省|中山市|电信|CN"
  ["8.8.8.8"]=>
  string(40) "United States|California|0|Google LLC|US"
  ["bad-ip"]=>
  string(0) ""
}
string(36) "中国|广东省|中山市|电信|CN"
string(2) "v4"
string(7) "unknown"
bool(true)
bool(true)
