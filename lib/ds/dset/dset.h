/* lib/ds/dset/dset.h: deadline set (indexed min-heap) of timers by small id, over caller storage. No malloc, no
 * globals, no recursion.
 *
 * A set holds up to `cap` timers, one per id in [0, cap). A timer is "armed" with a 64-bit deadline (any value
 * from 0 to UINT64_MAX is a valid deadline; the unit is the caller's, typically milliseconds) or "not armed".
 * Arming an id that is already armed re-arms it: its deadline is replaced (earlier, later or equal). The set
 * never reads a clock: `now` is a parameter of dset_pop_due.
 *
 * Order. Timers are ordered by (deadline, id), both ascending: the earliest deadline comes first, and timers with
 * equal deadlines come lowest id first. This is the exact order of dset_next and of successive dset_pop_due
 * calls, so expiry order is deterministic. Re-arming a timer to its current deadline changes nothing observable.
 *
 * Level L3. No dependencies (std headers only). Not thread-safe. Memory is what the caller hands in:
 *   heap: cap * sizeof(dset_slot_t) bytes, pos: cap * 2 bytes, plus sizeof(dset_t); the design budget is
 *   cap * 18 + 16 bytes (cap 64: 1 168 bytes).
 * Complexity: dset_arm, dset_cancel and dset_pop_due are O(log len); dset_next, dset_armed and dset_len are O(1);
 * dset_init is O(cap).
 * Typical use: session and lockout timers.
 *
 * Storage. `heap` and `pos` must be two distinct, non-overlapping caller arrays of `cap` elements that outlive the
 * set. They are owned by the set after init: callers must not read or write them. Their contents before init are
 * irrelevant (they may be uninitialised). The module never touches memory outside heap[0..cap) and pos[0..cap).
 *
 * Zero-initialisation (`dset_t d = {0};`) gives an uninitialised set: every operation below on it reports failure
 * (false, 0) without touching memory.
 *
 * Failure. Every function that returns false (and dset_init, when it returns false) leaves the set, its storage
 * and every output parameter unchanged: a failed call has no effect at all.
 */
#ifndef DSET_H
#define DSET_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Valid capacities: 1..DSET_MAX_CAP. Valid ids for a set of capacity cap: 0..cap-1. */
#define DSET_MAX_CAP ((uint16_t)65535)

typedef struct dset_slot_t {
    uint64_t at;
    uint16_t id;
} dset_slot_t;

/* Treat as opaque; use only through the functions below. */
typedef struct dset_t {
    dset_slot_t *h_;
    uint16_t *pos_;
    uint16_t cap_, len_;
} dset_t;

/* Initialises `d` over `heap` and `pos` as an empty set of capacity `cap`: afterwards dset_len == 0 and no id is
 * armed. Valid arguments: `d`, `heap` and `pos` non-NULL, `cap` in [1, DSET_MAX_CAP]. Returns true on success.
 * Returns false when any argument is invalid; then `*d` is unchanged and the storage is not touched.
 * Re-initialising a used set is allowed and discards its timers. Writes only to heap[0..cap) and pos[0..cap). */
bool dset_init(dset_t *d, dset_slot_t *heap, uint16_t *pos, uint16_t cap);

/* Arms `id` with `deadline_ms`, or moves it there when it is already armed. Returns true if the timer is now armed
 * at `deadline_ms` (also when it already was at that deadline). Returns false (no effect) when `d` is NULL or
 * uninitialised, or `id >= cap`. Any deadline is valid, including 0 and UINT64_MAX. */
bool dset_arm(dset_t *d, uint16_t id, uint64_t deadline_ms);

/* Disarms `id`. Returns true if it was armed (dset_len drops by one). Returns false (no effect) when it was not
 * armed, `id >= cap`, or `d` is NULL or uninitialised. */
bool dset_cancel(dset_t *d, uint16_t id);

/* Reports whether `id` is armed. On true, stores its deadline in `*at` unless `at` is NULL. Returns false (and
 * writes nothing) when `id` is not armed, `id >= cap`, or `d` is NULL or uninitialised. */
bool dset_armed(const dset_t *d, uint16_t id, uint64_t *at);

/* Reports the first timer in (deadline, id) order without removing it. On true, stores its id in `*id` and its
 * deadline in `*at`; either pointer may be NULL to skip that output. Returns false (and writes nothing) when no
 * timer is armed or `d` is NULL or uninitialised. */
bool dset_next(const dset_t *d, uint16_t *id, uint64_t *at);

/* Removes the first timer in (deadline, id) order if its deadline is <= `now`, and returns true; the removed id is
 * stored in `*id` unless `id` is NULL (the timer is removed either way). Returns false (no effect, nothing
 * written) when no timer is armed, the earliest deadline is > `now`, or `d` is NULL or uninitialised. Calling it
 * repeatedly with a fixed `now` drains every timer due at `now` in (deadline, id) order. */
bool dset_pop_due(dset_t *d, uint64_t now, uint16_t *id);

/* Number of armed timers; 0 for NULL or uninitialised `d`. */
uint16_t dset_len(const dset_t *d);

#endif
