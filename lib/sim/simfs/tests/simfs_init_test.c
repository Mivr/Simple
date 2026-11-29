/* Tests for simfs.h: storage sizing, init validation, the uninitialised and NULL cases, the port table shape,
 * re-init, fault arming validation and the read-only accessors. Public header and the kfs table only. */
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

static bool arm(simfs_fault_kind_t k, uint64_t arg) {
    simfs_fault_t f = {k, arg};
    return simfs_fault(&g_fs, &f);
}



static ports_kfs_dirent_t g_e[16];

static void t_storage_bytes(ctest_t *t) {
    CHECK(t, simfs_storage_bytes(1, 0) >= 64u);
    CHECK(t, simfs_storage_bytes(8, 4096) >= 8u * 64u + 4096u);
    CHECK(t, simfs_storage_bytes(100, 1000000) >= 100u * 64u + 1000000u);
    CHECK(t, simfs_storage_bytes(65535, 0) >= 65535u * 64u);
    CHECK_EQ_U64(t, simfs_storage_bytes(0, 100), 0);
    CHECK_EQ_U64(t, simfs_storage_bytes(65536, 100), 0);
    CHECK_EQ_U64(t, simfs_storage_bytes(4, SIMFS_MAX_IO + 1u), 0);
    CHECK(t, simfs_storage_bytes(4, SIMFS_MAX_IO) >= SIMFS_MAX_IO);
}

static void t_init_fresh(ctest_t *t) {
    char s[64];
    CHECK(t, rig(NF, CAP));
    CHECK_EQ_U64(t, freeb(), CAP);
    CHECK_EQ_U64(t, simfs_steps(&g_fs), 0);
    CHECK_EQ_U64(t, simfs_fsyncs(&g_fs), 0);
    snap(s, sizeof s);
    CHECK_EQ_STR(t, s, "");
    CHECK(t, guards_ok());
}

static void t_init_rejects(ctest_t *t) {
    static simfs_t other;
    size_t b = simfs_storage_bytes(NF, CAP);
    unsigned char *st = g_raw + GUARD;
    CHECK(t, rig(NF, CAP));
    CHECK(t, !simfs_init(NULL, st, b, NF, CAP));
    CHECK(t, !simfs_init(&other, NULL, b, NF, CAP));
    CHECK(t, !simfs_init(&other, st, b - 1u, NF, CAP));
    CHECK(t, !simfs_init(&other, st, 0, NF, CAP));
    CHECK(t, !simfs_init(&other, st + 1, b, NF, CAP));
    CHECK(t, !simfs_init(&other, st + 8, b, NF, CAP));
    CHECK(t, !simfs_init(&other, st, b, 0, CAP));
    CHECK(t, !simfs_init(&other, st, b, 65536u, CAP));
    CHECK(t, !simfs_init(&other, st, 1u << 20, NF, SIMFS_MAX_IO + 1u));
    CHECK(t, simfs_init(&other, st, b, NF, CAP));
}

static void t_init_failure_keeps_fs(ctest_t *t) {
    size_t b;
    CHECK(t, rig(NF, CAP));
    CHECK_EQ_I64(t, put("keep", "me"), E_OK);
    b = simfs_storage_bytes(NF, CAP);
    CHECK(t, !simfs_init(&g_fs, g_raw + GUARD, b - 1u, NF, CAP));
    CHECK(t, !simfs_init(&g_fs, NULL, b, NF, CAP));
    CHECK(t, !simfs_init(&g_fs, g_raw + GUARD, b, 0, CAP));
    want(t, "keep", "me");
    CHECK_EQ_U64(t, simfs_steps(&g_fs), 4);
}

static void t_reinit_starts_over(ctest_t *t) {
    CHECK(t, rig(NF, CAP));
    CHECK_EQ_I64(t, put("a", "123"), E_OK);
    CHECK(t, arm(SIMFS_FAULT_FSYNC_IO, 1));
    CHECK(t, arm(SIMFS_FAULT_NO_SPACE, 0));
    CHECK(t, simfs_init(&g_fs, g_raw + GUARD, g_bytes, NF, CAP));
    gone(t, "a");
    CHECK_EQ_U64(t, simfs_steps(&g_fs), 0);
    CHECK_EQ_U64(t, simfs_fsyncs(&g_fs), 0);
    CHECK_EQ_U64(t, freeb(), CAP);
    CHECK_EQ_I64(t, put("b", "xy"), E_OK);
    CHECK_EQ_I64(t, app("b", "z"), E_OK);
    want(t, "b", "xyz");
}

static void t_zero_state(ctest_t *t) {
    simfs_t z;
    ports_kfs_t k;
    char buf[4];
    size_t n = 5;
    uint32_t cnt = 5;
    bool more = true;
    ports_kfs_dirent_t *e = g_e;
    uint64_t fb = 5;
    uint16_t m = 5;
    core_str_t nm = {"a", 1};
    core_str_t none = {NULL, 0};
    memset(&z, 0, sizeof z);
    k = simfs_port(&z);
    CHECK(t, k.ops != NULL);
    CHECK_EQ_I64(t, k.ops->read_all(k.ctx, nm, buf, sizeof buf, &n), E_ARG);
    CHECK_EQ_I64(t, k.ops->replace(k.ctx, nm, "x", 1, 0644), E_ARG);
    CHECK_EQ_I64(t, k.ops->append_sync(k.ctx, nm, "x", 1), E_ARG);
    CHECK_EQ_I64(t, k.ops->list(k.ctx, none, e, 2, &cnt, &more), E_ARG);
    CHECK_EQ_I64(t, k.ops->remove(k.ctx, nm), E_ARG);
    CHECK_EQ_I64(t, k.ops->free_bytes(k.ctx, &fb), E_ARG);
    CHECK_EQ_U64(t, n, 5);
    CHECK_EQ_U64(t, cnt, 5);
    CHECK_EQ_U64(t, fb, 5);
    CHECK_EQ_U64(t, simfs_steps(&z), 0);
    CHECK_EQ_U64(t, simfs_fsyncs(&z), 0);
    CHECK(t, !simfs_mode(&z, nm, &m));
    CHECK_EQ_U64(t, m, 5);
    {
        simfs_fault_t f = {SIMFS_FAULT_CRASH, 1};
        CHECK(t, !simfs_fault(&z, &f));
    }
    CHECK(t, rig(NF, CAP));
}

static void t_null_ctx(ctest_t *t) {
    ports_kfs_t k = simfs_port(NULL);
    char buf[4];
    size_t n = 0;
    uint64_t fb = 0;
    core_str_t nm = {"a", 1};
    CHECK(t, rig(NF, CAP));
    CHECK_EQ_I64(t, k.ops->read_all(NULL, nm, buf, sizeof buf, &n), E_ARG);
    CHECK_EQ_I64(t, k.ops->free_bytes(NULL, &fb), E_ARG);
    CHECK_EQ_I64(t, k.ops->remove(NULL, nm), E_ARG);
}

static void t_fault_arming(ctest_t *t) {
    simfs_fault_t f = {SIMFS_FAULT_NONE, 0};
    simfs_fault_t bad = {(simfs_fault_kind_t)99, 1};
    CHECK(t, rig(NF, CAP));
    CHECK(t, !simfs_fault(NULL, &f));
    CHECK(t, !simfs_fault(&g_fs, NULL));
    CHECK(t, simfs_fault(&g_fs, &f));
    CHECK(t, !simfs_fault(&g_fs, &bad));
    CHECK(t, !arm(SIMFS_FAULT_FSYNC_IO, 0));
    CHECK(t, !arm(SIMFS_FAULT_RENAME_IO, 0));
    CHECK(t, !arm(SIMFS_FAULT_CRASH, 0));
    CHECK_EQ_I64(t, put("a", "1"), E_OK);
    CHECK_EQ_I64(t, app("a", "2"), E_OK);
    CHECK_EQ_I64(t, del("a"), E_OK);
    CHECK(t, arm(SIMFS_FAULT_NO_SPACE, 0));
    CHECK(t, arm(SIMFS_FAULT_TORN_APPEND, 0));
    CHECK(t, arm(SIMFS_FAULT_FSYNC_IO, 1));
    CHECK(t, arm(SIMFS_FAULT_RENAME_IO, 1));
    CHECK(t, arm(SIMFS_FAULT_CRASH, 1));
    CHECK(t, arm(SIMFS_FAULT_NONE, 7));
    CHECK_EQ_I64(t, put("b", "1"), E_OK);
    CHECK_EQ_U64(t, freeb(), CAP - 1u);
}

static void t_accessors(ctest_t *t) {
    uint16_t m = 0x1234;
    core_str_t nm = {"a", 1};
    CHECK(t, rig(NF, CAP));
    CHECK_EQ_U64(t, simfs_steps(NULL), 0);
    CHECK_EQ_U64(t, simfs_fsyncs(NULL), 0);
    CHECK(t, !simfs_mode(NULL, nm, &m));
    CHECK(t, !simfs_mode(&g_fs, nm, NULL));
    CHECK(t, !simfs_mode(&g_fs, nm, &m));
    CHECK_EQ_I64(t, put("a", "x"), E_OK);
    CHECK(t, simfs_mode(&g_fs, nm, &m));
    CHECK_EQ_U64(t, m, 0644);
    m = 0x1234;
    CHECK(t, !simfs_mode(&g_fs, S(".a"), &m));
    CHECK(t, !simfs_mode(&g_fs, S(""), &m));
    CHECK_EQ_U64(t, m, 0x1234);
}

CTEST_SUITE("simfs_init",
    {"storage_bytes", t_storage_bytes},
    {"init_fresh", t_init_fresh},
    {"init_rejects", t_init_rejects},
    {"init_failure_keeps_fs", t_init_failure_keeps_fs},
    {"reinit_starts_over", t_reinit_starts_over},
    {"zero_state", t_zero_state},
    {"null_ctx", t_null_ctx},
    {"fault_arming", t_fault_arming},
    {"accessors", t_accessors})
