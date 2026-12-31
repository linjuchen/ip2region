/* arginfo for ip2region 1.1.0 - include AFTER all ZEND_METHOD definitions */

ZEND_BEGIN_ARG_INFO_EX(arginfo_ip2region, 0, 0, 1)
	ZEND_ARG_INFO(0, ip)
	ZEND_ARG_INFO(0, method)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_ip2region_version, 0, 0, IS_STRING, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_ip2region_simple, 0, 1, IS_STRING, 1)
	ZEND_ARG_TYPE_INFO(0, ip, IS_STRING, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_ip2region_search, 0, 1, IS_STRING, 0)
	ZEND_ARG_TYPE_INFO(0, ip, IS_STRING, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_ip2region_memory_search, 0, 1, IS_ARRAY, 0)
	ZEND_ARG_TYPE_INFO(0, ip, IS_STRING, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_ip2region_get_ip_info, 0, 1, IS_ARRAY, 1)
	ZEND_ARG_TYPE_INFO(0, ip, IS_STRING, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_ip2region_batch_search, 0, 1, IS_ARRAY, 0)
	ZEND_ARG_TYPE_INFO(0, ips, IS_ARRAY, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_ip2region_search_by_bytes, 0, 1, IS_STRING, 0)
	ZEND_ARG_TYPE_INFO(0, ipBytes, IS_STRING, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_ip2region_is_ipv4, 0, 1, _IS_BOOL, 0)
	ZEND_ARG_TYPE_INFO(0, ip, IS_STRING, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_ip2region_is_ipv6, 0, 1, _IS_BOOL, 0)
	ZEND_ARG_TYPE_INFO(0, ip, IS_STRING, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_ip2region_get_ip_version, 0, 1, IS_LONG, 0)
	ZEND_ARG_TYPE_INFO(0, ip, IS_STRING, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_ip2region_parse_ip, 0, 1, IS_STRING, 1)
	ZEND_ARG_TYPE_INFO(0, ip, IS_STRING, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_ip2region_ip_to_string, 0, 1, IS_STRING, 0)
	ZEND_ARG_TYPE_INFO(0, ipBytes, IS_STRING, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_ip2region_verify, 0, 1, IS_STRING, 1)
	ZEND_ARG_TYPE_INFO(0, dbFile, IS_STRING, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_ip2region_load_header, 0, 1, IS_ARRAY, 1)
	ZEND_ARG_TYPE_INFO(0, dbFile, IS_STRING, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_INFO_EX(arginfo_ip2region_ctor, 0, 0, 0)
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, cachePolicy, IS_STRING, 0, "\"file\"")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, dbPathV4, IS_STRING, 1, "null")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, dbPathV6, IS_STRING, 1, "null")
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_INFO_EX(arginfo_ip2region_set_custom_db_paths, 0, 0, 0)
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, v4Path, IS_STRING, 1, "null")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, v6Path, IS_STRING, 1, "null")
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_ip2region_no_args_array, 0, 0, IS_ARRAY, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_ip2region_no_args_bool, 0, 0, _IS_BOOL, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_INFO_EX(arginfo_ip2region_no_args_void, 0, 0, 0)
ZEND_END_ARG_INFO()

ZEND_BEGIN_ARG_WITH_RETURN_TYPE_INFO_EX(arginfo_ip2region_down, 0, 0, IS_ARRAY, 0)
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, version, IS_STRING, 0, "\"v4\"")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, targetDir, IS_STRING, 1, "null")
	ZEND_ARG_TYPE_INFO_WITH_DEFAULT_VALUE(0, force, _IS_BOOL, 0, "false")
ZEND_END_ARG_INFO()

#define arginfo_class_Ip2Region___construct       arginfo_ip2region_ctor
#define arginfo_class_Ip2Region___destruct        arginfo_ip2region_no_args_void
#define arginfo_class_Ip2Region_simple            arginfo_ip2region_simple
#define arginfo_class_Ip2Region_search            arginfo_ip2region_search
#define arginfo_class_Ip2Region_searchIPv6        arginfo_ip2region_search
#define arginfo_class_Ip2Region_searchByBytes     arginfo_ip2region_search_by_bytes
#define arginfo_class_Ip2Region_memorySearch      arginfo_ip2region_memory_search
#define arginfo_class_Ip2Region_binarySearch      arginfo_ip2region_memory_search
#define arginfo_class_Ip2Region_btreeSearch       arginfo_ip2region_memory_search
#define arginfo_class_Ip2Region_getIpInfo         arginfo_ip2region_get_ip_info
#define arginfo_class_Ip2Region_batchSearch       arginfo_ip2region_batch_search
#define arginfo_class_Ip2Region_getProtocolVersion arginfo_ip2region_search
#define arginfo_class_Ip2Region_getStats          arginfo_ip2region_no_args_array
#define arginfo_class_Ip2Region_getIOCount        arginfo_ip2region_no_args_array
#define arginfo_class_Ip2Region_getMemoryUsage    arginfo_ip2region_no_args_array
#define arginfo_class_Ip2Region_getDatabaseInfo   arginfo_ip2region_no_args_array
#define arginfo_class_Ip2Region_getCustomDbInfo   arginfo_ip2region_no_args_array
#define arginfo_class_Ip2Region_setCustomDbPaths  arginfo_ip2region_set_custom_db_paths
#define arginfo_class_Ip2Region_isUsingCustomDb   arginfo_ip2region_no_args_array
#define arginfo_class_Ip2Region_isIPv4Supported   arginfo_ip2region_no_args_bool
#define arginfo_class_Ip2Region_isIPv6Supported   arginfo_ip2region_no_args_bool
#define arginfo_class_Ip2Region_down              arginfo_ip2region_down
