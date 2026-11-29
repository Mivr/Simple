/* posix_fs: the real libc table (posix_fs_sys_libc) in fresh directories under $TMPDIR (the cwd when unset). Every
 * test makes its directory and removes it, and checks that nothing else was left. Public header, the kfs table and
 * the seam table only. */
#define _GNU_SOURCE
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/io/posix_fs/tests/kit.h"

#define BIG 2000u

static char g_dir[KIT_PATH_MAX];
static char g_path[KIT_PATH_MAX + 64u];
static posix_fs_t g_fs;
static unsigned char g_src[BIG];
static unsigned char g_got[BIG];

static ports_kfs_err_t rep(const char *name, const void *p, size_t n, uint16_t mode) {
    ports_kfs_t k = posix_fs_port(&g_fs);
    return k.ops->replace(k.ctx, (core_str_t){name, strlen(name)}, p, n, mode);
}

static ports_kfs_err_t app(const char *name, const void *p, size_t n) {
    ports_kfs_t k = posix_fs_port(&g_fs);
    return k.ops->append_sync(k.ctx, (core_str_t){name, strlen(name)}, p, n);
}

static ports_kfs_err_t rd(const char *name, void *buf, size_t cap, size_t *n) {
    ports_kfs_t k = posix_fs_port(&g_fs);
    return k.ops->read_all(k.ctx, (core_str_t){name, strlen(name)}, buf, cap, n);
}

static ports_kfs_err_t rm(const char *name) {
    ports_kfs_t k = posix_fs_port(&g_fs);
    return k.ops->remove(k.ctx, (core_str_t){name, strlen(name)});
}

static void begin(ctest_t *t) {
    kit_tmpdir_make(t, g_dir);
    CHECK_EQ_I64(t, posix_fs_open(&g_fs, &posix_fs_sys_libc, NULL, g_dir, 0700u), PORTS_KFS_OK);
}

static void end(ctest_t *t, size_t leftover) {
    posix_fs_close(&g_fs);
    CHECK_EQ_U64(t, kit_tmpdir_remove(t, g_dir), leftover);
}

static unsigned mode_of(const char *name) {
    struct stat st;
    (void)snprintf(g_path, sizeof g_path, "%s/%s", g_dir, name);
    return stat(g_path, &st) != 0 ? 0xffffu : (unsigned)(st.st_mode & 07777u);
}

static void t_real_table_is_complete(ctest_t *t) {
    const posix_fs_sys_t *s = &posix_fs_sys_libc;
    CHECK(t, s->open_dir && s->mkdir && s->openat && s->read && s->write && s->fsize && s->stat_size);
    CHECK(t, s->ftruncate && s->fchmod && s->fsync && s->renameat && s->unlinkat && s->statvfs);
    CHECK(t, s->dir_begin && s->dir_next && s->dir_end && s->close);
}

static void t_real_seam_calls_and_negative_errno(ctest_t *t) {
    const posix_fs_sys_t *s = &posix_fs_sys_libc;
    kit_tmpdir_make(t, g_dir);
    int64_t d = s->open_dir(NULL, g_dir);
    CHECK(t, d >= 0);
    CHECK_EQ_I64(t, s->open_dir(NULL, "/nonexistent-dir-for-posix-fs-test"), -ENOENT);
    CHECK_EQ_I64(t, s->mkdir(NULL, g_dir, 0700u), -EEXIST);
    CHECK_EQ_I64(t, s->openat(NULL, (int)d, "f", POSIX_FS_OPEN_READ), -ENOENT);
    CHECK_EQ_I64(t, s->openat(NULL, (int)d, "f", POSIX_FS_OPEN_APPEND), -ENOENT);
    int64_t f = s->openat(NULL, (int)d, "f", POSIX_FS_OPEN_APPEND_NEW);
    CHECK(t, f >= 0);
    CHECK_EQ_I64(t, s->openat(NULL, (int)d, "f", POSIX_FS_OPEN_APPEND_NEW), -EEXIST);
    CHECK_EQ_I64(t, s->write(NULL, (int)f, "abc", 3), 3);
    CHECK_EQ_I64(t, s->fsize(NULL, (int)f), 3);
    CHECK_EQ_I64(t, s->stat_size(NULL, (int)d, "f"), 3);
    CHECK_EQ_I64(t, s->stat_size(NULL, (int)d, "nope"), -ENOENT);
    CHECK_EQ_I64(t, s->fchmod(NULL, (int)f, 0640u), 0);
    CHECK_EQ_I64(t, s->ftruncate(NULL, (int)f, 1), 0);
    CHECK_EQ_I64(t, s->fsync(NULL, (int)f), 0);
    CHECK_EQ_I64(t, s->fsync(NULL, (int)d), 0);
    CHECK_EQ_I64(t, s->renameat(NULL, (int)d, "f", "g"), 0);
    CHECK_EQ_I64(t, s->renameat(NULL, (int)d, "f", "h"), -ENOENT);
    CHECK_EQ_I64(t, s->close(NULL, (int)f), 0);
    CHECK_EQ_I64(t, s->close(NULL, (int)f), -EBADF);
    CHECK_EQ_I64(t, s->fsize(NULL, (int)f), -EBADF);
    CHECK_EQ_I64(t, s->unlinkat(NULL, (int)d, "g"), 0);
    CHECK_EQ_I64(t, s->unlinkat(NULL, (int)d, "g"), -ENOENT);
    uint64_t avail = 0, fr = 0;
    CHECK_EQ_I64(t, s->statvfs(NULL, (int)d, &avail, &fr), 0);
    CHECK(t, fr > 0u);
    CHECK_EQ_I64(t, s->close(NULL, (int)d), 0);
    CHECK_EQ_I64(t, s->fsync(NULL, (int)d), -EBADF);
    CHECK_EQ_U64(t, kit_tmpdir_remove(t, g_dir), 0);
}

static void t_real_closed_or_bad_descriptors_are_ebadf(ctest_t *t) {
    const posix_fs_sys_t *s = &posix_fs_sys_libc;
    uint64_t avail = 0, fr = 0;
    void *it = NULL;
    kit_tmpdir_make(t, g_dir);
    int64_t d = s->open_dir(NULL, g_dir);
    int64_t f = s->openat(NULL, (int)d, "f", POSIX_FS_OPEN_APPEND_NEW);
    CHECK(t, d >= 0 && f >= 0);
    CHECK_EQ_I64(t, s->fchmod(NULL, (int)f, 0600u), 0); /* controls */
    CHECK_EQ_I64(t, s->ftruncate(NULL, (int)f, 0), 0);
    CHECK_EQ_I64(t, s->close(NULL, (int)f), 0);
    CHECK_EQ_I64(t, s->fchmod(NULL, (int)f, 0600u), -EBADF);
    CHECK_EQ_I64(t, s->ftruncate(NULL, (int)f, 0), -EBADF);
    CHECK_EQ_I64(t, s->fsync(NULL, (int)f), -EBADF);
    CHECK_EQ_I64(t, s->read(NULL, (int)f, g_got, 1), -EBADF);
    CHECK_EQ_I64(t, s->statvfs(NULL, (int)d, &avail, &fr), 0);
    CHECK_EQ_I64(t, s->dir_begin(NULL, (int)d, &it), 0);
    s->dir_end(NULL, it);
    CHECK_EQ_I64(t, s->close(NULL, (int)d), 0);
    CHECK_EQ_I64(t, s->statvfs(NULL, (int)d, &avail, &fr), -EBADF);
    CHECK_EQ_I64(t, s->dir_begin(NULL, (int)d, &it), -EBADF);
    CHECK_EQ_I64(t, s->statvfs(NULL, -1, &avail, &fr), -EBADF);
    CHECK_EQ_I64(t, s->dir_begin(NULL, -1, &it), -EBADF);
    CHECK_EQ_U64(t, kit_tmpdir_remove(t, g_dir), 1);
}

static void t_real_scan_yields_every_entry_once(ctest_t *t) {
    const posix_fs_sys_t *s = &posix_fs_sys_libc;
    char name[POSIX_FS_NAME_BUF];
    unsigned dots = 0, files = 0, other = 0;
    kit_tmpdir_make(t, g_dir);
    CHECK(t, kit_dir_put(g_dir, "one", "1", 1));
    CHECK(t, kit_dir_put(g_dir, "two", "22", 2));
    int64_t d = s->open_dir(NULL, g_dir);
    void *it = NULL;
    CHECK(t, d >= 0);
    for (int round = 0; round < 2; round++) { /* a second scan starts again from the first entry */
        dots = files = other = 0;
        CHECK_EQ_I64(t, s->dir_begin(NULL, (int)d, &it), 0);
        for (int guard = 0; guard < 10; guard++) {
            int64_t r = s->dir_next(NULL, it, name);
            if (r != 1) {
                CHECK_EQ_I64(t, r, 0);
                break;
            }
            dots += (strcmp(name, ".") == 0 || strcmp(name, "..") == 0) ? 1u : 0u;
            files += (strcmp(name, "one") == 0 || strcmp(name, "two") == 0) ? 1u : 0u;
            other += 1u;
        }
        s->dir_end(NULL, it);
        CHECK_EQ_U64(t, dots, 2);
        CHECK_EQ_U64(t, files, 2);
        CHECK_EQ_U64(t, other, 4);
    }
    CHECK_EQ_I64(t, s->close(NULL, (int)d), 0);
    CHECK_EQ_U64(t, kit_tmpdir_remove(t, g_dir), 2);
}

static void t_real_replace_append_read_list_remove(ctest_t *t) {
    ports_kfs_dirent_t ent[4];
    ports_kfs_t k;
    uint32_t cnt = 0;
    bool more = true;
    size_t n = 0;
    size_t fds = kit_fd_count();
    begin(t);
    k = posix_fs_port(&g_fs);
    CHECK_EQ_I64(t, rep("book", "v1", 2, 0600u), PORTS_KFS_OK);
    CHECK_EQ_I64(t, rep("book", "version-2", 9, 0600u), PORTS_KFS_OK);
    CHECK_EQ_I64(t, app("audit", "line1\n", 6), PORTS_KFS_OK);
    CHECK_EQ_I64(t, app("audit", "line2\n", 6), PORTS_KFS_OK);
    CHECK_EQ_I64(t, rd("book", g_got, sizeof g_got, &n), PORTS_KFS_OK);
    CHECK(t, n == 9u && memcmp(g_got, "version-2", 9) == 0);
    CHECK_EQ_I64(t, rd("audit", g_got, sizeof g_got, &n), PORTS_KFS_OK);
    CHECK(t, n == 12u && memcmp(g_got, "line1\nline2\n", 12) == 0);
    CHECK_EQ_I64(t, k.ops->list(k.ctx, NM(""), ent, 4, &cnt, &more), PORTS_KFS_OK);
    CHECK_EQ_U64(t, cnt, 2);
    CHECK(t, !more);
    CHECK_EQ_STR(t, ent[0].name, "audit");
    CHECK_EQ_U64(t, ent[0].size, 12);
    CHECK_EQ_STR(t, ent[1].name, "book");
    CHECK_EQ_U64(t, ent[1].size, 9);
    CHECK_EQ_I64(t, k.ops->list(k.ctx, NM("audit"), ent, 1, &cnt, &more), PORTS_KFS_OK);
    CHECK(t, cnt == 1u && !more && strcmp(ent[0].name, "book") == 0);
    CHECK_EQ_U64(t, kit_dir_count(g_dir), 2); /* no temp file is left */
    CHECK_EQ_I64(t, rm("audit"), PORTS_KFS_OK);
    CHECK_EQ_I64(t, rm("audit"), PORTS_KFS_E_NOT_FOUND);
    CHECK_EQ_I64(t, rd("audit", g_got, sizeof g_got, &n), PORTS_KFS_E_NOT_FOUND);
    end(t, 1);
    CHECK_EQ_U64(t, kit_fd_count(), fds); /* no descriptor leaked by any of it */
}

static void t_real_modes_do_not_depend_on_the_umask(ctest_t *t) {
    mode_t old = umask(077);
    begin(t);
    CHECK_EQ_I64(t, rep("a", "x", 1, 0664u), PORTS_KFS_OK);
    CHECK_EQ_U64(t, mode_of("a"), 0664u); /* the explicit mode, not mode & ~umask */
    CHECK_EQ_I64(t, rep("a", "y", 1, 04777u), PORTS_KFS_OK);
    CHECK_EQ_U64(t, mode_of("a"), 0777u);
    CHECK_EQ_I64(t, rep("a", "y", 1, 0400u), PORTS_KFS_OK);
    CHECK_EQ_U64(t, mode_of("a"), 0400u);
    CHECK_EQ_I64(t, app("log", "x", 1), PORTS_KFS_OK);
    CHECK_EQ_U64(t, mode_of("log"), 0600u);
    CHECK_EQ_I64(t, app("log", "y", 1), PORTS_KFS_OK);
    CHECK_EQ_U64(t, mode_of("log"), 0600u);
    end(t, 2);
    (void)umask(old);
}

static void t_real_open_creates_a_missing_directory(ctest_t *t) {
    mode_t old = umask(0);
    size_t fds = kit_fd_count();
    kit_tmpdir_make(t, g_dir);
    (void)snprintf(g_path, sizeof g_path, "%s/sub", g_dir);
    CHECK_EQ_I64(t, posix_fs_open(&g_fs, &posix_fs_sys_libc, NULL, g_path, 0750u), PORTS_KFS_OK);
    CHECK_EQ_I64(t, rep("k", "x", 1, 0600u), PORTS_KFS_OK);
    posix_fs_close(&g_fs);
    CHECK_EQ_U64(t, mode_of("sub"), 0750u);
    (void)snprintf(g_path, sizeof g_path, "%s/sub/k", g_dir);
    CHECK_EQ_I64(t, unlink(g_path), 0);
    (void)snprintf(g_path, sizeof g_path, "%s/sub", g_dir);
    CHECK_EQ_I64(t, rmdir(g_path), 0);
    CHECK_EQ_U64(t, kit_tmpdir_remove(t, g_dir), 0);
    CHECK_EQ_U64(t, kit_fd_count(), fds);
    (void)umask(old);
}

static void t_real_open_failures(ctest_t *t) {
    size_t fds = kit_fd_count();
    kit_tmpdir_make(t, g_dir);
    CHECK(t, kit_dir_put(g_dir, "plain", "x", 1));
    (void)snprintf(g_path, sizeof g_path, "%s/plain", g_dir);
    CHECK_EQ_I64(t, posix_fs_open(&g_fs, &posix_fs_sys_libc, NULL, g_path, 0700u), PORTS_KFS_E_IO);
    (void)snprintf(g_path, sizeof g_path, "%s/no/parent", g_dir);
    CHECK_EQ_I64(t, posix_fs_open(&g_fs, &posix_fs_sys_libc, NULL, g_path, 0700u), PORTS_KFS_E_IO);
    CHECK_EQ_I64(t, rep("k", "x", 1, 0600u), PORTS_KFS_E_IO); /* closed after a failed open */
    CHECK_EQ_I64(t, posix_fs_open(&g_fs, &posix_fs_sys_libc, NULL, "", 0700u), PORTS_KFS_E_ARG);
    CHECK_EQ_U64(t, kit_dir_count(g_dir), 1); /* nothing was created */
    CHECK_EQ_U64(t, kit_tmpdir_remove(t, g_dir), 1);
    CHECK_EQ_U64(t, kit_fd_count(), fds);
}

static void t_real_leftover_temp_and_foreign_names(ctest_t *t) {
    ports_kfs_dirent_t ent[4];
    uint32_t cnt = 0;
    bool more = true;
    begin(t);
    CHECK(t, kit_dir_put(g_dir, ".a.tmp", "stale garbage from a crash", 26));
    CHECK(t, kit_dir_put(g_dir, ".other", "x", 1));
    CHECK(t, kit_dir_put(g_dir, "z", "zz", 2));
    ports_kfs_t k = posix_fs_port(&g_fs);
    CHECK_EQ_I64(t, k.ops->list(k.ctx, NM(""), ent, 4, &cnt, &more), PORTS_KFS_OK);
    CHECK(t, cnt == 1u && !more && strcmp(ent[0].name, "z") == 0);
    CHECK_EQ_I64(t, rep("a", "new", 3, 0600u), PORTS_KFS_OK);
    CHECK_EQ_U64(t, kit_dir_count(g_dir), 3); /* the temp was reused and renamed away; ".other" stays */
    size_t n = 0;
    CHECK(t, kit_dir_read(g_dir, "a", g_got, sizeof g_got, &n) && n == 3u && memcmp(g_got, "new", 3) == 0);
    end(t, 3);
}

static void t_real_subdirectory_is_listed_and_not_clobbered(ctest_t *t) {
    ports_kfs_dirent_t ent[4];
    uint32_t cnt = 0;
    bool more = true;
    begin(t);
    (void)snprintf(g_path, sizeof g_path, "%s/sub", g_dir);
    CHECK_EQ_I64(t, mkdir(g_path, 0700), 0);
    ports_kfs_t k = posix_fs_port(&g_fs);
    CHECK_EQ_I64(t, k.ops->list(k.ctx, NM(""), ent, 4, &cnt, &more), PORTS_KFS_OK); /* not filtered by type */
    CHECK(t, cnt == 1u && strcmp(ent[0].name, "sub") == 0);
    CHECK_EQ_I64(t, rep("sub", "x", 1, 0600u), PORTS_KFS_E_IO);
    CHECK_EQ_U64(t, kit_dir_count(g_dir), 1); /* the temp file was unlinked again */
    CHECK_EQ_I64(t, app("sub", "x", 1), PORTS_KFS_E_IO);
    CHECK_EQ_I64(t, rm("sub"), PORTS_KFS_E_IO);
    CHECK_EQ_I64(t, rmdir(g_path), 0);
    end(t, 0);
}

static void t_real_large_content_and_too_big(ctest_t *t) {
    size_t n = 0;
    for (size_t i = 0; i < BIG; i++) {
        g_src[i] = (unsigned char)(i * 31u + (i >> 8));
    }
    begin(t);
    CHECK_EQ_I64(t, rep("big", g_src, BIG, 0600u), PORTS_KFS_OK);
    CHECK_EQ_I64(t, rd("big", g_got, sizeof g_got, &n), PORTS_KFS_OK);
    CHECK(t, n == BIG && memcmp(g_got, g_src, BIG) == 0);
    CHECK_EQ_I64(t, app("big", g_src, 100), PORTS_KFS_OK);
    n = 0;
    CHECK_EQ_I64(t, rd("big", g_got, 100, &n), PORTS_KFS_E_TOO_BIG);
    CHECK_EQ_U64(t, n, BIG + 100u);
    CHECK_EQ_I64(t, posix_fs_port(&g_fs).ops->read_all(&g_fs, NM("big"), NULL, 0, &n), PORTS_KFS_E_TOO_BIG);
    CHECK_EQ_I64(t, rep("empty", NULL, 0, 0600u), PORTS_KFS_OK);
    CHECK_EQ_I64(t, posix_fs_port(&g_fs).ops->read_all(&g_fs, NM("empty"), NULL, 0, &n), PORTS_KFS_OK);
    CHECK_EQ_U64(t, n, 0);
    end(t, 2);
}

static void t_real_free_bytes(ctest_t *t) {
    uint64_t out = 0;
    struct statvfs sv;
    begin(t);
    CHECK_EQ_I64(t, posix_fs_port(&g_fs).ops->free_bytes(&g_fs, &out), PORTS_KFS_OK);
    CHECK_EQ_I64(t, statvfs(g_dir, &sv), 0);
    CHECK(t, out > 0u);
    CHECK(t, out <= (uint64_t)sv.f_blocks * (uint64_t)sv.f_frsize);
    end(t, 0);
}

static void t_real_the_object_follows_its_directory_descriptor(ctest_t *t) {
    static char moved[KIT_PATH_MAX + 8u];
    begin(t);
    (void)snprintf(moved, sizeof moved, "%s.moved", g_dir);
    CHECK_EQ_I64(t, rename(g_dir, moved), 0);
    CHECK_EQ_I64(t, rep("k", "x", 1, 0600u), PORTS_KFS_OK);
    posix_fs_close(&g_fs);
    CHECK_EQ_U64(t, kit_dir_count(moved), 1);
    CHECK_EQ_U64(t, kit_tmpdir_remove(t, moved), 1);
}

CTEST_SUITE("posix_fs_real",
    {"real_table_is_complete", t_real_table_is_complete},
    {"real_seam_calls_and_negative_errno", t_real_seam_calls_and_negative_errno},
    {"real_closed_or_bad_descriptors_are_ebadf", t_real_closed_or_bad_descriptors_are_ebadf},
    {"real_scan_yields_every_entry_once", t_real_scan_yields_every_entry_once},
    {"real_replace_append_read_list_remove", t_real_replace_append_read_list_remove},
    {"real_modes_do_not_depend_on_the_umask", t_real_modes_do_not_depend_on_the_umask},
    {"real_open_creates_a_missing_directory", t_real_open_creates_a_missing_directory},
    {"real_open_failures", t_real_open_failures},
    {"real_leftover_temp_and_foreign_names", t_real_leftover_temp_and_foreign_names},
    {"real_subdirectory_is_listed_and_not_clobbered", t_real_subdirectory_is_listed_and_not_clobbered},
    {"real_large_content_and_too_big", t_real_large_content_and_too_big},
    {"real_free_bytes", t_real_free_bytes},
    {"real_the_object_follows_its_directory_descriptor", t_real_the_object_follows_its_directory_descriptor})
