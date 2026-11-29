/* posix_fs: replace, append_sync and remove. The promised syscall sequences, the order of durability (data fsynced
 * before the rename, the directory after it), modes, rollback, short and interrupted writes. Public header and the
 * kfs table only. */
#include <errno.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/posix_fs/tests/kit.h"

#define TMP ".k.tmp" /* the per-key temp name of the key "k" (posix_fs.h) */

static kit_rig_t g_rig;
static unsigned char g_big[1500];

static ports_kfs_err_t rep(const char *name, const void *p, size_t n, uint16_t mode) {
    return g_rig.port.ops->replace(g_rig.port.ctx, (core_str_t){name, strlen(name)}, p, n, mode);
}

static ports_kfs_err_t app(const char *name, const void *p, size_t n) {
    return g_rig.port.ops->append_sync(g_rig.port.ctx, (core_str_t){name, strlen(name)}, p, n);
}

static void t_replace_creates_and_overwrites(ctest_t *t) {
    kit_rig_open(t, &g_rig);
    CHECK_EQ_I64(t, rep("k", "first-version", 13, 0600u), PORTS_KFS_OK);
    CHECK(t, kf_is(&g_rig.kf, "k", "first-version", 13));
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "OWMSCNs");
    CHECK_EQ_I64(t, rep("k", "v2", 2, 0600u), PORTS_KFS_OK);
    CHECK(t, kf_is(&g_rig.kf, "k", "v2", 2));
    CHECK_EQ_I64(t, rep("k", NULL, 0, 0600u), PORTS_KFS_OK);
    CHECK(t, kf_is(&g_rig.kf, "k", "", 0));
    CHECK_EQ_U64(t, kf_dent_count(&g_rig.kf), 1); /* no temp file is left */
    CHECK_EQ_U64(t, kf_open_fds(&g_rig.kf), 0);
}

static void t_replace_applies_mode_and_0777_mask(ctest_t *t) {
    static const uint16_t in[] = {0600u, 0640u, 0644u, 0755u, 0000u, 0777u, 04755u, 0x1ffu, 0xffffu, 0x1200u | 0420u};
    static const unsigned want[] = {0600u, 0640u, 0644u, 0755u, 0000u, 0777u, 0755u, 0777u, 0777u, 0420u};
    kit_rig_open(t, &g_rig);
    for (size_t i = 0; i < sizeof in / sizeof in[0]; i++) {
        CHECK_EQ_I64(t, rep("k", "x", 1, in[i]), PORTS_KFS_OK);
        CHECK_EQ_U64(t, kf_mode(&g_rig.kf, "k"), want[i]);
    }
}

static unsigned g_seen_old, g_seen_tmp, g_seen_dirty, g_seen_new;

static void snap_before_rename(kf_t *f) {
    g_seen_old = kf_is(f, "k", "old", 3) ? 1u : 0u;
    g_seen_tmp = kf_has(f, TMP) ? 1u : 0u;
}

static void snap_dir_sync(kf_t *f) {
    g_seen_new = kf_is(f, "k", "NEW", 3) ? 1u : 0u;
    g_seen_dirty = f->dir_dirty ? 1u : 0u;
}

static void t_old_content_is_visible_until_the_rename(ctest_t *t) {
    kit_rig_open(t, &g_rig);
    CHECK(t, kf_put(&g_rig.kf, "k", "old", 3));
    kf_set_hook(&g_rig.kf, 6, snap_before_rename); /* just before the 6th call, the renameat */
    CHECK_EQ_I64(t, rep("k", "NEW", 3, 0600u), PORTS_KFS_OK);
    CHECK_EQ_U64(t, g_seen_old, 1);
    CHECK_EQ_U64(t, g_seen_tmp, 1);
    CHECK_EQ_U64(t, g_rig.kf.unsynced_renames, 0); /* data and mode were fsynced before the rename */
}

static void t_directory_is_fsynced_after_the_rename(ctest_t *t) {
    kit_rig_open(t, &g_rig);
    CHECK(t, kf_put(&g_rig.kf, "k", "old", 3));
    kf_set_hook(&g_rig.kf, 7, snap_dir_sync); /* just before the 7th call, the directory fsync */
    CHECK_EQ_I64(t, rep("k", "NEW", 3, 0600u), PORTS_KFS_OK);
    CHECK_EQ_U64(t, g_seen_new, 1);
    CHECK_EQ_U64(t, g_seen_dirty, 1);
    CHECK(t, !g_rig.kf.dir_dirty);
}

static void t_replace_reclaims_a_leftover_temp(ctest_t *t) {
    kit_rig_open(t, &g_rig);
    CHECK(t, kf_put(&g_rig.kf, TMP, "stale bytes from a crash, longer than the new content", 52));
    CHECK_EQ_I64(t, rep("k", "new", 3, 0600u), PORTS_KFS_OK);
    CHECK(t, kf_is(&g_rig.kf, "k", "new", 3));
    CHECK(t, !kf_has(&g_rig.kf, TMP));
    CHECK_EQ_U64(t, kf_dent_count(&g_rig.kf), 1);
}

static void t_replace_large_data_in_one_write_call(ctest_t *t) {
    kit_rig_open(t, &g_rig);
    for (size_t i = 0; i < sizeof g_big; i++) {
        g_big[i] = (unsigned char)(i * 7u + 1u);
    }
    CHECK_EQ_I64(t, rep("big", g_big, 1500, 0600u), PORTS_KFS_OK);
    CHECK(t, kf_is(&g_rig.kf, "big", g_big, 1500));
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "OWMSCNs"); /* all bytes in one call when the device takes them */
}

static void t_short_writes_continue_with_the_rest(ctest_t *t) {
    kit_rig_open(t, &g_rig);
    for (size_t i = 0; i < sizeof g_big; i++) {
        g_big[i] = (unsigned char)(i * 7u + 1u);
    }
    g_rig.kf.chunk = 100;
    CHECK_EQ_I64(t, rep("big", g_big, 1500, 0600u), PORTS_KFS_OK);
    CHECK(t, kf_is(&g_rig.kf, "big", g_big, 1500));
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "OWWWWWWWWWWWWWWWMSCNs");
    kf_log_reset(&g_rig.kf);
    CHECK_EQ_I64(t, app("log", g_big, 1500), PORTS_KFS_OK);
    CHECK(t, kf_is(&g_rig.kf, "log", g_big, 1500));
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "AZWWWWWWWWWWWWWWWSsC");
}

static void t_interrupted_calls_are_repeated_without_limit(ctest_t *t) {
    kit_rig_open(t, &g_rig);
    kf_fail(&g_rig.kf, 2, 50u, EINTR); /* the write is interrupted 50 times in a row */
    CHECK_EQ_I64(t, rep("k", "NEW", 3, 0600u), PORTS_KFS_OK);
    CHECK(t, kf_is(&g_rig.kf, "k", "NEW", 3));
    CHECK_EQ_U64(t, strlen(kf_log(&g_rig.kf)), 6u + 50u + 1u);
    kit_rig_open(t, &g_rig);
    kf_fail(&g_rig.kf, 4, 50u, EINTR); /* the fsync */
    CHECK_EQ_I64(t, rep("k", "NEW", 3, 0600u), PORTS_KFS_OK);
    CHECK_EQ_U64(t, strlen(kf_log(&g_rig.kf)), 7u + 50u);
}

static void t_write_that_returns_zero_or_too_much_is_e_io(ctest_t *t) {
    kit_rig_open(t, &g_rig);
    CHECK(t, kf_put(&g_rig.kf, "k", "old", 3));
    kf_override(&g_rig.kf, 2, 0); /* write returns 0 for len >= 1 */
    CHECK_EQ_I64(t, rep("k", "NEW", 3, 0600u), PORTS_KFS_E_IO);
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "OWCL");
    CHECK(t, kf_is(&g_rig.kf, "k", "old", 3));
    CHECK(t, !kf_has(&g_rig.kf, TMP));
    kit_rig_open(t, &g_rig);
    kf_override(&g_rig.kf, 2, 4); /* write claims 4 bytes of 3 */
    CHECK_EQ_I64(t, rep("k", "NEW", 3, 0600u), PORTS_KFS_E_IO);
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "OWCL");
}

static void t_failed_cleanup_does_not_change_the_status(ctest_t *t) {
    kit_rig_open(t, &g_rig);
    kf_fail(&g_rig.kf, 2, 1u, ENOSPC); /* the write fails ... */
    kf_fail2(&g_rig.kf, 4, EIO);       /* ... and so does the cleanup unlink */
    CHECK_EQ_I64(t, rep("k", "NEW", 3, 0600u), PORTS_KFS_E_NO_SPACE);
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "OWCL");
    CHECK_EQ_U64(t, kf_open_fds(&g_rig.kf), 0);
}

static void t_a_failure_midway_leaves_the_old_content(ctest_t *t) {
    kit_rig_open(t, &g_rig);
    CHECK(t, kf_put(&g_rig.kf, "k", "old", 3));
    g_rig.kf.chunk = 1;
    kf_fail(&g_rig.kf, 4, 1u, ENOSPC); /* the 3rd single-byte write */
    CHECK_EQ_I64(t, rep("k", "NEW", 3, 0600u), PORTS_KFS_E_NO_SPACE);
    CHECK(t, kf_is(&g_rig.kf, "k", "old", 3));
    CHECK(t, !kf_has(&g_rig.kf, TMP));
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "OWWWCL");
}

static void t_append_creates_with_0600_then_appends(ctest_t *t) {
    kit_rig_open(t, &g_rig);
    CHECK_EQ_I64(t, app("log", "one\n", 4), PORTS_KFS_OK);
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "AZWSsC"); /* created: the directory is fsynced too */
    CHECK_EQ_U64(t, kf_mode(&g_rig.kf, "log"), 0600u);
    kf_log_reset(&g_rig.kf);
    CHECK_EQ_I64(t, app("log", "two\n", 4), PORTS_KFS_OK);
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "AaZWSC"); /* existing: no directory fsync */
    CHECK(t, kf_is(&g_rig.kf, "log", "one\ntwo\n", 8));
    CHECK_EQ_U64(t, kf_mode(&g_rig.kf, "log"), 0600u);
    CHECK(t, !g_rig.kf.dir_dirty);
}

static void t_append_zero_bytes_creates_the_file(ctest_t *t) {
    kit_rig_open(t, &g_rig);
    CHECK_EQ_I64(t, app("log", NULL, 0), PORTS_KFS_OK);
    CHECK(t, kf_is(&g_rig.kf, "log", "", 0));
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "ASsC");
    kf_log_reset(&g_rig.kf);
    CHECK(t, kf_put(&g_rig.kf, "old", "abc", 3));
    CHECK_EQ_I64(t, app("old", NULL, 0), PORTS_KFS_OK);
    CHECK(t, kf_is(&g_rig.kf, "old", "abc", 3));
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "AaSC");
}

static void t_append_rolls_back_to_the_previous_size(ctest_t *t) {
    kit_rig_open(t, &g_rig);
    CHECK(t, kf_put(&g_rig.kf, "log", "keep", 4));
    g_rig.kf.chunk = 2;
    kf_fail(&g_rig.kf, 6, 1u, ENOSPC); /* log: A a Z W W [W fails] */
    CHECK_EQ_I64(t, app("log", "12345", 5), PORTS_KFS_E_NO_SPACE);
    CHECK(t, kf_is(&g_rig.kf, "log", "keep", 4));
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "AaZWWWTC");
    kit_rig_open(t, &g_rig);
    CHECK(t, kf_put(&g_rig.kf, "log", "keep", 4));
    kf_fail(&g_rig.kf, 5, 1u, EIO); /* the file fsync */
    CHECK_EQ_I64(t, app("log", "12345", 5), PORTS_KFS_E_IO);
    CHECK(t, kf_is(&g_rig.kf, "log", "keep", 4));
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "AaZWSTC");
}

static void t_append_rollback_failure_is_e_io_and_leaves_the_tail(ctest_t *t) {
    kit_rig_open(t, &g_rig);
    CHECK(t, kf_put(&g_rig.kf, "log", "keep", 4));
    kf_fail(&g_rig.kf, 5, 1u, ENOSPC); /* the file fsync */
    kf_fail2(&g_rig.kf, 6, ENOSPC);    /* and the rollback truncate */
    CHECK_EQ_I64(t, app("log", "12345", 5), PORTS_KFS_E_IO); /* not NO_SPACE: the state is unknown */
    CHECK(t, kf_is(&g_rig.kf, "log", "keep12345", 9));
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "AaZWSTC");
    CHECK_EQ_U64(t, kf_open_fds(&g_rig.kf), 0);
}

static void t_append_write_returning_zero_is_e_io(ctest_t *t) {
    kit_rig_open(t, &g_rig);
    CHECK(t, kf_put(&g_rig.kf, "log", "keep", 4));
    kf_override(&g_rig.kf, 4, 0); /* first write returns 0 */
    CHECK_EQ_I64(t, app("log", "12345", 5), PORTS_KFS_E_IO);
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "AaZWC"); /* nothing was accepted: no truncate */
    kit_rig_open(t, &g_rig);
    CHECK(t, kf_put(&g_rig.kf, "log", "keep", 4));
    g_rig.kf.chunk = 2;
    kf_override(&g_rig.kf, 5, 0); /* second write returns 0 after 2 bytes were accepted */
    CHECK_EQ_I64(t, app("log", "12345", 5), PORTS_KFS_E_IO);
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "AaZWWTC");
    CHECK(t, kf_is(&g_rig.kf, "log", "keep", 4));
}

static void t_append_open_race_and_directory_errors(ctest_t *t) {
    kit_rig_open(t, &g_rig);
    kf_fail(&g_rig.kf, 2, 1u, ENOENT); /* the APPEND open of an existing name fails with ENOENT: E_IO */
    CHECK(t, kf_put(&g_rig.kf, "log", "keep", 4));
    CHECK_EQ_I64(t, app("log", "x", 1), PORTS_KFS_E_IO);
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "Aa");
    CHECK(t, kf_is(&g_rig.kf, "log", "keep", 4));
}

static void t_append_one_byte(ctest_t *t) {
    kit_rig_open(t, &g_rig);
    CHECK_EQ_I64(t, app("log", "x", 1), PORTS_KFS_OK);
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "AZWSsC");
    kf_log_reset(&g_rig.kf);
    CHECK_EQ_I64(t, app("log", "y", 1), PORTS_KFS_OK);
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "AaZWSC");
    CHECK(t, kf_is(&g_rig.kf, "log", "xy", 2));
}

static void t_append_one_byte_then_fsync_failure_rolls_back(ctest_t *t) {
    kit_rig_open(t, &g_rig);
    CHECK(t, kf_put(&g_rig.kf, "log", "keep", 4));
    kf_fail(&g_rig.kf, 5, 1u, EIO); /* A a Z W [S fails] */
    CHECK_EQ_I64(t, app("log", "x", 1), PORTS_KFS_E_IO);
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "AaZWSTC");
    CHECK(t, kf_is(&g_rig.kf, "log", "keep", 4));
    kit_rig_open(t, &g_rig);
    kf_fail(&g_rig.kf, 5, 1u, ENOSPC); /* new file: A Z W S [s fails] */
    CHECK_EQ_I64(t, app("log", "x", 1), PORTS_KFS_E_NO_SPACE);
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "AZWSsTC");
    CHECK(t, kf_is(&g_rig.kf, "log", "", 0));
}

static void t_the_largest_size_is_not_an_argument_error(ctest_t *t) {
    kit_rig_open(t, &g_rig);
    kf_fail(&g_rig.kf, 2, 1u, ENOSPC); /* the first write fails: nothing is really written */
    CHECK_EQ_I64(t, rep("k", g_big, POSIX_FS_MAX_SIZE, 0600u), PORTS_KFS_E_NO_SPACE);
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "OWCL");
    kit_rig_open(t, &g_rig);
    kf_fail(&g_rig.kf, 3, 1u, EIO);
    CHECK_EQ_I64(t, app("log", g_big, POSIX_FS_MAX_SIZE), PORTS_KFS_E_IO);
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "AZWC");
    CHECK_EQ_I64(t, rep("k", g_big, (size_t)POSIX_FS_MAX_SIZE + 1u, 0600u), PORTS_KFS_E_ARG);
    CHECK_EQ_I64(t, app("log", g_big, (size_t)POSIX_FS_MAX_SIZE + 1u), PORTS_KFS_E_ARG);
}

static void t_a_later_write_returning_more_than_asked_is_e_io(ctest_t *t) {
    kit_rig_open(t, &g_rig);
    CHECK(t, kf_put(&g_rig.kf, "k", "old", 3));
    g_rig.kf.chunk = 2;
    kf_override(&g_rig.kf, 4, 100); /* O W W [W claims 100] */
    CHECK_EQ_I64(t, rep("k", "NEW!!", 5, 0600u), PORTS_KFS_E_IO);
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "OWWWCL");
    CHECK(t, kf_is(&g_rig.kf, "k", "old", 3));
    kit_rig_open(t, &g_rig);
    CHECK(t, kf_put(&g_rig.kf, "log", "keep", 4));
    g_rig.kf.chunk = 2;
    kf_override(&g_rig.kf, 6, 100); /* A a Z W W [W claims 100] */
    CHECK_EQ_I64(t, app("log", "12345", 5), PORTS_KFS_E_IO);
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "AaZWWWTC");
    CHECK(t, kf_is(&g_rig.kf, "log", "keep", 4));
}

static void t_each_write_asks_for_exactly_the_remainder(ctest_t *t) {
    kit_rig_open(t, &g_rig);
    g_rig.kf.chunk = 2;
    CHECK_EQ_I64(t, rep("k", "NEW!!", 5, 0600u), PORTS_KFS_OK);
    CHECK_EQ_U64(t, g_rig.kf.nwrite, 3);
    CHECK_EQ_U64(t, g_rig.kf.wlens[0], 5);
    CHECK_EQ_U64(t, g_rig.kf.wlens[1], 3);
    CHECK_EQ_U64(t, g_rig.kf.wlens[2], 1);
    CHECK(t, kf_is(&g_rig.kf, "k", "NEW!!", 5));
    kit_rig_open(t, &g_rig);
    g_rig.kf.chunk = 2;
    CHECK_EQ_I64(t, app("log", "12345", 5), PORTS_KFS_OK);
    CHECK_EQ_U64(t, g_rig.kf.nwrite, 3);
    CHECK(t, g_rig.kf.wlens[0] == 5u && g_rig.kf.wlens[1] == 3u && g_rig.kf.wlens[2] == 1u);
}

static void t_a_write_overclaiming_after_a_partial_write_is_e_io(ctest_t *t) {
    kit_rig_open(t, &g_rig);
    CHECK(t, kf_put(&g_rig.kf, "k", "old", 3));
    g_rig.kf.chunk = 2;
    kf_override(&g_rig.kf, 3, 4); /* O W [W claims 4: 3 were asked, 5 are in the buffer] */
    CHECK_EQ_I64(t, rep("k", "NEW!!", 5, 0600u), PORTS_KFS_E_IO);
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "OWWCL");
    CHECK(t, kf_is(&g_rig.kf, "k", "old", 3));
    kit_rig_open(t, &g_rig);
    CHECK(t, kf_put(&g_rig.kf, "log", "keep", 4));
    g_rig.kf.chunk = 2;
    kf_override(&g_rig.kf, 5, 4); /* A a Z W [W claims 4 of 3 asked] */
    CHECK_EQ_I64(t, app("log", "12345", 5), PORTS_KFS_E_IO);
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "AaZWWTC");
    CHECK(t, kf_is(&g_rig.kf, "log", "keep", 4));
}

static void t_remove_deletes_and_syncs_the_directory(ctest_t *t) {
    kit_rig_open(t, &g_rig);
    CHECK(t, kf_put(&g_rig.kf, "a", "1", 1));
    CHECK(t, kf_put(&g_rig.kf, "b", "2", 1));
    CHECK_EQ_I64(t, g_rig.port.ops->remove(g_rig.port.ctx, NM("a")), PORTS_KFS_OK);
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "Ls");
    CHECK(t, !kf_has(&g_rig.kf, "a") && kf_has(&g_rig.kf, "b"));
    CHECK(t, !g_rig.kf.dir_dirty);
}

static void t_remove_missing_is_not_found_without_fsync(ctest_t *t) {
    kit_rig_open(t, &g_rig);
    CHECK(t, kf_put(&g_rig.kf, "b", "2", 1));
    CHECK_EQ_I64(t, g_rig.port.ops->remove(g_rig.port.ctx, NM("a")), PORTS_KFS_E_NOT_FOUND);
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "L");
    CHECK_EQ_I64(t, g_rig.port.ops->remove(g_rig.port.ctx, NM("b")), PORTS_KFS_OK);
    CHECK_EQ_I64(t, g_rig.port.ops->remove(g_rig.port.ctx, NM("b")), PORTS_KFS_E_NOT_FOUND);
}

static void t_remove_cannot_reach_the_temp_file(ctest_t *t) {
    kit_rig_open(t, &g_rig);
    CHECK(t, kf_put(&g_rig.kf, TMP, "x", 1));
    CHECK_EQ_I64(t, g_rig.port.ops->remove(g_rig.port.ctx, NM(TMP)), PORTS_KFS_E_NAME);
    CHECK(t, kf_has(&g_rig.kf, TMP));
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "");
}

CTEST_SUITE("posix_fs_write",
    {"replace_creates_and_overwrites", t_replace_creates_and_overwrites},
    {"replace_applies_mode_and_0777_mask", t_replace_applies_mode_and_0777_mask},
    {"old_content_is_visible_until_the_rename", t_old_content_is_visible_until_the_rename},
    {"directory_is_fsynced_after_the_rename", t_directory_is_fsynced_after_the_rename},
    {"replace_reclaims_a_leftover_temp", t_replace_reclaims_a_leftover_temp},
    {"replace_large_data_in_one_write_call", t_replace_large_data_in_one_write_call},
    {"short_writes_continue_with_the_rest", t_short_writes_continue_with_the_rest},
    {"interrupted_calls_are_repeated_without_limit", t_interrupted_calls_are_repeated_without_limit},
    {"write_that_returns_zero_or_too_much_is_e_io", t_write_that_returns_zero_or_too_much_is_e_io},
    {"failed_cleanup_does_not_change_the_status", t_failed_cleanup_does_not_change_the_status},
    {"a_failure_midway_leaves_the_old_content", t_a_failure_midway_leaves_the_old_content},
    {"append_creates_with_0600_then_appends", t_append_creates_with_0600_then_appends},
    {"append_zero_bytes_creates_the_file", t_append_zero_bytes_creates_the_file},
    {"append_rolls_back_to_the_previous_size", t_append_rolls_back_to_the_previous_size},
    {"append_rollback_failure_is_e_io_and_leaves_the_tail", t_append_rollback_failure_is_e_io_and_leaves_the_tail},
    {"append_write_returning_zero_is_e_io", t_append_write_returning_zero_is_e_io},
    {"append_open_race_and_directory_errors", t_append_open_race_and_directory_errors},
    {"append_one_byte", t_append_one_byte},
    {"append_one_byte_then_fsync_failure_rolls_back", t_append_one_byte_then_fsync_failure_rolls_back},
    {"the_largest_size_is_not_an_argument_error", t_the_largest_size_is_not_an_argument_error},
    {"a_later_write_returning_more_than_asked_is_e_io", t_a_later_write_returning_more_than_asked_is_e_io},
    {"each_write_asks_for_exactly_the_remainder", t_each_write_asks_for_exactly_the_remainder},
    {"a_write_overclaiming_after_a_partial_write_is_e_io", t_a_write_overclaiming_after_a_partial_write_is_e_io},
    {"remove_deletes_and_syncs_the_directory", t_remove_deletes_and_syncs_the_directory},
    {"remove_missing_is_not_found_without_fsync", t_remove_missing_is_not_found_without_fsync},
    {"remove_cannot_reach_the_temp_file", t_remove_cannot_reach_the_temp_file})
