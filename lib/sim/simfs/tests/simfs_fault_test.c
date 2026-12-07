/* Tests for simfs.h: each scripted fault against a client making kfs calls: FSYNC_IO and RENAME_IO (the call
 * fails and is rolled back), TORN_APPEND (a torn tail stays, visible and durable), NO_SPACE (a persistent byte
 * limit) and how arming, counting, one-shot behaviour and disarming work. Public header and the kfs table
 * only. */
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

static bool arm(simfs_fault_kind_t k, uint64_t arg) {
    simfs_fault_t f = {k, arg};
    return simfs_fault(&g_fs, &f);
}



#define NOPS 5u

typedef struct fscen_t {
    uint32_t nk;         /* how many fsync steps the call has */
    uint32_t steps[2];   /* steps attempted when the k-th fsync fails */
} fscen_t;

static char g_pat[CAP];

static ports_kfs_dirent_t g_e[16];

static const char BASE[] = "a=OLD;z=zz;";

static const fscen_t k_fs[NOPS] = {
    {2, {2, 4}}, /* replace existing */
    {2, {2, 4}}, /* replace missing */
    {1, {2, 0}}, /* append existing */
    {2, {2, 3}}, /* append that creates */
    {1, {2, 0}}, /* remove */
};

static bool base_fs(void) {
    return rig(NF, CAP) && g_k.ops->replace(g_k.ctx, S("a"), "OLD", 3, 0640) == E_OK && put("z", "zz") == E_OK;
}

static kerr_t do_op(unsigned which) {
    switch (which) {
    case 0: return g_k.ops->replace(g_k.ctx, S("a"), "NEW", 3, 0604);
    case 1: return g_k.ops->replace(g_k.ctx, S("b"), "NEW", 3, 0604);
    case 2: return app("a", "+X");
    case 3: return app("b", "+X");
    default: return del("a");
    }
}

static void fsync_at(ctest_t *t, unsigned w, unsigned k) {
    uint64_t s0, f0;
    CHECK(t, base_fs());
    s0 = simfs_steps(&g_fs);
    f0 = simfs_fsyncs(&g_fs);
    CHECK(t, arm(SIMFS_FAULT_FSYNC_IO, k));
    CHECK_EQ_I64(t, do_op(w), E_IO);
    CHECK_EQ_U64(t, simfs_steps(&g_fs) - s0, k_fs[w].steps[k - 1u]);
    CHECK_EQ_U64(t, simfs_fsyncs(&g_fs) - f0, k);
    want_snap(t, BASE);
    CHECK_EQ_U64(t, modeof("a"), 0640);
    CHECK_EQ_U64(t, freeb(), CAP - 5u);
    want_snap(t, BASE);
    CHECK_EQ_I64(t, do_op(w), E_OK); /* one-shot */
}

static void t_fsync_io_every_call(ctest_t *t) {
    unsigned w, k;
    for (w = 0; w < NOPS; w++) {
        for (k = 1; k <= k_fs[w].nk; k++) fsync_at(t, w, k);
    }
}

static void t_fsync_counts_across_calls(ctest_t *t) {
    CHECK(t, base_fs());
    CHECK(t, arm(SIMFS_FAULT_FSYNC_IO, 5));
    CHECK_EQ_I64(t, put("n", "1"), E_OK);  /* fsyncs 1, 2 */
    CHECK_EQ_I64(t, app("n", "2"), E_OK);  /* 3 */
    CHECK_EQ_I64(t, del("z"), E_OK);       /* 4 */
    CHECK_EQ_I64(t, put("n", "3"), E_IO);  /* 5: the temp fsync */
    want_snap(t, "a=OLD;n=12;");
    CHECK_EQ_I64(t, put("n", "3"), E_OK);
    want(t, "n", "3");
}

static void t_fsync_ignores_other_calls(ctest_t *t) {
    char buf[8];
    size_t n = 0;
    ports_kfs_dirent_t *e = g_e;
    uint32_t cnt = 0;
    bool more = false;
    CHECK(t, base_fs());
    CHECK(t, arm(SIMFS_FAULT_FSYNC_IO, 1));
    CHECK_EQ_I64(t, get("a", buf, sizeof buf, &n), E_OK);
    CHECK_EQ_I64(t, g_k.ops->list(g_k.ctx, S(""), e, 2, &cnt, &more), E_OK);
    CHECK_EQ_U64(t, freeb(), CAP - 5u);
    CHECK_EQ_I64(t, del("nope"), E_NF);
    CHECK_EQ_I64(t, put(".x", "1"), E_NAME);
    CHECK_EQ_I64(t, g_k.ops->replace(g_k.ctx, S("x"), NULL, 2, 0644), E_ARG);
    CHECK_EQ_I64(t, g_k.ops->append_sync(g_k.ctx, S("a"), NULL, 0), E_OK);
    CHECK_EQ_I64(t, del("a"), E_IO);
    want_snap(t, BASE);
}

static void t_fsync_rearm_replaces(ctest_t *t) {
    CHECK(t, base_fs());
    CHECK(t, arm(SIMFS_FAULT_FSYNC_IO, 1));
    CHECK(t, arm(SIMFS_FAULT_FSYNC_IO, 3));
    CHECK_EQ_I64(t, app("a", "1"), E_OK);
    CHECK_EQ_I64(t, app("a", "2"), E_OK);
    CHECK_EQ_I64(t, app("a", "3"), E_IO);
    want(t, "a", "OLD12");
}

static void t_rename_io(ctest_t *t) {
    uint64_t s0, f0;
    unsigned w;
    for (w = 0; w < 2; w++) {
        CHECK(t, base_fs());
        s0 = simfs_steps(&g_fs);
        f0 = simfs_fsyncs(&g_fs);
        CHECK(t, arm(SIMFS_FAULT_RENAME_IO, 1));
        CHECK_EQ_I64(t, do_op(w), E_IO);
        CHECK_EQ_U64(t, simfs_steps(&g_fs) - s0, 3);
        CHECK_EQ_U64(t, simfs_fsyncs(&g_fs) - f0, 1);
        want_snap(t, BASE);
        CHECK_EQ_U64(t, modeof("a"), 0640);
        CHECK_EQ_U64(t, freeb(), CAP - 5u);
        want_snap(t, BASE);
        CHECK_EQ_I64(t, do_op(w), E_OK);
    }
}

static void t_rename_counts_replaces_only(ctest_t *t) {
    CHECK(t, base_fs());
    CHECK(t, arm(SIMFS_FAULT_RENAME_IO, 2));
    CHECK_EQ_I64(t, app("a", "+"), E_OK);
    CHECK_EQ_I64(t, del("z"), E_OK);
    CHECK_EQ_I64(t, put("a", "1"), E_OK);
    CHECK_EQ_I64(t, put("a", "2"), E_IO);
    want(t, "a", "1");
    CHECK_EQ_I64(t, put("a", "2"), E_OK);
    want(t, "a", "2");
}

static void t_torn_append(ctest_t *t) {
    uint64_t s0, f0;
    CHECK(t, base_fs());
    s0 = simfs_steps(&g_fs);
    f0 = simfs_fsyncs(&g_fs);
    CHECK(t, arm(SIMFS_FAULT_TORN_APPEND, 3));
    CHECK_EQ_I64(t, app("a", "ABCDEFG"), E_IO);
    want(t, "a", "OLDABC");
    CHECK_EQ_U64(t, simfs_steps(&g_fs) - s0, 1);
    CHECK_EQ_U64(t, simfs_fsyncs(&g_fs) - f0, 0);
    CHECK_EQ_U64(t, freeb(), CAP - 8u);
    CHECK(t, arm(SIMFS_FAULT_CRASH, 1)); /* the torn tail is durable: a crash keeps it */
    CHECK_EQ_I64(t, app("a", "Q"), E_IO);
    want(t, "a", "OLDABC");
    CHECK_EQ_I64(t, app("a", "!"), E_OK); /* one-shot; appends after the torn tail */
    want(t, "a", "OLDABC!");
    want(t, "z", "zz");
}

static void t_torn_append_creates(ctest_t *t) {
    CHECK(t, base_fs());
    CHECK(t, arm(SIMFS_FAULT_TORN_APPEND, 2));
    CHECK_EQ_I64(t, app("n", "WXYZ"), E_IO);
    want(t, "n", "WX");
    CHECK_EQ_U64(t, modeof("n"), 0600);
    CHECK(t, arm(SIMFS_FAULT_CRASH, 1));
    CHECK_EQ_I64(t, app("n", "Q"), E_IO);
    want(t, "n", "WX");
    CHECK(t, arm(SIMFS_FAULT_TORN_APPEND, 0));
    CHECK_EQ_I64(t, app("e", "Q"), E_IO);
    want(t, "e", "");
    CHECK(t, arm(SIMFS_FAULT_CRASH, 1));
    CHECK_EQ_I64(t, app("z", "Q"), E_IO);
    want(t, "e", "");
    want_snap(t, "a=OLD;e=;n=WX;z=zz;");
}

static void t_torn_waits_for_a_long_enough_append(ctest_t *t) {
    CHECK(t, base_fs());
    CHECK(t, arm(SIMFS_FAULT_TORN_APPEND, 5));
    CHECK_EQ_I64(t, app("a", "12345"), E_OK);
    CHECK_EQ_I64(t, app("a", "xy"), E_OK);
    CHECK_EQ_I64(t, g_k.ops->append_sync(g_k.ctx, S("a"), NULL, 0), E_OK);
    CHECK_EQ_I64(t, put("a", "REPLACED"), E_OK);
    CHECK_EQ_I64(t, app("a", "123456"), E_IO);
    want(t, "a", "REPLACED12345");
    CHECK_EQ_I64(t, app("a", "123456"), E_OK);
}

static void t_no_space_fault(ctest_t *t) {
    CHECK(t, rig(NF, CAP));
    CHECK(t, arm(SIMFS_FAULT_NO_SPACE, 10));
    CHECK_EQ_U64(t, freeb(), 10);
    CHECK_EQ_I64(t, app("a", "123456"), E_OK);
    CHECK_EQ_U64(t, freeb(), 4);
    CHECK_EQ_I64(t, app("a", "78901"), E_NOSP);
    want(t, "a", "123456");
    CHECK_EQ_I64(t, app("a", "7890"), E_OK);
    CHECK_EQ_U64(t, freeb(), 0);
    CHECK_EQ_I64(t, put("a", "x"), E_NOSP);
    CHECK_EQ_I64(t, put("b", "x"), E_NOSP);
    CHECK_EQ_I64(t, del("a"), E_OK);
    CHECK_EQ_I64(t, put("b", "0123456789"), E_OK);
    CHECK_EQ_I64(t, put("b", "01"), E_NOSP);
    CHECK_EQ_I64(t, put("b", "0"), E_NOSP);
    CHECK(t, arm(SIMFS_FAULT_NONE, 0));
    CHECK_EQ_I64(t, put("b", "01"), E_OK);
    CHECK_EQ_U64(t, freeb(), CAP - 2u);
}

static void t_no_space_fault_rearm_and_limits(ctest_t *t) {
    CHECK(t, rig(NF, 100));
    CHECK_EQ_I64(t, put("a", "0123456789"), E_OK);
    CHECK(t, arm(SIMFS_FAULT_NO_SPACE, 15));
    CHECK_EQ_U64(t, freeb(), 5);
    CHECK_EQ_I64(t, app("a", "012345"), E_NOSP);
    CHECK(t, arm(SIMFS_FAULT_NO_SPACE, 12));
    CHECK_EQ_U64(t, freeb(), 2);
    CHECK_EQ_I64(t, app("a", "012"), E_NOSP);
    CHECK_EQ_I64(t, app("a", "01"), E_OK);
    CHECK(t, arm(SIMFS_FAULT_NO_SPACE, 5));
    CHECK_EQ_U64(t, freeb(), 0);
    CHECK_EQ_I64(t, app("a", "0"), E_NOSP);
    CHECK_EQ_I64(t, g_k.ops->append_sync(g_k.ctx, S("a"), NULL, 0), E_OK);
    CHECK(t, arm(SIMFS_FAULT_NO_SPACE, 1000));
    CHECK_EQ_U64(t, freeb(), 88);
    CHECK_EQ_I64(t, g_k.ops->append_sync(g_k.ctx, S("a"), g_pat, 89), E_NOSP);
    CHECK_EQ_I64(t, g_k.ops->append_sync(g_k.ctx, S("a"), g_pat, 88), E_OK);
    CHECK_EQ_U64(t, freeb(), 0);
    CHECK_EQ_I64(t, app("a", "1"), E_NOSP);
}

static void t_faults_are_independent(ctest_t *t) {
    CHECK(t, base_fs());
    CHECK(t, arm(SIMFS_FAULT_FSYNC_IO, 2));
    CHECK(t, arm(SIMFS_FAULT_RENAME_IO, 1));
    CHECK_EQ_I64(t, put("n", "1"), E_IO); /* fsync 1 ok, then the rename fails */
    gone(t, "n");
    CHECK_EQ_I64(t, put("n", "2"), E_IO); /* the temp fsync is now fsync 2 */
    gone(t, "n");
    CHECK_EQ_I64(t, put("n", "3"), E_OK);
    want(t, "n", "3");
}

static void t_none_disarms_all(ctest_t *t) {
    CHECK(t, base_fs());
    CHECK(t, arm(SIMFS_FAULT_FSYNC_IO, 1));
    CHECK(t, arm(SIMFS_FAULT_RENAME_IO, 1));
    CHECK(t, arm(SIMFS_FAULT_TORN_APPEND, 0));
    CHECK(t, arm(SIMFS_FAULT_CRASH, 1));
    CHECK(t, arm(SIMFS_FAULT_NO_SPACE, 0));
    CHECK(t, arm(SIMFS_FAULT_NONE, 0));
    CHECK_EQ_I64(t, put("n", "1"), E_OK);
    CHECK_EQ_I64(t, app("n", "2"), E_OK);
    CHECK_EQ_I64(t, del("n"), E_OK);
    CHECK_EQ_U64(t, freeb(), CAP - 5u);
}

static void t_init_disarms(ctest_t *t) {
    CHECK(t, base_fs());
    CHECK(t, arm(SIMFS_FAULT_FSYNC_IO, 1));
    CHECK(t, arm(SIMFS_FAULT_NO_SPACE, 0));
    CHECK(t, simfs_init(&g_fs, g_raw + GUARD, g_bytes, NF, CAP));
    CHECK_EQ_I64(t, put("n", "1"), E_OK);
    want_snap(t, "n=1;");
}

CTEST_SUITE("simfs_fault",
    {"fsync_io_every_call", t_fsync_io_every_call},
    {"fsync_counts_across_calls", t_fsync_counts_across_calls},
    {"fsync_ignores_other_calls", t_fsync_ignores_other_calls},
    {"fsync_rearm_replaces", t_fsync_rearm_replaces},
    {"rename_io", t_rename_io},
    {"rename_counts_replaces_only", t_rename_counts_replaces_only},
    {"torn_append", t_torn_append},
    {"torn_append_creates", t_torn_append_creates},
    {"torn_waits_for_a_long_enough_append", t_torn_waits_for_a_long_enough_append},
    {"no_space_fault", t_no_space_fault},
    {"no_space_fault_rearm_and_limits", t_no_space_fault_rearm_and_limits},
    {"faults_are_independent", t_faults_are_independent},
    {"none_disarms_all", t_none_disarms_all},
    {"init_disarms", t_init_disarms})
