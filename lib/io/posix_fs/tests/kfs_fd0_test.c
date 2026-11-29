/* posix_fs: descriptor 0 is a valid descriptor. A seam open_dir or openat that returns 0 is a success whose result
 * is used as the descriptor. Public header and the kfs table only. */
#include <errno.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/posix_fs/tests/kit.h"

static kit_rig_t g_rig;
static kf_t g_kf;
static posix_fs_t g_fs;
static unsigned char g_buf[16];

static void t_file_descriptor_zero_in_every_operation(ctest_t *t) {
    ports_kfs_t p;
    size_t n = 0;
    kit_rig_open(t, &g_rig);
    g_rig.kf.fd_base = 0;
    p = g_rig.port;
    CHECK(t, kf_put(&g_rig.kf, "old", "hello", 5));
    CHECK_EQ_I64(t, p.ops->read_all(p.ctx, NM("old"), g_buf, sizeof g_buf, &n), PORTS_KFS_OK);
    CHECK(t, n == 5u && memcmp(g_buf, "hello", 5) == 0);
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "rZRC");
    CHECK_EQ_I64(t, p.ops->replace(p.ctx, NM("new"), "abc", 3, 0600u), PORTS_KFS_OK);
    CHECK(t, kf_is(&g_rig.kf, "new", "abc", 3));
    CHECK_EQ_I64(t, p.ops->append_sync(p.ctx, NM("log"), "x", 1), PORTS_KFS_OK);
    CHECK_EQ_I64(t, p.ops->append_sync(p.ctx, NM("log"), "y", 1), PORTS_KFS_OK);
    CHECK(t, kf_is(&g_rig.kf, "log", "xy", 2));
    CHECK_EQ_U64(t, kf_open_fds(&g_rig.kf), 0);
    CHECK_EQ_U64(t, g_rig.kf.bad_calls, 0);
}

static void t_a_failed_write_still_closes_descriptor_zero(ctest_t *t) {
    kit_rig_open(t, &g_rig);
    g_rig.kf.fd_base = 0;
    kf_fail(&g_rig.kf, 2, 1u, ENOSPC);
    CHECK_EQ_I64(t, g_rig.port.ops->replace(g_rig.port.ctx, NM("k"), "abc", 3, 0600u), PORTS_KFS_E_NO_SPACE);
    CHECK_EQ_STR(t, kf_log(&g_rig.kf), "OWCL");
    CHECK_EQ_U64(t, kf_open_fds(&g_rig.kf), 0);
}

static void t_directory_descriptor_zero(ctest_t *t) {
    ports_kfs_dirent_t ent[2];
    uint32_t cnt = 99u;
    bool more = true;
    uint64_t fr = 0;
    size_t n = 0;
    kf_init(&g_kf);
    g_kf.dir_fd = 0;
    CHECK_EQ_I64(t, posix_fs_open(&g_fs, kf_sys(), &g_kf, "/fake", 0700u), PORTS_KFS_OK);
    ports_kfs_t p = posix_fs_port(&g_fs);
    CHECK_EQ_I64(t, p.ops->replace(p.ctx, NM("a"), "1", 1, 0600u), PORTS_KFS_OK);
    CHECK_EQ_I64(t, p.ops->append_sync(p.ctx, NM("b"), "22", 2), PORTS_KFS_OK);
    CHECK_EQ_I64(t, p.ops->list(p.ctx, NM(""), ent, 2, &cnt, &more), PORTS_KFS_OK);
    CHECK_EQ_U64(t, cnt, 2);
    CHECK_EQ_I64(t, p.ops->read_all(p.ctx, NM("b"), g_buf, sizeof g_buf, &n), PORTS_KFS_OK);
    CHECK_EQ_I64(t, p.ops->free_bytes(p.ctx, &fr), PORTS_KFS_OK);
    CHECK_EQ_I64(t, p.ops->remove(p.ctx, NM("a")), PORTS_KFS_OK);
    CHECK_EQ_U64(t, g_kf.bad_calls, 0);
    CHECK_EQ_U64(t, g_kf.unsynced_renames, 0);
    CHECK(t, !g_kf.dir_dirty);
    g_kf.log[0] = '\0';
    g_kf.nlog = 0;
    posix_fs_close(&g_fs);
    CHECK_EQ_STR(t, kf_log(&g_kf), "C");
    CHECK(t, !g_kf.dir_open);
    CHECK_EQ_I64(t, p.ops->remove(p.ctx, NM("b")), PORTS_KFS_E_IO); /* closed, not "descriptor 0 is absent" */
}

CTEST_SUITE("posix_fs_fd0",
    {"file_descriptor_zero_in_every_operation", t_file_descriptor_zero_in_every_operation},
    {"a_failed_write_still_closes_descriptor_zero", t_a_failed_write_still_closes_descriptor_zero},
    {"directory_descriptor_zero", t_directory_descriptor_zero})
