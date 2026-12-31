/*
 * ip2region_xdb.h - Pure C IPv4/IPv6 parser and XDB v3 search engine
 *
 * Based on zoujingli/ip2region v3.0.12 (Apache-2.0) and the official
 * lionsoul2014/ip2region XDB v3 format.
 */
#ifndef IP2REGION_XDB_H
#define IP2REGION_XDB_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

/* Open a UTF-8 encoded path on all platforms (uses _wfopen on Windows). */
FILE *ip2region_fopen(const char *path, const char *mode);

#define IP2REGION_VERSION          "1.0.0"
#define IP2REGION_HEADER_LEN       256
#define IP2REGION_VECTOR_COLS      256
#define IP2REGION_VECTOR_SIZE      8
#define IP2REGION_VECTOR_LEN       (IP2REGION_VECTOR_COLS * IP2REGION_VECTOR_COLS * IP2REGION_VECTOR_SIZE)
#define IP2REGION_STRUCTURE_20     2
#define IP2REGION_STRUCTURE_30     3
#define IP2REGION_POLICY_FILE      0
#define IP2REGION_POLICY_VECTOR    1
#define IP2REGION_POLICY_CONTENT   2

typedef struct _ip2region_header {
    uint16_t version;
    uint16_t index_policy;
    uint32_t created_at;
    uint32_t start_index_ptr;
    uint32_t end_index_ptr;
    uint16_t ip_version;
    uint16_t runtime_ptr_bytes;
} ip2region_header;

typedef struct _ip2region_db {
    int          loaded;
    int          policy;            /* IP2REGION_POLICY_* */
    int          ip_version;        /* 4 or 6 */
    int          runtime_ptr_bytes; /* 4 or 8 */
    char        *path;              /* malloc-owned */
    FILE        *fp;
    unsigned char *vector_index;    /* malloc-owned, IP2REGION_VECTOR_LEN */
    unsigned char *content;         /* malloc-owned, full file */
    size_t       size;
    ip2region_header header;
    uint64_t     io_count;
} ip2region_db;

/* Strictly equivalent to PHP filter_var(FILTER_VALIDATE_IP) + inet_pton().
 * Returns 4 or 6 on success (writing 4/16 bytes into out_bytes), 0 on failure. */
int ip2region_parse_ip(const char *s, size_t len, unsigned char out_bytes[16]);

/* INI-style header reader; returns 1 on success, 0 on failure. */
int ip2region_read_header_file(const char *path, ip2region_header *out);

/* Verify XDB compatibility. Returns NULL when valid, otherwise a malloc'd
 * error message equivalent to ip2region\xdb\Util::verifyFromFile(). */
char *ip2region_verify_file(const char *path);

/* Load a database according to policy; returns 1 on success, 0 on failure. */
int ip2region_db_open(ip2region_db *db, const char *path, int ip_version, int policy);
void ip2region_db_close(ip2region_db *db);

/* Search raw region string. Returns 1 on success (region is malloc'd NUL
 * terminated string, empty string when no match), 0 on I/O or format error. */
int ip2region_db_search(ip2region_db *db, const unsigned char *ip_bytes,
                        int ip_len, char **region, size_t *region_len);

/* Exact clone of upstream Ip2Region::simple() formatting rules. */
char *ip2region_format_simple(const char *region);

/* Split region by '|' into at most 4 fields (country/province/city/isp). */
void ip2region_split_region(const char *region, char *parts[4]);

/* Current working directory in UTF-8 (uses _wgetcwd on Windows). */
char *ip2region_current_dir_utf8(char *buf, size_t cap);

/* Default database path resolution: custom -> <cwd>/data -> env -> fallbacks.
 * Returns malloc'd path or NULL. */
char *ip2region_resolve_db_path(int ip_version, const char *custom_path);

#endif /* IP2REGION_XDB_H */
