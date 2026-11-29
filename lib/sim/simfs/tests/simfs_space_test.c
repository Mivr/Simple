/* Tests for simfs.h: free_bytes, NO_SPACE on the byte budget (a replace needs room for the new content next to
 * the old one), NO_SPACE on the file-slot count, the capacity edge cases, and that a failed call leaves no
 * trace. Public header and the kfs table only. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/sim/simfs/simfs.h"
#include "ctest/ctest.h"

#define GUARD 16u
#define GB 0xC3u
#define STORE_MAX 262144u
#define NF 8u
#define CAP 4096u
#define E_OK PORTS_KFS_OK
#define E_IO PORTS_KFS_E_IO
#define E_BIG PORTS_KFS_E_TOO_BIG
#define E_NF PORTS_KFS_E_NOT_FOUND
#define E_NOSP PORTS_KFS_E_NO_SPACE
#define E_NAME PORTS_KFS_E_NAME
#define E_ARG PORTS_KFS_E_ARG

typedef ports_kfs_err_t kerr_t;

static _Alignas(16) unsigned char g_raw[GUARD + STORE_MAX + GUARD];

static simfs_t g_fs;
static ports_kfs_t g_k;
static size_t g_bytes;



/* Fresh simfs over guarded storage; true when init succeeded. */
static bool rig(uint32_t nf, size_t cap) {
    size_t b = simfs_storage_bytes(nf, cap);
    bool ok;
    if (b == 0 || b > STORE_MAX) return false;
    memset(g_raw, GB, sizeof g_raw);
    g_bytes = b;
    ok = simfs_init(&g_fs, g_raw + GUARD, b, nf, cap);
    g_k = simfs_port(&g_fs);
    return ok;
}

/* The bytes around the storage handed to init are untouched. */
static bool guards_ok(void) {
    size_t i;
    for (i = 0; i < GUARD; i++) {
        if (g_raw[i] != GB || g_raw[GUARD + g_bytes + i] != GB) return false;
    }
    return true;
}

static core_str_t S(const char *c) {
    core_str_t s = {c, strlen(c)};
    return s;
}

static kerr_t put(const char *nm, const char *d) {
    return g_k.ops->replace(g_k.ctx, S(nm), d, strlen(d), 0644);
}

static kerr_t app(const char *nm, const char *d) {
    return g_k.ops->append_sync(g_k.ctx, S(nm), d, strlen(d));
}

static kerr_t del(const char *nm) {
    return g_k.ops->remove(g_k.ctx, S(nm));
}

static kerr_t get(const char *nm, char *buf, size_t cap, size_t *n) {
    return g_k.ops->read_all(g_k.ctx, S(nm), buf, cap, n);
}

static uint64_t freeb(void) {
    uint64_t v = 0xDEADBEEFu;
    return g_k.ops->free_bytes(g_k.ctx, &v) == E_OK ? v : 0xDEADBEEFu;
}

static uint16_t modeof(const char *nm) {
    uint16_t m = 0xFFFFu;
    return simfs_mode(&g_fs, S(nm), &m) ? m : 0xFFFFu;
}

/* The file has exactly content `d` (read through the port). */
static void want(ctest_t *t, const char *nm, const char *d) {
    static char buf[512];
    size_t n = 9999;
    CHECK_EQ_I64(t, get(nm, buf, sizeof buf, &n), E_OK);
    CHECK_EQ_U64(t, n, strlen(d));
    if (n == strlen(d)) CHECK_EQ_MEM(t, buf, n, d, strlen(d));
}

static void gone(ctest_t *t, const char *nm) {
    char buf[4] = {1, 2, 3, 4};
    size_t n = 77;
    CHECK_EQ_I64(t, get(nm, buf, sizeof buf, &n), E_NF);
    CHECK_EQ_U64(t, n, 77);
    CHECK_EQ_U64(t, buf[0], 1);
}

/* Whole directory as "name=content;" in listing order, listed in pages of 3 (so paging is exercised).
 * Sizes that disagree with the content show as "!". */
static void snap(char *out, size_t cap) {
    static ports_kfs_dirent_t e[3];
    static char c[420];
    core_str_t after = {NULL, 0};
    uint32_t n = 0, i, guard = 0;
    bool more = true;
    size_t o = 0;
    out[0] = 0;
    while (more && guard++ < 100 && g_k.ops->list(g_k.ctx, after, e, 3, &n, &more) == E_OK) {
        for (i = 0; i < n; i++) {
            size_t m = 0;
            if (get(e[i].name, c, sizeof c - 1, &m) != E_OK || m != e[i].size) {
                o += (size_t)snprintf(out + o, cap - o, "%s=!;", e[i].name);
            } else {
                c[m] = 0;
                o += (size_t)snprintf(out + o, cap - o, "%s=%s;", e[i].name, c);
            }
        }
        if (n == 0) break;
        after.ptr = e[n - 1].name;
        after.len = e[n - 1].name_len;
    }
}

static void want_snap(ctest_t *t, const char *expect) {
    static char s[1024];
    snap(s, sizeof s);
    CHECK_EQ_STR(t, s, expect);
}



static char g_pat[CAP];

static void t_free_bytes(ctest_t *t) {
    CHECK(t, rig(NF, CAP));
    CHECK_EQ_U64(t, freeb(), CAP);
    CHECK_EQ_I64(t, put("a", "0123456789"), E_OK);
    CHECK_EQ_U64(t, freeb(), CAP - 10u);
    CHECK_EQ_I64(t, app("b", "abcde"), E_OK);
    CHECK_EQ_U64(t, freeb(), CAP - 15u);
    CHECK_EQ_I64(t, put("a", "01234"), E_OK);
    CHECK_EQ_U64(t, freeb(), CAP - 10u);
    CHECK_EQ_I64(t, app("b", "fg"), E_OK);
    CHECK_EQ_U64(t, freeb(), CAP - 12u);
    CHECK_EQ_I64(t, del("a"), E_OK);
    CHECK_EQ_U64(t, freeb(), CAP - 7u);
    CHECK_EQ_I64(t, del("b"), E_OK);
    CHECK_EQ_U64(t, freeb(), CAP);
    CHECK_EQ_I64(t, del("b"), E_NF);
    CHECK_EQ_U64(t, freeb(), CAP);
}

static void t_append_budget(ctest_t *t) {
    CHECK(t, rig(4, 100));
    CHECK_EQ_I64(t, app("a", "0123456789"), E_OK);
    CHECK_EQ_I64(t, g_k.ops->append_sync(g_k.ctx, S("b"), g_pat, 90), E_OK);
    CHECK_EQ_U64(t, freeb(), 0);
    CHECK_EQ_I64(t, app("a", "x"), E_NOSP);
    CHECK_EQ_I64(t, app("c", "x"), E_NOSP);
    gone(t, "c");
    CHECK_EQ_I64(t, g_k.ops->append_sync(g_k.ctx, S("a"), NULL, 0), E_OK);
    CHECK_EQ_I64(t, g_k.ops->append_sync(g_k.ctx, S("c"), NULL, 0), E_OK);
    want(t, "c", "");
    CHECK_EQ_I64(t, del("b"), E_OK);
    CHECK_EQ_U64(t, freeb(), 90);
    CHECK_EQ_I64(t, g_k.ops->append_sync(g_k.ctx, S("c"), g_pat, 91), E_NOSP);
    CHECK_EQ_I64(t, g_k.ops->append_sync(g_k.ctx, S("c"), g_pat, 90), E_OK);
    CHECK_EQ_U64(t, freeb(), 0);
    want(t, "a", "0123456789");
}

static void t_replace_budget(ctest_t *t) {
    char big[101];
    memset(big, 'k', sizeof big);
    CHECK(t, rig(4, 100));
    CHECK_EQ_I64(t, g_k.ops->replace(g_k.ctx, S("a"), big, 101, 0644), E_NOSP);
    gone(t, "a");
    CHECK_EQ_I64(t, g_k.ops->replace(g_k.ctx, S("a"), big, 60, 0644), E_OK);
    CHECK_EQ_I64(t, g_k.ops->replace(g_k.ctx, S("a"), big, 41, 0644), E_NOSP);
    CHECK_EQ_U64(t, freeb(), 40);
    CHECK_EQ_I64(t, g_k.ops->replace(g_k.ctx, S("a"), big, 40, 0644), E_OK);
    CHECK_EQ_U64(t, freeb(), 60);
    CHECK_EQ_I64(t, g_k.ops->replace(g_k.ctx, S("b"), big, 60, 0644), E_OK);
    CHECK_EQ_I64(t, g_k.ops->replace(g_k.ctx, S("b"), big, 61, 0644), E_NOSP);
    CHECK_EQ_I64(t, g_k.ops->replace(g_k.ctx, S("b"), big, 60, 0644), E_NOSP);
    CHECK_EQ_I64(t, g_k.ops->replace(g_k.ctx, S("b"), big, 0, 0644), E_OK);
    CHECK_EQ_U64(t, freeb(), 60);
    CHECK_EQ_I64(t, g_k.ops->replace(g_k.ctx, S("c"), big, 60, 0644), E_OK);
    CHECK_EQ_U64(t, freeb(), 0);
}

static void t_no_space_changes_nothing(ctest_t *t) {
    char s0[128], s1[128];
    uint64_t steps, fsyncs;
    CHECK(t, rig(4, 20));
    CHECK_EQ_I64(t, put("a", "0123456789"), E_OK);
    CHECK_EQ_I64(t, app("b", "abcdefgh"), E_OK);
    snap(s0, sizeof s0);
    steps = simfs_steps(&g_fs);
    fsyncs = simfs_fsyncs(&g_fs);
    CHECK_EQ_I64(t, put("a", "0123456789ABC"), E_NOSP);
    CHECK_EQ_I64(t, app("b", "abc"), E_NOSP);
    CHECK_EQ_I64(t, put("new", "abcdefghijk"), E_NOSP);
    CHECK_EQ_I64(t, app("new", "abcdefghijk"), E_NOSP);
    snap(s1, sizeof s1);
    CHECK_EQ_STR(t, s1, s0);
    CHECK_EQ_U64(t, simfs_steps(&g_fs), steps);
    CHECK_EQ_U64(t, simfs_fsyncs(&g_fs), fsyncs);
    CHECK_EQ_U64(t, freeb(), 2);
    CHECK_EQ_U64(t, modeof("a"), 0644);
    CHECK_EQ_U64(t, modeof("b"), 0600);
}

static void t_file_slots(ctest_t *t) {
    CHECK(t, rig(3, CAP));
    CHECK_EQ_I64(t, put("a", "1"), E_OK);
    CHECK_EQ_I64(t, app("b", "1"), E_OK);
    CHECK_EQ_I64(t, put("c", "1"), E_OK);
    CHECK_EQ_I64(t, put("d", "1"), E_NOSP);
    CHECK_EQ_I64(t, app("d", "1"), E_NOSP);
    CHECK_EQ_I64(t, g_k.ops->append_sync(g_k.ctx, S("d"), NULL, 0), E_NOSP);
    CHECK_EQ_I64(t, g_k.ops->replace(g_k.ctx, S("d"), NULL, 0, 0644), E_NOSP);
    gone(t, "d");
    CHECK_EQ_I64(t, put("a", "22"), E_OK);
    CHECK_EQ_I64(t, app("b", "22"), E_OK);
    CHECK_EQ_I64(t, del("a"), E_OK);
    CHECK_EQ_I64(t, put("d", "1"), E_OK);
    CHECK_EQ_I64(t, put("a", "1"), E_NOSP);
    want_snap(t, "b=122;c=1;d=1;");
    CHECK_EQ_U64(t, freeb(), CAP - 5u);
}

static void t_zero_capacity(ctest_t *t) {
    CHECK(t, rig(2, 0));
    CHECK_EQ_U64(t, freeb(), 0);
    CHECK_EQ_I64(t, g_k.ops->replace(g_k.ctx, S("a"), NULL, 0, 0644), E_OK);
    CHECK_EQ_I64(t, g_k.ops->append_sync(g_k.ctx, S("b"), NULL, 0), E_OK);
    CHECK_EQ_I64(t, put("a", "x"), E_NOSP);
    CHECK_EQ_I64(t, app("b", "x"), E_NOSP);
    want_snap(t, "a=;b=;");
}

static void t_fill_to_capacity(ctest_t *t) {
    static unsigned char pat[CAP], out[CAP];
    size_t i, n = 0, sizes[4] = {1000, 1, 2047, 1048};
    size_t off = 0;
    const char *nm[4] = {"p", "q", "r", "s"};
    CHECK(t, rig(NF, CAP));
    for (i = 0; i < CAP; i++) pat[i] = (unsigned char)(i * 31u + 7u);
    for (i = 0; i < 4; i++) {
        CHECK_EQ_I64(t, g_k.ops->replace(g_k.ctx, S(nm[i]), pat + off, sizes[i], 0644), E_OK);
        off += sizes[i];
    }
    CHECK_EQ_U64(t, off, CAP);
    CHECK_EQ_U64(t, freeb(), 0);
    off = 0;
    for (i = 0; i < 4; i++) {
        CHECK_EQ_I64(t, g_k.ops->read_all(g_k.ctx, S(nm[i]), out, sizeof out, &n), E_OK);
        CHECK_EQ_U64(t, n, sizes[i]);
        CHECK_EQ_MEM(t, out, n, pat + off, sizes[i]);
        off += sizes[i];
    }
    CHECK_EQ_I64(t, app("p", "x"), E_NOSP);
    CHECK(t, guards_ok());
}

static void t_churn_reuses_space(ctest_t *t) {
    char nm[8];
    unsigned i;
    CHECK(t, rig(4, 128));
    for (i = 0; i < 200; i++) {
        snprintf(nm, sizeof nm, "f%u", i % 4u);
        CHECK_EQ_I64(t, g_k.ops->replace(g_k.ctx, S(nm), g_pat, 8 + (i % 9u), 0644), E_OK);
        if (i % 3u == 0) CHECK_EQ_I64(t, del(nm), E_OK);
        if (i % 5u == 0) CHECK_EQ_I64(t, app(nm, "12345"), E_OK);
    }
    CHECK(t, freeb() <= 128u);
    CHECK(t, guards_ok());
}

CTEST_SUITE("simfs_space",
    {"free_bytes", t_free_bytes},
    {"append_budget", t_append_budget},
    {"replace_budget", t_replace_budget},
    {"no_space_changes_nothing", t_no_space_changes_nothing},
    {"file_slots", t_file_slots},
    {"zero_capacity", t_zero_capacity},
    {"fill_to_capacity", t_fill_to_capacity},
    {"churn_reuses_space", t_churn_reuses_space})
