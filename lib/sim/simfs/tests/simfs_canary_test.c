/* Tests for simfs.h: canaries. A client that updates a file the wrong way (remove, then append the new content)
 * must lose data under some crash point that a correct client (replace) survives at every crash point.
 * Proves the simulation can make a known-bad client fail. Public header and the kfs table only. */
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

/* The file has exactly content `d` (read through the port). */
static void want(ctest_t *t, const char *nm, const char *d) {
    static char buf[512];
    size_t n = 9999;
    CHECK_EQ_I64(t, get(nm, buf, sizeof buf, &n), E_OK);
    CHECK_EQ_U64(t, n, strlen(d));
    if (n == strlen(d)) CHECK_EQ_MEM(t, buf, n, d, strlen(d));
}

static bool arm(simfs_fault_kind_t k, uint64_t arg) {
    simfs_fault_t f = {k, arg};
    return simfs_fault(&g_fs, &f);
}



#define OLD_TXT "old-state"
#define NEW_TXT "new-state-longer"

typedef enum state_t { ST_OLD, ST_NEW, ST_LOST, ST_OTHER } state_t;

static bool seed(void) {
    return rig(NF, CAP) && put("cfg", OLD_TXT) == E_OK && put("other", "o") == E_OK;
}

/* What the durable "cfg" is right now (after a crash). */
static state_t cfg_state(void) {
    char buf[64];
    size_t n = 0;
    kerr_t r = get("cfg", buf, sizeof buf, &n);
    if (r == E_NF) return ST_LOST;
    if (r != E_OK) return ST_OTHER;
    if (n == strlen(OLD_TXT) && memcmp(buf, OLD_TXT, n) == 0) return ST_OLD;
    if (n == strlen(NEW_TXT) && memcmp(buf, NEW_TXT, n) == 0) return ST_NEW;
    return ST_OTHER;
}

/* The known-bad client: no temp file, no rename; removes, then writes the new content. Stops at the first error. */
static kerr_t bad_update(const char *content) {
    kerr_t r = del("cfg");
    if (r != E_OK) return r;
    return app("cfg", content);
}

static kerr_t good_update(const char *content) {
    return put("cfg", content);
}

/* Steps a whole update takes on a fresh seeded fs. */
static uint64_t update_steps(bool bad) {
    uint64_t s0;
    if (!seed()) return 0;
    s0 = simfs_steps(&g_fs);
    if ((bad ? bad_update(NEW_TXT) : good_update(NEW_TXT)) != E_OK) return 0;
    return simfs_steps(&g_fs) - s0;
}

typedef struct tally_t {
    unsigned old_n, new_n, lost_n, other_n;
} tally_t;

static tally_t crash_all(ctest_t *t, bool bad, uint64_t steps) {
    tally_t c = {0, 0, 0, 0};
    uint64_t k;
    for (k = 1; k <= steps; k++) {
        state_t s;
        CHECK(t, seed());
        CHECK(t, arm(SIMFS_FAULT_CRASH, k));
        CHECK_EQ_I64(t, bad ? bad_update(NEW_TXT) : good_update(NEW_TXT), E_IO);
        s = cfg_state();
        c.old_n += s == ST_OLD;
        c.new_n += s == ST_NEW;
        c.lost_n += s == ST_LOST;
        c.other_n += s == ST_OTHER;
        want(t, "other", "o");
    }
    return c;
}

static void t_correct_client_survives_every_crash(ctest_t *t) {
    uint64_t steps = update_steps(false);
    tally_t c;
    CHECK_EQ_U64(t, steps, 4);
    c = crash_all(t, false, steps);
    CHECK_EQ_U64(t, c.lost_n, 0);
    CHECK_EQ_U64(t, c.other_n, 0);
    CHECK_EQ_U64(t, c.old_n, 3);
    CHECK_EQ_U64(t, c.new_n, 1);
}

static void t_known_bad_client_loses_data(ctest_t *t) {
    uint64_t steps = update_steps(true);
    tally_t c;
    CHECK_EQ_U64(t, steps, 2 + 3);
    c = crash_all(t, true, steps);
    CHECK(t, c.lost_n > 0);
    CHECK_EQ_U64(t, c.lost_n, 3); /* after the unlink, the unsynced create, the unsynced name */
    CHECK_EQ_U64(t, c.old_n, 1);  /* the unlink was not yet durable */
    CHECK_EQ_U64(t, c.new_n, 1);  /* only the very last step */
    CHECK_EQ_U64(t, c.other_n, 0);
}

static void t_bad_client_is_fine_without_faults(ctest_t *t) {
    CHECK(t, seed());
    CHECK_EQ_I64(t, bad_update(NEW_TXT), E_OK);
    CHECK(t, cfg_state() == ST_NEW);
    CHECK(t, seed());
    CHECK_EQ_I64(t, good_update(NEW_TXT), E_OK);
    CHECK(t, cfg_state() == ST_NEW);
}

static void t_good_client_survives_io_faults(ctest_t *t) {
    unsigned k;
    simfs_fault_kind_t kinds[2] = {SIMFS_FAULT_FSYNC_IO, SIMFS_FAULT_RENAME_IO};
    unsigned f;
    for (f = 0; f < 2; f++) {
        for (k = 1; k <= 2; k++) {
            kerr_t r;
            CHECK(t, seed());
            CHECK(t, arm(kinds[f], k));
            r = good_update(NEW_TXT);
            /* either it failed and the old content is intact, or it succeeded and the new one is */
            CHECK(t, r == E_OK || r == E_IO);
            CHECK(t, cfg_state() == (r == E_OK ? ST_NEW : ST_OLD));
            CHECK(t, cfg_state() == (r == E_OK ? ST_NEW : ST_OLD));
        }
    }
}

CTEST_SUITE("simfs_canary",
    {"correct_client_survives_every_crash", t_correct_client_survives_every_crash},
    {"known_bad_client_loses_data", t_known_bad_client_loses_data},
    {"bad_client_is_fine_without_faults", t_bad_client_is_fine_without_faults},
    {"good_client_survives_io_faults", t_good_client_survives_io_faults})
