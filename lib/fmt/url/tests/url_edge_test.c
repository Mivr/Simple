/* Tests for url/url.h: inputs that are slices of a longer buffer, and inputs that end exactly at the end of
 * readable memory. The functions must look only at the `len` bytes they are given (header: "`in`", "`s`",
 * "`raw`" are slices). Public header only. */
#define _DEFAULT_SOURCE 1
#include <stddef.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/fmt/pct/pct.h"
#include "lib/fmt/url/url.h"

static char store[256];
static core_buf_t B;

static void fresh(void) {
    memset(store, 0xA5, sizeof store);
    core_buf_init(&B, store, sizeof store);
}

/* A readable copy of `s` (len bytes) that ends exactly at a page boundary; the next page is inaccessible, so
 * a read of one byte past the slice is a fault. Returns NULL when the mapping is not available. */
static const char *guarded(const char *s, size_t len) {
    long page = sysconf(_SC_PAGESIZE);
    char *map;
    if (page <= 0 || len > (size_t)page) {
        return NULL;
    }
    map = mmap(NULL, 2U * (size_t)page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (map == MAP_FAILED) {
        return NULL;
    }
    if (mprotect(map + page, (size_t)page, PROT_NONE) != 0) {
        return NULL;
    }
    memcpy(map + page - (long)len, s, len);
    return map + page - (long)len;
}

#define G(t, var, lit)                                  \
    const char *var = guarded((lit), sizeof(lit) - 1U); \
    CHECK(t, var != NULL);                              \
    if (var == NULL) {                                  \
        return;                                         \
    }

/* ---- slices of a longer buffer ---------------------------------------------------------------------- */

static void t_decode_percent_cut_by_slice_end(ctest_t *t) {
    const char *whole = "ab%41";   /* the bytes after the slice would complete a valid escape */
    fresh();
    CHECK_EQ_I64(t, url_pct_decode(&B, (core_str_t){whole, 4}), URL_E_INVALID);   /* "ab%4" */
    CHECK_EQ_U64(t, core_buf_len(&B), 0);
    CHECK_EQ_I64(t, url_pct_decode(&B, (core_str_t){whole, 3}), URL_E_INVALID);   /* "ab%" */
    CHECK_EQ_U64(t, core_buf_len(&B), 0);
    CHECK_EQ_I64(t, url_pct_decode(&B, (core_str_t){whole, 5}), URL_OK);
    CHECK_EQ_MEM(t, core_buf_cstr(&B), core_buf_len(&B), "abA", 3);
}

/* ---- inputs that end at the end of readable memory ------------------------------------------------------ */

static void t_base_scheme_only_at_end_of_memory(ctest_t *t) {
    G(t, https, "https://");
    G(t, http, "http://");
    G(t, slash, "/");
    G(t, schemeslash, "https:///");
    fresh();
    CHECK_EQ_I64(t, url_base_normalize((core_str_t){https, 8}, &B), URL_E_INVALID);
    CHECK_EQ_I64(t, url_base_normalize((core_str_t){http, 7}, &B), URL_E_INVALID);
    CHECK_EQ_I64(t, url_base_normalize((core_str_t){slash, 1}, &B), URL_E_INVALID);
    CHECK_EQ_I64(t, url_base_normalize((core_str_t){schemeslash, 9}, &B), URL_E_INVALID);
    CHECK_EQ_U64(t, core_buf_len(&B), 0);
}

static void t_base_normalize_at_end_of_memory(ctest_t *t) {
    G(t, a, "https://x.test/");
    G(t, b, "x.test");
    fresh();
    CHECK_EQ_I64(t, url_base_normalize((core_str_t){a, 15}, &B), URL_OK);
    CHECK_EQ_I64(t, url_base_normalize((core_str_t){b, 6}, &B), URL_OK);
    CHECK_EQ_MEM(t, core_buf_cstr(&B), core_buf_len(&B), "x.testx.test", 12);
}

static void t_split_of_a_cut_scheme_at_end_of_memory(ctest_t *t) {
    G(t, cut, "https:/");
    G(t, letters, "https");
    http_url_t u;
    CHECK_EQ_I64(t, http_url_split((core_str_t){cut, 7}, &u), HTTP_E_SCHEME);
    CHECK_EQ_I64(t, http_url_split((core_str_t){letters, 5}, &u), HTTP_E_SCHEME);
}

CTEST_SUITE("url_edge",
    {"decode_percent_cut_by_slice_end", t_decode_percent_cut_by_slice_end},
    {"base_scheme_only_at_end_of_memory", t_base_scheme_only_at_end_of_memory},
    {"base_normalize_at_end_of_memory", t_base_normalize_at_end_of_memory},
    {"split_of_a_cut_scheme_at_end_of_memory", t_split_of_a_cut_scheme_at_end_of_memory})
