/* lib/rt/rx/rx.h: the reactor runtime of the event-reactor core. It runs one INSTANT at a time: one input event plus
 * the cascade of internal events it causes. Per event: log it, run the folds of its type, run the reactors of its
 * type. No malloc, no globals, no recursion. Not thread-safe.
 *
 * Level L3. Deps: ev, elog, rxwire, rxindex, ring. Memory: the caller's queue (qcap * 96 B), the caller's log
 * storage, index storage and scratch (only with RX_VERSIONS_BY_CONTENT), plus the rx_t itself (it holds the cascade
 * buffer of RX_CASCADE_CAP events, the emit buffer, the slice versions and the version mode; far above 512 B, so
 * keep an rx_t static). Complexity per event: O(folds + reactors subscribed to its type + emits), bounded by the
 * wiring; with RX_VERSIONS_BY_CONTENT each fold call also copies and compares its whole slice (O(slice size)), with
 * RX_VERSIONS_BY_CALL it does not.
 *
 * ---- Words ------------------------------------------------------------------------------------------------------
 * wiring    a rx_wiring_t of rxwire.h that passes rxwire_validate (that header is the contract of its fields).
 * slice     caller memory of rx_slice_t {mem, size}; slice i is written only by the fold whose `slice` is i.
 * input     an event given to rx_push / rx_push_front. internal event: an event emitted by a reactor.
 * "type row"  the ev_type_t row of the wiring whose id equals the event's h.type.
 * static order  ascending position in the wiring tables (folds ascending, reactors ascending); the order of the
 *           consumer lists of rxwire_lookup.
 *
 * ---- Queue and front lane ---------------------------------------------------------------------------------------
 * The input queue holds at most qcap events in total (both lanes together). rx_push appends to the normal lane;
 * rx_push_front appends to the front lane. Each lane is FIFO. rx_step always takes the oldest event of the front
 * lane if there is one, otherwise the oldest of the normal lane. So events pushed with rx_push_front A then B run
 * A, B, and both run before every event already in the normal lane. Internal events never use these lanes.
 * Both pushes copy the event and return true, or return false and change nothing when: rx is NULL or uninitialised,
 * e is NULL, the type of e is not a row of the wiring, or the queue holds qcap events. A pushed event may be of any
 * row type (also an internal one). The event is not modified by the push (h.seq is assigned at step time).
 *
 * ---- rx_step ----------------------------------------------------------------------------------------------------
 * Returns false and writes nothing (fx included) when rx is NULL or uninitialised or fx is NULL; the queue is then
 * unchanged. With an EMPTY queue it returns false but writes *fx as an empty result (n == 0, flags == 0): no event
 * was taken, nothing else changed. Otherwise it runs exactly one instant, returns true and writes *fx completely
 * (n, flags, and ev[0..n); the other fx->ev entries are unspecified).
 *
 * The instant processes events one at a time: first the taken input, then the cascade. PROCESSING one event e:
 *   1. LOG: unless its type row is EV_EPHEMERAL, elog_append assigns the next sequence number (first number 1)
 *      and writes it to the event's h.seq; the folds, the reactors and the effect copy below see that seq. An
 *      ephemeral event is not logged and keeps the h.seq it had. The log therefore receives every processed event
 *      (inputs and internal events alike) in PROCESSING ORDER, as the 96 bytes of the event with the assigned seq,
 *      and nothing else (events discarded by a fault below are never logged).
 *   2. FOLDS: every fold listing the type in `in`, in static order, each called once with the memory of its slice
 *      and the event. The version of that slice (see rx_version) then follows cfg->versions:
 *      RX_VERSIONS_BY_CONTENT  the slice is copied into scratch before the call and compared after it; the version
 *                              increases by one iff the first `size` bytes of the slice differ from before the call.
 *      RX_VERSIONS_BY_CALL     no copy and no compare; the version increases by one on every call, whether the
 *                              fold changed the slice or not (a version still changes whenever the slice may have).
 *   3. REACTORS: every reactor listing the type in `in`, in static order, each called once, AFTER all folds of this
 *      event have run, with: slices = an array of n_reads pointers, slices[k] pointing to the memory of slice
 *      reads[k] as it is now (const; a repeated entry gives the same pointer again), the event, and an emit buffer
 *      out with out->n == 0 and out->cap == the reactor's max_emit (0..RX_MAX_EMIT). The event pointer is valid
 *      only during the call. Reactors do not see versions; read them with rx_version.
 *   4. EMITS: the events a reactor put in `out` (out->ev[0 .. out->n), at most cap, in index order) are appended,
 *      in that order, to the CASCADE queue. A reactor of rank r therefore feeds only reactors of rank > r (the
 *      validator guarantees it for the declared emits).
 * After the input is processed, the instant takes the events of the cascade queue one by one, oldest first
 * (FIRST IN, FIRST OUT over the whole instant), and processes each the same way, until the cascade is empty; only
 * then does rx_step return, so internal events always finish before the next input is looked at. If one reactor
 * call emits several events they are appended in index order; if several reactors run for one event, in static
 * order of the reactors. Example: input A, reactor R1 emits [B, C], R2 (later) emits [D], B's reactor emits [E]:
 * the processing order is A, B, C, D, E.
 *
 * EFFECTS. An internal event (never an input) is an EFFECT when its type row is EV_DURABLE, or when no reactor lists
 * its type in `in` (a command or an output: its folds, if any, still run). When an effect is processed (step 1
 * done), a copy of it, with its seq, is appended to fx->ev. Because the cascade is FIFO, the effects are in the
 * order the events were emitted. A durable event is thus both an effect and part of the cascade (logged, folded,
 * seen by higher-rank reactors). Inputs are never effects, even when durable.
 *
 * ---- Faults (nothing is dropped silently) ------------------------------------------------------------------------
 * A fault never stops the instant: processing continues, the fault is reported in fx->flags (bit set, any number
 * of times in the instant) and what was lost is exactly as follows.
 *   RX_F_EMIT_OVERFLOW  a reactor made out->n > out->cap (it emitted more than its max_emit; rx_emit does so by
 *                       setting n to cap + 1). The first cap events of out are kept and handled as in step 4; the
 *                       rest are lost.
 *   RX_F_BAD_EMIT       a kept event of out has a type that is not in that reactor's `emits` list. That event is
 *                       discarded (not queued, not logged); the other events of out are unaffected.
 *   RX_F_CASCADE_FULL   the cascade queue already holds RX_CASCADE_CAP (32) pending events (queued and not yet
 *                       taken for processing) when one more event has to be appended. That event is discarded
 *                       whole (not logged, folded, reacted to or delivered as an effect), and so is every later
 *                       event of the same out; the events before it stay queued.
 *   RX_F_EFFECTS_FULL   an effect is processed while fx already holds RX_EFFECTS_CAP (32) effects. The event is
 *                       still logged, folded and reacted to, but its effect copy is not delivered. The first 32
 *                       effects stay, in order.
 *
 * ---- rx_init ----------------------------------------------------------------------------------------------------
 * rx_init(rx, cfg) returns true and makes rx ready: empty queue, empty cascade, every slice version 0, an empty
 * log of cfg->log_cap records (first seq 1). It does not read or write the slice memory (the caller sets the
 * initial snapshot). Re-initialising a used rx discards its queue and versions. It returns false and leaves *rx
 * unchanged (an already initialised rx keeps working) when ANY of these holds: rx or cfg is NULL; cfg->wiring is
 * NULL or rxwire_validate(wiring) != RXW_OK; cfg->n_slices != wiring->n_slices, or n_slices > RX_MAX_SLICES, or
 * (n_slices > 0 and cfg->slices is NULL), or a slice has mem == NULL or size == 0; a reactor has n_reads > RX_MAX_READS (16); cfg->queue is NULL or qcap is
 * not a power of two in [1, 65536] (0 is refused); cfg->log_storage is NULL or log_cap is not a power of two in
 * [1, ELOG_MAX_CAP]; index_storage is NULL, not 8-byte aligned, or index_cap < rxwire_index_bytes(wiring);
 * cfg->versions is neither RX_VERSIONS_BY_CONTENT nor RX_VERSIONS_BY_CALL; with RX_VERSIONS_BY_CONTENT only,
 * scratch is NULL or scratch_cap is smaller than the largest slice size (not required when n_slices == 0). With
 * RX_VERSIONS_BY_CALL, scratch and scratch_cap are ignored (NULL and 0 are fine) and scratch is not kept.
 * rx keeps the mode until it is initialised again.
 * The wiring tables, the slices array and every buffer cfg points to must outlive rx; cfg itself need not.
 * Contents of the buffers before init are irrelevant.
 *
 * ---- Uninitialised and NULL --------------------------------------------------------------------------------------
 * A zero-initialised rx_t (`rx_t r = {0};`) is uninitialised, and so is a NULL pointer: rx_push, rx_push_front and
 * rx_step return false, rx_pending and rx_version return 0, rx_log returns NULL, all without touching memory.
 */
#ifndef RX_H
#define RX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/ring/ring.h"
#include "lib/rt/elog/elog.h"
#include "lib/rt/ev/ev.h"
#include "lib/rt/rxwire/rxwire.h"
#include "lib/rt/rxindex/rxindex.h"

#define RX_CASCADE_CAP 32u /* internal events pending at once in one instant */
#define RX_EFFECTS_CAP 32u /* effects per instant */
#define RX_MAX_SLICES 64u
#define RX_MAX_READS 16u /* most slices one reactor may read */
#define RX_QCAP_MAX 65536u

#define RX_F_EMIT_OVERFLOW 0x01u
#define RX_F_BAD_EMIT 0x02u
#define RX_F_CASCADE_FULL 0x04u
#define RX_F_EFFECTS_FULL 0x08u

/* How slice versions are kept (see rx_step, step 2). BY_CONTENT (0, the default): +1 when a fold call changed the
 * slice bytes. BY_CALL: +1 on every fold call of the slice, no copy and no compare. */
typedef enum rx_versions_t { RX_VERSIONS_BY_CONTENT = 0, RX_VERSIONS_BY_CALL = 1 } rx_versions_t;

/* Caller memory of one slice (slice index = position in the array given to rx_init). */
typedef struct rx_slice_t {
    void *mem;
    size_t size;
} rx_slice_t;

typedef struct rx_config_t {
    const rx_wiring_t *wiring;
    const rx_slice_t *slices; /* wiring->n_slices entries */
    uint8_t n_slices;
    ev_t *queue; /* qcap events */
    uint32_t qcap;
    ev_t *log_storage; /* log_cap events, for the elog */
    uint32_t log_cap;
    void *index_storage; /* 8-aligned, >= rxwire_index_bytes(wiring) */
    size_t index_cap;
    void *scratch; /* >= the largest slice size; ignored with RX_VERSIONS_BY_CALL */
    size_t scratch_cap;
    rx_versions_t versions; /* RX_VERSIONS_BY_CONTENT is 0, so a zero-filled config keeps the old behaviour */
} rx_config_t;

/* The result of one instant: effects in emission order and the fault flags. */
typedef struct rx_effects_t {
    ev_t ev[RX_EFFECTS_CAP];
    uint8_t n;
    uint8_t flags;
} rx_effects_t;

/* Treat as opaque; use only through the functions below. */
typedef struct rx_t {
    const rx_wiring_t *w_;
    const rx_slice_t *sl_;
    rx_index_t ix_;
    ev_t *q_;
    void *scratch_;
    elog_t log_;
    ev_t casc_[RX_CASCADE_CAP];
    ev_t cur_;
    ev_t emit_[RX_MAX_EMIT];
    const void *rd_[RX_MAX_READS];
    uint32_t qmask_, qhead_, qlen_, nfront_;
    uint32_t ver_[RX_MAX_SLICES];
    uint8_t chead_, clen_;
    rx_versions_t versions_;
    bool ok_;
} rx_t;

/* Initialises rx; see "rx_init" above. */
bool rx_init(rx_t *rx, const rx_config_t *cfg);

/* Queue an input event: normal lane / front lane. See "Queue and front lane". */
bool rx_push(rx_t *rx, const ev_t *e);
bool rx_push_front(rx_t *rx, const ev_t *e);

/* Run one instant. See "rx_step". */
bool rx_step(rx_t *rx, rx_effects_t *fx);

/* Appends a copy of *e to out if out->n < out->cap and returns true. Otherwise returns false, writes no event and
 * sets out->n to cap + 1 (the overflow mark; it stays so). false too for NULL out or e (nothing changes). */
bool rx_emit(rx_emit_t *out, const ev_t *e);

/* Number of input events queued (both lanes); 0 for NULL / uninitialised. */
uint32_t rx_pending(const rx_t *rx);

/* Version of slice i: 0 after init, then +1 (mod 2^32) per fold call of slice i that changed the slice bytes
 * (RX_VERSIONS_BY_CONTENT) or per fold call of slice i (RX_VERSIONS_BY_CALL); 0 for NULL / uninitialised rx or
 * i >= n_slices. */
uint32_t rx_version(const rx_t *rx, uint8_t slice);

/* The log (every processed event, see rx_step); NULL for NULL / uninitialised rx. Read-only. */
const elog_t *rx_log(const rx_t *rx);

#endif
