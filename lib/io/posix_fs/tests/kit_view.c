#include "lib/io/posix_fs/tests/kit.h"
#include "lib/io/posix_fs/tests/kit_int.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>

/* ---- fake inspection ---------------------------------------------------------------------------------- */

bool kf_put(kf_t *f, const char *name, const void *data, size_t len) {
    int ino = kf_new_ino(f, 0644u);
    if (ino < 0 || len > KF_CAP || kf_new_dent(f, name, ino) < 0) {
        return false;
    }
    if (len > 0u) {
        memcpy(f->inos[ino].data, data, len);
    }
    f->inos[ino].len = len;
    return true;
}

bool kf_swap(kf_t *f, const char *name, const void *data, size_t len) {
    int d = kf_find_dent(f, name);
    int ino = kf_new_ino(f, 0644u);
    if (d < 0 || ino < 0 || len > KF_CAP) {
        return false;
    }
    memcpy(f->inos[ino].data, data, len);
    f->inos[ino].len = len;
    f->inos[f->dents[d].ino].nlink--;
    kf_ino_release(f, f->dents[d].ino);
    f->dents[d].ino = ino;
    f->inos[ino].nlink++;
    return true;
}

bool kf_has(const kf_t *f, const char *name) { return kf_find_dent(f, name) >= 0; }

const unsigned char *kf_content(const kf_t *f, const char *name, size_t *len) {
    int d = kf_find_dent(f, name);
    if (d < 0) {
        return NULL;
    }
    *len = (size_t)f->inos[f->dents[d].ino].len;
    return f->inos[f->dents[d].ino].data;
}

bool kf_is(const kf_t *f, const char *name, const void *data, size_t len) {
    size_t n = 0;
    const unsigned char *p = kf_content(f, name, &n);
    return p != NULL && n == len && (len == 0u || memcmp(p, data, len) == 0);
}

unsigned kf_mode(const kf_t *f, const char *name) {
    int d = kf_find_dent(f, name);
    return d < 0 ? 0xffffu : f->inos[f->dents[d].ino].mode;
}

size_t kf_dent_count(const kf_t *f) {
    size_t n = 0;
    for (size_t i = 0; i < KF_DENTS; i++) {
        n += f->dents[i].used ? 1u : 0u;
    }
    return n;
}

size_t kf_open_fds(const kf_t *f) {
    size_t n = 0;
    for (size_t i = 0; i < KF_FDS; i++) {
        n += f->fds[i].used ? 1u : 0u;
    }
    return n;
}

const char *kf_log(const kf_t *f) { return f->log; }

void kf_log_reset(kf_t *f) {
    f->nlog = 0;
    f->log[0] = '\0';
    f->ncalls = 0;
}

void kit_rig_open(ctest_t *t, kit_rig_t *r) {
    kf_init(&r->kf);
    CHECK_EQ_I64(t, posix_fs_open(&r->fs, kf_sys(), &r->kf, "/fake", 0700u), PORTS_KFS_OK);
    r->port = posix_fs_port(&r->fs);
    kf_log_reset(&r->kf);
}

/* ---- the pread entry of the fake seam ---- */

int64_t kf_pread(void *c, int fd, void *buf, size_t len, uint64_t off) {
    kf_t *f = c;
    int64_t r;
    bool inj = kf_begin(f, 'P', &r);
    if (f->npread < 8u) {
        f->poffs[f->npread] = off;
        f->plens[f->npread] = (unsigned)len;
    }
    f->npread++;
    if (inj) {
        return r;
    }
    kf_fd_t *d = kf_fd_get(f, fd);
    if (d == NULL || d->kind != POSIX_FS_OPEN_READ || len == 0u) {
        f->bad_calls++;
        return -EBADF;
    }
    const kf_ino_t *i = &f->inos[d->ino];
    uint64_t end = f->big_size != 0u ? f->big_size : i->len;
    uint64_t n = (off >= end) ? 0u : end - off;
    n = (n > kf_clip(f, len)) ? kf_clip(f, len) : n;
    for (uint64_t k = 0; k < n; k++) {
        ((unsigned char *)buf)[k] = f->big_size != 0u ? (unsigned char)(off + k) : i->data[off + k];
    }
    f->pbytes += n;
    return (int64_t)n;
}


void kf_trace(const kf_t *f, char *out, size_t cap) {
    size_t n = 0;
    out[0] = '\0';
    for (size_t i = 0; i < f->nlog && n + 1u < cap; i++) {
        char c = f->log[i];
        const char *a = i < KF_TRACE ? f->names[i][0] : "";
        const char *b = i < KF_TRACE ? f->names[i][1] : "";
        bool named = strchr("rOAaQL", c) != NULL;
        int w = c == 'N' ? snprintf(out + n, cap - n, "N(%s>%s)", a, b)
                         : (named ? snprintf(out + n, cap - n, "%c(%s)", c, a) : snprintf(out + n, cap - n, "%c", c));
        n = (w < 0 || (size_t)w >= cap - n) ? cap - 1u : n + (size_t)w;
    }
}

/* Records the name arguments of the call that begin() is about to count (before a scripted failure can return). */
void kf_note(kf_t *f, const char *a, const char *b) {
    if (f->ncalls < KF_TRACE) {
        snprintf(f->names[f->ncalls][0], KF_ARG, "%s", a);
        snprintf(f->names[f->ncalls][1], KF_ARG, "%s", b == NULL ? "" : b);
    }
}
