/* lib/sim/simclock/simclock.h: virtual monotonic and wall clocks behind ports_clock_t and ports_wall_t.
 *
 * Time moves only when the host calls simclock_advance. Nothing reads the OS. The wall clock starts UNSYNCED
 * and becomes synced by simclock_wall_set; once synced it advances together with the monotonic clock.
 *
 * Level L3. Deps: ports (and core). Inline state, 24 bytes on LP64 (limit 32). Every function is O(1).
 * Not thread-safe (the simulation host is one thread). Reuse: every lib-sim consumer (simnet, simhost)
 * and every test that needs time.
 *
 * ---- Contract ---------------------------------------------------------------------------------------------
 * Monotonic clock. simclock_init(c, start_ms) sets it to start_ms; start_ms == 0 is raised to 1, because a
 *   monotonic clock never returns 0 (PORTS_NO_DEADLINE). So the first reading is max(start_ms, 1). The port's
 *   now_ms returns the current value and never 0. It changes only in simclock_advance.
 * Advance. simclock_advance(c, ms) adds ms to the monotonic clock, saturating at UINT64_MAX (the clock then
 *   stays there; it never wraps and never decreases). advance(c, 0) changes nothing.
 * Wall clock. Unsynced after init: the wall port's now_utc returns PORTS_WALL_E_UNSYNCED and leaves *out
 *   untouched. simclock_wall_set(c, utc_sec, ms) makes it synced at exactly that instant. It may be called any
 *   number of times, with any value: setting an earlier instant than the current wall time is a legal backward
 *   jump, a later one a forward jump. A wall_set never changes the monotonic clock, and an advance never
 *   changes the offset between the two (wall time = set instant + the sum of advances since).
 *   `ms` >= 1000 carries into the seconds (set(10, 1500) reads back sec 11, ms 500). utc_sec may be negative.
 *   Wall time advances by the FULL `ms` of each simclock_advance, also when the monotonic clock saturates.
 *   The wall time read is always (sec, ms) with ms in 0..999. If sec would exceed INT64_MAX (by a carry in
 *   wall_set or by an advance) the wall time saturates at (INT64_MAX, 999). Once synced it stays synced.
 * Ports. simclock_port / simclock_wall_port return tables over static const ops; ctx is the clock. The
 *   returned ports stay valid as long as the simclock_t does. Calls through them are O(1) and non-blocking.
 *   Wall now_utc checks `out` first: out == NULL gives PORTS_WALL_E_ARG, even when unsynced. Then an unsynced
 *   clock gives PORTS_WALL_E_UNSYNCED; otherwise OK and *out is set.
 * NULL. simclock_init, simclock_advance and simclock_wall_set with c == NULL do nothing. simclock_port(NULL)
 *   and simclock_wall_port(NULL) still return a port with valid ops and ctx == NULL; through it now_ms
 *   returns 1 and now_utc behaves like an unsynced clock (E_ARG for out == NULL, otherwise E_UNSYNCED).
 * An simclock_t that was never passed to simclock_init is not usable.
 */
#ifndef SIMCLOCK_H
#define SIMCLOCK_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/ports/ports.h"

typedef struct simclock_t {
    uint64_t mono_ms;   /* internal: do not touch */
    int64_t wall_sec;   /* internal */
    uint16_t wall_ms;   /* internal */
    bool wall_synced;   /* internal */
} simclock_t;

/* Monotonic clock = max(start_ms, 1); wall clock unsynced. */
void simclock_init(simclock_t *c, uint64_t start_ms);

/* Monotonic += ms (saturating at UINT64_MAX); a synced wall clock moves forward by ms too. */
void simclock_advance(simclock_t *c, uint64_t ms);

/* Wall clock := (utc_sec, ms), synced from now on. ms >= 1000 carries into the seconds. */
void simclock_wall_set(simclock_t *c, int64_t utc_sec, uint16_t ms);

ports_clock_t simclock_port(simclock_t *c);
ports_wall_t simclock_wall_port(simclock_t *c);
ports_wall_err_t simclock_wall_now(simclock_t *clock, ports_wall_time_t *now);

#endif
