/* Tests for simfs.h: argument rules of the kfs table. Name validity for every function that takes a name,
 * NULL and size E_ARG cases, outputs left untouched, and that a rejected call changes nothing and has no steps.
 * Public header and the kfs table only. */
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



static ports_kfs_dirent_t g_e[16];

static void t_valid_names(ctest_t *t) {
    static const char *const names[] = {"a", "A", "a.b", "a.", "a..b", "with space", " ", "~", "-", "_x", "1",
                                        "\x80\xff", "\xc3\xa9"};
    char longest[PORTS_KFS_NAME_MAX + 1u];
    size_t i;
    CHECK(t, rig(32, CAP));
    memset(longest, 'n', PORTS_KFS_NAME_MAX);
    longest[PORTS_KFS_NAME_MAX] = 0;
    for (i = 0; i < sizeof names / sizeof names[0]; i++) {
        CHECK_EQ_I64(t, put(names[i], "v"), E_OK);
        want(t, names[i], "v");
        CHECK_EQ_I64(t, app(names[i], "w"), E_OK);
        want(t, names[i], "vw");
    }
    CHECK_EQ_I64(t, put(longest, "L"), E_OK);
    want(t, longest, "L");
    CHECK_EQ_I64(t, app(longest, "M"), E_OK);
    CHECK_EQ_I64(t, del(longest), E_OK);
    gone(t, longest);
    for (i = 0; i < sizeof names / sizeof names[0]; i++) CHECK_EQ_I64(t, del(names[i]), E_OK);
    want_snap(t, "");
}

static void t_names_case_sensitive(ctest_t *t) {
    CHECK(t, rig(NF, CAP));
    CHECK_EQ_I64(t, put("a", "1"), E_OK);
    CHECK_EQ_I64(t, put("A", "2"), E_OK);
    want(t, "a", "1");
    want(t, "A", "2");
    want_snap(t, "A=2;a=1;");
}

/* Every function rejects `nm` (len bytes) with E_NAME and nothing changes. */
static void bad_name(ctest_t *t, const char *nm, size_t len) {
    core_str_t s = {nm, len};
    char buf[8] = {9, 9, 9, 9, 9, 9, 9, 9};
    size_t n = 41;
    uint64_t steps = simfs_steps(&g_fs);
    CHECK_EQ_I64(t, g_k.ops->read_all(g_k.ctx, s, buf, sizeof buf, &n), E_NAME);
    CHECK_EQ_I64(t, g_k.ops->replace(g_k.ctx, s, "x", 1, 0644), E_NAME);
    CHECK_EQ_I64(t, g_k.ops->replace(g_k.ctx, s, NULL, 0, 0644), E_NAME);
    CHECK_EQ_I64(t, g_k.ops->append_sync(g_k.ctx, s, "x", 1), E_NAME);
    CHECK_EQ_I64(t, g_k.ops->append_sync(g_k.ctx, s, NULL, 0), E_NAME);
    CHECK_EQ_I64(t, g_k.ops->remove(g_k.ctx, s), E_NAME);
    CHECK_EQ_U64(t, n, 41);
    CHECK_EQ_U64(t, buf[0], 9);
    CHECK_EQ_U64(t, simfs_steps(&g_fs), steps);
}

static void t_invalid_names(ctest_t *t) {
    char l65[66];
    char junk[PORTS_KFS_NAME_MAX + 2u];
    unsigned c;
    CHECK(t, rig(NF, CAP));
    CHECK_EQ_I64(t, put("keep", "k"), E_OK);
    memset(l65, 'n', 65);
    l65[65] = 0;
    bad_name(t, "", 0);
    bad_name(t, NULL, 0);
    bad_name(t, ".", 1);
    bad_name(t, "..", 2);
    bad_name(t, ".hidden", 7);
    bad_name(t, ".a", 2);
    bad_name(t, "...", 3);
    bad_name(t, "a/b", 3);
    bad_name(t, "/", 1);
    bad_name(t, "/a", 2);
    bad_name(t, "a/", 2);
    bad_name(t, "a\0b", 3);
    bad_name(t, "\0", 1);
    bad_name(t, "a\0", 2);
    bad_name(t, l65, 65);
    for (c = 0; c < 0x20u; c++) {
        memset(junk, 'x', sizeof junk);
        junk[1] = (char)c;
        bad_name(t, junk, 3);
    }
    memset(junk, 'x', sizeof junk);
    junk[2] = (char)0x7f;
    bad_name(t, junk, 3);
    bad_name(t, "\x7f", 1);
    want_snap(t, "keep=k;");
}

static void t_null_arguments(ctest_t *t) {
    ports_kfs_dirent_t *e = g_e;
    core_str_t nm = {"a", 1}, nul = {NULL, 3}, none = {NULL, 0};
    uint32_t cnt = 55;
    bool more = true;
    size_t n = 66;
    uint64_t fb = 77, steps;
    char buf[4] = {5, 5, 5, 5};
    CHECK(t, rig(NF, CAP));
    CHECK_EQ_I64(t, put("a", "xyz"), E_OK);
    steps = simfs_steps(&g_fs);
    CHECK_EQ_I64(t, g_k.ops->read_all(g_k.ctx, nm, buf, sizeof buf, NULL), E_ARG);
    CHECK_EQ_I64(t, g_k.ops->read_all(g_k.ctx, nm, NULL, 4, &n), E_ARG);
    CHECK_EQ_I64(t, g_k.ops->read_all(g_k.ctx, nul, buf, sizeof buf, &n), E_ARG);
    CHECK_EQ_I64(t, g_k.ops->replace(g_k.ctx, nm, NULL, 1, 0644), E_ARG);
    CHECK_EQ_I64(t, g_k.ops->replace(g_k.ctx, nul, "x", 1, 0644), E_ARG);
    CHECK_EQ_I64(t, g_k.ops->append_sync(g_k.ctx, nm, NULL, 1), E_ARG);
    CHECK_EQ_I64(t, g_k.ops->append_sync(g_k.ctx, nul, "x", 1), E_ARG);
    CHECK_EQ_I64(t, g_k.ops->remove(g_k.ctx, nul), E_ARG);
    CHECK_EQ_I64(t, g_k.ops->list(g_k.ctx, none, NULL, 2, &cnt, &more), E_ARG);
    CHECK_EQ_I64(t, g_k.ops->list(g_k.ctx, none, e, 0, &cnt, &more), E_ARG);
    CHECK_EQ_I64(t, g_k.ops->list(g_k.ctx, none, e, 2, NULL, &more), E_ARG);
    CHECK_EQ_I64(t, g_k.ops->list(g_k.ctx, none, e, 2, &cnt, NULL), E_ARG);
    CHECK_EQ_I64(t, g_k.ops->list(g_k.ctx, nul, e, 2, &cnt, &more), E_ARG);
    CHECK_EQ_I64(t, g_k.ops->free_bytes(g_k.ctx, NULL), E_ARG);
    CHECK_EQ_U64(t, n, 66);
    CHECK_EQ_U64(t, cnt, 55);
    CHECK(t, more);
    CHECK_EQ_U64(t, fb, 77);
    CHECK_EQ_U64(t, buf[0], 5);
    CHECK_EQ_U64(t, simfs_steps(&g_fs), steps);
    want_snap(t, "a=xyz;");
    CHECK_EQ_U64(t, freeb(), CAP - 3u);
}

static void t_size_limit(ctest_t *t) {
    char buf[4] = {1, 1, 1, 1};
    size_t n = 8;
    size_t big = SIMFS_MAX_IO + 1u;
    uint64_t steps;
    CHECK(t, rig(NF, CAP));
    CHECK_EQ_I64(t, put("a", "xyz"), E_OK);
    steps = simfs_steps(&g_fs);
    CHECK_EQ_I64(t, g_k.ops->replace(g_k.ctx, S("a"), buf, big, 0644), E_ARG);
    CHECK_EQ_I64(t, g_k.ops->replace(g_k.ctx, S("new"), buf, big, 0644), E_ARG);
    CHECK_EQ_I64(t, g_k.ops->append_sync(g_k.ctx, S("a"), buf, big), E_ARG);
    CHECK_EQ_I64(t, g_k.ops->append_sync(g_k.ctx, S("new"), buf, big), E_ARG);
    CHECK_EQ_I64(t, g_k.ops->read_all(g_k.ctx, S("a"), buf, big, &n), E_ARG);
    CHECK_EQ_U64(t, n, 8);
    CHECK_EQ_U64(t, buf[0], 1);
    CHECK_EQ_U64(t, simfs_steps(&g_fs), steps);
    want_snap(t, "a=xyz;");
}

static void t_arg_errors_without_state_change(ctest_t *t) {
    char s0[64], s1[64];
    char buf[4];
    CHECK(t, rig(NF, CAP));
    CHECK_EQ_I64(t, put("a", "one"), E_OK);
    CHECK_EQ_I64(t, put("b", "two"), E_OK);
    snap(s0, sizeof s0);
    CHECK_EQ_I64(t, g_k.ops->replace(g_k.ctx, S("a"), NULL, 3, 0644), E_ARG);
    CHECK_EQ_I64(t, g_k.ops->append_sync(g_k.ctx, S("b"), NULL, 3), E_ARG);
    CHECK_EQ_I64(t, put(".a", "zz"), E_NAME);
    CHECK_EQ_I64(t, del(".b"), E_NAME);
    CHECK_EQ_I64(t, g_k.ops->read_all(g_k.ctx, S("b"), NULL, 2, NULL), E_ARG);
    snap(s1, sizeof s1);
    CHECK_EQ_STR(t, s1, s0);
    CHECK_EQ_STR(t, s1, "a=one;b=two;");
    CHECK_EQ_U64(t, freeb(), CAP - 6u);
    CHECK_EQ_I64(t, get("a", buf, sizeof buf, &(size_t){0}), E_OK);
}

static void t_max_io_boundary(ctest_t *t) {
    static char buf[8];
    size_t n = 5;
    CHECK(t, rig(NF, CAP));
    CHECK_EQ_I64(t, put("a", "xyz"), E_OK);
    CHECK_EQ_I64(t, g_k.ops->replace(g_k.ctx, S("a"), buf, SIMFS_MAX_IO, 0644), E_NOSP);
    CHECK_EQ_I64(t, g_k.ops->replace(g_k.ctx, S("new"), buf, SIMFS_MAX_IO, 0644), E_NOSP);
    CHECK_EQ_I64(t, g_k.ops->append_sync(g_k.ctx, S("a"), buf, SIMFS_MAX_IO), E_NOSP);
    CHECK_EQ_I64(t, g_k.ops->append_sync(g_k.ctx, S("new"), buf, SIMFS_MAX_IO), E_NOSP);
    CHECK_EQ_I64(t, g_k.ops->read_all(g_k.ctx, S("a"), buf, SIMFS_MAX_IO, &n), E_OK);
    CHECK_EQ_U64(t, n, 3);
    CHECK_EQ_MEM(t, buf, 3, "xyz", 3);
    CHECK_EQ_I64(t, g_k.ops->read_all(g_k.ctx, S("nope"), buf, SIMFS_MAX_IO, &n), E_NF);
    CHECK_EQ_I64(t, g_k.ops->replace(g_k.ctx, S("a"), buf, SIMFS_MAX_IO + 1u, 0644), E_ARG);
    CHECK_EQ_I64(t, g_k.ops->append_sync(g_k.ctx, S("a"), buf, SIMFS_MAX_IO + 1u), E_ARG);
    CHECK_EQ_I64(t, g_k.ops->read_all(g_k.ctx, S("a"), buf, SIMFS_MAX_IO + 1u, &n), E_ARG);
    CHECK_EQ_I64(t, g_k.ops->read_all(g_k.ctx, S("nope"), buf, SIMFS_MAX_IO + 1u, &n), E_ARG);
    want_snap(t, "a=xyz;");
    CHECK_EQ_U64(t, freeb(), CAP - 3u);
    CHECK_EQ_U64(t, simfs_steps(&g_fs), 4);
}

/* A NULL pointer with len 1 is E_ARG as a name for every function, and as `after` for list. */
static void t_null_ptr_len_one(ctest_t *t) {
    core_str_t bad = {NULL, 1};
    char buf[4] = {6, 6, 6, 6};
    size_t n = 31;
    uint32_t cnt = 32;
    bool more = true;
    ports_kfs_dirent_t *e = g_e;
    CHECK(t, rig(NF, CAP));
    CHECK_EQ_I64(t, put("a", "xyz"), E_OK);
    CHECK_EQ_I64(t, g_k.ops->read_all(g_k.ctx, bad, buf, sizeof buf, &n), E_ARG);
    CHECK_EQ_I64(t, g_k.ops->replace(g_k.ctx, bad, "x", 1, 0644), E_ARG);
    CHECK_EQ_I64(t, g_k.ops->replace(g_k.ctx, bad, NULL, 0, 0644), E_ARG);
    CHECK_EQ_I64(t, g_k.ops->append_sync(g_k.ctx, bad, "x", 1), E_ARG);
    CHECK_EQ_I64(t, g_k.ops->append_sync(g_k.ctx, bad, NULL, 0), E_ARG);
    CHECK_EQ_I64(t, g_k.ops->remove(g_k.ctx, bad), E_ARG);
    CHECK_EQ_I64(t, g_k.ops->list(g_k.ctx, bad, e, 2, &cnt, &more), E_ARG);
    CHECK_EQ_U64(t, n, 31);
    CHECK_EQ_U64(t, cnt, 32);
    CHECK(t, more);
    CHECK_EQ_U64(t, buf[0], 6);
    want_snap(t, "a=xyz;");
    CHECK_EQ_U64(t, simfs_steps(&g_fs), 4);
}

CTEST_SUITE("simfs_args",
    {"valid_names", t_valid_names},
    {"names_case_sensitive", t_names_case_sensitive},
    {"invalid_names", t_invalid_names},
    {"null_arguments", t_null_arguments},
    {"size_limit", t_size_limit},
    {"max_io_boundary", t_max_io_boundary},
    {"null_ptr_len_one", t_null_ptr_len_one},
    {"arg_errors_without_state_change", t_arg_errors_without_state_change})
