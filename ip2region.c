/*
 * ip2region.c - PHP C extension for zoujingli/ip2region (XDB v3)
 *
 * Copyright 2022 The Ip2Region Authors (Apache-2.0)
 * PHP wrapper: Copyright (c) 2026 MIT License
 */
#ifdef HAVE_CONFIG_H
# include "config.h"
#endif

#include "php.h"
#include "php_ini.h"
#include "main/php_streams.h"
#include "ext/standard/basic_functions.h"
#include "ext/standard/info.h"
#include "ext/spl/spl_exceptions.h"
#include "Zend/zend_exceptions.h"
#include "php_ip2region.h"
#include "ip2region_xdb.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#if defined(_WIN32)
# include <windows.h>
# include <direct.h>
#endif

static int ip2region_stat_utf8(const char *path, zend_long *size, zend_long *mtime)
{
#if defined(_WIN32)
    int wlen = MultiByteToWideChar(CP_UTF8, 0, path, -1, NULL, 0);
    wchar_t *wpath;
    struct _stat st;
    int ok;
    if (wlen <= 0) return 0;
    wpath = (wchar_t *)malloc((size_t)wlen * sizeof(wchar_t));
    if (wpath == NULL) return 0;
    MultiByteToWideChar(CP_UTF8, 0, path, -1, wpath, wlen);
    ok = (_wstat(wpath, &st) == 0);
    free(wpath);
    if (ok) {
        *size = (zend_long)st.st_size;
        *mtime = (zend_long)st.st_mtime;
    }
    return ok;
#else
    struct stat st;
    if (stat(path, &st) != 0) return 0;
    *size = (zend_long)st.st_size;
    *mtime = (zend_long)st.st_mtime;
    return 1;
#endif
}

#define IP2REGION_ERR_INVALID_IP "\xE6\x97\xA0\xE6\x95\x88\xE7\x9A\x84IP\xE5\x9C\xB0\xE5\x9D\x80: "

/* Create <current working directory>/data on startup if it does not exist. */
static void ip2region_ensure_data_dir(void)
{
    char cwd[2048];
    char data_dir[2048];
    if (ip2region_current_dir_utf8(cwd, sizeof(cwd)) == NULL) return;
    if (strlen(cwd) + 6 >= sizeof(data_dir)) return;
    strcpy(data_dir, cwd);
    strcat(data_dir, "/data");
#if defined(_WIN32)
    {
        int wlen = MultiByteToWideChar(CP_UTF8, 0, data_dir, -1, NULL, 0);
        wchar_t *wpath;
        if (wlen <= 0) return;
        wpath = (wchar_t *)malloc((size_t)wlen * sizeof(wchar_t));
        if (wpath == NULL) return;
        MultiByteToWideChar(CP_UTF8, 0, data_dir, -1, wpath, wlen);
        {
            int j;
            for (j = 0; j < wlen; j++) {
                if (wpath[j] == L'/') wpath[j] = L'\\';
            }
        }
        (void)_wmkdir(wpath);
        free(wpath);
    }
#else
    (void)mkdir(data_dir, 0777);
#endif
}

/* UTF-8 path helpers used by the XDB downloader. */
static int ip2region_mkdir_utf8(const char *path)
{
#if defined(_WIN32)
    int wlen = MultiByteToWideChar(CP_UTF8, 0, path, -1, NULL, 0);
    wchar_t *wpath;
    int ok;
    int j;
    if (wlen <= 0) return 0;
    wpath = (wchar_t *)malloc((size_t)wlen * sizeof(wchar_t));
    if (wpath == NULL) return 0;
    MultiByteToWideChar(CP_UTF8, 0, path, -1, wpath, wlen);
    for (j = 0; j < wlen; j++) {
        if (wpath[j] == L'/') wpath[j] = L'\\';
    }
    ok = (_wmkdir(wpath) == 0 || errno == EEXIST);
    free(wpath);
    return ok;
#else
    return (mkdir(path, 0777) == 0 || errno == EEXIST);
#endif
}

static int ip2region_unlink_utf8(const char *path)
{
#if defined(_WIN32)
    int wlen = MultiByteToWideChar(CP_UTF8, 0, path, -1, NULL, 0);
    wchar_t *wpath;
    int ok;
    int j;
    if (wlen <= 0) return 0;
    wpath = (wchar_t *)malloc((size_t)wlen * sizeof(wchar_t));
    if (wpath == NULL) return 0;
    MultiByteToWideChar(CP_UTF8, 0, path, -1, wpath, wlen);
    for (j = 0; j < wlen; j++) {
        if (wpath[j] == L'/') wpath[j] = L'\\';
    }
    ok = (_wunlink(wpath) == 0);
    free(wpath);
    return ok;
#else
    return (unlink(path) == 0);
#endif
}

static int ip2region_rename_utf8(const char *from, const char *to)
{
#if defined(_WIN32)
    int wlen_from = MultiByteToWideChar(CP_UTF8, 0, from, -1, NULL, 0);
    int wlen_to = MultiByteToWideChar(CP_UTF8, 0, to, -1, NULL, 0);
    wchar_t *wfrom, *wto;
    int ok;
    int j;
    if (wlen_from <= 0 || wlen_to <= 0) return 0;
    wfrom = (wchar_t *)malloc((size_t)wlen_from * sizeof(wchar_t));
    wto = (wchar_t *)malloc((size_t)wlen_to * sizeof(wchar_t));
    if (wfrom == NULL || wto == NULL) {
        free(wfrom);
        free(wto);
        return 0;
    }
    MultiByteToWideChar(CP_UTF8, 0, from, -1, wfrom, wlen_from);
    MultiByteToWideChar(CP_UTF8, 0, to, -1, wto, wlen_to);
    for (j = 0; j < wlen_from; j++) { if (wfrom[j] == L'/') wfrom[j] = L'\\'; }
    for (j = 0; j < wlen_to; j++)   { if (wto[j] == L'/')   wto[j] = L'\\'; }
    ok = (_wrename(wfrom, wto) == 0);
    free(wfrom);
    free(wto);
    return ok;
#else
    return (rename(from, to) == 0);
#endif
}

/* ------------------------------------------------------------------------- */
/* module globals & persistent db cache                                       */
/* ------------------------------------------------------------------------- */

ZEND_DECLARE_MODULE_GLOBALS(ip2region)

typedef struct _ip2region_object {
    char *cache_policy;
    char *db_path_v4;
    char *db_path_v6;
    int   cached_idx[2];       /* -1 = uncached; 0 = IPv4, 1 = IPv6 */
    zend_object std;
} ip2region_object;

static zend_class_entry *ip2region_ce;
static zend_object_handlers ip2region_object_handlers;

static inline ip2region_object *ip2region_obj_from_zend(zend_object *obj)
{
    return (ip2region_object *)((char *)obj - XtOffsetOf(ip2region_object, std));
}

static zend_object *ip2region_fetch_object(zend_object *obj)
{
    return (zend_object *)ip2region_obj_from_zend(obj);
}

#define Z_IP2REGION_OBJ_P(zv) ip2region_obj_from_zend(Z_OBJ_P(zv))

static zend_object *ip2region_create_object(zend_class_entry *ce)
{
    ip2region_object *intern = ecalloc(1, sizeof(ip2region_object) + zend_object_properties_size(ce));
    zend_object_std_init(&intern->std, ce);
    object_properties_init(&intern->std, ce);
    intern->std.handlers = &ip2region_object_handlers;
    intern->cached_idx[0] = -1;
    intern->cached_idx[1] = -1;
    return &intern->std;
}

static void ip2region_free_object(zend_object *object)
{
    ip2region_object *intern = ip2region_obj_from_zend(object);
    if (intern->cache_policy) efree(intern->cache_policy);
    if (intern->db_path_v4) efree(intern->db_path_v4);
    if (intern->db_path_v6) efree(intern->db_path_v6);
    zend_object_std_dtor(object);
}

static int ip2region_policy_id(const char *policy)
{
    if (policy == NULL) return IP2REGION_POLICY_FILE;
    if (!strcasecmp(policy, "vectorIndex") || !strcasecmp(policy, "vector_index")) {
        return IP2REGION_POLICY_VECTOR;
    }
    if (!strcasecmp(policy, "content") || !strcasecmp(policy, "memory")) {
        return IP2REGION_POLICY_CONTENT;
    }
    return IP2REGION_POLICY_FILE;
}

static const char *ip2region_policy_name(int policy)
{
    switch (policy) {
        case IP2REGION_POLICY_VECTOR:  return "vectorIndex";
        case IP2REGION_POLICY_CONTENT: return "content";
        default:                       return "file";
    }
}

static ip2region_db *ip2region_cache_find(const char *path, int policy)
{
    ip2region_db *arr = (ip2region_db *)IP2REGION_G(dbs);
    int i;
    for (i = 0; i < IP2REGION_G(db_count); i++) {
        if (arr[i].policy == policy && arr[i].path != NULL && !strcmp(arr[i].path, path)) {
            return &arr[i];
        }
    }
    return NULL;
}

static ip2region_db *ip2region_acquire_db(int version, const char *custom,
                                          const char *policy)
{
    char *path;
    int pol;
    ip2region_db *db;
    ip2region_db *arr;
    int cap;

    path = ip2region_resolve_db_path(version, custom);
    if (path == NULL) {
        if (version == 6) {
            zend_throw_exception(spl_ce_RuntimeException,
                "ip2region: IPv6 database not found; place ip2region_v6.xdb in ./data", 0);
        } else {
            zend_throw_exception(spl_ce_RuntimeException,
                "ip2region: IPv4 database not found; place ip2region_v4.xdb in ./data", 0);
        }
        return NULL;
    }
    pol = ip2region_policy_id(policy);
    db = ip2region_cache_find(path, pol);
    if (db != NULL) {
        free(path);
        return db;
    }

    db = (ip2region_db *)pemalloc(sizeof(ip2region_db), 1);
    if (db == NULL) {
        free(path);
        zend_throw_exception(spl_ce_RuntimeException, "ip2region: out of memory", 0);
        return NULL;
    }
    if (!ip2region_db_open(db, path, version, pol)) {
        pefree(db, 1);
        zend_throw_exception_ex(spl_ce_RuntimeException, 0,
                                "ip2region: failed to open XDB file '%s'", path);
        free(path);
        return NULL;
    }
    free(path);

    if (IP2REGION_G(db_count) >= IP2REGION_G(db_cap)) {
        cap = IP2REGION_G(db_cap) ? IP2REGION_G(db_cap) * 2 : 4;
        arr = (ip2region_db *)perealloc(IP2REGION_G(dbs), sizeof(ip2region_db) * cap, 1);
        if (arr == NULL) {
            ip2region_db_close(db);
            pefree(db, 1);
            zend_throw_exception(spl_ce_RuntimeException, "ip2region: out of memory", 0);
            return NULL;
        }
        IP2REGION_G(dbs) = arr;
        IP2REGION_G(db_cap) = cap;
    }
    arr = (ip2region_db *)IP2REGION_G(dbs);
    arr[IP2REGION_G(db_count)++] = *db;
    pefree(db, 1);
    return &arr[IP2REGION_G(db_count) - 1];
}

/* Refresh any cached DB handles for a replaced XDB file, keeping array slots
 * stable so cached_idx / func_idx remain valid. */
static void ip2region_cache_refresh(const char *path)
{
    ip2region_db *arr = (ip2region_db *)IP2REGION_G(dbs);
    int i;
    for (i = 0; i < IP2REGION_G(db_count); i++) {
        if (arr[i].path != NULL && !strcmp(arr[i].path, path)) {
            int ver = arr[i].ip_version;
            int pol = arr[i].policy;
            char *saved = strdup(arr[i].path);
            ip2region_db_close(&arr[i]);
            if (saved != NULL) {
                (void)ip2region_db_open(&arr[i], saved, ver, pol);
                free(saved);
            }
        }
    }
}

/* ------------------------------------------------------------------------- */
/* core query helpers                                                         */
/* ------------------------------------------------------------------------- */

static int ip2region_parse_or_throw(zend_string *zstr, unsigned char out[16])
{
    int ver = ip2region_parse_ip(ZSTR_VAL(zstr), ZSTR_LEN(zstr), out);
    if (ver == 0) {
        zend_throw_exception_ex(spl_ce_RuntimeException, 0,
                                IP2REGION_ERR_INVALID_IP "%s", ZSTR_VAL(zstr));
        return 0;
    }
    return ver;
}

static char *ip2region_query(int version, const unsigned char *bytes, int len,
                             ip2region_object *obj, size_t *out_len)
{
    const char *policy = obj ? obj->cache_policy : "content";
    const char *custom = NULL;
    ip2region_db *db = NULL;
    int slot = (version == 4) ? 0 : 1;
    char *region = NULL;

    if (obj == NULL) {
        /* Procedural API (including hyperf / swoole resident workers):
         * reuse a persistent content-mode db index, avoiding both PHP object
         * construction and repeated ./data path resolution on every call. */
        int fidx = IP2REGION_G(func_idx)[slot];
        if (fidx >= 0 && fidx < IP2REGION_G(db_count)) {
            ip2region_db *arr = (ip2region_db *)IP2REGION_G(dbs);
            ip2region_db *cand = &arr[fidx];
            if (cand->ip_version == version &&
                cand->policy == IP2REGION_POLICY_CONTENT) {
                db = cand;
            }
        }
        if (db == NULL) {
            db = ip2region_acquire_db(version, NULL, policy);
            if (db != NULL) {
                IP2REGION_G(func_idx)[slot] =
                    (int)(db - (ip2region_db *)IP2REGION_G(dbs));
            }
        }
    } else {
        if (obj->cached_idx[slot] >= 0 &&
            obj->cached_idx[slot] < IP2REGION_G(db_count)) {
            ip2region_db *arr = (ip2region_db *)IP2REGION_G(dbs);
            ip2region_db *cand = &arr[obj->cached_idx[slot]];
            if (cand->ip_version == version &&
                cand->policy == ip2region_policy_id(policy)) {
                db = cand;
            }
        }
        if (db == NULL) {
            custom = (version == 4) ? obj->db_path_v4 : obj->db_path_v6;
            db = ip2region_acquire_db(version, custom, policy);
            if (db != NULL) {
                obj->cached_idx[slot] =
                    (int)(db - (ip2region_db *)IP2REGION_G(dbs));
            }
        }
    }
    if (db == NULL) return NULL;
    if (!ip2region_db_search(db, bytes, len, &region, out_len)) {
        zend_throw_exception(spl_ce_RuntimeException, "ip2region: XDB search failed", 0);
        return NULL;
    }
    return region;
}

static char *ip2region_query_string(zend_string *zstr, ip2region_object *obj, int *ver_out)
{
    unsigned char bytes[16];
    int ver = ip2region_parse_or_throw(zstr, bytes);
    char *region;
    if (ver == 0) return NULL;
    if (ver_out) *ver_out = ver;
    region = ip2region_query(ver, bytes, ver == 4 ? 4 : 16, obj, NULL);
    return region;
}

/* ------------------------------------------------------------------------- */
/* IP string formatting (RFC 5952, matches inet_ntop)                         */
/* ------------------------------------------------------------------------- */

static char *ip2region_bytes_to_string(const unsigned char *bytes, size_t len)
{
    char buf[64];
    char *p = buf;
    if (len == 4) {
        snprintf(buf, sizeof(buf), "%u.%u.%u.%u",
                 bytes[0], bytes[1], bytes[2], bytes[3]);
        return estrdup(buf);
    }
    if (len == 16) {
        int best_start = -1, best_len = 0;
        int cur_start = -1, cur_len = 0;
        int i;
        uint16_t g[8];
        uint32_t tail32;
        int zero_prefix = 1;

        /* PHP's inet_ntop renders IPv4-mapped/compatible addresses in dotted form. */
        for (i = 0; i < 10; i++) if (bytes[i] != 0) zero_prefix = 0;
        tail32 = ((uint32_t)bytes[12] << 24) | ((uint32_t)bytes[13] << 16)
               | ((uint32_t)bytes[14] << 8)  | (uint32_t)bytes[15];
        if (zero_prefix && bytes[10] == 0xff && bytes[11] == 0xff) {
            snprintf(buf, sizeof(buf), "::ffff:%u.%u.%u.%u",
                     bytes[12], bytes[13], bytes[14], bytes[15]);
            return estrdup(buf);
        }
        if (zero_prefix && bytes[10] == 0 && bytes[11] == 0 && tail32 > 0xFFFF) {
            snprintf(buf, sizeof(buf), "::%u.%u.%u.%u",
                     bytes[12], bytes[13], bytes[14], bytes[15]);
            return estrdup(buf);
        }

        for (i = 0; i < 8; i++) {
            g[i] = (uint16_t)(((uint16_t)bytes[i * 2] << 8) | bytes[i * 2 + 1]);
            if (g[i] == 0) {
                if (cur_start < 0) { cur_start = i; cur_len = 0; }
                cur_len++;
                if (cur_len > best_len) { best_len = cur_len; best_start = cur_start; }
            } else {
                cur_start = -1; cur_len = 0;
            }
        }
        if (best_len < 2) { best_start = -1; best_len = 0; }
        {
            int suppress_sep = 0;
            for (i = 0; i < 8; ) {
                if (i == best_start) {
                    *p++ = ':';
                    *p++ = ':';
                    i += best_len;
                    suppress_sep = 1;
                    continue;
                }
                if (!suppress_sep && p > buf) *p++ = ':';
                suppress_sep = 0;
                p += snprintf(p, sizeof(buf) - (size_t)(p - buf), "%x", (unsigned)g[i]);
                i++;
            }
        }
        *p = '\0';
        return estrdup(buf);
    }
    return estrdup("<invalid-ip-bytes>");
}

/* ------------------------------------------------------------------------- */
/* ZEND_METHOD definitions (arginfo is included AFTER all methods)            */
/* ------------------------------------------------------------------------- */

ZEND_METHOD(Ip2Region, __construct)
{
    zend_string *policy = NULL;
    zend_string *v4 = NULL;
    zend_string *v6 = NULL;
    ip2region_object *obj = Z_IP2REGION_OBJ_P(getThis());

    ZEND_PARSE_PARAMETERS_START(0, 3)
        Z_PARAM_OPTIONAL
        Z_PARAM_STR(policy)
        Z_PARAM_STR_OR_NULL(v4)
        Z_PARAM_STR_OR_NULL(v6)
    ZEND_PARSE_PARAMETERS_END();

    if (obj->cache_policy) efree(obj->cache_policy);
    obj->cache_policy = estrdup(policy ? ZSTR_VAL(policy) : "file");
    if (obj->db_path_v4) efree(obj->db_path_v4);
    obj->db_path_v4 = v4 ? estrndup(ZSTR_VAL(v4), ZSTR_LEN(v4)) : NULL;
    if (obj->db_path_v6) efree(obj->db_path_v6);
    obj->db_path_v6 = v6 ? estrndup(ZSTR_VAL(v6), ZSTR_LEN(v6)) : NULL;
}

ZEND_METHOD(Ip2Region, __destruct)
{
}

ZEND_METHOD(Ip2Region, simple)
{
    zend_string *zstr;
    char *region, *simple;
    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_STR(zstr)
    ZEND_PARSE_PARAMETERS_END();
    region = ip2region_query_string(zstr, Z_IP2REGION_OBJ_P(getThis()), NULL);
    if (region == NULL) RETURN_THROWS();
    simple = ip2region_format_simple(region);
    free(region);
    if (simple == NULL) { RETURN_NULL(); }
    RETVAL_STRING(simple);
    free(simple);
}

ZEND_METHOD(Ip2Region, search)
{
    zend_string *zstr;
    char *region;
    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_STR(zstr)
    ZEND_PARSE_PARAMETERS_END();
    region = ip2region_query_string(zstr, Z_IP2REGION_OBJ_P(getThis()), NULL);
    if (region == NULL) RETURN_THROWS();
    RETVAL_STRING(region);
    free(region);
}

ZEND_METHOD(Ip2Region, memorySearch)
{
    zend_string *zstr;
    char *region;
    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_STR(zstr)
    ZEND_PARSE_PARAMETERS_END();
    region = ip2region_query_string(zstr, Z_IP2REGION_OBJ_P(getThis()), NULL);
    if (region == NULL) RETURN_THROWS();
    array_init(return_value);
    add_assoc_long(return_value, "city_id", 0);
    add_assoc_string(return_value, "region", region);
    free(region);
}

ZEND_METHOD(Ip2Region, binarySearch)
{
    zim_Ip2Region_memorySearch(INTERNAL_FUNCTION_PARAM_PASSTHRU);
}

ZEND_METHOD(Ip2Region, btreeSearch)
{
    zim_Ip2Region_memorySearch(INTERNAL_FUNCTION_PARAM_PASSTHRU);
}

ZEND_METHOD(Ip2Region, searchIPv6)
{
    zend_string *zstr;
    unsigned char bytes[16];
    char *region;
    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_STR(zstr)
    ZEND_PARSE_PARAMETERS_END();
    if (ip2region_parse_ip(ZSTR_VAL(zstr), ZSTR_LEN(zstr), bytes) != 6) {
        zend_throw_exception_ex(spl_ce_RuntimeException, 0,
                                "\xE4\xB8\x8D\xE6\x98\xAF\xE6\x9C\x89\xE6\x95\x88\xE7\x9A\x84IPv6\xE5\x9C\xB0\xE5\x9D\x80: %s",
                                ZSTR_VAL(zstr));
        RETURN_THROWS();
    }
    region = ip2region_query(6, bytes, 16, Z_IP2REGION_OBJ_P(getThis()), NULL);
    if (region == NULL) RETURN_THROWS();
    RETVAL_STRING(region);
    free(region);
}

ZEND_METHOD(Ip2Region, searchByBytes)
{
    zend_string *zstr;
    char *region;
    int ver;
    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_STR(zstr)
    ZEND_PARSE_PARAMETERS_END();
    if (ZSTR_LEN(zstr) == 4) {
        ver = 4;
    } else if (ZSTR_LEN(zstr) == 16) {
        ver = 6;
    } else {
        zend_throw_exception(spl_ce_RuntimeException,
                             "ip2region: invalid ip address (4 or 16 bytes expected)", 0);
        RETURN_THROWS();
    }
    region = ip2region_query(ver, (const unsigned char *)ZSTR_VAL(zstr), ver == 4 ? 4 : 16,
                             Z_IP2REGION_OBJ_P(getThis()), NULL);
    if (region == NULL) RETURN_THROWS();
    RETVAL_STRING(region);
    free(region);
}

ZEND_METHOD(Ip2Region, getIpInfo)
{
    zend_string *zstr;
    char *region;
    char *parts[4];
    int ver = 0;
    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_STR(zstr)
    ZEND_PARSE_PARAMETERS_END();
    region = ip2region_query_string(zstr, Z_IP2REGION_OBJ_P(getThis()), &ver);
    if (region == NULL) RETURN_THROWS();
    ip2region_split_region(region, parts);
    array_init(return_value);
    add_assoc_string(return_value, "country",  parts[0]);
    add_assoc_string(return_value, "province", parts[1]);
    add_assoc_string(return_value, "city",     parts[2]);
    add_assoc_string(return_value, "isp",      parts[3]);
    add_assoc_str(return_value, "ip", zend_string_copy(zstr));
    add_assoc_string(return_value, "version", ver == 6 ? "v6" : "v4");
    add_assoc_string(return_value, "region", "");
    free(parts[0]); free(parts[1]); free(parts[2]); free(parts[3]);
    free(region);
}

ZEND_METHOD(Ip2Region, batchSearch)
{
    zval *ips;
    ip2region_object *obj = Z_IP2REGION_OBJ_P(getThis());
    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_ARRAY(ips)
    ZEND_PARSE_PARAMETERS_END();

    array_init(return_value);
    {
        zval *entry;
        ZEND_HASH_FOREACH_VAL(Z_ARRVAL_P(ips), entry) {
            zval ret;
            ZVAL_UNDEF(&ret);
            if (Z_TYPE_P(entry) == IS_STRING) {
                char *region;
                zend_string *zstr = Z_STR_P(entry);
                /* clear any pending exception from an earlier iteration */
                if (EG(exception)) zend_clear_exception();
                region = ip2region_query_string(zstr, obj, NULL);
                if (region != NULL) {
                    ZVAL_STRING(&ret, region);
                    free(region);
                } else {
                    zend_clear_exception();
                    ZVAL_EMPTY_STRING(&ret);
                }
            } else {
                ZVAL_EMPTY_STRING(&ret);
            }
            if (Z_TYPE_P(entry) == IS_STRING) {
                add_assoc_zval(return_value, Z_STRVAL_P(entry), &ret);
            } else if (Z_TYPE_P(entry) == IS_LONG) {
                add_index_zval(return_value, Z_LVAL_P(entry), &ret);
            } else {
                zval_ptr_dtor(&ret);
            }
        } ZEND_HASH_FOREACH_END();
    }
}

ZEND_METHOD(Ip2Region, getProtocolVersion)
{
    zend_string *zstr;
    unsigned char bytes[16];
    int ver;
    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_STR(zstr)
    ZEND_PARSE_PARAMETERS_END();
    ver = ip2region_parse_ip(ZSTR_VAL(zstr), ZSTR_LEN(zstr), bytes);
    RETURN_STRING(ver == 4 ? "v4" : (ver == 6 ? "v6" : "unknown"));
}

static ip2region_db *ip2region_cached_db_for(int version, ip2region_object *obj)
{
    ip2region_db *arr = (ip2region_db *)IP2REGION_G(dbs);
    int pol = ip2region_policy_id(obj->cache_policy);
    const char *custom = (version == 4) ? obj->db_path_v4 : obj->db_path_v6;
    char *path;
    ip2region_db *found = NULL;
    int i;

    path = ip2region_resolve_db_path(version, custom);
    if (path != NULL) {
        found = ip2region_cache_find(path, pol);
        free(path);
    }
    if (found != NULL) return found;
    for (i = 0; i < IP2REGION_G(db_count); i++) {
        if (arr[i].policy == pol && arr[i].ip_version == version) {
            return &arr[i];
        }
    }
    return NULL;
}

ZEND_METHOD(Ip2Region, getStats)
{
    ip2region_object *obj = Z_IP2REGION_OBJ_P(getThis());
    ip2region_db *v4 = ip2region_cached_db_for(4, obj);
    ip2region_db *v6 = ip2region_cached_db_for(6, obj);
    array_init(return_value);
    add_assoc_long(return_value, "memory_usage", (zend_long)zend_memory_usage(1));
    add_assoc_long(return_value, "peak_memory", (zend_long)zend_memory_peak_usage(1));
    add_assoc_long(return_value, "v4_io_count", v4 ? (zend_long)v4->io_count : 0);
    add_assoc_long(return_value, "v6_io_count", v6 ? (zend_long)v6->io_count : 0);
    add_assoc_bool(return_value, "v4_loaded", v4 != NULL);
    add_assoc_bool(return_value, "v6_loaded", v6 != NULL);
    add_assoc_string(return_value, "cache_policy", obj->cache_policy ? obj->cache_policy : "file");
}

ZEND_METHOD(Ip2Region, getIOCount)
{
    zend_long v4, v6;
    zim_Ip2Region_getStats(INTERNAL_FUNCTION_PARAM_PASSTHRU);
    {
        zval *zv;
        zv = zend_hash_str_find(Z_ARRVAL_P(return_value), "v4_io_count", sizeof("v4_io_count") - 1);
        v4 = zv ? zval_get_long(zv) : 0;
        zv = zend_hash_str_find(Z_ARRVAL_P(return_value), "v6_io_count", sizeof("v6_io_count") - 1);
        v6 = zv ? zval_get_long(zv) : 0;
    }
    zval_ptr_dtor(return_value);
    array_init(return_value);
    add_assoc_long(return_value, "v4_io_count", v4);
    add_assoc_long(return_value, "v6_io_count", v6);
    add_assoc_long(return_value, "total_io_count", v4 + v6);
}

ZEND_METHOD(Ip2Region, getMemoryUsage)
{
    zend_long mem = (zend_long)zend_memory_usage(1);
    zend_long peak = (zend_long)zend_memory_peak_usage(1);
    char cur[64], pk[64];
    const char *units[] = {"B", "KB", "MB", "GB", "TB"};
    int i;
    double d;
    ip2region_object *obj = Z_IP2REGION_OBJ_P(getThis());
    ip2region_db *arr = (ip2region_db *)IP2REGION_G(dbs);
    int v4 = 0, v6 = 0, k;

    d = (double)mem;
    for (i = 0; d > 1024 && i < 4; i++) d /= 1024.0;
    snprintf(cur, sizeof(cur), "%.2f %s", d, units[i]);
    d = (double)peak;
    for (i = 0; d > 1024 && i < 4; i++) d /= 1024.0;
    snprintf(pk, sizeof(pk), "%.2f %s", d, units[i]);

    for (k = 0; k < IP2REGION_G(db_count); k++) {
        if (arr[k].policy != ip2region_policy_id(obj->cache_policy)) continue;
        if (arr[k].ip_version == 4) v4 = 1;
        if (arr[k].ip_version == 6) v6 = 1;
    }
    array_init(return_value);
    add_assoc_string(return_value, "current", cur);
    add_assoc_string(return_value, "peak", pk);
    add_assoc_bool(return_value, "v4_loaded", v4);
    add_assoc_bool(return_value, "v6_loaded", v6);
}

ZEND_METHOD(Ip2Region, getDatabaseInfo)
{
    ip2region_object *obj = Z_IP2REGION_OBJ_P(getThis());
    char *v4p, *v6p;
    array_init(return_value);
    add_assoc_bool(return_value, "v4_loaded", obj->db_path_v4 != NULL);
    add_assoc_bool(return_value, "v6_loaded", obj->db_path_v6 != NULL);
    add_assoc_string(return_value, "cache_policy", obj->cache_policy ? obj->cache_policy : "file");
    if (obj->db_path_v4) add_assoc_string(return_value, "custom_v4_path", obj->db_path_v4);
    else add_assoc_null(return_value, "custom_v4_path");
    if (obj->db_path_v6) add_assoc_string(return_value, "custom_v6_path", obj->db_path_v6);
    else add_assoc_null(return_value, "custom_v6_path");
    v4p = ip2region_resolve_db_path(4, obj->db_path_v4);
    v6p = ip2region_resolve_db_path(6, obj->db_path_v6);
    if (v4p) { add_assoc_string(return_value, "v4_path", v4p); free(v4p); }
    else add_assoc_null(return_value, "v4_path");
    if (v6p) { add_assoc_string(return_value, "v6_path", v6p); free(v6p); }
    else add_assoc_null(return_value, "v6_path");
}

ZEND_METHOD(Ip2Region, getCustomDbInfo)
{
    ip2region_object *obj = Z_IP2REGION_OBJ_P(getThis());
    array_init(return_value);
    {
        const char *paths[2] = {obj->db_path_v4, obj->db_path_v6};
        const char *keys[2] = {"v4", "v6"};
        int i;
        for (i = 0; i < 2; i++) {
            zval entry;
            array_init(&entry);
            if (paths[i] != NULL) {
                zend_long fsize = 0, fmtime = 0;
                int exists = ip2region_stat_utf8(paths[i], &fsize, &fmtime);
                add_assoc_string(&entry, "path", paths[i]);
                add_assoc_bool(&entry, "exists", exists);
                if (exists) {
                    add_assoc_long(&entry, "size", fsize);
                    add_assoc_long(&entry, "modified", fmtime);
                } else {
                    add_assoc_null(&entry, "size");
                    add_assoc_null(&entry, "modified");
                }
            } else {
                add_assoc_null(&entry, "path");
                add_assoc_bool(&entry, "exists", 0);
                add_assoc_null(&entry, "size");
                add_assoc_null(&entry, "modified");
            }
            add_assoc_zval(return_value, keys[i], &entry);
        }
    }
}

ZEND_METHOD(Ip2Region, setCustomDbPaths)
{
    ip2region_object *obj = Z_IP2REGION_OBJ_P(getThis());
    zend_string *v4 = NULL, *v6 = NULL;
    ZEND_PARSE_PARAMETERS_START(0, 2)
        Z_PARAM_OPTIONAL
        Z_PARAM_STR_OR_NULL(v4)
        Z_PARAM_STR_OR_NULL(v6)
    ZEND_PARSE_PARAMETERS_END();
    if (obj->db_path_v4) efree(obj->db_path_v4);
    obj->db_path_v4 = v4 ? estrndup(ZSTR_VAL(v4), ZSTR_LEN(v4)) : NULL;
    if (obj->db_path_v6) efree(obj->db_path_v6);
    obj->db_path_v6 = v6 ? estrndup(ZSTR_VAL(v6), ZSTR_LEN(v6)) : NULL;
    obj->cached_idx[0] = -1;
    obj->cached_idx[1] = -1;
}

ZEND_METHOD(Ip2Region, isUsingCustomDb)
{
    ip2region_object *obj = Z_IP2REGION_OBJ_P(getThis());
    array_init(return_value);
    add_assoc_bool(return_value, "v4", obj->db_path_v4 != NULL);
    add_assoc_bool(return_value, "v6", obj->db_path_v6 != NULL);
}

ZEND_METHOD(Ip2Region, isIPv4Supported) { RETURN_TRUE; }
ZEND_METHOD(Ip2Region, isIPv6Supported) { RETURN_TRUE; }

/* ------------------------------------------------------------------------- */
/* procedural API                                                             */
/* ------------------------------------------------------------------------- */

PHP_FUNCTION(ip2region)
{
    zend_string *zstr, *method = NULL;
    char *region;

    ZEND_PARSE_PARAMETERS_START(1, 2)
        Z_PARAM_STR(zstr)
        Z_PARAM_OPTIONAL
        Z_PARAM_STR_OR_NULL(method)
    ZEND_PARSE_PARAMETERS_END();

    region = ip2region_query_string(zstr, NULL, NULL);
    if (region == NULL) RETURN_THROWS();

    /* Compatible with zoujingli/ip2region's global helper ip2region($ip, $method),
     * but runs entirely in C on the persistent content-mode fast path. */
    if (method != NULL &&
        !zend_string_equals_literal_ci(method, "simple")) {
        if (zend_string_equals_literal_ci(method, "search")) {
            RETVAL_STRING(region);
            free(region);
            return;
        }
        if (zend_string_equals_literal_ci(method, "memory") ||
            zend_string_equals_literal_ci(method, "binary") ||
            zend_string_equals_literal_ci(method, "btree")) {
            array_init(return_value);
            add_assoc_long(return_value, "city_id", 0);
            add_assoc_string(return_value, "region", region);
            free(region);
            return;
        }
    }
    {
        char *simple = ip2region_format_simple(region);
        free(region);
        if (simple == NULL) { RETURN_NULL(); }
        RETVAL_STRING(simple);
        free(simple);
    }
}

PHP_FUNCTION(ip2region_version)
{
    ZEND_PARSE_PARAMETERS_NONE();
    RETURN_STRING(IP2REGION_VERSION);
}

PHP_FUNCTION(ip2region_simple)
{
    zend_string *zstr;
    char *region, *simple;
    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_STR(zstr)
    ZEND_PARSE_PARAMETERS_END();
    region = ip2region_query_string(zstr, NULL, NULL);
    if (region == NULL) RETURN_THROWS();
    simple = ip2region_format_simple(region);
    free(region);
    if (simple == NULL) RETURN_NULL();
    RETVAL_STRING(simple);
    free(simple);
}

PHP_FUNCTION(ip2region_search)
{
    zend_string *zstr;
    char *region;
    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_STR(zstr)
    ZEND_PARSE_PARAMETERS_END();
    region = ip2region_query_string(zstr, NULL, NULL);
    if (region == NULL) RETURN_THROWS();
    RETVAL_STRING(region);
    free(region);
}

PHP_FUNCTION(ip2region_memory_search)
{
    zend_string *zstr;
    char *region;
    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_STR(zstr)
    ZEND_PARSE_PARAMETERS_END();
    region = ip2region_query_string(zstr, NULL, NULL);
    if (region == NULL) RETURN_THROWS();
    array_init(return_value);
    add_assoc_long(return_value, "city_id", 0);
    add_assoc_string(return_value, "region", region);
    free(region);
}

PHP_FUNCTION(ip2region_get_ip_info)
{
    zend_string *zstr;
    char *region, *parts[4];
    int ver = 0;
    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_STR(zstr)
    ZEND_PARSE_PARAMETERS_END();
    region = ip2region_query_string(zstr, NULL, &ver);
    if (region == NULL) RETURN_THROWS();
    ip2region_split_region(region, parts);
    array_init(return_value);
    add_assoc_string(return_value, "country",  parts[0]);
    add_assoc_string(return_value, "province", parts[1]);
    add_assoc_string(return_value, "city",     parts[2]);
    add_assoc_string(return_value, "isp",      parts[3]);
    add_assoc_str(return_value, "ip", zend_string_copy(zstr));
    add_assoc_string(return_value, "version", ver == 6 ? "v6" : "v4");
    add_assoc_string(return_value, "region", "");
    free(parts[0]); free(parts[1]); free(parts[2]); free(parts[3]);
    free(region);
}

PHP_FUNCTION(ip2region_batch_search)
{
    zval *ips;
    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_ARRAY(ips)
    ZEND_PARSE_PARAMETERS_END();
    array_init(return_value);
    {
        zval *entry;
        ZEND_HASH_FOREACH_VAL(Z_ARRVAL_P(ips), entry) {
            zval ret;
            ZVAL_UNDEF(&ret);
            if (Z_TYPE_P(entry) == IS_STRING) {
                char *region;
                if (EG(exception)) zend_clear_exception();
                region = ip2region_query_string(Z_STR_P(entry), NULL, NULL);
                if (region != NULL) {
                    ZVAL_STRING(&ret, region);
                    free(region);
                } else {
                    zend_clear_exception();
                    ZVAL_EMPTY_STRING(&ret);
                }
            } else {
                ZVAL_EMPTY_STRING(&ret);
            }
            if (Z_TYPE_P(entry) == IS_STRING) {
                add_assoc_zval(return_value, Z_STRVAL_P(entry), &ret);
            } else if (Z_TYPE_P(entry) == IS_LONG) {
                add_index_zval(return_value, Z_LVAL_P(entry), &ret);
            } else {
                zval_ptr_dtor(&ret);
            }
        } ZEND_HASH_FOREACH_END();
    }
}

PHP_FUNCTION(ip2region_search_by_bytes)
{
    zend_string *zstr;
    char *region;
    int ver;
    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_STR(zstr)
    ZEND_PARSE_PARAMETERS_END();
    if (ZSTR_LEN(zstr) == 4) ver = 4;
    else if (ZSTR_LEN(zstr) == 16) ver = 6;
    else {
        zend_throw_exception(spl_ce_RuntimeException,
                             "ip2region: invalid ip address (4 or 16 bytes expected)", 0);
        RETURN_THROWS();
    }
    region = ip2region_query(ver, (const unsigned char *)ZSTR_VAL(zstr), ver == 4 ? 4 : 16, NULL, NULL);
    if (region == NULL) RETURN_THROWS();
    RETVAL_STRING(region);
    free(region);
}

PHP_FUNCTION(ip2region_search_ipv6)
{
    zend_string *zstr;
    unsigned char bytes[16];
    char *region;
    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_STR(zstr)
    ZEND_PARSE_PARAMETERS_END();
    if (ip2region_parse_ip(ZSTR_VAL(zstr), ZSTR_LEN(zstr), bytes) != 6) {
        zend_throw_exception_ex(spl_ce_RuntimeException, 0,
                                "\xE4\xB8\x8D\xE6\x98\xAF\xE6\x9C\x89\xE6\x95\x88\xE7\x9A\x84IPv6\xE5\x9C\xB0\xE5\x9D\x80: %s",
                                ZSTR_VAL(zstr));
        RETURN_THROWS();
    }
    region = ip2region_query(6, bytes, 16, NULL, NULL);
    if (region == NULL) RETURN_THROWS();
    RETVAL_STRING(region);
    free(region);
}

PHP_FUNCTION(ip2region_is_ipv4)
{
    zend_string *zstr;
    unsigned char bytes[16];
    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_STR(zstr)
    ZEND_PARSE_PARAMETERS_END();
    RETURN_BOOL(ip2region_parse_ip(ZSTR_VAL(zstr), ZSTR_LEN(zstr), bytes) == 4);
}

PHP_FUNCTION(ip2region_is_ipv6)
{
    zend_string *zstr;
    unsigned char bytes[16];
    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_STR(zstr)
    ZEND_PARSE_PARAMETERS_END();
    RETURN_BOOL(ip2region_parse_ip(ZSTR_VAL(zstr), ZSTR_LEN(zstr), bytes) == 6);
}

PHP_FUNCTION(ip2region_get_ip_version)
{
    zend_string *zstr;
    unsigned char bytes[16];
    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_STR(zstr)
    ZEND_PARSE_PARAMETERS_END();
    RETURN_LONG(ip2region_parse_ip(ZSTR_VAL(zstr), ZSTR_LEN(zstr), bytes));
}

PHP_FUNCTION(ip2region_parse_ip)
{
    zend_string *zstr;
    unsigned char bytes[16];
    int ver;
    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_STR(zstr)
    ZEND_PARSE_PARAMETERS_END();
    ver = ip2region_parse_ip(ZSTR_VAL(zstr), ZSTR_LEN(zstr), bytes);
    if (ver == 0) RETURN_NULL();
    RETURN_STRINGL((const char *)bytes, ver == 4 ? 4 : 16);
}

PHP_FUNCTION(ip2region_ip_to_string)
{
    zend_string *zstr;
    char *s;
    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_STR(zstr)
    ZEND_PARSE_PARAMETERS_END();
    s = ip2region_bytes_to_string((const unsigned char *)ZSTR_VAL(zstr), ZSTR_LEN(zstr));
    RETVAL_STRING(s);
    efree(s);
}

PHP_FUNCTION(ip2region_verify)
{
    zend_string *zstr;
    char *err;
    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_STR(zstr)
    ZEND_PARSE_PARAMETERS_END();
    err = ip2region_verify_file(ZSTR_VAL(zstr));
    if (err == NULL) RETURN_NULL();
    RETVAL_STRING(err);
    free(err);
}

PHP_FUNCTION(ip2region_load_header)
{
    zend_string *zstr;
    ip2region_header h;
    ZEND_PARSE_PARAMETERS_START(1, 1)
        Z_PARAM_STR(zstr)
    ZEND_PARSE_PARAMETERS_END();
    if (!ip2region_read_header_file(ZSTR_VAL(zstr), &h)) RETURN_NULL();
    array_init(return_value);
    add_assoc_long(return_value, "version", h.version);
    add_assoc_long(return_value, "indexPolicy", h.index_policy);
    add_assoc_long(return_value, "createdAt", (zend_long)h.created_at);
    add_assoc_long(return_value, "startIndexPtr", (zend_long)h.start_index_ptr);
    add_assoc_long(return_value, "endIndexPtr", (zend_long)h.end_index_ptr);
    add_assoc_long(return_value, "ipVersion", h.ip_version);
    add_assoc_long(return_value, "runtimePtrBytes", h.runtime_ptr_bytes);
}

/* ------------------------------------------------------------------------- */
/* XDB downloader: ip2regionDown('v4'|'v6') / ip2region_down / Ip2Region::down */
/* ------------------------------------------------------------------------- */

#define IP2REGION_DOWNLOAD_BASE_DEFAULT "https://github.com/linjuchen/ip2region/releases/download"
#define IP2REGION_RELEASE_TAG_DEFAULT   "v1.1.0"

static char *ip2region_getenv_buf(const char *name, char *buf, size_t cap)
{
    zend_string *s = php_getenv(name, strlen(name));
    if (s == NULL) return NULL;
    if (ZSTR_LEN(s) >= cap) {
        zend_string_release(s);
        return NULL;
    }
    memcpy(buf, ZSTR_VAL(s), ZSTR_LEN(s) + 1);
    zend_string_release(s);
    return buf;
}

static int ip2region_download_version(zend_string *zstr, char ver_out[4])
{
    const char *s = ZSTR_VAL(zstr);
    size_t len = ZSTR_LEN(zstr);
    char buf[16];

    if (len == 0 || len >= sizeof(buf)) return 0;
    memcpy(buf, s, len);
    buf[len] = '\0';
    if (!strcasecmp(buf, "v4") || !strcasecmp(buf, "4") || !strcasecmp(buf, "ipv4")) {
        strcpy(ver_out, "v4");
        return 4;
    }
    if (!strcasecmp(buf, "v6") || !strcasecmp(buf, "6") || !strcasecmp(buf, "ipv6")) {
        strcpy(ver_out, "v6");
        return 6;
    }
    return 0;
}

static void ip2region_download_common(INTERNAL_FUNCTION_PARAMETERS)
{
    zend_string *version = NULL;
    zend_string *target_dir = NULL;
    zend_bool force = 0;
    char ver[4] = "v4";
    char filename[64];
    char dir[2048];
    char dest[2200];
    char tmp[2210];
    char url[1024] = {0};
    const char *base, *tag;
    char env_base[1024], env_tag[64];
    size_t base_len;
    zend_long existing_size = 0, existing_mtime = 0;
    zend_bool downloaded = 0;
    zend_long total = 0;
    php_stream *src = NULL, *dst = NULL;
    php_stream_context *ctx = NULL;
    zval opt;
    char buf[65536];
    ssize_t n;
    char *verify_err;

    ZEND_PARSE_PARAMETERS_START(0, 3)
        Z_PARAM_OPTIONAL
        Z_PARAM_STR(version)
        Z_PARAM_STR(target_dir)
        Z_PARAM_BOOL(force)
    ZEND_PARSE_PARAMETERS_END();

    if (version != NULL && !ip2region_download_version(version, ver)) {
        zend_throw_exception_ex(spl_ce_InvalidArgumentException, 0,
            "ip2region: invalid version '%s'; expected 'v4' or 'v6'", ZSTR_VAL(version));
        RETURN_THROWS();
    }
    snprintf(filename, sizeof(filename), "ip2region_%s.xdb", ver);

    if (target_dir != NULL) {
        if (ZSTR_LEN(target_dir) == 0 || ZSTR_LEN(target_dir) >= sizeof(dir)) {
            zend_throw_exception(spl_ce_InvalidArgumentException,
                "ip2region: targetDir is empty or too long", 0);
            RETURN_THROWS();
        }
        memcpy(dir, ZSTR_VAL(target_dir), ZSTR_LEN(target_dir));
        dir[ZSTR_LEN(target_dir)] = '\0';
        (void)ip2region_mkdir_utf8(dir);
    } else {
        char cwd[2048];
        if (ip2region_current_dir_utf8(cwd, sizeof(cwd)) == NULL ||
            snprintf(dir, sizeof(dir), "%s/data", cwd) >= (int)sizeof(dir)) {
            zend_throw_exception(spl_ce_RuntimeException,
                "ip2region: cannot resolve current working directory", 0);
            RETURN_THROWS();
        }
        (void)ip2region_mkdir_utf8(dir);
    }

    base_len = strlen(dir);
    while (base_len > 1 && (dir[base_len - 1] == '/' || dir[base_len - 1] == '\\')) {
        dir[--base_len] = '\0';
    }
    if (snprintf(dest, sizeof(dest), "%s/%s", dir, filename) >= (int)sizeof(dest)) {
        zend_throw_exception(spl_ce_RuntimeException, "ip2region: target path too long", 0);
        RETURN_THROWS();
    }
    if (snprintf(tmp, sizeof(tmp), "%s.tmp", dest) >= (int)sizeof(tmp)) {
        zend_throw_exception(spl_ce_RuntimeException, "ip2region: temporary path too long", 0);
        RETURN_THROWS();
    }

    base = ip2region_getenv_buf("IP2REGION_DOWNLOAD_BASE", env_base, sizeof(env_base));
    if (base == NULL || base[0] == '\0') base = IP2REGION_DOWNLOAD_BASE_DEFAULT;
    tag = ip2region_getenv_buf("IP2REGION_RELEASE_TAG", env_tag, sizeof(env_tag));
    if (tag == NULL || tag[0] == '\0') tag = IP2REGION_RELEASE_TAG_DEFAULT;
    {
        size_t blen = strlen(base);
        while (blen > 0 && base[blen - 1] == '/') blen--;
        if (snprintf(url, sizeof(url), "%.*s/%s/%s", (int)blen, base, tag, filename)
            >= (int)sizeof(url)) {
            zend_throw_exception(spl_ce_RuntimeException, "ip2region: download URL too long", 0);
            RETURN_THROWS();
        }
    }

    if (!force && ip2region_stat_utf8(dest, &existing_size, &existing_mtime) && existing_size > 0) {
        total = existing_size;
    } else {
        ctx = php_stream_context_alloc();
        if (ctx == NULL) {
            zend_throw_exception(spl_ce_RuntimeException, "ip2region: out of memory", 0);
            RETURN_THROWS();
        }
        ZVAL_LONG(&opt, 1);
        php_stream_context_set_option(ctx, "http", "follow_location", &opt);
        ZVAL_LONG(&opt, 60);
        php_stream_context_set_option(ctx, "http", "timeout", &opt);
        ZVAL_STRING(&opt, "php-ip2region/" IP2REGION_VERSION);
        php_stream_context_set_option(ctx, "http", "user_agent", &opt);
        zval_ptr_dtor(&opt);

        src = php_stream_open_wrapper_ex(url, "rb", 0, NULL, ctx);
        if (src == NULL) {
            zend_throw_exception_ex(spl_ce_RuntimeException, 0,
                "ip2region: failed to download '%s' (check allow_url_fopen / openssl / network)", url);
            RETURN_THROWS();
        }
        {
            zval *code = php_stream_context_get_option(ctx, "http", "response_code");
            if (code != NULL && Z_TYPE_P(code) == IS_LONG && Z_LVAL_P(code) >= 400) {
                long http_code = Z_LVAL_P(code);
                php_stream_close(src);
                zend_throw_exception_ex(spl_ce_RuntimeException, 0,
                    "ip2region: download '%s' returned HTTP %ld", url, http_code);
                RETURN_THROWS();
            }
        }

        dst = php_stream_open_wrapper_ex(tmp, "wb", 0, NULL, NULL);
        if (dst == NULL) {
            php_stream_close(src);
            (void)ip2region_unlink_utf8(tmp);
            zend_throw_exception_ex(spl_ce_RuntimeException, 0,
                "ip2region: cannot create '%s'", tmp);
            RETURN_THROWS();
        }

        while ((n = php_stream_read(src, buf, sizeof(buf))) > 0) {
            if (php_stream_write(dst, buf, (size_t)n) != n) {
                php_stream_close(src);
                php_stream_close(dst);
                (void)ip2region_unlink_utf8(tmp);
                zend_throw_exception_ex(spl_ce_RuntimeException, 0,
                    "ip2region: failed while writing '%s'", tmp);
                RETURN_THROWS();
            }
            total += (zend_long)n;
        }
        php_stream_close(src);
        php_stream_close(dst);
        src = NULL;
        dst = NULL;

        if (total < 8192) {
            (void)ip2region_unlink_utf8(tmp);
            zend_throw_exception_ex(spl_ce_RuntimeException, 0,
                "ip2region: downloaded '%s' is unexpectedly small (%ld bytes)", url, total);
            RETURN_THROWS();
        }
        verify_err = ip2region_verify_file(tmp);
        if (verify_err != NULL) {
            zend_throw_exception_ex(spl_ce_RuntimeException, 0,
                "ip2region: downloaded '%s' is not a valid XDB (%s)", url, verify_err);
            free(verify_err);
            (void)ip2region_unlink_utf8(tmp);
            RETURN_THROWS();
        }
        if (force) {
            (void)ip2region_unlink_utf8(dest);
        }
        if (!ip2region_rename_utf8(tmp, dest)) {
            (void)ip2region_unlink_utf8(tmp);
            zend_throw_exception_ex(spl_ce_RuntimeException, 0,
                "ip2region: cannot move '%s' to '%s'", tmp, dest);
            RETURN_THROWS();
        }
        ip2region_cache_refresh(dest);
        downloaded = 1;
    }

    array_init(return_value);
    add_assoc_string(return_value, "version", ver);
    add_assoc_string(return_value, "file", dest);
    add_assoc_string(return_value, "url", url[0] ? url : "");
    add_assoc_long(return_value, "size", total);
    add_assoc_bool(return_value, "downloaded", downloaded);
}

PHP_FUNCTION(ip2regionDown)
{
    ip2region_download_common(INTERNAL_FUNCTION_PARAM_PASSTHRU);
}

PHP_FUNCTION(ip2region_down)
{
    ip2region_download_common(INTERNAL_FUNCTION_PARAM_PASSTHRU);
}

ZEND_METHOD(Ip2Region, down)
{
    ip2region_download_common(INTERNAL_FUNCTION_PARAM_PASSTHRU);
}

/* ------------------------------------------------------------------------- */
/* arginfo & function tables                                                  */
/* ------------------------------------------------------------------------- */

#include "ip2region_arginfo.h"

static const zend_function_entry ip2region_class_methods[] = {
    ZEND_ME(Ip2Region, __construct, arginfo_class_Ip2Region___construct, ZEND_ACC_PUBLIC)
    ZEND_ME(Ip2Region, __destruct, arginfo_class_Ip2Region___destruct, ZEND_ACC_PUBLIC)
    ZEND_ME(Ip2Region, simple, arginfo_class_Ip2Region_simple, ZEND_ACC_PUBLIC)
    ZEND_ME(Ip2Region, search, arginfo_class_Ip2Region_search, ZEND_ACC_PUBLIC)
    ZEND_ME(Ip2Region, memorySearch, arginfo_class_Ip2Region_memorySearch, ZEND_ACC_PUBLIC)
    ZEND_ME(Ip2Region, binarySearch, arginfo_class_Ip2Region_binarySearch, ZEND_ACC_PUBLIC)
    ZEND_ME(Ip2Region, btreeSearch, arginfo_class_Ip2Region_btreeSearch, ZEND_ACC_PUBLIC)
    ZEND_ME(Ip2Region, searchIPv6, arginfo_class_Ip2Region_searchIPv6, ZEND_ACC_PUBLIC)
    ZEND_ME(Ip2Region, searchByBytes, arginfo_class_Ip2Region_searchByBytes, ZEND_ACC_PUBLIC)
    ZEND_ME(Ip2Region, getIpInfo, arginfo_class_Ip2Region_getIpInfo, ZEND_ACC_PUBLIC)
    ZEND_ME(Ip2Region, batchSearch, arginfo_class_Ip2Region_batchSearch, ZEND_ACC_PUBLIC)
    ZEND_ME(Ip2Region, getProtocolVersion, arginfo_class_Ip2Region_getProtocolVersion, ZEND_ACC_PUBLIC)
    ZEND_ME(Ip2Region, getStats, arginfo_class_Ip2Region_getStats, ZEND_ACC_PUBLIC)
    ZEND_ME(Ip2Region, getIOCount, arginfo_class_Ip2Region_getIOCount, ZEND_ACC_PUBLIC)
    ZEND_ME(Ip2Region, getMemoryUsage, arginfo_class_Ip2Region_getMemoryUsage, ZEND_ACC_PUBLIC)
    ZEND_ME(Ip2Region, getDatabaseInfo, arginfo_class_Ip2Region_getDatabaseInfo, ZEND_ACC_PUBLIC)
    ZEND_ME(Ip2Region, getCustomDbInfo, arginfo_class_Ip2Region_getCustomDbInfo, ZEND_ACC_PUBLIC)
    ZEND_ME(Ip2Region, setCustomDbPaths, arginfo_class_Ip2Region_setCustomDbPaths, ZEND_ACC_PUBLIC)
    ZEND_ME(Ip2Region, isUsingCustomDb, arginfo_class_Ip2Region_isUsingCustomDb, ZEND_ACC_PUBLIC)
    ZEND_ME(Ip2Region, isIPv4Supported, arginfo_class_Ip2Region_isIPv4Supported, ZEND_ACC_PUBLIC)
    ZEND_ME(Ip2Region, isIPv6Supported, arginfo_class_Ip2Region_isIPv6Supported, ZEND_ACC_PUBLIC)
    ZEND_ME(Ip2Region, down, arginfo_class_Ip2Region_down, ZEND_ACC_PUBLIC | ZEND_ACC_STATIC)
    PHP_FE_END
};

static const zend_function_entry ip2region_functions[] = {
    PHP_FE(ip2region, arginfo_ip2region)
    PHP_FE(ip2region_version, arginfo_ip2region_version)
    PHP_FE(ip2region_simple, arginfo_ip2region_simple)
    PHP_FE(ip2region_search, arginfo_ip2region_search)
    PHP_FE(ip2region_memory_search, arginfo_ip2region_memory_search)
    PHP_FE(ip2region_get_ip_info, arginfo_ip2region_get_ip_info)
    PHP_FE(ip2region_batch_search, arginfo_ip2region_batch_search)
    PHP_FE(ip2region_search_by_bytes, arginfo_ip2region_search_by_bytes)
    PHP_FE(ip2region_search_ipv6, arginfo_ip2region_search)
    PHP_FE(ip2region_is_ipv4, arginfo_ip2region_is_ipv4)
    PHP_FE(ip2region_is_ipv6, arginfo_ip2region_is_ipv6)
    PHP_FE(ip2region_get_ip_version, arginfo_ip2region_get_ip_version)
    PHP_FE(ip2region_parse_ip, arginfo_ip2region_parse_ip)
    PHP_FE(ip2region_ip_to_string, arginfo_ip2region_ip_to_string)
    PHP_FE(ip2region_verify, arginfo_ip2region_verify)
    PHP_FE(ip2region_load_header, arginfo_ip2region_load_header)
    PHP_FE(ip2regionDown, arginfo_ip2region_down)
    PHP_FE(ip2region_down, arginfo_ip2region_down)
    PHP_FE_END
};

/* ------------------------------------------------------------------------- */
/* module lifecycle                                                           */
/* ------------------------------------------------------------------------- */

PHP_GINIT_FUNCTION(ip2region)
{
#if defined(COMPILE_DL_IP2REGION) && defined(ZTS)
    ZEND_TSRMLS_CACHE_UPDATE();
#endif
    ip2region_globals->dbs = NULL;
    ip2region_globals->db_count = 0;
    ip2region_globals->db_cap = 0;
    ip2region_globals->func_idx[0] = -1;
    ip2region_globals->func_idx[1] = -1;
}

PHP_GSHUTDOWN_FUNCTION(ip2region)
{
    ip2region_db *arr = (ip2region_db *)ip2region_globals->dbs;
    int i;
    if (arr != NULL) {
        for (i = 0; i < ip2region_globals->db_count; i++) {
            ip2region_db_close(&arr[i]);
        }
        pefree(arr, 1);
    }
    ip2region_globals->dbs = NULL;
    ip2region_globals->db_count = 0;
    ip2region_globals->db_cap = 0;
    ip2region_globals->func_idx[0] = -1;
    ip2region_globals->func_idx[1] = -1;
}

PHP_MINIT_FUNCTION(ip2region)
{
    zend_class_entry ce;

    ip2region_ensure_data_dir();
    INIT_CLASS_ENTRY(ce, "Ip2Region", ip2region_class_methods);
    ce.create_object = ip2region_create_object;
    ip2region_ce = zend_register_internal_class(&ce);

    memcpy(&ip2region_object_handlers, zend_get_std_object_handlers(), sizeof(zend_object_handlers));
    ip2region_object_handlers.offset = XtOffsetOf(ip2region_object, std);
    ip2region_object_handlers.free_obj = ip2region_free_object;

    REGISTER_STRING_CONSTANT("IP2REGION_VERSION", IP2REGION_VERSION, CONST_CS | CONST_PERSISTENT);
    return SUCCESS;
}

PHP_MSHUTDOWN_FUNCTION(ip2region)
{
    return SUCCESS;
}

PHP_RINIT_FUNCTION(ip2region)
{
#if defined(COMPILE_DL_IP2REGION) && defined(ZTS)
    ZEND_TSRMLS_CACHE_UPDATE();
#endif
    return SUCCESS;
}

PHP_MINFO_FUNCTION(ip2region)
{
    char buf[64];
    php_info_print_table_start();
    php_info_print_table_row(2, "ip2region support", "enabled");
    php_info_print_table_row(2, "Version", IP2REGION_VERSION);
    php_info_print_table_row(2, "Upstream", "zoujingli/ip2region v3.0.12 (Apache-2.0)");
    php_info_print_table_row(2, "XDB format", "lionsoul2014/ip2region XDB v3");
    php_info_print_table_row(2, "Default policy", "file (new Ip2Region), content (procedural API)");
    {
        char cwd[2048] = {0};
        char data_dir[2048];
        if (ip2region_current_dir_utf8(cwd, sizeof(cwd)) != NULL &&
            snprintf(data_dir, sizeof(data_dir), "%s/data", cwd) < (int)sizeof(data_dir)) {
            php_info_print_table_row(2, "Data directory", data_dir);
        } else {
            php_info_print_table_row(2, "Data directory", "(unavailable)");
        }
    }
    snprintf(buf, sizeof(buf), "%d", IP2REGION_G(db_count));
    php_info_print_table_row(2, "Loaded databases", buf);
    php_info_print_table_end();
}

zend_module_entry ip2region_module_entry = {
    STANDARD_MODULE_HEADER,
    PHP_IP2REGION_EXTNAME,
    ip2region_functions,
    PHP_MINIT(ip2region),
    PHP_MSHUTDOWN(ip2region),
    PHP_RINIT(ip2region),
    NULL,
    PHP_MINFO(ip2region),
    PHP_IP2REGION_VERSION,
    PHP_MODULE_GLOBALS(ip2region),
    PHP_GINIT(ip2region),
    PHP_GSHUTDOWN(ip2region),
    NULL,
    STANDARD_MODULE_PROPERTIES_EX
};

#ifdef COMPILE_DL_IP2REGION
# ifdef ZTS
ZEND_TSRMLS_CACHE_DEFINE()
# endif
ZEND_GET_MODULE(ip2region)
#endif
