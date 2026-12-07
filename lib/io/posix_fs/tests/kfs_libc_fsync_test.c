#include <errno.h>
#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/io/posix_fs/posix_fs.h"
#include "lib/io/posix_fs/tests/kit.h"

static char fsync_directory[KIT_PATH_MAX];

static void t_libc_fsync_syncs_an_open_directory(ctest_t *test) {
    char *path = fsync_directory;
    int64_t descriptor;
    kit_tmpdir_make(test, path);
    descriptor = posix_fs_sys_libc.open_dir(NULL, path);
    CHECK(test, descriptor >= 0 && descriptor <= INT32_MAX);
    CHECK_EQ_I64(test, posix_fs_libc_fsync((int32_t)descriptor), 0);
    CHECK_EQ_I64(test, posix_fs_sys_libc.close(NULL, (int)descriptor), 0);
    CHECK_EQ_U64(test, kit_tmpdir_remove(test, path), 0);
}

static void t_libc_fsync_of_no_descriptor_is_a_bad_descriptor(ctest_t *test) {
    CHECK_EQ_I64(test, posix_fs_libc_fsync(-1), -EBADF);
}

CTEST_SUITE("kfs_libc_fsync", {"libc_fsync_syncs_an_open_directory", t_libc_fsync_syncs_an_open_directory},
            {"libc_fsync_of_no_descriptor_is_a_bad_descriptor", t_libc_fsync_of_no_descriptor_is_a_bad_descriptor})
