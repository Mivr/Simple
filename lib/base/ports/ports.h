/* lib/base/ports/ports.h: the only ways IO, time, randomness, locks and threads reach the pure modules.
 * Header-only data module (L1): types and const function tables, no function bodies, no mutable data.
 *
 * Implemented by posix_* adapters, osal, tls_stream and the lib-sim modules; faked by portfakes.
 *
 * ---- Conventions that hold for every table -----------------------------------------------------------
 * Shape. Each port is `X_ops_t` (a struct of function pointers only) plus `X_t { const X_ops_t *ops; void *ctx; }`.
 *   Call as `p.ops->fn(p.ctx, ...)`. An instance of `X_ops_t` is meant to be `static const`. Every function
 *   pointer in a table handed to a module MUST be non-NULL; there are no optional entries.
 * Memory. A callee never allocates and never retains a pointer it was passed beyond the call, except where
 *   a function below says so (only the osal thread start retains `stack` and `arg`, and cond/mutex objects).
 * Status. Every function returns a status that MUST be checked. A NULL pointer argument that the function
 *   needs (not a zero-length buffer, which may be NULL) is the port's E_ARG.
 * Outputs on error. Unless the function says otherwise, on any non-OK status every out-parameter is left as
 *   the caller initialised it ("outputs untouched"). Where a function may leave an output partly written, it
 *   says "outputs partial" and the caller must discard them.
 * Time. All durations are milliseconds. A deadline is `uint64_t` ABSOLUTE milliseconds on the program's
 *   monotonic clock (ports_clock_t). PORTS_NO_DEADLINE (0) means "no deadline". To make 0 unambiguous every
 *   monotonic clock returns values >= 1 (see ports_clock_ops_t). A call given a deadline that has already
 *   passed (now >= deadline) still performs ONE non-blocking attempt where the function says so, and
 *   otherwise fails with the port's TIMEOUT/BUSY status without blocking.
 * Sizes. Byte counts are size_t, 32-bit counts are uint32_t.
 * Thread-safety. Stated per table. Default: one ctx is used by one thread at a time; two threads may use
 *   two different ctx objects concurrently. Tables that differ say so.
 */
#ifndef PORTS_PORTS_H
#define PORTS_PORTS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

/* No deadline: block as long as it takes. */
#define PORTS_NO_DEADLINE ((uint64_t)0)

/* ===== clock: monotonic milliseconds ================================================================== */

/* now_ms(): milliseconds since an arbitrary origin. Never decreases. Never returns 0 (the origin is chosen so
 *   the first reading is >= 1), so 0 stays free to mean PORTS_NO_DEADLINE. Cannot fail. Wraps after 2^64 ms
 *   (not a concern). Thread-safe: any thread may call it concurrently on the same ctx. */
typedef struct ports_clock_ops_t {
    uint64_t (*now_ms)(void *ctx);
} ports_clock_ops_t;

typedef struct ports_clock_t {
    const ports_clock_ops_t *ops;
    void *ctx;
} ports_clock_t;

/* ===== wall clock: UTC time, possibly unsynced ======================================================== */

typedef enum ports_wall_err_t {
    PORTS_WALL_OK = 0,
    PORTS_WALL_E_UNSYNCED, /* the host has no trustworthy UTC time (e.g. never set); out untouched */
    PORTS_WALL_E_ARG       /* out is NULL */
} ports_wall_err_t;

/* UTC time since 1970-01-01T00:00:00Z. `sec` may be negative only for a host clock set before 1970 (an
 * adapter may report that as UNSYNCED instead). `ms` is 0..999. */
typedef struct ports_wall_time_t {
    int64_t sec;
    uint16_t ms;
} ports_wall_time_t;

/* now_utc(&out): the current UTC time. OK: *out set. UNSYNCED: out untouched; callers must treat all wall
 *   times as unknown and must not stamp records with a guess. Not monotonic: it may jump in either direction
 *   (NTP, operator, configured offset); never use it for deadlines or intervals. Non-blocking.
 *   Thread-safe on one ctx. */
typedef struct ports_wall_ops_t {
    ports_wall_err_t (*now_utc)(void *ctx, ports_wall_time_t *out);
} ports_wall_ops_t;

typedef struct ports_wall_t {
    const ports_wall_ops_t *ops;
    void *ctx;
} ports_wall_t;

/* ===== stream: one byte-stream connection (TLS client in production) ================================== */

typedef enum ports_stream_err_t {
    PORTS_STREAM_OK = 0,
    PORTS_STREAM_E_NET,     /* resolve/connect/transport failure, or a broken protocol sequence in a fake */
    PORTS_STREAM_E_TIMEOUT, /* the deadline passed */
    PORTS_STREAM_E_TLS,     /* handshake or certificate failure */
    PORTS_STREAM_E_CLOSED,  /* the stream is not open (never connected, failed to connect, or closed) */
    PORTS_STREAM_E_ARG      /* NULL/zero-capacity argument that the call needs */
} ports_stream_err_t;

/* One stream = at most one connection at a time. States: not open -> (connect OK) -> open -> (close) -> not
 * open. A transport failure inside read/write (E_NET, E_TLS) leaves the stream open but unusable until
 * close(); the caller closes it. A timeout in read leaves it open and usable (nothing was consumed); a
 * timeout in write may have sent part of the data, so the caller must close.
 * Blocking: every call blocks at most until the connection's deadline.
 * Thread-safety: one thread at a time per stream; close() from another thread is not supported.
 *
 * connect(host, port, deadline_ms): `host` is a non-empty name or IP literal (not NUL-terminated), `port` >=
 *   1. `deadline_ms` is absolute (PORTS_NO_DEADLINE = none); it bounds the connect AND every later read and
 *   write on this connection. A deadline already passed -> E_TIMEOUT without any network activity. Failure
 *   leaves the stream not open. Already open -> E_NET (close first).
 * write(buf, len): sends all len bytes or fails (no partial success is reported). len == 0 is an OK no-op
 *   (buf may be NULL), even when not open. Not open -> E_CLOSED.
 * read(buf, cap, &n): cap >= 1 (else E_ARG). On OK, *n = bytes stored (1..cap), or 0 at end of stream (EOF).
 *   After EOF, further reads return OK with n == 0. Not open -> E_CLOSED. On error *n is untouched and buf
 *   contents are unspecified beyond what was not written (treat buf as partial).
 * close(): open -> OK and not open afterwards (always, even if the peer reset); not open -> E_CLOSED
 *   (harmless). Releases every resource. */
typedef struct ports_stream_ops_t {
    ports_stream_err_t (*connect)(void *ctx, core_str_t host, uint16_t port, uint64_t deadline_ms);
    ports_stream_err_t (*write)(void *ctx, const void *buf, size_t len);
    ports_stream_err_t (*read)(void *ctx, void *buf, size_t cap, size_t *n);
    ports_stream_err_t (*close)(void *ctx);
} ports_stream_ops_t;

typedef struct ports_stream_t {
    const ports_stream_ops_t *ops;
    void *ctx;
} ports_stream_t;

/* ===== kfs: keyed files in ONE directory ============================================================== */

/* A kfs object is one directory. A key is a file name in it; names are plain, never paths.
 * Valid name: 1..PORTS_KFS_NAME_MAX bytes, none of them '/', NUL or a control byte (< 0x20, 0x7f), not "." or
 * "..", and not starting with '.' (leading '.' is reserved for the adapter's own temp files, which are
 * never listed). An invalid name is E_NAME for every function that takes one. Names are case-sensitive.
 * Content is bytes; there is no subdirectory. Thread-safety: one thread at a time per kfs object; two kfs
 * objects on different directories are independent. */
#define PORTS_KFS_NAME_MAX 64u

typedef enum ports_kfs_err_t {
    PORTS_KFS_OK = 0,
    PORTS_KFS_E_IO,        /* any other failure, including a failed fsync */
    PORTS_KFS_E_TOO_BIG,   /* read_all: the file is larger than cap (*n = its size) */
    PORTS_KFS_E_NOT_FOUND, /* no such key */
    PORTS_KFS_E_NO_SPACE,  /* the data does not fit on the device (or a quota) */
    PORTS_KFS_E_NAME,      /* invalid name (see above) */
    PORTS_KFS_E_ARG        /* NULL arg, list cap == 0, truncate past the size, or a size the adapter can't do */
} ports_kfs_err_t;

/* One directory entry as returned by list. `name` is NUL-terminated and `name_len` excludes the NUL.
 * `size` is the content size in bytes at list time. */
typedef struct ports_kfs_dirent_t {
    char name[PORTS_KFS_NAME_MAX + 1u];
    uint8_t name_len;
    uint64_t size;
} ports_kfs_dirent_t;

/* read_all(name, buf, cap, &n): the whole content of `name` into buf. OK: *n = size (<= cap) and
 *   buf[0..n) holds it. TOO_BIG: *n = the file's size, buf untouched. Therefore cap == 0 with buf == NULL is a
 *   valid size probe (OK only for an empty file). NOT_FOUND: outputs untouched. Other errors: outputs
 *   partial (buf may hold a prefix). Reads a consistent snapshot: never a mix of two replace() versions.
 * read_at(name, offset, buf, cap, &n): up to `cap` bytes of `name` starting at byte `offset`, so a caller can read
 *   a window of a file larger than its buffer. OK: *n = min(cap, size - offset) bytes, or 0 when offset >= size;
 *   buf[0..n) holds the bytes at [offset, offset + n) of the content and buf[n..cap) is untouched. A short
 *   result (n < cap) therefore means the end of the file was reached, and it is not an error. `offset` has no
 *   range limit: any uint64_t value at or past the size is an OK read of 0 bytes (never ARG). cap == 0 is a
 *   valid no-op read (OK, *n = 0, buf may be NULL) that still reports NAME and NOT_FOUND. NOT_FOUND, NAME and
 *   ARG (NULL `n`, or NULL buf with cap > 0, or a cap beyond what the adapter supports) as for read_all: outputs
 *   untouched. Other errors (E_IO): outputs partial (buf[0..cap) may hold a prefix of the window, *n is
 *   unspecified). It reads only the window [offset, offset + n), never the bytes before `offset` (cost O(cap)), and does
 *   not change the file. Reads a consistent snapshot: one call never mixes two replace() versions.
 * truncate(name, size): shrinks `name` to exactly `size` bytes (the first `size` bytes stay, the rest is dropped)
 *   and fsyncs the file before returning OK; on OK the new length is durable. size == the current size is an OK
 *   no-op that still fsyncs. truncate never extends: a `size` larger than the current size is ARG and the file
 *   is unchanged. size == 0 leaves an empty file that still exists (it stays listed). NOT_FOUND if there is no
 *   such key (nothing is created), NAME for an invalid name. The mode and every other key are untouched. After
 *   OK a read_all or read_at reports the shorter content and an append_sync adds its bytes right after the new
 *   end. On an error before the truncation took effect the content is unchanged; after a failed fsync (E_IO)
 *   or a crash the length is either the old one or `size`, and the first min(old, size) bytes are intact in
 *   every case (never other bytes, never a length in between).
 * replace(name, p, n, mode): atomically makes the content of `name` exactly p[0..n) (create if missing).
 *   Sequence promised: write a temp file, fsync it, rename over `name`, fsync the directory. On OK the new
 *   content is durable. On any error the old content (or absence) is unchanged and no partial content is
 *   visible, now or after a crash; leftover adapter temp files are not listed and are reclaimed later.
 *   `mode` is the POSIX permission bits (only mode & 0777 is used) applied to the file; an adapter on a
 *   platform without them ignores it. n == 0 is valid (p may be NULL).
 * append_sync(name, p, n): appends p[0..n) to `name` (created with mode 0600 if missing), then fsyncs the
 *   file (and the directory when it was created). All-or-nothing as observed by the next read_all or list in
 *   the same run: on error the adapter truncates back to the previous size, best effort. If it cannot (E_IO)
 *   or after a crash, a torn tail may remain; readers of append files frame their records so a torn tail is
 *   detectable. n == 0 is an OK no-op that still creates the file. On OK the data is durable.
 * list(after, out, cap, &n, &more): up to `cap` entries (cap >= 1) in ascending bytewise name order whose
 *   name is strictly greater than `after` (an empty `after` starts at the beginning). Adapter temp files are
 *   skipped. OK: *n = entries stored (0..cap), out[0..n) filled, *more = true iff at least one more entry
 *   exists beyond them. To page: pass the last returned name as `after`. A listing is a snapshot of one
 *   moment only per call; concurrent changes between pages are the caller's problem (single owner).
 *   Error: outputs partial, discard them.
 * remove(name): deletes the key; on OK the removal is durable (directory fsync). NOT_FOUND if missing.
 * free_bytes(&out): bytes available to this process on the filesystem holding the directory (what a write
 *   could use, not the raw free count). Advisory: another writer or the OS may take it. Blocking: every
 *   function here may block on disk; none has a deadline. */
typedef struct ports_kfs_ops_t {
    ports_kfs_err_t (*read_all)(void *ctx, core_str_t name, void *buf, size_t cap, size_t *n);
    ports_kfs_err_t (*read_at)(void *ctx, core_str_t name, uint64_t offset, void *buf, size_t cap, size_t *n);
    ports_kfs_err_t (*truncate)(void *ctx, core_str_t name, uint64_t size);
    ports_kfs_err_t (*replace)(void *ctx, core_str_t name, const void *p, size_t n, uint16_t mode);
    ports_kfs_err_t (*append_sync)(void *ctx, core_str_t name, const void *p, size_t n);
    ports_kfs_err_t (*list)(void *ctx, core_str_t after, ports_kfs_dirent_t *out, uint32_t cap, uint32_t *n,
                            bool *more);
    ports_kfs_err_t (*remove)(void *ctx, core_str_t name);
    ports_kfs_err_t (*free_bytes)(void *ctx, uint64_t *out);
} ports_kfs_ops_t;

typedef struct ports_kfs_t {
    const ports_kfs_ops_t *ops;
    void *ctx;
} ports_kfs_t;

/* ===== random: cryptographic-quality bytes ============================================================ */

typedef enum ports_random_err_t {
    PORTS_RANDOM_OK = 0,
    PORTS_RANDOM_E_FAIL, /* the source failed or is unavailable; there is no weaker fallback */
    PORTS_RANDOM_E_ARG   /* NULL buf with len > 0 */
} ports_random_err_t;

/* fill(buf, len): writes exactly len random bytes. len == 0 is an OK no-op (buf may be NULL). On FAIL, buf
 *   may be partly written and MUST NOT be used (outputs partial). May block until entropy is available (no
 *   deadline; real adapters block only at early boot). Deterministic fakes (seeded) are allowed in tests and
 *   simulation but never in production wiring. Thread-safe on one ctx is NOT promised. */
typedef struct ports_random_ops_t {
    ports_random_err_t (*fill)(void *ctx, void *buf, size_t len);
} ports_random_ops_t;

typedef struct ports_random_t {
    const ports_random_ops_t *ops;
    void *ctx;
} ports_random_t;

/* ===== lock: advisory cross-process lock with an acquire budget ======================================= */

typedef enum ports_lock_err_t {
    PORTS_LOCK_OK = 0,
    PORTS_LOCK_E_BUSY,   /* another holder kept it until the deadline */
    PORTS_LOCK_E_HELD,   /* this object already holds a lock (release first) */
    PORTS_LOCK_E_NOT_HELD, /* release without a held lock */
    PORTS_LOCK_E_ERROR,  /* the lock file/object could not be opened or locked (not contention) */
    PORTS_LOCK_E_ARG     /* NULL/empty key */
} ports_lock_err_t;

/* One lock object holds at most one lock at a time. A lock is advisory and exclusive between processes (and
 * between lock objects of one process) using the same key, and is dropped by the OS if the process dies.
 *
 * acquire(key, deadline_ms): `key` names the lock; for a file-based adapter it is the lock file path, built
 *   by the caller (so path policy stays in the pure caller). A key is not a kfs name.
 *   It tries at least once without blocking, then retries until `deadline_ms` (absolute monotonic ms;
 *   PORTS_NO_DEADLINE = retry forever); an already-passed deadline is exactly one attempt. OK: held. BUSY:
 *   held by someone else for the whole budget, nothing is held. Total time spent <= deadline plus one retry
 *   step of the adapter (<= 20 ms). ERROR: nothing held.
 * release(): drops the lock; OK, or NOT_HELD when nothing was held. After a successful acquire the lock
 *   stays held until release (a driver holds it for its whole life). Never fails to release on OK.
 * held(): true iff this object currently holds the lock. Cannot fail.
 * Thread-safety: one thread at a time per lock object. */
typedef struct ports_lock_ops_t {
    ports_lock_err_t (*acquire)(void *ctx, core_str_t key, uint64_t deadline_ms);
    ports_lock_err_t (*release)(void *ctx);
    bool (*held)(void *ctx);
} ports_lock_ops_t;

typedef struct ports_lock_t {
    const ports_lock_ops_t *ops;
    void *ctx;
} ports_lock_t;

/* ===== osal seam: threads, mutex, condition, priority, memory lock ==================================== */

/* This is the ONE seam through which mbox, rtprio and simhost reach threads. The real table is
 * implemented by `osal` (pthread); simhost provides a cooperative one. Storage for every object is the
 * caller's: the types below are fixed-size, aligned, opaque byte blocks big enough for the largest
 * supported host's native type (checked by a static assert in the osal adapter). They contain no pointer
 * the caller may use. A zero-filled object is NOT initialised; always call *_init. */
#define PORTS_MUTEX_SIZE 64u
#define PORTS_COND_SIZE 64u
#define PORTS_THREAD_SIZE 32u

typedef struct ports_mutex_t {
    _Alignas(16) unsigned char opaque_[PORTS_MUTEX_SIZE];
} ports_mutex_t;

typedef struct ports_cond_t {
    _Alignas(16) unsigned char opaque_[PORTS_COND_SIZE];
} ports_cond_t;

typedef struct ports_thread_t {
    _Alignas(16) unsigned char opaque_[PORTS_THREAD_SIZE];
} ports_thread_t;

typedef enum ports_os_err_t {
    PORTS_OS_OK = 0,
    PORTS_OS_E_TIMEOUT,     /* cond_wait_until: the deadline passed without a wake-up */
    PORTS_OS_E_ARG,         /* NULL object/function, misuse of an object (e.g. locked mutex destroyed) */
    PORTS_OS_E_STACK,       /* thread_start: stack NULL, too small, or not usable */
    PORTS_OS_E_RESOURCE,    /* the host is out of threads/handles (EAGAIN-like); retrying later may work */
    PORTS_OS_E_PERM,        /* prio/mem_lock: refused by the OS (no privilege or limit) */
    PORTS_OS_E_UNSUPPORTED, /* prio/mem_lock: this platform or table cannot do it at all */
    PORTS_OS_E_FAIL         /* any other host failure */
} ports_os_err_t;

/* One priority request for the CALLING thread. The OS decides; a refusal is E_PERM and changes nothing. A
 * request is applied only by raising: an adapter MUST NOT lower the thread's current priority (hardware-
 * safety.md rule 4); if the request would lower it, it returns E_PERM and changes nothing.
 *   PORTS_OS_PRIO_FIFO  : real-time FIFO scheduling at priority `value` (1 = lowest). Linux.
 *   PORTS_OS_PRIO_NICE  : nice value `value` (-20..19; lower is higher priority). Linux, Android, macOS.
 *   PORTS_OS_PRIO_QOS_UI: the platform's user-interactive QoS class; `value` ignored (0). macOS, iOS.
 * Mapping to rtprio's ask list is rtprio's job; this enum only names what a platform can be asked. */
typedef enum ports_os_prio_kind_t {
    PORTS_OS_PRIO_FIFO = 0,
    PORTS_OS_PRIO_NICE,
    PORTS_OS_PRIO_QOS_UI
} ports_os_prio_kind_t;

typedef struct ports_os_prio_ask_t {
    ports_os_prio_kind_t kind;
    int32_t value;
} ports_os_prio_ask_t;

/* Thread entry: runs on the thread started by thread_start; its return ends the thread. `arg` is the pointer
 * given to thread_start. */
typedef void (*ports_thread_fn_t)(void *arg);

/* Threads.
 * thread_start(t, stack, stack_size, fn, arg): creates a thread running fn(arg) on the CALLER-PROVIDED
 *   stack stack[0..stack_size). The stack memory and `arg` must stay valid until thread_join returns. The
 *   adapter may round the stack inward for alignment and guard needs; a too-small stack is E_STACK. OK: *t is
 *   a joinable thread handle and the thread may already be running. Error: *t untouched, no thread exists.
 *   The cooperative table registers fn as a task instead; it runs when the host schedules it.
 * thread_join(t): blocks until the thread ended, then invalidates *t. The thread must not join itself. No
 *   deadline: a stuck thread blocks the caller. Joining twice is E_ARG.
 * thread_prio_apply(ask): applies one priority request to the calling thread (see above). OK, E_PERM or
 *   E_UNSUPPORTED. Callable on any thread, any time; never blocks.
 * thread_nice(&nice): the calling thread's current nice value (inherited from its creator), or
 *   E_UNSUPPORTED on a platform with no such notion (then rtprio plans without it). Outputs untouched on
 *   error. This lets the pure planner see what was inherited without a syscall of its own.
 * Mutexes (non-recursive; unlock by the locking thread only).
 * mutex_init(m, want_prio_inherit, &inherited): initialises *m. If want_prio_inherit, the adapter asks for
 *   priority inheritance where the platform has it; failing to get it is NOT an error. `inherited` (may be
 *   NULL) receives whether inheritance is in force. Error: *m untouched.
 * mutex_lock(m): blocks until acquired; no deadline (mutexes guard only short copies, by design).
 * mutex_unlock(m): releases; unlocking a mutex the caller does not hold is E_ARG (undefined on some hosts:
 *   do not rely on detection).
 * mutex_destroy(m): m must be unlocked and not in use by a waiter; invalidates it.
 * Conditions (always used with the same mutex).
 * cond_init(c) / cond_destroy(c): as for mutexes. No waiters at destroy.
 * cond_wait_until(c, m, deadline_ms): m MUST be held by the caller. Atomically releases m, waits, and
 *   re-acquires m before returning, whatever the result. OK: woken (signal, broadcast or a spurious wake-up;
 *   callers loop on their predicate). E_TIMEOUT: the absolute monotonic deadline passed (the clock is the
 *   one the adapter was built with; it MUST be the same one the program's ports_clock_t reads). PORTS_NO_
 *   DEADLINE waits indefinitely. A deadline already passed returns E_TIMEOUT after re-acquiring m, without
 *   waiting.
 * cond_signal(c) / cond_broadcast(c): wake one / all waiters; may be called with or without m held; never
 *   block; always OK for a valid c.
 * Memory.
 * mem_lock(): best-effort lock of all current and future pages in RAM and prefault of the stack so a hard
 *   deadline thread does not page-fault. OK: done. E_PERM: refused (limit). E_UNSUPPORTED: no such facility.
 *   Callers log the result and continue; it is never fatal. Call once at startup, before threads start.
 * Thread-safety: the table functions are thread-safe in the sense that different objects may be used from
 *   different threads at once; one mutex or cond object may be used by many threads as described. */
typedef struct ports_osal_ops_t {
    ports_os_err_t (*thread_start)(void *ctx, ports_thread_t *t, void *stack, size_t stack_size,
                                   ports_thread_fn_t fn, void *arg);
    ports_os_err_t (*thread_join)(void *ctx, ports_thread_t *t);
    ports_os_err_t (*thread_prio_apply)(void *ctx, const ports_os_prio_ask_t *ask);
    ports_os_err_t (*thread_nice)(void *ctx, int32_t *nice);
    ports_os_err_t (*mutex_init)(void *ctx, ports_mutex_t *m, bool want_prio_inherit, bool *inherited);
    ports_os_err_t (*mutex_lock)(void *ctx, ports_mutex_t *m);
    ports_os_err_t (*mutex_unlock)(void *ctx, ports_mutex_t *m);
    ports_os_err_t (*mutex_destroy)(void *ctx, ports_mutex_t *m);
    ports_os_err_t (*cond_init)(void *ctx, ports_cond_t *c);
    ports_os_err_t (*cond_wait_until)(void *ctx, ports_cond_t *c, ports_mutex_t *m, uint64_t deadline_ms);
    ports_os_err_t (*cond_signal)(void *ctx, ports_cond_t *c);
    ports_os_err_t (*cond_broadcast)(void *ctx, ports_cond_t *c);
    ports_os_err_t (*cond_destroy)(void *ctx, ports_cond_t *c);
    ports_os_err_t (*mem_lock)(void *ctx);
} ports_osal_ops_t;

/* The seam value: ops plus ctx (the real table has ctx == NULL). `osal_port()` returns a pointer to a
 * const instance of this; mbox keeps that pointer. */
typedef struct ports_osal_t {
    const ports_osal_ops_t *ops;
    void *ctx;
} ports_osal_t;

/* ---- Not here ------------------------------------------------------------------------------------------
 * - A temp-file fs table (create_temp / write / commit-without-overwrite / discard) and an env table: not
 *   part of the port list.
 * - Frame-level transport tables (with drain and wait): owned by the driver that needs them, not by ports.
 * - Logging: tlog is not a port. */

#endif
