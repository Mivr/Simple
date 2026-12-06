/* lib/rt/rxwire/rxwire.h: the static wiring table of the event-reactor core, its one-shot validator and the
 * well-formedness test it shares with the dispatch index (lib/rt/rxindex). No malloc, no globals, no recursion; never calls a `fn`.
 *
 * Model. A wiring lists the event types (the ev_type_t table of ev.h), the folds (one per slice) and the reactors.
 * A fold writes slice `slice` and consumes the types in `in`. A reactor consumes the types in `in`, reads the slices
 * in `reads`, may emit the types in `emits` (at most `max_emit` events per consumed event) and has a `rank`.
 * A type is INTERNAL when at least one reactor lists it in `emits`, otherwise it is EXTERNAL (an input). A type is
 * CONSUMED when at least one fold or reactor lists it in `in`. A type id appearing twice in one `in`, `emits` or
 * `reads` list is allowed and means the same as once. An empty list is `n == 0` with any pointer (NULL included).
 * Indices below are positions: type rows are 0..n_types-1, folds 0..n_folds-1, reactors 0..n_reactors-1.
 *
 * Level L3. Deps: ev (types only). Not thread-safe.
 *
 * Constants (fixed here, not taken from the wiring):
 *   RX_MAX_EMIT   8   capacity of the reactor emit buffer rx_emit_t (events per reactor call).
 *   RX_QUEUE_CAP  32  capacity of the event queue of one instant, in events.
 *   RXW_MAX_TYPES 320 most rows in a type table (so the validator can keep per-type scratch on the stack: one
 *                     byte per row, 320 bytes, holding dep(t) - 1, which is at most 255 because every edge of a
 *                     chain is a distinct reactor and n_reactors is a uint8_t).
 *
 * ---- rxwire_validate -------------------------------------------------------------------------------------------
 * Returns RXW_OK or the FIRST error in this fixed check order (each check is complete before the next one starts):
 *   1. RXW_ARG            the wiring is not well formed (see "Well formed" below).
 *   2. RXW_UNKNOWN_CLASS  a type row whose `cls` is not EV_DURABLE, EV_SESSION or EV_EPHEMERAL (first row).
 *   3. RXW_UNDECLARED_TYPE a type id in any fold `in`, reactor `in` or reactor `emits` that is not the `id` of a row.
 *                         Scan order: folds ascending (their `in` in list order), then reactors ascending (`in`, then
 *                         `emits`, each in list order).
 *   4. RXW_SLICE_TWO_FOLDS two folds with the same `slice` (scan folds ascending; the first fold whose slice an
 *                         earlier fold already has is the culprit).
 *   5. RXW_UNREAD_SLICE   a reactor `reads` entry s with s >= n_slices, or with no fold whose `slice` is s
 *                         (reactors ascending, `reads` in list order).
 *   6. RXW_EMIT_BOUND     a reactor with max_emit > RX_MAX_EMIT (first reactor). max_emit == 0 is allowed.
 *   7. RXW_RANK_CYCLE     a reactor E that lists type t in `emits` and a reactor C (C may equal E) that lists t in `in`
 *                         with C.rank <= E.rank. Scan order: E ascending, E's `emits` in list order, C ascending.
 *                         (Folds have no rank and may consume any type.)
 *   8. RXW_NO_CONSUMER    a type listed in some reactor's `emits` that no fold and no reactor lists in `in`
 *                         (reactors ascending, `emits` in list order). External types need no consumer.
 *   9. RXW_QUEUE_BOUND    the worst-case cascade depth (below) is greater than RX_QUEUE_CAP.
 *
 * Cascade depth. Let edge t -> u exist when some reactor lists t in `in` and u in `emits` (whatever its max_emit).
 * By check 7 every edge raises the rank, so the graph is acyclic. dep(t) = 1 + max(dep(u) over edges t -> u), with the
 * max over an empty set being 0; so dep(t) is the number of events on the longest chain that starts with an event of
 * type t. The depth is the maximum of dep(t) over all rows of the type table (0 for an empty table). A depth equal to
 * RX_QUEUE_CAP is accepted, RX_QUEUE_CAP + 1 is RXW_QUEUE_BOUND. The widest fan-out is the maximum max_emit over all
 * reactors (0 if none).
 *
 * Report. `rep` may be NULL. Otherwise it is fully written on every call (even for RXW_ARG): every uint16_t field
 * starts as RXW_NONE and `depth` as 0, then:
 *   err      the returned code.
 *   RXW_UNKNOWN_CLASS    type = the row's id.
 *   RXW_UNDECLARED_TYPE  type = the undeclared id; fold = the fold index, or reactor = the reactor index (the other
 *                        stays RXW_NONE).
 *   RXW_SLICE_TWO_FOLDS  slice = the slice; fold = the later fold; other = the earlier (lowest) fold with that slice.
 *   RXW_UNREAD_SLICE     reactor = the reactor index; slice = the offending `reads` value.
 *   RXW_EMIT_BOUND       reactor = the reactor index; fanout = its max_emit.
 *   RXW_RANK_CYCLE       type = t; other = the emitting reactor E; reactor = the consuming reactor C.
 *   RXW_NO_CONSUMER      type = the emitted type; reactor = the emitting reactor.
 *   RXW_QUEUE_BOUND      type = the id of the first row (table order) whose dep equals the depth; depth = the depth.
 *   RXW_OK               depth = the depth; fanout = the widest fan-out.
 *   RXW_ARG              nothing else is set.
 *
 * Well formed (otherwise RXW_ARG, from both rxwire_validate and rxwire_index of lib/rt/rxindex): w non-NULL; n_types <= RXW_MAX_TYPES; n_types > 0 implies
 * types non-NULL; likewise folds/n_folds and reactors/n_reactors; every type row has a non-zero id and ids are unique
 * (name, ver, payload and rank of a row are not looked at); every fold and reactor has non-NULL `fn` and `name`; every
 * list with n > 0 has a non-NULL pointer (fold in; reactor in, reads, emits); every fold `slice` < n_slices. An empty
 * wiring (all counts 0) is well formed and valid. The wiring is never modified; `fn` is never called.
 * Complexity: the unique-id check is O(T^2) (at most 51,040 id comparisons at 320 rows); validate O(T*(F+R)) time
 * beyond it, bounded stack (no caller scratch); index O(T+F+R)-class work (see rxindex.h).
 *
 */
#ifndef RXWIRE_H
#define RXWIRE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/ev/ev.h"

#define RX_MAX_EMIT 8u
#define RX_QUEUE_CAP 32u
#define RXW_MAX_TYPES 320u
#define RXW_NONE 0xFFFFu

/* The reactor emit buffer: `ev` has room for `cap` events; `n` of them are filled. */
typedef struct rx_emit_t {
    ev_t *ev;
    uint8_t n;
    uint8_t cap;
} rx_emit_t;

typedef void (*rx_fold_fn)(void *slice, const ev_t *e);
typedef void (*rx_react_fn)(const void *const *slices, const ev_t *e, rx_emit_t *out);

typedef struct rx_fold_desc_t {
    uint8_t slice;
    const uint16_t *in;
    uint8_t n_in;
    rx_fold_fn fn;
    const char *name;
} rx_fold_desc_t;

typedef struct rx_reactor_desc_t {
    const uint16_t *in;
    uint8_t n_in;
    const uint8_t *reads;
    uint8_t n_reads;
    const uint16_t *emits;
    uint8_t n_emits;
    uint8_t max_emit;
    uint8_t rank;
    rx_react_fn fn;
    const char *name;
} rx_reactor_desc_t;

typedef struct rx_wiring_t {
    const ev_type_t *types;
    uint16_t n_types;
    const rx_fold_desc_t *folds;
    uint8_t n_folds;
    const rx_reactor_desc_t *reactors;
    uint8_t n_reactors;
    uint8_t n_slices;
} rx_wiring_t;

typedef enum rxwire_err_t {
    RXW_OK = 0,
    RXW_UNDECLARED_TYPE,
    RXW_RANK_CYCLE,
    RXW_SLICE_TWO_FOLDS,
    RXW_UNREAD_SLICE,
    RXW_EMIT_BOUND,
    RXW_QUEUE_BOUND,
    RXW_NO_CONSUMER,
    RXW_UNKNOWN_CLASS,
    RXW_ARG
} rxwire_err_t;

typedef struct rxwire_report_t {
    rxwire_err_t err;
    uint16_t type;
    uint16_t fold;
    uint16_t reactor;
    uint16_t other;
    uint16_t slice;
    uint16_t depth;
    uint16_t fanout;
} rxwire_report_t;

/* First error of the fixed check order, or RXW_OK. See the contract above. */
rxwire_err_t rxwire_validate(const rx_wiring_t *w, rxwire_report_t *rep);

/* True iff w is well formed (see above); the test behind RXW_ARG, shared with rxwire_index. */
bool rxwire_well_formed(const rx_wiring_t *w);

#endif
