/* lib/io/posix_fs/posix_fs.h: the production ports_kfs_t (keyed files in ONE directory, lib/base/ports/ports.h) over a
 * directory file descriptor and a syscall seam. Linux/POSIX. Level L2. Deps: ports, core.
 *
 * Every promise of the kfs contract in ports.h holds. This header adds what ports.h leaves to the adapter: the exact
 * syscall sequence, the order of checks and the errno mapping. Memory: inline state in posix_fs_t, no allocation,
 * no retained pointers; the stack use is O(1) (a few hundred bytes). Cost: O(1) seam calls per operation except
 * read_all (one read per short read) and list (see below).
 *
 * ---- The seam ------------------------------------------------------------------------------------------------
 * Every OS call goes through the const table posix_fs_sys_t; `posix_fs_sys_libc` is the real one. EVERY seam
 * function returns a value >= 0 (the result: a descriptor, a byte count, a size, or 0) or -errno (never the global
 * errno). A result of 0 from open_dir or openat is a valid descriptor (descriptor 0), not a failure. The adapter passes `sys_ctx` unchanged as the first
 * argument. All names handed to the seam are
 * NUL-terminated copies (the kfs name is not NUL-terminated); `dir_fd` is the descriptor held by the object. The real
 * meaning of each entry (descriptors are opened with O_CLOEXEC):
 *   open_dir(path)              open(path, O_RDONLY|O_DIRECTORY)                               -> fd
 *   mkdir(path, mode)           mkdir(path, mode)                                              -> 0
 *   openat(dir_fd, name, kind)  openat(dir_fd, name, flags of `kind` below)                    -> fd
 *       POSIX_FS_OPEN_READ         O_RDONLY
 *       POSIX_FS_OPEN_TEMP         O_WRONLY|O_CREAT|O_TRUNC, mode 0600 (an existing file of that name is truncated)
 *       POSIX_FS_OPEN_APPEND_NEW   O_WRONLY|O_APPEND|O_CREAT|O_EXCL, mode 0600 (-EEXIST when the name exists)
 *       POSIX_FS_OPEN_APPEND       O_WRONLY|O_APPEND (the name must exist)
 *   read(fd, buf, len)          read(fd, buf, len), len >= 1                                   -> bytes read, 0 = EOF
 *   write(fd, buf, len)         write(fd, buf, len), len >= 1                                  -> bytes written
 *   fsize(fd)                   fstat(fd).st_size                                              -> size
 *   stat_size(dir_fd, name)     fstatat(dir_fd, name, AT_SYMLINK_NOFOLLOW).st_size             -> size
 *   ftruncate(fd, len)          ftruncate(fd, len)                                             -> 0
 *   fchmod(fd, mode)            fchmod(fd, mode)                                               -> 0
 *   fsync(fd)                   fsync(fd), for files and for the directory descriptor alike    -> 0
 *   renameat(dir_fd, from, to)  renameat(dir_fd, from, dir_fd, to)                             -> 0
 *   unlinkat(dir_fd, name)      unlinkat(dir_fd, name, 0)                                      -> 0
 *   statvfs(dir_fd, &avail, &frsize)  fstatvfs: *avail = f_bavail, *frsize = f_frsize          -> 0
 *   dir_begin(dir_fd, &it)      starts a scan of the directory from its first entry; *it = opaque iterator -> 0
 *   dir_next(it, name)          stores the next entry's name (NUL-terminated, < POSIX_FS_NAME_BUF bytes, may be "."
 *                               or "..", any order) into name[POSIX_FS_NAME_BUF]                -> 1 entry, 0 end
 *   dir_end(it)                 releases the iterator (cannot fail; called once after every successful dir_begin)
 *   close(fd)                   close(fd). The descriptor is released even when close fails.    -> 0
 *   pread(fd, buf, len, off)    pread(fd, buf, len, off), len >= 1; ignores the fd's offset  -> bytes read, 0 = EOF
 * Closing the directory descriptor held by the object is also a seam close.
 *
 * ---- Rules that hold for every operation ---------------------------------------------------------------------
 * EINTR. Any seam call (including dir_begin, dir_next and statvfs) that returns -EINTR is repeated with the same
 * arguments, without limit; the repetition is a new seam call. EXCEPT close: close is never repeated and its
 * result is IGNORED everywhere (a close of a file descriptor never changes an operation's result).
 * Errno mapping (the error of a seam call -> the kfs status): -ENOSPC, -EDQUOT, -EFBIG -> PORTS_KFS_E_NO_SPACE;
 * -ENOENT -> PORTS_KFS_E_NOT_FOUND only for the openat of read_all and the unlinkat of remove; anything else,
 * including -ENOENT everywhere else and a short or inconsistent result as stated below, -> PORTS_KFS_E_IO.
 * Fail fast. The first seam call that fails (after EINTR repetition) ends the operation: no further call is made
 * except the cleanup that is listed for that operation. The cleanup's own results are ignored: they never change the
 * status returned, except the rollback ftruncate of append_sync.
 * Order of checks (every kfs function, before any seam call; the first that applies decides):
 *   1. NULL ctx                                              -> PORTS_KFS_E_ARG
 *   2. any other NULL pointer argument that the function needs (a buffer or data pointer is needed only when its
 *      length is > 0; `out`, `n`, `more`, `after.ptr` with after.len > 0 always), cap == 0 for list, or a size beyond
 *      POSIX_FS_MAX_SIZE (read_all `cap` excepted; replace and append_sync `n`)   -> PORTS_KFS_E_ARG
 *   3. an invalid name (ports.h: 1..PORTS_KFS_NAME_MAX bytes, no '/', NUL or control byte, not "." or "..", not
 *      starting with '.'; ptr NULL with len > 0 is invalid)   -> PORTS_KFS_E_NAME
 *   4. the object is not open (closed by posix_fs_close, or an open that failed)   -> PORTS_KFS_E_IO
 * Out-parameters are left untouched whenever a check 1..4 fails.
 * Write loops. A "write all" calls write(fd, p + done, n - done) repeatedly until done == n (a short write continues
 * with the rest; a call is never chunked on purpose). A write that returns 0 (for len >= 1) or more than len is
 * PORTS_KFS_E_IO. n == 0 makes no write call at all. A read that returns more than the len it was given (read_all
 * asks for exactly the bytes still owed) is PORTS_KFS_E_IO as well.
 *
 * ---- The operations (exact seam sequences; letters are for the sequences in this text only) -------------------
 * read_all(name, buf, cap, &n):
 *   openat(name, READ) [-ENOENT -> NOT_FOUND, outputs untouched]; fsize(fd); if size > cap: close, *n = size,
 *   TOO_BIG (buf untouched, no read call). Else read(fd, buf + got, size - got) repeatedly until got == size (a read
 *   of 0 before that is E_IO; none at all when size == 0); close; *n = size. On a seam error the fd is closed
 *   and the status returned (outputs partial). A read_all holds the fd of the version it opened, so it never sees a
 *   mix of two replace() versions. `cap == 0` with buf == NULL is valid (size probe: OK only for an empty file).
 * replace(name, p, n, mode):
 *   T = the per-key temp name "." + name + ".tmp" (NUL-terminated, at most POSIX_FS_TEMP_NAME_MAX = PORTS_KFS_NAME_MAX + 5
 *   bytes; the key "k" has the temp ".k.tmp"). The old single fixed name ".posix_fs.tmp" is gone: no operation uses it.
 *   openat(T, TEMP); write all of p[0..n) (skipped for n == 0); fchmod(fd, mode & 0777);
 *   fsync(fd); close(fd); renameat(T, name); fsync(dir_fd).
 *   The data and the mode are fsynced BEFORE the rename; the directory is fsynced AFTER it.
 *   Failure at the openat: nothing else is called. Failure at write, fchmod or fsync: close(fd), then
 *   unlinkat(T) (best effort). Failure at the renameat: unlinkat(T). Failure at the
 *   final directory fsync: no cleanup; the rename has already happened, so the NEW content is in place and the
 *   status is the mapped error (the one case where "old content unchanged" cannot hold). In every other failure
 *   the old content (or absence) is unchanged and the temp file is gone. The temp name is per key: it starts with
 *   '.', so it is never a valid key and never listed, and two different keys never share a temp file.
 *   Leftovers. A crash leftover ".<name>.tmp" is truncated by the next replace of the same name; posix_fs_open does
 *   not touch it and list never shows it. A leftover of the OLD fixed name (".posix_fs.tmp") is left alone by every
 *   operation (the next replace of any key does not touch it) and is never listed.
 *   Two objects, one directory: two posix_fs objects opened on the same directory may run replace at the
 *   same time from two threads on DIFFERENT names; each result is that name's full new content (each name has its own
 *   temp file, so they never truncate or rename each other's). The SAME name from two objects at once is not
 *   supported (every file has one writer). One object is still used by one thread at a time.
append_sync(name, p, n):
 *   openat(name, APPEND_NEW); if that returns -EEXIST: openat(name, APPEND) (file not created by this call; any
 *   other failure ends the operation). Then, only when n > 0: fsize(fd) = `prev`, write all of p[0..n).
 *   Then fsync(fd); then, only when this call created the file: fsync(dir_fd). Then close(fd). Status OK.
 *   n == 0: no fsize, no write; the file is still created and fsynced (an OK no-op for an existing one).
 *   Failure after fsize (at the write, the file fsync or the directory fsync): if at least one byte was accepted by
 *   write in this call, ftruncate(fd, prev) is called (best effort); if that fails the status is PORTS_KFS_E_IO
 *   whatever the first error was, otherwise the status is the mapped first error. Then close(fd). With no byte
 *   accepted (the first write failed, or fsize failed) there is no ftruncate. A file created by this call is not
 *   removed on failure (it stays, possibly empty). Failure at an open or at fsize: nothing else but what is stated.
 * list(after, out, cap, &n, &more):
 *   dir_begin(dir_fd); dir_next(it) until it returns 0; dir_end(it); then, for each stored entry in ascending
 *   order, stat_size(dir_fd, name) for its size. A failure of dir_begin or dir_next calls dir_end (if the iterator
 *   exists) and returns the mapped error. Every directory entry whose name is not a valid kfs name (including "."
 *   and "..", every name starting with '.', so every temp file, and names longer than PORTS_KFS_NAME_MAX) is
 *   skipped. Entries are not filtered by type. `after` is not validated; it is compared bytewise (as unsigned bytes;
 *   a proper prefix sorts first) and only names strictly greater are candidates. The `cap` smallest candidates are
 *   stored sorted ascending; *more = true iff there were more than `cap` candidates. Cost: O(entries * cap) time and
 *   O(1) memory beyond `out` (one scan, insertion into the caller's array). The scan makes exactly one dir_begin;
 *   how many dir_next calls is not specified beyond "until it returns 0" (exactly one per directory entry plus the
 *   final 0). Each stored entry gets name (NUL-terminated), name_len and size = the stat_size result. *n and *more are
 *   written only on OK.
 * remove(name):
 *   unlinkat(name) [-ENOENT -> NOT_FOUND]; fsync(dir_fd). A failed fsync leaves the name removed and returns the
 *   mapped error.
 * read_at(name, offset, buf, cap, &n) and truncate(name, size) (ports.h has their contract; the seam sequence is
 *   the implementer's, with these rules): checks 1..4 above apply first (read_at: NULL `n`, or NULL buf with
 *   cap > 0, is ARG; `offset` has no ARG rule; a cap above POSIX_FS_MAX_SIZE may be ARG. truncate: `size` is
 *   checked against the current size only after the open). Neither creates a file: a missing name is
 *   NOT_FOUND from -ENOENT at the open. EINTR is repeated, close results are ignored, fail fast, and the errno
 *   mapping above applies. No descriptor stays open after any outcome. read_at changes nothing on disk.
 *   read_at reads only the requested window: it never reads a byte before `offset` (no skipping by reading), so
 *   the cost is O(cap). It asks for exactly the bytes still owed, at `offset + done` (EINTR repeated; a short
 *   pread continues; a pread of 0 or more than asked before the window is complete is E_IO), from the descriptor
 *   it opened, and uses the seam's pread and no plain read. truncate
 *   opens the existing file for writing without O_TRUNC, never grows it, calls fsync on the file before OK (also for
 *   size == the current size).
 * free_bytes(&out):
 *   statvfs(dir_fd, &avail, &frsize); *out = avail * frsize, saturating at UINT64_MAX (never wrapped); 0 when frsize is 0. *out
 *   untouched on error.
 *
 * ---- Object lifecycle -----------------------------------------------------------------------------------------
 * posix_fs_open(fs, sys, ctx, dir, mode): E_ARG when fs, sys, a NULL entry of *sys, or dir is NULL or dir is empty.
 *   Sequence: open_dir(dir); only when that fails with -ENOENT: mkdir(dir, mode & 0777) then open_dir(dir) again
 *   (the real mkdir applies the umask; only the last path component is created, so a missing parent is E_IO). Any
 *   other failure of open_dir (a regular file gives -ENOTDIR, a missing parent -ENOENT after the mkdir fails) is
 *   mapped like any seam error. A dir that is a file is therefore E_IO with no mkdir. Returns OK or the mapped
 *   error. Whenever fs != NULL it is fully initialised on return; on failure it is closed and later calls on its
 *   port return E_IO (check 4). Opening an object that is still open leaks its descriptor: close it first.
 * posix_fs_close(fs): a closed or NULL fs is a no-op (no seam call). Otherwise exactly one seam close of the
 *   directory descriptor, whatever it returns, and the object is closed. Idempotent.
 * posix_fs_port(fs): the kfs port view {ops, fs}. One shared const ops table; valid while `fs` lives. A NULL fs gives
 *   a port with a valid ops table and a NULL ctx (every function then returns E_ARG, check 1).
 * The object holds the directory descriptor from open to close: every operation is relative to THAT directory, so
 *   renaming or moving the directory path later does not redirect the object (a removed directory makes operations
 *   fail with E_IO or E_NOT_FOUND per the mapping above).
 * Thread-safety: as ports.h (one thread at a time per object).
 */
#ifndef POSIX_FS_POSIX_FS_H
#define POSIX_FS_POSIX_FS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/ports/ports.h"

/* replace writes through the per-key temp name POSIX_FS_TEMP_PREFIX + name + POSIX_FS_TEMP_SUFFIX (starts with '.',
 * so never a key and never listed). POSIX_FS_TEMP_NAME_MAX = its longest length, without the NUL. */
#define POSIX_FS_TEMP_PREFIX "."
#define POSIX_FS_TEMP_SUFFIX ".tmp"
#define POSIX_FS_TEMP_NAME_MAX (PORTS_KFS_NAME_MAX + 5u)
/* Largest n accepted by replace and append_sync; more is E_ARG. */
#define POSIX_FS_MAX_SIZE 0x7fffffffu
/* Size of the name buffer handed to dir_next (NAME_MAX + 1). */
#define POSIX_FS_NAME_BUF 256u
_Static_assert(sizeof(POSIX_FS_TEMP_PREFIX POSIX_FS_TEMP_SUFFIX) - 1u == 5u, "the temp name adds 5 bytes to the key");
_Static_assert(POSIX_FS_TEMP_NAME_MAX < POSIX_FS_NAME_BUF, "a temp name (and its NUL) fits POSIX_FS_NAME_BUF");

typedef enum {
    POSIX_FS_OPEN_READ = 0,
    POSIX_FS_OPEN_TEMP,
    POSIX_FS_OPEN_APPEND_NEW,
    POSIX_FS_OPEN_APPEND
} posix_fs_open_kind_t;

typedef struct posix_fs_sys_t {
    int64_t (*open_dir)(void *ctx, const char *path);
    int64_t (*mkdir)(void *ctx, const char *path, unsigned mode);
    int64_t (*openat)(void *ctx, int dir_fd, const char *name, posix_fs_open_kind_t kind);
    int64_t (*read)(void *ctx, int fd, void *buf, size_t len);
    int64_t (*write)(void *ctx, int fd, const void *buf, size_t len);
    int64_t (*fsize)(void *ctx, int fd);
    int64_t (*stat_size)(void *ctx, int dir_fd, const char *name);
    int64_t (*ftruncate)(void *ctx, int fd, uint64_t len);
    int64_t (*fchmod)(void *ctx, int fd, unsigned mode);
    int64_t (*fsync)(void *ctx, int fd);
    int64_t (*renameat)(void *ctx, int dir_fd, const char *from, const char *to);
    int64_t (*unlinkat)(void *ctx, int dir_fd, const char *name);
    int64_t (*statvfs)(void *ctx, int dir_fd, uint64_t *avail, uint64_t *frsize);
    int64_t (*dir_begin)(void *ctx, int dir_fd, void **it);
    int64_t (*dir_next)(void *ctx, void *it, char *name);
    void (*dir_end)(void *ctx, void *it);
    int64_t (*close)(void *ctx, int fd);
    int64_t (*pread)(void *ctx, int fd, void *buf, size_t len, uint64_t offset);
} posix_fs_sys_t;

/* The real libc table. */
extern const posix_fs_sys_t posix_fs_sys_libc;
int64_t posix_fs_libc_fsync(int32_t descriptor);

/* Caller-provided storage; treat the fields as opaque. */
typedef struct posix_fs_t {
    const posix_fs_sys_t *sys;
    void *sys_ctx;
    int dir_fd;
    bool is_open;
} posix_fs_t;

ports_kfs_err_t posix_fs_open(posix_fs_t *fs, const posix_fs_sys_t *sys, void *ctx, const char *dir, uint16_t mode);
ports_kfs_t posix_fs_port(posix_fs_t *fs);
void posix_fs_close(posix_fs_t *fs);

#endif
