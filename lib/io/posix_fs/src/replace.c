/* posix_fs replace: the per-key temp name and the write-all loop. See lib/io/posix_fs/posix_fs.h. */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <string.h>

#include "lib/io/posix_fs/posix_fs.h"
#include "lib/io/posix_fs/src/ops_at.h"

static int64_t c_write(const posix_fs_t *f, int fd, const void *buf, size_t len) {
    int64_t r;
    do { r = f->sys->write(f->sys_ctx, fd, buf, len); } while (r == -EINTR);
    return r;
}

ports_kfs_err_t posix_fs_write_all(const posix_fs_t *f, int fd, const unsigned char *p, size_t n, size_t *done) {
    while (*done < n) {
        int64_t r = c_write(f, fd, p + *done, n - *done);
        if (r <= 0) {
            return posix_fs_map(r);
        }
        if ((uint64_t)r > n - *done) {
            return PORTS_KFS_E_IO;
        }
        *done += (size_t)r;
    }
    return PORTS_KFS_OK;
}

/* tmp = POSIX_FS_TEMP_PREFIX + name + POSIX_FS_TEMP_SUFFIX, NUL-terminated (name is already valid). */
static void temp_name(core_str_t name, char *tmp) {
    size_t pre = sizeof(POSIX_FS_TEMP_PREFIX) - 1u;
    memcpy(tmp, POSIX_FS_TEMP_PREFIX, pre);
    memcpy(tmp + pre, name.ptr, name.len);
    memcpy(tmp + pre + name.len, POSIX_FS_TEMP_SUFFIX, sizeof(POSIX_FS_TEMP_SUFFIX));
}

static ports_kfs_err_t replace_fill(const posix_fs_t *f, int fd, const void *p, size_t n, uint16_t mode) {
    size_t done = 0;
    int64_t r;
    ports_kfs_err_t st = posix_fs_write_all(f, fd, p, n, &done);
    if (st != PORTS_KFS_OK) {
        return st;
    }
    do { r = f->sys->fchmod(f->sys_ctx, fd, (unsigned)mode & 0777u); } while (r == -EINTR);
    if (r < 0) {
        return posix_fs_map(r);
    }
    r = posix_fs_c_fsync(f, fd);
    return r < 0 ? posix_fs_map(r) : PORTS_KFS_OK;
}

ports_kfs_err_t posix_fs_op_replace(void *c, core_str_t name, const void *p, size_t n, uint16_t mode) {
    posix_fs_t *f = c;
    char nm[PORTS_KFS_NAME_MAX + 1u];
    char tmp[POSIX_FS_TEMP_NAME_MAX + 1u];
    ports_kfs_err_t st;
    int64_t r;
    if (f == NULL || (n > 0u && p == NULL) || n > POSIX_FS_MAX_SIZE) {
        return PORTS_KFS_E_ARG;
    }
    st = posix_fs_gate_name(f, name, nm);
    if (st != PORTS_KFS_OK) {
        return st;
    }
    temp_name(name, tmp);
    r = posix_fs_c_openat(f, tmp, POSIX_FS_OPEN_TEMP);
    if (r < 0) {
        return posix_fs_map(r);
    }
    st = replace_fill(f, (int)r, p, n, mode);
    posix_fs_c_close(f, (int)r);
    if (st == PORTS_KFS_OK) {
        do { r = f->sys->renameat(f->sys_ctx, f->dir_fd, tmp, nm); } while (r == -EINTR);
        st = r < 0 ? posix_fs_map(r) : PORTS_KFS_OK;
    }
    if (st != PORTS_KFS_OK) {
        (void)posix_fs_c_unlinkat(f, tmp);
        return st;
    }
    r = posix_fs_c_fsync(f, f->dir_fd);
    return r < 0 ? posix_fs_map(r) : PORTS_KFS_OK;
}
