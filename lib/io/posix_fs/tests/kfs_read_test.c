/* posix_fs: read_all and free_bytes. The snapshot rule, the size probe, TOO_BIG, NOT_FOUND, short reads and the
 * free-space arithmetic. Public header and the kfs table only. */
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/posix_fs/tests/kit.h"

static kit_rig_t g_rig;
static unsigned char g_buf[64];

static ports_kfs_err_t rd(const char *name, size_t cap, size_t *n) {
    return g_rig.port.ops->read_all(g_rig.port.ctx, (core_str_t){name, strlen(name)}, g_buf, cap, n);
}

static void fill(void) { memset(g_buf, 0xEE, sizeof g_buf); }

static void t_read_returns_the_content(ctest_t *t) {
    size_t n = 99u;
    kit_rig_open(t, &g_rig);
    CHECK(t, kf_put(&g_rig.kf, "k", "hello", 5));
    fill();
    CHECK_EQ_I64(t, rd("k", sizeof g_buf, &n), PORTS_KFS_OK);
    CHECK_EQ_U64(t, n, 5);
    CHECK(t, memcmp(g_buf, "hello", 5) == 0);
    CHECK_EQ_U64(t, g_buf[5], 0xEEu); /* nothing beyond n is written */
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "rZRC");
}

static void t_read_missing_is_not_found_and_untouched(ctest_t *t) {
    size_t n = 99u;
    kit_rig_open(t, &g_rig);
    fill();
    CHECK_EQ_I64(t, rd("nope", sizeof g_buf, &n), PORTS_KFS_E_NOT_FOUND);
    CHECK_EQ_U64(t, n, 99u);
    CHECK_EQ_U64(t, g_buf[0], 0xEEu);
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "r");
}

static void t_read_cap_boundary(ctest_t *t) {
    size_t n = 99u;
    kit_rig_open(t, &g_rig);
    CHECK(t, kf_put(&g_rig.kf, "k", "hello", 5));
    fill();
    CHECK_EQ_I64(t, rd("k", 5, &n), PORTS_KFS_OK); /* cap == size fits */
    CHECK_EQ_U64(t, n, 5);
    kf_log_reset(&g_rig.kf);
    fill();
    n = 99u;
    CHECK_EQ_I64(t, rd("k", 4, &n), PORTS_KFS_E_TOO_BIG);
    CHECK_EQ_U64(t, n, 5);
    CHECK_EQ_U64(t, g_buf[0], 0xEEu); /* buf untouched */
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "rZC"); /* no read call */
}

static void t_size_probe(ctest_t *t) {
    size_t n = 99u;
    kit_rig_open(t, &g_rig);
    CHECK(t, kf_put(&g_rig.kf, "full", "abc", 3));
    CHECK(t, kf_put(&g_rig.kf, "empty", "", 0));
    CHECK_EQ_I64(t, g_rig.port.ops->read_all(g_rig.port.ctx, NM("full"), NULL, 0, &n), PORTS_KFS_E_TOO_BIG);
    CHECK_EQ_U64(t, n, 3);
    n = 99u;
    kf_log_reset(&g_rig.kf);
    CHECK_EQ_I64(t, g_rig.port.ops->read_all(g_rig.port.ctx, NM("empty"), NULL, 0, &n), PORTS_KFS_OK);
    CHECK_EQ_U64(t, n, 0);
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "rZC"); /* an empty file needs no read call */
}

static void t_huge_size_is_reported_not_read(ctest_t *t) {
    size_t n = 99u;
    kit_rig_open(t, &g_rig);
    CHECK(t, kf_put(&g_rig.kf, "k", "hello", 5));
    kf_override(&g_rig.kf, 2, 5000000000ll); /* fsize says 5 GB */
    CHECK_EQ_I64(t, rd("k", sizeof g_buf, &n), PORTS_KFS_E_TOO_BIG);
    CHECK_EQ_U64(t, n, 5000000000ull);
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "rZC");
}

static void t_short_reads_continue(ctest_t *t) {
    size_t n = 99u;
    kit_rig_open(t, &g_rig);
    CHECK(t, kf_put(&g_rig.kf, "k", "hello", 5));
    g_rig.kf.chunk = 2;
    fill();
    CHECK_EQ_I64(t, rd("k", sizeof g_buf, &n), PORTS_KFS_OK);
    CHECK_EQ_U64(t, n, 5);
    CHECK(t, memcmp(g_buf, "hello", 5) == 0);
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "rZRRRC");
}

static void t_end_of_file_before_the_size_is_e_io(ctest_t *t) {
    size_t n = 99u;
    kit_rig_open(t, &g_rig);
    CHECK(t, kf_put(&g_rig.kf, "k", "hello", 5));
    g_rig.kf.chunk = 2;
    kf_override(&g_rig.kf, 4, 0); /* the 2nd read returns 0 (EOF) with 3 bytes still owed */
    CHECK_EQ_I64(t, rd("k", sizeof g_buf, &n), PORTS_KFS_E_IO);
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "rZRRC");
    CHECK_EQ_U64(t, kf_open_fds(&g_rig.kf), 0);
}

static void t_a_later_read_returning_more_than_asked_is_e_io(ctest_t *t) {
    size_t n = 99u;
    kit_rig_open(t, &g_rig);
    CHECK(t, kf_put(&g_rig.kf, "k", "hello", 5));
    g_rig.kf.chunk = 2;
    kf_override(&g_rig.kf, 4, 100); /* the 2nd read claims 100 bytes while 3 are owed */
    CHECK_EQ_I64(t, rd("k", sizeof g_buf, &n), PORTS_KFS_E_IO);
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "rZRRC");
    CHECK_EQ_U64(t, kf_open_fds(&g_rig.kf), 0);
}

static void t_each_read_asks_for_exactly_the_remainder(ctest_t *t) {
    size_t n = 0;
    kit_rig_open(t, &g_rig);
    CHECK(t, kf_put(&g_rig.kf, "k", "hello", 5));
    g_rig.kf.chunk = 2;
    CHECK_EQ_I64(t, rd("k", sizeof g_buf, &n), PORTS_KFS_OK);
    CHECK_EQ_U64(t, g_rig.kf.nread, 3);
    CHECK_EQ_U64(t, g_rig.kf.rlens[0], 5);
    CHECK_EQ_U64(t, g_rig.kf.rlens[1], 3);
    CHECK_EQ_U64(t, g_rig.kf.rlens[2], 1);
}

static void t_a_read_overclaiming_after_a_partial_read_is_e_io(ctest_t *t) {
    size_t n = 99u;
    kit_rig_open(t, &g_rig);
    CHECK(t, kf_put(&g_rig.kf, "k", "hello", 5));
    g_rig.kf.chunk = 2;
    kf_override(&g_rig.kf, 4, 4); /* 3 are owed; 4 is more than asked yet less than the file size */
    CHECK_EQ_I64(t, rd("k", sizeof g_buf, &n), PORTS_KFS_E_IO);
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "rZRRC");
    kit_rig_open(t, &g_rig);
    CHECK(t, kf_put(&g_rig.kf, "k", "hello", 5));
    g_rig.kf.chunk = 2;
    kf_override(&g_rig.kf, 5, 2); /* 1 is owed; 2 is more than asked */
    CHECK_EQ_I64(t, rd("k", sizeof g_buf, &n), PORTS_KFS_E_IO);
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "rZRRRC");
    CHECK_EQ_U64(t, kf_open_fds(&g_rig.kf), 0);
}

static void swap_to_new(kf_t *f) { (void)kf_swap(f, "k", "NEWNEWNEW", 9); }

static void t_read_is_a_snapshot_of_one_version(ctest_t *t) {
    size_t n = 99u;
    kit_rig_open(t, &g_rig);
    CHECK(t, kf_put(&g_rig.kf, "k", "oldold", 6));
    g_rig.kf.chunk = 2;
    kf_set_hook(&g_rig.kf, 4, swap_to_new); /* another writer replaces the key before the 2nd read */
    CHECK_EQ_I64(t, rd("k", sizeof g_buf, &n), PORTS_KFS_OK);
    CHECK_EQ_U64(t, n, 6);
    CHECK(t, memcmp(g_buf, "oldold", 6) == 0);
    kf_log_reset(&g_rig.kf);
    g_rig.kf.hook = NULL;
    g_rig.kf.chunk = 0;
    CHECK_EQ_I64(t, rd("k", sizeof g_buf, &n), PORTS_KFS_OK); /* the next read sees the new version */
    CHECK_EQ_U64(t, n, 9);
    CHECK(t, memcmp(g_buf, "NEWNEWNEW", 9) == 0);
}

static void t_read_sees_a_replace_made_through_the_port(ctest_t *t) {
    size_t n = 0;
    kit_rig_open(t, &g_rig);
    CHECK_EQ_I64(t, g_rig.port.ops->replace(g_rig.port.ctx, NM("k"), "one", 3, 0600u), PORTS_KFS_OK);
    CHECK_EQ_I64(t, g_rig.port.ops->replace(g_rig.port.ctx, NM("k"), "three", 5, 0600u), PORTS_KFS_OK);
    CHECK_EQ_I64(t, rd("k", sizeof g_buf, &n), PORTS_KFS_OK);
    CHECK_EQ_U64(t, n, 5);
    CHECK(t, memcmp(g_buf, "three", 5) == 0);
    CHECK_EQ_I64(t, g_rig.port.ops->append_sync(g_rig.port.ctx, NM("k"), "++", 2), PORTS_KFS_OK);
    CHECK_EQ_I64(t, rd("k", sizeof g_buf, &n), PORTS_KFS_OK);
    CHECK_EQ_U64(t, n, 7);
    CHECK(t, memcmp(g_buf, "three++", 7) == 0);
}

static void t_free_bytes_is_avail_times_fragment_size(ctest_t *t) {
    static const uint64_t cases[][3] = {
        {1000u, 4096u, 4096000u},
        {0u, 4096u, 0u},
        {5u, 0u, 0u},
        {0x100000000ull, 4096u, 0x100000000ull * 4096u},
        {UINT64_MAX, 1u, UINT64_MAX},
        {UINT64_MAX / 4096u, 4096u, (UINT64_MAX / 4096u) * 4096u}, /* the largest product that fits */
        {UINT64_MAX / 4096u + 1u, 4096u, UINT64_MAX},               /* one more block: saturate, never wrap */
        {0x100000001ull, 0x100000000ull, UINT64_MAX},
        {UINT64_MAX, 0u, 0u}, /* frsize 0 gives 0 */
        {UINT64_MAX, UINT64_MAX, UINT64_MAX},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        uint64_t out = 12345u;
        kit_rig_open(t, &g_rig);
        g_rig.kf.avail = cases[i][0];
        g_rig.kf.frsize = cases[i][1];
        CHECK_EQ_I64(t, g_rig.port.ops->free_bytes(g_rig.port.ctx, &out), PORTS_KFS_OK);
        CHECK_EQ_U64(t, out, cases[i][2]);
        CHECK_EQ_STR(t, kf_log(&g_rig.kf), "V");
    }
}

CTEST_SUITE("posix_fs_read",
    {"read_returns_the_content", t_read_returns_the_content},
    {"read_missing_is_not_found_and_untouched", t_read_missing_is_not_found_and_untouched},
    {"read_cap_boundary", t_read_cap_boundary},
    {"size_probe", t_size_probe},
    {"huge_size_is_reported_not_read", t_huge_size_is_reported_not_read},
    {"short_reads_continue", t_short_reads_continue},
    {"end_of_file_before_the_size_is_e_io", t_end_of_file_before_the_size_is_e_io},
    {"a_later_read_returning_more_than_asked_is_e_io", t_a_later_read_returning_more_than_asked_is_e_io},
    {"each_read_asks_for_exactly_the_remainder", t_each_read_asks_for_exactly_the_remainder},
    {"a_read_overclaiming_after_a_partial_read_is_e_io", t_a_read_overclaiming_after_a_partial_read_is_e_io},
    {"read_is_a_snapshot_of_one_version", t_read_is_a_snapshot_of_one_version},
    {"read_sees_a_replace_made_through_the_port", t_read_sees_a_replace_made_through_the_port},
    {"free_bytes_is_avail_times_fragment_size", t_free_bytes_is_avail_times_fragment_size})
