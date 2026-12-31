/*
 * ip2region_xdb.c - Pure C IPv4/IPv6 parser and XDB v3 search engine
 *
 * Copyright 2022 The Ip2Region Authors (Apache-2.0)
 * Ported to C for the ip2region PHP extension, matching zoujingli/ip2region
 * v3.0.12 semantics.
 */
#include "ip2region_xdb.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#if defined(_MSC_VER)
# include <direct.h>
# include <windows.h>
#else
# include <unistd.h>
#endif

char *ip2region_current_dir_utf8(char *buf, size_t cap)
{
#if defined(_WIN32)
    wchar_t *wbuf;
    int n;
    if (cap < 2) return NULL;
    wbuf = (wchar_t *)malloc(cap * sizeof(wchar_t));
    if (wbuf == NULL) return NULL;
    if (_wgetcwd(wbuf, (int)cap) == NULL) {
        free(wbuf);
        return NULL;
    }
    n = WideCharToMultiByte(CP_UTF8, 0, wbuf, -1, buf, (int)cap, NULL, NULL);
    free(wbuf);
    return n > 0 ? buf : NULL;
#else
    return getcwd(buf, cap);
#endif
}

static const char *ip2region_getenv_utf8(const char *name, char *buf, size_t cap)
{
#if defined(_WIN32)
    int nlen = MultiByteToWideChar(CP_UTF8, 0, name, -1, NULL, 0);
    wchar_t *wname;
    const wchar_t *wval;
    int n;
    if (nlen <= 0) return NULL;
    wname = (wchar_t *)malloc((size_t)nlen * sizeof(wchar_t));
    if (wname == NULL) return NULL;
    MultiByteToWideChar(CP_UTF8, 0, name, -1, wname, nlen);
    wval = _wgetenv(wname);
    free(wname);
    if (wval == NULL) return NULL;
    n = WideCharToMultiByte(CP_UTF8, 0, wval, -1, buf, (int)cap, NULL, NULL);
    return n > 0 ? buf : NULL;
#else
    const char *v = getenv(name);
    if (v == NULL || strlen(v) >= cap) return NULL;
    memcpy(buf, v, strlen(v) + 1);
    return buf;
#endif
}

static char *_strdup_safe(const char *s);

FILE *ip2region_fopen(const char *path, const char *mode)
{
#if defined(_WIN32)
    int wlen, mlen;
    wchar_t *wpath;
    wchar_t wmode[16];
    FILE *fp;
    if (path == NULL || mode == NULL) return NULL;
    wlen = MultiByteToWideChar(CP_UTF8, 0, path, -1, NULL, 0);
    mlen = MultiByteToWideChar(CP_UTF8, 0, mode, -1, NULL, 0);
    if (wlen <= 0 || mlen <= 0 || mlen > 16) return NULL;
    wpath = (wchar_t *)malloc((size_t)wlen * sizeof(wchar_t));
    if (wpath == NULL) return NULL;
    MultiByteToWideChar(CP_UTF8, 0, path, -1, wpath, wlen);
    MultiByteToWideChar(CP_UTF8, 0, mode, -1, wmode, mlen);
    fp = _wfopen(wpath, wmode);
    free(wpath);
    return fp;
#else
    return fopen(path, mode);
#endif
}

/* ------------------------------------------------------------------------- */
/* little-endian scalar helpers                                               */
/* ------------------------------------------------------------------------- */

static uint16_t le16(const unsigned char *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t le32(const unsigned char *p)
{
    return (uint32_t)p[0]
         | ((uint32_t)p[1] << 8)
         | ((uint32_t)p[2] << 16)
         | ((uint32_t)p[3] << 24);
}

/* ------------------------------------------------------------------------- */
/* IP parsing: equivalent to PHP filter_var(FILTER_VALIDATE_IP) + inet_pton    */
/* ------------------------------------------------------------------------- */

static int parse_ipv4(const char *s, size_t len, unsigned char out[4])
{
    size_t i = 0, part;
    for (part = 0; part < 4; part++) {
        size_t start = i, digits = 0;
        int val = 0;
        while (i < len && s[i] != '.') {
            char c = s[i];
            if (c < '0' || c > '9' || ++digits > 3) {
                return 0;
            }
            val = val * 10 + (c - '0');
            i++;
        }
        if (digits == 0 || val > 255) {
            return 0;
        }
        /* FILTER_VALIDATE_IP rejects leading zeros such as 01.2.3.4 */
        if (digits > 1 && s[start] == '0') {
            return 0;
        }
        out[part] = (unsigned char)val;
        if (part < 3) {
            if (i >= len || s[i] != '.') {
                return 0;
            }
            i++;
        }
    }
    return i == len ? 4 : 0;
}

static int hex_val(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

/* Parse a run of 1..4 hex digits into a 16-bit group; returns 1 on success. */
static int parse_hex_group(const char *s, size_t len, uint16_t *out)
{
    size_t i;
    int v = 0;
    if (len == 0 || len > 4) {
        return 0;
    }
    for (i = 0; i < len; i++) {
        int d = hex_val(s[i]);
        if (d < 0) {
            return 0;
        }
        v = (v << 4) | d;
    }
    *out = (uint16_t)v;
    return 1;
}

/* Parse up to max_groups hex groups separated by single ':' */
static int parse_hex_groups(const char *s, size_t len, uint16_t *groups, int *count)
{
    size_t i = 0;
    *count = 0;
    while (i < len) {
        size_t start = i;
        uint16_t g;
        if (*count >= 8) {
            return 0;
        }
        while (i < len && s[i] != ':') {
            i++;
        }
        if (!parse_hex_group(s + start, i - start, &g)) {
            return 0;
        }
        groups[(*count)++] = g;
        if (i < len) {
            i++; /* skip ':' */
            if (i >= len) {
                return 0; /* trailing single ':' */
            }
        }
    }
    return 1;
}

static int parse_ipv6(const char *s, size_t len, unsigned char out[16])
{
    unsigned char v4_tail[4];
    int has_v4 = 0;
    size_t body_len = len;
    const char *body = s;
    const char *dc = NULL;
    size_t dc_pos = 0;
    size_t i;
    uint16_t head[8], tail[8];
    int n_head = 0, n_tail = 0, total, zeros, k;
    unsigned char bytes[16];

    if (len < 2 || len > 45) {
        return 0;
    }

    /* Trailing dotted IPv4 part occupies the last two 16-bit groups. */
    if (memchr(s, '.', len) != NULL) {
        const char *last_colon = NULL;
        for (i = 0; i < len; i++) {
            if (s[i] == ':') last_colon = s + i;
        }
        if (last_colon == NULL) {
            return 0;
        }
        body_len = (size_t)(last_colon - s);
        if (!parse_ipv4(last_colon + 1, len - (body_len + 1), v4_tail)) {
            return 0;
        }
        has_v4 = 1;
        /* body excludes the trailing ':' before the IPv4 part */
    }

    /* Locate at most one "::" */
    for (i = 0; i + 1 < body_len; i++) {
        if (body[i] == ':' && body[i + 1] == ':') {
            if (dc != NULL) return 0;
            dc = body + i;
            dc_pos = i;
            i++; /* skip second ':' */
        }
    }

    memset(head, 0, sizeof(head));
    memset(tail, 0, sizeof(tail));

    if (dc == NULL) {
        if (!parse_hex_groups(body, body_len, head, &n_head)) {
            return 0;
        }
        total = n_head + (has_v4 ? 2 : 0);
        if (total != 8) {
            return 0;
        }
        zeros = 0;
    } else {
        if (dc_pos > 0) {
            /* head excludes the ':' of "::" */
            if (!parse_hex_groups(body, dc_pos, head, &n_head)) {
                return 0;
            }
        }
        {
            size_t tail_start = dc_pos + 2;
            if (tail_start < body_len) {
                if (!parse_hex_groups(body + tail_start, body_len - tail_start, tail, &n_tail)) {
                    return 0;
                }
            }
        }
        total = n_head + n_tail + (has_v4 ? 2 : 0);
        if (total >= 8) {
            return 0; /* "::" must compress at least one group */
        }
        zeros = 8 - total;
    }

    k = 0;
    for (i = 0; i < (size_t)n_head; i++) {
        bytes[k++] = (unsigned char)(head[i] >> 8);
        bytes[k++] = (unsigned char)(head[i] & 0xFF);
    }
    for (i = 0; i < (size_t)zeros; i++) {
        bytes[k++] = 0;
        bytes[k++] = 0;
    }
    for (i = 0; i < (size_t)n_tail; i++) {
        bytes[k++] = (unsigned char)(tail[i] >> 8);
        bytes[k++] = (unsigned char)(tail[i] & 0xFF);
    }
    if (has_v4) {
        memcpy(bytes + k, v4_tail, 4);
        k += 4;
    }
    if (k != 16) {
        return 0;
    }
    memcpy(out, bytes, 16);
    return 6;
}

int ip2region_parse_ip(const char *s, size_t len, unsigned char out_bytes[16])
{
    if (s == NULL || len == 0) {
        return 0;
    }
    if (memchr(s, ':', len) == NULL) {
        return parse_ipv4(s, len, out_bytes);
    }
    return parse_ipv6(s, len, out_bytes);
}

/* ------------------------------------------------------------------------- */
/* XDB header / verification                                                  */
/* ------------------------------------------------------------------------- */

static int read_header(FILE *fp, ip2region_header *out)
{
    unsigned char buff[IP2REGION_HEADER_LEN];
    if (fseek(fp, 0, SEEK_SET) != 0) {
        return 0;
    }
    if (fread(buff, 1, IP2REGION_HEADER_LEN, fp) != IP2REGION_HEADER_LEN) {
        return 0;
    }
    out->version         = le16(buff + 0);
    out->index_policy    = le16(buff + 2);
    out->created_at      = le32(buff + 4);
    out->start_index_ptr = le32(buff + 8);
    out->end_index_ptr   = le32(buff + 12);
    out->ip_version      = le16(buff + 16);
    out->runtime_ptr_bytes = le16(buff + 18);
    return 1;
}

int ip2region_read_header_file(const char *path, ip2region_header *out)
{
    FILE *fp;
    int ok;
    if (path == NULL || out == NULL) {
        return 0;
    }
    fp = ip2region_fopen(path, "rb");
    if (fp == NULL) {
        return 0;
    }
    ok = read_header(fp, out);
    fclose(fp);
    return ok;
}

char *ip2region_verify_file(const char *path)
{
    FILE *fp;
    ip2region_header h;
    long fsize;
    int ptr_bytes;
    uint64_t max_ptr;
    char msg[160];

    /* Upstream Util::verifyFromFile() returns null if fopen fails. */
    if (path == NULL || (fp = ip2region_fopen(path, "rb")) == NULL) {
        return NULL;
    }
    if (!read_header(fp, &h)) {
        fclose(fp);
        return _strdup_safe("failed to load the header");
    }
    if (h.version == IP2REGION_STRUCTURE_20) {
        ptr_bytes = 4;
    } else if (h.version == IP2REGION_STRUCTURE_30) {
        ptr_bytes = (int)h.runtime_ptr_bytes;
    } else {
        snprintf(msg, sizeof(msg), "invalid structure version `%u`", (unsigned)h.version);
        fclose(fp);
        return _strdup_safe(msg);
    }
    if (fseek(fp, 0, SEEK_END) != 0 || (fsize = ftell(fp)) < 0) {
        fclose(fp);
        return _strdup_safe("failed to stat the xdb file");
    }
    fclose(fp);

    max_ptr = (ptr_bytes >= 8) ? UINT64_MAX : (((uint64_t)1 << (ptr_bytes * 8)) - 1);
    if ((uint64_t)fsize > max_ptr) {
        snprintf(msg, sizeof(msg), "xdb file exceeds the maximum supported bytes: %llu",
                 (unsigned long long)max_ptr);
        return _strdup_safe(msg);
    }
    return NULL;
}

/* ------------------------------------------------------------------------- */
/* database lifecycle                                                         */
/* ------------------------------------------------------------------------- */

int ip2region_db_open(ip2region_db *db, const char *path, int ip_version, int policy)
{
    FILE *fp;
    long fsize;
    size_t size;
    ip2region_header h;

    if (db == NULL || path == NULL) {
        return 0;
    }
    memset(db, 0, sizeof(*db));
    fp = ip2region_fopen(path, "rb");
    if (fp == NULL) {
        return 0;
    }
    if (!read_header(fp, &h)) {
        fclose(fp);
        return 0;
    }
    if (fseek(fp, 0, SEEK_END) != 0 || (fsize = ftell(fp)) <= 0) {
        fclose(fp);
        return 0;
    }
    size = (size_t)fsize;
    if (size < IP2REGION_HEADER_LEN + IP2REGION_VECTOR_LEN) {
        fclose(fp);
        return 0;
    }

    db->path = (char *)malloc(strlen(path) + 1);
    if (db->path == NULL) {
        fclose(fp);
        return 0;
    }
    strcpy(db->path, path);
    db->header = h;
    db->size = size;
    db->policy = policy;
    db->runtime_ptr_bytes = (h.version == IP2REGION_STRUCTURE_20) ? 4 : (int)h.runtime_ptr_bytes;
    if (h.version == IP2REGION_STRUCTURE_20) {
        db->ip_version = 4;
    } else if (h.version == IP2REGION_STRUCTURE_30 && (h.ip_version == 4 || h.ip_version == 6)) {
        db->ip_version = (int)h.ip_version;
    } else {
        ip2region_db_close(db);
        fclose(fp);
        return 0;
    }
    (void)ip_version;

    if (policy == IP2REGION_POLICY_CONTENT) {
        unsigned char *content = (unsigned char *)malloc(size);
        if (content == NULL) {
            ip2region_db_close(db);
            fclose(fp);
            return 0;
        }
        if (fseek(fp, 0, SEEK_SET) != 0 || fread(content, 1, size, fp) != size) {
            free(content);
            ip2region_db_close(db);
            fclose(fp);
            return 0;
        }
        db->content = content;
        fclose(fp);
    } else {
        db->fp = fp;
        if (policy == IP2REGION_POLICY_VECTOR) {
            unsigned char *vi = (unsigned char *)malloc(IP2REGION_VECTOR_LEN);
            if (vi == NULL) {
                ip2region_db_close(db);
                return 0;
            }
            if (fseek(fp, IP2REGION_HEADER_LEN, SEEK_SET) != 0 ||
                fread(vi, 1, IP2REGION_VECTOR_LEN, fp) != IP2REGION_VECTOR_LEN) {
                free(vi);
                ip2region_db_close(db);
                return 0;
            }
            db->vector_index = vi;
        }
    }
    db->loaded = 1;
    return 1;
}

void ip2region_db_close(ip2region_db *db)
{
    if (db == NULL) return;
    if (db->fp != NULL) {
        fclose(db->fp);
        db->fp = NULL;
    }
    free(db->vector_index);
    free(db->content);
    free(db->path);
    memset(db, 0, sizeof(*db));
}

/* ------------------------------------------------------------------------- */
/* search                                                                     */
/* ------------------------------------------------------------------------- */

static int db_read(ip2region_db *db, size_t offset, unsigned char *buff, size_t len)
{
    if (offset > db->size || len > db->size - offset) {
        return 0;
    }
    if (db->content != NULL) {
        memcpy(buff, db->content + offset, len);
        return 1;
    }
    if (db->fp == NULL || fseek(db->fp, (long)offset, SEEK_SET) != 0) {
        return 0;
    }
    db->io_count++;
    return fread(buff, 1, len, db->fp) == len;
}

/* IPv4 XDB index stores start/end IP in little-endian byte order. */
static int compare_ipv4_index(const unsigned char *ip, const unsigned char *buff)
{
    int i;
    for (i = 0; i < 4; i++) {
        unsigned char a = ip[i];
        unsigned char b = buff[3 - i];
        if (a < b) return -1;
        if (a > b) return 1;
    }
    return 0;
}

/* IPv6 XDB index stores start/end IP in big-endian byte order. */
static int compare_ipv6_index(const unsigned char *ip, const unsigned char *buff)
{
    return memcmp(ip, buff, 16);
}

int ip2region_db_search(ip2region_db *db, const unsigned char *ip_bytes,
                        int ip_len, char **region, size_t *region_len)
{
    size_t idx = (size_t)ip_bytes[0] * IP2REGION_VECTOR_COLS * IP2REGION_VECTOR_SIZE
               + (size_t)ip_bytes[1] * IP2REGION_VECTOR_SIZE;
    unsigned char ptr_buff[8];
    uint32_t s_ptr, e_ptr, data_ptr;
    uint16_t data_len;
    size_t index_range, idx_size, l, h;
    unsigned char *idx_buff;
    int cmp_start, cmp_end, found;

    if (db == NULL || !db->loaded || region == NULL) {
        return 0;
    }
    if (ip_len != (db->ip_version == 4 ? 4 : 16)) {
        return 0;
    }
    db->io_count = 0;

    if (db->vector_index != NULL) {
        memcpy(ptr_buff, db->vector_index + idx, 8);
    } else if (db->content != NULL) {
        memcpy(ptr_buff, db->content + IP2REGION_HEADER_LEN + idx, 8);
    } else {
        if (!db_read(db, IP2REGION_HEADER_LEN + idx, ptr_buff, 8)) {
            return 0;
        }
    }
    s_ptr = le32(ptr_buff);
    e_ptr = le32(ptr_buff + 4);

    idx_size = (ip_len == 4) ? 14 : 38;
    if (e_ptr < s_ptr || (size_t)(e_ptr - s_ptr) % idx_size != 0) {
        return 0;
    }
    index_range = (size_t)(e_ptr - s_ptr);
    idx_buff = (unsigned char *)malloc(idx_size);
    if (idx_buff == NULL) {
        return 0;
    }

    data_len = 0;
    data_ptr = 0;
    l = 0;
    h = index_range / idx_size;
    found = 0;
    while (l <= h) {
        size_t m = (l + h) >> 1;
        size_t p = (size_t)s_ptr + m * idx_size;
        if (!db_read(db, p, idx_buff, idx_size)) {
            free(idx_buff);
            return 0;
        }
        if (ip_len == 4) {
            cmp_start = compare_ipv4_index(ip_bytes, idx_buff);
            cmp_end   = compare_ipv4_index(ip_bytes, idx_buff + 4);
        } else {
            cmp_start = compare_ipv6_index(ip_bytes, idx_buff);
            cmp_end   = compare_ipv6_index(ip_bytes, idx_buff + 16);
        }
        if (cmp_start < 0) {
            if (h == 0) break;
            h = m - 1;
        } else if (cmp_end > 0) {
            l = m + 1;
        } else {
            data_len = le16(idx_buff + (size_t)(ip_len << 1));
            data_ptr = le32(idx_buff + (size_t)(ip_len << 1) + 2);
            found = 1;
            break;
        }
    }
    free(idx_buff);

    if (!found || data_len == 0) {
        *region = (char *)malloc(1);
        if (*region == NULL) return 0;
        (*region)[0] = '\0';
        if (region_len != NULL) *region_len = 0;
        return 1;
    }
    if ((size_t)data_ptr > db->size || (size_t)data_len > db->size - (size_t)data_ptr) {
        return 0;
    }
    {
        char *buf = (char *)malloc((size_t)data_len + 1);
        if (buf == NULL) return 0;
        if (!db_read(db, (size_t)data_ptr, (unsigned char *)buf, (size_t)data_len)) {
            free(buf);
            return 0;
        }
        buf[data_len] = '\0';
        *region = buf;
        if (region_len != NULL) *region_len = (size_t)data_len;
        return 1;
    }
}

/* ------------------------------------------------------------------------- */
/* upstream formatting helpers                                                */
/* ------------------------------------------------------------------------- */

static char *dup_safe(const char *s, size_t len)
{
    char *p = (char *)malloc(len + 1);
    if (p == NULL) return NULL;
    if (len > 0) memcpy(p, s, len);
    p[len] = '\0';
    return p;
}

static char *_strdup_safe(const char *s)
{
    return dup_safe(s, strlen(s));
}

/* PHP empty() semantics for strings: "" and "0" are empty. */
static int php_str_empty(const char *s)
{
    return s[0] == '\0' || (s[0] == '0' && s[1] == '\0');
}

char *ip2region_format_simple(const char *region)
{
    /* step 1: str_replace('0|', '|', $region) - single left-to-right pass */
    size_t len = region ? strlen(region) : 0;
    char *replaced = (char *)malloc(len + 1);
    char *result;
    char **parts;
    size_t n = 0, i = 0, j = 0;
    char *last;
    size_t joined_len = 0;
    int last_is_neiwang;
    int last_empty;

    if (replaced == NULL) return NULL;
    while (i < len) {
        if (i + 1 < len && region[i] == '0' && region[i + 1] == '|') {
            replaced[j++] = '|';
            i += 2;
        } else {
            replaced[j++] = region[i++];
        }
    }
    replaced[j] = '\0';
    len = j;

    /* step 2: explode('|', $replaced) */
    parts = (char **)malloc((len + 2) * sizeof(char *));
    if (parts == NULL) {
        free(replaced);
        return NULL;
    }
    {
        size_t start = 0;
        for (i = 0; i <= len; i++) {
            if (i == len || replaced[i] == '|') {
                parts[n++] = dup_safe(replaced + start, i - start);
                if (parts[n - 1] == NULL) {
                    while (n > 0) free(parts[--n]);
                    free(parts);
                    free(replaced);
                    return NULL;
                }
                start = i + 1;
            }
        }
    }
    free(replaced);

    /* step 3: $last = array_pop($arr); if ($last === '内网IP') $last = ''; */
    last = parts[--n];
    last_is_neiwang = (strcmp(last, "\xE5\x86\x85\xE7\xBD\x91IP") == 0);
    last_empty = last_is_neiwang || php_str_empty(last);
    if (!last_empty) {
        joined_len += 3 + strlen(last) + 3; /* E3 80 90 + last + E3 80 91 */
    }
    for (i = 0; i < n; i++) {
        joined_len += strlen(parts[i]);
    }
    result = (char *)malloc(joined_len + 1);
    if (result == NULL) {
        for (i = 0; i < n + 1; i++) free(parts[i]);
        free(parts);
        return NULL;
    }
    {
        char *p = result;
        for (i = 0; i < n; i++) {
            size_t pl = strlen(parts[i]);
            memcpy(p, parts[i], pl);
            p += pl;
            free(parts[i]);
        }
        if (!last_empty) {
            memcpy(p, "\xE3\x80\x90", 3); p += 3;
            strcpy(p, last); p += strlen(last);
            memcpy(p, "\xE3\x80\x91", 3); p += 3;
            *p = '\0';
        } else {
            *p = '\0';
        }
    }
    free(last);
    free(parts);
    return result;
}

void ip2region_split_region(const char *region, char *parts[4])
{
    int i;
    const char *p = region ? region : "";
    for (i = 0; i < 4; i++) {
        const char *sep = strchr(p, '|');
        if (sep == NULL) {
            parts[i] = dup_safe(p, strlen(p));
        } else {
            parts[i] = dup_safe(p, (size_t)(sep - p));
            p = sep + 1;
        }
    }
}

/* ------------------------------------------------------------------------- */
/* database path resolution                                                   */
/* ------------------------------------------------------------------------- */

static int path_is_readable(const char *path)
{
    FILE *fp;
    if (path == NULL || path[0] == '\0') return 0;
    fp = ip2region_fopen(path, "rb");
    if (fp == NULL) return 0;
    fclose(fp);
    return 1;
}

/* Join 2..4 path components into buf; returns 1 on success. */
static int join_path(char *buf, size_t cap, int n, ...)
{
    va_list ap;
    int i;
    size_t used = 0;
    va_start(ap, n);
    for (i = 0; i < n; i++) {
        const char *part = va_arg(ap, const char *);
        size_t pl = strlen(part);
        int need_sep = (i > 0) && !(used > 0 && (buf[used - 1] == '/' || buf[used - 1] == '\\'));
        if (used + (size_t)need_sep + pl + 1 > cap) {
            va_end(ap);
            return 0;
        }
        if (need_sep) buf[used++] = '/';
        memcpy(buf + used, part, pl);
        used += pl;
    }
    buf[used] = '\0';
    va_end(ap);
    return 1;
}

char *ip2region_resolve_db_path(int ip_version, const char *custom_path)
{
    char fname[64];
    char candidate[2048];
    char cwd[2048];
    char env_buf[2048];
    const char *env_name = (ip_version == 6) ? "IP2REGION_V6_DB" : "IP2REGION_V4_DB";
    const char *env_val;
    int level;

    snprintf(fname, sizeof(fname), "ip2region_v%d.xdb", ip_version);
    if (path_is_readable(custom_path)) return _strdup_safe(custom_path);

    /* Primary default: <current working directory>/data/ip2region_v{4,6}.xdb */
    if (ip2region_current_dir_utf8(cwd, sizeof(cwd)) != NULL) {
        char dir[2048];
        if (join_path(dir, sizeof(dir), 2, cwd, "data") &&
            join_path(candidate, sizeof(candidate), 2, dir, fname) &&
            path_is_readable(candidate)) {
            return _strdup_safe(candidate);
        }
    }

    env_val = ip2region_getenv_utf8(env_name, env_buf, sizeof(env_buf));
    if (path_is_readable(env_val)) return _strdup_safe(env_val);

    /* Fallback: walk up from cwd looking for common data directories. */
    if (ip2region_current_dir_utf8(cwd, sizeof(cwd)) != NULL) {
        char dir[2048];
        strcpy(dir, cwd);
        for (level = 0; level <= 5; level++) {
            const char *subdirs[] = {
                "ext/ip2region/data",
                "vendor/bin/ip2data",
                "vendor/zoujingli/ip2region/db",
                "storage/ip2region",
                "data"
            };
            size_t i;
            for (i = 0; i < sizeof(subdirs) / sizeof(subdirs[0]); i++) {
                char full[2048];
                if (join_path(full, sizeof(full), 3, dir, subdirs[i], fname) &&
                    path_is_readable(full)) {
                    return _strdup_safe(full);
                }
            }
            {
                const char *slash = strrchr(dir, '/');
                const char *bslash = strrchr(dir, '\\');
                char *last = (char *)((slash > bslash) ? slash : bslash);
                if (last == NULL || last == dir) break;
                *last = '\0';
            }
        }
    }
    return NULL;
}
