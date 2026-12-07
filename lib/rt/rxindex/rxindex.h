/* lib/rt/rxindex/rxindex.h: the per-type dispatch index of a wiring (split from rxwire). No malloc, no globals,
 * no recursion; the index never calls a `fn`. The wiring types and the "Well formed" rules are in lib/rt/rxwire/rxwire.h.
 *
 * Level L3. Deps: rxwire (types, well-formedness), ev (types only). Not thread-safe.
 *
 * ---- rxwire_index ----------------------------------------------------------------------------------------------
 * Builds, per type id, the folds and reactors that consume it. It needs a well formed wiring (RXW_ARG conditions
 * above) but NOT a valid one: ids that are not rows of the type table are simply not indexed.
 * Storage contract: rxwire_index_bytes(w) is 0 if w is not well formed, otherwise EXACTLY
 *     round_up_8(16 + 10 * n_types + 2 * E),  E = (sum over folds of n_in) + (sum over reactors of n_in),
 * counting repeated ids and ids that are not rows (it looks only at the first n entries of every list and table). That
 * is a 16-byte header, 5 uint16 per type (id, fold start and count, reactor start and count) and at most E uint16 ids.
 * With RXW_MAX_TYPES (256) rows that is at most round_up_8(2576 + 2 * E) bytes.
 * rxwire_index(w, storage, cap, out) needs `storage` non-NULL and 8-byte aligned and cap >= rxwire_index_bytes(w);
 * it writes only into storage[0, rxwire_index_bytes(w)) and fills *out. The index keeps pointers into
 * `storage` and into nothing else: it stays valid while `storage` is kept, even if the wiring tables are dropped.
 * On any failure (false) neither storage nor *out is modified.
 * Lookup. rxwire_lookup(ix, type, out) returns true and fills *out when `type` is the id of a row; the fold ids are
 * the indices of the folds listing `type` in `in`, ascending, each once, and the reactor ids the same for reactors
 * (n_* may be 0, then the pointers must not be dereferenced). For an unknown id (including 0) or NULL arguments it
 * returns false and, if out is non-NULL, sets *out to all zero. The arrays stay valid as long as the storage does
 * and must not be written. Neither call looks at `fn`.
 */
#ifndef RXINDEX_H
#define RXINDEX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/rxwire/rxwire.h"

/* The dispatch index: sealed, filled by rxwire_index. */
typedef struct rx_index_t {
    const void *base_;
} rx_index_t;

typedef struct rx_consumers_t {
    const uint16_t *folds;
    uint16_t n_folds;
    const uint16_t *reactors;
    uint16_t n_reactors;
} rx_consumers_t;

/* Exact index size in bytes for w (0 if w is not well formed). */
size_t rxwire_index_bytes(const rx_wiring_t *w);

/* Builds the index into caller storage. false on a not well formed wiring, NULL/misaligned storage or cap too small. */
bool rxwire_index(const rx_wiring_t *w, void *storage, size_t cap, rx_index_t *out);

/* The consumers of `type`; false for an unknown id. See the contract above. */
bool rxwire_lookup(const rx_index_t *ix, uint16_t type, rx_consumers_t *out);

#endif
