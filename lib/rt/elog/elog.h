/* lib/rt/elog/elog.h: the in-RAM event log: an append-only ring of ev_t records over caller storage. No malloc, no
 * globals, no recursion.
 *
 * The log assigns the sequence number of every event it keeps, holds the most recent `cap` of them (appending to a
 * full log overwrites the oldest), counts overwrites per event class, iterates from a given sequence number and
 * hashes a range of sequence numbers (FNV-1a 64 over the record bytes) so two runs can be compared for equal traces.
 *
 * Level L3. Dependencies: //lib/rt/ev:ev (ev_t, ev_type_t), //lib/ds/ring:ring (storage). Not thread-safe.
 * Memory: the caller's `storage` of cap * 96 bytes plus the elog_t itself (about 48 bytes plus the counters; its
 * exact size is unspecified). Complexity: init, append, since, next, dropped and the accessors are O(1); hash is
 * O(k) in the number of records hashed.
 *
 * Sequence numbers. The first event kept gets the `first_seq` given at init, the next one first_seq + 1, and so on
 * without gaps: ephemeral events and failed appends consume no number. Valid numbers are [1, UINT64_MAX - 1]; 0 is
 * reserved to mean "none / not appended", so first_seq must be in that range. UINT64_MAX is never assigned: when
 * the next number would be UINT64_MAX the sequence space is exhausted and every further append fails (returns 0,
 * changes nothing). The exhaustion makes `end` (below) always representable.
 *
 * Retained window. At any time the log holds the records with sequence numbers [oldest, end), a contiguous run of
 * length min(appended, cap): `end` is the number the next append will get, `oldest` is end - len. An empty log has
 * oldest == end (== first_seq right after init). A record is "evicted" once an append has overwritten it.
 *
 * Classes. The class of an event is taken from its type row `t` passed to elog_append (t->cls), never from the
 * event. Only EV_DURABLE and EV_SESSION events are kept. An EV_EPHEMERAL event is never appended: elog_append
 * returns 0, writes nothing, consumes no sequence number and counts no drop. Any other t->cls value is invalid.
 *
 * Drops. A "drop" is an append that overwrote the oldest record because the log was full. It is charged to the
 * class of the event being appended (the record that is lost is not classified: the log keeps only ev_t bytes).
 * So elog_dropped(l, EV_DURABLE) counts the durable appends that evicted something. The counters start at 0 at init
 * and only grow.
 *
 * Records. A record is the 96 bytes of the event exactly as the caller passed them to elog_append, except that
 * h.seq has been set to the assigned number: elog_append writes that number into the caller's event and stores a
 * byte-for-byte copy. Nothing else is changed (flags, corr, mono_ms and every payload byte are kept as given).
 *
 * Hash. elog_hash(l, from, to) is the 64-bit FNV-1a hash (offset basis 0xCBF29CE484222325, prime 0x100000001B3,
 * each byte xor-ed in and then multiplied, arithmetic modulo 2^64) of the byte stream made by concatenating the 96
 * bytes of every record with sequence number in [from, to), in increasing sequence order, with no separators.
 * Records are hashed as stored in memory (little-endian hosts are the only ones supported). The hash of an empty
 * range is the offset basis itself. See the function for the error value.
 *
 * Zero-initialisation (`elog_t l = {0};`) gives an uninitialised log, and so does a NULL log pointer: every
 * operation on one reports failure (false, NULL, 0) without touching memory. Every function is total: no argument
 * value makes it read or write outside the objects the caller passed.
 *
 * Storage. `storage` is a caller array of cap ev_t that outlives the log; its contents before init are irrelevant
 * and init neither reads nor writes it. A failed call (false/NULL/0 results documented below) changes neither the
 * log nor the storage nor the caller's event. The event passed to elog_append must not point into the log's storage.
 */
#ifndef ELOG_H
#define ELOG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/ring/ring.h"
#include "lib/rt/ev/ev.h"

/* Valid capacities: the powers of two in [1, ELOG_MAX_CAP]. */
#define ELOG_MAX_CAP ((uint32_t)1 << 20)

/* Treat as opaque; use only through the functions below. */
typedef struct elog_t {
    ring_t r_;
    uint64_t next_seq_, dropped_[4];
} elog_t;

/* An iterator over the retained records from a sequence number up to the end the log had when elog_since was
 * called. Treat as opaque. It stays valid only while the log is not appended to or re-initialised: using it after
 * an elog_append or elog_init on its log is a caller error (not detected; the result is unspecified, but no
 * memory outside the log's storage is touched). Pointers it returned likewise stay valid until the next append. */
typedef struct elog_it_t {
    const elog_t *l_;
    uint64_t seq_, end_;
} elog_it_t;

/* Initialises `l` over `storage` as an empty log of `cap_pow2` records whose first appended event will get
 * sequence number `first_seq`. Afterwards elog_len == 0, elog_cap == cap_pow2, elog_oldest == elog_end == first_seq
 * and every drop counter is 0. Valid arguments: `l` and `storage` non-NULL; `cap_pow2` a power of two in
 * [1, ELOG_MAX_CAP]; `first_seq` in [1, UINT64_MAX - 1]. Returns true on success. Returns false and leaves `*l`
 * unchanged when any argument is invalid (the storage is never touched). Re-initialising a used log discards its
 * contents, counters and sequence numbers. */
bool elog_init(elog_t *l, ev_t *storage, uint32_t cap_pow2, uint64_t first_seq);

/* Appends the event `e` of type `t` and returns the sequence number assigned to it, after writing it to e->h.seq.
 * A full log overwrites its oldest record (the length stays elog_cap, oldest advances by one) and counts one drop
 * for the class t->cls. Returns 0, and changes nothing (the log, the counters, `*e`), when: `l` is NULL or
 * uninitialised; `e` or `t` is NULL; t->cls is not one of EV_DURABLE, EV_SESSION, EV_EPHEMERAL; t->cls is
 * EV_EPHEMERAL (the event is deliberately not logged); or the sequence space is exhausted (see above). The event's
 * type id and the type row are not compared: `t` is used for its class only. */
uint64_t elog_append(elog_t *l, ev_t *e, const ev_type_t *t);

/* Starts an iterator at sequence number `seq`. True iff oldest <= seq <= end: `seq == oldest` begins at the
 * oldest retained record, `seq == end` (one past the newest; on an empty log the only valid value) gives an
 * iterator that is immediately finished. False when seq < oldest (evicted, or 0), when
 * seq > end (not yet appended), when `l` is uninitialised, or when `l` or `it` is NULL; `*it` is then not
 * written. */
bool elog_since(const elog_t *l, uint64_t seq, elog_it_t *it);

/* Returns the next record of the iterator and advances it: the records with sequence numbers seq, seq + 1, ...,
 * end - 1 (end as of the elog_since call), each exactly once, in order, then NULL for ever after. The pointer
 * addresses 96 readable bytes inside the log's storage; do not write through it. NULL for a NULL or zero-initialised
 * iterator. */
const ev_t *elog_next(elog_it_t *it);

/* FNV-1a 64 over the records with sequence numbers in [from, to) (see "Hash" above). An empty range (from >= to)
 * on an initialised log gives the offset basis 0xCBF29CE484222325, whatever from and to are. Otherwise every
 * record of the range must be retained (oldest <= from and to <= end): if part of the range is evicted or not yet
 * appended, or `l` is NULL or uninitialised, the result is 0 (the error value; a real hash is 0 with probability
 * 2^-64 only, and no tested input gives it). */
uint64_t elog_hash(const elog_t *l, uint64_t from, uint64_t to);

/* Number of drops charged to class `cls` (EV_DURABLE or EV_SESSION). 0 for EV_EPHEMERAL (never appended), for any
 * other value, and for a NULL or uninitialised log. */
uint64_t elog_dropped(const elog_t *l, uint8_t cls);

/* Records currently held, in [0, elog_cap]. 0 for a NULL or uninitialised log. */
uint32_t elog_len(const elog_t *l);

/* The capacity given at init. 0 for a NULL or uninitialised log. */
uint32_t elog_cap(const elog_t *l);

/* The sequence number of the oldest retained record; on an empty log, the same as elog_end. 0 for a NULL or
 * uninitialised log. */
uint64_t elog_oldest(const elog_t *l);

/* One past the newest sequence number: the number the next successful append will get (UINT64_MAX once the
 * sequence space is exhausted). 0 for a NULL or uninitialised log. */
uint64_t elog_end(const elog_t *l);

#endif
