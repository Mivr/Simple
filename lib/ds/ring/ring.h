/* lib/ds/ring/ring.h: single-thread FIFO of fixed-size elements over caller storage. No malloc, no globals.
 *
 * Elements are `elem` bytes each (chosen at init) and are copied with memcpy semantics. The capacity is a power
 * of two, so indexing is a mask. `ring_push` refuses when full; `ring_push_evict` overwrites the oldest element
 * instead (for logs) and can hand it back. Order is strict FIFO: ring_at(r, 0) is the oldest element, which is
 * the next one ring_pop returns; ring_at(r, ring_len(r) - 1) is the newest.
 *
 * Level L3. No dependencies (std headers only). Not thread-safe. Memory is exactly what the caller hands in:
 * `storage` of cap * elem bytes, plus sizeof(ring_t) (24 bytes on LP64). Example: cap 256, elem 32 is 8192 bytes.
 * Complexity: init, init_at, push, push_evict, pop, at, len, cap and clear are all O(1) in the capacity
 * (push, push_evict and pop are O(elem) for the copy).
 * Typical use: event logs and bounded queues of pending records.
 *
 * Storage. `storage` is one caller array of cap * elem bytes that outlives the ring. It has no alignment
 * requirement from this module (any address works, including an odd one); a pointer returned by ring_at must be
 * copied out (memcpy) rather than cast to a wider type. The contents of the storage before init are irrelevant
 * (it may be uninitialised) and ring_init does not read or write it. The module never touches memory outside
 * `storage[0 .. cap * elem)`. A failed call (false/NULL results documented below) changes neither the ring nor the
 * storage. The element passed to a push (`e`) must not point into the ring's own storage.
 *
 * Zero-initialisation (`ring_t r = {0};`) gives an uninitialised ring, and so does a NULL ring pointer: every
 * operation below on one reports failure (false, NULL, 0) without touching memory. ring_clear on one does nothing.
 * Every function is total: no argument value makes it read or write outside the objects the caller passed.
 *
 * Counters. The ring keeps its position in two 32-bit counters that only ever advance, so after 2^32 pushes or
 * pops they wrap. That is supported and invisible: behaviour never depends on the counters' values. Because that
 * state is otherwise unreachable in a test (2^32 operations), ring_init_at starts the counters at a chosen value.
 */
#ifndef RING_H
#define RING_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Valid capacities: the powers of two in [1, RING_MAX_CAP]. Valid element sizes: [1, RING_MAX_BYTES] with
 * cap * elem <= RING_MAX_BYTES (so the storage size always fits a signed 32-bit count). */
#define RING_MAX_CAP ((uint32_t)1 << 30)
#define RING_MAX_BYTES ((uint32_t)1 << 31)

/* Treat as opaque; use only through the functions below. head_ - tail_ (mod 2^32) is the length. */
typedef struct ring_t {
    unsigned char *buf_;
    uint32_t mask_, elem_, head_, tail_;
} ring_t;

/* Initialise `r` over `storage` as an empty ring of `cap_pow2` elements of `elem` bytes each.
 * Afterwards ring_len == 0 and ring_cap == cap_pow2.
 * Valid arguments: `r` and `storage` non-NULL; `cap_pow2` a power of two in [1, RING_MAX_CAP] (0, 3, 6, 2^31 and
 * every non-power of two are invalid); `elem >= 1`; `cap_pow2 * elem <= RING_MAX_BYTES`.
 * Returns true on success. Returns false and leaves `*r` unchanged when any argument is invalid; the storage is
 * never touched either way. Re-initialising a used ring is allowed and discards its contents. */
bool ring_init(ring_t *r, void *storage, uint32_t cap_pow2, uint32_t elem);

/* Same as ring_init (same validation, same result) but the internal counters start at `origin` instead of 0.
 * Every `origin` in [0, 2^32) is valid and no observable behaviour depends on it; it exists so that wrap-around
 * of the 32-bit counters can be exercised without 2^32 operations (for example origin 0xFFFFFFFF). */
bool ring_init_at(ring_t *r, void *storage, uint32_t cap_pow2, uint32_t elem, uint32_t origin);

/* Appends a copy of the `elem` bytes at `e` as the newest element. Returns true if appended. Returns false and
 * changes nothing when the ring is uninitialised, `e` is NULL, or the ring is full (ring_len == ring_cap). */
bool ring_push(ring_t *r, const void *e);

/* Appends like ring_push, but a full ring first drops its oldest element to make room.
 * Not full: appends, returns false, and does not write `*evicted`. Full: if `evicted` is non-NULL the oldest
 * element's `elem` bytes are copied there first, the oldest element is dropped, `e` is appended (the length stays
 * ring_cap) and the result is true. `evicted` may be NULL (the element is simply dropped); otherwise it must not
 * overlap the ring's storage or `e`. With an uninitialised ring or `e == NULL`: returns false, changes nothing and
 * does not write `*evicted`. So `true` means exactly "one element was evicted". */
bool ring_push_evict(ring_t *r, const void *e, void *evicted);

/* Removes the oldest element. Returns true if there was one, and copies its `elem` bytes to `out` when `out` is
 * non-NULL (NULL means drop it). Returns false and changes nothing (`out` is not written) when the ring is empty
 * or uninitialised. */
bool ring_pop(ring_t *r, void *out);

/* Pointer to the i-th oldest element (i = 0 is the oldest), `elem` readable bytes inside the ring's storage.
 * NULL when `i >= ring_len(r)` or the ring is uninitialised. Do not write through it. The pointer stays valid and
 * its bytes unchanged until the next push, push_evict, pop, clear or init on this ring; the pointers of different
 * indices are not guaranteed to be contiguous. */
const void *ring_at(const ring_t *r, uint32_t i);

/* Number of elements held, in [0, ring_cap]. 0 for an uninitialised ring. */
uint32_t ring_len(const ring_t *r);

/* The capacity given at init. 0 for an uninitialised ring. */
uint32_t ring_cap(const ring_t *r);

/* Drops every element in O(1); capacity, element size and storage are kept. No-op on an uninitialised ring. */
void ring_clear(ring_t *r);

#endif
