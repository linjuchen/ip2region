/*
 * php_ip2region.h - PHP ip2region extension header
 */
#ifndef PHP_IP2REGION_H
#define PHP_IP2REGION_H

extern zend_module_entry ip2region_module_entry;
#define phpext_ip2region_ptr &ip2region_module_entry

#define PHP_IP2REGION_EXTNAME  "ip2region"
#define PHP_IP2REGION_VERSION  "1.1.0"

#ifdef PHP_WIN32
# define PHP_IP2REGION_API __declspec(dllexport)
#elif defined(__GNUC__) && __GNUC__ >= 4
# define PHP_IP2REGION_API __attribute__((visibility("default")))
#else
# define PHP_IP2REGION_API
#endif

#ifdef ZTS
#include "TSRM.h"
#endif

PHP_MINIT_FUNCTION(ip2region);
PHP_MSHUTDOWN_FUNCTION(ip2region);
PHP_RINIT_FUNCTION(ip2region);
PHP_MINFO_FUNCTION(ip2region);

PHP_FUNCTION(ip2region);
PHP_FUNCTION(ip2region_version);
PHP_FUNCTION(ip2region_simple);
PHP_FUNCTION(ip2region_search);
PHP_FUNCTION(ip2region_memory_search);
PHP_FUNCTION(ip2region_get_ip_info);
PHP_FUNCTION(ip2region_batch_search);
PHP_FUNCTION(ip2region_search_by_bytes);
PHP_FUNCTION(ip2region_search_ipv6);
PHP_FUNCTION(ip2region_is_ipv4);
PHP_FUNCTION(ip2region_is_ipv6);
PHP_FUNCTION(ip2region_get_ip_version);
PHP_FUNCTION(ip2region_parse_ip);
PHP_FUNCTION(ip2region_ip_to_string);
PHP_FUNCTION(ip2region_verify);
PHP_FUNCTION(ip2region_load_header);
PHP_FUNCTION(ip2regionDown);
PHP_FUNCTION(ip2region_down);

ZEND_BEGIN_MODULE_GLOBALS(ip2region)
    void *dbs;              /* ip2region_db* dynamic array (persistent) */
    int   db_count;
    int   db_cap;
    int   func_idx[2];      /* fast path for procedural API: IPv4 / IPv6 content db index */
ZEND_END_MODULE_GLOBALS(ip2region)

ZEND_EXTERN_MODULE_GLOBALS(ip2region)
#define IP2REGION_G(v) ZEND_MODULE_GLOBALS_ACCESSOR(ip2region, v)

#if defined(ZTS) && defined(COMPILE_DL_IP2REGION)
ZEND_TSRMLS_CACHE_EXTERN()
#endif

#endif /* PHP_IP2REGION_H */
