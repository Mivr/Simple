/* Tests for simfs.h: the module stays inside the storage it was given and keeps every file's bytes intact.
 * The storage is exactly simfs_storage_bytes(...) long and sits in a bigger buffer with canary bytes right
 * behind it (and in front). After every shrinking replace, growing replace, append, remove and a churn of
 * mixed calls, the canaries are checked and EVERY file is read back and compared (so a move that clobbers a
 * neighbour's bytes fails). Public header and the kfs table only. */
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

static simfs_t g_fs;
static ports_kfs_t g_k;
static size_t g_bytes;



static core_str_t S(const char *c) {
    core_str_t s = {c, strlen(c)};
    return s;
}

static kerr_t del(const char *nm) {
    return g_k.ops->remove(g_k.ctx, S(nm));
}

static uint64_t freeb(void) {
    uint64_t v = 0xDEADBEEFu;
    return g_k.ops->free_bytes(g_k.ctx, &v) == E_OK ? v : 0xDEADBEEFu;
}



#define SNF 6u
#define SCAP 600u
#define FRONT 64u
#define BACK 512u

static _Alignas(16) unsigned char g_big[FRONT + STORE_MAX + BACK];
static unsigned char g_exp[SNF][SCAP];
static size_t g_elen[SNF];
static bool g_epresent[SNF];
static unsigned char g_got[SCAP + 1u];
static unsigned char g_src[SCAP];
static const char *const k_nm[SNF] = {"f0", "f1", "f2", "f3", "f4", "f5"};

/* Position-dependent, so a block of canary bytes copied over canary bytes at another offset is noticed. */
static unsigned char canary(size_t i) {
    return (unsigned char)(i * 37u + 11u);
}

static bool big_rig(void) {
    size_t b = simfs_storage_bytes(SNF, SCAP);
    if (b == 0 || b > STORE_MAX) return false;
    size_t i;
    for (i = 0; i < sizeof g_big; i++) g_big[i] = canary(i);
    memset(g_epresent, 0, sizeof g_epresent);
    memset(g_elen, 0, sizeof g_elen);
    g_bytes = b;
    if (!simfs_init(&g_fs, g_big + FRONT, b, SNF, SCAP)) return false;
    g_k = simfs_port(&g_fs);
    return true;
}

static bool canaries_ok(void) {
    size_t i;
    for (i = 0; i < FRONT; i++) {
        if (g_big[i] != canary(i)) return false;
    }
    for (i = 0; i < BACK; i++) {
        if (g_big[FRONT + g_bytes + i] != canary(FRONT + g_bytes + i)) return false;
    }
    return true;
}

/* Every file reads back as the expectation, the canaries are intact, free_bytes agrees. */
static void verify(ctest_t *t) {
    size_t used = 0, n = 0;
    unsigned i;
    CHECK(t, canaries_ok());
    for (i = 0; i < SNF; i++) {
        kerr_t r = g_k.ops->read_all(g_k.ctx, S(k_nm[i]), g_got, sizeof g_got, &n);
        if (!g_epresent[i]) {
            CHECK_EQ_I64(t, r, E_NF);
            continue;
        }
        used += g_elen[i];
        CHECK_EQ_I64(t, r, E_OK);
        CHECK_EQ_U64(t, n, g_elen[i]);
        if (r == E_OK && n == g_elen[i]) CHECK_EQ_MEM(t, g_got, n, g_exp[i], g_elen[i]);
    }
    CHECK_EQ_U64(t, freeb(), SCAP - used);
}

static void fill(unsigned i, size_t from, size_t n, unsigned seed) {
    size_t k;
    for (k = 0; k < n; k++) g_src[k] = (unsigned char)(seed * 31u + (from + k) * 7u + i * 53u + 1u);
}

static kerr_t op_rep(ctest_t *t, unsigned i, size_t n, unsigned seed) {
    kerr_t r;
    fill(i, 0, n, seed);
    r = g_k.ops->replace(g_k.ctx, S(k_nm[i]), g_src, n, 0644);
    if (r == E_OK) {
        memcpy(g_exp[i], g_src, n);
        g_elen[i] = n;
        g_epresent[i] = true;
    }
    CHECK(t, r == E_OK || r == E_NOSP);
    verify(t);
    return r;
}

static kerr_t op_app(ctest_t *t, unsigned i, size_t n, unsigned seed) {
    kerr_t r;
    size_t old = g_epresent[i] ? g_elen[i] : 0;
    fill(i, old, n, seed);
    r = g_k.ops->append_sync(g_k.ctx, S(k_nm[i]), g_src, n);
    if (r == E_OK) {
        memcpy(g_exp[i] + old, g_src, n);
        g_elen[i] = old + n;
        g_epresent[i] = true;
    }
    CHECK(t, r == E_OK || r == E_NOSP);
    verify(t);
    return r;
}

static void op_del(ctest_t *t, unsigned i) {
    kerr_t r = del(k_nm[i]);
    CHECK_EQ_I64(t, r, g_epresent[i] ? E_OK : E_NF);
    g_epresent[i] = false;
    g_elen[i] = 0;
    verify(t);
}

static void t_exact_storage_canaries(ctest_t *t) {
    CHECK(t, big_rig());
    verify(t);
    CHECK_EQ_I64(t, op_rep(t, 0, 100, 1), E_OK);
    CHECK_EQ_I64(t, op_rep(t, 5, SCAP - 100, 2), E_OK);
    CHECK_EQ_I64(t, op_rep(t, 0, 100, 3), E_NOSP);
    CHECK_EQ_I64(t, op_app(t, 0, 1, 4), E_NOSP);
    op_del(t, 5);
    op_del(t, 0);
    verify(t);
}

static void t_shrinking_replaces(ctest_t *t) {
    static const size_t sz[4] = {70, 31, 5, 0};
    unsigned i, round;
    CHECK(t, big_rig());
    for (i = 0; i < 5; i++) CHECK_EQ_I64(t, op_rep(t, i, 100 + i, i + 1), E_OK);
    for (round = 0; round < 4; round++) {
        for (i = 0; i < 5; i++) CHECK_EQ_I64(t, op_rep(t, (i * 2u) % 5u, sz[round], round * 9u + i), E_OK);
    }
}

static void t_growing_replaces(ctest_t *t) {
    unsigned i, round;
    CHECK(t, big_rig());
    for (i = 0; i < 5; i++) CHECK_EQ_I64(t, op_rep(t, i, 0, i), E_OK);
    for (round = 1; round <= 4; round++) {
        for (i = 0; i < 5; i++) CHECK_EQ_I64(t, op_rep(t, (i * 3u) % 5u, round * 20u + i, round * 11u + i), E_OK);
    }
    CHECK_EQ_I64(t, op_rep(t, 5, 1, 99), E_OK);
}

static void t_removes(ctest_t *t) {
    static const unsigned order[6] = {2, 0, 3, 5, 1, 4};
    unsigned i;
    CHECK(t, big_rig());
    for (i = 0; i < SNF; i++) CHECK_EQ_I64(t, op_rep(t, i, 30 + 17 * i, i + 40), E_OK);
    for (i = 0; i < SNF; i++) {
        op_del(t, order[i]);
        if (i == 2) CHECK_EQ_I64(t, op_rep(t, order[0], 77, 5), E_OK);
    }
    op_del(t, 3);
    for (i = 0; i < SNF; i++) CHECK_EQ_I64(t, op_app(t, i, 10 + i, i), E_OK);
}

static void t_appends_between_neighbours(ctest_t *t) {
    unsigned i, round;
    CHECK(t, big_rig());
    for (i = 0; i < SNF; i++) CHECK_EQ_I64(t, op_rep(t, i, 20, i + 1), E_OK);
    for (round = 0; round < 5; round++) {
        for (i = 0; i < SNF; i++) CHECK_EQ_I64(t, op_app(t, (i + round) % SNF, 3 + round, round), E_OK);
    }
    CHECK_EQ_I64(t, op_rep(t, 2, 4, 7), E_OK);
    CHECK_EQ_I64(t, op_app(t, 0, 9, 8), E_OK);
}

/* The arena is exactly full, so any shrink or remove that moves one byte too many runs past the end of the
 * storage into the canaries (or into a neighbour). */
static void t_full_arena_cycles(ctest_t *t) {
    static const size_t sz[SNF] = {1, 2, 99, 100, 100, 298};
    unsigned i, pass;
    CHECK(t, big_rig());
    for (i = 0; i < SNF; i++) CHECK_EQ_I64(t, op_rep(t, i, sz[i], i + 1), E_OK);
    CHECK_EQ_U64(t, freeb(), 0);
    for (pass = 0; pass < 2; pass++) {
        for (i = 0; i < SNF; i++) {
            CHECK_EQ_I64(t, op_rep(t, i, 0, pass + i), E_OK);
            CHECK_EQ_I64(t, op_app(t, i, sz[i], pass + i + 9u), E_OK);
            CHECK_EQ_U64(t, freeb(), 0);
        }
        for (i = 0; i < SNF; i++) {
            op_del(t, (i * 5u) % SNF);
            CHECK_EQ_I64(t, op_app(t, (i * 5u) % SNF, sz[(i * 5u) % SNF], pass + 20u + i), E_OK);
        }
    }
}

static void t_churn(ctest_t *t) {
    uint64_t rng = 12345;
    unsigned r;
    CHECK(t, big_rig());
    for (r = 0; r < 400; r++) {
        unsigned pick, i;
        size_t n;
        rng = rng * 6364136223846793005ull + 1442695040888963407ull;
        pick = (unsigned)(rng >> 40) % 10u;
        i = (unsigned)(rng >> 33) % SNF;
        n = (size_t)((rng >> 20) % 90u);
        if (pick < 5) (void)op_rep(t, i, n, r);
        else if (pick < 8) (void)op_app(t, i, n % 25u, r);
        else op_del(t, i);
    }
}

CTEST_SUITE("simfs_store",
    {"exact_storage_canaries", t_exact_storage_canaries},
    {"shrinking_replaces", t_shrinking_replaces},
    {"growing_replaces", t_growing_replaces},
    {"removes", t_removes},
    {"appends_between_neighbours", t_appends_between_neighbours},
    {"full_arena_cycles", t_full_arena_cycles},
    {"churn", t_churn})
