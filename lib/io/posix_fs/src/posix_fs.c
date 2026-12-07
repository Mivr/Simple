/* posix_fs: ports_kfs_t over a directory descriptor and a syscall seam. See lib/io/posix_fs/posix_fs.h. */
#define _POSIX_C_SOURCE 200809L
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>

#include "lib/io/posix_fs/posix_fs.h"
#include "lib/io/posix_fs/src/ops_at.h"
#define SEAM_ENTRIES 18u
#define DIR_FLAGS (O_RDONLY | O_DIRECTORY | O_CLOEXEC)
_Static_assert(sizeof(posix_fs_sys_t) == SEAM_ENTRIES * sizeof(void (*)(void)), "seam table is 18 pointers");
static int64_t neg(int64_t r) { return r < 0 ? -(int64_t)errno : r; }
static int64_t sys_open_dir(void *c, const char *p) { (void)c; return neg(open(p, DIR_FLAGS)); }
static int64_t sys_mkdir(void *c, const char *path, unsigned mode) { (void)c; return neg(mkdir(path, (mode_t)mode)); }
static int64_t sys_read(void *c, int fd, void *buf, size_t len) { (void)c; return neg(read(fd, buf, len)); }
static int64_t sys_write(void *c, int fd, const void *buf, size_t len) { (void)c; return neg(write(fd, buf, len)); }
static int64_t sys_ftruncate(void *c, int fd, uint64_t len) { (void)c; return neg(ftruncate(fd, (off_t)len)); }
static int64_t sys_fchmod(void *c, int fd, unsigned mode) { (void)c; return neg(fchmod(fd, (mode_t)mode)); }
static int64_t sys_fsync(void *c, int fd) { (void)c; return neg(fsync(fd)); }
static int64_t sys_unlinkat(void *c, int dir_fd, const char *name) { (void)c; return neg(unlinkat(dir_fd, name, 0)); }
static int64_t sys_close(void *c, int fd) { (void)c; return neg(close(fd)); }
static void sys_dir_end(void *c, void *it) { (void)c; (void)closedir((DIR *)it); }
static int64_t sys_renameat(void *c, int dir_fd, const char *from, const char *to) {
    (void)c;
    return neg(renameat(dir_fd, from, dir_fd, to));
}

static int64_t sys_openat(void *c, int dir_fd, const char *name, posix_fs_open_kind_t kind) {
    static const int flags[] = {
        O_RDONLY | O_CLOEXEC,
        O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC,
        O_WRONLY | O_APPEND | O_CREAT | O_EXCL | O_CLOEXEC,
        O_WRONLY | O_APPEND | O_CLOEXEC,
    };
    (void)c;
    return neg(openat(dir_fd, name, flags[kind], (mode_t)0600));
}

static int64_t sys_fsize(void *c, int fd) {
    struct stat st;
    (void)c;
    return neg(fstat(fd, &st) < 0 ? -1 : (int64_t)st.st_size);
}

static int64_t sys_stat_size(void *c, int dir_fd, const char *name) {
    struct stat st;
    (void)c;
    return neg(fstatat(dir_fd, name, &st, AT_SYMLINK_NOFOLLOW) < 0 ? -1 : (int64_t)st.st_size);
}

static int64_t sys_statvfs(void *c, int dir_fd, uint64_t *avail, uint64_t *frsize) {
    struct statvfs sv;
    (void)c;
    if (fstatvfs(dir_fd, &sv) < 0) {
        return -(int64_t)errno;
    }
    *avail = (uint64_t)sv.f_bavail;
    *frsize = (uint64_t)sv.f_frsize;
    return 0;
}

static int64_t sys_dir_begin(void *c, int dir_fd, void **it) {
    int fd = openat(dir_fd, ".", DIR_FLAGS);
    DIR *d = fdopendir(fd);
    int e = errno;
    (void)c;
    if (d == NULL) {
        (void)close(fd);
        return -(int64_t)e;
    }
    *it = d;
    return 0;
}

static int64_t sys_dir_next(void *c, void *it, char *name) {
    struct dirent *e;
    (void)c;
    errno = 0;
    e = readdir((DIR *)it);
    if (e == NULL) {
        return -(int64_t)errno;
    }
    memcpy(name, e->d_name, strlen(e->d_name) + 1u);
    return 1;
}

const posix_fs_sys_t posix_fs_sys_libc = {
    sys_open_dir, sys_mkdir, sys_openat, sys_read, sys_write, sys_fsize, sys_stat_size, sys_ftruncate, sys_fchmod,
    sys_fsync, sys_renameat, sys_unlinkat, sys_statvfs, sys_dir_begin, sys_dir_next, sys_dir_end, sys_close,
    posix_fs_sys_pread,
};

int64_t posix_fs_libc_fsync(int32_t descriptor) {
    return sys_fsync(NULL, descriptor);
}
ports_kfs_err_t posix_fs_map(int64_t r) {
    return (r == -ENOSPC || r == -EDQUOT || r == -EFBIG) ? PORTS_KFS_E_NO_SPACE : PORTS_KFS_E_IO;
}

int64_t posix_fs_c_openat(const posix_fs_t *f, const char *nm, posix_fs_open_kind_t kind) {
    int64_t r;
    do { r = f->sys->openat(f->sys_ctx, f->dir_fd, nm, kind); } while (r == -EINTR);
    return r;
}

int64_t posix_fs_c_fsize(const posix_fs_t *f, int fd) {
    int64_t r;
    do { r = f->sys->fsize(f->sys_ctx, fd); } while (r == -EINTR);
    return r;
}

int64_t posix_fs_c_fsync(const posix_fs_t *f, int fd) {
    int64_t r;
    do { r = f->sys->fsync(f->sys_ctx, fd); } while (r == -EINTR);
    return r;
}

int64_t posix_fs_c_unlinkat(const posix_fs_t *f, const char *nm) {
    int64_t r;
    do { r = f->sys->unlinkat(f->sys_ctx, f->dir_fd, nm); } while (r == -EINTR);
    return r;
}

void posix_fs_c_close(const posix_fs_t *f, int fd) { (void)f->sys->close(f->sys_ctx, fd); }

static bool name_ok(core_str_t s) {
    if (s.ptr == NULL || s.len < 1u || s.len > PORTS_KFS_NAME_MAX || s.ptr[0] == '.') {
        return false;
    }
    for (size_t i = 0; i < s.len; i++) {
        unsigned char ch = (unsigned char)s.ptr[i];
        if (ch < 0x20u || ch == 0x7fu || ch == (unsigned char)'/') {
            return false;
        }
    }
    return true;
}

/* Checks 3 and 4, then the NUL-terminated copy of the name. */
ports_kfs_err_t posix_fs_gate_name(const posix_fs_t *f, core_str_t name, char *nm) {
    if (!name_ok(name)) {
        return PORTS_KFS_E_NAME;
    }
    if (!f->is_open) {
        return PORTS_KFS_E_IO;
    }
    memcpy(nm, name.ptr, name.len);
    nm[name.len] = '\0';
    return PORTS_KFS_OK;
}

static ports_kfs_err_t read_fill(const posix_fs_t *f, int fd, unsigned char *buf, size_t size) {
    size_t got = 0;
    while (got < size) {
        int64_t r;
        do { r = f->sys->read(f->sys_ctx, fd, buf + got, size - got); } while (r == -EINTR);
        if (r <= 0) {
            return posix_fs_map(r); /* 0 (EOF before the size) is E_IO like any non-space error */
        }
        if ((uint64_t)r > size - got) {
            return PORTS_KFS_E_IO;
        }
        got += (size_t)r;
    }
    return PORTS_KFS_OK;
}

static ports_kfs_err_t op_read_all(void *c, core_str_t name, void *buf, size_t cap, size_t *n) {
    posix_fs_t *f = c;
    char nm[PORTS_KFS_NAME_MAX + 1u];
    ports_kfs_err_t st;
    int64_t r;
    if (f == NULL || n == NULL || (cap > 0u && buf == NULL)) {
        return PORTS_KFS_E_ARG;
    }
    st = posix_fs_gate_name(f, name, nm);
    if (st != PORTS_KFS_OK) {
        return st;
    }
    r = posix_fs_c_openat(f, nm, POSIX_FS_OPEN_READ);
    if (r < 0) {
        return r == -ENOENT ? PORTS_KFS_E_NOT_FOUND : posix_fs_map(r);
    }
    int fd = (int)r;
    r = posix_fs_c_fsize(f, fd);
    if (r < 0) {
        st = posix_fs_map(r);
    } else if ((uint64_t)r > cap) {
        *n = (size_t)r;
        st = PORTS_KFS_E_TOO_BIG;
    } else {
        st = read_fill(f, fd, buf, (size_t)r);
        if (st == PORTS_KFS_OK) {
            *n = (size_t)r;
        }
    }
    posix_fs_c_close(f, fd);
    return st;
}

/* fsize, write, file fsync, directory fsync if created. *done = bytes accepted, *prev = old size. */
static ports_kfs_err_t append_fill(const posix_fs_t *f, int fd, bool created, const void *p, size_t n, size_t *done,
                                   uint64_t *prev) {
    int64_t r;
    ports_kfs_err_t st;
    if (n > 0u) {
        r = posix_fs_c_fsize(f, fd);
        if (r < 0) {
            return posix_fs_map(r);
        }
        *prev = (uint64_t)r;
        st = posix_fs_write_all(f, fd, p, n, done);
        if (st != PORTS_KFS_OK) {
            return st;
        }
    }
    r = posix_fs_c_fsync(f, fd);
    if (r >= 0 && created) {
        r = posix_fs_c_fsync(f, f->dir_fd);
    }
    return r < 0 ? posix_fs_map(r) : PORTS_KFS_OK;
}

static ports_kfs_err_t op_append(void *c, core_str_t name, const void *p, size_t n) {
    posix_fs_t *f = c;
    char nm[PORTS_KFS_NAME_MAX + 1u];
    ports_kfs_err_t st;
    bool created = true;
    size_t done = 0;
    uint64_t prev;
    int64_t r;
    if (f == NULL || (n > 0u && p == NULL) || n > POSIX_FS_MAX_SIZE) {
        return PORTS_KFS_E_ARG;
    }
    st = posix_fs_gate_name(f, name, nm);
    if (st != PORTS_KFS_OK) {
        return st;
    }
    r = posix_fs_c_openat(f, nm, POSIX_FS_OPEN_APPEND_NEW);
    if (r == -EEXIST) {
        created = false;
        r = posix_fs_c_openat(f, nm, POSIX_FS_OPEN_APPEND);
    }
    if (r < 0) {
        return posix_fs_map(r);
    }
    st = append_fill(f, (int)r, created, p, n, &done, &prev);
    if (st != PORTS_KFS_OK && done > 0u) {
        int64_t t;
        do { t = f->sys->ftruncate(f->sys_ctx, (int)r, prev); } while (t == -EINTR);
        st = t < 0 ? PORTS_KFS_E_IO : st;
    }
    posix_fs_c_close(f, (int)r);
    return st;
}

/* a > b in bytewise (unsigned) order; a proper prefix sorts first, equal is not greater. */
static bool name_gt(const char *a, size_t alen, const char *b, size_t blen) {
    for (size_t i = 0; i < alen && i < blen; i++) {
        unsigned char x = (unsigned char)a[i], y = (unsigned char)b[i];
        if (x > y) {
            return true;
        }
        if (x < y) {
            return false;
        }
    }
    return alen > blen;
}

/* Inserts the candidate into the sorted prefix out[0..*m) of at most cap entries. */
static void list_insert(ports_kfs_dirent_t *out, uint32_t cap, uint32_t *m, const char *nm, size_t len) {
    uint32_t i = *m;
    if (i == cap) {
        i -= 1u;
        if (!name_gt(out[i].name, out[i].name_len, nm, len)) {
            return;
        }
    } else {
        *m += 1u;
    }
    for (; i > 0u && name_gt(out[i - 1u].name, out[i - 1u].name_len, nm, len); i--) {
        out[i] = out[i - 1u];
    }
    memcpy(out[i].name, nm, len);
    out[i].name[len] = '\0';
    out[i].name_len = (uint8_t)len;
}

static ports_kfs_err_t list_scan(const posix_fs_t *f, core_str_t after, ports_kfs_dirent_t *out, uint32_t cap,
                                 uint32_t *m, uint64_t *total) {
    char nm[POSIX_FS_NAME_BUF];
    void *it = NULL;
    int64_t r;
    do { r = f->sys->dir_begin(f->sys_ctx, f->dir_fd, &it); } while (r == -EINTR);
    if (r < 0) {
        return posix_fs_map(r);
    }
    for (;;) {
        do { r = f->sys->dir_next(f->sys_ctx, it, nm); } while (r == -EINTR);
        if (r <= 0) {
            break;
        }
        size_t len = strlen(nm);
        if (name_ok((core_str_t){nm, len}) && name_gt(nm, len, after.ptr, after.len)) {
            *total += 1u;
            list_insert(out, cap, m, nm, len);
        }
    }
    f->sys->dir_end(f->sys_ctx, it);
    return r < 0 ? posix_fs_map(r) : PORTS_KFS_OK;
}

static ports_kfs_err_t op_list(void *c, core_str_t after, ports_kfs_dirent_t *out, uint32_t cap, uint32_t *n,
                               bool *more) {
    posix_fs_t *f = c;
    uint32_t m = 0;
    uint64_t total = 0;
    ports_kfs_err_t st;
    if (f == NULL || out == NULL || n == NULL || more == NULL || cap == 0u || (after.len > 0u && after.ptr == NULL)) {
        return PORTS_KFS_E_ARG;
    }
    if (!f->is_open) {
        return PORTS_KFS_E_IO;
    }
    st = list_scan(f, after, out, cap, &m, &total);
    for (uint32_t i = 0; st == PORTS_KFS_OK && i < m; i++) {
        int64_t r;
        do { r = f->sys->stat_size(f->sys_ctx, f->dir_fd, out[i].name); } while (r == -EINTR);
        if (r < 0) {
            st = posix_fs_map(r);
        } else {
            out[i].size = (uint64_t)r;
        }
    }
    if (st == PORTS_KFS_OK) {
        *n = m;
        *more = total > cap;
    }
    return st;
}

static ports_kfs_err_t op_remove(void *c, core_str_t name) {
    posix_fs_t *f = c;
    char nm[PORTS_KFS_NAME_MAX + 1u];
    ports_kfs_err_t st;
    int64_t r;
    if (f == NULL) {
        return PORTS_KFS_E_ARG;
    }
    st = posix_fs_gate_name(f, name, nm);
    if (st != PORTS_KFS_OK) {
        return st;
    }
    r = posix_fs_c_unlinkat(f, nm);
    if (r < 0) {
        return r == -ENOENT ? PORTS_KFS_E_NOT_FOUND : posix_fs_map(r);
    }
    r = posix_fs_c_fsync(f, f->dir_fd);
    return r < 0 ? posix_fs_map(r) : PORTS_KFS_OK;
}

static ports_kfs_err_t op_free_bytes(void *c, uint64_t *out) {
    posix_fs_t *f = c;
    uint64_t avail;
    uint64_t frsize;
    int64_t r;
    if (f == NULL || out == NULL) {
        return PORTS_KFS_E_ARG;
    }
    if (!f->is_open) {
        return PORTS_KFS_E_IO;
    }
    do { r = f->sys->statvfs(f->sys_ctx, f->dir_fd, &avail, &frsize); } while (r == -EINTR);
    if (r < 0) {
        return posix_fs_map(r);
    }
    *out = frsize == 0u ? 0u : (avail > UINT64_MAX / frsize ? UINT64_MAX : avail * frsize);
    return PORTS_KFS_OK;
}

static const ports_kfs_ops_t k_ops = {
    op_read_all, posix_fs_op_read_at, posix_fs_op_truncate, posix_fs_op_replace, op_append, op_list, op_remove,
    op_free_bytes};
static bool sys_file_calls_complete(const posix_fs_sys_t *sys) {
    return sys->open_dir != NULL && sys->mkdir != NULL && sys->openat != NULL && sys->read != NULL &&
           sys->write != NULL && sys->fsize != NULL && sys->stat_size != NULL && sys->ftruncate != NULL &&
           sys->fchmod != NULL;
}
static bool sys_directory_calls_complete(const posix_fs_sys_t *sys) {
    return sys->fsync != NULL && sys->renameat != NULL && sys->unlinkat != NULL && sys->statvfs != NULL &&
           sys->dir_begin != NULL && sys->dir_next != NULL && sys->dir_end != NULL && sys->close != NULL &&
           sys->pread != NULL;
}
static bool sys_complete(const posix_fs_sys_t *sys) {
    return sys_file_calls_complete(sys) && sys_directory_calls_complete(sys);
}

static int64_t open_dir_retry(const posix_fs_t *f, const char *dir) {
    int64_t r;
    do { r = f->sys->open_dir(f->sys_ctx, dir); } while (r == -EINTR);
    return r;
}

ports_kfs_err_t posix_fs_open(posix_fs_t *fs, const posix_fs_sys_t *sys, void *ctx, const char *dir, uint16_t mode) {
    int64_t r;
    if (fs == NULL) {
        return PORTS_KFS_E_ARG;
    }
    fs->sys = sys;
    fs->sys_ctx = ctx;
    fs->is_open = false;
    if (sys == NULL || !sys_complete(sys) || dir == NULL || dir[0] == '\0') {
        return PORTS_KFS_E_ARG;
    }
    r = open_dir_retry(fs, dir);
    if (r == -ENOENT) {
        do { r = sys->mkdir(ctx, dir, (unsigned)mode & 0777u); } while (r == -EINTR);
        r = r < 0 ? r : open_dir_retry(fs, dir);
    }
    if (r < 0) {
        return posix_fs_map(r);
    }
    fs->dir_fd = (int)r;
    fs->is_open = true;
    return PORTS_KFS_OK;
}

ports_kfs_t posix_fs_port(posix_fs_t *fs) {
    return (ports_kfs_t){&k_ops, fs};
}

void posix_fs_close(posix_fs_t *fs) {
    if (fs != NULL && fs->is_open) {
        posix_fs_c_close(fs, fs->dir_fd);
        fs->is_open = false;
    }
}
