/* posix_fs: read_at and truncate (see lib/io/posix_fs/posix_fs.h). */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <unistd.h>

#include "lib/io/posix_fs/src/ops_at.h"

int64_t posix_fs_sys_pread(void *ctx, int fd, void *buf, size_t len, uint64_t offset) {
    ssize_t r;
    (void)ctx;
    r = pread(fd, buf, len, (off_t)offset);
    return r < 0 ? -(int64_t)errno : (int64_t)r;
}

/* pread loop: exactly `want` bytes at offset + done; a short pread continues, 0 or too many is E_IO. */
static ports_kfs_err_t pread_fill(const posix_fs_t *f, int fd, unsigned char *buf, size_t want, uint64_t offset) {
    size_t done = 0;
    while (done < want) {
        int64_t r;
        do { r = f->sys->pread(f->sys_ctx, fd, buf + done, want - done, offset + done); } while (r == -EINTR);
        if (r <= 0) {
            return posix_fs_map(r);
        }
        if ((uint64_t)r > want - done) {
            return PORTS_KFS_E_IO;
        }
        done += (size_t)r;
    }
    return PORTS_KFS_OK;
}

/* The open of both operations: -ENOENT is NOT_FOUND here only. */
static ports_kfs_err_t open_existing(const posix_fs_t *f, const char *nm, posix_fs_open_kind_t kind, int *fd) {
    int64_t r = posix_fs_c_openat(f, nm, kind);
    if (r < 0) {
        return r == -ENOENT ? PORTS_KFS_E_NOT_FOUND : posix_fs_map(r);
    }
    *fd = (int)r;
    return PORTS_KFS_OK;
}

ports_kfs_err_t posix_fs_op_read_at(void *ctx, core_str_t name, uint64_t offset, void *buf, size_t cap, size_t *n) {
    const posix_fs_t *f = ctx;
    char nm[PORTS_KFS_NAME_MAX + 1u];
    ports_kfs_err_t st;
    int fd;
    int64_t size;
    if (f == NULL || n == NULL || (cap > 0u && buf == NULL)) {
        return PORTS_KFS_E_ARG;
    }
    st = posix_fs_gate_name(f, name, nm);
    if (st == PORTS_KFS_OK) {
        st = open_existing(f, nm, POSIX_FS_OPEN_READ, &fd);
    }
    if (st != PORTS_KFS_OK) {
        return st;
    }
    size = posix_fs_c_fsize(f, fd);
    if (size < 0) {
        st = posix_fs_map(size);
    } else {
        size_t want = offset >= (uint64_t)size ? 0u : (size_t)((uint64_t)size - offset);
        want = want < cap ? want : cap;
        st = pread_fill(f, fd, buf, want, offset);
        if (st == PORTS_KFS_OK) {
            *n = want;
        }
    }
    posix_fs_c_close(f, fd);
    return st;
}

/* ftruncate then fsync on the opened file, each repeated on EINTR. */
static ports_kfs_err_t shrink_sync(const posix_fs_t *f, int fd, uint64_t size) {
    int64_t r;
    do { r = f->sys->ftruncate(f->sys_ctx, fd, size); } while (r == -EINTR);
    if (r < 0) {
        return posix_fs_map(r);
    }
    r = posix_fs_c_fsync(f, fd);
    return r < 0 ? posix_fs_map(r) : PORTS_KFS_OK;
}

ports_kfs_err_t posix_fs_op_truncate(void *ctx, core_str_t name, uint64_t size) {
    const posix_fs_t *f = ctx;
    char nm[PORTS_KFS_NAME_MAX + 1u];
    ports_kfs_err_t st;
    int fd;
    int64_t cur;
    if (f == NULL) {
        return PORTS_KFS_E_ARG;
    }
    st = posix_fs_gate_name(f, name, nm);
    if (st == PORTS_KFS_OK) {
        st = open_existing(f, nm, POSIX_FS_OPEN_APPEND, &fd);
    }
    if (st != PORTS_KFS_OK) {
        return st;
    }
    cur = posix_fs_c_fsize(f, fd);
    if (cur < 0) {
        st = posix_fs_map(cur);
    } else {
        st = size > (uint64_t)cur ? PORTS_KFS_E_ARG : shrink_sync(f, fd, size);
    }
    posix_fs_c_close(f, fd);
    return st;
}
