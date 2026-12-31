dnl ip2region is enabled by default; use --disable-ip2region only to opt out.
PHP_ARG_ENABLE([ip2region],
  [whether to enable ip2region support],
  [AS_HELP_STRING([--enable-ip2region], [Enable ip2region support (XDB v3 IPv4/IPv6 lookup)])],
  [yes])

if test "$PHP_IP2REGION" != "no"; then
  AC_DEFINE([HAVE_IP2REGION], [1], [Whether ip2region support is enabled])
  PHP_NEW_EXTENSION([ip2region], [ip2region.c ip2region_xdb.c], [$ext_shared],, [-DZEND_ENABLE_STATIC_TSRMLS_CACHE=1])
fi
