#include "lib/io/posix_fs/tests/sweep.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>

static kit_rig_t g_rig;

ports_kfs_err_t sw_map(int err) {
    return (err == ENOSPC || err == EDQUOT || err == EFBIG) ? PORTS_KFS_E_NO_SPACE : PORTS_KFS_E_IO;
}

size_t sw_count(const char *clean_log, size_t upto, char letter) {
    size_t n = 0;
    for (size_t i = 0; i < upto; i++) {
        n += (clean_log[i] == letter) ? 1u : 0u;
    }
    return n;
}

static void common(ctest_t *t, kit_rig_t *r, const sw_op_t *op, const char *what) {
    (void)op;
    if (kf_open_fds(&r->kf) != 0u || r->kf.iters != 0u || r->kf.bad_calls != 0u || r->kf.unsynced_renames != 0u ||
        !r->kf.dir_open) {
        printf("sweep %s: fds=%zu iters=%u bad=%u unsynced=%u dir_open=%d\n", what, kf_open_fds(&r->kf), r->kf.iters,
               r->kf.bad_calls, r->kf.unsynced_renames, r->kf.dir_open ? 1 : 0);
    }
    CHECK_EQ_U64(t, kf_open_fds(&r->kf), 0);
    CHECK_EQ_U64(t, r->kf.iters, 0);
    CHECK_EQ_U64(t, r->kf.bad_calls, 0);
    CHECK_EQ_U64(t, r->kf.unsynced_renames, 0);
    CHECK(t, r->kf.dir_open);
}

static void verify(ctest_t *t, const sw_op_t *op, const sw_expect_t *x, const char *want_log, ports_kfs_err_t got) {
    char what[64];
    (void)snprintf(what, sizeof what, "%s k=%zu %c", op->name, x->k, x->letter == 0 ? '-' : x->letter);
    if (got != x->status || strcmp(kf_log(&g_rig.kf), want_log) != 0) {
        printf("sweep %s: status %d want %d, log '%s' want '%s'\n", what, (int)got, (int)x->status,
               kf_log(&g_rig.kf), want_log);
    }
    CHECK_EQ_I64(t, got, x->status);
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), want_log);
    common(t, &g_rig, op, what);
    op->check(t, &g_rig, x);
}

static void run_one(ctest_t *t, const sw_op_t *op, size_t k, int err, bool eintr) {
    char want[KF_LOG + 1u];
    size_t len = strlen(op->clean_log);
    sw_expect_t x = {PORTS_KFS_OK, true, "", op->clean_log[k - 1u], k};
    kit_rig_open(t, &g_rig);
    op->seed(&g_rig);
    kf_log_reset(&g_rig.kf);
    kf_fail(&g_rig.kf, (unsigned)k, 1u, err);
    ports_kfs_err_t got = op->act(&g_rig);
    bool immune = x.letter == 'C' || x.letter == 'E';
    if (!eintr && !immune) {
        op->expect(op, k, err, &x);
    }
    if (x.cont) {
        size_t dup = (eintr && !immune) ? 1u : 0u;
        (void)snprintf(want, sizeof want, "%.*s%.*s%s", (int)k, op->clean_log, (int)dup, op->clean_log + k - 1u,
                       op->clean_log + k);
        (void)len;
    } else {
        (void)snprintf(want, sizeof want, "%.*s%s", (int)k, op->clean_log, x.tail);
    }
    verify(t, op, &x, want, got);
}

static const int k_errs[] = {EIO, ENOSPC, EDQUOT, EFBIG, ENOENT, EBADF};

void sw_run(ctest_t *t, const sw_op_t *op) {
    sw_expect_t clean = {PORTS_KFS_OK, true, "", 0, 0};
    kit_rig_open(t, &g_rig);
    op->seed(&g_rig);
    kf_log_reset(&g_rig.kf);
    verify(t, op, &clean, op->clean_log, op->act(&g_rig));
    for (size_t k = 1; k <= strlen(op->clean_log); k++) {
        for (size_t e = 0; e < sizeof k_errs / sizeof k_errs[0]; e++) {
            run_one(t, op, k, k_errs[e], false);
        }
        run_one(t, op, k, EINTR, true);
    }
}
