--TEST--
ip2region IPv6 search and formatting
--SKIPIF--
<?php
if (!extension_loaded('ip2region')) die('skip ip2region extension not loaded');
$db = __DIR__ . '/../data/ip2region_v6.xdb';
if (!is_file($db)) die('skip ip2region_v6.xdb not found');
?>
--FILE--
<?php
$db = __DIR__ . '/../data/ip2region_v6.xdb';
$ips = ['2400:3200::1', '2400:3200:baba::1', '::', '::1', '::ffff:8.8.8.8'];
foreach (['file', 'vectorIndex', 'content'] as $policy) {
    $o = new Ip2Region($policy, __DIR__ . '/../data/ip2region_v4.xdb', $db);
    echo "== $policy ==\n";
    foreach ($ips as $ip) {
        echo $ip, ' => ', $o->search($ip), "\n";
    }
    var_dump($o->searchIPv6('2400:3200::1'));
    var_dump($o->getIpInfo('2400:3200::1'));
    var_dump($o->simple('2400:3200::1'));
}
var_dump(ip2region_is_ipv6('2400:3200::1'));
var_dump(ip2region_is_ipv6('::ffff:8.8.8.8'));
var_dump(ip2region_is_ipv6('8.8.8.8'));
var_dump(ip2region_parse_ip('2400:3200::1') === inet_pton('2400:3200::1'));
var_dump(ip2region_ip_to_string(inet_pton('2400:3200::1')));
var_dump(ip2region_ip_to_string(inet_pton('::ffff:8.8.8.8')));
var_dump(ip2region_search_ipv6('2400:3200::1'));
?>
--EXPECT--
== file ==
2400:3200::1 => 中国|浙江省|杭州市|阿里|CN
2400:3200:baba::1 => 中国|浙江省|杭州市|阿里|CN
:: => 
::1 => 
::ffff:8.8.8.8 => 
string(36) "中国|浙江省|杭州市|阿里|CN"
array(7) {
  ["country"]=>
  string(6) "中国"
  ["province"]=>
  string(9) "浙江省"
  ["city"]=>
  string(9) "杭州市"
  ["isp"]=>
  string(6) "阿里"
  ["ip"]=>
  string(12) "2400:3200::1"
  ["version"]=>
  string(2) "v6"
  ["region"]=>
  string(0) ""
}
string(38) "中国浙江省杭州市阿里【CN】"
== vectorIndex ==
2400:3200::1 => 中国|浙江省|杭州市|阿里|CN
2400:3200:baba::1 => 中国|浙江省|杭州市|阿里|CN
:: => 
::1 => 
::ffff:8.8.8.8 => 
string(36) "中国|浙江省|杭州市|阿里|CN"
array(7) {
  ["country"]=>
  string(6) "中国"
  ["province"]=>
  string(9) "浙江省"
  ["city"]=>
  string(9) "杭州市"
  ["isp"]=>
  string(6) "阿里"
  ["ip"]=>
  string(12) "2400:3200::1"
  ["version"]=>
  string(2) "v6"
  ["region"]=>
  string(0) ""
}
string(38) "中国浙江省杭州市阿里【CN】"
== content ==
2400:3200::1 => 中国|浙江省|杭州市|阿里|CN
2400:3200:baba::1 => 中国|浙江省|杭州市|阿里|CN
:: => 
::1 => 
::ffff:8.8.8.8 => 
string(36) "中国|浙江省|杭州市|阿里|CN"
array(7) {
  ["country"]=>
  string(6) "中国"
  ["province"]=>
  string(9) "浙江省"
  ["city"]=>
  string(9) "杭州市"
  ["isp"]=>
  string(6) "阿里"
  ["ip"]=>
  string(12) "2400:3200::1"
  ["version"]=>
  string(2) "v6"
  ["region"]=>
  string(0) ""
}
string(38) "中国浙江省杭州市阿里【CN】"
bool(true)
bool(true)
bool(false)
bool(true)
string(12) "2400:3200::1"
string(14) "::ffff:8.8.8.8"
string(36) "中国|浙江省|杭州市|阿里|CN"
