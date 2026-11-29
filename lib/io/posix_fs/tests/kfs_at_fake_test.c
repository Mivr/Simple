/* posix_fs: read_at and truncate against the in-memory seam fake (kit.h). The seam sequence is the implementer's
 * (posix_fs.h), so these tests find the calls by their log letters: the argument/name/closed-object checks make
 * no seam call; truncate calls the file fsync after the ftruncate and before OK (also for the same size), never
 * grows the file, maps every seam error, repeats EINTR, ignores a close error, and leaves no descriptor open; a
 * fault injected at EVERY seam call index leaves the length at the old or the new one with the prefix intact.
 * Public header and the kfs table; the fake is inspected through kit.h. */
#include <errno.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/posix_fs/tests/kit.h"
#include "lib/io/posix_fs/tests/kit_int.h"

#define OLD "0123456789"
#define OLDN 10u

static kit_rig_t g_rig;
static unsigned char g_buf[64];

static ports_kfs_err_t tr(const char *name, uint64_t size) {
    return g_rig.port.ops->truncate(g_rig.port.ctx, (core_str_t){name, strlen(name)}, size);
}

static void fresh(ctest_t *t) {
    kit_rig_open(t, &g_rig);
    CHECK(t, kf_put(&g_rig.kf, "k", OLD, OLDN));
    CHECK(t, kf_put(&g_rig.kf, "o", "other", 5));
}

static bool synced(const char *name) {
    int d = kf_find_dent(&g_rig.kf, name);
    return d >= 0 && g_rig.kf.inos[g_rig.kf.dents[d].ino].synced;
}

static void unsync(const char *name) {
    int d = kf_find_dent(&g_rig.kf, name);
    if (d >= 0) {
        g_rig.kf.inos[g_rig.kf.dents[d].ino].synced = false;
    }
}

/* 1-based index of the first seam call with this log letter after position `from` (0-based), 0 if none. */
static unsigned nth_letter(char letter, unsigned from) {
    const char *l = kf_log(&g_rig.kf);
    for (unsigned i = from; l[i] != '\0'; i++) {
        if (l[i] == letter) {
            return i + 1u;
        }
    }
    return 0;
}

static void t_truncate_shrinks_then_fsyncs_the_file(ctest_t *t) {
    unsigned tcall, scall;
    fresh(t);
    unsync("k");
    CHECK_EQ_I64(t, tr("k", 4), PORTS_KFS_OK);
    CHECK(t, kf_is(&g_rig.kf, "k", "0123", 4));
    CHECK(t, kf_is(&g_rig.kf, "o", "other", 5));
    tcall = nth_letter('T', 0);
    scall = nth_letter('S', tcall);
    CHECK(t, tcall > 0u);
    CHECK(t, scall > tcall); /* the file is fsynced after the ftruncate */
    CHECK(t, synced("k"));   /* the new length is durable on OK */
    CHECK_EQ_U64(t, g_rig.kf.bad_calls, 0);
    CHECK_EQ_U64(t, kf_open_fds(&g_rig.kf), 0);
    CHECK_EQ_U64(t, kf_mode(&g_rig.kf, "k"), 0644u);
    CHECK_EQ_U64(t, kf_dent_count(&g_rig.kf), 2);
}

static void t_the_same_size_is_an_ok_noop_that_still_fsyncs(ctest_t *t) {
    fresh(t);
    unsync("k"); /* a change that was not fsynced yet must be made durable by the call */
    CHECK_EQ_I64(t, tr("k", OLDN), PORTS_KFS_OK);
    CHECK(t, kf_is(&g_rig.kf, "k", OLD, OLDN));
    CHECK(t, nth_letter('S', 0) > 0u);
    CHECK(t, synced("k"));
    CHECK_EQ_U64(t, kf_open_fds(&g_rig.kf), 0);
    CHECK_EQ_U64(t, g_rig.kf.bad_calls, 0);
}

static void t_zero_keeps_an_empty_file(ctest_t *t) {
    fresh(t);
    CHECK_EQ_I64(t, tr("k", 0), PORTS_KFS_OK);
    CHECK(t, kf_has(&g_rig.kf, "k"));
    CHECK(t, kf_is(&g_rig.kf, "k", "", 0));
    CHECK_EQ_I64(t, tr("k", 0), PORTS_KFS_OK); /* 0 of 0 */
    CHECK(t, kf_is(&g_rig.kf, "k", "", 0));
    CHECK_EQ_U64(t, kf_dent_count(&g_rig.kf), 2);
}

static void t_larger_size_is_arg_and_touches_nothing(ctest_t *t) {
    fresh(t);
    CHECK_EQ_I64(t, tr("k", OLDN + 1u), PORTS_KFS_E_ARG);
    CHECK(t, nth_letter('T', 0) == 0u && nth_letter('W', 0) == 0u && nth_letter('S', 0) == 0u);
    CHECK_EQ_I64(t, tr("k", UINT64_MAX), PORTS_KFS_E_ARG);
    CHECK_EQ_I64(t, tr("k", 0x100000000ull), PORTS_KFS_E_ARG);
    CHECK(t, kf_is(&g_rig.kf, "k", OLD, OLDN));
    CHECK_EQ_U64(t, g_rig.kf.bad_calls, 0);
    CHECK_EQ_U64(t, kf_open_fds(&g_rig.kf), 0);
    CHECK_EQ_I64(t, tr("k", OLDN), PORTS_KFS_OK); /* control: the size itself passes */
}

static void t_not_found_creates_nothing(ctest_t *t) {
    fresh(t);
    CHECK_EQ_I64(t, tr("nope", 0), PORTS_KFS_E_NOT_FOUND);
    CHECK_EQ_I64(t, tr("nope", 5), PORTS_KFS_E_NOT_FOUND);
    CHECK_EQ_U64(t, kf_dent_count(&g_rig.kf), 2);
    CHECK_EQ_U64(t, kf_open_fds(&g_rig.kf), 0);
    CHECK_EQ_U64(t, g_rig.kf.bad_calls, 0);
    CHECK_EQ_I64(t, tr("k", 3), PORTS_KFS_OK); /* control */
}

static void t_checks_before_any_seam_call(ctest_t *t) {
    static const char *const bad[] = {"", ".", "..", ".hid", "a/b", "a\x01", "a\x7f"};
    size_t n = 99u;
    ports_kfs_t k;
    fresh(t);
    k = g_rig.port;
    memset(g_buf, 0xEE, sizeof g_buf);
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        CHECK_EQ_I64(t, tr(bad[i], 0), PORTS_KFS_E_NAME);
        CHECK_EQ_I64(t, k.ops->read_at(k.ctx, (core_str_t){bad[i], strlen(bad[i])}, 0, g_buf, 4, &n),
                     PORTS_KFS_E_NAME);
    }
    CHECK_EQ_I64(t, tr("a/b", 99), PORTS_KFS_E_NAME); /* the name is checked even for a size that would be ARG */
    CHECK_EQ_I64(t, k.ops->truncate(NULL, (core_str_t){"k", 1}, 0), PORTS_KFS_E_ARG);
    CHECK_EQ_I64(t, k.ops->read_at(NULL, (core_str_t){"k", 1}, 0, g_buf, 4, &n), PORTS_KFS_E_ARG);
    CHECK_EQ_I64(t, k.ops->read_at(k.ctx, (core_str_t){"k", 1}, 0, g_buf, 4, NULL), PORTS_KFS_E_ARG);
    CHECK_EQ_I64(t, k.ops->read_at(k.ctx, (core_str_t){"k", 1}, 0, NULL, 4, &n), PORTS_KFS_E_ARG);
    CHECK_EQ_I64(t, k.ops->read_at(k.ctx, (core_str_t){"a/b", 3}, 0, NULL, 4, &n), PORTS_KFS_E_ARG); /* ARG first */
    CHECK_EQ_U64(t, n, 99u);
    CHECK_EQ_U64(t, g_buf[0], 0xEEu);
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), ""); /* none of them made a seam call */
    CHECK_EQ_I64(t, tr("k", 3), PORTS_KFS_OK); /* control: a valid call does */
    CHECK(t, nth_letter('T', 0) > 0u);
}

static void t_closed_object_is_e_io_without_a_seam_call(ctest_t *t) {
    size_t n = 99u;
    ports_kfs_t k;
    fresh(t);
    k = g_rig.port;
    posix_fs_close(&g_rig.fs);
    kf_log_reset(&g_rig.kf);
    memset(g_buf, 0xEE, sizeof g_buf);
    CHECK_EQ_I64(t, tr("k", 3), PORTS_KFS_E_IO);
    CHECK_EQ_I64(t, k.ops->read_at(k.ctx, (core_str_t){"k", 1}, 0, g_buf, 4, &n), PORTS_KFS_E_IO);
    CHECK_EQ_I64(t, tr("a/b", 3), PORTS_KFS_E_NAME); /* the name check comes before the closed check */
    CHECK_EQ_I64(t, k.ops->read_at(k.ctx, (core_str_t){"a/b", 3}, 0, g_buf, 4, &n), PORTS_KFS_E_NAME);
    CHECK_EQ_I64(t, k.ops->read_at(k.ctx, (core_str_t){"k", 1}, 0, g_buf, 4, NULL), PORTS_KFS_E_ARG);
    CHECK_EQ_U64(t, n, 99u);
    CHECK_EQ_U64(t, g_buf[0], 0xEEu);
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "");
    CHECK(t, kf_is(&g_rig.kf, "k", OLD, OLDN));
}

/* The log of a clean truncate("k", 4), kept for the sweeps (the faulted runs reset the fake's own log). */
static char g_clean[KF_LOG + 1u];

static void record_clean(ctest_t *t) {
    fresh(t);
    CHECK_EQ_I64(t, tr("k", 4), PORTS_KFS_OK);
    (void)strcpy(g_clean, kf_log(&g_rig.kf));
}

/* Runs a truncate to 4 with the seam call `k` failing with -err; returns the status. */
static ports_kfs_err_t faulted(ctest_t *t, unsigned k, int err) {
    fresh(t);
    kf_fail(&g_rig.kf, k, 1, err);
    return tr("k", 4);
}

/* 1-based index of the call that opens the file in the clean log, 0 if none. */
static unsigned open_call(void) {
    for (unsigned i = 0; g_clean[i] != '\0'; i++) {
        if (strchr("rOAa", g_clean[i]) != NULL) {
            return i + 1u;
        }
    }
    return 0;
}

static unsigned clean_letter(char letter, unsigned from) {
    for (unsigned i = from; g_clean[i] != '\0'; i++) {
        if (g_clean[i] == letter) {
            return i + 1u;
        }
    }
    return 0;
}

static void t_a_fault_at_every_seam_call(ctest_t *t) {
    unsigned total, tcall;
    record_clean(t);
    total = (unsigned)strlen(g_clean);
    tcall = clean_letter('T', 0);
    CHECK(t, total >= 3u && tcall > 0u);
    for (unsigned k = 1; k <= total; k++) {
        size_t len = 0;
        ports_kfs_err_t st = faulted(t, k, EIO);
        const unsigned char *c = kf_content(&g_rig.kf, "k", &len);
        /* a close error never changes the result; every other failing call surfaces as E_IO */
        CHECK_EQ_I64(t, st, g_clean[k - 1u] == 'C' ? PORTS_KFS_OK : PORTS_KFS_E_IO);
        CHECK_EQ_U64(t, kf_open_fds(&g_rig.kf), 0);
        CHECK_EQ_U64(t, g_rig.kf.bad_calls, 0);
        CHECK(t, kf_is(&g_rig.kf, "o", "other", 5));
        CHECK(t, c != NULL);
        if (c == NULL) {
            continue;
        }
        if (st == PORTS_KFS_OK) {
            CHECK(t, len == 4u && memcmp(c, "0123", 4) == 0);
        } else {
            /* the old length or the new one, the prefix intact; the old one if the truncation had not happened */
            CHECK(t, (len == OLDN && memcmp(c, OLD, OLDN) == 0) || (len == 4u && memcmp(c, "0123", 4) == 0));
            CHECK(t, k > tcall || len == OLDN);
        }
    }
}

static void t_errno_mapping(ctest_t *t) {
    unsigned tcall;
    record_clean(t);
    tcall = clean_letter('T', 0);
    CHECK_EQ_I64(t, faulted(t, tcall, ENOSPC), PORTS_KFS_E_NO_SPACE);
    CHECK(t, kf_is(&g_rig.kf, "k", OLD, OLDN));
    CHECK_EQ_I64(t, faulted(t, tcall, EDQUOT), PORTS_KFS_E_NO_SPACE);
    CHECK_EQ_I64(t, faulted(t, tcall, EFBIG), PORTS_KFS_E_NO_SPACE);
    CHECK_EQ_I64(t, faulted(t, tcall, EIO), PORTS_KFS_E_IO); /* control */
    CHECK_EQ_I64(t, faulted(t, tcall, EACCES), PORTS_KFS_E_IO);
    CHECK_EQ_I64(t, faulted(t, tcall, ENOENT), PORTS_KFS_E_IO); /* ENOENT is NOT_FOUND only at the open */
    CHECK(t, kf_is(&g_rig.kf, "k", OLD, OLDN));
}

static void t_failed_ftruncate_changes_nothing_and_a_failed_fsync_is_e_io(ctest_t *t) {
    unsigned tcall, scall;
    size_t len = 0;
    const unsigned char *c;
    record_clean(t);
    tcall = clean_letter('T', 0);
    scall = clean_letter('S', tcall);
    CHECK(t, scall > tcall);
    CHECK_EQ_I64(t, faulted(t, tcall, EIO), PORTS_KFS_E_IO);
    CHECK(t, kf_is(&g_rig.kf, "k", OLD, OLDN)); /* the content is unchanged */
    CHECK_EQ_I64(t, faulted(t, scall, EIO), PORTS_KFS_E_IO);
    c = kf_content(&g_rig.kf, "k", &len);
    CHECK(t, c != NULL && (len == OLDN || len == 4u)); /* old or new length, nothing in between */
    CHECK_EQ_I64(t, faulted(t, scall, ENOSPC), PORTS_KFS_E_NO_SPACE);
}

static void t_open_errors(ctest_t *t) {
    unsigned op;
    record_clean(t);
    op = open_call();
    CHECK(t, op > 0u);
    CHECK_EQ_I64(t, faulted(t, op, ENOENT), PORTS_KFS_E_NOT_FOUND); /* the key is there, the open says no */
    CHECK(t, kf_is(&g_rig.kf, "k", OLD, OLDN));
    CHECK_EQ_I64(t, faulted(t, op, EACCES), PORTS_KFS_E_IO);
    CHECK_EQ_I64(t, faulted(t, op, EMFILE), PORTS_KFS_E_IO);
    CHECK_EQ_I64(t, faulted(t, op, ENOSPC), PORTS_KFS_E_NO_SPACE);
    CHECK_EQ_U64(t, kf_open_fds(&g_rig.kf), 0);
    CHECK_EQ_I64(t, faulted(t, op, EIO), PORTS_KFS_E_IO);
    CHECK(t, kf_is(&g_rig.kf, "k", OLD, OLDN));
}

static void t_eintr_is_repeated(ctest_t *t) {
    unsigned total;
    record_clean(t);
    total = (unsigned)strlen(g_clean);
    for (unsigned k = 1; k <= total; k++) {
        if (g_clean[k - 1u] == 'C') {
            continue; /* close is never repeated */
        }
        CHECK_EQ_I64(t, faulted(t, k, EINTR), PORTS_KFS_OK);
        CHECK(t, kf_is(&g_rig.kf, "k", "0123", 4));
        CHECK_EQ_U64(t, strlen(kf_log(&g_rig.kf)), total + 1u); /* exactly one more seam call: the repeat */
        CHECK_EQ_U64(t, kf_open_fds(&g_rig.kf), 0);
    }
}

/* ---- read_at against the fake: found by log letters, whatever the seam sequence is ---- */

#define WIN_OFF 3u
#define WIN_CAP 5u

/* A read_at of the window [3, 8) of "0123456789"; the fake's own state is fresh. */
static ports_kfs_err_t rat(size_t *n) {
    ports_kfs_t k = g_rig.port;
    memset(g_buf, 0xEE, sizeof g_buf);
    *n = 99u;
    return k.ops->read_at(k.ctx, (core_str_t){"k", 1}, WIN_OFF, g_buf, WIN_CAP, n);
}

static void record_clean_read(ctest_t *t) {
    size_t n = 0;
    fresh(t);
    g_rig.kf.chunk = 2; /* short reads: the adapter must keep going */
    CHECK_EQ_I64(t, rat(&n), PORTS_KFS_OK);
    CHECK_EQ_U64(t, n, WIN_CAP);
    CHECK_EQ_MEM(t, g_buf, WIN_CAP, "34567", WIN_CAP);
    CHECK_EQ_U64(t, g_buf[WIN_CAP], 0xEEu);
    (void)strcpy(g_clean, kf_log(&g_rig.kf));
}

static void t_read_at_window_and_short_reads(ctest_t *t) {
    static const struct { uint64_t off; size_t cap; size_t want; const char *bytes; } cases[] = {
        {0, 4, 4, "0123"}, {3, 5, 5, "34567"}, {9, 4, 1, "9"}, {8, 2, 2, "89"}, {10, 4, 0, ""}, {11, 4, 0, ""},
        {0, 10, 10, OLD}, {0, 11, 10, OLD}, {5, 1, 1, "5"}, {UINT64_MAX, 4, 0, ""}, {0x100000000ull, 4, 0, ""},
    };
    for (unsigned chunk = 0; chunk < 4u; chunk += 2u) { /* no limit, then 2 bytes per read call */
        for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
            size_t n = 99u;
            ports_kfs_t k;
            fresh(t);
            k = g_rig.port;
            g_rig.kf.chunk = chunk;
            memset(g_buf, 0xEE, sizeof g_buf);
            CHECK_EQ_I64(t, k.ops->read_at(k.ctx, (core_str_t){"k", 1}, cases[i].off, g_buf, cases[i].cap, &n),
                         PORTS_KFS_OK);
            CHECK_EQ_U64(t, n, cases[i].want);
            CHECK_EQ_MEM(t, g_buf, cases[i].want, cases[i].bytes, cases[i].want);
            CHECK_EQ_U64(t, g_buf[cases[i].want], 0xEEu);
            CHECK_EQ_U64(t, kf_open_fds(&g_rig.kf), 0);
            CHECK_EQ_U64(t, g_rig.kf.bad_calls, 0);
            CHECK(t, kf_is(&g_rig.kf, "k", OLD, OLDN));
        }
    }
}

static void t_read_at_only_reads(ctest_t *t) {
    size_t n = 0;
    const char *log;
    record_clean_read(t);
    log = g_clean;
    CHECK(t, strpbrk(log, "WTMNLOAaSsKVBXE") == NULL); /* no write, truncate, rename, unlink, fsync, scan ... */
    CHECK(t, kf_is(&g_rig.kf, "k", OLD, OLDN));
    fresh(t);
    CHECK_EQ_I64(t, g_rig.port.ops->read_at(g_rig.port.ctx, (core_str_t){"k", 1}, 0, NULL, 0, &n), PORTS_KFS_OK);
    CHECK_EQ_U64(t, n, 0);
    CHECK_EQ_U64(t, kf_open_fds(&g_rig.kf), 0);
}

static void t_read_at_a_fault_at_every_seam_call(ctest_t *t) {
    unsigned total;
    record_clean_read(t);
    total = (unsigned)strlen(g_clean);
    CHECK(t, total >= 3u);
    for (unsigned k = 1; k <= total; k++) {
        size_t n = 99u;
        ports_kfs_err_t st;
        fresh(t);
        g_rig.kf.chunk = 2;
        kf_fail(&g_rig.kf, k, 1, EIO);
        st = rat(&n);
        /* a close error never changes the result; every other failing call surfaces as E_IO */
        CHECK_EQ_I64(t, st, g_clean[k - 1u] == 'C' ? PORTS_KFS_OK : PORTS_KFS_E_IO);
        if (st == PORTS_KFS_OK) {
            CHECK_EQ_U64(t, n, WIN_CAP);
            CHECK_EQ_MEM(t, g_buf, WIN_CAP, "34567", WIN_CAP);
        }
        CHECK_EQ_U64(t, kf_open_fds(&g_rig.kf), 0);
        CHECK_EQ_U64(t, g_rig.kf.bad_calls, 0);
        CHECK(t, kf_is(&g_rig.kf, "k", OLD, OLDN));
    }
}

static void t_read_at_errno_mapping_and_not_found(ctest_t *t) {
    unsigned op = 0;
    size_t n = 99u;
    record_clean_read(t);
    for (unsigned i = 0; g_clean[i] != '\0' && op == 0u; i++) {
        op = g_clean[i] == 'r' ? i + 1u : 0u;
    }
    CHECK(t, op > 0u);
    fresh(t);
    kf_fail(&g_rig.kf, op, 1, ENOENT);
    CHECK_EQ_I64(t, rat(&n), PORTS_KFS_E_NOT_FOUND); /* the open says no, though the key is there */
    CHECK_EQ_U64(t, n, 99u);
    CHECK_EQ_U64(t, g_buf[0], 0xEEu);
    fresh(t);
    kf_fail(&g_rig.kf, op, 1, EACCES);
    CHECK_EQ_I64(t, rat(&n), PORTS_KFS_E_IO);
    fresh(t);
    kf_fail(&g_rig.kf, op, 1, EMFILE);
    CHECK_EQ_I64(t, rat(&n), PORTS_KFS_E_IO);
    fresh(t);
    kf_fail(&g_rig.kf, op + 1u, 1, ENOENT); /* ENOENT after the open is E_IO */
    CHECK_EQ_I64(t, rat(&n), PORTS_KFS_E_IO);
    fresh(t);
    kf_fail(&g_rig.kf, op + 1u, 1, ENOSPC); /* the errno mapping is the common one */
    CHECK_EQ_I64(t, rat(&n), PORTS_KFS_E_NO_SPACE);
    fresh(t);
    CHECK_EQ_I64(t, rat(&n), PORTS_KFS_OK); /* control */
    CHECK_EQ_U64(t, n, WIN_CAP);
    fresh(t);
    CHECK_EQ_I64(t, g_rig.port.ops->read_at(g_rig.port.ctx, (core_str_t){"nope", 4}, 0, g_buf, 4, &n),
                 PORTS_KFS_E_NOT_FOUND);
    CHECK_EQ_U64(t, kf_open_fds(&g_rig.kf), 0);
}

static void t_read_at_eintr_is_repeated(ctest_t *t) {
    unsigned total;
    record_clean_read(t);
    total = (unsigned)strlen(g_clean);
    for (unsigned k = 1; k <= total; k++) {
        size_t n = 99u;
        if (g_clean[k - 1u] == 'C') {
            continue; /* close is never repeated */
        }
        fresh(t);
        g_rig.kf.chunk = 2;
        kf_fail(&g_rig.kf, k, 1, EINTR);
        CHECK_EQ_I64(t, rat(&n), PORTS_KFS_OK);
        CHECK_EQ_U64(t, n, WIN_CAP);
        CHECK_EQ_MEM(t, g_buf, WIN_CAP, "34567", WIN_CAP);
        CHECK_EQ_U64(t, strlen(kf_log(&g_rig.kf)), total + 1u); /* exactly one more seam call: the repeat */
        CHECK_EQ_U64(t, kf_open_fds(&g_rig.kf), 0);
    }
}

static void swap_to_new(kf_t *f) { (void)kf_swap(f, "k", "ABCDEFGHIJ", 10); }

static void t_read_at_is_a_snapshot_of_one_version(ctest_t *t) {
    unsigned total, op = 0;
    record_clean_read(t);
    total = (unsigned)strlen(g_clean);
    for (unsigned i = 0; g_clean[i] != '\0' && op == 0u; i++) {
        op = g_clean[i] == 'r' ? i + 1u : 0u;
    }
    for (unsigned k = 1; k <= total; k++) {
        size_t n = 99u;
        fresh(t);
        g_rig.kf.chunk = 2;
        kf_set_hook(&g_rig.kf, k, swap_to_new); /* another writer replaces the key just before call k */
        CHECK_EQ_I64(t, rat(&n), PORTS_KFS_OK);
        CHECK_EQ_U64(t, n, WIN_CAP);
        if (k <= op) {
            CHECK_EQ_MEM(t, g_buf, WIN_CAP, "DEFGH", WIN_CAP); /* swapped before the open: all new */
        } else {
            CHECK_EQ_MEM(t, g_buf, WIN_CAP, "34567", WIN_CAP); /* the opened version, to the last byte */
        }
    }
}

static void t_append_after_truncate_goes_to_the_new_end(ctest_t *t) {
    fresh(t);
    CHECK_EQ_I64(t, tr("k", 4), PORTS_KFS_OK);
    CHECK_EQ_I64(t, g_rig.port.ops->append_sync(g_rig.port.ctx, (core_str_t){"k", 1}, "XY", 2), PORTS_KFS_OK);
    CHECK(t, kf_is(&g_rig.kf, "k", "0123XY", 6));
    CHECK_EQ_I64(t, tr("k", 0), PORTS_KFS_OK);
    CHECK_EQ_I64(t, g_rig.port.ops->append_sync(g_rig.port.ctx, (core_str_t){"k", 1}, "Z", 1), PORTS_KFS_OK);
    CHECK(t, kf_is(&g_rig.kf, "k", "Z", 1));
    CHECK_EQ_I64(t, tr("k", 2), PORTS_KFS_E_ARG);
    CHECK(t, kf_is(&g_rig.kf, "k", "Z", 1));
}

CTEST_SUITE("posix_fs_at_fake",
    {"truncate_shrinks_then_fsyncs_the_file", t_truncate_shrinks_then_fsyncs_the_file},
    {"the_same_size_is_an_ok_noop_that_still_fsyncs", t_the_same_size_is_an_ok_noop_that_still_fsyncs},
    {"zero_keeps_an_empty_file", t_zero_keeps_an_empty_file},
    {"larger_size_is_arg_and_touches_nothing", t_larger_size_is_arg_and_touches_nothing},
    {"not_found_creates_nothing", t_not_found_creates_nothing},
    {"checks_before_any_seam_call", t_checks_before_any_seam_call},
    {"closed_object_is_e_io_without_a_seam_call", t_closed_object_is_e_io_without_a_seam_call},
    {"a_fault_at_every_seam_call", t_a_fault_at_every_seam_call},
    {"errno_mapping", t_errno_mapping},
    {"failed_ftruncate_changes_nothing_and_a_failed_fsync_is_e_io",
     t_failed_ftruncate_changes_nothing_and_a_failed_fsync_is_e_io},
    {"open_errors", t_open_errors},
    {"eintr_is_repeated", t_eintr_is_repeated},
    {"read_at_window_and_short_reads", t_read_at_window_and_short_reads},
    {"read_at_only_reads", t_read_at_only_reads},
    {"read_at_a_fault_at_every_seam_call", t_read_at_a_fault_at_every_seam_call},
    {"read_at_errno_mapping_and_not_found", t_read_at_errno_mapping_and_not_found},
    {"read_at_eintr_is_repeated", t_read_at_eintr_is_repeated},
    {"read_at_is_a_snapshot_of_one_version", t_read_at_is_a_snapshot_of_one_version},
    {"append_after_truncate_goes_to_the_new_end", t_append_after_truncate_goes_to_the_new_end})
