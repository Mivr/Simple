#define _GNU_SOURCE
#include "lib/io/posix_fs/tests/kit.h"
#include "lib/io/posix_fs/tests/kit_int.h"

#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* ---- fake seam ---------------------------------------------------------------------------------------- */

void kf_init(kf_t *f) {
    memset(f, 0, sizeof *f);
    f->dir_fd = KF_DIR_FD;
    f->fd_base = KF_FD_BASE;
    f->avail = 1000u;
    f->frsize = 4096u;
}

void kf_fail(kf_t *f, unsigned k, unsigned times, int err) {
    f->fail_at = k;
    f->fail_times = times;
    f->fail_err = err;
}

void kf_fail2(kf_t *f, unsigned k, int err) {
    f->fail2_at = k;
    f->fail2_err = err;
}

void kf_override(kf_t *f, unsigned k, int64_t val) {
    f->ov_at = k;
    f->ov_val = val;
}

void kf_set_hook(kf_t *f, unsigned k, kf_hook_fn fn) {
    f->hook_at = k;
    f->hook = fn;
}

/* Counts and logs the call; true (and *res set) when the script says this call must not run. */
static bool begin(kf_t *f, char letter, int64_t *res) {
    f->ncalls++;
    if (f->nlog < KF_LOG) {
        f->log[f->nlog++] = letter;
        f->log[f->nlog] = '\0';
    }
    if (f->hook != NULL && f->ncalls == f->hook_at) {
        f->hook(f);
    }
    if (f->ov_at != 0u && f->ncalls == f->ov_at) {
        *res = f->ov_val;
        return true;
    }
    if (f->fail_at != 0u && f->ncalls >= f->fail_at && f->ncalls < f->fail_at + f->fail_times) {
        *res = -(int64_t)f->fail_err;
        return true;
    }
    if (f->fail2_at != 0u && f->ncalls == f->fail2_at) {
        *res = -(int64_t)f->fail2_err;
        return true;
    }
    return false;
}

int kf_find_dent(const kf_t *f, const char *name) {
    for (size_t i = 0; i < KF_DENTS; i++) {
        if (f->dents[i].used && strcmp(f->dents[i].name, name) == 0) {
            return (int)i;
        }
    }
    return -1;
}

int kf_new_ino(kf_t *f, unsigned mode) {
    for (size_t i = 0; i < KF_INOS; i++) {
        if (!f->inos[i].used) {
            memset(&f->inos[i], 0, sizeof f->inos[i]);
            f->inos[i].used = true;
            f->inos[i].mode = mode;
            f->inos[i].synced = true;
            return (int)i;
        }
    }
    return -1;
}

void kf_ino_release(kf_t *f, int ino) {
    if (f->inos[ino].nlink == 0 && f->inos[ino].refs == 0) {
        f->inos[ino].used = false;
    }
}

int kf_new_dent(kf_t *f, const char *name, int ino) {
    for (size_t i = 0; i < KF_DENTS; i++) {
        if (!f->dents[i].used) {
            f->dents[i].used = true;
            snprintf(f->dents[i].name, sizeof f->dents[i].name, "%s", name);
            f->dents[i].ino = ino;
            f->inos[ino].nlink++;
            return (int)i;
        }
    }
    return -1;
}

void kf_drop_dent(kf_t *f, int d) {
    int ino = f->dents[d].ino;
    f->dents[d].used = false;
    f->inos[ino].nlink--;
    kf_ino_release(f, ino);
}

static kf_fd_t *fd_get(kf_t *f, int fd) {
    int i = fd - f->fd_base;
    if (i < 0 || (size_t)i >= KF_FDS || !f->fds[i].used) {
        f->bad_calls++;
        return NULL;
    }
    return &f->fds[i];
}

static int64_t k_open_dir(void *c, const char *path) {
    kf_t *f = c;
    int64_t r;
    if (begin(f, 'D', &r)) {
        return r;
    }
    bool ok = strcmp(path, "/fake") == 0 || (strcmp(path, "/new") == 0 && f->new_made);
    if (strcmp(path, "/file") == 0) {
        return -ENOTDIR;
    }
    if (!ok) {
        return -ENOENT;
    }
    f->dir_open = true;
    return f->dir_fd;
}

static int64_t k_mkdir(void *c, const char *path, unsigned mode) {
    kf_t *f = c;
    int64_t r;
    if (begin(f, 'K', &r)) {
        return r;
    }
    snprintf(f->last_mkdir_path, sizeof f->last_mkdir_path, "%s", path);
    f->last_mkdir_mode = mode;
    if (strcmp(path, "/new") != 0) {
        return -ENOENT;
    }
    if (f->new_made) {
        return -EEXIST;
    }
    f->new_made = true;
    return 0;
}

static int64_t open_new(kf_t *f, const char *name, posix_fs_open_kind_t kind, int *ino, uint64_t *pos) {
    int d = kf_find_dent(f, name);
    *pos = 0;
    if (d >= 0 && kind == POSIX_FS_OPEN_APPEND_NEW) {
        return -EEXIST;
    }
    if (d < 0 && (kind == POSIX_FS_OPEN_READ || kind == POSIX_FS_OPEN_APPEND)) {
        return -ENOENT;
    }
    if (d >= 0) {
        *ino = f->dents[d].ino;
        if (kind == POSIX_FS_OPEN_TEMP) {
            f->inos[*ino].len = 0;
            f->inos[*ino].synced = false;
        }
        return 0;
    }
    *ino = kf_new_ino(f, 0600u);
    if (*ino < 0 || kf_new_dent(f, name, *ino) < 0) {
        return -ENOSPC;
    }
    f->dir_dirty = true;
    return 0;
}

static int64_t k_openat(void *c, int dir_fd, const char *name, posix_fs_open_kind_t kind) {
    static const char letters[] = {'r', 'O', 'A', 'a'};
    kf_t *f = c;
    int64_t r;
    kf_note(f, name, NULL);
    if (begin(f, letters[kind], &r)) {
        return r;
    }
    int ino = 0;
    uint64_t pos = 0;
    if (dir_fd != f->dir_fd || !f->dir_open) {
        f->bad_calls++;
        return -EBADF;
    }
    for (size_t i = 0; i < KF_FDS; i++) {
        if (!f->fds[i].used) {
            r = open_new(f, name, kind, &ino, &pos);
            if (r != 0) {
                return r;
            }
            f->fds[i] = (kf_fd_t){true, ino, kind, pos};
            f->inos[ino].refs++;
            return f->fd_base + (int)i;
        }
    }
    return -EMFILE;
}

static uint64_t clip(const kf_t *f, size_t len) {
    return (f->chunk != 0u && len > f->chunk) ? f->chunk : len;
}
bool kf_begin(kf_t *f, char letter, int64_t *res) { return begin(f, letter, res); }
uint64_t kf_clip(const kf_t *f, size_t len) { return clip(f, len); }
kf_fd_t *kf_fd_get(kf_t *f, int fd) { return fd_get(f, fd); }

static int64_t k_read(void *c, int fd, void *buf, size_t len) {
    kf_t *f = c;
    int64_t r;
    bool inj = begin(f, 'R', &r);
    if (f->nread < 8u) {
        f->rlens[f->nread] = (unsigned)len;
    }
    f->nread++;
    if (inj) {
        return r;
    }
    kf_fd_t *d = fd_get(f, fd);
    if (d == NULL || d->kind != POSIX_FS_OPEN_READ || len == 0u) {
        f->bad_calls++;
        return -EBADF;
    }
    const kf_ino_t *i = &f->inos[d->ino];
    uint64_t n = (d->pos >= i->len) ? 0u : i->len - d->pos;
    n = (n > clip(f, len)) ? clip(f, len) : n;
    memcpy(buf, i->data + d->pos, (size_t)n);
    d->pos += n;
    return (int64_t)n;
}

static int64_t k_write(void *c, int fd, const void *buf, size_t len) {
    kf_t *f = c;
    int64_t r;
    bool inj = begin(f, 'W', &r);
    if (f->nwrite < 8u) {
        f->wlens[f->nwrite] = (unsigned)len;
    }
    f->nwrite++;
    if (inj) {
        return r;
    }
    kf_fd_t *d = fd_get(f, fd);
    if (d == NULL || d->kind == POSIX_FS_OPEN_READ || len == 0u) {
        f->bad_calls++;
        return -EBADF;
    }
    kf_ino_t *i = &f->inos[d->ino];
    uint64_t at = (d->kind == POSIX_FS_OPEN_TEMP) ? d->pos : i->len;
    uint64_t n = clip(f, len);
    if (at > i->len) {
        f->bad_calls++;
        return -EINVAL;
    }
    if (at + n > KF_CAP) {
        n = (at >= KF_CAP) ? 0u : KF_CAP - at;
    }
    if (n == 0u) {
        return -ENOSPC;
    }
    memcpy(i->data + at, buf, (size_t)n);
    i->len = (at + n > i->len) ? at + n : i->len;
    d->pos = at + n;
    i->synced = false;
    return (int64_t)n;
}

static int64_t k_fsize(void *c, int fd) {
    kf_t *f = c;
    int64_t r;
    if (begin(f, 'Z', &r)) {
        return r;
    }
    kf_fd_t *d = fd_get(f, fd);
    if (d != NULL && f->big_size != 0u) {
        return (int64_t)f->big_size;
    }
    return d == NULL ? -EBADF : (int64_t)f->inos[d->ino].len;
}

static int64_t k_stat_size(void *c, int dir_fd, const char *name) {
    kf_t *f = c;
    int64_t r;
    kf_note(f, name, NULL);
    if (begin(f, 'Q', &r)) {
        return r;
    }
    int d = kf_find_dent(f, name);
    if (dir_fd != f->dir_fd) {
        f->bad_calls++;
        return -EBADF;
    }
    return d < 0 ? -ENOENT : (int64_t)f->inos[f->dents[d].ino].len;
}

static int64_t k_ftruncate(void *c, int fd, uint64_t len) {
    kf_t *f = c;
    int64_t r;
    if (begin(f, 'T', &r)) {
        return r;
    }
    kf_fd_t *d = fd_get(f, fd);
    if (d == NULL || len > f->inos[d->ino].len) {
        f->bad_calls++;
        return -EINVAL;
    }
    f->inos[d->ino].len = len;
    f->inos[d->ino].synced = false;
    return 0;
}

static int64_t k_fchmod(void *c, int fd, unsigned mode) {
    kf_t *f = c;
    int64_t r;
    if (begin(f, 'M', &r)) {
        return r;
    }
    kf_fd_t *d = fd_get(f, fd);
    if (d == NULL) {
        return -EBADF;
    }
    f->inos[d->ino].mode = mode;
    f->inos[d->ino].synced = false;
    return 0;
}

static int64_t k_fsync(void *c, int fd) {
    kf_t *f = c;
    int64_t r;
    if (begin(f, fd == f->dir_fd ? 's' : 'S', &r)) {
        return r;
    }
    if (fd == f->dir_fd && f->dir_open) {
        f->dir_dirty = false;
        return 0;
    }
    kf_fd_t *d = fd_get(f, fd);
    if (d == NULL) {
        return -EBADF;
    }
    f->inos[d->ino].synced = true;
    return 0;
}

static int64_t k_renameat(void *c, int dir_fd, const char *from, const char *to) {
    kf_t *f = c;
    int64_t r;
    kf_note(f, from, to);
    if (begin(f, 'N', &r)) {
        return r;
    }
    int a = kf_find_dent(f, from);
    if (dir_fd != f->dir_fd || a < 0) {
        f->bad_calls += (dir_fd != f->dir_fd) ? 1u : 0u;
        return a < 0 ? -ENOENT : -EBADF;
    }
    int b = kf_find_dent(f, to);
    if (a == b) {
        return 0;
    }
    f->unsynced_renames += f->inos[f->dents[a].ino].synced ? 0u : 1u;
    if (b >= 0) {
        kf_drop_dent(f, b);
    }
    snprintf(f->dents[a].name, sizeof f->dents[a].name, "%s", to);
    f->dir_dirty = true;
    return 0;
}

static int64_t k_unlinkat(void *c, int dir_fd, const char *name) {
    kf_t *f = c;
    int64_t r;
    kf_note(f, name, NULL);
    if (begin(f, 'L', &r)) {
        return r;
    }
    int d = kf_find_dent(f, name);
    if (dir_fd != f->dir_fd) {
        f->bad_calls++;
        return -EBADF;
    }
    if (d < 0) {
        return -ENOENT;
    }
    kf_drop_dent(f, d);
    f->dir_dirty = true;
    return 0;
}

static int64_t k_statvfs(void *c, int dir_fd, uint64_t *avail, uint64_t *frsize) {
    kf_t *f = c;
    int64_t r;
    if (begin(f, 'V', &r)) {
        return r;
    }
    if (dir_fd != f->dir_fd) {
        f->bad_calls++;
        return -EBADF;
    }
    *avail = f->avail;
    *frsize = f->frsize;
    return 0;
}

static int64_t k_dir_begin(void *c, int dir_fd, void **it) {
    kf_t *f = c;
    int64_t r;
    if (begin(f, 'B', &r)) {
        return r;
    }
    if (dir_fd != f->dir_fd) {
        f->bad_calls++;
        return -EBADF;
    }
    f->iters++;
    f->iter_pos = 0;
    *it = f;
    return 0;
}

/* Position 0 is ".", 1 is "..", then the directory slots in slot order. */
static int64_t k_dir_next(void *c, void *it, char *name) {
    kf_t *f = c;
    int64_t r;
    if (begin(f, 'X', &r)) {
        return r;
    }
    if (it != f || f->iters == 0u) {
        f->bad_calls++;
        return -EBADF;
    }
    if (f->iter_pos < 2u) {
        snprintf(name, POSIX_FS_NAME_BUF, "%s", f->iter_pos == 0u ? "." : "..");
        f->iter_pos++;
        return 1;
    }
    while (f->iter_pos - 2u < KF_DENTS) {
        const kf_dent_t *d = &f->dents[f->iter_pos - 2u];
        f->iter_pos++;
        if (d->used) {
            snprintf(name, POSIX_FS_NAME_BUF, "%s", d->name);
            return 1;
        }
    }
    return 0;
}

static void k_dir_end(void *c, void *it) {
    kf_t *f = c;
    int64_t r;
    (void)begin(f, 'E', &r);
    if (it != f || f->iters == 0u) {
        f->bad_calls++;
        return;
    }
    f->iters--;
}

static int64_t k_close(void *c, int fd) {
    kf_t *f = c;
    int64_t r = 0;
    bool inj = begin(f, 'C', &r);
    if (fd == f->dir_fd && f->dir_open) {
        f->dir_open = false;
    } else {
        kf_fd_t *d = fd_get(f, fd);
        if (d == NULL) {
            return -EBADF;
        }
        d->used = false;
        f->inos[d->ino].refs--;
        kf_ino_release(f, d->ino);
    }
    return inj ? r : 0;
}

static const posix_fs_sys_t k_sys = {k_open_dir,   k_mkdir,  k_openat, k_read,    k_write,     k_fsize,
                                     k_stat_size,  k_ftruncate, k_fchmod, k_fsync, k_renameat,  k_unlinkat,
                                     k_statvfs,    k_dir_begin, k_dir_next, k_dir_end, k_close,
                                     kf_pread};

const posix_fs_sys_t *kf_sys(void) { return &k_sys; }
