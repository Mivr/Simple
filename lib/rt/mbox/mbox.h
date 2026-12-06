/* lib/rt/mbox/mbox.h: the only cross-thread primitive: a laned mailbox of events and a latest-value
 * slot for large snapshots. Threads, locks and time reach it only through the `ports_osal_t` seam (never pthread).
 *
 * Level L3. Dependencies: ev (event record), ring (lane queues), ports (the osal seam; header-only, so `core` is
 * listed in the BUCK file too). No allocation, no mutable static data, no recursion. Typical use: a device
 * command queue, UI intents; any app that crosses a thread boundary.
 * Memory: all lane storage is the caller's (cfg.cap_pow2 * sizeof(ev_t) = 96 bytes per event); the latest slot's two
 * buffers are the caller's (2 * size bytes). The state structs below are opaque (use only through the functions).
 *
 * ---- Mailbox ---------------------------------------------------------------------------------------------
 * A mailbox has `n` lanes (1..MBOX_MAX_LANES), each a bounded FIFO of `ev_t` with a power-of-two capacity, all under
 * ONE mutex and ONE condition created through the seam at init. Lane 0 has the highest priority.
 * Locking: every access to mailbox state happens with the mutex held, the mutex is never held when a mbox_*
 * function returns, and the lock is held only for O(1) work (one 96-byte copy per event). A taker that has to wait
 * waits in `cond_wait_until` on the mailbox's own condition with the mailbox's own mutex held, as the seam requires.
 * Not reentrant per object: never call a mbox function on a mailbox from inside a seam callback of its own lock.
 *
 * mbox_init(m, os, lanes, n): initialises *m. `os` must outlive the mailbox (the pointer is kept). Calls the seam's
 *   mutex_init once and cond_init once, in that order, and nothing else. `lanes[0..n)` give each lane's caller
 *   storage (`storage` holds `cap_pow2` events, not touched by init). MBOX_ARG (no seam call is made and *m is
 *   unchanged): m, os, os->ops or `lanes` NULL; n == 0 or n > MBOX_MAX_LANES; any storage NULL; any cap_pow2 that is 0,
 *   not a power of two, or above MBOX_MAX_LANE_CAP; any of the seam entries mutex_init, mutex_lock, mutex_unlock,
 *   mutex_destroy, cond_init, cond_wait_until, cond_signal, cond_broadcast, cond_destroy NULL. MBOX_OS: a seam init
 *   call failed; the object already created is destroyed through the seam, and *m is left uninitialised.
 *   Initialising an already initialised mailbox is not allowed (destroy it first).
 *   `mbox_t m = {0};` is an uninitialised mailbox, and so is any mailbox after mbox_destroy or a failed init:
 *   mbox_post and mbox_take on one return MBOX_ARG, mbox_close and mbox_destroy do nothing, all without a seam call.
 *   A NULL mailbox pointer behaves like an uninitialised mailbox.
 *
 * mbox_post(m, lane, e): appends a copy of *e to lane `lane` (O(1)), then wakes a taker (cond_signal or cond_broadcast,
 *   at least one of them, after the event is visible). Results:
 *     MBOX_OK      appended.
 *     MBOX_ARG     uninitialised or NULL m, NULL e, lane >= n. No seam call, nothing changed.
 *     MBOX_CLOSED  the mailbox is closed (checked before fullness): not appended. Events posted before the close
 *                  stay queued and can still be taken.
 *     MBOX_FULL    that lane holds cap_pow2 events: not appended. The lane is NEVER overwritten and post NEVER blocks;
 *                  the caller decides what to do. Other lanes are unaffected.
 *     MBOX_OS      a seam call failed. If mutex_lock failed, nothing was changed and the mutex was not unlocked. After
 *                  any other seam failure the state of the mailbox is unspecified.
 *
 * mbox_take(m, deadline_ms, out, max, n): removes up to `max` events into out[0..max) and sets *n to how many.
 *   `deadline_ms` is an ABSOLUTE monotonic deadline in the seam's clock; PORTS_NO_DEADLINE (0) waits forever. mbox has
 *   no clock: a deadline is passed unchanged to cond_wait_until (so "already in the past" is that call's business).
 *   Under the lock, repeat:
 *     1. If any lane holds an event: drain and return MBOX_OK, *n >= 1. Events come out in LANE PRIORITY ORDER: all
 *        of lane 0 first (oldest first), then lane 1, and so on, FIFO inside each lane, until `max` events are taken
 *        or every lane is empty. The same call takes from lower lanes after a higher lane is drained. What is left
 *        stays queued, in order, for the next take. The seam is not called at all when an event is present.
 *     2. Else if the mailbox is closed: return MBOX_CLOSED, *n == 0 (no wait, no deadline needed).
 *     3. Else call cond_wait_until(cv, mu, deadline_ms) with the deadline unchanged. Result OK (woken, possibly
 *        spuriously): go back to 1. Result E_TIMEOUT: look at the state once more as in 1 and 2 (an event or a close
 *        that arrived meanwhile wins), and if there is still nothing return MBOX_TIMEOUT, *n == 0. Any other
 *        result: return MBOX_OS, *n == 0, nothing removed from any lane, mutex released.
 *   MBOX_ARG (no seam call, nothing changed): uninitialised or NULL m, NULL out, NULL n, max == 0.
 *   Whenever n is non-NULL and the result is not MBOX_OK, *n is set to 0 and out is not written. A failed
 *   mutex_lock gives MBOX_OS, *n == 0, nothing removed and no wait. On MBOX_OK only out[0..*n) is written.
 *   Several takers may wait on one mailbox; which of them gets an event is unspecified, no event is delivered twice.
 *
 * mbox_close(m): marks the mailbox closed and wakes every waiting taker with cond_broadcast. Idempotent. No event
 *   is lost: takers drain the queued events first (rule 1), then get MBOX_CLOSED. There is no reopening (destroy
 *   and init again). A NULL or uninitialised mailbox: no effect. After a seam failure its effect is unspecified.
 *
 * mbox_destroy(m): for a quiescent mailbox (no thread inside any call on it, no thread waiting). Calls mutex_destroy
 *   once and cond_destroy once, drops the queued events, and leaves *m uninitialised (see above). Destroying a NULL
 *   or uninitialised mailbox does nothing (and calls nothing).
 *
 * ---- Latest-value slot ------------------------------------------------------------------------------------
 * Publishes the newest snapshot of `size` bytes (the UI scene) without queueing: one publisher thread, any number of
 * reader threads. Two caller buffers of `size` bytes hold the newest COMPLETE snapshot and the one being written.
 * The big copies (publish into the spare buffer, read out of the newest) happen with the mutex RELEASED; the lock
 * is held only for O(1) bookkeeping (choosing buffers, swapping, bumping the version). A reader never sees a torn
 * snapshot: it always gets one snapshot exactly as it was published, together with that snapshot's version, and it
 * retries internally if publishes overtake the copy (at most one extra attempt per publish that overtook it).
 * Versions: nothing published has version 0; each publish makes version previous + 1, so the first snapshot has
 * version 1. A reader that races with publishes may get any complete snapshot that was published between the
 * newest one when the call began and the newest one when it ended, with its own version.
 *
 * mbox_latest_init(l, os, buf2, size): `buf2` points to 2 * size bytes (any alignment) that outlive the slot and are
 *   not touched by anything else; init neither reads nor writes them. Uses only the seam's mutex_init (once), mutex_lock,
 *   mutex_unlock and mutex_destroy. MBOX_ARG (no seam call, *l unchanged): l, os, os->ops or buf2 NULL; size == 0 or
 *   size > MBOX_LATEST_MAX_SIZE; one of those four mutex entries NULL. MBOX_OS: mutex_init failed, *l is
 *   left uninitialised. Initially nothing is published (version 0). A zero-filled mbox_latest_t is uninitialised.
 * mbox_latest_publish(l, snap): copies `size` bytes from `snap` as the newest snapshot and bumps the version. `snap`
 *   must not overlap buf2. Never blocks on a reader and never writes outside buf2[0 .. 2*size). No effect with a
 *   NULL or uninitialised slot or a NULL snap. Single publisher only.
 * mbox_latest_read(l, seen_ver, out, ver): if the newest version is greater than `seen_ver`, copies that snapshot
 *   (`size` bytes) to `out`, stores its version in *ver (when ver is non-NULL) and returns true. Otherwise (nothing
 *   published yet, or nothing newer than seen_ver) returns false and writes neither *out nor *ver. Also false for
 *   NULL or uninitialised l, or NULL out, and after a seam failure (then *out may have been written).
 *   `out` must not overlap buf2. Reading does not consume anything: any number of readers get the same snapshot.
 * mbox_latest_destroy(l): quiescent slot only; calls mutex_destroy once, leaves *l uninitialised; no effect (and no
 *   seam call) on a NULL or uninitialised slot.
 */
#ifndef MBOX_H
#define MBOX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/ports/ports.h"
#include "lib/ds/ring/ring.h"
#include "lib/rt/ev/ev.h"

#define MBOX_MAX_LANES 8u
#define MBOX_MAX_LANE_CAP ((uint32_t)1 << 20)
#define MBOX_LATEST_MAX_SIZE ((size_t)1 << 30)

typedef struct mbox_lane_cfg_t {
    ev_t *storage;     /* cap_pow2 events of caller storage */
    uint32_t cap_pow2; /* a power of two in [1, MBOX_MAX_LANE_CAP] */
} mbox_lane_cfg_t;

typedef enum mbox_rc_t { MBOX_OK, MBOX_FULL, MBOX_CLOSED, MBOX_TIMEOUT, MBOX_ARG, MBOX_OS } mbox_rc_t;

/* Treat as opaque; use only through the functions below. A zero-filled value is an uninitialised mailbox. */
typedef struct mbox_t {
    const ports_osal_t *os_;
    ports_mutex_t mu_;
    ports_cond_t cv_;
    ring_t lane_[MBOX_MAX_LANES];
    uint32_t n_;
    bool closed_, ready_;
} mbox_t;

/* Treat as opaque. A zero-filled value is an uninitialised slot. */
typedef struct mbox_latest_t {
    const ports_osal_t *os_;
    ports_mutex_t mu_;
    unsigned char *buf_;
    size_t size_;
    uint64_t ver_, began_;
    bool ready_;
} mbox_latest_t;

mbox_rc_t mbox_init(mbox_t *m, const ports_osal_t *os, const mbox_lane_cfg_t *lanes, uint8_t n);
mbox_rc_t mbox_post(mbox_t *m, uint8_t lane, const ev_t *e);
mbox_rc_t mbox_take(mbox_t *m, uint64_t deadline_ms, ev_t *out, uint32_t max, uint32_t *n);
void mbox_close(mbox_t *m);
void mbox_destroy(mbox_t *m);

mbox_rc_t mbox_latest_init(mbox_latest_t *l, const ports_osal_t *os, void *buf2, size_t size);
void mbox_latest_publish(mbox_latest_t *l, const void *snap);
bool mbox_latest_read(mbox_latest_t *l, uint64_t seen_ver, void *out, uint64_t *ver);
void mbox_latest_destroy(mbox_latest_t *l);

#endif
