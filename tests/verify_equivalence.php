<?php
/**
 * Equivalence test: ext/ip2region (C) vs zoujingli/ip2region v3.0.12 (PHP).
 *
 * Run (after `composer require --dev zoujingli/ip2region` and downloading XDB via install.sh):
 *   php -d extension=ip2region tests/verify_equivalence.php
 */

error_reporting(E_ALL & ~E_DEPRECATED);
$root = dirname(__DIR__);
$autoload = $root . '/vendor/autoload.php';
if (! is_file($autoload)) {
    fwrite(STDERR, "Upstream library not found. Run: composer require --dev zoujingli/ip2region\n");
    exit(2);
}
require_once $autoload;
chdir($root); // default DB lookup is <cwd>/data

use ip2region\xdb\Searcher;
use ip2region\xdb\Util;

$db4     = $root . '/data/ip2region_v4.xdb';
$db6     = $root . '/data/ip2region_v6.xdb';
$db4_alt = $root . '/vendor/zoujingli/ip2region/db/ip2region_v4.xdb';
$db4_bak = is_file($db4_alt) ? $db4_alt : $db4;

$ext = new \Ip2Region('file', $db4, $db6);
$up4 = Searcher::newWithFileOnly(4, $db4);
$up6 = Searcher::newWithFileOnly(6, $db6);

$passed = 0;
$failed = 0;
$first_failures = [];

function check(string $label, $expected, $actual): void
{
    global $passed, $failed, $first_failures;
    if ($expected === $actual) {
        $passed++;
    } else {
        $failed++;
        if (count($first_failures) < 20) {
            $first_failures[] = sprintf("%s\n  expected: %s\n  actual:   %s",
                $label, var_export($expected, true), var_export($actual, true));
        }
    }
}

function up_simple(string $region): string
{
    $arr = explode('|', str_replace(['0|'], '|', $region));
    $last = array_pop($arr);
    if ($last === '内网IP') $last = '';
    return implode('', $arr) . (empty($last) ? '' : "【{$last}】");
}

function up_info(string $ip, string $region): array
{
    $parts = explode('|', $region);
    return [
        'country'  => $parts[0] ?? '',
        'province' => $parts[1] ?? '',
        'city'     => $parts[2] ?? '',
        'isp'      => $parts[3] ?? '',
        'ip'       => $ip,
        'version'  => Util::isIPv4($ip) ? 'v4' : 'v6',
        'region'   => '',
    ];
}

/* ------------------------------------------------------------------------- */
/* 1. IP parsing / validation equivalence                                     */
/* ------------------------------------------------------------------------- */

$ip_samples = [
    /* valid IPv4 */
    '0.0.0.0', '1.1.1.1', '8.8.8.8', '61.142.118.231', '114.114.114.114',
    '127.0.0.1', '169.254.1.1', '192.168.1.1', '172.16.0.1', '100.64.0.1',
    '223.255.255.255', '224.0.0.1', '240.0.0.1', '255.255.255.255',
    '10.0.0.1', '192.0.2.1', '198.51.100.1', '203.0.113.1',
    /* invalid IPv4 */
    '256.1.1.1', '01.2.3.4', '1.2.3', '1.2.3.4.5', '1.2.3.-1', '1.2.3.4 ',
    ' 1.2.3.4', '1.2.3..4', '.1.2.3.4', '1.2.3.4.', '1.2.3.4:80', 'a.b.c.d',
    '', '0', '1.2.3.4/24',
    /* valid IPv6 */
    '::', '::1', '2400:3200::1', '2400:3200:baba::1', '2001:4860:4860::8888',
    '2606:4700:4700::1111', '2001:db8::1', 'fe80::1', 'ff02::1',
    '2001:0db8:85a3:0000:0000:8a2e:0370:7334', '::ffff:192.168.1.1',
    '::ffff:8.8.8.8', '64:ff9b::808:808', 'ffff:ffff:ffff:ffff:ffff:ffff:ffff:ffff',
    '1:2:3:4:5:6:7:8', '1::8', '1::7:8', '1:2:3:4:5:6:7::',
    /* invalid IPv6 */
    '1:2:3:4:5:6:7', '1:2:3:4:5:6:7:8:9', '1::2::3', ':::',
    '1:2:3:4:5:6:7:8:', ':1:2:3:4:5:6:7:8', '12345::1', 'gggg::1',
    '::ffff:256.1.1.1', '::1:2:3:4:5:6:7:8:9', '2001:db8::1%eth0',
    '2001:db8::1/64', '::ffff:192.168.1', '1:2:3:4:5:6:1.2.3.4',
    '1:2:3:4:5:6:7:1.2.3.4', '::1.2.3.4.5',
];

foreach ($ip_samples as $ip) {
    $up_bytes = Util::parseIP($ip);
    $ex_bytes = ip2region_parse_ip($ip);
    check("parseIP($ip)", $up_bytes, $ex_bytes);
    check("isIPv4($ip)", Util::isIPv4($ip), ip2region_is_ipv4($ip));
    check("isIPv6($ip)", Util::isIPv6($ip), ip2region_is_ipv6($ip));
    check("getIPVersion($ip)", Util::getIPVersion($ip), ip2region_get_ip_version($ip));
    $expect_proto = Util::isIPv4($ip) ? 'v4' : (Util::isIPv6($ip) ? 'v6' : 'unknown');
    check("getProtocolVersion($ip)", $expect_proto, $ext->getProtocolVersion($ip));
    if ($up_bytes !== null) {
        check("ipToString(bytes:$ip)", Util::ipToString($up_bytes), ip2region_ip_to_string($ex_bytes));
    }
}

/* ------------------------------------------------------------------------- */
/* 2. Header / verify                                                         */
/* ------------------------------------------------------------------------- */

foreach ([$db4, $db6, $db4_bak] as $dbf) {
    $key = basename($dbf);
    check("loadHeader($key)", Util::loadHeaderFromFile($dbf), ip2region_load_header($dbf));
    check("verify($key)", Util::verifyFromFile($dbf), ip2region_verify($dbf));
}
check('verify(nonexistent)', Util::verifyFromFile('/nonexistent/file.xdb'), ip2region_verify('/nonexistent/file.xdb'));

/* ------------------------------------------------------------------------- */
/* 3. Search equivalence: fixed + random + boundaries, IPv4 & IPv6            */
/* ------------------------------------------------------------------------- */

$special_file = $root . '/vendor/zoujingli/ip2region/tests/special_addresses.php';
$special_ips = [];
if (is_file($special_file)) {
    $src = file_get_contents($special_file);
    if (preg_match_all("/^\s*'([0-9a-fA-F:.]+)'\s*=>/m", $src, $m)) {
        $special_ips = array_values(array_filter($m[1], fn($ip) => Util::isIPv4($ip)));
    }
}

$v4_ips = array_values(array_unique(array_merge(
    $special_ips,
    ['0.0.0.0', '0.0.0.1', '1.0.0.0', '126.255.255.255', '128.0.0.0',
     '191.255.255.255', '192.0.0.0', '223.255.255.255', '224.0.0.0',
     '239.255.255.255', '240.0.0.0', '255.255.255.254', '255.255.255.255',
     '8.8.8.8', '1.1.1.1', '114.114.114.114', '61.142.118.231',
     '192.168.1.1', '10.0.0.1', '127.0.0.1', '100.64.0.1', '172.16.0.1']
)));
for ($i = 0; $i < 1500; $i++) {
    $v4_ips[] = long2ip(random_int(0, 0xFFFFFFFF));
}

$v6_ips = [
    '::', '::1', '::2', 'ffff:ffff:ffff:ffff:ffff:ffff:ffff:ffff',
    '2000::', '2001:db8::', '2400:3200::1', '2400:3200:baba::1',
    '2001:4860:4860::8888', '2606:4700:4700::1111', 'fe80::1',
    'ff02::1', '::ffff:8.8.8.8', '64:ff9b::808:808',
];
for ($i = 0; $i < 1500; $i++) {
    $bytes = random_bytes(16);
    $v6_ips[] = inet_ntop($bytes);
}
$v6_ips = array_values(array_unique($v6_ips));

$all_ips = array_merge($v4_ips, $v6_ips);

function compare_query(string $ip, string $expected, \Ip2Region $ext, array $ctx): void
{
    $tag = $ctx['tag'];
    check("$tag search($ip)", $expected, $ext->search($ip));
    check("$tag simple($ip)", up_simple($expected), $ext->simple($ip));
    check("$tag memorySearch($ip)", ['city_id' => 0, 'region' => $expected], $ext->memorySearch($ip));
    check("$tag getIpInfo($ip)", up_info($ip, $expected), $ext->getIpInfo($ip));
    check("$tag ip2region_search($ip)", $expected, ip2region_search($ip));
    check("$tag ip2region_simple($ip)", up_simple($expected), ip2region_simple($ip));
    check("$tag ip2region_memory_search($ip)", ['city_id' => 0, 'region' => $expected], ip2region_memory_search($ip));
    check("$tag ip2region_get_ip_info($ip)", up_info($ip, $expected), ip2region_get_ip_info($ip));
    $bytes = Util::parseIP($ip);
    if ($bytes !== null) {
        check("$tag searchByBytes($ip)", $expected, $ext->searchByBytes($bytes));
        check("$tag ip2region_search_by_bytes($ip)", $expected, ip2region_search_by_bytes($bytes));
    }
}

/* file policy */
foreach ($v4_ips as $ip) {
    compare_query($ip, $up4->search($ip), $ext, ['tag' => 'file/v4']);
}
foreach ($v6_ips as $ip) {
    compare_query($ip, $up6->search($ip), $ext, ['tag' => 'file/v6']);
    check("file searchIPv6($ip)", $up6->search($ip), $ext->searchIPv6($ip));
    check("file ip2region_search_ipv6($ip)", $up6->search($ip), ip2region_search_ipv6($ip));
}

/* vectorIndex and content policies */
$vIndex4 = Util::loadVectorIndexFromFile($db4);
$vIndex6 = Util::loadVectorIndexFromFile($db6);
$up4v = Searcher::newWithVectorIndex(4, $db4, $vIndex4);
$up6v = Searcher::newWithVectorIndex(6, $db6, $vIndex6);
$extv = new \Ip2Region('vectorIndex', $db4, $db6);
$up4c = Searcher::newWithBuffer(4, Util::loadContentFromFile($db4));
$up6c = Searcher::newWithBuffer(6, Util::loadContentFromFile($db6));
$extc = new \Ip2Region('content', $db4, $db6);

$sample4 = array_slice($v4_ips, 0, 300);
$sample6 = array_slice($v6_ips, 0, 300);
foreach ($sample4 as $ip) {
    $expected = $up4v->search($ip);
    check("vectorIndex/v4 search($ip)", $expected, $extv->search($ip));
    check("vectorIndex/v4 vs content($ip)", $expected, $up4c->search($ip));
    check("content/v4 search($ip)", $expected, $extc->search($ip));
}
foreach ($sample6 as $ip) {
    $expected = $up6v->search($ip);
    check("vectorIndex/v6 search($ip)", $expected, $extv->search($ip));
    check("vectorIndex/v6 vs content($ip)", $expected, $up6c->search($ip));
    check("content/v6 search($ip)", $expected, $extc->search($ip));
}

/* batchSearch */
$batch4 = array_slice($v4_ips, 0, 200);
$expected_batch = [];
foreach ($batch4 as $ip) {
    $expected_batch[$ip] = $up4->search($ip);
}
check('batchSearch/v4', $expected_batch, $ext->batchSearch($batch4));
check('ip2region_batch_search/v4', $expected_batch, ip2region_batch_search($batch4));

/* alternate bundled v4 db */
$ext_alt = new \Ip2Region('file', $db4_bak, $db6);
$up4_alt = Searcher::newWithFileOnly(4, $db4_bak);
foreach (array_slice($v4_ips, 0, 200) as $ip) {
    $expected = $up4_alt->search($ip);
    check("bundled-v4 search($ip)", $expected, $ext_alt->search($ip));
    check("bundled-v4 simple($ip)", up_simple($expected), $ext_alt->simple($ip));
}

/* ------------------------------------------------------------------------- */
/* 4. Invalid IP exception behaviour                                          */
/* ------------------------------------------------------------------------- */

foreach (['not-an-ip', '256.1.1.1', '1::2::3', ''] as $bad) {
    foreach (['search', 'simple', 'memorySearch', 'getIpInfo'] as $m) {
        $threw = false;
        try { $ext->$m($bad); } catch (Throwable $e) { $threw = true; }
        check("exception method($bad)", true, $threw);
    }
    check("getProtocolVersion($bad)", 'unknown', $ext->getProtocolVersion($bad));
    $threw = false;
    try { ip2region_search($bad); } catch (Throwable $e) { $threw = true; }
    check("exception ip2region_search($bad)", true, $threw);
}

/* ------------------------------------------------------------------------- */
/* 5. Summary                                                                 */
/* ------------------------------------------------------------------------- */

printf("\nEquivalence results: %d passed, %d failed (total %d)\n", $passed, $failed, $passed + $failed);
if ($failed > 0) {
    echo "First failures:\n", implode("\n\n", $first_failures), "\n";
    exit(1);
}
echo "ALL EQUIVALENCE CHECKS PASSED\n";
