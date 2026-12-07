/* Tests for simfs.h: the step counts of every call, and a crash after EVERY internal step of replace
 * (existing and new name), append_sync (existing and creating), remove and a sequence of appends: the durable
 * state must be exactly the one the header lists. Public header and the kfs
 * table only. */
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
#define MAXK 4u

typedef struct scen_t {
    uint32_t steps;
    const char *state[MAXK]; /* snapshot after a crash following step k+1 */
    uint32_t fsyncs[MAXK];   /* fsync steps among the first k+1 */
} scen_t;

static char g_pat[CAP];

static ports_kfs_dirent_t g_e[16];

static const char BASE[] = "a=OLD;z=zz;";

static const scen_t k_scen[NOPS] = {
    /* 0: replace existing a with NEW, mode 0604 */
    {4, {BASE, BASE, BASE, "a=NEW;z=zz;"}, {0, 1, 1, 2}},
    /* 1: replace missing b with NEW, mode 0604 */
    {4, {BASE, BASE, BASE, "a=OLD;b=NEW;z=zz;"}, {0, 1, 1, 2}},
    /* 2: append "+X" to existing a */
    {2, {BASE, "a=OLD+X;z=zz;"}, {0, 1}},
    /* 3: append "+X" to missing b */
    {3, {BASE, BASE, "a=OLD;b=+X;z=zz;"}, {0, 1, 2}},
    /* 4: remove a */
    {2, {BASE, "z=zz;"}, {0, 1}},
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

static void t_step_counts(ctest_t *t) {
    unsigned w;
    for (w = 0; w < NOPS; w++) {
        uint64_t s0, f0;
        CHECK(t, base_fs());
        s0 = simfs_steps(&g_fs);
        f0 = simfs_fsyncs(&g_fs);
        CHECK_EQ_U64(t, s0, 8);
        CHECK_EQ_U64(t, f0, 4);
        CHECK_EQ_I64(t, do_op(w), E_OK);
        CHECK_EQ_U64(t, simfs_steps(&g_fs) - s0, k_scen[w].steps);
        CHECK_EQ_U64(t, simfs_fsyncs(&g_fs) - f0, k_scen[w].fsyncs[k_scen[w].steps - 1u]);
    }
}

static void t_zero_step_calls(ctest_t *t) {
    char buf[8];
    size_t n = 0;
    ports_kfs_dirent_t *e = g_e;
    uint32_t cnt = 0;
    bool more = false;
    uint64_t s0, f0;
    CHECK(t, base_fs());
    s0 = simfs_steps(&g_fs);
    f0 = simfs_fsyncs(&g_fs);
    CHECK_EQ_I64(t, get("a", buf, sizeof buf, &n), E_OK);
    CHECK_EQ_I64(t, get("a", buf, 1, &n), E_BIG);
    CHECK_EQ_I64(t, get("nope", buf, sizeof buf, &n), E_NF);
    CHECK_EQ_I64(t, g_k.ops->list(g_k.ctx, S(""), e, 2, &cnt, &more), E_OK);
    CHECK_EQ_U64(t, freeb(), CAP - 5u);
    CHECK_EQ_I64(t, del("nope"), E_NF);
    CHECK_EQ_I64(t, put(".bad", "x"), E_NAME);
    CHECK_EQ_I64(t, app("", "x"), E_NAME);
    CHECK_EQ_I64(t, g_k.ops->replace(g_k.ctx, S("x"), NULL, 1, 0644), E_ARG);
    CHECK_EQ_U64(t, simfs_steps(&g_fs), s0);
    CHECK_EQ_U64(t, simfs_fsyncs(&g_fs), f0);
}

static void crash_at(ctest_t *t, unsigned w, unsigned k) {
    uint64_t s0, f0;
    CHECK(t, base_fs());
    s0 = simfs_steps(&g_fs);
    f0 = simfs_fsyncs(&g_fs);
    CHECK(t, arm(SIMFS_FAULT_CRASH, k));
    CHECK_EQ_I64(t, do_op(w), E_IO);
    CHECK_EQ_U64(t, simfs_steps(&g_fs) - s0, k);
    CHECK_EQ_U64(t, simfs_fsyncs(&g_fs) - f0, k_scen[w].fsyncs[k - 1u]);
    want_snap(t, k_scen[w].state[k - 1u]);
    CHECK_EQ_I64(t, put("later", "1"), E_OK); /* the crash point fired once and is gone */
    CHECK_EQ_U64(t, simfs_steps(&g_fs) - s0, k + 4u);
}

static void t_crash_every_step(ctest_t *t) {
    unsigned w, k;
    for (w = 0; w < NOPS; w++) {
        for (k = 1; k <= k_scen[w].steps; k++) crash_at(t, w, k);
    }
}

static void t_crash_keeps_old_mode(ctest_t *t) {
    unsigned k;
    for (k = 1; k <= 4; k++) {
        CHECK(t, base_fs());
        CHECK(t, arm(SIMFS_FAULT_CRASH, k));
        CHECK_EQ_I64(t, do_op(0), E_IO);
        CHECK_EQ_U64(t, modeof("a"), k < 4 ? 0640 : 0604);
        CHECK_EQ_U64(t, modeof("z"), 0644);
    }
    for (k = 1; k <= 3; k++) {
        CHECK(t, base_fs());
        CHECK(t, arm(SIMFS_FAULT_CRASH, k));
        CHECK_EQ_I64(t, do_op(3), E_IO);
        CHECK_EQ_U64(t, modeof("b"), k < 3 ? 0xFFFF : 0600);
    }
}

static void t_crash_frees_temp_space(ctest_t *t) {
    unsigned k;
    for (k = 1; k <= 4; k++) {
        CHECK(t, base_fs());
        CHECK(t, arm(SIMFS_FAULT_CRASH, k));
        CHECK_EQ_I64(t, do_op(0), E_IO);
        CHECK_EQ_U64(t, freeb(), CAP - 5u);
        CHECK_EQ_I64(t, g_k.ops->replace(g_k.ctx, S("a"), g_pat, CAP - 4u, 0644), E_NOSP);
        CHECK_EQ_I64(t, g_k.ops->replace(g_k.ctx, S("a"), g_pat, CAP - 5u, 0644), E_OK);
    }
}

static void t_crash_later_call(ctest_t *t) {
    CHECK(t, base_fs());
    CHECK(t, arm(SIMFS_FAULT_CRASH, 6));
    CHECK_EQ_I64(t, do_op(0), E_OK);
    CHECK_EQ_I64(t, do_op(2), E_IO);
    want_snap(t, "a=NEW+X;z=zz;");
    CHECK_EQ_I64(t, do_op(2), E_OK);
    want_snap(t, "a=NEW+X+X;z=zz;");
}

/* Three appends to one log: crash after step k of the whole sequence. */
static void log_prefix(ctest_t *t, unsigned k) {
    static const char *const durable[8] = {"", "", "", "R0;", "R0;", "R0;R1;", "R0;R1;", "R0;R1;R2;"};
    static const char *const recs[3] = {"R0;", "R1;", "R2;"};
    char want_s[64];
    unsigned i;
    kerr_t r = E_OK;
    CHECK(t, rig(NF, CAP));
    CHECK(t, arm(SIMFS_FAULT_CRASH, k));
    for (i = 0; i < 3 && r == E_OK; i++) r = app("log", recs[i]);
    CHECK_EQ_I64(t, r, E_IO);
    if (durable[k][0] == 0) {
        gone(t, "log");
    } else {
        snprintf(want_s, sizeof want_s, "log=%s;", durable[k]);
        want_snap(t, want_s);
    }
}

static void t_crash_in_append_log(ctest_t *t) {
    unsigned k;
    for (k = 1; k <= 7; k++) log_prefix(t, k);
}

CTEST_SUITE("simfs_crash",
    {"step_counts", t_step_counts},
    {"zero_step_calls", t_zero_step_calls},
    {"crash_every_step", t_crash_every_step},
    {"crash_keeps_old_mode", t_crash_keeps_old_mode},
    {"crash_frees_temp_space", t_crash_frees_temp_space},
    {"crash_later_call", t_crash_later_call},
    {"crash_in_append_log", t_crash_in_append_log})
