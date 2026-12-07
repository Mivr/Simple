/* lib/io/posix_clock/posix_clock.h: the production ports_clock_t (CLOCK_MONOTONIC) and ports_wall_t
 * (CLOCK_REALTIME plus a configured offset), over a syscall seam.
 *
 * Level L2. Memory: sizeof(posix_clock_t), caller storage. The adapter never allocates, never
 * sleeps, never uses pthread, and is not thread-safe on one posix_clock_t (the port tables promise thread safety
 * on one ctx; callers serialise or use one posix_clock_t per thread). This header needs no POSIX feature macro.
 *
 * ---- Seam -----------------------------------------------------------------------------------------------
 * Only a seam (a const table of one function) touches the OS, so tests drive the adapter with scripted readings.
 *   gettime(ctx, clock_id, &sec, &nsec)
 * returns 0 and stores the reading of the named clock, or returns a NEGATIVE errno value (-EINVAL, ...) and
 * stores nothing. clock_id is POSIX_CLOCK_MONOTONIC or POSIX_CLOCK_REALTIME. The adapter makes exactly ONE seam
 * call per now_ms / now_utc call (never a retry, not even after -EINTR) and none in init, set_wall_offset or
 * faults. now_ms always passes POSIX_CLOCK_MONOTONIC and now_utc always passes POSIX_CLOCK_REALTIME; `ctx` is
 * the sys_ctx given to init, unchanged (may be NULL).
 * The real table `posix_clock_sys_libc` calls clock_gettime with the matching clock, ignores `ctx`, and for any
 * other clock_id returns a negative value (-EINVAL) and stores nothing.
 *
 * A reading is VALID iff sec >= 0 and 0 <= nsec <= 999999999. Anything else (and any nonzero seam result) is a
 * FAULT. Every fault of either port increments ONE shared counter (posix_clock_faults).
 *
 * ---- Monotonic port -------------------------------------------------------------------------------------
 * ms = sec * 1000 + nsec / 1000000 (integer division: sub-millisecond parts are dropped, never rounded up). It
 * saturates at UINT64_MAX instead of wrapping (the largest exact value is sec = 18446744073709551,
 * nsec = 615000000; anything above gives UINT64_MAX).
 * Clamp: the adapter remembers the largest value it returned, initially 1, and now_ms returns
 * max(remembered, ms): it never decreases and NEVER RETURNS 0 (the port promises values >= 1). So a first valid
 * reading of 0 ms (sec 0, nsec < 1000000) returns 1, and a reading of 1 ms returns 1. A FAULT returns the
 * remembered value (1 before any valid reading) and counts one fault. A backwards reading is clamped and is NOT a
 * fault. The wall port never changes the remembered value. A NULL clock gives a port whose now_ms returns 1.
 *
 * ---- Wall port ------------------------------------------------------------------------------------------
 * now_utc(&out): checks `out` first: NULL gives PORTS_WALL_E_ARG, with no seam call and no fault counted. Then
 * one REALTIME reading. An invalid reading or a seam error gives PORTS_WALL_E_UNSYNCED, counts one fault and
 * leaves *out untouched. There is no other unsynced condition (0 / 1970 is a valid time; nothing is guessed from
 * the magnitude of the time). Otherwise the time is the reading plus the wall offset, in exact integer ms:
 *     total_ms = sec * 1000 + nsec / 1000000 + offset_ms        (conceptually unbounded integers)
 *     out->sec = floor(total_ms / 1000),  out->ms = total_ms - 1000 * out->sec      (so ms is 0..999)
 * Floor, not truncation: total_ms = -500 gives sec -1, ms 500; total_ms = -1000 gives sec -1, ms 0. A result
 * before 1970 is returned as PORTS_WALL_OK with negative sec. If out->sec does not fit in int64_t the result is
 * PORTS_WALL_E_UNSYNCED, one fault counted, *out untouched (sec = INT64_MAX with offset +1000 is the example).
 * The wall clock is NOT clamped: it follows the seam in both directions. A NULL clock gives a port whose
 * now_utc returns PORTS_WALL_E_UNSYNCED for a non-NULL out (and E_ARG for a NULL out) and calls nothing.
 */
#ifndef POSIX_CLOCK_POSIX_CLOCK_H
#define POSIX_CLOCK_POSIX_CLOCK_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/ports/ports.h"

/* The clock named in a seam call. */
enum { POSIX_CLOCK_MONOTONIC = 0, POSIX_CLOCK_REALTIME = 1 };

typedef struct posix_clock_sys_t {
    int64_t (*gettime)(void *ctx, int clock_id, int64_t *sec, int64_t *nsec);
} posix_clock_sys_t;

/* The real libc table (clock_gettime on CLOCK_MONOTONIC / CLOCK_REALTIME). */
extern const posix_clock_sys_t posix_clock_sys_libc;

/* Caller-provided storage. Treat the fields as opaque; use only the functions. */
typedef struct posix_clock_t {
    const posix_clock_sys_t *sys;
    void *sys_ctx;
    uint64_t last_ms;
    uint64_t faults;
    int64_t wall_offset_ms;
} posix_clock_t;

/* Initialise over `sys`/`sys_ctx`: remembered monotonic value 1, faults 0, wall offset 0. Returns false and leaves
 * *c untouched when `c` or `sys` is NULL or sys->gettime is NULL. Makes no seam call. */
bool posix_clock_init(posix_clock_t *c, const posix_clock_sys_t *sys, void *sys_ctx);

/* Same as posix_clock_init(c, &posix_clock_sys_libc, NULL): false only when `c` is NULL. */
bool posix_clock_init_real(posix_clock_t *c);

/* Set the wall offset (signed ms added to every later now_utc reading; the default is 0). Affects the wall port
 * only. A NULL `c` is a no-op. Makes no seam call. */
void posix_clock_set_wall_offset(posix_clock_t *c, int64_t offset_ms);

/* The monotonic port view of `c` (valid while `c` lives; one shared const ops table). */
ports_clock_t posix_clock_port(posix_clock_t *c);

/* The wall port view of `c` (valid while `c` lives; one shared const ops table). */
ports_wall_t posix_wall_port(posix_clock_t *c);

/* How many now_ms / now_utc calls so far hit a fault (seam error, invalid reading, wall sec overflow). NULL
 * gives 0. */
uint64_t posix_clock_faults(const posix_clock_t *c);

#endif
