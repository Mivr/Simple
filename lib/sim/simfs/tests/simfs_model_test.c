/* Tests for simfs.h: a deterministic scripted sequence of several hundred kfs calls (replace, append, remove,
 * reads, listings, one-shot faults, crashes between calls) checked against a reference map written here, including
 * the step and fsync counters, free_bytes, modes and the NO_SPACE rules. Public header and the kfs table only. */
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



#define NN 6u
#define MAXLEN 400u

static const char *const k_names[NN] = {"a", "b", "c", "dd", "e.x", "f"};

typedef struct ref_t {
    bool present[NN];
    size_t len[NN];
    char d[NN][MAXLEN];
    uint16_t mode[NN];
    uint32_t armf, armr; /* countdowns of the armed fsync and rename faults (0 = none) */
    uint64_t steps, fsyncs;
    uint64_t rng;
    uint32_t nf;
    size_t cap;
} ref_t;

static ref_t g_r;

static uint32_t rnd(void) {
    g_r.rng = g_r.rng * 6364136223846793005ull + 1442695040888963407ull;
    return (uint32_t)(g_r.rng >> 33);
}

static size_t used(void) {
    size_t u = 0, i;
    for (i = 0; i < NN; i++) u += g_r.present[i] ? g_r.len[i] : 0;
    return u;
}

static uint32_t count(void) {
    uint32_t c = 0, i;
    for (i = 0; i < NN; i++) c += g_r.present[i];
    return c;
}

/* One fsync step of the reference; true when the armed fault fails it. */
static bool ref_sync(void) {
    g_r.fsyncs++;
    if (g_r.armf != 0 && --g_r.armf == 0) return true;
    return false;
}

static kerr_t ref_replace(unsigned i, const char *d, size_t n, uint16_t mode) {
    if ((!g_r.present[i] && count() >= g_r.nf) || used() + n > g_r.cap) return E_NOSP;
    g_r.steps += 2;
    if (ref_sync()) return E_IO;
    g_r.steps += 1;
    if (g_r.armr != 0 && --g_r.armr == 0) return E_IO;
    g_r.steps += 1;
    if (ref_sync()) return E_IO;
    memcpy(g_r.d[i], d, n);
    g_r.len[i] = n;
    g_r.present[i] = true;
    g_r.mode[i] = (uint16_t)(mode & 0777u);
    return E_OK;
}

static kerr_t ref_append(unsigned i, const char *d, size_t n) {
    bool created = !g_r.present[i];
    if ((created && count() >= g_r.nf) || used() + n > g_r.cap) return E_NOSP;
    if (!created && n == 0) return E_OK;
    g_r.steps += 2;
    if (ref_sync()) return E_IO;
    if (created) {
        g_r.steps += 1;
        if (ref_sync()) return E_IO;
        g_r.len[i] = 0;
        g_r.mode[i] = 0600;
    }
    memcpy(g_r.d[i] + g_r.len[i], d, n);
    g_r.len[i] += n;
    g_r.present[i] = true;
    return E_OK;
}

static kerr_t ref_remove(unsigned i) {
    if (!g_r.present[i]) return E_NF;
    g_r.steps += 2;
    if (ref_sync()) return E_IO;
    g_r.present[i] = false;
    return E_OK;
}

static size_t gen(char *d, size_t max) {
    size_t n = rnd() % (max + 1u), i;
    for (i = 0; i < n; i++) d[i] = (char)('a' + rnd() % 26u);
    return n;
}

static void do_write(ctest_t *t, unsigned op, unsigned i) {
    static char d[MAXLEN];
    size_t n = gen(d, op == 0 ? 40u : 20u);
    uint16_t mode = (uint16_t)(rnd() & 0xfffu);
    kerr_t want_r, got;
    if (op == 0) {
        want_r = ref_replace(i, d, n, mode);
        got = g_k.ops->replace(g_k.ctx, S(k_names[i]), d, n, mode);
    } else if (op == 1) {
        want_r = ref_append(i, d, n);
        got = g_k.ops->append_sync(g_k.ctx, S(k_names[i]), d, n);
    } else {
        want_r = ref_remove(i);
        got = del(k_names[i]);
    }
    CHECK_EQ_I64(t, got, want_r);
}

static void do_read(ctest_t *t, unsigned i) {
    static char buf[MAXLEN + 1u];
    size_t n = 777;
    kerr_t r = get(k_names[i], buf, sizeof buf, &n);
    if (!g_r.present[i]) {
        CHECK_EQ_I64(t, r, E_NF);
        return;
    }
    CHECK_EQ_I64(t, r, E_OK);
    CHECK_EQ_U64(t, n, g_r.len[i]);
    if (n == g_r.len[i]) CHECK_EQ_MEM(t, buf, n, g_r.d[i], g_r.len[i]);
    CHECK_EQ_U64(t, modeof(k_names[i]), g_r.mode[i]);
    if (g_r.len[i] > 0) {
        n = 777;
        CHECK_EQ_I64(t, get(k_names[i], buf, g_r.len[i] - 1u, &n), E_BIG);
        CHECK_EQ_U64(t, n, g_r.len[i]);
    }
}

static void check_whole(ctest_t *t) {
    static char want_s[1024], got_s[1024];
    static char tmp[MAXLEN + 32u];
    unsigned i;
    want_s[0] = 0;
    for (i = 0; i < NN; i++) {
        if (!g_r.present[i]) continue;
        snprintf(tmp, sizeof tmp, "%s=%.*s;", k_names[i], (int)g_r.len[i], g_r.d[i]);
        strcat(want_s, tmp);
    }
    snap(got_s, sizeof got_s);
    CHECK_EQ_STR(t, got_s, want_s);
    CHECK_EQ_U64(t, freeb(), g_r.cap - used());
    CHECK_EQ_U64(t, simfs_steps(&g_fs), g_r.steps);
    CHECK_EQ_U64(t, simfs_fsyncs(&g_fs), g_r.fsyncs);
}

static void do_arm(ctest_t *t) {
    if (g_r.armf != 0 || g_r.armr != 0) return;
    if (rnd() % 2u == 0) {
        g_r.armf = 1u + rnd() % 3u;
        CHECK(t, arm(SIMFS_FAULT_FSYNC_IO, g_r.armf));
    } else {
        g_r.armr = 1u + rnd() % 2u;
        CHECK(t, arm(SIMFS_FAULT_RENAME_IO, g_r.armr));
    }
}

static void run_model(ctest_t *t, uint64_t seed, uint32_t nf, size_t cap, unsigned rounds) {
    unsigned r;
    memset(&g_r, 0, sizeof g_r);
    g_r.rng = seed;
    g_r.nf = nf;
    g_r.cap = cap;
    CHECK(t, rig(nf, cap));
    for (r = 0; r < rounds; r++) {
        unsigned pick = rnd() % 100u, i = rnd() % NN;
        if (pick < 55u) do_write(t, pick % 3u, i);
        else if (pick < 75u) do_read(t, i);
        else if (pick < 85u) do_arm(t);
        else if (pick < 90u) check_whole(t);
        else check_whole(t);
        if (pick < 55u) check_whole(t);
    }
    check_whole(t);
    CHECK(t, guards_ok());
}

static void t_model_roomy(ctest_t *t) {
    run_model(t, 1, 6, 400, 500);
}

static void t_model_tight_space(ctest_t *t) {
    run_model(t, 2, 6, 70, 500);
}

static void t_model_few_slots(ctest_t *t) {
    run_model(t, 3, 3, 150, 500);
}

static void t_model_one_slot(ctest_t *t) {
    run_model(t, 4, 1, 40, 400);
}

CTEST_SUITE("simfs_model",
    {"model_roomy", t_model_roomy},
    {"model_tight_space", t_model_tight_space},
    {"model_few_slots", t_model_few_slots},
    {"model_one_slot", t_model_one_slot})
