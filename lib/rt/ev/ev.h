/* lib/rt/ev/ev.h: the event envelope and the event type registry. No malloc, no globals, no recursion.
 *
 * Every input, output and command is one fixed 96-byte record, `ev_t`: a 24-byte header and a 72-byte payload area.
 * A const table of `ev_type_t` rows names each event type (id, version, class, rank, payload size). Payloads are
 * copied in and out by ev_put and ev_get, which check the type id, the version and the exact size. Large data never
 * travels inside an event; it travels as a blob handle carried in a small payload.
 *
 * Level L3. No dependencies (std headers only). Not thread-safe (an event is a plain value; copy it with `=` or
 * memcpy). Memory: 96 bytes per event; the type table is const data owned by the caller. Complexity: ev_put and ev_get
 * are O(payload) (at most 72 bytes); ev_table_check is O(n^2) in the table length, meant to run once at startup.
 *
 * Layout (promised; it is part of the memory budget and of the log format):
 *   offset  0: type    uint16_t   the type id        offset  8: seq      uint64_t   caller-owned
 *   offset  2: ver     uint8_t    the type version   offset 16: mono_ms  uint64_t   caller-owned
 *   offset  3: flags   uint8_t    caller-owned       offset 24: payload  72 bytes (8-byte aligned)
 *   offset  4: corr    uint32_t   caller-owned       sizeof(ev_hdr_t) == 24, sizeof(ev_t) == 96
 *
 * Type ids. Id 0 is reserved ("no event"); a type row with id 0 is never valid: ev_table_check rejects it and
 * ev_put / ev_get fail on it. The meaning of `cls` (ev_class_t) and `rank` is the caller's business; this module
 * only requires `cls` to be one of the three classes in a checked table and stores neither in the event.
 *
 * ev_put. On success it writes the WHOLE record, so two equal puts give byte-identical events whatever the
 * storage held before: `type` = t->id, `ver` = t->ver, the payload bytes [0, n) copied from `payload`, payload bytes
 * [n, 72) set to 0, and the caller-owned header fields `flags`, `corr`, `seq` and `mono_ms` set to 0. The caller
 * sets those four fields AFTER the put (ev_put never reads them). On failure `*e` is left untouched.
 *
 * ev_get. Succeeds only when `e->h.type == t->id`, `e->h.ver == t->ver` and `n == t->payload`; it then copies
 * the first n payload bytes to `out` and touches nothing else (`*e` is never modified, header fields flags, corr, seq
 * and mono_ms are not checked). On failure `out` is left untouched.
 *
 * Failure (both calls return false; nothing is written): a NULL `e`, `t`, or (with n > 0) `payload` / `out`;
 * t->id == 0; t->payload > EV_PAYLOAD_BYTES; n != t->payload; for ev_get, a type or version mismatch.
 * A zero-size payload (t->payload == 0, n == 0) is valid and `payload` / `out` may then be NULL (or anything:
 * they are not read or written). ev_put and ev_get do not look at t->cls, t->rank or t->name.
 */
#ifndef EV_H
#define EV_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define EV_PAYLOAD_BYTES 72u

typedef enum ev_class_t { EV_DURABLE = 1, EV_SESSION = 2, EV_EPHEMERAL = 3 } ev_class_t;

typedef struct ev_hdr_t {
    uint16_t type;
    uint8_t ver;
    uint8_t flags;
    uint32_t corr;
    uint64_t seq;
    uint64_t mono_ms;
} ev_hdr_t; /* 24 bytes */

typedef struct ev_t {
    ev_hdr_t h;
    union {
        uint8_t b[EV_PAYLOAD_BYTES];
        uint64_t align_;
    } p;
} ev_t; /* 96 bytes */

typedef struct ev_type_t {
    uint16_t id;      /* non-zero, unique in a table */
    uint8_t ver;      /* payload layout version */
    uint8_t cls;      /* an ev_class_t value */
    uint8_t rank;     /* caller-defined ordering hint; any value */
    uint16_t payload; /* payload size in bytes, 0..EV_PAYLOAD_BYTES */
    const char *name; /* non-NULL, non-empty, unique in a table */
} ev_type_t;

_Static_assert(sizeof(ev_hdr_t) == 24, "event header size is part of the log format");
_Static_assert(sizeof(ev_t) == 96, "event record size is part of the memory budget");
_Static_assert(offsetof(ev_t, p) == 24, "payload offset is part of the log format");

/* Builds an event of type `t` from `payload` (exactly t->payload bytes; n must equal t->payload). See the contract above. */
bool ev_put(ev_t *e, const ev_type_t *t, const void *payload, size_t n);

/* Copies the payload of `e` to `out` when `e` is of type `t` (id and version) and n == t->payload. See above. */
bool ev_get(const ev_t *e, const ev_type_t *t, void *out, size_t n);

/* True iff tab[0..n) is a valid type table: tab non-NULL and n >= 1; every id non-zero and unique; every payload
 * <= EV_PAYLOAD_BYTES; every cls in {EV_DURABLE, EV_SESSION, EV_EPHEMERAL}; every name non-NULL, non-empty and
 * unique (compared by content). ver and rank are unconstrained (version 0 is allowed). The table is not modified. */
bool ev_table_check(const ev_type_t *tab, size_t n);

#endif
