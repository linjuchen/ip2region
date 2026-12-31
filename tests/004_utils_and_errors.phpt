--TEST--
ip2region utility functions, XDB header/verify and error handling
--SKIPIF--
<?php
if (!extension_loaded('ip2region')) die('skip ip2region extension not loaded');
$db = __DIR__ . '/../data/ip2region_v4.xdb';
if (!is_file($db)) die('skip ip2region_v4.xdb not found');
?>
--FILE--
<?php
$db4 = __DIR__ . '/../data/ip2region_v4.xdb';
$db6 = __DIR__ . '/../data/ip2region_v6.xdb';
$bad = __DIR__ . '/../composer.json';

var_dump(ip2region_verify($db4));
var_dump(ip2region_verify($db6));
var_dump(ip2region_verify($bad) !== null);
$h = ip2region_load_header($db4);
var_dump($h['version'], $h['indexPolicy'], $h['ipVersion'], $h['runtimePtrBytes']);
var_dump(is_array(ip2region_load_header($bad)));

var_dump(ip2region_is_ipv4('8.8.8.8'), ip2region_is_ipv4('2400:3200::1'));
var_dump(ip2region_is_ipv6('2400:3200::1'), ip2region_is_ipv6('8.8.8.8'));
var_dump(ip2region_get_ip_version('8.8.8.8'), ip2region_get_ip_version('2400:3200::1'), ip2region_get_ip_version('bad'));
var_dump(ip2region_parse_ip('8.8.8.8') === inet_pton('8.8.8.8'));
var_dump(ip2region_parse_ip('bad'));
var_dump(ip2region_ip_to_string(inet_pton('8.8.8.8')));
var_dump(ip2region_ip_to_string('bad'));

foreach (['simple', 'search', 'memorySearch', 'getIpInfo', 'batchSearch'] as $m) {
    $o = new Ip2Region('content', $db4, $db6);
    $arg = ($m === 'batchSearch') ? ['bad-ip'] : 'bad-ip';
    try {
        $o->$m($arg);
        echo "$m: NO EXCEPTION\n";
    } catch (Throwable $e) {
        echo "$m: ", get_class($e), "\n";
    }
}
try {
    ip2region_search('bad-ip');
} catch (Throwable $e) {
    echo 'func: ', get_class($e), "\n";
}

$o = new Ip2Region('vectorIndex', $db4, $db6);
var_dump($o->getDatabaseInfo()['v4_loaded'], $o->getDatabaseInfo()['v6_loaded'], $o->getDatabaseInfo()['cache_policy']);
var_dump($o->isUsingCustomDb());
var_dump(array_keys($o->getStats()));
var_dump(array_keys($o->getIOCount()));
var_dump(array_keys($o->getMemoryUsage()));
var_dump(array_keys($o->getCustomDbInfo()));
?>
--EXPECT--
NULL
NULL
bool(true)
int(3)
int(1)
int(4)
int(4)
bool(true)
bool(true)
bool(false)
bool(true)
bool(false)
int(4)
int(6)
int(0)
bool(true)
NULL
string(7) "8.8.8.8"
string(18) "<invalid-ip-bytes>"
simple: RuntimeException
search: RuntimeException
memorySearch: RuntimeException
getIpInfo: RuntimeException
batchSearch: NO EXCEPTION
func: RuntimeException
bool(true)
bool(true)
string(11) "vectorIndex"
array(2) {
  ["v4"]=>
  bool(true)
  ["v6"]=>
  bool(true)
}
array(7) {
  [0]=>
  string(12) "memory_usage"
  [1]=>
  string(11) "peak_memory"
  [2]=>
  string(11) "v4_io_count"
  [3]=>
  string(11) "v6_io_count"
  [4]=>
  string(9) "v4_loaded"
  [5]=>
  string(9) "v6_loaded"
  [6]=>
  string(12) "cache_policy"
}
array(3) {
  [0]=>
  string(11) "v4_io_count"
  [1]=>
  string(11) "v6_io_count"
  [2]=>
  string(14) "total_io_count"
}
array(4) {
  [0]=>
  string(7) "current"
  [1]=>
  string(4) "peak"
  [2]=>
  string(9) "v4_loaded"
  [3]=>
  string(9) "v6_loaded"
}
array(2) {
  [0]=>
  string(2) "v4"
  [1]=>
  string(2) "v6"
}
