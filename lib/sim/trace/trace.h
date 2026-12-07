/* lib/sim/trace/trace.h: canonical JSON-lines traces and a rolling hash, for replay comparison and the
 * deterministic-simulation identity check (two runs with the same seed give byte-identical traces and equal hashes).
 * Level L3. Deps: //lib/fmt/jw:jw (escaping), //lib/rt/ev:ev (event envelope and type table), //lib/base/core:core.
 * No allocation, no mutable static data, no recursion. Cost O(bytes written). Memory: sizeof(trace_t) <= 64 bytes plus
 * the caller's line buffer and sink. Not thread-safe.
 *
 * ---- Records. Every record is ONE line: a compact JSON object (no spaces) followed by a single '\n' (LF; never CRLF).
 * The key order is fixed, integers are decimal without sign padding, strings are escaped by jw's rules (`"` -> \" ,
 * `\` -> \\ , every byte < 0x20 -> \u00xx in lower case hex, everything else, '/' and valid UTF-8 included, verbatim).
 * `ms` is the `mono_ms` ARGUMENT of the call (the event's own header mono_ms is NOT written).
 *   event : {"k":"ev","ms":<ms>,"seq":<seq>,"type":"<name>","ver":<ver>,"flags":<flags>,"corr":<corr>,"p":"<hex>"}
 *           seq, ver, flags, corr come from e->h; <name> is the `name` of the row of `types` whose id == e->h.type;
 *           <hex> is the payload, the first row.payload bytes of e->p.b (NOT 72), two LOWER case hex digits per byte,
 *           so "" for a zero-size payload.
 *   effect: {"k":"fx","ms":<ms>,"kind":"<kind>","detail":"<detail>"}
 *   view  : {"k":"vw","ms":<ms>,"s":<snapshot>}   <snapshot> is written VERBATIM (it is not re-escaped or reformatted).
 *           Its JSON validity is NOT checked (garbage in, garbage out), but a snapshot that is empty or holds any byte
 *           < 0x20 (so it could break the one-line rule) is rejected.
 * Every record kind is built whole in the line buffer first and handed to the sink in exactly ONE call
 * `write(ctx, line, n)` with the whole line including its '\n' (n >= 1); the sink returns true iff it accepted all n bytes.
 * A line of L bytes (including the '\n') fits iff L + 1 <= cap (one byte of the buffer is reserved).
 *
 * ---- Hash. FNV-1a, 64 bit (offset basis 0xcbf29ce484222325, prime 0x100000001b3; per byte: h ^= byte; h *= prime) over
 * every byte the sink accepted, newlines included, in order. A freshly initialised trace has hash 0xcbf29ce484222325.
 * trace_lines counts the lines the sink accepted.
 *
 * ---- Failure.
 *  - Argument or content error (NULL t, e, types or a non-empty string with a NULL pointer, a zero-length or NULL-tab
 *    `types`, an event whose type id is not in `types` or whose e->h.ver differs from that row's ver, or whose matching row has
 *    payload > EV_PAYLOAD_BYTES or a NULL name, a string that is not valid UTF-8 (kind, detail or type name), a rejected snapshot,
 *    a line that does not fit the buffer): the call
 *    returns false, the sink is NOT called, hash and line count are unchanged, and the trace stays usable (NOT sticky).
 *  - The sink returns false: the call returns false and the trace is STICKY-failed: no byte of that line counts, the
 *    hash and line count stay at their values from just before it (trace_hash keeps reporting that hash), and every
 *    later record call returns false without calling the sink. Only a successful trace_init revives the trace.
 *  - A trace_t that is all-zero bytes, or whose last trace_init failed, is "not ready": every record call returns false,
 *    trace_hash and trace_lines return 0. trace_hash(NULL) and trace_lines(NULL) are 0.
 */
#ifndef LIB_SIM_TRACE_TRACE_H
#define LIB_SIM_TRACE_TRACE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/ev/ev.h"

typedef struct trace_sink_t {
    bool (*write)(void *ctx, const void *p, size_t n);
    void *ctx;
} trace_sink_t;

/* The type table used to name events: tab[0..n). Not checked for validity beyond what a lookup needs; the first row
 * whose id equals the event's type id is used. */
typedef struct trace_types_t {
    const ev_type_t *tab;
    size_t n;
} trace_types_t;

/* Treat as opaque. */
typedef struct trace_t {
    trace_sink_t sink_;
    char *buf_;
    size_t cap_;
    uint64_t hash_;
    uint64_t lines_;
    uint32_t state_; /* 0 not ready, 1 ready, 2 failed */
} trace_t;

_Static_assert(sizeof(trace_t) <= 64, "trace state is at most 64 bytes");

/* Starts a trace writing to `sink`, using line_buf[0..cap) as the line scratch. Resets hash, line count and any
 * failure; does not call the sink. Returns false if t is NULL, sink.write is NULL (sink.ctx may be NULL), line_buf is
 * NULL or cap == 0; then, if t is non-NULL, it is left "not ready". cap == 1 is valid (but no line fits). */
bool trace_init(trace_t *t, trace_sink_t sink, void *line_buf, size_t cap);

/* Writes an event record (see above). `types` names the event: see "Failure" for the rejected cases. */
bool trace_event(trace_t *t, uint64_t mono_ms, const ev_t *e, const trace_types_t *types);

/* Writes an effect record. A string with len 0 is empty whatever its pointer is. */
bool trace_effect(trace_t *t, uint64_t mono_ms, core_str_t kind, core_str_t detail);

/* Writes a view record with the snapshot verbatim. */
bool trace_view(trace_t *t, uint64_t mono_ms, core_str_t snapshot_json);

/* The rolling hash and the number of lines written (see above). */
uint64_t trace_hash(const trace_t *t);
uint64_t trace_lines(const trace_t *t);

/* Compares two trace texts byte by byte. Lines are separated by '\n' only ('\r' is an ordinary byte, so CRLF versus LF
 * differs at the '\r'). Returns false if the texts are identical (same length and bytes, two empty texts included);
 * outputs are then untouched. Otherwise returns true, sets *line to the 1-based number of the line holding the first
 * difference and *byte to the 0-based offset, from the start of the text, of the first position where the texts differ.
 * When one text is a proper prefix of the other, that position is the length of the shorter one, and the line is the
 * number of '\n' in the shorter text plus 1 (so a missing line after a complete one is line n + 1, offset len).
 * `line` and `byte` may each be NULL (that output is skipped). A text with a NULL pointer and len > 0 is invalid:
 * false is returned and the outputs are untouched (the caller cannot tell it from "identical"). A text with len 0 is
 * empty whatever its pointer is. */
bool trace_first_diff(core_str_t a, core_str_t b, uint64_t *line, uint64_t *byte);

#endif
