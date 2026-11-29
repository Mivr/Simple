/* posix_fs: object lifecycle. posix_fs_open (open_dir, mkdir when missing), faults at each of its calls,
 * posix_fs_close, and the leftover temp file. Public header and the kfs table only. */
#include <errno.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/posix_fs/tests/kit.h"

static kf_t g_kf;
static posix_fs_t g_fs;
static kit_rig_t g_rig;

static ports_kfs_err_t open_at(const char *dir, uint16_t mode) {
    return posix_fs_open(&g_fs, kf_sys(), &g_kf, dir, mode);
}

static ports_kfs_err_t put_one(void) {
    ports_kfs_t p = posix_fs_port(&g_fs);
    return p.ops->replace(p.ctx, NM("k"), "x", 1, 0600u);
}

static void t_open_existing_directory(ctest_t *t) {
    kf_init(&g_kf);
    CHECK_EQ_I64(t, open_at("/fake", 0700u), PORTS_KFS_OK);
    CHECK_EQ_STR(t, kf_log(&g_kf), "D");
    CHECK_EQ_I64(t, put_one(), PORTS_KFS_OK);
    CHECK_EQ_STR(t, kf_log(&g_kf), "DOWMSCNs");
    posix_fs_close(&g_fs);
    CHECK(t, !g_kf.dir_open);
}

static void t_open_creates_a_missing_directory_once(ctest_t *t) {
    kf_init(&g_kf);
    CHECK_EQ_I64(t, open_at("/new", 0700u), PORTS_KFS_OK);
    CHECK_EQ_STR(t, kf_log(&g_kf), "DKD");
    CHECK_EQ_STR(t, g_kf.last_mkdir_path, "/new");
    CHECK_EQ_U64(t, g_kf.last_mkdir_mode, 0700u);
    CHECK_EQ_I64(t, put_one(), PORTS_KFS_OK);
    posix_fs_close(&g_fs);
    kf_log_reset(&g_kf);
    CHECK_EQ_I64(t, open_at("/new", 0700u), PORTS_KFS_OK); /* now it exists: no mkdir */
    CHECK_EQ_STR(t, kf_log(&g_kf), "D");
    posix_fs_close(&g_fs);
}

static void t_mkdir_mode_is_masked_with_0777(ctest_t *t) {
    kf_init(&g_kf);
    CHECK_EQ_I64(t, open_at("/new", 0xffffu), PORTS_KFS_OK);
    CHECK_EQ_U64(t, g_kf.last_mkdir_mode, 0777u);
    posix_fs_close(&g_fs);
    kf_init(&g_kf);
    CHECK_EQ_I64(t, open_at("/new", 0750u), PORTS_KFS_OK);
    CHECK_EQ_U64(t, g_kf.last_mkdir_mode, 0750u);
    posix_fs_close(&g_fs);
}

static void t_open_a_file_or_missing_parent_is_e_io(ctest_t *t) {
    kf_init(&g_kf);
    CHECK_EQ_I64(t, open_at("/file", 0700u), PORTS_KFS_E_IO);
    CHECK_EQ_STR(t, kf_log(&g_kf), "D"); /* a non-directory is never "created" */
    kf_init(&g_kf);
    CHECK_EQ_I64(t, open_at("/x/y", 0700u), PORTS_KFS_E_IO);
    CHECK_EQ_STR(t, kf_log(&g_kf), "DK");
    CHECK_EQ_I64(t, open_at("/fake", 0700u), PORTS_KFS_OK); /* control: the same object opens fine */
    posix_fs_close(&g_fs);
}

/* Fails call k of the open sequence `seq` for `dir` with -err; checks status, log and that the object is closed. */
static void open_fault(ctest_t *t, const char *dir, unsigned k, int err, ports_kfs_err_t want, const char *log) {
    kf_init(&g_kf);
    kf_fail(&g_kf, k, 1u, err);
    CHECK_EQ_I64(t, open_at(dir, 0700u), want);
    CHECK_EQ_STR(t, kf_log(&g_kf), log);
    kf_log_reset(&g_kf);
    g_kf.fail_at = 0;
    if (want != PORTS_KFS_OK) {
        CHECK_EQ_I64(t, put_one(), PORTS_KFS_E_IO); /* closed: no seam call */
        CHECK_EQ_STR(t, kf_log(&g_kf), "");
        CHECK(t, !g_kf.dir_open);
    } else {
        CHECK_EQ_I64(t, put_one(), PORTS_KFS_OK);
    }
    posix_fs_close(&g_fs);
}

static void t_open_faults_at_open_dir(ctest_t *t) {
    open_fault(t, "/fake", 1, EIO, PORTS_KFS_E_IO, "D");
    open_fault(t, "/fake", 1, EACCES, PORTS_KFS_E_IO, "D");
    open_fault(t, "/fake", 1, ENOSPC, PORTS_KFS_E_NO_SPACE, "D");
    open_fault(t, "/fake", 1, EINTR, PORTS_KFS_OK, "DD");
    open_fault(t, "/new", 1, EIO, PORTS_KFS_E_IO, "D"); /* only -ENOENT leads to a mkdir */
}

static void t_open_faults_at_mkdir_and_the_second_open(ctest_t *t) {
    open_fault(t, "/new", 2, EIO, PORTS_KFS_E_IO, "DK");
    open_fault(t, "/new", 2, ENOSPC, PORTS_KFS_E_NO_SPACE, "DK");
    open_fault(t, "/new", 2, EDQUOT, PORTS_KFS_E_NO_SPACE, "DK");
    open_fault(t, "/new", 2, EINTR, PORTS_KFS_OK, "DKKD");
    open_fault(t, "/new", 3, EIO, PORTS_KFS_E_IO, "DKD");
    open_fault(t, "/new", 3, EINTR, PORTS_KFS_OK, "DKDD");
}

static void t_open_retries_interrupts_without_limit(ctest_t *t) {
    kf_init(&g_kf);
    kf_fail(&g_kf, 1, 40u, EINTR);
    CHECK_EQ_I64(t, open_at("/fake", 0700u), PORTS_KFS_OK);
    CHECK_EQ_U64(t, strlen(kf_log(&g_kf)), 41u);
    posix_fs_close(&g_fs);
}

static void t_close_is_one_seam_close_and_idempotent(ctest_t *t) {
    kf_init(&g_kf);
    CHECK_EQ_I64(t, open_at("/fake", 0700u), PORTS_KFS_OK);
    kf_log_reset(&g_kf);
    posix_fs_close(&g_fs);
    CHECK_EQ_STR(t, kf_log(&g_kf), "C");
    CHECK(t, !g_kf.dir_open);
    posix_fs_close(&g_fs);
    posix_fs_close(NULL);
    CHECK_EQ_STR(t, kf_log(&g_kf), "C");
    CHECK_EQ_I64(t, put_one(), PORTS_KFS_E_IO);
}

static void t_close_failures_are_ignored_and_never_repeated(ctest_t *t) {
    kf_init(&g_kf);
    CHECK_EQ_I64(t, open_at("/fake", 0700u), PORTS_KFS_OK);
    kf_log_reset(&g_kf);
    kf_fail(&g_kf, 1, 5u, EINTR);
    posix_fs_close(&g_fs);
    CHECK_EQ_STR(t, kf_log(&g_kf), "C");
    posix_fs_close(&g_fs);
    CHECK_EQ_STR(t, kf_log(&g_kf), "C");
    kf_init(&g_kf);
    CHECK_EQ_I64(t, open_at("/fake", 0700u), PORTS_KFS_OK);
    kf_log_reset(&g_kf);
    kf_fail(&g_kf, 1, 1u, EIO);
    posix_fs_close(&g_fs);
    CHECK_EQ_STR(t, kf_log(&g_kf), "C");
    CHECK_EQ_I64(t, put_one(), PORTS_KFS_E_IO);
}

static void t_an_object_can_be_reopened_after_close(ctest_t *t) {
    kf_init(&g_kf);
    CHECK_EQ_I64(t, open_at("/fake", 0700u), PORTS_KFS_OK);
    CHECK_EQ_I64(t, put_one(), PORTS_KFS_OK);
    posix_fs_close(&g_fs);
    CHECK_EQ_I64(t, open_at("/fake", 0700u), PORTS_KFS_OK);
    ports_kfs_t p = posix_fs_port(&g_fs);
    size_t n = 0;
    unsigned char b[4];
    CHECK_EQ_I64(t, p.ops->read_all(p.ctx, NM("k"), b, sizeof b, &n), PORTS_KFS_OK);
    CHECK_EQ_U64(t, n, 1);
    posix_fs_close(&g_fs);
}

static void t_a_leftover_temp_is_not_touched_by_open_and_never_listed(ctest_t *t) {
    ports_kfs_dirent_t ent[4];
    uint32_t cnt = 99u;
    bool more = true;
    kf_init(&g_kf);
    CHECK(t, kf_put(&g_kf, ".k.tmp", "garbage-from-a-crash", 20));
    CHECK_EQ_I64(t, open_at("/fake", 0700u), PORTS_KFS_OK);
    CHECK_EQ_STR(t, kf_log(&g_kf), "D");
    CHECK(t, kf_has(&g_kf, ".k.tmp"));
    ports_kfs_t p = posix_fs_port(&g_fs);
    CHECK_EQ_I64(t, p.ops->list(p.ctx, NM(""), ent, 4, &cnt, &more), PORTS_KFS_OK);
    CHECK_EQ_U64(t, cnt, 0);
    CHECK(t, !more);
    CHECK_EQ_I64(t, put_one(), PORTS_KFS_OK); /* the next replace truncates and then renames it away */
    CHECK(t, !kf_has(&g_kf, ".k.tmp"));
    CHECK(t, kf_is(&g_kf, "k", "x", 1));
    CHECK_EQ_U64(t, kf_dent_count(&g_kf), 1);
    posix_fs_close(&g_fs);
}

static void t_two_objects_are_independent(ctest_t *t) {
    static kf_t other;
    static posix_fs_t ofs;
    kit_rig_open(t, &g_rig);
    kf_init(&other);
    CHECK_EQ_I64(t, posix_fs_open(&ofs, kf_sys(), &other, "/fake", 0700u), PORTS_KFS_OK);
    ports_kfs_t po = posix_fs_port(&ofs);
    CHECK_EQ_I64(t, po.ops->replace(po.ctx, NM("only-in-other"), "x", 1, 0600u), PORTS_KFS_OK);
    CHECK(t, kf_has(&other, "only-in-other"));
    CHECK_EQ_U64(t, kf_dent_count(&g_rig.kf), 0);
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "");
    posix_fs_close(&ofs);
    CHECK(t, g_rig.kf.dir_open); /* closing one leaves the other open */
}

CTEST_SUITE("posix_fs_open",
    {"open_existing_directory", t_open_existing_directory},
    {"open_creates_a_missing_directory_once", t_open_creates_a_missing_directory_once},
    {"mkdir_mode_is_masked_with_0777", t_mkdir_mode_is_masked_with_0777},
    {"open_a_file_or_missing_parent_is_e_io", t_open_a_file_or_missing_parent_is_e_io},
    {"open_faults_at_open_dir", t_open_faults_at_open_dir},
    {"open_faults_at_mkdir_and_the_second_open", t_open_faults_at_mkdir_and_the_second_open},
    {"open_retries_interrupts_without_limit", t_open_retries_interrupts_without_limit},
    {"close_is_one_seam_close_and_idempotent", t_close_is_one_seam_close_and_idempotent},
    {"close_failures_are_ignored_and_never_repeated", t_close_failures_are_ignored_and_never_repeated},
    {"an_object_can_be_reopened_after_close", t_an_object_can_be_reopened_after_close},
    {"a_leftover_temp_is_not_touched_by_open_and_never_listed", t_a_leftover_temp_is_not_touched_by_open_and_never_listed},
    {"two_objects_are_independent", t_two_objects_are_independent})
