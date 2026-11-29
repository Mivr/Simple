/* posix_fs: fault sweeps. Each operation is run once clean, then with EVERY seam call of its promised sequence
 * failing (EIO, ENOSPC, EDQUOT, EFBIG, ENOENT, EBADF) and with each call interrupted once (EINTR). The promised
 * sequences are in posix_fs.h; letters are in kit.h. Public header and the kfs table only. */
#include <errno.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/posix_fs/tests/sweep.h"

#define TMP ".k.tmp" /* the per-key temp name of the key "k" (posix_fs.h) */

static unsigned char g_buf[64];
static size_t g_n;
static ports_kfs_dirent_t g_ent[8];
static uint32_t g_cnt;
static bool g_more;
static uint64_t g_free;

static void seed_none(kit_rig_t *r) { (void)r; }
static void seed_old(kit_rig_t *r) { (void)kf_put(&r->kf, "k", "old", 3); }
static void seed_old_chunk(kit_rig_t *r) { seed_old(r); r->kf.chunk = 2; }
static void seed_old_chunk3(kit_rig_t *r) { seed_old(r); r->kf.chunk = 3; }

/* ---- replace ------------------------------------------------------------------------------------------- */

static ports_kfs_err_t act_replace(kit_rig_t *r) {
    return r->port.ops->replace(r->port.ctx, NM("k"), "NEWDATA", 7, 0640u);
}

static ports_kfs_err_t act_replace_empty(kit_rig_t *r) {
    return r->port.ops->replace(r->port.ctx, NM("k"), NULL, 0, 0644u);
}

static void ex_replace(const sw_op_t *op, size_t k, int err, sw_expect_t *x) {
    (void)op;
    (void)k;
    x->cont = false;
    x->status = sw_map(err);
    x->tail = "";
    if (x->letter == 'W' || x->letter == 'M' || x->letter == 'S') {
        x->tail = "CL"; /* close the temp, then unlink it */
    } else if (x->letter == 'N') {
        x->tail = "L";
    }
}

static void chk_replace(ctest_t *t, kit_rig_t *r, const sw_expect_t *x, const void *nw, size_t nn, bool had_old) {
    bool renamed = x->status == PORTS_KFS_OK || x->letter == 's'; /* a failed final dir fsync keeps the rename */
    CHECK(t, !kf_has(&r->kf, TMP));
    if (renamed) {
        CHECK(t, kf_is(&r->kf, "k", nw, nn));
        CHECK_EQ_U64(t, kf_mode(&r->kf, "k"), nn == 7u ? 0640u : 0644u);
    } else if (had_old) {
        CHECK(t, kf_is(&r->kf, "k", "old", 3));
    } else {
        CHECK(t, !kf_has(&r->kf, "k"));
    }
    CHECK_EQ_U64(t, kf_dent_count(&r->kf), (renamed || had_old) ? 1u : 0u);
    if (x->status == PORTS_KFS_OK) {
        CHECK(t, !r->kf.dir_dirty);
    }
}

static void chk_replace_old(ctest_t *t, kit_rig_t *r, const sw_expect_t *x) { chk_replace(t, r, x, "NEWDATA", 7, true); }
static void chk_replace_new(ctest_t *t, kit_rig_t *r, const sw_expect_t *x) { chk_replace(t, r, x, "NEWDATA", 7, false); }
static void chk_replace_empty(ctest_t *t, kit_rig_t *r, const sw_expect_t *x) { chk_replace(t, r, x, "", 0, true); }

static const sw_op_t k_replace_existing = {"replace_existing", "OWMSCNs", seed_old, act_replace, ex_replace, chk_replace_old};
static const sw_op_t k_replace_new = {"replace_new", "OWMSCNs", seed_none, act_replace, ex_replace, chk_replace_new};
static const sw_op_t k_replace_short = {"replace_short_writes", "OWWWMSCNs", seed_old_chunk3, act_replace, ex_replace, chk_replace_old};
static const sw_op_t k_replace_empty = {"replace_empty", "OMSCNs", seed_old, act_replace_empty, ex_replace, chk_replace_empty};

static void t_replace_existing(ctest_t *t) { sw_run(t, &k_replace_existing); }
static void t_replace_new_name(ctest_t *t) { sw_run(t, &k_replace_new); }
static void t_replace_short_writes(ctest_t *t) { sw_run(t, &k_replace_short); }
static void t_replace_empty(ctest_t *t) { sw_run(t, &k_replace_empty); }

/* ---- append_sync --------------------------------------------------------------------------------------- */

static ports_kfs_err_t act_append(kit_rig_t *r) { return r->port.ops->append_sync(r->port.ctx, NM("k"), "NEW!!", 5); }
static ports_kfs_err_t act_append_empty(kit_rig_t *r) { return r->port.ops->append_sync(r->port.ctx, NM("k"), NULL, 0); }

static void ex_append(const sw_op_t *op, size_t k, int err, sw_expect_t *x) {
    x->cont = false;
    x->status = sw_map(err);
    x->tail = "";
    bool accepted = (x->letter == 'W') ? sw_count(op->clean_log, k - 1u, 'W') > 0u
                                       : sw_count(op->clean_log, strlen(op->clean_log), 'W') > 0u;
    if (x->letter == 'Z') {
        x->tail = "C";
    } else if (x->letter == 'W' || x->letter == 'S' || x->letter == 's') {
        x->tail = accepted ? "TC" : "C"; /* roll back to the previous size when bytes were accepted, then close */
    }
}

static void chk_append(ctest_t *t, kit_rig_t *r, const sw_expect_t *x, bool existed, size_t add) {
    size_t n = 0;
    const unsigned char *p = kf_content(&r->kf, "k", &n);
    if (x->status == PORTS_KFS_OK) {
        CHECK(t, p != NULL && n == (existed ? 3u : 0u) + add);
        CHECK(t, add == 0u || (p != NULL && memcmp(p + n - add, "NEW!!", add) == 0));
        CHECK(t, existed || kf_mode(&r->kf, "k") == 0600u);
        CHECK(t, !r->kf.dir_dirty);
    } else if (existed) {
        CHECK(t, kf_is(&r->kf, "k", "old", 3)); /* rolled back */
    } else if (x->letter == 'A') {
        CHECK(t, p == NULL);
    } else {
        CHECK(t, p != NULL && n == 0u); /* created, rolled back to empty, not removed */
    }
}

static void chk_app_old(ctest_t *t, kit_rig_t *r, const sw_expect_t *x) { chk_append(t, r, x, true, 5); }
static void chk_app_new(ctest_t *t, kit_rig_t *r, const sw_expect_t *x) { chk_append(t, r, x, false, 5); }
static void chk_app_old0(ctest_t *t, kit_rig_t *r, const sw_expect_t *x) { chk_append(t, r, x, true, 0); }
static void chk_app_new0(ctest_t *t, kit_rig_t *r, const sw_expect_t *x) { chk_append(t, r, x, false, 0); }

static const sw_op_t k_app_existing = {"append_existing", "AaZWSC", seed_old, act_append, ex_append, chk_app_old};
static const sw_op_t k_app_short = {"append_short", "AaZWWWSC", seed_old_chunk, act_append, ex_append, chk_app_old};
static const sw_op_t k_app_new = {"append_new", "AZWSsC", seed_none, act_append, ex_append, chk_app_new};
static const sw_op_t k_app_new_empty = {"append_new_empty", "ASsC", seed_none, act_append_empty, ex_append, chk_app_new0};
static const sw_op_t k_app_old_empty = {"append_existing_empty", "AaSC", seed_old, act_append_empty, ex_append, chk_app_old0};

static void t_append_existing(ctest_t *t) { sw_run(t, &k_app_existing); }
static void t_append_short_writes(ctest_t *t) { sw_run(t, &k_app_short); }
static void t_append_new_file(ctest_t *t) { sw_run(t, &k_app_new); }
static void t_append_new_empty(ctest_t *t) { sw_run(t, &k_app_new_empty); }
static void t_append_existing_empty(ctest_t *t) { sw_run(t, &k_app_old_empty); }

/* ---- remove, free_bytes ---------------------------------------------------------------------------------- */

static ports_kfs_err_t act_remove(kit_rig_t *r) { return r->port.ops->remove(r->port.ctx, NM("k")); }

static void ex_remove(const sw_op_t *op, size_t k, int err, sw_expect_t *x) {
    (void)op;
    (void)k;
    x->cont = false;
    x->tail = "";
    x->status = (x->letter == 'L' && err == ENOENT) ? PORTS_KFS_E_NOT_FOUND : sw_map(err);
}

static void chk_remove(ctest_t *t, kit_rig_t *r, const sw_expect_t *x) {
    bool gone = x->status == PORTS_KFS_OK || x->letter == 's'; /* a failed dir fsync keeps the removal */
    CHECK_EQ_I64(t, kf_has(&r->kf, "k") ? 1 : 0, gone ? 0 : 1);
    if (x->status == PORTS_KFS_OK) {
        CHECK(t, !r->kf.dir_dirty);
    }
}

static const sw_op_t k_remove = {"remove", "Ls", seed_old, act_remove, ex_remove, chk_remove};
static void t_remove(ctest_t *t) { sw_run(t, &k_remove); }

static ports_kfs_err_t act_free(kit_rig_t *r) {
    g_free = 77u;
    return r->port.ops->free_bytes(r->port.ctx, &g_free);
}

static void ex_free(const sw_op_t *op, size_t k, int err, sw_expect_t *x) {
    (void)op;
    (void)k;
    x->cont = false;
    x->tail = "";
    x->status = sw_map(err);
}

static void chk_free(ctest_t *t, kit_rig_t *r, const sw_expect_t *x) {
    (void)r;
    CHECK_EQ_U64(t, g_free, x->status == PORTS_KFS_OK ? 1000u * 4096u : 77u);
}

static const sw_op_t k_free = {"free_bytes", "V", seed_none, act_free, ex_free, chk_free};
static void t_free_bytes(ctest_t *t) { sw_run(t, &k_free); }

/* ---- read_all -------------------------------------------------------------------------------------------- */

static ports_kfs_err_t act_read(kit_rig_t *r) {
    memset(g_buf, 0xEE, sizeof g_buf);
    g_n = 99u;
    return r->port.ops->read_all(r->port.ctx, NM("k"), g_buf, sizeof g_buf, &g_n);
}

static void seed_hello(kit_rig_t *r) { (void)kf_put(&r->kf, "k", "hello", 5); }
static void seed_hello_chunk(kit_rig_t *r) { seed_hello(r); r->kf.chunk = 2; }

static void ex_read(const sw_op_t *op, size_t k, int err, sw_expect_t *x) {
    (void)op;
    (void)k;
    x->cont = false;
    x->status = (x->letter == 'r' && err == ENOENT) ? PORTS_KFS_E_NOT_FOUND : sw_map(err);
    x->tail = (x->letter == 'r') ? "" : "C"; /* the descriptor is closed on every later failure */
}

static void chk_read_n(ctest_t *t, const sw_expect_t *x, size_t want, const char *content) {
    if (x->status == PORTS_KFS_OK) {
        CHECK_EQ_U64(t, g_n, want);
        CHECK(t, memcmp(g_buf, content, want) == 0);
    } else if (x->status == PORTS_KFS_E_NOT_FOUND) {
        CHECK_EQ_U64(t, g_n, 99u);
        CHECK_EQ_U64(t, g_buf[0], 0xEEu); /* outputs untouched */
    }
}

static void chk_read(ctest_t *t, kit_rig_t *r, const sw_expect_t *x) { (void)r; chk_read_n(t, x, 5, "hello"); }
static void chk_read_empty(ctest_t *t, kit_rig_t *r, const sw_expect_t *x) { (void)r; chk_read_n(t, x, 0, ""); }

static void seed_empty(kit_rig_t *r) { (void)kf_put(&r->kf, "k", "", 0); }
static const sw_op_t k_read = {"read_all", "rZRC", seed_hello, act_read, ex_read, chk_read};
static const sw_op_t k_read_short = {"read_all_short", "rZRRRC", seed_hello_chunk, act_read, ex_read, chk_read};
static const sw_op_t k_read_empty = {"read_all_empty", "rZC", seed_empty, act_read, ex_read, chk_read_empty};
static void t_read_all(ctest_t *t) { sw_run(t, &k_read); }
static void t_read_all_short_reads(ctest_t *t) { sw_run(t, &k_read_short); }
static void t_read_all_empty_file(ctest_t *t) { sw_run(t, &k_read_empty); }

/* ---- list ------------------------------------------------------------------------------------------------ */

static void seed_list(kit_rig_t *r) {
    (void)kf_put(&r->kf, "b", "22", 2);
    (void)kf_put(&r->kf, TMP, "tmp", 3);
    (void)kf_put(&r->kf, "a", "1", 1);
}

static ports_kfs_err_t act_list(kit_rig_t *r) {
    g_cnt = 99u;
    g_more = true;
    return r->port.ops->list(r->port.ctx, NM(""), g_ent, 8u, &g_cnt, &g_more);
}

static void ex_list(const sw_op_t *op, size_t k, int err, sw_expect_t *x) {
    (void)op;
    (void)k;
    x->cont = false;
    x->status = sw_map(err);
    x->tail = (x->letter == 'X') ? "E" : ""; /* a failed scan releases the iterator */
}

static void chk_list(ctest_t *t, kit_rig_t *r, const sw_expect_t *x) {
    (void)r;
    if (x->status == PORTS_KFS_OK) {
        CHECK_EQ_U64(t, g_cnt, 2);
        CHECK(t, !g_more);
        CHECK_EQ_STR(t, g_ent[0].name, "a");
        CHECK_EQ_STR(t, g_ent[1].name, "b");
        CHECK_EQ_U64(t, g_ent[0].size, 1);
        CHECK_EQ_U64(t, g_ent[1].size, 2);
    } else {
        CHECK_EQ_U64(t, g_cnt, 99u);
    }
}

static const sw_op_t k_list = {"list", "BXXXXXXEQQ", seed_list, act_list, ex_list, chk_list};
static void t_list(ctest_t *t) { sw_run(t, &k_list); }

CTEST_SUITE("posix_fs_sweep",
    {"replace_existing", t_replace_existing},
    {"replace_new_name", t_replace_new_name},
    {"replace_short_writes", t_replace_short_writes},
    {"replace_empty", t_replace_empty},
    {"append_existing", t_append_existing},
    {"append_short_writes", t_append_short_writes},
    {"append_new_file", t_append_new_file},
    {"append_new_empty", t_append_new_empty},
    {"append_existing_empty", t_append_existing_empty},
    {"remove", t_remove},
    {"free_bytes", t_free_bytes},
    {"read_all", t_read_all},
    {"read_all_short_reads", t_read_all_short_reads},
    {"read_all_empty_file", t_read_all_empty_file},
    {"list", t_list})
