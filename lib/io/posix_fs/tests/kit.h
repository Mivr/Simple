/* posix_fs/tests/kit.h: test-only scaffolding (not part of the product).
 *  - kf_t: an in-memory fake of posix_fs_sys_t that models ONE directory, inodes (so a descriptor keeps the version
 *    it opened), descriptors, durability flags, and logs every seam call as one letter. It can be scripted to fail
 *    the k-th seam call (counted over ALL seam calls, 1-based) with -errno, to override a call's result, and to run
 *    a hook just before a call.
 *  - kit_rig_t: a fake plus an open posix_fs_t and its kfs port.
 *  - real-directory helpers for the libc test.
 * Talks to the product only through posix_fs.h and ports.h.
 *
 * Log letters: D open_dir, K mkdir, r openat READ, O openat TEMP, A openat APPEND_NEW, a openat APPEND, R read,
 * W write, Z fsize, Q stat_size, T ftruncate, M fchmod, S fsync(file), s fsync(directory), N renameat, L unlinkat,
 * V statvfs, B dir_begin, X dir_next, E dir_end, C close, P pread.
 * kf_trace adds the name arguments of the first KF_TRACE calls: r/O/A/a/Q/L name "(n)", N "(from>to)". */
#ifndef POSIX_FS_TESTS_KIT_H
#define POSIX_FS_TESTS_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/io/posix_fs/posix_fs.h"

#define NM(s) ((core_str_t){(s), sizeof(s) - 1u})

#define KF_DIR_FD 7
#define KF_FD_BASE 40
#define KF_INOS 24u
#define KF_DENTS 24u
#define KF_FDS 8u
#define KF_CAP 2048u
#define KF_LOG 255u
#define KF_TRACE 16u /* calls whose name arguments are recorded */
#define KF_ARG 72u   /* room for a name argument: a temp name is at most 69 bytes */

typedef struct kf_ino_t {
    bool used;
    int nlink;
    int refs;
    unsigned char data[KF_CAP];
    uint64_t len;
    unsigned mode;
    bool synced; /* data and mode fsynced since the last change */
} kf_ino_t;

typedef struct kf_dent_t {
    bool used;
    char name[96];
    int ino;
} kf_dent_t;

typedef struct kf_fd_t {
    bool used;
    int ino;
    posix_fs_open_kind_t kind;
    uint64_t pos;
} kf_fd_t;

struct kf;
typedef void (*kf_hook_fn)(struct kf *f);

typedef struct kf {
    kf_ino_t inos[KF_INOS];
    kf_dent_t dents[KF_DENTS];
    kf_fd_t fds[KF_FDS];
    int dir_fd;         /* the descriptor open_dir returns (default KF_DIR_FD; 0 is allowed) */
    int fd_base;        /* the first file descriptor handed out (default KF_FD_BASE; 0 is allowed) */
    bool dir_open;
    bool dir_dirty;     /* a name was created/removed/renamed since the last directory fsync */
    bool new_made;      /* mkdir("/new") happened */
    unsigned iters;     /* open iterators */
    unsigned iter_pos;
    unsigned ncalls;
    unsigned bad_calls; /* a call that no correct caller makes (bad fd, wrong kind, hole, ...) */
    unsigned unsynced_renames; /* renames of an inode whose data or mode was not fsynced */
    unsigned fail_at, fail_times;
    int fail_err;
    unsigned fail2_at;
    int fail2_err;
    unsigned ov_at;
    int64_t ov_val;
    unsigned hook_at;
    kf_hook_fn hook;
    unsigned chunk;     /* read/write handle at most this many bytes per call (0 = no limit) */
    unsigned rlens[8], nread; /* the len of each read call (first 8) */
    unsigned wlens[8], nwrite; /* the len of each write call (first 8) */
    uint64_t avail, frsize;
    uint64_t big_size;  /* != 0: fsize reports this and pread serves byte (offset & 0xff) up to it (a huge file) */
    unsigned npread;    /* pread calls; the first 8 are recorded below */
    uint64_t poffs[8];  /* the offset of each pread call */
    unsigned plens[8];  /* the len of each pread call */
    uint64_t pbytes;    /* total bytes pread returned */
    unsigned last_mkdir_mode;
    char last_mkdir_path[64];
    char names[KF_TRACE][2][KF_ARG]; /* the name arguments of call i (1st; renameat: from, to) */
    char log[KF_LOG + 1u];
    size_t nlog;
} kf_t;

void kf_init(kf_t *f);
const posix_fs_sys_t *kf_sys(void);
/* Calls k .. k+times-1 (over all seam calls) fail with -err and have no effect (a failed close still releases). */
void kf_fail(kf_t *f, unsigned k, unsigned times, int err);
void kf_fail2(kf_t *f, unsigned k, int err); /* one more single failing call */
void kf_override(kf_t *f, unsigned k, int64_t val); /* call k returns val and has no effect */
void kf_set_hook(kf_t *f, unsigned k, kf_hook_fn fn); /* fn runs just before call k */
bool kf_put(kf_t *f, const char *name, const void *data, size_t len); /* a durable file, mode 0644 */
/* Another writer replaces `name` by a new inode with `data` (open descriptors keep the old one). */
bool kf_swap(kf_t *f, const char *name, const void *data, size_t len);
bool kf_has(const kf_t *f, const char *name);
/* The content of `name`; NULL if absent. */
const unsigned char *kf_content(const kf_t *f, const char *name, size_t *len);
bool kf_is(const kf_t *f, const char *name, const void *data, size_t len); /* exists with exactly these bytes */
unsigned kf_mode(const kf_t *f, const char *name);
size_t kf_dent_count(const kf_t *f); /* every name, temp files included */
size_t kf_open_fds(const kf_t *f);   /* open file descriptors (not the directory's) */
const char *kf_log(const kf_t *f);
/* The log with the name arguments of the recorded calls, e.g. "O(.k.tmp)WMSCN(.k.tmp>k)s". */
void kf_trace(const kf_t *f, char *out, size_t cap);
void kf_log_reset(kf_t *f);          /* clears the log and the call counter (not the scripted faults) */

/* ---- rig ---- */
typedef struct kit_rig_t {
    kf_t kf;
    posix_fs_t fs;
    ports_kfs_t port;
} kit_rig_t;

/* Fresh fake, posix_fs_open(fs, fake, "/fake", 0700) CHECKed OK; log and counters reset afterwards. */
void kit_rig_open(ctest_t *t, kit_rig_t *r);

/* ---- real directory helpers ---- */
#define KIT_PATH_MAX 512u
void kit_tmpdir_make(ctest_t *t, char path[KIT_PATH_MAX]);                    /* mkdtemp under $TMPDIR */
size_t kit_tmpdir_remove(ctest_t *t, const char *path);                        /* entries removed, then rmdir */
size_t kit_dir_count(const char *path);                                        /* entries but . and .. */
bool kit_dir_read(const char *dir, const char *name, unsigned char *out, size_t cap, size_t *len);
bool kit_dir_put(const char *dir, const char *name, const void *data, size_t len);
size_t kit_fd_count(void);                                                     /* open fds of this process */

#endif
