--TEST--
ip2region: XDB downloader API (offline)
--SKIPIF--
<?php if (!extension_loaded('ip2region')) echo 'skip ip2region extension not loaded'; ?>
--FILE--
<?php
$dir = sys_get_temp_dir() . '/ip2region_dl_test_' . getmypid();
@mkdir($dir, 0777, true);
file_put_contents($dir . '/ip2region_v4.xdb', str_repeat('x', 9000));

$r = ip2regionDown('v4', $dir);
var_dump($r['version'], $r['downloaded'], $r['size'], basename($r['file']));

$r2 = ip2region_down('V4', $dir);
var_dump($r2['downloaded']);

$r3 = Ip2Region::down('4', $dir);
var_dump($r3['version'], $r3['downloaded']);

try {
    ip2regionDown('v5', $dir);
} catch (InvalidArgumentException $e) {
    echo "invalid ok\n";
}

@unlink($dir . '/ip2region_v4.xdb');
@rmdir($dir);
?>
--EXPECT--
string(2) "v4"
bool(false)
int(9000)
string(16) "ip2region_v4.xdb"
bool(false)
string(2) "v4"
bool(false)
invalid ok
