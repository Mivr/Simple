/* Tests for simfs.h: read_all, replace, append_sync and remove through the kfs table: round trips, empty
 * files, the TOO_BIG size probe, NOT_FOUND leaving outputs alone, append semantics, remove, binary content and
 * the permission bits. Public header and the kfs table only. */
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



static void t_replace_read(ctest_t *t) {
    CHECK(t, rig(NF, CAP));
    CHECK_EQ_I64(t, put("f", "hello"), E_OK);
    want(t, "f", "hello");
    CHECK_EQ_I64(t, put("f", "a much longer replacement text"), E_OK);
    want(t, "f", "a much longer replacement text");
    CHECK_EQ_I64(t, put("f", "s"), E_OK);
    want(t, "f", "s");
    CHECK_EQ_I64(t, put("g", "other"), E_OK);
    want(t, "f", "s");
    want(t, "g", "other");
    CHECK(t, guards_ok());
}

static void t_empty_files(ctest_t *t) {
    size_t n = 99;
    char c = 'q';
    CHECK(t, rig(NF, CAP));
    CHECK_EQ_I64(t, g_k.ops->replace(g_k.ctx, S("e"), NULL, 0, 0644), E_OK);
    want(t, "e", "");
    CHECK_EQ_I64(t, g_k.ops->read_all(g_k.ctx, S("e"), NULL, 0, &n), E_OK);
    CHECK_EQ_U64(t, n, 0);
    n = 99;
    CHECK_EQ_I64(t, g_k.ops->read_all(g_k.ctx, S("e"), &c, 1, &n), E_OK);
    CHECK_EQ_U64(t, n, 0);
    CHECK_EQ_U64(t, c, 'q');
    CHECK_EQ_I64(t, put("full", "abc"), E_OK);
    CHECK_EQ_I64(t, g_k.ops->replace(g_k.ctx, S("full"), NULL, 0, 0644), E_OK);
    want(t, "full", "");
    want_snap(t, "e=;full=;");
}

static void t_too_big_probe(ctest_t *t) {
    char buf[16];
    size_t n = 1;
    CHECK(t, rig(NF, CAP));
    CHECK_EQ_I64(t, put("f", "0123456789"), E_OK);
    memset(buf, 0x55, sizeof buf);
    CHECK_EQ_I64(t, get("f", buf, 9, &n), E_BIG);
    CHECK_EQ_U64(t, n, 10);
    CHECK_EQ_U64(t, buf[0], 0x55);
    CHECK_EQ_U64(t, buf[9], 0x55);
    n = 1;
    CHECK_EQ_I64(t, g_k.ops->read_all(g_k.ctx, S("f"), NULL, 0, &n), E_BIG);
    CHECK_EQ_U64(t, n, 10);
    n = 1;
    CHECK_EQ_I64(t, get("f", buf, 10, &n), E_OK);
    CHECK_EQ_U64(t, n, 10);
    CHECK_EQ_MEM(t, buf, 10, "0123456789", 10);
    CHECK_EQ_U64(t, buf[10], 0x55);
    n = 1;
    CHECK_EQ_I64(t, get("f", buf, 16, &n), E_OK);
    CHECK_EQ_U64(t, n, 10);
    CHECK_EQ_U64(t, buf[10], 0x55);
}

static void t_not_found(ctest_t *t) {
    char buf[4] = {7, 7, 7, 7};
    size_t n = 123;
    CHECK(t, rig(NF, CAP));
    CHECK_EQ_I64(t, put("here", "x"), E_OK);
    gone(t, "nope");
    CHECK_EQ_I64(t, g_k.ops->read_all(g_k.ctx, S("nope"), NULL, 0, &n), E_NF);
    CHECK_EQ_U64(t, n, 123);
    CHECK_EQ_I64(t, get("here2", buf, 4, &n), E_NF);
    CHECK_EQ_I64(t, get("her", buf, 4, &n), E_NF);
    CHECK_EQ_I64(t, get("heree", buf, 4, &n), E_NF);
    CHECK_EQ_U64(t, n, 123);
    CHECK_EQ_U64(t, buf[0], 7);
}

static void t_append(ctest_t *t) {
    CHECK(t, rig(NF, CAP));
    CHECK_EQ_I64(t, app("log", "one;"), E_OK);
    want(t, "log", "one;");
    CHECK_EQ_I64(t, app("log", "two;"), E_OK);
    CHECK_EQ_I64(t, app("log", "three;"), E_OK);
    want(t, "log", "one;two;three;");
    CHECK_EQ_I64(t, put("rep", "base"), E_OK);
    CHECK_EQ_I64(t, app("rep", "+tail"), E_OK);
    want(t, "rep", "base+tail");
    CHECK_EQ_I64(t, put("rep", "new"), E_OK);
    want(t, "rep", "new");
    CHECK_EQ_I64(t, app("rep", "!"), E_OK);
    want(t, "rep", "new!");
    want(t, "log", "one;two;three;");
}

static void t_append_empty(ctest_t *t) {
    uint64_t steps;
    CHECK(t, rig(NF, CAP));
    CHECK_EQ_I64(t, g_k.ops->append_sync(g_k.ctx, S("new"), NULL, 0), E_OK);
    want(t, "new", "");
    CHECK_EQ_U64(t, modeof("new"), 0600);
    CHECK_EQ_I64(t, app("old", "data"), E_OK);
    steps = simfs_steps(&g_fs);
    CHECK_EQ_I64(t, g_k.ops->append_sync(g_k.ctx, S("old"), NULL, 0), E_OK);
    CHECK_EQ_I64(t, g_k.ops->append_sync(g_k.ctx, S("old"), "ignored", 0), E_OK);
    want(t, "old", "data");
    CHECK_EQ_U64(t, simfs_steps(&g_fs), steps);
    want_snap(t, "new=;old=data;");
}

static void t_remove(ctest_t *t) {
    CHECK(t, rig(NF, CAP));
    CHECK_EQ_I64(t, del("x"), E_NF);
    CHECK_EQ_I64(t, put("x", "1"), E_OK);
    CHECK_EQ_I64(t, put("y", "2"), E_OK);
    CHECK_EQ_I64(t, del("x"), E_OK);
    gone(t, "x");
    want(t, "y", "2");
    CHECK_EQ_I64(t, del("x"), E_NF);
    CHECK_EQ_I64(t, put("x", "again"), E_OK);
    want(t, "x", "again");
    CHECK_EQ_I64(t, del("x"), E_OK);
    CHECK_EQ_I64(t, del("y"), E_OK);
    want_snap(t, "");
    CHECK_EQ_U64(t, freeb(), CAP);
    CHECK_EQ_I64(t, app("x", "z"), E_OK);
    want(t, "x", "z");
}

static void t_binary_content(ctest_t *t) {
    static unsigned char in[300], out[300];
    size_t n = 0, i;
    CHECK(t, rig(NF, CAP));
    for (i = 0; i < sizeof in; i++) in[i] = (unsigned char)(i * 7u + (i >> 3));
    in[0] = 0;
    in[1] = 0xff;
    CHECK_EQ_I64(t, g_k.ops->replace(g_k.ctx, S("bin"), in, 100, 0600), E_OK);
    CHECK_EQ_I64(t, g_k.ops->append_sync(g_k.ctx, S("bin"), in + 100, 200), E_OK);
    CHECK_EQ_I64(t, g_k.ops->read_all(g_k.ctx, S("bin"), out, sizeof out, &n), E_OK);
    CHECK_EQ_U64(t, n, 300);
    CHECK_EQ_MEM(t, out, n, in, sizeof in);
    CHECK_EQ_I64(t, g_k.ops->replace(g_k.ctx, S("bin"), in, 0, 0600), E_OK);
    CHECK_EQ_I64(t, g_k.ops->read_all(g_k.ctx, S("bin"), out, sizeof out, &n), E_OK);
    CHECK_EQ_U64(t, n, 0);
}

static void t_caller_buffer_not_retained(ctest_t *t) {
    char buf[8];
    CHECK(t, rig(NF, CAP));
    memcpy(buf, "abcdefgh", 8);
    CHECK_EQ_I64(t, g_k.ops->replace(g_k.ctx, S("r"), buf, 8, 0644), E_OK);
    CHECK_EQ_I64(t, g_k.ops->append_sync(g_k.ctx, S("a"), buf, 4), E_OK);
    memset(buf, 'Z', sizeof buf);
    want(t, "r", "abcdefgh");
    want(t, "a", "abcd");
}

static void t_modes(ctest_t *t) {
    uint16_t m = 0x4444;
    CHECK(t, rig(NF, CAP));
    CHECK_EQ_I64(t, g_k.ops->replace(g_k.ctx, S("a"), "x", 1, 0644), E_OK);
    CHECK_EQ_U64(t, modeof("a"), 0644);
    CHECK_EQ_I64(t, g_k.ops->replace(g_k.ctx, S("a"), "y", 1, 0100755), E_OK);
    CHECK_EQ_U64(t, modeof("a"), 0755);
    CHECK_EQ_I64(t, g_k.ops->replace(g_k.ctx, S("b"), "y", 1, 07777), E_OK);
    CHECK_EQ_U64(t, modeof("b"), 0777);
    CHECK_EQ_I64(t, g_k.ops->replace(g_k.ctx, S("c"), "y", 1, 0), E_OK);
    CHECK_EQ_U64(t, modeof("c"), 0);
    CHECK_EQ_I64(t, app("d", "x"), E_OK);
    CHECK_EQ_U64(t, modeof("d"), 0600);
    CHECK_EQ_I64(t, g_k.ops->replace(g_k.ctx, S("e"), "x", 1, 0640), E_OK);
    CHECK_EQ_I64(t, app("e", "more"), E_OK);
    CHECK_EQ_U64(t, modeof("e"), 0640);
    CHECK_EQ_I64(t, app("a", "tail"), E_OK);
    CHECK_EQ_U64(t, modeof("a"), 0755);
    CHECK(t, !simfs_mode(&g_fs, S("zz"), &m));
    CHECK_EQ_U64(t, m, 0x4444);
    CHECK_EQ_I64(t, del("a"), E_OK);
    CHECK(t, !simfs_mode(&g_fs, S("a"), &m));
    CHECK_EQ_I64(t, put("a", "n"), E_OK);
    CHECK_EQ_U64(t, modeof("a"), 0644);
}

static void t_many_files(ctest_t *t) {
    char nm[8];
    unsigned i;
    CHECK(t, rig(NF, CAP));
    for (i = 0; i < NF; i++) {
        snprintf(nm, sizeof nm, "f%u", i);
        CHECK_EQ_I64(t, put(nm, nm), E_OK);
    }
    for (i = 0; i < NF; i++) {
        snprintf(nm, sizeof nm, "f%u", i);
        want(t, nm, nm);
    }
    want_snap(t, "f0=f0;f1=f1;f2=f2;f3=f3;f4=f4;f5=f5;f6=f6;f7=f7;");
}

CTEST_SUITE("simfs_rw",
    {"replace_read", t_replace_read},
    {"empty_files", t_empty_files},
    {"too_big_probe", t_too_big_probe},
    {"not_found", t_not_found},
    {"append", t_append},
    {"append_empty", t_append_empty},
    {"remove", t_remove},
    {"binary_content", t_binary_content},
    {"caller_buffer_not_retained", t_caller_buffer_not_retained},
    {"modes", t_modes},
    {"many_files", t_many_files})
