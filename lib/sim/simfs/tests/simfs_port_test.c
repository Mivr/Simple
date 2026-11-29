/* Tests for simfs.h: the shape of the table simfs_port returns, checked before anything is called through it
 * (a broken table would crash every other suite). Public header only. */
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



static void t_ops_shape(ctest_t *t) {
    ports_kfs_t k;
    CHECK(t, rig(NF, CAP));
    k = simfs_port(&g_fs);
    CHECK(t, k.ops != NULL);
    if (k.ops == NULL) return;
    CHECK(t, k.ops->read_all != NULL);
    CHECK(t, k.ops->replace != NULL);
    CHECK(t, k.ops->append_sync != NULL);
    CHECK(t, k.ops->list != NULL);
    CHECK(t, k.ops->remove != NULL);
    CHECK(t, k.ops->free_bytes != NULL);
}

static void t_ctx_is_fs(ctest_t *t) {
    ports_kfs_t k;
    CHECK(t, rig(NF, CAP));
    k = simfs_port(&g_fs);
    CHECK(t, k.ctx == (void *)&g_fs);
    CHECK(t, simfs_port(&g_fs).ops == k.ops);
    CHECK(t, simfs_port(&g_fs).ctx == k.ctx);
}

static void t_null_fs_port(ctest_t *t) {
    ports_kfs_t k = simfs_port(NULL);
    CHECK(t, rig(NF, CAP));
    CHECK(t, k.ctx == NULL);
    CHECK(t, k.ops != NULL);
    if (k.ops == NULL) return;
    CHECK(t, k.ops->read_all != NULL && k.ops->replace != NULL && k.ops->append_sync != NULL);
    CHECK(t, k.ops->list != NULL && k.ops->remove != NULL && k.ops->free_bytes != NULL);
}

static void t_two_instances(ctest_t *t) {
    static simfs_t other;
    ports_kfs_t a, b;
    CHECK(t, rig(NF, CAP));
    CHECK(t, simfs_init(&other, g_raw + GUARD, g_bytes, NF, CAP));
    a = simfs_port(&g_fs);
    b = simfs_port(&other);
    CHECK(t, a.ctx != b.ctx);
    CHECK(t, a.ctx == (void *)&g_fs);
    CHECK(t, b.ctx == (void *)&other);
}

CTEST_SUITE("simfs_port",
    {"ops_shape", t_ops_shape},
    {"ctx_is_fs", t_ctx_is_fs},
    {"null_fs_port", t_null_fs_port},
    {"two_instances", t_two_instances})
