/* lib/io/posix_rand/posix_rand.h: the production ports_random_t, filling caller bytes from getrandom(2) through a
 * syscall seam. Blocking, no fallback: no /dev/urandom, no time-seeded generator, no weaker source, ever.
 *
 * Level L2. Memory: none for prand_port(); sizeof(prand_t) for a
 * seam-driven instance (caller storage). The adapter never allocates, never sleeps, never uses pthread. Like the
 * port table, one ctx is used by one thread at a time (the real port has no ctx and is stateless).
 *
 * ---- Seam -----------------------------------------------------------------------------------------------
 *   get(ctx, buf, len)
 * asks for up to `len` (>= 1) random bytes into `buf`. It returns the number of bytes stored (0..len), or a
 * NEGATIVE errno value (-EINTR, -ENOSYS, ...) and stores nothing. The real table `prand_sys_libc` calls
 * getrandom(buf, len, 0) (flags 0: blocking, GRND_RANDOM and GRND_NONBLOCK unset), ignores `ctx`, and returns
 * its result or -errno. getrandom returns at most 33554431 bytes per call; the adapter therefore loops.
 *
 * ---- fill(buf, len) -------------------------------------------------------------------------------------
 * Checks, in this order, before any seam call:
 *   len == 0            -> PORTS_RANDOM_OK, no seam call, buf (may be NULL) untouched.
 *   buf == NULL         -> PORTS_RANDOM_E_ARG, no seam call.
 * Then it fills buf[0..len) with seam calls, in order, from the start: after `got` bytes it calls
 * get(ctx, buf + got, want) with want = min(len - got, PRAND_MAX_CALL), so it never asks for more than
 * PRAND_MAX_CALL (33554431) bytes at once and a larger request is split (2 * PRAND_MAX_CALL + 5 bytes with full
 * reads is three calls of PRAND_MAX_CALL, PRAND_MAX_CALL and 5). Bytes are kept in the
 * order they arrive (short reads are assembled in place). Per seam result r:
 *   1 <= r <= want        progress: got += r, the zero-read run is reset.
 *   r == -EINTR           retried at once with the same arguments; not a failure, not progress, and not a zero
 *                         read (no bound is placed on EINTR).
 *   r == 0                a zero read; the call is retried, but after PRAND_MAX_ZERO_READS (16) CONSECUTIVE zero
 *                         reads (progress resets the run) it fails. So 15 zeros followed by data succeed, and
 *                         a seam that returns 0 forever gets exactly 16 calls, then PORTS_RANDOM_E_FAIL.
 *   r > want              a broken seam: PORTS_RANDOM_E_FAIL (nothing beyond `want` bytes is ever trusted).
 *   any other negative    (-ENOSYS, -EIO, -EAGAIN, -EFAULT, ...) PORTS_RANDOM_E_FAIL at once, no retry.
 * Success is PORTS_RANDOM_OK with exactly len bytes written by the seam.
 * Fail closed: on PORTS_RANDOM_E_FAIL the adapter overwrites buf[0..len) with zero bytes (so a caller that
 * ignores the status never sees partial entropy as if it were a full fill); the port header still says the buffer
 * must not be used. On E_ARG and on the len == 0 case nothing is written.
 */
#ifndef POSIX_RAND_POSIX_RAND_H
#define POSIX_RAND_POSIX_RAND_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/ports/ports.h"

/* Largest `len` the adapter ever hands to one seam call (the Linux getrandom per-call limit). */
#define PRAND_MAX_CALL ((size_t)33554431)

/* Consecutive zero-byte seam results after which fill fails. */
#define PRAND_MAX_ZERO_READS 16u

typedef struct prand_sys_t {
    int64_t (*get)(void *ctx, uint8_t *buf, size_t len);
} prand_sys_t;

/* The real libc table (getrandom(2), blocking). */
extern const prand_sys_t prand_sys_libc;

/* Caller-provided storage for a seam-driven instance. Treat the fields as opaque. */
typedef struct prand_t {
    const prand_sys_t *sys;
    void *sys_ctx;
} prand_t;

/* Initialise over `sys`/`sys_ctx` (passed to the seam unchanged; may be NULL). Returns false and leaves *r
 * untouched when `r` or `sys` is NULL or sys->get is NULL. Makes no seam call. */
bool prand_init(prand_t *r, const prand_sys_t *sys, void *sys_ctx);

/* The production port: stateless, over prand_sys_libc. One shared const ops table; the ctx is NULL and unused. */
ports_random_t prand_port(void);

/* The port view of an initialised `r` (non-NULL; valid while `r` lives; one shared const ops table). */
ports_random_t prand_port_over(prand_t *r);

#endif
