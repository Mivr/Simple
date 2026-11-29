/* posix_fs: read_at reads only its window. On the fake seam a "huge" file (the fake's fsize reports 1 GiB or more)
 * is read at a large offset: only pread calls, the first at `offset`, each continuing at offset + done, asking
 * for exactly the bytes still owed, never a plain read, never a byte before `offset`; short preads continue,
 * EINTR is repeated, a pread of 0 or too many bytes is E_IO, and a fault at every seam call surfaces. Public
 * header and the kfs table; the fake is inspected through kit.h. */
#include <errno.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/posix_fs/tests/kit.h"

#define GIB (1ull << 30)
#define WIN 4096u

static kit_rig_t g_rig;
static unsigned char g_buf[WIN + 64u];
static char g_clean[KF_LOG + 1u];

static void fresh(ctest_t *t, uint64_t big, unsigned chunk) {
    kit_rig_open(t, &g_rig);
    CHECK(t, kf_put(&g_rig.kf, "day", "0123456789", 10));
    g_rig.kf.big_size = big;
    g_rig.kf.chunk = chunk;
}

static ports_kfs_err_t rat(uint64_t off, size_t cap, size_t *n) {
    ports_kfs_t k = g_rig.port;
    memset(g_buf, 0xEE, sizeof g_buf);
    *n = 99u;
    return k.ops->read_at(k.ctx, (core_str_t){"day", 3}, off, g_buf, cap, n);
}

static bool pattern_ok(uint64_t off, size_t n) {
    for (size_t i = 0; i < n; i++) {
        if (g_buf[i] != (unsigned char)(off + i)) {
            return false;
        }
    }
    return true;
}

/* Only pread calls, from `off`, contiguous, exactly `want` bytes in all, none before `off`. */
static void only_the_window(ctest_t *t, uint64_t off, size_t want) {
    const kf_t *f = &g_rig.kf;
    uint64_t at = off;
    unsigned recorded = f->npread < 8u ? f->npread : 8u;
    CHECK(t, strchr(kf_log(f), 'R') == NULL); /* no plain read of the prefix or of anything */
    CHECK_EQ_U64(t, f->nread, 0);
    CHECK_EQ_U64(t, f->pbytes, want);
    CHECK(t, f->pbytes <= WIN);
    CHECK(t, f->npread >= 1u);
    for (unsigned i = 0; i < recorded; i++) {
        CHECK_EQ_U64(t, f->poffs[i], at); /* each call continues at offset + done */
        CHECK(t, f->poffs[i] >= off);
        at += f->plens[i] < (want - (at - off)) ? f->plens[i] : (want - (at - off));
    }
    CHECK_EQ_U64(t, f->poffs[0], off);
    CHECK_EQ_U64(t, f->plens[0], want); /* the first call asks for exactly the window */
    CHECK_EQ_U64(t, kf_open_fds(f), 0);
    CHECK_EQ_U64(t, f->bad_calls, 0);
}

static void t_a_huge_file_is_read_by_pread_at_the_offset(ctest_t *t) {
    static const uint64_t bigs[] = {GIB, 6 * GIB};
    for (size_t b = 0; b < 2; b++) {
        uint64_t off = bigs[b] - WIN;
        size_t n = 0;
        fresh(t, bigs[b], 0);
        CHECK_EQ_I64(t, rat(off, WIN, &n), PORTS_KFS_OK);
        CHECK_EQ_U64(t, n, WIN);
        CHECK(t, pattern_ok(off, WIN));
        CHECK_EQ_U64(t, g_buf[WIN], 0xEEu);
        only_the_window(t, off, WIN);
        fresh(t, bigs[b], 0);
        CHECK_EQ_I64(t, rat(bigs[b] - 100u, WIN, &n), PORTS_KFS_OK); /* cap larger than the remainder */
        CHECK_EQ_U64(t, n, 100);
        CHECK(t, pattern_ok(bigs[b] - 100u, 100));
        CHECK_EQ_U64(t, g_buf[100], 0xEEu);
        only_the_window(t, bigs[b] - 100u, 100);
        fresh(t, bigs[b], 0);
        CHECK_EQ_I64(t, rat(bigs[b] - 1000u, 7, &n), PORTS_KFS_OK); /* a small window in the middle */
        CHECK_EQ_U64(t, n, 7);
        CHECK(t, pattern_ok(bigs[b] - 1000u, 7));
        only_the_window(t, bigs[b] - 1000u, 7);
    }
}

static void t_nothing_is_read_at_or_past_the_end(ctest_t *t) {
    size_t n = 0;
    fresh(t, GIB, 0);
    CHECK_EQ_I64(t, rat(GIB, WIN, &n), PORTS_KFS_OK);
    CHECK_EQ_U64(t, n, 0);
    CHECK_EQ_I64(t, rat(GIB + 5u, WIN, &n), PORTS_KFS_OK);
    CHECK_EQ_I64(t, rat(UINT64_MAX, WIN, &n), PORTS_KFS_OK);
    CHECK_EQ_U64(t, n, 0);
    CHECK_EQ_U64(t, g_rig.kf.npread, 0);
    CHECK_EQ_U64(t, g_rig.kf.nread, 0);
    CHECK_EQ_I64(t, g_rig.port.ops->read_at(g_rig.port.ctx, (core_str_t){"day", 3}, 7, NULL, 0, &n), PORTS_KFS_OK);
    CHECK_EQ_U64(t, g_rig.kf.npread, 0); /* cap 0: no read at all */
    CHECK_EQ_I64(t, rat(GIB - 1u, WIN, &n), PORTS_KFS_OK); /* control: the last byte is read */
    CHECK_EQ_U64(t, n, 1);
    CHECK_EQ_U64(t, g_rig.kf.npread, 1);
}

static void t_short_preads_continue_at_offset_plus_done(ctest_t *t) {
    uint64_t off = GIB - WIN;
    size_t n = 0;
    fresh(t, GIB, 1000);
    CHECK_EQ_I64(t, rat(off, WIN, &n), PORTS_KFS_OK);
    CHECK_EQ_U64(t, n, WIN);
    CHECK(t, pattern_ok(off, WIN));
    CHECK_EQ_U64(t, g_rig.kf.npread, 5); /* 1000 * 4 + 96 */
    CHECK_EQ_U64(t, g_rig.kf.poffs[0], off);
    CHECK_EQ_U64(t, g_rig.kf.poffs[1], off + 1000u);
    CHECK_EQ_U64(t, g_rig.kf.poffs[4], off + 4000u);
    CHECK_EQ_U64(t, g_rig.kf.plens[0], WIN);
    CHECK_EQ_U64(t, g_rig.kf.plens[1], WIN - 1000u); /* exactly the bytes still owed */
    CHECK_EQ_U64(t, g_rig.kf.plens[4], 96);
    CHECK_EQ_U64(t, g_rig.kf.nread, 0);
    CHECK_EQ_U64(t, g_rig.kf.pbytes, WIN);
}

static void t_a_pread_of_zero_or_too_many_bytes_is_e_io(ctest_t *t) {
    size_t n = 0;
    unsigned p = 0;
    fresh(t, GIB, 1000);
    CHECK_EQ_I64(t, rat(GIB - WIN, WIN, &n), PORTS_KFS_OK);
    (void)strcpy(g_clean, kf_log(&g_rig.kf));
    for (unsigned i = 0; g_clean[i] != '\0' && p == 0u; i++) {
        p = g_clean[i] == 'P' ? i + 1u : 0u;
    }
    CHECK(t, p > 0u);
    fresh(t, GIB, 1000);
    kf_override(&g_rig.kf, p + 1u, 0); /* the 2nd pread says EOF with bytes still owed */
    CHECK_EQ_I64(t, rat(GIB - WIN, WIN, &n), PORTS_KFS_E_IO);
    CHECK_EQ_U64(t, kf_open_fds(&g_rig.kf), 0);
    fresh(t, GIB, 1000);
    kf_override(&g_rig.kf, p + 1u, 5000); /* more than the 3096 asked */
    CHECK_EQ_I64(t, rat(GIB - WIN, WIN, &n), PORTS_KFS_E_IO);
    CHECK_EQ_U64(t, kf_open_fds(&g_rig.kf), 0);
    fresh(t, GIB, 1000);
    kf_override(&g_rig.kf, p, 0); /* the first pread says EOF */
    CHECK_EQ_I64(t, rat(GIB - WIN, WIN, &n), PORTS_KFS_E_IO);
}

static void t_a_fault_at_every_seam_call_of_a_huge_read(ctest_t *t) {
    uint64_t off = GIB - WIN;
    size_t n = 0;
    unsigned total;
    fresh(t, GIB, 1000);
    CHECK_EQ_I64(t, rat(off, WIN, &n), PORTS_KFS_OK);
    (void)strcpy(g_clean, kf_log(&g_rig.kf));
    total = (unsigned)strlen(g_clean);
    for (unsigned k = 1; k <= total; k++) {
        fresh(t, GIB, 1000);
        kf_fail(&g_rig.kf, k, 1, EIO);
        CHECK_EQ_I64(t, rat(off, WIN, &n), g_clean[k - 1u] == 'C' ? PORTS_KFS_OK : PORTS_KFS_E_IO);
        CHECK_EQ_U64(t, kf_open_fds(&g_rig.kf), 0);
        CHECK_EQ_U64(t, g_rig.kf.nread, 0);
        CHECK_EQ_U64(t, g_rig.kf.bad_calls, 0);
        if (g_clean[k - 1u] == 'P') {
            fresh(t, GIB, 1000);
            kf_fail(&g_rig.kf, k, 1, EINTR); /* repeated: the same offset again, then the window completes */
            CHECK_EQ_I64(t, rat(off, WIN, &n), PORTS_KFS_OK);
            CHECK_EQ_U64(t, n, WIN);
            CHECK(t, pattern_ok(off, WIN));
            CHECK_EQ_U64(t, g_rig.kf.npread, 6);
            CHECK_EQ_U64(t, g_rig.kf.pbytes, WIN);
        }
    }
}

CTEST_SUITE("posix_fs_pread",
    {"a_huge_file_is_read_by_pread_at_the_offset", t_a_huge_file_is_read_by_pread_at_the_offset},
    {"nothing_is_read_at_or_past_the_end", t_nothing_is_read_at_or_past_the_end},
    {"short_preads_continue_at_offset_plus_done", t_short_preads_continue_at_offset_plus_done},
    {"a_pread_of_zero_or_too_many_bytes_is_e_io", t_a_pread_of_zero_or_too_many_bytes_is_e_io},
    {"a_fault_at_every_seam_call_of_a_huge_read", t_a_fault_at_every_seam_call_of_a_huge_read})
