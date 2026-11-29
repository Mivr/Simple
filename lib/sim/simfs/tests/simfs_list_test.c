/* Tests for simfs.h: list through the kfs table: order, paging, the `more` flag, the `after` rule, entry fields
 * and that no temp file is ever listed. Public header and the kfs table only. */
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

static bool arm(simfs_fault_kind_t k, uint64_t arg) {
    simfs_fault_t f = {k, arg};
    return simfs_fault(&g_fs, &f);
}



static ports_kfs_dirent_t g_e[16];

static kerr_t lst(const char *after, uint32_t cap, ports_kfs_dirent_t *e, uint32_t *n, bool *more) {
    return g_k.ops->list(g_k.ctx, S(after), e, cap, n, more);
}

/* Names of e[0..n) joined with ',' . */
static void joined(const ports_kfs_dirent_t *e, uint32_t n, char *out) {
    uint32_t i;
    out[0] = 0;
    for (i = 0; i < n; i++) {
        if (i) strcat(out, ",");
        strcat(out, e[i].name);
    }
}

static void t_empty_dir(ctest_t *t) {
    ports_kfs_dirent_t *e = g_e;
    uint32_t n = 9;
    bool more = true;
    CHECK(t, rig(NF, CAP));
    CHECK_EQ_I64(t, lst("", 2, e, &n, &more), E_OK);
    CHECK_EQ_U64(t, n, 0);
    CHECK(t, !more);
}

static void t_order(ctest_t *t) {
    static const char *const in[] = {"b", "ab", "z", "a0", "B", "\xc3\xa9", "a", "Z", "\xff"};
    ports_kfs_dirent_t *e = g_e;
    uint32_t n = 0, i;
    bool more = true;
    CHECK(t, rig(16, CAP));
    for (i = 0; i < sizeof in / sizeof in[0]; i++) CHECK_EQ_I64(t, put(in[i], "x"), E_OK);
    CHECK_EQ_I64(t, lst("", 16, e, &n, &more), E_OK);
    CHECK_EQ_U64(t, n, 9);
    CHECK(t, !more);
    if (n == 9) {
        CHECK_EQ_STR(t, e[0].name, "B");
        CHECK_EQ_STR(t, e[1].name, "Z");
        CHECK_EQ_STR(t, e[2].name, "a");
        CHECK_EQ_STR(t, e[3].name, "a0");
        CHECK_EQ_STR(t, e[4].name, "ab");
        CHECK_EQ_STR(t, e[5].name, "b");
        CHECK_EQ_STR(t, e[6].name, "z");
        CHECK_EQ_STR(t, e[7].name, "\xc3\xa9");
        CHECK_EQ_STR(t, e[8].name, "\xff");
    }
}

static void t_fields(ctest_t *t) {
    ports_kfs_dirent_t *e = g_e;
    uint32_t n = 0;
    bool more = false;
    char longest[PORTS_KFS_NAME_MAX + 1u];
    memset(longest, 'q', PORTS_KFS_NAME_MAX);
    longest[PORTS_KFS_NAME_MAX] = 0;
    CHECK(t, rig(NF, CAP));
    CHECK_EQ_I64(t, put("a", "12345"), E_OK);
    CHECK_EQ_I64(t, put(longest, ""), E_OK);
    CHECK_EQ_I64(t, app("m", "12"), E_OK);
    CHECK_EQ_I64(t, app("m", "345"), E_OK);
    CHECK_EQ_I64(t, lst("", 4, e, &n, &more), E_OK);
    CHECK_EQ_U64(t, n, 3);
    if (n == 3) {
        CHECK_EQ_STR(t, e[0].name, "a");
        CHECK_EQ_U64(t, e[0].name_len, 1);
        CHECK_EQ_U64(t, e[0].size, 5);
        CHECK_EQ_STR(t, e[1].name, "m");
        CHECK_EQ_U64(t, e[1].size, 5);
        CHECK_EQ_STR(t, e[2].name, longest);
        CHECK_EQ_U64(t, e[2].name_len, PORTS_KFS_NAME_MAX);
        CHECK_EQ_U64(t, e[2].size, 0);
    }
    CHECK_EQ_I64(t, put("a", "123456789"), E_OK);
    CHECK_EQ_I64(t, lst("", 1, e, &n, &more), E_OK);
    CHECK_EQ_U64(t, e[0].size, 9);
}

static void t_paging(ctest_t *t) {
    ports_kfs_dirent_t *e = g_e;
    char names[16], nm[4];
    uint32_t n = 0, i, pages = 0, total = 0;
    bool more = true;
    core_str_t after = {NULL, 0};
    CHECK(t, rig(16, CAP));
    for (i = 0; i < 10; i++) {
        snprintf(nm, sizeof nm, "k%u", (i * 7u) % 10u);
        CHECK_EQ_I64(t, put(nm, "x"), E_OK);
    }
    while (more && pages < 10) {
        CHECK_EQ_I64(t, g_k.ops->list(g_k.ctx, after, e, 3, &n, &more), E_OK);
        CHECK(t, n <= 3);
        CHECK_EQ_U64(t, more, total + n < 10u);
        for (i = 0; i < n; i++) {
            snprintf(nm, sizeof nm, "k%u", total + i);
            CHECK_EQ_STR(t, e[i].name, nm);
        }
        total += n;
        pages++;
        if (n == 0) break;
        after.ptr = e[n - 1].name;
        after.len = e[n - 1].name_len;
    }
    CHECK_EQ_U64(t, total, 10);
    CHECK_EQ_U64(t, pages, 4);
    CHECK_EQ_I64(t, lst("", 10, e, &n, &more), E_OK);
    CHECK_EQ_U64(t, n, 10);
    CHECK(t, !more);
    CHECK_EQ_I64(t, lst("", 9, e, &n, &more), E_OK);
    CHECK_EQ_U64(t, n, 9);
    CHECK(t, more);
    CHECK_EQ_I64(t, lst("", 16, e, &n, &more), E_OK);
    CHECK_EQ_U64(t, n, 10);
    CHECK(t, !more);
    CHECK_EQ_I64(t, lst("", 1, e, &n, &more), E_OK);
    joined(e, n, names);
    CHECK_EQ_STR(t, names, "k0");
    CHECK(t, more);
}

static void t_after_rule(ctest_t *t) {
    ports_kfs_dirent_t *e = g_e;
    char names[64], longafter[101];
    uint32_t n = 0;
    bool more = true;
    core_str_t nul_after = {"a\0", 2};
    CHECK(t, rig(NF, CAP));
    CHECK_EQ_I64(t, put("a", "1"), E_OK);
    CHECK_EQ_I64(t, put("a0", "1"), E_OK);
    CHECK_EQ_I64(t, put("b", "1"), E_OK);
    CHECK_EQ_I64(t, put("c", "1"), E_OK);
    CHECK_EQ_I64(t, lst("a", 8, e, &n, &more), E_OK);
    joined(e, n, names);
    CHECK_EQ_STR(t, names, "a0,b,c");
    CHECK_EQ_I64(t, lst("a0", 8, e, &n, &more), E_OK);
    joined(e, n, names);
    CHECK_EQ_STR(t, names, "b,c");
    CHECK_EQ_I64(t, lst("aa", 8, e, &n, &more), E_OK);
    joined(e, n, names);
    CHECK_EQ_STR(t, names, "b,c");
    CHECK_EQ_I64(t, lst("c", 8, e, &n, &more), E_OK);
    CHECK_EQ_U64(t, n, 0);
    CHECK(t, !more);
    CHECK_EQ_I64(t, lst("zzz", 8, e, &n, &more), E_OK);
    CHECK_EQ_U64(t, n, 0);
    CHECK(t, !more);
    CHECK_EQ_I64(t, lst(".x", 8, e, &n, &more), E_OK);
    CHECK_EQ_U64(t, n, 4);
    CHECK_EQ_I64(t, lst("/", 8, e, &n, &more), E_OK);
    CHECK_EQ_U64(t, n, 4);
    CHECK_EQ_I64(t, g_k.ops->list(g_k.ctx, nul_after, e, 8, &n, &more), E_OK);
    joined(e, n, names);
    CHECK_EQ_STR(t, names, "a0,b,c");
    memset(longafter, 'a', 100);
    longafter[100] = 0;
    CHECK_EQ_I64(t, lst(longafter, 8, e, &n, &more), E_OK);
    joined(e, n, names);
    CHECK_EQ_STR(t, names, "b,c");
    CHECK_EQ_I64(t, lst("\x80", 8, e, &n, &more), E_OK);
    CHECK_EQ_U64(t, n, 0);
}

static void t_single_steps(ctest_t *t) {
    ports_kfs_dirent_t *e = g_e;
    uint32_t n = 0, seen = 0;
    bool more = true;
    core_str_t after = {NULL, 0};
    CHECK(t, rig(NF, CAP));
    CHECK_EQ_I64(t, put("e", "1"), E_OK);
    CHECK_EQ_I64(t, put("c", "1"), E_OK);
    CHECK_EQ_I64(t, put("a", "1"), E_OK);
    while (more && seen < 6) {
        CHECK_EQ_I64(t, g_k.ops->list(g_k.ctx, after, e, 1, &n, &more), E_OK);
        CHECK_EQ_U64(t, n, 1);
        CHECK_EQ_U64(t, more, seen < 2u);
        if (n != 1) break;
        CHECK_EQ_STR(t, e[0].name, seen == 0 ? "a" : (seen == 1 ? "c" : "e"));
        after.ptr = e[0].name;
        after.len = e[0].name_len;
        seen++;
    }
    CHECK_EQ_U64(t, seen, 3);
}

static void t_list_costs_nothing(ctest_t *t) {
    ports_kfs_dirent_t *e = g_e;
    uint32_t n = 0;
    bool more = false;
    CHECK(t, rig(NF, CAP));
    CHECK_EQ_I64(t, put("a", "1"), E_OK);
    CHECK_EQ_I64(t, del("a"), E_OK);
    CHECK_EQ_I64(t, put("b", "1"), E_OK);
    CHECK_EQ_I64(t, lst("", 4, e, &n, &more), E_OK);
    CHECK_EQ_U64(t, n, 1);
    CHECK_EQ_STR(t, e[0].name, "b");
    CHECK_EQ_U64(t, simfs_steps(&g_fs), 10);
    CHECK_EQ_U64(t, simfs_fsyncs(&g_fs), 5);
}

static void t_no_temp_listed(ctest_t *t) {
    CHECK(t, rig(NF, CAP));
    CHECK_EQ_I64(t, put("a", "old"), E_OK);
    CHECK(t, arm(SIMFS_FAULT_FSYNC_IO, 1));
    CHECK_EQ_I64(t, put("a", "new"), E_IO);
    want_snap(t, "a=old;");
    CHECK(t, arm(SIMFS_FAULT_RENAME_IO, 1));
    CHECK_EQ_I64(t, put("b", "new"), E_IO);
    want_snap(t, "a=old;");
    CHECK(t, arm(SIMFS_FAULT_CRASH, 2));
    CHECK_EQ_I64(t, put("c", "new"), E_IO);
    want_snap(t, "a=old;");
    CHECK(t, arm(SIMFS_FAULT_CRASH, 3));
    CHECK_EQ_I64(t, put("a", "new"), E_IO);
    want_snap(t, "a=old;");
    CHECK(t, arm(SIMFS_FAULT_FSYNC_IO, 2));
    CHECK_EQ_I64(t, put("a", "new"), E_IO);
    want_snap(t, "a=old;");
    CHECK_EQ_I64(t, put("a", "new"), E_OK);
    want_snap(t, "a=new;");
}

CTEST_SUITE("simfs_list",
    {"empty_dir", t_empty_dir},
    {"order", t_order},
    {"fields", t_fields},
    {"paging", t_paging},
    {"after_rule", t_after_rule},
    {"single_steps", t_single_steps},
    {"list_costs_nothing", t_list_costs_nothing},
    {"no_temp_listed", t_no_temp_listed})
