# Wave 5, phase 1: the event runtime

*2026-12-02 · status: design for review · binds: [plan/wave5.md](../wave5.md) sections 2, 3, 4 and 6,
[docs/architecture.md](../../docs/architecture.md), [plan/gate-events.md](../gate-events.md)*

This file designs the runtime of phase 1: the contract header, the catalog form and its lock, the sequencer
with scopes and systems, the raw event file, recovery, verification replay and the interim checks. It ends
with the split into tasks. Nothing here is implemented.

The new runtime lives next to the old one. No existing module changes in phase 1; `systems/club` keeps
running on `lib/rt/rx` and `lib/rt/dlog` until phase 6.

## 0. The shape in one page

```
host (one thread, phase 1)
├── plan            wiring compiled once at start: kind -> handlers, selectors, routes; views; selector states
├── per system      inbox (driver inputs, bytes)  ·  link cursor (reads routed events from the synced file)
├── group area      steps of any system are built here in place, as file records, one after another
└── raw event file  header · groups of records, each group closed by a COMMIT record · one append_sync per group

one step of system S, input I
  write I as a record at the end of the group area             seq = next, cause = 0, time = wall now
  for each record R from I to the end of the area (FIFO = seq order):
      for each module subscribed to R.kind (static order):     handler sees every selector as of R.seq - 1
          handler reserves and commits new records at the end  seq at commit, cause = R.seq, same time
      fold R into every selector that takes R.kind
  the step is complete when no record is left unprocessed

after the group: append_sync(group + COMMIT)  ->  deliver outlets  ->  links may read the new records
```

## 1. Decisions

"Settles" names the rule of the design or the frame that the decision fixes; "new" is a point the design did
not raise.

| # | Decision | Reason | Settles |
|---|---|---|---|
| 1 | A handler sees every selector as of the event before the one it handles. For each event the runtime runs its handlers first, then folds it. | A handler is `decide(state, event)`; recovery folds and replay re-runs without a special case. | architecture §5 "reads are consistent" (proposed), §15.2 last point |
| 2 | A selector belongs to the module that owns its state and is declared in that module's descriptor. Other modules read it only inside the same subsystem; another subsystem's state is reached by folding its external events. | One owner per state; the border stays visible in declarations. | architecture §16 question 7; gate-events §8 question 2 |
| 3 | No selector lags. Every fold of an event runs before the next handler. | Consistency first; nothing measured asks for lag. | architecture §16 question 8 |
| 4 | `kind` is `scope × 4096 + index`. Scope 0 is the runtime's own catalog, scopes 1 to 5 are the subsystems of the system, scope 15 is the system's foreign catalog. | One queue per system needs one kind space; the index is stable because catalogs only grow. | architecture §6.2 "16-bit catalog index" (proposed) |
| 5 | Each system has a foreign catalog: an append-only list of other systems' external entries that it emits or consumes, with its own lock file. | A cross-system event is stored in both streams, each under its own system's numbering. | new |
| 6 | One physical queue per system, and it is the group area itself: the records of the step in progress are processed in place, oldest first. | No copy; processing order equals sequence order. | architecture §7 (proposed) |
| 7 | Sequence numbers are per system and start at 1. The input gets its number when the step starts; an emitted event gets its number at `ev_commit`. | An abandoned reservation uses no number; file order equals sequence order. | new |
| 8 | `time_us` is the wall clock read once when a step starts: `sec × 1,000,000 + ms × 1,000` from `ports_wall_t`. When the port reports `PORTS_WALL_E_UNSYNCED`, `time_us` is 0, which means "unknown". | One stamp per step; the port promises no guesses (`lib/base/ports/ports.h`, wall clock). | architecture §4.7 |
| 9 | Steps are built in place in one group area per host, in the record format of the file. The step area of the design is the part of the group area the step uses; it is reset when the group is written. | Zero copy to the file; group commit falls out. | architecture §4.7 |
| 10 | Group commit: a group holds whole steps of any systems and ends with a COMMIT record; it is written with one `append_sync`. A group closes when the next ready step might not fit, when `group_steps` steps ran, or when no input is ready. | A crash leaves whole steps or nothing; one fsync per group. | architecture §9 "synced before any reply leaves" |
| 11 | Outlets: each system declares the kinds that leave to the host (replies, driver requests). They are handed over only after their group is synced. | The sync rule, mechanically. | new (phase 2 drivers build on it) |
| 12 | Links inside one process: each target system has one cursor over the synced part of the file. A routed event is copied into the target's stream as a RECEIVED record that names its origin system, sequence number and file offset. | A later step by construction; the log is the resend buffer (architecture §8); no in-memory link queue that could fill and deadlock. | architecture §7, §8 |
| 13 | The budget of a step is declared per system in bytes of records. The wiring check bounds every step statically; the runtime enforces the bound at `ev_reserve`. | Capacity in bytes (architecture §4.7). | architecture §4.5, §4.7 |
| 14 | Emits are declared per handler: for each kind a module handles, the kinds it may emit and how many of each per call. | A per-module emit set makes false cascade cycles and loose byte bounds. | new; refines gate-events G4 |
| 15 | A step that breaks a declaration is refused: it is cut back to its input, an `rt.step_refused` event is added, the group is synced, and the system's selectors are rebuilt by folding the file. | Nothing half-applied, nothing silent, no undo log. | architecture §4.2 "outputs applied as one unit" (proposed) |
| 16 | A module exports one symbol: a `const ev_module` descriptor named `<module>_module`. The handler entry is a field of it. | Every module defining `handle_event` collides in one static binary. | architecture §4.1, §3.4; see open question 1 |
| 17 | The dispatcher, typed emit and read functions and the descriptor are hand-written now in a fixed shape in `src/<module>_glue.c` and `src/<module>_glue.h`. G4 later generates exactly these two files. Handler and fold files do not change. | The gate takes over without touching handler code. | gate-events G4 |
| 18 | A typed handler is `void <module>_on_<event>(const ev_view *view, const ev_head *head, const <entry> *event, ev_out *out)`. | `head` carries the time and the sequence number a handler needs; four parameters. | refines gate-events G4 |
| 19 | The catalog source is a C struct per entry plus a descriptor row (`ev_entry`) whose field list uses `offsetof`. The entry hash is the SHA-256 of a canonical text (section 3.3). | The compiler confirms offsets; the gate's scanner can rebuild the same text from the struct. | architecture §6.3 (proposed), §16 question 5; gate-events §8 question 1 |
| 20 | `validate` runs on every input at push, on every emitted event at `ev_commit`, and on every event read from the file at recovery and replay. | Every boundary the design names (architecture §6.3). | architecture §6.3 (proposed) |
| 21 | An emitted kind with no handler, selector, route or outlet fails the wiring check, unless its entry is `EV_RECORDED_ONLY`. | A dropped event is a wiring bug. | architecture §4.3 "unknown events" (proposed) |
| 22 | Records carry CRC-32C (Castagnoli, the polynomial `lib/rt/dlog` uses), computed byte by byte from a 256-entry table. A faster form only if the phase 1 measurement shows the checksum dominates. | Proof first; known error-detection properties. | architecture §9.3 |
| 23 | A torn tail is the bytes after the last valid COMMIT. It is cut when it is at most one group long and does not end in a valid COMMIT; otherwise the file is corrupt and the host refuses to start. | One `append_sync` writes one group, so a tear can only be a prefix of the last group. | architecture §9.3 |
| 24 | Any failed write or sync stops the host (fail-stop). It is reopened, which recovers from the file. | After a failed fsync the state of the page cache is unknown. | new |
| 25 | Recovery folds stored events through the selectors and never runs a handler. Each start appends an OPEN record that states each system's catalog identities. | Architecture §5; the identity check is what links need later. | architecture §5, §9.3 |
| 26 | `ev_out` and `ev_view` are plain structs in the contract header. `ev_reserve` and `ev_commit` are inline functions that call through function pointers in `ev_out`; `ev_view_state` is an inline bounds check. | Nothing is imported; the logic stays in the host, outside the frozen header. | architecture §4.1 |
| 27 | One reservation at a time. `ev_reserve` while a reservation is open, `ev_commit` without one, or returning with one open refuses the step. | The reserve-fill-commit shape is the only one; anything else is a bug. | new |
| 28 | The group area, inboxes and selector states are `unsigned char` storage aligned to 64. The runtime touches records only through `memcpy`; handlers and folds read and write through typed pointers. | Events are read in place, as fixed by the owner; byte access by the runtime keeps aliasing defined on its side. | new |
| 29 | The list of systems of an application only grows. A system's number in the file is its index plus 1; the OPEN record names them. | A stored record must keep naming the same system. | new |
| 30 | Module tests run on a bench: one subsystem, the module under test, selectors filled by folding events, one handler call, outputs compared byte for byte. | One test shape for every module (architecture, "what this buys"). | new |
| 31 | Phase 1 runs every system of a host on one thread. Snapshots, shared module instances (architecture §3.2), workers, links between machines and blobs are not built; section 7.6 says where room is left. | Phase 1 needs none of them. | architecture §7, §16 question 14 |

## 2. Modules

### 2.1 New modules

All under `lib/rt/`. Lines are code lines without tests, estimated.

| Module | What it does | Lines | Depends on | Replaces |
|---|---|---|---|---|
| `evcontract` | The frozen module contract: the event head, `ev_out`, `ev_view`, `ev_reserve`, `ev_commit`, the handler and fold types. Header only. | 60 | nothing | `lib/rt/ev` (head), `rx_emit_t` |
| `evdecl` | Declaration types: catalog entries and fields, handlers, reads, selectors, modules, subsystems, systems, routes, applications; the kind scheme; the runtime's refusal event. Header only. | 190 | evcontract | `rxwire` tables, `ev_type_t` |
| `evcat` | Catalog layout check, canonical text, entry hash, chain head, lock file check, `validate`; the runtime catalog `rt` and its lock. | 900 | evdecl, evcontract, mbedTLS (SHA-256) | nothing |
| `rawfile` | The raw event file: create, open with torn-tail cut, group commit, record framing and sealing, cursors over the synced part, CRC-32C. All I/O through `ports_kfs_t`. | 1,100 | ports, core, evcontract | `lib/rt/dlog` |
| `evwire` | The wiring check: every rule of section 6.1, in a fixed order, with a report naming the first finding. | 1,300 | evcat, evdecl | `rxwire_validate` |
| `evplan` | Compiles a checked application into lookup tables in caller memory: kind to handlers, selectors, routes and outlet flag; views; selector states. | 700 | evwire, evcat, evdecl | `rxindex` |
| `evstep` | The step engine: runs one step of one system into an area, implements `ev_out`, refuses steps, folds one stored event, calls one handler for the bench. No I/O. | 850 | evplan, rawfile, evcat, evdecl | `rx_step` |
| `evhost` | The host core: inboxes, link cursors, group commit, outlets, recovery at open, refusal recovery, time stamps. | 1,500 | evstep, evplan, rawfile, evcat, ports | `rx`, `hub`, the log part of `systems/club/root/app` |
| `evreplay` | Verification replay: reads a file read-only, re-runs every step from its stored input and compares the produced records with the stored ones byte for byte. | 500 | evstep, evplan, rawfile, evcat | nothing |
| `evtest` | Module test bench (a test kit): one subsystem, fold events into its selectors, deliver one event to one module, read its outputs. | 400 | evstep, evplan, evwire | `hub` test helpers |

Sample application, in the shape every product system will copy (section 4):

| Path | What |
|---|---|
| `systems/demo_tally/counts/catalog` | catalog `tally.counts`, lock file, lock test |
| `systems/demo_tally/counts/counter` | module `counts.counter` |
| `systems/demo_tally/system` | the `tally` system declaration |
| `systems/demo_kiosk/desk/catalog` | catalog `kiosk.desk`, lock file, lock test |
| `systems/demo_kiosk/desk/desk` | module `desk.desk` |
| `systems/demo_kiosk/foreign` | the foreign catalog `kiosk.foreign`, lock file, lock test |
| `systems/demo_kiosk/system` | the `kiosk` system declaration |
| `systems/demo_root/app` | the application declaration and its wiring test |
| `systems/demo_root/exit` | the phase 1 exit tests, the perf target and the bench binary |

Tools (Python 3 standard library only): `tools/evlock.py`, `tools/evborders.py`, `tools/evscopes.toml`,
`tools/wave5-check.sh`, `tools/tests/`.

### 2.2 Existing modules

| Module | Phase 1 | Phase 6 |
|---|---|---|
| `lib/rt/ev`, `rx`, `rxwire`, `rxindex`, `elog`, `sel` | unchanged, still used by `systems/club` | retired |
| `lib/rt/dlog` | unchanged; the phase 5 converter reads its files | retired after phase 5 |
| `lib/rt/mbox` | unchanged | retired unless `plan/wave5/host.md` uses it for threads |
| `lib/sim/simfs`, `simfs_tab`, `simclock`, `simrng` | reused as they are (crash points, wall clock, seeds) | stay |
| `lib/sim/simhost`, `simnet` | unchanged; not used in phase 1 | stay (threads, socket driver) |
| `lib/sim/trace` | unchanged; tied to the 96-byte `ev_t` | retired or rewritten (host design) |
| `lib/ds/textparts` | unchanged | retired: tails replace it |
| `systems/club/base/hub`, `systems/club/base/kit` | unchanged | retired |
| `lib/fmt/hmac` | unchanged | stays; `evcat` takes SHA-256 from mbedTLS directly, as `hmac` does |

## 3. Public headers

These are the contracts implementers build to. Every header uses an include guard and nothing else of the
preprocessor; there are no comments. The meaning of each declaration is in the tables after it; the implementer
copies those tables into the module's `README.md`.

### 3.1 `lib/rt/evcontract/evcontract.h` (frozen once merged)

```c
#ifndef LIB_RT_EVCONTRACT_EVCONTRACT_H
#define LIB_RT_EVCONTRACT_EVCONTRACT_H

#include <stddef.h>
#include <stdint.h>

enum {
    EV_HEAD_BYTES = 32,
    EV_PAYLOAD_ALIGN = 8,
    EV_MAX_EVENT_BYTES = 65536,
    EV_MAX_PAYLOAD_BYTES = EV_MAX_EVENT_BYTES - EV_HEAD_BYTES
};

typedef struct {
    uint32_t len;
    uint16_t kind;
    uint16_t reserved;
    uint64_t seq;
    uint64_t cause;
    int64_t time_us;
} ev_head;

typedef struct ev_out ev_out;

typedef void *(*ev_reserve_fn)(ev_out *out, uint16_t kind, uint32_t len);
typedef void (*ev_commit_fn)(ev_out *out);

struct ev_out {
    ev_reserve_fn reserve;
    ev_commit_fn commit;
    void *host;
};

typedef struct {
    const void *const *states;
    const uint32_t *state_bytes;
    uint32_t count;
    uint32_t reserved;
} ev_view;

typedef void (*ev_handle_fn)(const ev_view *view, const ev_head *head, const void *payload, ev_out *out);
typedef void (*ev_fold_fn)(void *state, const ev_head *head, const void *payload);

static inline void *ev_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    return out->reserve(out, kind, len);
}

static inline void ev_commit(ev_out *out) {
    out->commit(out);
}

static inline const void *ev_view_state(const ev_view *view, uint32_t index, uint32_t bytes) {
    if (index >= view->count || view->state_bytes[index] != bytes) return NULL;
    return view->states[index];
}

_Static_assert(sizeof(ev_head) == EV_HEAD_BYTES, "the event head is 32 bytes");
_Static_assert(offsetof(ev_head, kind) == 4, "kind is at byte 4");
_Static_assert(offsetof(ev_head, reserved) == 6, "reserved is at byte 6");
_Static_assert(offsetof(ev_head, seq) == 8, "seq is at byte 8");
_Static_assert(offsetof(ev_head, cause) == 16, "cause is at byte 16");
_Static_assert(offsetof(ev_head, time_us) == 24, "time_us is at byte 24");
_Static_assert(EV_MAX_EVENT_BYTES % EV_PAYLOAD_ALIGN == 0, "the event cap keeps payloads aligned");

#endif
```

| Name | Meaning |
|---|---|
| `len` | payload bytes after the head: the entry's fixed part plus the tail in use |
| `kind` | `scope × 4096 + index` in the owning system's numbering (decision 4) |
| `reserved` | always 0; `validate` refuses anything else |
| `seq` | position in the owning system's stream, from 1 |
| `cause` | `seq` of the event whose handler emitted this one; 0 for an input (from a driver or a link) |
| `time_us` | wall clock of the step, microseconds since 1970 UTC; 0 when unknown |
| `ev_reserve` | returns `len` zeroed payload bytes, 8-aligned, inside the host's area, or `NULL` once the step is refused |
| `ev_commit` | validates and seals the reserved event; it becomes part of the step |
| `ev_view_state` | the state of the module's `index`-th declared read when its size is `bytes`, else `NULL` |

A handler never sees `NULL` from `ev_reserve` unless the step is already refused; after a `NULL` it returns.

### 3.2 `lib/rt/evdecl/evdecl.h`

```c
#ifndef LIB_RT_EVDECL_EVDECL_H
#define LIB_RT_EVDECL_EVDECL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"

enum {
    EV_SCOPE_KINDS = 4096,
    EV_SCOPE_RUNTIME = 0,
    EV_SCOPE_FIRST_SUBSYSTEM = 1,
    EV_SCOPE_LAST_SUBSYSTEM = 5,
    EV_SCOPE_FOREIGN = 15,
    EV_SCOPE_COUNT = 16
};

enum {
    EV_MAX_SYSTEMS = 16,
    EV_MAX_SUBSYSTEMS = 5,
    EV_MAX_MODULES = 20,
    EV_MAX_HANDLERS = 64,
    EV_MAX_EMITS = 16,
    EV_MAX_MOST = 64,
    EV_MAX_READS = 16,
    EV_MAX_SELECTORS = 8,
    EV_MAX_SELECTOR_KINDS = 64,
    EV_MAX_FIELDS = 64,
    EV_MAX_ROUTES = 256,
    EV_MAX_INPUTS = 256,
    EV_MAX_OUTLETS = 256,
    EV_MAX_NAME_BYTES = 47,
    EV_MAX_STEP_BYTES = 16777216,
    EV_MAX_INBOX_BYTES = 67108864,
    EV_MAX_STATE_BYTES = 67108864
};

enum {
    EV_RECORD_EVENT_OVERHEAD = 48,
    EV_RECORD_RECEIVED_OVERHEAD = 64,
    EV_STEP_REFUSAL_BYTES = 64,
    EV_INBOX_ENTRY_OVERHEAD = 8
};

enum { EV_KIND_STEP_REFUSED = EV_SCOPE_RUNTIME * EV_SCOPE_KINDS + 0, EV_NO_MODULE = 0xFFFF };

typedef enum { EV_U8 = 1, EV_U16, EV_U32, EV_U64, EV_I8, EV_I16, EV_I32, EV_I64 } ev_scalar;

typedef enum { EV_PLAIN = 0, EV_RESERVED, EV_TAIL_PART, EV_TAIL_COUNT } ev_role;

typedef enum { EV_INTERNAL = 1, EV_EXTERNAL } ev_border;

typedef enum { EV_CONSUMED = 1, EV_RECORDED_ONLY } ev_use;

typedef enum { EV_TAIL_NONE = 0, EV_TAIL_TEXT, EV_TAIL_RECORDS } ev_tail;

typedef enum {
    EV_REFUSED_NONE = 0,
    EV_REFUSED_UNDECLARED_EMIT,
    EV_REFUSED_TOO_MANY_EMITS,
    EV_REFUSED_BAD_LENGTH,
    EV_REFUSED_INVALID_EMIT,
    EV_REFUSED_OPEN_RESERVATION,
    EV_REFUSED_COMMIT_WITHOUT_RESERVE,
    EV_REFUSED_OVER_BUDGET
} ev_refusal;

typedef struct {
    uint64_t at_seq;
    uint16_t reason;
    uint16_t module;
    uint16_t kind;
    uint16_t emit_kind;
} ev_step_refused;

typedef struct {
    const char *name;
    ev_scalar scalar;
    ev_role role;
    uint32_t offset;
    uint32_t count;
    bool bounded;
    int64_t low;
    int64_t high;
} ev_field;

typedef struct {
    const char *name;
    ev_border border;
    ev_use use;
    uint32_t fixed_bytes;
    const ev_field *fields;
    uint16_t field_count;
    ev_tail tail;
    uint32_t tail_max_bytes;
    uint32_t tail_record_bytes;
    const ev_field *tail_fields;
    uint16_t tail_field_count;
} ev_entry;

typedef struct {
    const char *name;
    uint16_t scope;
    const ev_entry *entries;
    uint16_t entry_count;
} ev_catalog;

typedef struct {
    const ev_catalog *catalog;
    uint16_t index;
} ev_foreign;

typedef struct {
    const char *name;
    const ev_foreign *entries;
    uint16_t entry_count;
} ev_foreign_catalog;

typedef struct {
    uint16_t kind;
    uint16_t most;
} ev_emit;

typedef struct {
    uint16_t kind;
    const ev_emit *emits;
    uint16_t emit_count;
} ev_handler;

typedef struct {
    const char *selector;
    uint32_t state_bytes;
} ev_read;

typedef struct {
    const char *name;
    uint32_t state_bytes;
    ev_fold_fn fold;
    const uint16_t *kinds;
    uint16_t kind_count;
} ev_selector;

typedef struct {
    const char *name;
    ev_handle_fn handle;
    const ev_handler *handlers;
    uint16_t handler_count;
    const ev_read *reads;
    uint16_t read_count;
    const ev_selector *selectors;
    uint16_t selector_count;
} ev_module;

typedef struct {
    const char *name;
    const ev_catalog *catalog;
    const ev_module *const *modules;
    uint16_t module_count;
} ev_subsystem;

typedef struct {
    const char *name;
    const ev_subsystem *subsystems;
    uint16_t subsystem_count;
    const ev_foreign_catalog *foreign;
    const uint16_t *inputs;
    uint16_t input_count;
    const uint16_t *outlets;
    uint16_t outlet_count;
    uint32_t step_bytes;
    uint32_t inbox_bytes;
} ev_system;

typedef struct {
    uint16_t from;
    uint16_t to;
    uint16_t kind;
} ev_route;

typedef struct {
    const char *name;
    const ev_system *const *systems;
    uint16_t system_count;
    const ev_route *routes;
    uint16_t route_count;
} ev_application;

_Static_assert(sizeof(ev_step_refused) == 16, "rt.step_refused has a 16-byte fixed part");
_Static_assert(EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + EV_SCOPE_KINDS - 1 <= 0xFFFF, "every kind fits 16 bits");
_Static_assert(EV_STEP_REFUSAL_BYTES == EV_RECORD_EVENT_OVERHEAD + 16, "a refusal is one 16-byte event record");

#endif
```

| Declaration | Rule |
|---|---|
| names | systems, subsystems, selectors and modules: `[a-z][a-z0-9_]*(\.[a-z][a-z0-9_]*)*`, 1 to 47 bytes. A catalog is named `<system>.<subsystem>`, a foreign catalog `<system>.foreign`, the runtime catalog `rt`. An entry is named `<last part of its catalog name>.<word>`, a module `<subsystem>.<word>`, a selector `<subsystem>.<word>`. |
| `ev_field` | one field of a fixed part or of a tail record, in layout order. `count` is 1 for a scalar, the length for an array. `bounded` with `low`/`high` is the allowed range of every element (signed comparison; an unsigned field may only be bounded inside `0 .. INT64_MAX`). |
| `ev_role` | `EV_RESERVED`: must be all zero. `EV_TAIL_PART`: an unsigned scalar giving the byte length of one part of a text tail; the parts follow each other in field order and their sum is the tail length. `EV_TAIL_COUNT`: an unsigned scalar giving the number of tail records. |
| `ev_entry.use` | `EV_RECORDED_ONLY` exempts the kind from "every emitted kind has a consumer". |
| `ev_catalog.scope` | the slot of the subsystem in its system (1 to 5), 0 only for the runtime catalog. It is part of every stored kind and never changes. |
| `ev_foreign` | an entry of another system's subsystem catalog, by catalog and index. Its position in the foreign catalog is its index in scope 15. |
| `ev_handler` | the module handles `kind`; one call emits at most `most` events of each listed kind (1 to 64) and nothing else. |
| `ev_read` | a selector of the same subsystem, by name, and the size the module expects. Position `k` in the list is index `k` of the view. |
| `ev_selector` | a fold over `kinds` into `state_bytes` bytes. A zeroed state is the empty state. |
| `ev_system.inputs` | kinds a driver may push. `outlets`: kinds handed to the host after the sync. Kinds arriving through a route need not be listed. |
| `ev_system.step_bytes` | the byte budget of one step, records included (overheads below). `inbox_bytes` holds pending driver inputs; 0 when there are no inputs. |
| `ev_route` | events of `kind` (numbered in system `from`) that system `from` stores as EVENT records are copied to system `to`. `from` and `to` are indices into `systems`. |
| overheads | an EVENT record is `48 + round8(len)` bytes, a RECEIVED record `64 + round8(len)`, a refusal record 64, an inbox entry `8 + round8(len)`. |
| `ev_step_refused` | payload of `rt.step_refused`: the `seq` of the event being handled, the `ev_refusal`, the system-wide module number (or `EV_NO_MODULE`), the kind being handled, and the kind the module tried to emit (0 if none). |

### 3.3 `lib/rt/evcat/evcat.h`

```c
#ifndef LIB_RT_EVCAT_EVCAT_H
#define LIB_RT_EVCAT_EVCAT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    EVCAT_HASH_BYTES = 32,
    EVCAT_LOCK_VERSION = 1,
    EVCAT_LOCK_LINE_BYTES = 160,
    EVCAT_NO_INDEX = 0xFFFF
};

typedef enum {
    EVCAT_OK = 0,
    EVCAT_ARG,
    EVCAT_CATALOG_NAME,
    EVCAT_SCOPE,
    EVCAT_TOO_MANY,
    EVCAT_ENTRY_NAME,
    EVCAT_ENTRY_TWICE,
    EVCAT_BORDER,
    EVCAT_FIELD_NAME,
    EVCAT_FIELD_TWICE,
    EVCAT_SCALAR,
    EVCAT_ALIGNMENT,
    EVCAT_PADDING,
    EVCAT_ROLE,
    EVCAT_RANGE,
    EVCAT_TAIL,
    EVCAT_TOO_LARGE,
    EVCAT_FOREIGN
} evcat_rc;

typedef struct {
    evcat_rc rc;
    uint16_t entry;
    uint16_t field;
    bool in_tail;
} evcat_report;

typedef enum {
    EVCAT_VALID = 0,
    EVCAT_SHORT,
    EVCAT_LONG,
    EVCAT_NOT_ZERO,
    EVCAT_OUT_OF_RANGE,
    EVCAT_TAIL_MISMATCH
} evcat_validity;

typedef enum {
    EVCAT_LOCK_OK = 0,
    EVCAT_LOCK_ARG,
    EVCAT_LOCK_SYNTAX,
    EVCAT_LOCK_SCOPE,
    EVCAT_LOCK_ENTRY_CHANGED,
    EVCAT_LOCK_ENTRY_REMOVED,
    EVCAT_LOCK_ENTRY_REORDERED,
    EVCAT_LOCK_STALE
} evcat_lock_rc;

typedef struct {
    evcat_lock_rc rc;
    uint32_t line;
    uint16_t entry;
    char expected[EVCAT_LOCK_LINE_BYTES];
} evcat_lock_report;

extern const ev_catalog evcat_runtime;

evcat_rc evcat_check(const ev_catalog *catalog, evcat_report *report);
evcat_rc evcat_foreign_check(const ev_foreign_catalog *foreign, evcat_report *report);
const ev_entry *evcat_entry(const ev_catalog *catalog, uint16_t kind);
const ev_entry *evcat_foreign_entry(const ev_foreign_catalog *foreign, uint16_t kind);
uint32_t evcat_payload_max(const ev_entry *entry);
size_t evcat_canonical(const ev_entry *entry, char *text, size_t cap);
bool evcat_entry_hash(const ev_entry *entry, uint8_t hash[EVCAT_HASH_BYTES]);
bool evcat_head(const ev_catalog *catalog, uint16_t length, uint8_t head[EVCAT_HASH_BYTES]);
bool evcat_foreign_head(const ev_foreign_catalog *foreign, uint16_t length, uint8_t head[EVCAT_HASH_BYTES]);
evcat_lock_rc evcat_lock_check(const ev_catalog *catalog, const uint8_t *text, size_t text_bytes,
                               evcat_lock_report *report);
evcat_lock_rc evcat_foreign_lock_check(const ev_foreign_catalog *foreign, const uint8_t *text, size_t text_bytes,
                                       evcat_lock_report *report);
evcat_validity evcat_validate(const ev_entry *entry, const void *payload, uint32_t len);

#endif
```

**`evcat_check`** reports the first failure; `report` (may be NULL) names the entry and field index or
`EVCAT_NO_INDEX`. Order: catalog fields, then entries in order, and inside an entry the rows below top to bottom,
fields in order, tail fields last (`in_tail` true).

| Code | When |
|---|---|
| `EVCAT_ARG` | NULL catalog, entries, or field list with a non-zero count |
| `EVCAT_CATALOG_NAME` | the catalog name breaks the grammar (3.2) |
| `EVCAT_SCOPE` | scope not in 1..5, or 0 with a name other than `rt` |
| `EVCAT_TOO_MANY` | 0 or more than 4,096 entries; more than 64 fields in a fixed part or a tail record |
| `EVCAT_ENTRY_NAME`, `EVCAT_ENTRY_TWICE` | entry name grammar or prefix; two entries with one name |
| `EVCAT_BORDER` | `border` or `use` outside its enum |
| `EVCAT_FIELD_NAME`, `EVCAT_FIELD_TWICE` | field name `[a-z][a-z0-9_]*`, 1 to 47 bytes; two fields of one part with one name |
| `EVCAT_SCALAR` | scalar outside `ev_scalar`, or `count` 0 |
| `EVCAT_ALIGNMENT` | an offset that is not a multiple of the scalar size |
| `EVCAT_PADDING` | the fields do not cover `[0, fixed_bytes)` (or `[0, tail_record_bytes)`) exactly, in order, without gaps; `fixed_bytes` 0 needs 0 fields |
| `EVCAT_ROLE` | `EV_TAIL_PART` or `EV_TAIL_COUNT` on a signed scalar or an array; `EV_RESERVED` on a signed scalar; a role in a tail record |
| `EVCAT_RANGE` | `bounded` with `low > high`, or a bound outside the scalar's range |
| `EVCAT_TAIL` | `EV_TAIL_NONE` with a tail size, record size, tail fields or tail roles; `EV_TAIL_TEXT` with `tail_max_bytes` 0, record fields or a `EV_TAIL_COUNT`; `EV_TAIL_RECORDS` without exactly one `EV_TAIL_COUNT`, with `EV_TAIL_PART`, with `tail_record_bytes` 0 or `tail_max_bytes` not a multiple of it; any tail with `fixed_bytes % 8 != 0` |
| `EVCAT_TOO_LARGE` | `EV_HEAD_BYTES + fixed_bytes + tail_max_bytes > EV_MAX_EVENT_BYTES` |

**`evcat_foreign_check`**: name `<system>.foreign` (`EVCAT_CATALOG_NAME`), 0 or more than 4,096 entries
(`EVCAT_TOO_MANY`), a NULL catalog or an index past its entries (`EVCAT_FOREIGN`), an internal entry
(`EVCAT_BORDER`), one entry listed twice (`EVCAT_ENTRY_TWICE`).

**`evcat_entry`** and **`evcat_foreign_entry`** return the entry of `kind` (its low 12 bits index the catalog;
the scope bits must equal the catalog's scope, 15 for foreign) or NULL.

**Canonical text** (`evcat_canonical`, the input of the entry hash; ASCII, every line ends in `\n`, numbers
in decimal without leading zeros):

```
entry <entry name>
field <name> <type> <offset> <bytes>          one line per fixed field, in order
tail none | tail text <max> | tail records <max> <record bytes>
record <name> <type> <offset> <bytes>         one line per tail record field, records only
```

`<type>` is `u8 u16 u32 u64 i8 i16 i32 i64`, followed by `[<count>]` when `count > 1`; `<bytes>` is scalar
size × count. Roles, ranges, border and use are not part of the hash: they may change without a new entry. The
function returns the text length, or 0 when `cap` is too small or the entry fails `evcat_check`'s entry rules.

Test vector (the entry `counts.add` of section 4):

```
entry counts.add
field ticket u64 0 8
field counter u32 8 4
field amount i32 12 4
field label_bytes u16 16 2
field reserved u8[6] 18 6
tail text 32
```

SHA-256 of that text: `a69b98f7ec1fcceefe3da76f9e9f1448e142bdf839f7cc9398055f90922300e2`.

**Chain**: `h(0) = SHA-256(catalog name)`, `h(n) = SHA-256(h(n-1) ‖ entry_hash(n))` over the 64 raw bytes.
`evcat_head(catalog, length, head)` gives `h(length)`; false when `length` exceeds the entry count. A foreign
catalog chains the owners' entry hashes under its own name. Vector: `h(0)` of `tally.counts` is
`40519ee37f65621cbe750abc45ec7a97a0109606d080bd8378e9b469967f128b`.

**Lock file** (one per catalog, checked in, ASCII):

```
lock 1 <catalog name> <scope>
<index> <entry name> <entry hash, 64 lowercase hex>       one line per entry, index from 0
head <entry count> <h(entry count), 64 lowercase hex>
```

Every line ends in `\n`; nothing else is allowed. **`evcat_lock_check`** walks the lock in line order and
returns the first problem:

| Code | When | `expected` |
|---|---|---|
| `EVCAT_LOCK_ARG` | NULL catalog, text or report | empty |
| `EVCAT_LOCK_SYNTAX` | a line that breaks the grammar, an index out of sequence, a missing last `\n`, text after the head line, the catalog failing `evcat_check` | empty |
| `EVCAT_LOCK_SCOPE` | first line names another catalog or scope | the right first line |
| `EVCAT_LOCK_ENTRY_REMOVED` | a lock line whose index is past the catalog, or whose name is in no entry | empty |
| `EVCAT_LOCK_ENTRY_REORDERED` | a lock line whose name is at another index in the catalog | empty |
| `EVCAT_LOCK_ENTRY_CHANGED` | same index and name, another hash | the right line |
| `EVCAT_LOCK_STALE` | the catalog has more entries than the lock, or the head line is wrong | the first missing or the right head line |
| `EVCAT_LOCK_OK` | every line matches | empty |

`line` is the 1-based line of the problem; `entry` the entry index or `EVCAT_NO_INDEX`. A lock test prints
`expected`, so the author of a new entry copies the line from the failure. `evcat_foreign_lock_check` is the
same for a foreign catalog (first line `lock 1 <system>.foreign 15`).

**`evcat_validate`** checks one payload of `len` bytes against its entry, in this order: `len <
fixed_bytes` is `EVCAT_SHORT`; `len > fixed_bytes + tail_max_bytes` is `EVCAT_LONG`; a non-zero byte in a
reserved field is `EVCAT_NOT_ZERO`; a bounded element outside its range is `EVCAT_OUT_OF_RANGE`; tail parts
whose sum differs from `len - fixed_bytes`, or a record count whose product with `tail_record_bytes` differs, is
`EVCAT_TAIL_MISMATCH`; then each tail record's reserved and bounded fields as above. Values are read with
`memcpy`, little-endian (a `_Static_assert` in the source refuses other hosts). A NULL entry, or a NULL payload
with `len > 0`, is `EVCAT_SHORT`.

**The runtime catalog** `evcat_runtime`: name `rt`, scope 0, one entry, lock file `lib/rt/evcat/runtime.lock`:

| Index | Entry | Fields | Border, use |
|---|---|---|---|
| 0 | `rt.step_refused` | `at_seq u64`, `reason u16` (1..7), `module u16`, `kind u16`, `emit_kind u16`; no tail | external, recorded only |

```
lock 1 rt 0
0 rt.step_refused c8787e73b9ab5568909643ca6be1c9c27b3313d0744947a5b710e7a3c196e6fa
head 1 9724785b146b4ea98f57f8733a4633d12023e4425b50b30f5c482a1e57070caa
```

### 3.4 `lib/rt/rawfile/rawfile.h`

```c
#ifndef LIB_RT_RAWFILE_RAWFILE_H
#define LIB_RT_RAWFILE_RAWFILE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/rt/evcontract/evcontract.h"

enum {
    RAWFILE_VERSION = 1,
    RAWFILE_HEADER_BYTES = 64,
    RAWFILE_FRAME_BYTES = 16,
    RAWFILE_ORIGIN_BYTES = 16,
    RAWFILE_COMMIT_BYTES = 32,
    RAWFILE_EVENT_HEAD_AT = RAWFILE_FRAME_BYTES,
    RAWFILE_RECEIVED_HEAD_AT = RAWFILE_FRAME_BYTES + RAWFILE_ORIGIN_BYTES,
    RAWFILE_MAX_RECORD_BYTES = RAWFILE_RECEIVED_HEAD_AT + EV_MAX_EVENT_BYTES,
    RAWFILE_MAX_OPEN_BODY_BYTES = 16384,
    RAWFILE_MIN_GROUP_BYTES = RAWFILE_MAX_RECORD_BYTES,
    RAWFILE_MAX_GROUP_BYTES = 67108864,
    RAWFILE_MIN_WINDOW_BYTES = RAWFILE_MAX_RECORD_BYTES,
    RAWFILE_FILE_MODE = 0600
};

typedef enum { RAWFILE_EVENT = 1, RAWFILE_RECEIVED = 2, RAWFILE_OPEN = 3, RAWFILE_COMMIT = 4 } rawfile_type;

typedef enum {
    RAWFILE_OK = 0,
    RAWFILE_END,
    RAWFILE_ARG,
    RAWFILE_MISSING,
    RAWFILE_IO,
    RAWFILE_NO_SPACE,
    RAWFILE_CORRUPT,
    RAWFILE_REFUSED,
    RAWFILE_CLOSED
} rawfile_rc;

typedef struct {
    uint16_t system;
    uint64_t seq;
    uint64_t offset;
} rawfile_origin;

typedef struct {
    rawfile_type type;
    uint16_t system;
    uint32_t size;
    uint64_t offset;
    rawfile_origin origin;
    const uint8_t *bytes;
    const ev_head *head;
    const void *payload;
    const uint8_t *body;
    uint32_t body_bytes;
} rawfile_record;

typedef bool (*rawfile_visit_fn)(void *context, const rawfile_record *record);

typedef struct {
    ports_kfs_t files;
    core_str_t name;
    uint32_t group_max;
    bool read_only;
    uint8_t *buffer;
    uint32_t buffer_bytes;
    rawfile_visit_fn visit;
    void *context;
} rawfile_open_args;

typedef struct {
    uint64_t records;
    uint64_t groups;
    uint64_t end;
    uint64_t torn_bytes;
    bool created;
} rawfile_opened;

typedef struct {
    ports_kfs_t files;
    core_str_t name;
    uint64_t synced_end;
    uint64_t next_group;
    uint32_t group_max;
    bool read_only;
    bool open;
} rawfile;

typedef struct {
    uint8_t *window;
    uint32_t window_cap;
    uint32_t window_bytes;
    uint64_t window_at;
    uint64_t offset;
} rawfile_cursor;

rawfile_rc rawfile_open(rawfile *file, const rawfile_open_args *args, rawfile_opened *opened);
rawfile_rc rawfile_commit(rawfile *file, uint8_t *group, uint32_t used, uint32_t cap);
uint64_t rawfile_synced_end(const rawfile *file);
bool rawfile_is_open(const rawfile *file);

bool rawfile_cursor_init(rawfile_cursor *cursor, uint8_t *window, uint32_t window_cap, uint64_t offset);
rawfile_rc rawfile_next(const rawfile *file, rawfile_cursor *cursor, rawfile_record *record);

uint32_t rawfile_event_bytes(rawfile_type type, uint32_t len);
uint32_t rawfile_put_event(uint8_t *at, uint16_t system, const rawfile_origin *origin, const ev_head *head);
uint32_t rawfile_put_open(uint8_t *at, uint32_t cap, const uint8_t *body, uint32_t body_bytes);
void rawfile_seal(uint8_t *record);
bool rawfile_parse(const uint8_t *bytes, uint32_t available, uint64_t offset, rawfile_record *record);
uint32_t rawfile_crc32c(const void *bytes, size_t count);

#endif
```

The byte format is in section 7. The functions:

| Function | Contract |
|---|---|
| `rawfile_open` | Opens `name` and visits every record of every committed group in file order (EVENT, RECEIVED, OPEN; never COMMIT), then cuts a torn tail (section 7.3). A missing file is created with a header (one `replace`, mode 0600) carrying `group_max` (`RAWFILE_MIN_GROUP_BYTES` to `RAWFILE_MAX_GROUP_BYTES`, else `RAWFILE_ARG`); with `read_only` a missing file is `RAWFILE_MISSING` and a torn tail is reported, not cut. `buffer` must hold the file's `group_max + RAWFILE_COMMIT_BYTES` bytes, else `RAWFILE_ARG` before any visit. While the records of a group are visited, `rawfile_synced_end` already includes that group, so a cursor opened inside a visit can read everything up to it. A visit returning false stops the open with `RAWFILE_REFUSED`, the file unchanged. Port failures are `RAWFILE_IO` (`RAWFILE_NO_SPACE` when creating or cutting finds no space); damage is `RAWFILE_CORRUPT`, file unchanged. On any result but `RAWFILE_OK` the file is closed. `opened` counts visited records and groups, gives the end after the cut and the bytes cut. |
| `rawfile_commit` | `group[0, used)` holds whole sealed records. Writes the COMMIT record at `group + used` and appends `used + 32` bytes with one `append_sync`. `used == 0` is an OK no-op. `RAWFILE_ARG` when `cap < used + 32` or `used > group_max`; `RAWFILE_CLOSED` when not open or read-only. A port `E_NO_SPACE` is `RAWFILE_NO_SPACE`, any other port failure `RAWFILE_IO`; both close the file (fail-stop, decision 24). On OK `rawfile_synced_end` has grown by `used + 32`. |
| `rawfile_cursor_init` | A cursor at `offset` over `window[0, window_cap)`; false when `window_cap < RAWFILE_MIN_WINDOW_BYTES` or a pointer is NULL. |
| `rawfile_next` | The next EVENT, RECEIVED or OPEN record at or after the cursor and before `rawfile_synced_end` (COMMIT records are skipped), checked as at open. `RAWFILE_END` at the synced end; `RAWFILE_CORRUPT` for a bad record; `RAWFILE_IO` for a port failure. Pointers in `record` are valid until the next call on this cursor. |
| `rawfile_event_bytes` | `48 + round8(len)` for EVENT, `64 + round8(len)` for RECEIVED, 0 for other types or `len > EV_MAX_PAYLOAD_BYTES`. |
| `rawfile_put_event` | Writes the frame, the origin (RECEIVED when `origin` is not NULL), the head as given and zeroes payload and padding. Returns the record size, or 0 for a NULL pointer or a bad `len`. Does not seal. |
| `rawfile_put_open` | Writes and seals an OPEN record with `body`; returns its size or 0 when it does not fit `cap` or the body is larger than `RAWFILE_MAX_OPEN_BODY_BYTES`. |
| `rawfile_seal` | Computes the CRC over `[4, size)` and stores it at offset 0. |
| `rawfile_parse` | Parses and checks one record that starts at `bytes`, of which `available` bytes are present; `offset` is copied into the record. False for anything that fails the checks of section 7.2. |
| `rawfile_crc32c` | CRC-32C; `"123456789"` gives `0xE3069283`. |

### 3.5 `lib/rt/evwire/evwire.h`

```c
#ifndef LIB_RT_EVWIRE_EVWIRE_H
#define LIB_RT_EVWIRE_EVWIRE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evdecl/evdecl.h"

enum { EVWIRE_NONE = 0xFFFF };

typedef enum { EVWIRE_STRICT = 0, EVWIRE_BENCH } evwire_mode;

typedef enum {
    EVWIRE_OK = 0,
    EVWIRE_ARG,
    EVWIRE_TOO_MANY,
    EVWIRE_NAME,
    EVWIRE_NAME_TWICE,
    EVWIRE_CATALOG,
    EVWIRE_SCOPE,
    EVWIRE_FOREIGN,
    EVWIRE_UNKNOWN_KIND,
    EVWIRE_RUNTIME_KIND,
    EVWIRE_HANDLER_TWICE,
    EVWIRE_INTERNAL_CROSSES,
    EVWIRE_UNKNOWN_SELECTOR,
    EVWIRE_READ_OUTSIDE,
    EVWIRE_READ_SIZE,
    EVWIRE_ROUTE,
    EVWIRE_CROSS_WITHOUT_LINK,
    EVWIRE_NO_SUBSCRIBER,
    EVWIRE_CYCLE,
    EVWIRE_STEP_BUDGET,
    EVWIRE_INBOX
} evwire_finding;

typedef struct {
    evwire_finding finding;
    uint16_t system;
    uint16_t subsystem;
    uint16_t module;
    uint16_t kind;
    uint16_t other;
    uint64_t bytes;
    uint64_t limit;
    evcat_report catalog;
} evwire_report;

typedef struct {
    const ev_application *application;
    evwire_mode mode;
    void *scratch;
    size_t scratch_bytes;
} evwire_args;

size_t evwire_scratch_bytes(const ev_application *application);
evwire_finding evwire_check(const evwire_args *args, evwire_report *report);
const char *evwire_finding_name(evwire_finding finding);

#endif
```

The checks and their order are in section 6.1. `scratch` must be 8-aligned and at least
`evwire_scratch_bytes(application)` (0 for an application that fails the `EVWIRE_ARG` rules); otherwise the
result is `EVWIRE_ARG`. `report` (may be NULL) is fully written on every call: fields that do not apply are
`EVWIRE_NONE` or 0. `evwire_finding_name` returns the stable name of section 6.1 (never NULL).

### 3.6 `lib/rt/evplan/evplan.h`

```c
#ifndef LIB_RT_EVPLAN_EVPLAN_H
#define LIB_RT_EVPLAN_EVPLAN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evwire/evwire.h"

enum { EVPLAN_OPAQUE_BYTES = 2048, EVPLAN_STATE_ALIGN = 64, EVPLAN_NONE = 0xFFFF };

typedef enum { EVPLAN_OK = 0, EVPLAN_ARG, EVPLAN_MEMORY, EVPLAN_WIRING } evplan_rc;

typedef struct {
    uint16_t system;
    uint16_t kind;
} evplan_target;

typedef struct {
    const ev_entry *entry;
    const uint16_t *modules;
    const uint16_t *handlers;
    uint16_t module_count;
    const uint16_t *selectors;
    uint16_t selector_count;
    const evplan_target *targets;
    uint16_t target_count;
    bool input;
    bool routed_in;
    bool outlet;
} evplan_kind;

typedef struct {
    const ev_application *application;
    evwire_mode mode;
    void *storage;
    size_t storage_bytes;
} evplan_args;

typedef struct {
    _Alignas(8) unsigned char opaque[EVPLAN_OPAQUE_BYTES];
} evplan;

size_t evplan_bytes(const ev_application *application);
evplan_rc evplan_build(evplan *plan, const evplan_args *args, evwire_report *report);
const ev_application *evplan_application(const evplan *plan);
uint16_t evplan_system_count(const evplan *plan);
const evplan_kind *evplan_kind_of(const evplan *plan, uint16_t system, uint16_t kind);
uint16_t evplan_module_count(const evplan *plan, uint16_t system);
const ev_module *evplan_module(const evplan *plan, uint16_t system, uint16_t module);
const ev_view *evplan_view(const evplan *plan, uint16_t system, uint16_t module);
uint16_t evplan_selector_count(const evplan *plan, uint16_t system);
uint16_t evplan_selector_named(const evplan *plan, uint16_t system, const char *name);
void *evplan_state(const evplan *plan, uint16_t system, uint16_t selector);
uint32_t evplan_state_bytes(const evplan *plan, uint16_t system, uint16_t selector);
void evplan_clear_states(const evplan *plan, uint16_t system);
uint32_t evplan_step_bytes(const evplan *plan, uint16_t system);
uint32_t evplan_largest_input(const evplan *plan, uint16_t system);

#endif
```

| Item | Contract |
|---|---|
| numbering | `system` is the index in `application->systems`. Modules are numbered across the system: subsystems in declaration order, modules in order. Selectors likewise, in module order then selector order. |
| `evplan_bytes` | tables, views and every selector state (each 64-aligned) plus the wiring check's scratch; 0 when the application fails the `EVWIRE_ARG` rules |
| `evplan_build` | `EVPLAN_ARG` for NULL arguments or storage not 64-aligned; `EVPLAN_MEMORY` when `storage_bytes < evplan_bytes`; `EVPLAN_WIRING` when `evwire_check` in `mode` finds anything (the report says what); else builds the tables, zeroes every state and returns `EVPLAN_OK`. A failed build leaves the plan unusable (every accessor returns NULL, 0 or `EVPLAN_NONE`). |
| `evplan_kind_of` | NULL for a kind with no entry in that system. `modules[i]` with `handlers[i]` (index into that module's `handlers`) in module order; `selectors` in selector order; `targets` the routes out of this system, with the kind in the target's numbering; `input` when listed in `inputs`, `routed_in` when some route delivers it, `outlet` when listed in `outlets`. |
| `evplan_view` | the module's view: `states[k]` and `state_bytes[k]` for its `k`-th read |
| `evplan_state` | writable state memory of a selector (the plan points into caller storage) |
| `evplan_largest_input` | the largest inbox entry an input of the system can need (`8 + round8(payload max)`) |

### 3.7 `lib/rt/evstep/evstep.h`

```c
#ifndef LIB_RT_EVSTEP_EVSTEP_H
#define LIB_RT_EVSTEP_EVSTEP_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/rawfile/rawfile.h"

typedef enum {
    EVSTEP_DONE = 0,
    EVSTEP_REFUSED,
    EVSTEP_ARG,
    EVSTEP_NO_ROOM,
    EVSTEP_NOT_INPUT,
    EVSTEP_INVALID
} evstep_rc;

typedef struct {
    uint16_t system;
    uint16_t kind;
    uint32_t len;
    const void *payload;
    uint64_t seq;
    int64_t time_us;
    const rawfile_origin *origin;
} evstep_input;

typedef struct {
    uint8_t *bytes;
    uint32_t used;
    uint32_t cap;
} evstep_area;

typedef struct {
    uint64_t next_seq;
    uint32_t start;
    uint32_t bytes;
    uint32_t records;
    ev_refusal reason;
    uint16_t module;
    uint16_t kind;
    uint16_t emit_kind;
    uint64_t at_seq;
} evstep_result;

typedef struct {
    uint16_t system;
    uint16_t module;
    const ev_head *head;
    const void *payload;
} evstep_call_args;

evstep_rc evstep_run(const evplan *plan, const evstep_input *input, evstep_area *area, evstep_result *result);
evstep_rc evstep_call(const evplan *plan, const evstep_call_args *call, evstep_area *area, evstep_result *result);
void evstep_fold(const evplan *plan, uint16_t system, const ev_head *head, const void *payload);

#endif
```

**`evstep_run`** checks, writing nothing on failure: NULL arguments, an unknown system or an area not
8-aligned (`EVSTEP_ARG`); `area->cap - area->used < evplan_step_bytes(system)` (`EVSTEP_NO_ROOM`); a driver input
(`origin` NULL) whose kind is not `input`, or a routed input whose kind is not `routed_in` (`EVSTEP_NOT_INPUT`);
`evcat_validate` failing (`EVSTEP_INVALID`). It then writes the input record at `area->used` with `seq =
input->seq`, `cause = 0`, `time_us = input->time_us`, and processes records in place, oldest first, as section 0
shows. For each record: every handler of its kind in module order is called with the module's view, the head and
payload in the area, and an `ev_out` whose `reserve` and `commit` behave as follows; then the record is folded into
every selector of its kind in selector order.

| Call | Refused with | When |
|---|---|---|
| `reserve` | `EV_REFUSED_OPEN_RESERVATION` | a reservation of this call is still open |
| `reserve` | `EV_REFUSED_UNDECLARED_EMIT` | `kind` is not in this handler's emits |
| `reserve` | `EV_REFUSED_TOO_MANY_EMITS` | this call already committed `most` events of `kind` |
| `reserve` | `EV_REFUSED_BAD_LENGTH` | `len` outside `[fixed_bytes, fixed_bytes + tail_max_bytes]` |
| `reserve` | `EV_REFUSED_OVER_BUDGET` | the record would pass `start + step_bytes - EV_STEP_REFUSAL_BYTES` |
| `commit` | `EV_REFUSED_COMMIT_WITHOUT_RESERVE` | no open reservation |
| `commit` | `EV_REFUSED_INVALID_EMIT` | `evcat_validate` fails on the reserved bytes |
| return | `EV_REFUSED_OPEN_RESERVATION` | the handler returned with a reservation open |

A successful `reserve` writes frame and head (`len`, `kind`, `reserved` 0, `cause` = handled event's `seq`,
`time_us` = step time), zeroes payload and padding, and returns the payload. `commit` sets `seq` to the next
number, seals the record and adds it to the step. After the first refusal every `reserve` returns NULL and every
`commit` does nothing; when the handler returns, the step is cut back to the end of the input record and one
`rt.step_refused` record (`cause` = input `seq`) is added. The result is then `EVSTEP_REFUSED`; the selectors of
the system have folded part of the step and must be rebuilt by the caller. `result` gives the step's first byte,
its bytes and records, `next_seq`, and for a refusal the reason, module, handled kind, attempted kind and the
`seq` being handled. The engine has no other state: running the same input against the same states gives the
same bytes.

**`evstep_call`** calls one module's handler on one event without cascade and without folds. Outputs are
written at `area->used`, numbered from `head->seq + 1`, with `cause = head->seq` and `time_us = head->time_us`.
`EVSTEP_ARG` when the module does not handle `head->kind`; a refusal discards the outputs and returns
`EVSTEP_REFUSED` with the reason, writing no `rt.step_refused` record.

**`evstep_fold`** folds one event into every selector of its kind in `system`; it does nothing for a kind with
no entry.

### 3.8 `lib/rt/evhost/evhost.h`

```c
#ifndef LIB_RT_EVHOST_EVHOST_H
#define LIB_RT_EVHOST_EVHOST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evwire/evwire.h"
#include "lib/rt/rawfile/rawfile.h"

enum { EVHOST_OPAQUE_BYTES = 4096, EVHOST_NONE = 0xFFFF, EVHOST_MAX_GROUP_STEPS = 4096 };

typedef enum {
    EVHOST_OK = 0,
    EVHOST_IDLE,
    EVHOST_ARG,
    EVHOST_MEMORY,
    EVHOST_WIRING,
    EVHOST_IO,
    EVHOST_NO_SPACE,
    EVHOST_CORRUPT,
    EVHOST_CATALOG,
    EVHOST_SYSTEMS,
    EVHOST_SEQUENCE,
    EVHOST_NOT_OPEN,
    EVHOST_NOT_INPUT,
    EVHOST_INVALID,
    EVHOST_FULL
} evhost_rc;

typedef struct {
    void *context;
    void (*deliver)(void *context, uint16_t system, const ev_head *head, const void *payload);
} evhost_outlet;

typedef struct {
    const ev_application *application;
    ports_kfs_t files;
    core_str_t file_name;
    ports_wall_t wall;
    evhost_outlet outlet;
    void *storage;
    size_t storage_bytes;
    uint32_t group_bytes;
    uint32_t window_bytes;
    uint16_t group_steps;
} evhost_config;

typedef struct {
    evhost_rc rc;
    evwire_report wiring;
    rawfile_rc file;
    uint16_t system;
    uint64_t seq;
    uint64_t offset;
    uint64_t records;
    uint64_t torn_bytes;
} evhost_report;

typedef struct {
    uint16_t system;
    uint16_t kind;
    uint32_t len;
    const void *payload;
} evhost_input;

typedef struct {
    uint32_t steps;
    uint32_t records;
    uint32_t bytes;
    uint32_t refused;
    uint32_t outlets;
} evhost_ran;

typedef struct {
    _Alignas(8) unsigned char opaque[EVHOST_OPAQUE_BYTES];
} evhost;

size_t evhost_bytes(const evhost_config *config);
evhost_rc evhost_open(evhost *host, const evhost_config *config, evhost_report *report);
evhost_rc evhost_push(evhost *host, const evhost_input *input);
evhost_rc evhost_run(evhost *host, evhost_ran *ran);
bool evhost_is_open(const evhost *host);
uint64_t evhost_next_seq(const evhost *host, uint16_t system);
uint64_t evhost_synced_end(const evhost *host);
uint16_t evhost_selector(const evhost *host, uint16_t system, const char *name);
const void *evhost_state(const evhost *host, uint16_t system, uint16_t selector, uint32_t *bytes);

#endif
```

**Storage.** `evhost_bytes` is the plan, the group area (`group_bytes + 32`), one cursor window per system
plus one for refolds (`window_bytes` each), and every system's inbox; 0 when the application fails the
`EVWIRE_ARG` rules or `group_bytes` is outside `RAWFILE_MIN_GROUP_BYTES .. RAWFILE_MAX_GROUP_BYTES` or below some
system's `step_bytes`, `window_bytes`
below `RAWFILE_MIN_WINDOW_BYTES`, or `group_steps` outside `1 .. EVHOST_MAX_GROUP_STEPS`.

**`evhost_open`** fills `report` (may be NULL) and returns the first failure:

| Result | When | After |
|---|---|---|
| `EVHOST_ARG` | NULL host or config; NULL `deliver`; a port table with a NULL entry; storage not 64-aligned; a bad size as above | host not open |
| `EVHOST_MEMORY` | `storage_bytes < evhost_bytes(config)` | not open |
| `EVHOST_WIRING` | `evplan_build` in strict mode fails; `report.wiring` says why | not open |
| `EVHOST_ARG` | `rawfile_open` gave `RAWFILE_ARG`: the existing file's `group_max` is above `group_bytes` (`report.file` holds it) | not open, file unchanged |
| `EVHOST_IO`, `EVHOST_NO_SPACE`, `EVHOST_CORRUPT` | `rawfile_open` gave `RAWFILE_IO`, `RAWFILE_NO_SPACE` or `RAWFILE_CORRUPT`, or committing the OPEN group failed (`report.file` holds it) | not open, file as rawfile leaves it |
| `EVHOST_CATALOG` | an OPEN record names a catalog identity that is not a prefix of this build's (section 7.4) | not open, file unchanged |
| `EVHOST_SYSTEMS` | an OPEN record names system `n` other than this application's `n`-th system, or more systems | not open, file unchanged |
| `EVHOST_SEQUENCE` | a stored record whose `seq` is not its system's next number, or a stored event that fails its entry or names an unknown kind | not open, file unchanged |
| `EVHOST_OK` | recovered; a new group with one OPEN record is committed | open |

Recovery is section 8.1. `report.records` counts folded events and `report.torn_bytes` the bytes cut.

**`evhost_push`** copies a driver input into the system's inbox: `EVHOST_NOT_OPEN`; `EVHOST_ARG` (NULL, unknown
system, NULL payload with `len > 0`); `EVHOST_NOT_INPUT` (kind not in the system's `inputs`); `EVHOST_INVALID`
(`evcat_validate` fails); `EVHOST_FULL` (the inbox has no room; nothing changes); else `EVHOST_OK`.

**Sizing.** Every area is fixed at open and counted in bytes:

| Area | Size | Chosen by |
|---|---|---|
| inbox of a system | `inbox_bytes`: a FIFO of entries `{u16 kind, u16 0, u32 len, payload, zero padding to 8}`. An entry never wraps: when the space left at the end is too small it is skipped and the entry starts at 0. A push that does not fit, skip included, is `EVHOST_FULL`. | the system declaration; the wiring check requires room for the largest input |
| step | at most `step_bytes` of the group area; a step starts only when that much is free | the system declaration; the wiring check proves the bound (6.1) |
| group area | `group_bytes + 32`, reset after each commit | the host configuration; at least one maximal record, at least every system's `step_bytes` |
| link and refold windows | `window_bytes` each | the host configuration; at least one maximal record |
| selector states | the sum of `state_bytes`, each rounded to 64 | the module declarations |

**`evhost_run`** runs one group, deterministically:

1. Not open is `EVHOST_NOT_OPEN`; a call from inside `deliver` is `EVHOST_ARG`.
2. Systems take turns, starting after the system that ran last. A system is ready when its inbox holds an input
   or its link cursor holds a routed record, and the group area has `evplan_step_bytes` free. When both sources
   are ready they alternate, starting with the inbox. The step's time is read from `wall` once.
3. Each ready system runs one step per turn until `group_steps` steps ran or no system is ready. A refused step
   ends the group at once.
4. No step: `EVHOST_IDLE`. Otherwise `rawfile_commit`; on `RAWFILE_NO_SPACE` or `RAWFILE_IO` the host closes and
   returns `EVHOST_NO_SPACE` or `EVHOST_IO`.
5. The records of the group whose kind is an outlet of their system are passed to `deliver` in file order.
6. If a step was refused, that system's states are cleared and every stored event of the system is folded again
   from the file (section 8.1). A failure there closes the host with `EVHOST_IO` or `EVHOST_CORRUPT`.
7. The area is reset; `ran` (may be NULL) counts steps, records, bytes, refusals and outlets; `EVHOST_OK`.

A routed record that fails `validate` when read from the file closes the host with `EVHOST_CORRUPT`.

`evhost_next_seq` is the next number of a system (1 for a new one, 0 for a closed host or unknown system).
`evhost_selector` maps a selector name to its system-wide number or `EVHOST_NONE`. `evhost_state` returns the
state and its size, or NULL.

### 3.9 `lib/rt/evreplay/evreplay.h`

```c
#ifndef LIB_RT_EVREPLAY_EVREPLAY_H
#define LIB_RT_EVREPLAY_EVREPLAY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evwire/evwire.h"

enum { EVREPLAY_OPAQUE_BYTES = 4096 };

typedef enum {
    EVREPLAY_SAME = 0,
    EVREPLAY_ARG,
    EVREPLAY_MEMORY,
    EVREPLAY_WIRING,
    EVREPLAY_MISSING,
    EVREPLAY_IO,
    EVREPLAY_CORRUPT,
    EVREPLAY_CATALOG,
    EVREPLAY_SYSTEMS,
    EVREPLAY_ORPHAN,
    EVREPLAY_DIFFERENT
} evreplay_rc;

typedef struct {
    const ev_application *application;
    ports_kfs_t files;
    core_str_t file_name;
    void *storage;
    size_t storage_bytes;
    uint32_t group_bytes;
    uint32_t window_bytes;
} evreplay_config;

typedef struct {
    evreplay_rc rc;
    evwire_report wiring;
    uint64_t steps;
    uint64_t records;
    uint64_t torn_bytes;
    uint16_t system;
    uint64_t step_seq;
    uint64_t offset;
    uint32_t byte;
} evreplay_report;

typedef struct {
    _Alignas(8) unsigned char opaque[EVREPLAY_OPAQUE_BYTES];
} evreplay;

size_t evreplay_bytes(const evreplay_config *config);
evreplay_rc evreplay_run(evreplay *replay, const evreplay_config *config, evreplay_report *report);
uint64_t evreplay_next_seq(const evreplay *replay, uint16_t system);
const void *evreplay_state(const evreplay *replay, uint16_t system, uint16_t selector, uint32_t *bytes);

#endif
```

`evreplay_run` never writes the file. Results: `EVREPLAY_SAME` when every step re-ran to the stored bytes;
`EVREPLAY_DIFFERENT` at the first byte that differs, with the step's system, the `seq` of its input, the file
offset of the differing record and the byte inside it; `EVREPLAY_ORPHAN` when a record that is not an input
appears where a step must start; the others as for `evhost_open`. Section 8.2 has the algorithm.

### 3.10 `lib/rt/evtest/evtest.h` (test kit)

```c
#ifndef LIB_RT_EVTEST_EVTEST_H
#define LIB_RT_EVTEST_EVTEST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evwire/evwire.h"

enum { EVTEST_OPAQUE_BYTES = 4096 };

typedef enum {
    EVTEST_OK = 0,
    EVTEST_ARG,
    EVTEST_MEMORY,
    EVTEST_WIRING,
    EVTEST_UNKNOWN_KIND,
    EVTEST_NOT_HANDLED,
    EVTEST_INVALID,
    EVTEST_REFUSED
} evtest_rc;

typedef struct {
    const ev_subsystem *subsystem;
    const ev_foreign_catalog *foreign;
    const char *module;
    void *storage;
    size_t storage_bytes;
    uint32_t area_bytes;
} evtest_config;

typedef struct {
    uint16_t kind;
    uint32_t len;
    const void *payload;
    int64_t time_us;
} evtest_event;

typedef struct {
    _Alignas(8) unsigned char opaque[EVTEST_OPAQUE_BYTES];
} evtest;

size_t evtest_bytes(const evtest_config *config);
evtest_rc evtest_open(evtest *bench, const evtest_config *config, evwire_report *report);
evtest_rc evtest_fold(evtest *bench, const evtest_event *event);
evtest_rc evtest_deliver(evtest *bench, const evtest_event *event);
uint32_t evtest_output_count(const evtest *bench);
const ev_head *evtest_output(const evtest *bench, uint32_t index, const void **payload);
ev_refusal evtest_refusal(const evtest *bench);
const void *evtest_state(const evtest *bench, const char *selector, uint32_t *bytes);
uint64_t evtest_next_seq(const evtest *bench);

#endif
```

The bench builds, inside its storage, an application with one system named `bench` that holds `subsystem`
(all its modules) and `foreign`, and plans it in `EVWIRE_BENCH` mode. `evtest_fold` validates the event, gives it
the next `seq` and folds it into every selector of the subsystem. `evtest_deliver` validates the event
(`EVTEST_UNKNOWN_KIND`, `EVTEST_INVALID`), requires that the named module handles it (`EVTEST_NOT_HANDLED`), gives
it the next `seq`, clears the previous outputs and calls the handler once through `evstep_call`; it folds nothing.
Outputs keep their order; `evtest_output` returns the head and sets `*payload`, or NULL past the count.

## 4. How a module is written

The sample application has two systems. `kiosk` takes asks from a driver and answers them; `tally` keeps 64
counters. A valid ask crosses to `tally` as `counts.add` and comes back as `counts.added` or `counts.refused`.

| System | Subsystem (scope) | Module | Handles | Emits (most per call) | Selector |
|---|---|---|---|---|---|
| kiosk | desk (1) | `desk.desk` | `desk.ask` | `desk.answer` 1, `counts.add` 1, `desk.waiting` 1 | `desk.book` |
| kiosk | | | `counts.added` | `desk.answer` 1 | |
| kiosk | | | `counts.refused` | `desk.answer` 1 | |
| tally | counts (1) | `counts.counter` | `counts.add` | `counts.added` 1, `counts.refused` 1 | `counts.totals` |

Routes: `counts.add` kiosk → tally; `counts.added` and `counts.refused` tally → kiosk. `kiosk` declares `desk.ask`
as input and `desk.answer` as outlet; `tally` has neither.

The worked example is `counts.counter`. `desk.desk` follows the same shape; the parts it adds (a tail, a foreign
emit) are shown in 4.6.

### 4.1 The catalog: `systems/demo_tally/counts/catalog/`

`counts_catalog.h`:

```c
#ifndef SYSTEMS_DEMO_TALLY_COUNTS_CATALOG_COUNTS_CATALOG_H
#define SYSTEMS_DEMO_TALLY_COUNTS_CATALOG_COUNTS_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    COUNTS_SCOPE = 1,
    COUNTS_ADD = COUNTS_SCOPE * EV_SCOPE_KINDS + 0,
    COUNTS_ADDED = COUNTS_SCOPE * EV_SCOPE_KINDS + 1,
    COUNTS_REFUSED = COUNTS_SCOPE * EV_SCOPE_KINDS + 2
};

enum {
    COUNTS_COUNTERS = 64,
    COUNTS_COUNTER_MAX = 1000,
    COUNTS_LABEL_MAX = 32,
    COUNTS_AMOUNT_LIMIT = 1000,
    COUNTS_TOTAL_LIMIT = 1000000,
    COUNTS_ADD_BYTES = 24,
    COUNTS_ADDED_BYTES = 24,
    COUNTS_REFUSED_BYTES = 16
};

enum { COUNTS_REFUSED_FULL = 1, COUNTS_REFUSED_UNKNOWN = 2 };

typedef struct {
    uint64_t ticket;
    uint32_t counter;
    int32_t amount;
    uint16_t label_bytes;
    uint8_t reserved[6];
} counts_add;

typedef struct {
    uint64_t ticket;
    int64_t total;
    uint32_t counter;
    uint32_t reserved;
} counts_added;

typedef struct {
    uint64_t ticket;
    uint32_t counter;
    uint16_t reason;
    uint16_t reserved;
} counts_refused;

_Static_assert(sizeof(counts_add) == COUNTS_ADD_BYTES, "counts.add has a 24-byte fixed part");
_Static_assert(offsetof(counts_add, reserved) == 18, "counts_add has no implicit padding");
_Static_assert(sizeof(counts_added) == COUNTS_ADDED_BYTES, "counts.added is 24 bytes");
_Static_assert(sizeof(counts_refused) == COUNTS_REFUSED_BYTES, "counts.refused is 16 bytes");

extern const ev_catalog counts_catalog;

#endif
```

`counts_catalog.c` (the descriptor rows):

```c
#include "systems/demo_tally/counts/catalog/counts_catalog.h"

static const ev_field counts_add_fields[] = {
    {.name = "ticket", .scalar = EV_U64, .offset = offsetof(counts_add, ticket), .count = 1},
    {.name = "counter", .scalar = EV_U32, .offset = offsetof(counts_add, counter), .count = 1,
     .bounded = true, .low = 1, .high = COUNTS_COUNTER_MAX},
    {.name = "amount", .scalar = EV_I32, .offset = offsetof(counts_add, amount), .count = 1,
     .bounded = true, .low = -COUNTS_AMOUNT_LIMIT, .high = COUNTS_AMOUNT_LIMIT},
    {.name = "label_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(counts_add, label_bytes),
     .count = 1, .bounded = true, .low = 0, .high = COUNTS_LABEL_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(counts_add, reserved), .count = 6},
};

static const ev_field counts_added_fields[] = {
    {.name = "ticket", .scalar = EV_U64, .offset = offsetof(counts_added, ticket), .count = 1},
    {.name = "total", .scalar = EV_I64, .offset = offsetof(counts_added, total), .count = 1,
     .bounded = true, .low = -COUNTS_TOTAL_LIMIT, .high = COUNTS_TOTAL_LIMIT},
    {.name = "counter", .scalar = EV_U32, .offset = offsetof(counts_added, counter), .count = 1,
     .bounded = true, .low = 1, .high = COUNTS_COUNTERS},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(counts_added, reserved),
     .count = 1},
};

static const ev_field counts_refused_fields[] = {
    {.name = "ticket", .scalar = EV_U64, .offset = offsetof(counts_refused, ticket), .count = 1},
    {.name = "counter", .scalar = EV_U32, .offset = offsetof(counts_refused, counter), .count = 1,
     .bounded = true, .low = 1, .high = COUNTS_COUNTER_MAX},
    {.name = "reason", .scalar = EV_U16, .offset = offsetof(counts_refused, reason), .count = 1,
     .bounded = true, .low = COUNTS_REFUSED_FULL, .high = COUNTS_REFUSED_UNKNOWN},
    {.name = "reserved", .scalar = EV_U16, .role = EV_RESERVED, .offset = offsetof(counts_refused, reserved),
     .count = 1},
};

static const ev_entry counts_entries[] = {
    {.name = "counts.add", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(counts_add),
     .fields = counts_add_fields, .field_count = sizeof counts_add_fields / sizeof counts_add_fields[0],
     .tail = EV_TAIL_TEXT, .tail_max_bytes = COUNTS_LABEL_MAX},
    {.name = "counts.added", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(counts_added),
     .fields = counts_added_fields, .field_count = sizeof counts_added_fields / sizeof counts_added_fields[0]},
    {.name = "counts.refused", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(counts_refused),
     .fields = counts_refused_fields, .field_count = sizeof counts_refused_fields / sizeof counts_refused_fields[0]},
};

const ev_catalog counts_catalog = {
    .name = "tally.counts",
    .scope = COUNTS_SCOPE,
    .entries = counts_entries,
    .entry_count = sizeof counts_entries / sizeof counts_entries[0],
};
```

Rules for this file: one `static const ev_field <entry>_fields[]` per entry, rows with designated initializers
in struct order, the field name string equal to the member named in `offsetof`, counts by `sizeof`. These are what
`tools/evlock.py lint` reads (section 6.2).

`counts.lock` (these are the real hashes of the layout above):

```
lock 1 tally.counts 1
0 counts.add a69b98f7ec1fcceefe3da76f9e9f1448e142bdf839f7cc9398055f90922300e2
1 counts.added fcad59fda1f40cb148566d962e56749ae54d740d836f3e047443bd0ea93b68e1
2 counts.refused 59ab35df6fedd4cdb9b7b6e861fec005ba79e0d9f618d19be19606eaedf32348
head 3 7a8a41b051bdf2c1d4ab99504a14bb0eb3dff3c2a4457e721d5a4680b9d157f8
```

`BUCK`:

```python
load("@gate//rules:c.bzl", "c_embed", "c_library", "c_test")

c_library(
    name = "catalog",
    srcs = ["counts_catalog.c"],
    headers = ["counts_catalog.h"],
    exported_deps = ["//lib/rt/evdecl:evdecl"],
    visibility = ["PUBLIC"],
)

c_embed(name = "counts_lock", src = "counts.lock", symbol = "counts_lock", max_bytes = 65536)

c_test(
    name = "counts_lock_test",
    srcs = ["tests/counts_lock_test.c"],
    deps = [":catalog", ":counts_lock", "//lib/rt/evcat:evcat"],
)
```

`tests/counts_lock_test.c`:

```c
#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"
#include "systems/demo_tally/counts/catalog/counts_lock.h"

static void t_counts_catalog_layout_holds(ctest_t *t) {
    evcat_report report;
    CHECK_EQ_I64(t, evcat_check(&counts_catalog, &report), EVCAT_OK);
}

static void t_counts_lock_matches_catalog(ctest_t *t) {
    evcat_lock_report report;
    evcat_lock_rc rc = evcat_lock_check(&counts_catalog, counts_lock, counts_lock_len, &report);
    CHECK_EQ_STR(t, report.expected, "");
    CHECK_EQ_I64(t, rc, EVCAT_LOCK_OK);
}

CTEST_SUITE("counts_lock",
            {"counts_catalog_layout_holds", t_counts_catalog_layout_holds},
            {"counts_lock_matches_catalog", t_counts_lock_matches_catalog})
```

### 4.2 The module: `systems/demo_tally/counts/counter/`

| File | Written by | Replaced when G4 exists |
|---|---|---|
| `counter.h` | author | no |
| `src/counter_on.c` | author: handlers | no |
| `src/counter_fold.c` | author: typed folds | no |
| `src/counter_glue.h`, `src/counter_glue.c` | author now, in the fixed shape below | yes, generated |
| `tests/counter_test.c`, `tests/counter_fuzz.c` | author | no |

`counter.h` (the module's public header: its descriptor and the state other modules of `counts` may read):

```c
#ifndef SYSTEMS_DEMO_TALLY_COUNTS_COUNTER_COUNTER_H
#define SYSTEMS_DEMO_TALLY_COUNTS_COUNTER_COUNTER_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"

typedef struct {
    int64_t total[COUNTS_COUNTERS];
    uint64_t changes;
} counter_totals;

_Static_assert(sizeof(counter_totals) == 520, "the totals state is 520 bytes");

extern const ev_module counter_module;

#endif
```

`src/counter_glue.h`:

```c
#ifndef SYSTEMS_DEMO_TALLY_COUNTS_COUNTER_SRC_COUNTER_GLUE_H
#define SYSTEMS_DEMO_TALLY_COUNTS_COUNTER_SRC_COUNTER_GLUE_H

#include "lib/rt/evcontract/evcontract.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"
#include "systems/demo_tally/counts/counter/counter.h"

const counter_totals *counter_read_totals(const ev_view *view);
counts_added *counter_emit_added(ev_out *out);
counts_refused *counter_emit_refused(ev_out *out);

void counter_on_add(const ev_view *view, const ev_head *head, const counts_add *event, ev_out *out);
void counter_totals_on_added(counter_totals *state, const ev_head *head, const counts_added *event);

#endif
```

`src/counter_glue.c` (the fixed shape; section 5 states it rule by rule):

```c
#include "systems/demo_tally/counts/counter/src/counter_glue.h"

static const ev_emit counter_add_emits[] = {
    {.kind = COUNTS_ADDED, .most = 1},
    {.kind = COUNTS_REFUSED, .most = 1},
};

static const ev_handler counter_handlers[] = {
    {.kind = COUNTS_ADD, .emits = counter_add_emits,
     .emit_count = sizeof counter_add_emits / sizeof counter_add_emits[0]},
};

static const ev_read counter_reads[] = {
    {.selector = "counts.totals", .state_bytes = sizeof(counter_totals)},
};

static const uint16_t counter_totals_kinds[] = {COUNTS_ADDED};

static void counter_fold_totals(void *state, const ev_head *head, const void *payload) {
    switch (head->kind) {
    case COUNTS_ADDED:
        if (head->len >= sizeof(counts_added)) counter_totals_on_added(state, head, payload);
        return;
    default:
        return;
    }
}

static const ev_selector counter_selectors[] = {
    {.name = "counts.totals", .state_bytes = sizeof(counter_totals), .fold = counter_fold_totals,
     .kinds = counter_totals_kinds, .kind_count = sizeof counter_totals_kinds / sizeof counter_totals_kinds[0]},
};

static void counter_handle(const ev_view *view, const ev_head *head, const void *payload, ev_out *out) {
    switch (head->kind) {
    case COUNTS_ADD:
        if (head->len >= sizeof(counts_add)) counter_on_add(view, head, payload, out);
        return;
    default:
        return;
    }
}

const ev_module counter_module = {
    .name = "counts.counter",
    .handle = counter_handle,
    .handlers = counter_handlers,
    .handler_count = sizeof counter_handlers / sizeof counter_handlers[0],
    .reads = counter_reads,
    .read_count = sizeof counter_reads / sizeof counter_reads[0],
    .selectors = counter_selectors,
    .selector_count = sizeof counter_selectors / sizeof counter_selectors[0],
};

const counter_totals *counter_read_totals(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(counter_totals));
}

counts_added *counter_emit_added(ev_out *out) {
    return ev_reserve(out, COUNTS_ADDED, sizeof(counts_added));
}

counts_refused *counter_emit_refused(ev_out *out) {
    return ev_reserve(out, COUNTS_REFUSED, sizeof(counts_refused));
}
```

`src/counter_on.c` (what the author really writes):

```c
#include <stdbool.h>
#include <stdint.h>

#include "systems/demo_tally/counts/counter/src/counter_glue.h"

static void refuse(ev_out *out, const counts_add *event, uint16_t reason) {
    counts_refused *refused = counter_emit_refused(out);
    if (refused == NULL) return;
    refused->ticket = event->ticket;
    refused->counter = event->counter;
    refused->reason = reason;
    ev_commit(out);
}

static void confirm(ev_out *out, const counts_add *event, int64_t total) {
    counts_added *added = counter_emit_added(out);
    if (added == NULL) return;
    added->ticket = event->ticket;
    added->total = total;
    added->counter = event->counter;
    ev_commit(out);
}

static bool total_fits(int64_t total) {
    return total >= -COUNTS_TOTAL_LIMIT && total <= COUNTS_TOTAL_LIMIT;
}

void counter_on_add(const ev_view *view, const ev_head *head, const counts_add *event, ev_out *out) {
    const counter_totals *totals = counter_read_totals(view);
    int64_t total;
    (void)head;
    if (event->counter > COUNTS_COUNTERS) {
        refuse(out, event, COUNTS_REFUSED_UNKNOWN);
        return;
    }
    total = totals->total[event->counter - 1u] + event->amount;
    if (!total_fits(total)) {
        refuse(out, event, COUNTS_REFUSED_FULL);
        return;
    }
    confirm(out, event, total);
}
```

The handler needs no checks of `counter >= 1`, of the amount's range or of the reserved bytes: `validate` ran on
the event before any handler saw it.

`src/counter_fold.c`:

```c
#include "systems/demo_tally/counts/counter/src/counter_glue.h"

void counter_totals_on_added(counter_totals *state, const ev_head *head, const counts_added *event) {
    (void)head;
    state->total[event->counter - 1u] = event->total;
    state->changes++;
}
```

`BUCK`:

```python
load("@gate//rules:c.bzl", "c_fuzz", "c_library", "c_test")

c_library(
    name = "counter",
    srcs = glob(["src/*.c"]),
    headers = ["counter.h"] + glob(["src/*.h"]),
    deps = ["//lib/rt/evcontract:evcontract"],
    exported_deps = ["//lib/rt/evdecl:evdecl", "//systems/demo_tally/counts/catalog:catalog"],
    visibility = ["PUBLIC"],
)

c_test(
    name = "counter_test",
    srcs = ["tests/counter_test.c"],
    deps = [":counter", "//lib/rt/evtest:evtest"],
)

c_fuzz(
    name = "counter_fuzz",
    srcs = ["tests/counter_fuzz.c"],
    deps = [":counter", "//lib/rt/evtest:evtest"],
)
```

### 4.3 The test: `tests/counter_test.c`

```c
#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"
#include "systems/demo_tally/counts/counter/counter.h"

enum { BENCH_BYTES = 65536, AREA_BYTES = 4096 };

static _Alignas(64) unsigned char bench_storage[BENCH_BYTES];
static const ev_module *const bench_modules[] = {&counter_module};
static const ev_subsystem bench_subsystem = {
    .name = "counts", .catalog = &counts_catalog, .modules = bench_modules, .module_count = 1};

static bool open_bench(evtest *bench) {
    evtest_config config = {.subsystem = &bench_subsystem, .module = "counts.counter", .storage = bench_storage,
                            .storage_bytes = sizeof bench_storage, .area_bytes = AREA_BYTES};
    evwire_report report;
    return evtest_bytes(&config) <= sizeof bench_storage && evtest_open(bench, &config, &report) == EVTEST_OK;
}

static evtest_rc deliver_add(evtest *bench, uint32_t counter, int32_t amount) {
    counts_add add = {.ticket = 7, .counter = counter, .amount = amount};
    evtest_event event = {.kind = COUNTS_ADD, .len = sizeof add, .payload = &add, .time_us = 1000};
    return evtest_deliver(bench, &event);
}

static evtest_rc fold_added(evtest *bench, uint32_t counter, int64_t total) {
    counts_added added = {.ticket = 3, .total = total, .counter = counter};
    evtest_event event = {.kind = COUNTS_ADDED, .len = sizeof added, .payload = &added, .time_us = 900};
    return evtest_fold(bench, &event);
}

static void check_only_output(ctest_t *t, const evtest *bench, uint16_t kind, const void *expected, uint32_t bytes) {
    const void *payload = NULL;
    const ev_head *head = evtest_output(bench, 0, &payload);
    CHECK_EQ_U64(t, evtest_output_count(bench), 1);
    CHECK(t, head != NULL);
    if (head == NULL) return;
    CHECK_EQ_U64(t, head->kind, kind);
    CHECK_EQ_MEM(t, payload, head->len, expected, bytes);
}

static void t_add_to_empty_counter_confirms_amount(ctest_t *t) {
    evtest bench;
    counts_added expected = {.ticket = 7, .total = 25, .counter = 3};
    CHECK(t, open_bench(&bench));
    CHECK_EQ_I64(t, deliver_add(&bench, 3, 25), EVTEST_OK);
    check_only_output(t, &bench, COUNTS_ADDED, &expected, sizeof expected);
}

static void t_add_builds_on_folded_total(ctest_t *t) {
    evtest bench;
    counts_added expected = {.ticket = 7, .total = 15, .counter = 3};
    CHECK(t, open_bench(&bench));
    CHECK_EQ_I64(t, fold_added(&bench, 3, 40), EVTEST_OK);
    CHECK_EQ_I64(t, deliver_add(&bench, 3, -25), EVTEST_OK);
    check_only_output(t, &bench, COUNTS_ADDED, &expected, sizeof expected);
}

static void t_add_to_counter_past_64_is_refused_unknown(ctest_t *t) {
    evtest bench;
    counts_refused expected = {.ticket = 7, .counter = 65, .reason = COUNTS_REFUSED_UNKNOWN};
    CHECK(t, open_bench(&bench));
    CHECK_EQ_I64(t, deliver_add(&bench, 65, 1), EVTEST_OK);
    check_only_output(t, &bench, COUNTS_REFUSED, &expected, sizeof expected);
}

static void t_add_past_total_limit_is_refused_full(ctest_t *t) {
    evtest bench;
    counts_refused expected = {.ticket = 7, .counter = 2, .reason = COUNTS_REFUSED_FULL};
    CHECK(t, open_bench(&bench));
    CHECK_EQ_I64(t, fold_added(&bench, 2, COUNTS_TOTAL_LIMIT), EVTEST_OK);
    CHECK_EQ_I64(t, deliver_add(&bench, 2, 1), EVTEST_OK);
    check_only_output(t, &bench, COUNTS_REFUSED, &expected, sizeof expected);
}

static void t_folded_added_sets_total(ctest_t *t) {
    evtest bench;
    uint32_t bytes = 0;
    const counter_totals *totals;
    CHECK(t, open_bench(&bench));
    CHECK_EQ_I64(t, fold_added(&bench, 5, -12), EVTEST_OK);
    totals = evtest_state(&bench, "counts.totals", &bytes);
    CHECK(t, totals != NULL && bytes == sizeof(counter_totals));
    if (totals == NULL) return;
    CHECK_EQ_I64(t, totals->total[4], -12);
    CHECK_EQ_U64(t, totals->changes, 1);
}

static void t_add_with_counter_zero_is_invalid(ctest_t *t) {
    evtest bench;
    CHECK(t, open_bench(&bench));
    CHECK_EQ_I64(t, deliver_add(&bench, 0, 1), EVTEST_INVALID);
}

CTEST_SUITE("counter",
            {"add_to_empty_counter_confirms_amount", t_add_to_empty_counter_confirms_amount},
            {"add_builds_on_folded_total", t_add_builds_on_folded_total},
            {"add_to_counter_past_64_is_refused_unknown", t_add_to_counter_past_64_is_refused_unknown},
            {"add_past_total_limit_is_refused_full", t_add_past_total_limit_is_refused_full},
            {"folded_added_sets_total", t_folded_added_sets_total},
            {"add_with_counter_zero_is_invalid", t_add_with_counter_zero_is_invalid})
```

`tests/counter_fuzz.c` opens the same bench once, takes the fuzzer's bytes as a `counts.add` payload (kind fixed,
`len` = input size up to `COUNTS_ADD_BYTES + COUNTS_LABEL_MAX`) and delivers it; the only allowed results are
`EVTEST_OK` and `EVTEST_INVALID`, and an `EVTEST_OK` must leave exactly one output.

### 4.4 The system declaration: `systems/demo_tally/system/`

```c
#include "systems/demo_tally/system/tally_system.h"

#include "systems/demo_tally/counts/catalog/counts_catalog.h"
#include "systems/demo_tally/counts/counter/counter.h"

static const ev_module *const counts_modules[] = {&counter_module};

static const ev_subsystem tally_subsystems[] = {
    {.name = "counts", .catalog = &counts_catalog, .modules = counts_modules,
     .module_count = sizeof counts_modules / sizeof counts_modules[0]},
};

const ev_system tally_system = {
    .name = "tally",
    .subsystems = tally_subsystems,
    .subsystem_count = sizeof tally_subsystems / sizeof tally_subsystems[0],
    .step_bytes = 1024,
};
```

`kiosk_system` is the same with `.foreign = &kiosk_foreign`, `.inputs = {DESK_ASK}`, `.outlets = {DESK_ANSWER}`,
`.step_bytes = 1024` and `.inbox_bytes = 8192`.

### 4.5 The application: `systems/demo_root/app/`

```c
#include "systems/demo_root/app/demo_app.h"

#include "systems/demo_kiosk/foreign/kiosk_foreign.h"
#include "systems/demo_kiosk/system/kiosk_system.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"
#include "systems/demo_tally/system/tally_system.h"

static const ev_system *const demo_systems[] = {&kiosk_system, &tally_system};

static const ev_route demo_routes[] = {
    {.from = DEMO_KIOSK, .to = DEMO_TALLY, .kind = KIOSK_FOREIGN_COUNTS_ADD},
    {.from = DEMO_TALLY, .to = DEMO_KIOSK, .kind = COUNTS_ADDED},
    {.from = DEMO_TALLY, .to = DEMO_KIOSK, .kind = COUNTS_REFUSED},
};

const ev_application demo_application = {
    .name = "demo",
    .systems = demo_systems,
    .system_count = sizeof demo_systems / sizeof demo_systems[0],
    .routes = demo_routes,
    .route_count = sizeof demo_routes / sizeof demo_routes[0],
};
```

`demo_app.h` declares `enum { DEMO_KIOSK = 0, DEMO_TALLY = 1 };` and `extern const ev_application
demo_application;`. Its test `demo_wiring_test` requires `evwire_check` in strict mode to return `EVWIRE_OK`.

### 4.6 What `desk.desk` adds

The kiosk catalogs, layouts and locks:

| Catalog | Index | Entry | Fixed part (offset) | Tail | Border |
|---|---|---|---|---|---|
| `kiosk.desk` (scope 1) | 0 | `desk.ask` | `request u32` (0) 0..255, `counter u32` (4), `amount i32` (8), `label_bytes u16` (12) tail part 0..32, `reserved u8[2]` (14) | text 32 | internal |
| | 1 | `desk.waiting` | `request u32` (0) 0..255, `reserved u32` (4) | none | internal |
| | 2 | `desk.answer` | `total i64` (0), `counter u32` (8), `request u32` (12) 0..255, `outcome u16` (16) 1..5, `reserved u8[6]` (18) | none | internal |
| `kiosk.foreign` (15) | 0, 1, 2 | `counts.add`, `counts.added`, `counts.refused` | the `tally.counts` entries | | |

```
lock 1 kiosk.desk 1
0 desk.ask aebc44cccc6177ac1575998eb319f0b723b36e94e3c49d7ede6bb1d5d42f0a1f
1 desk.waiting b6e61708216d22719a558dd26858d042e7f014136a5fbca3e26e55169b1cdab4
2 desk.answer fc76689c40c499eae02a2c2169c7c03f578f5bdde7345f86312ac4f81ad28893
head 3 f0dafa62727208bb3235e9cb4ea571ada5dd8cddc23bd20fce45eca009051934
```

```
lock 1 kiosk.foreign 15
0 counts.add a69b98f7ec1fcceefe3da76f9e9f1448e142bdf839f7cc9398055f90922300e2
1 counts.added fcad59fda1f40cb148566d962e56749ae54d740d836f3e047443bd0ea93b68e1
2 counts.refused 59ab35df6fedd4cdb9b7b6e861fec005ba79e0d9f618d19be19606eaedf32348
head 3 2f30c39eab2b295a871d5ed877467ec6b7869e5e3d825bb53165f20fd3a3d08c
```

`systems/demo_kiosk/foreign/kiosk_foreign.h` names the foreign kinds:

```c
enum {
    KIOSK_FOREIGN_COUNTS_ADD = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 0,
    KIOSK_FOREIGN_COUNTS_ADDED = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 1,
    KIOSK_FOREIGN_COUNTS_REFUSED = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 2
};

extern const ev_foreign_catalog kiosk_foreign;
```

Behaviour: `desk.ask` with a request already in `desk.book` answers outcome 5 (duplicate); with `counter` 0 or
above 1,000, or an amount outside ±1,000, answers outcome 4 (rejected) at once; otherwise emits `counts.add`
(ticket = request, label copied) and `desk.waiting`. `counts.added` answers outcome 1 with the total;
`counts.refused` answers 2 (full) or 3 (unknown counter). `desk.book` folds `desk.ask` (marks the request seen),
`desk.waiting` (waiting + 1) and `desk.answer` (marks it answered; waiting − 1 for outcomes 1 to 3). Its state is
`{uint64_t seen[4]; uint64_t answered[4]; uint32_t waiting; uint32_t reserved;}`, 72 bytes.

The tail and the foreign emit add three glue functions of a fixed shape:

```c
counts_add *desk_emit_counts_add(ev_out *out, uint32_t label_bytes) {
    return ev_reserve(out, KIOSK_FOREIGN_COUNTS_ADD, COUNTS_ADD_BYTES + label_bytes);
}

uint8_t *desk_counts_add_label(counts_add *event) {
    void *tail = event + 1;
    return tail;
}

const uint8_t *desk_ask_label(const desk_ask *event) {
    const void *tail = event + 1;
    return tail;
}
```

## 5. Dispatcher, typed emit and typed read before the generator

### 5.1 Choice

Hand-written code in a fixed shape, in two files per module (`src/<module>_glue.h`, `src/<module>_glue.c`),
that G4 later generates instead. A table-driven form was rejected: it needs `const void *` handlers or casts of
function pointers, which the structure gate reports as conversions (`gate/docs/structure.md`, "Conversions"), and
it gives no compile-time typing of payloads.

### 5.2 What a module author writes

1. In `<module>.h`: the descriptor `extern const ev_module <module>_module;` and the state structs of its
   selectors.
2. In `src/<module>_on.c`: one function per handled kind, `void <module>_on_<event>(const ev_view *view, const
   ev_head *head, const <entry> *event, ev_out *out)`. It reads state only through `<module>_read_<selector>`,
   emits only through `<module>_emit_<entry>` followed by `ev_commit`, and returns after a NULL from an emit
   function.
3. In `src/<module>_fold.c`: one function per (selector, kind), `void <module>_<selector>_on_<event>(<state>
   *state, const ev_head *head, const <entry> *event)`.
4. In the glue, by the template of section 4.2, nothing else:

| Glue item | Shape |
|---|---|
| emit table per handler | `static const ev_emit <module>_<event>_emits[]`, one row per emitted kind with `most` |
| handler table | `static const ev_handler <module>_handlers[]`, one row per handled kind |
| read table | `static const ev_read <module>_reads[]`, rows `{.selector = "<name>", .state_bytes = sizeof(<state>)}` |
| selector kinds and fold dispatcher | `static const uint16_t <module>_<selector>_kinds[]`; `static void <module>_fold_<selector>(...)` with one `case` per kind, each `if (head->len >= sizeof(<entry>)) <typed fold>(state, head, payload); return;` |
| selector table | `static const ev_selector <module>_selectors[]` |
| dispatcher | `static void <module>_handle(...)` with one `case` per handled kind, each `if (head->len >= sizeof(<entry>)) <typed handler>(view, head, payload, out); return;`, and `default: return;` |
| descriptor | `const ev_module <module>_module = {...}`, the only non-static object |
| read accessor | `const <state> *<module>_read_<selector>(const ev_view *view)` returning `ev_view_state(view, <k>, sizeof(<state>))` where `k` is the row of that selector in the read table |
| emit function | `<entry> *<module>_emit_<entry>(ev_out *out)` returning `ev_reserve(out, <KIND>, sizeof(<entry>))`; for an entry with a tail, a second parameter `uint32_t tail_bytes` and length `<ENTRY>_BYTES + tail_bytes` |
| tail accessor | `<const> uint8_t *<module>_<entry>_<tail>(<const> <entry> *event)` through `void *tail = event + 1` |

The tables are the declared wiring of the module. When G4 exists, the same lists move into the build file and the
generator writes both glue files from them.

### 5.3 Undeclared emits and reads fail, never silently

| Mistake | Where it fails |
|---|---|
| emitting a kind that has no emit function | build: the function does not exist |
| an emit function for a kind that no handler declares | `tools/evborders.py`, rule `glue-emit-undeclared`; at run time the step is refused with `EV_REFUSED_UNDECLARED_EMIT`, stored, and the module's tests fail |
| emitting a declared kind from a handler that does not declare it | run time: refused with `EV_REFUSED_UNDECLARED_EMIT` (the check is per handler), so the handler's test fails |
| emitting more than `most` | run time: `EV_REFUSED_TOO_MANY_EMITS` |
| reading a selector that has no accessor | build |
| calling `ev_reserve` or `ev_view_state` outside the glue | `tools/evborders.py`, rule `raw-contract-call` |
| a read accessor whose index or size does not match its row | `tools/evborders.py`, rule `glue-read-mismatch` |
| a read row naming a selector of another subsystem, an unknown one, or with the wrong size | wiring check: `EVWIRE_READ_OUTSIDE`, `EVWIRE_UNKNOWN_SELECTOR`, `EVWIRE_READ_SIZE` |
| a dispatcher `case` for a kind that has no handler row, or a handler row without a `case` | `tools/evborders.py`, rules `dispatch-undeclared`, `handler-without-case` |
| a handled or emitted kind that the system does not know, or an internal kind of another subsystem | wiring check: `EVWIRE_UNKNOWN_KIND`, `EVWIRE_INTERNAL_CROSSES` |

## 6. Interim checks

All three are written so that the gate can take them over: the C checks keep running inside the product; the
Python checks are the gate's G1, G3 and G4 judges in waiting, reading the same files the gate will read.

| Check | Where it runs | Reads | Fails on |
|---|---|---|---|
| Wiring | `evwire_check` inside `evhost_open`, `evreplay_run`, `evtest_open`; the c_test `<root>/app/tests/<app>_wiring_test` of every application; fixtures in `lib/rt/evwire/tests` | the C declarations | every finding of 6.1 |
| Catalog lock | the c_test `<catalog dir>/tests/<name>_lock_test` of every catalog; `tools/evlock.py check` and `tools/evlock.py grows <base>` | the descriptor rows, the struct text, the lock file, the lock file on the base commit | 6.2 |
| Border | `tools/evborders.py` | `tools/evscopes.toml`, every `BUCK` under `systems/`, the module sources | 6.3 |

`tools/wave5-check.sh <base-rev>` runs `evlock.py check`, `evlock.py grows <base-rev>` and `evborders.py`, and
exits non-zero on any finding. Every wave 5 task's "done" includes it passing; the lead runs it before every
merge, next to the tests in both modes. The C checks run in every test run, so an agent cannot pass its tests
with a broken wiring or a stale lock; the Python checks compare with the base commit, so a lock edited to match a
changed struct fails at merge.

### 6.1 The wiring check

`evwire_check` returns the first finding in this order. "Strict only" findings are skipped in `EVWIRE_BENCH`.

| # | Finding | Name | When |
|---|---|---|---|
| 1 | `EVWIRE_ARG` | `declaration-malformed` | NULL where a pointer is needed, a list NULL with a count, a NULL `handle` or `fold`, scratch too small |
| 2 | `EVWIRE_TOO_MANY` | `too-many` | a limit of `evdecl.h` passed: systems, subsystems, modules per subsystem, handlers, emits, `most` 0 or above 64, reads, selectors, selector kinds, routes, inputs, outlets; `state_bytes` 0 or above the cap |
| 3 | `EVWIRE_NAME` | `name-malformed` | a system, subsystem, module or selector name breaks the grammar or its prefix rule |
| 4 | `EVWIRE_NAME_TWICE` | `name-twice` | two systems, two modules of a system or two selectors of a subsystem with one name |
| 5 | `EVWIRE_CATALOG` | `catalog-layout` | `evcat_check` or `evcat_foreign_check` fails (`report.catalog`) |
| 6 | `EVWIRE_SCOPE` | `scope-taken` | two subsystems of a system with one scope; a subsystem catalog with scope 0 or 15 |
| 7 | `EVWIRE_FOREIGN` | `foreign-not-owned` | strict only: a foreign entry whose catalog is not a subsystem catalog of another system of the application |
| 8 | `EVWIRE_UNKNOWN_KIND` | `kind-unknown` | a kind in a handler, emit, selector, input, outlet or route that has no entry in its system |
| 9 | `EVWIRE_RUNTIME_KIND` | `runtime-kind-emitted` | a module handles or emits a kind of scope 0, or a system lists one as input or outlet |
| 10 | `EVWIRE_HANDLER_TWICE` | `handler-twice` | a module with two handler rows for one kind, or one emit kind twice in a row's list |
| 11 | `EVWIRE_INTERNAL_CROSSES` | `internal-event-crosses-subsystem` | a module or selector of scope `s` handles, emits or folds an internal entry of scope `t ≠ s` (1 to 5); a route with an internal kind |
| 12 | `EVWIRE_UNKNOWN_SELECTOR` | `selector-unknown` | a read names no selector of the system |
| 13 | `EVWIRE_READ_OUTSIDE` | `read-outside-subsystem` | a read names a selector of another subsystem |
| 14 | `EVWIRE_READ_SIZE` | `read-size` | a read's `state_bytes` differs from the selector's |
| 15 | `EVWIRE_ROUTE` | `route-malformed` | `from` or `to` out of range or equal; the kind is not an external entry of `from` or a foreign entry of `from`; the target has no own or foreign entry that is the same entry (same catalog and index); a route listed twice |
| 16 | `EVWIRE_CROSS_WITHOUT_LINK` | `cross-system-without-link` | strict only: a module of system S emits a foreign kind with no route from S, or a module or selector of S consumes a foreign kind that no route delivers into S |
| 17 | `EVWIRE_NO_SUBSCRIBER` | `event-without-subscriber` | strict only: a kind a module of S emits, or an input of S, with no handler, selector, route from S or outlet of S, and an entry that is not `EV_RECORDED_ONLY` |
| 18 | `EVWIRE_CYCLE` | `cascade-cycle` | the graph with an edge k → j for every handler row of k that may emit j has a cycle; `kind` is a kind on it |
| 19 | `EVWIRE_STEP_BUDGET` | `step-budget-exceeded` | strict only: for some input of S, the bound `B` below plus `EV_STEP_REFUSAL_BYTES` exceeds `step_bytes`; `bytes` is the bound, `limit` the budget |
| 20 | `EVWIRE_INBOX` | `inbox-too-small` | `step_bytes` 0 or above `EV_MAX_STEP_BYTES`; a system with inputs whose `inbox_bytes` is below `evplan_largest_input` or above the cap |

The bound. For a kind `k` of system S, `rec(k)` is `48 + round8(fixed + tail max)`. The cascade bound is
`C(k) = rec(k) + Σ over handler rows h of k in S, Σ over (j, most) in h: most × C(j)`, computed without recursion
in reverse topological order (Kahn's algorithm over the graph of check 18), with saturating 64-bit sums. The bound
of a step started by a driver input `k` is `C(k)`; for a routed input it is `C(k) + 16` (a RECEIVED record is 16
bytes longer). This is `step-budget-exceeded` of G5 as a byte count, and check 18 is its `cascade-cycle`; both
replace today's start-up rules (`RXW_RANK_CYCLE`, `RXW_QUEUE_BOUND` in `lib/rt/rxwire/rxwire.h`).

### 6.2 The catalog lock check

| Part | Where | What it proves |
|---|---|---|
| layout | `evcat_check` in the lock test | no implicit padding, aligned fields, tail rules, the 64 KB cap; offsets come from `offsetof`, so the compiler confirms them |
| lock matches catalog | `evcat_lock_check` in the lock test | the lock file equals what the rows hash to: `entry-changed`, `entry-removed`, `entry-reordered`, `lock-stale` |
| rows match structs | `tools/evlock.py lint` | in each catalog `.c`, every field row's name equals the member in its `offsetof`, its scalar equals the member's type (`uint8_t` … `int64_t`), its `count` the array length, and the rows list every member in struct order; findings `row-name`, `row-type`, `row-count`, `row-missing` |
| hash from the struct text | `tools/evlock.py check` | an independent Python implementation builds the canonical text from the struct text and the rows' tail data, and compares the hashes with the lock: the C and Python implementations must agree, which is what the gate's G3 scanner will do |
| only grows | `tools/evlock.py grows <base-rev>` | every lock file on the base commit is, line for line, a prefix of the current one apart from its head line; a removed lock file fails; finding `lock-not-extending-base` |

A catalog without a lock file or without a `*_lock_test` target in its `BUCK` is a finding of
`tools/evborders.py` (`catalog-without-lock`). The same holds for a foreign catalog.

### 6.3 The border check

`tools/evscopes.toml` (product-owned now; G1's gate-owned scope file later, with the same content):

```toml
[[application]]
name = "demo"
root = "systems/demo_root"
systems = ["systems/demo_kiosk", "systems/demo_tally"]

[libraries]
module_may_use = ["lib/rt/evcontract", "lib/rt/evdecl", "lib/base/core", "lib/fmt", "lib/ds"]
test_may_use = ["lib/rt/evtest", "lib/rt/evcat", "lib/sim"]
```

Paths: `systems/<S>/<B>/catalog` is a catalog, `systems/<S>/<B>/<M>` a module, `systems/<S>/foreign` the
foreign catalog, `systems/<S>/system` the system declaration, everything under an application `root` the
composition. `tools/evborders.py` reads each `BUCK` with Python's `ast` (Starlark is parsed as Python syntax;
`deps` and `exported_deps` must be literal lists) and reports:

| Finding | When |
|---|---|
| `target-without-scope` | a target under `systems/` that is in no declared system or application root |
| `module-reaches-host` | a module or catalog library depends on something under `lib/` outside `module_may_use` (for example `lib/rt/evhost`, `lib/io`, `lib/sim`) |
| `crosses-subsystem` | a module depends on anything of another subsystem except its `catalog` target |
| `crosses-system` | a module, catalog or system declaration depends on anything of another system except a `catalog` target; a foreign catalog depends on anything of another system except a `catalog` target |
| `test-reaches-component` | a module's test depends on another module or a system declaration (tests use `evtest` and catalogs only) |
| `catalog-without-lock` | a catalog or foreign catalog directory without a `*.lock` file, a `c_embed` of it, or a `*_lock_test` |
| `application-without-wiring-test` | an application root without `app/tests/*_wiring_test.c` registered as a `c_test` |
| `raw-contract-call` | `ev_reserve(` or `ev_view_state(` in a module source other than `src/*_glue.c` |
| `glue-emit-undeclared` | in a glue file, a kind passed to `ev_reserve` that is in no `ev_emit` row of the same file |
| `glue-read-mismatch` | an accessor's `ev_view_state(view, k, sizeof(T))` where row `k` of the read table does not say `sizeof(T)` |
| `dispatch-undeclared`, `handler-without-case` | a `case` of the dispatcher (or a fold dispatcher) without its row, or a row without its `case` |

The source rules are textual and rely on the fixed shape of section 5.2; a glue file that does not match the
shape is itself a finding (`glue-shape`).

## 7. The raw event file

### 7.1 Header

One kfs file, little-endian everywhere.

| Offset | Bytes | Field |
|---|---|---|
| 0 | 8 | magic, the ASCII bytes `SIMPLEEV` |
| 8 | 4 | format version, 1 |
| 12 | 4 | header bytes, 64 |
| 16 | 4 | `group_max`: the largest group, COMMIT excluded |
| 20 | 4 | frame bytes, 16 |
| 24 | 36 | zero |
| 60 | 4 | CRC-32C of bytes 0 to 59 |

It is written once, with `replace`, when the file is created.

### 7.2 Records

Every record starts 8-aligned with a 16-byte frame:

| Offset | Bytes | Field |
|---|---|---|
| 0 | 4 | CRC-32C of bytes `[4, size)` |
| 4 | 4 | `size`, the whole record, a multiple of 8 |
| 8 | 2 | system number (index + 1); 0 for OPEN and COMMIT |
| 10 | 1 | type: 1 EVENT, 2 RECEIVED, 3 OPEN, 4 COMMIT |
| 11 | 1 | zero |
| 12 | 4 | detail: the origin system number for RECEIVED, the body bytes for OPEN, else 0 |

| Type | After the frame | Size |
|---|---|---|
| EVENT | the 32-byte head at 16, payload at 48, zero padding to 8 | `48 + round8(len)` |
| RECEIVED | `origin_seq u64` at 16, `origin_offset u64` at 24, head at 32, payload at 64, zero padding | `64 + round8(len)` |
| OPEN | the body at 16, zero padding | `16 + round8(body bytes)`, body at most 16,384 |
| COMMIT | `group_bytes u32` at 16, `records u32` at 20, `group_number u64` at 24 | 32 |

A record is valid when: `size` is at least 16, a multiple of 8, at most `RAWFILE_MAX_RECORD_BYTES`, and fits the
bytes present; the CRC matches; the type is known; zero fields are zero; for EVENT and RECEIVED the head's
`reserved` is 0, `len` at most `EV_MAX_PAYLOAD_BYTES`, `size` equals the formula and padding is zero; for
RECEIVED the origin system is not 0; for COMMIT `size` is 32 and system 0. Event records carry their `seq`, so
nothing else numbers them.

OPEN body, written by the host at every start:

| Offset | Bytes | Field |
|---|---|---|
| 0 | 2 | system count `n`; then 6 zero bytes |
| 8 | per system | 48 bytes of name, zero-padded; `u16` catalog count `c`; 6 zero bytes; then `c` × {`u16` scope, 2 zero bytes, `u32` entry count, 32 bytes chain head} |

The catalogs of a system are listed in scope order: 0 (`rt`), its subsystems, 15 (foreign) when it has one.

### 7.3 Reading, torn tails and corruption

The reader walks records from byte 64, keeping `C`, the end of the last valid COMMIT (64 at first), and the
records since `C` in its buffer. A valid COMMIT whose `group_bytes` equals the bytes since `C`, whose `records`
equals their count and whose `group_number` is the previous one plus 1 closes a group: its records are visited in
order and `C` moves past the COMMIT. Bytes since `C` above `group_max` without a COMMIT make the file corrupt.

When the walk meets the end of the file, or a record that is not valid at offset `p`:

| Situation | Verdict |
|---|---|
| `p` equals the file size | clean end |
| the tail `[C, end)` is at most `group_max + 32` bytes and does not end in a valid COMMIT whose `group_bytes` is `end - 32 - C` | torn tail: one `truncate` to `C`, `torn_bytes = end - C` |
| the tail is longer than one group | `RAWFILE_CORRUPT`, nothing changed |
| the tail ends in such a valid COMMIT (the group was written whole and is damaged inside) | `RAWFILE_CORRUPT`, nothing changed |
| a bad header (size below 64, magic, version, sizes, CRC, `group_max` out of range) | `RAWFILE_CORRUPT` |

The reasoning: `append_sync` writes one group at a time, and a crash or a failed append can leave only a prefix
of the last one (`lib/base/ports/ports.h`, `append_sync`; `lib/sim/simfs/simfs.h` models exactly that, through
`SIMFS_FAULT_TORN_APPEND`). A host that sees a failed write stops (decision 24), so at most one partial group can
follow the last COMMIT. A torn tail never loses a step that was acknowledged: outlets of a group are delivered only
after its `append_sync` returned OK.

### 7.4 Catalog identity

An OPEN record names, per system, the length and chain head of each catalog. At open, for every OPEN record in
the file, system `i` must be the application's system `i` by name (else `EVHOST_SYSTEMS`), and for each listed
catalog this build's catalog of that scope must be at least as long, with `evcat_head(catalog, length)` equal to
the stored head (else `EVHOST_CATALOG`). Since catalogs only grow, a file written by an older build always opens
in a newer one, and a forked catalog never does.

### 7.5 The write path of one step and one group

1. `evhost_run` picks system S and an input; reads the wall clock once.
2. `evstep_run` writes the input record at the end of the group area, then processes the step in place; every
   committed event is sealed at `ev_commit`. On a refusal the step is cut back to the input and the refusal
   record is sealed.
3. More steps follow while the group has room and `group_steps` is not reached.
4. `rawfile_commit` writes the COMMIT record after the last step and calls `append_sync` once for the group.
5. On OK: `synced_end` moves; outlets of the group are delivered in file order; link cursors may now read the
   group; a refused system is refolded; the area is reset.
6. On a failure the host closes. Nothing of the group has been delivered.

| Crash during | File after | Next open |
|---|---|---|
| steps being built (nothing written) | old content | recovers the old state; the inputs of the group are lost and were never acknowledged |
| `append_sync` | old content, or old plus a prefix of the group, or old plus the whole group | cuts the prefix, or keeps the whole group |
| delivering outlets | the whole group | keeps it; some outlets may not have been delivered (section 7.6) |
| the cut at open (`truncate`) | old length or the cut length | cuts again if needed |
| creating the file (`replace`) | absent or the whole header | creates again, or opens an empty file |

### 7.6 Room left for later phases

| Later need | Room left now |
|---|---|
| outlets lost by a crash after the sync (phase 2 drivers) | outlets are ordinary stored events; a driver can be given the outlets after a sequence number it acknowledged. `plan/wave5/host.md` designs it. |
| links between machines | RECEIVED records carry the origin system and `seq`, so duplicates can be dropped by (stream, seq); OPEN records carry catalog identities for the prefix check of architecture §6.2 |
| splitting the file, archive | `origin_offset` is a byte offset in this file; a split file will need it relative to its part. Nothing else depends on one file. |
| snapshots | each system's selector states are one contiguous region of the plan; a snapshot is a copy of it with the `seq` and file offset it reflects |
| threads | systems share only the group area and the file; a later design can give each thread its own area and serialise only the commit |
| per-person encryption, blobs, workers | nothing in the format prevents them; not designed here |

### 7.7 Crash-point tests on `lib/sim/simfs`

In `lib/rt/rawfile/tests` (task T513):

| Test | Fault | Expected |
|---|---|---|
| `create_crash_at_each_step_leaves_no_partial_header` | `SIMFS_FAULT_CRASH` k = 1..4 during the creating `replace` | reopen creates the file again or opens it empty |
| `commit_crash_at_append_keeps_old_groups` | `CRASH` at the append step | reopen sees the old groups only, no cut |
| `commit_crash_at_fsync_keeps_whole_group` | `CRASH` at the fsync step | reopen sees the new group whole |
| `torn_append_at_every_byte_is_cut` | `SIMFS_FAULT_TORN_APPEND` for every `j` from 0 to the size of a three-record group plus 31 | reopen cuts exactly `j` bytes (none when `j` is 0) and visits only the earlier groups |
| `cut_crash_cuts_again` | `CRASH` at either step of the cutting `truncate` | the next open cuts or finds it cut; same visits |
| `fsync_failure_closes_file` | `SIMFS_FAULT_FSYNC_IO` | `rawfile_commit` returns `RAWFILE_IO`, the file is closed, reopen has no trace of the group |
| `no_space_closes_file` | `SIMFS_FAULT_NO_SPACE` | `RAWFILE_NO_SPACE`, closed |
| `damaged_record_inside_file_is_corrupt` | one flipped byte in a committed record (file made with `replace`) | `RAWFILE_CORRUPT`, size unchanged |
| `long_uncommitted_tail_is_corrupt` | a tail longer than `group_max + 32` | `RAWFILE_CORRUPT` |
| `whole_group_with_bad_record_is_corrupt` | a group with a valid COMMIT at the end and a bad record inside | `RAWFILE_CORRUPT` |
| `read_only_open_changes_nothing` | a torn tail, `read_only` | torn bytes reported, `simfs_steps` unchanged |

A fuzz target `rawfile_open_fuzz` writes the fuzzer's bytes as the file with `replace` and opens it twice: no
crash, the result is `RAWFILE_OK` or `RAWFILE_CORRUPT`, and when the first open is OK the second visits the same
records and cuts nothing.

## 8. Replay

### 8.1 Recovery by folding (`evhost_open`)

1. Build the plan in strict mode; zero every state.
2. `rawfile_open` with a visit that does, per record:
   - OPEN: the system and catalog identity checks of 7.4.
   - EVENT or RECEIVED of system S: the kind must have an entry in S and pass `evcat_validate` (else
     `EVHOST_SEQUENCE`); its `seq` must be S's next number (else `EVHOST_SEQUENCE`); `evstep_fold` it; for
     RECEIVED, remember its origin offset as S's link position.
3. After the walk: each system's link cursor starts just after its remembered origin record (the cursor reads it
   once and checks its system and `seq`), or at byte 64 when S received nothing.
4. Commit a group holding one OPEN record.

No handler runs. A refused step is recovered the same way: the input and `rt.step_refused` are folded like any
other event, so the state equals the state of a host that never ran the refused part. The refold after a refusal
in `evhost_run` is steps 1 and 2 for one system, through a cursor over `[64, synced_end)`.

### 8.2 Verification replay (`evreplay_run`)

`evreplay` opens the file read-only (`rawfile_open` with `read_only`), builds a plan of its own in strict mode
and replays inside the visit:

1. A record that starts a step is an input: an EVENT with `cause` 0 or a RECEIVED. Anything else where a step
   must start is `EVREPLAY_ORPHAN`.
2. It runs `evstep_run` on its own area with the stored input: same system, kind, payload, `seq`, `time_us` and
   origin.
3. The produced step must equal the stored bytes: the next `result.bytes` bytes of the file from the input
   record on, compared record by record as the visit delivers them. The first differing byte ends the replay
   with `EVREPLAY_DIFFERENT`.
4. After a refused step it clears that system's states and refolds it from the file up to the end of the step,
   as the host does.

What is compared is everything a step wrote: frames, origins, heads (`len`, `kind`, `reserved`, `seq`, `cause`,
`time_us`), payloads, padding and CRCs. Because each step's state is the fold of all earlier records, a replay
that ends `EVREPLAY_SAME` also proves that the folded states equal those recovery builds; the exit tests compare
them anyway. A torn tail is reported (`torn_bytes`) and not replayed.

## 9. Phase 1 exit check

All in `systems/demo_root/exit/` (task T524), on `lib/sim/simfs` with `simclock` as the wall clock, in release
and under the sanitizers. The scenario: 64 asks from a seeded `simrng` (seed 11), requests 0 to 63, counters 1
to 70, amounts −900 to 900, labels of 0 to 32 bytes; group 128 KiB, window 72 KiB, `group_steps` 8. The harness
is the driver: it pushes asks, runs the host until idle, advances the clock 1 ms per run call, and records every
answer delivered. Each `ctest` test must finish within its 10-second limit (`gate/ctest/ctest.h`); the scenario
size is chosen for that and may be lowered only by the lead.

| Test | What it proves |
|---|---|
| `demo_run_answers_every_ask_once` | every request gets exactly one `desk.answer`; outcome and total equal a model computed in the test; `desk.book` and `counts.totals` equal the model |
| `answers_leave_only_after_their_sync` | at each `deliver` call, `simfs_fsyncs` is above its value before the group, and the answer's group is within `evhost_synced_end` |
| `cross_system_events_arrive_in_a_later_group` | for every RECEIVED record, its origin record lies in an earlier group (checked by walking the file) |
| `recovery_matches_live_state` | after the run a second host opened on the same simfs has byte-equal states and equal next numbers |
| `crash_at_every_write_point_recovers` | let K be `simfs_steps` of a clean run. For k = 1..K: a fresh simfs, `SIMFS_FAULT_CRASH` k, run until `EVHOST_IO`; reopen gives `EVHOST_OK`; `evreplay_run` gives `EVREPLAY_SAME` and its states equal the reopened host's; every answer delivered before the crash has its `desk.answer` record in the file; the harness pushes again every request not marked seen in `desk.book` and runs to idle; every request is then answered exactly once over both runs and the final `counts.totals` equals the clean run's |
| `torn_group_at_every_byte_recovers` | for each of the first four step groups of the clean run and every `j` from 0 to its size + 31: `SIMFS_FAULT_TORN_APPEND` `j`; reopen cuts exactly `j` bytes, replay is `EVREPLAY_SAME`, the continuation ends as above |
| `fsync_failure_stops_host_and_recovers` | `SIMFS_FAULT_FSYNC_IO`: `evhost_run` returns `EVHOST_IO`, push returns `EVHOST_NOT_OPEN`, no answer of that group was delivered, reopen recovers |
| `full_disk_stops_host_and_recovers` | `SIMFS_FAULT_NO_SPACE`: `EVHOST_NO_SPACE`, then as above with a larger limit |
| `replay_of_clean_run_is_same` | `evreplay_run` on the clean file: `EVREPLAY_SAME`, steps equal the number of inputs, states equal the host's |
| `replay_finds_changed_handler` | an application variant whose tally uses a test-only counter that adds `amount + 1`: `EVREPLAY_DIFFERENT`, system tally, offset of the first `counts.added` record whose total differs |
| `refused_step_is_stored_and_replayed` | a variant whose test-only counter emits an undeclared kind for counter 7: the file holds the input and `rt.step_refused` with reason `EV_REFUSED_UNDECLARED_EMIT`; the state equals a fresh refold; replay is `EVREPLAY_SAME` |

Measurements, written down by the lead in `plan/wave5/decisions.md` with the machine and the date:

| Target | How | Reported |
|---|---|---|
| `demo_perf` (`c_perf`, sizes 1,000 and 4,000 asks, seed 1) | `perf_run` opens a fresh host on a fresh simfs in static storage, pushes `n` asks, runs to idle and returns a digest of the states | instructions per stored record = instructions ÷ records, at both sizes (the ratio shows linearity); `wall_ns_median` as a cross-check only (`gate/docs/perf.md`) |
| `demo_bench` (`c_binary`) | `demo_bench <directory> <asks> <group_steps>` on `lib/io/posix_fs` and `lib/io/posix_clock`; 100,000 asks; `group_steps` 1 and 64; three runs each, median | one JSON line: asks, records, bytes, groups, seconds, nanoseconds per record, records per second |

Nanoseconds per event is the run's monotonic time divided by the records stored (inputs, cascade and RECEIVED
records alike); events per second is its inverse. The bench writes under a directory the lead gives, on `/data`.

The phase is done when every test above passes in both modes on the `wave5` branch, `tools/wave5-check.sh`
is clean, and the measurements are written down.

## 10. Tasks

Every task: one worktree `/data/simple-wt/<T>`, branch `task/<T>`, the rules of `plan/wave5.md` section 2,
the style rules (`tasks/STYLE.md` in the private repository), a `README.md` per module with the contract tables of
this file, every public behaviour tested by a test named after it, both modes, `tools/wave5-check.sh` clean
once T525 is merged. Headers of section 3 are copied exactly; a task that finds one wrong stops and reports.

| Task | Paths | Depends on | Tests the implementer writes (by behaviour) | Done when | Model |
|---|---|---|---|---|---|
| T510 | `lib/rt/evcontract/` | — | head layout and offsets; `ev_reserve` and `ev_commit` call through `out`; `ev_view_state` returns the declared state, refuses an index past `count`, refuses a wrong size | header byte-identical to 3.1; tests pass | Sonnet |
| T511 | `lib/rt/evdecl/` | T510 | `rt.step_refused` layout; every kind fits 16 bits; the overhead constants match 7.2 | header identical to 3.2 | Sonnet |
| T512 | `lib/rt/evcat/` (with `runtime.lock`) | T511 | one test per `evcat_rc`; canonical text and hash of the vectors of 3.3 and 4.1/4.6 (layouts copied into `tests/`, since `lib` never depends on `systems`); chain heads of the four locks of this file; one test per `evcat_lock_rc` and that `expected` holds the right line; one test per `evcat_validity`, tails of both kinds; the runtime lock test; fuzz `evcat_lock_fuzz`, `evcat_validate_fuzz` | all vectors match; fuzzers run clean | Opus |
| T513 | `lib/rt/rawfile/` | T510 | CRC vector; header and every record layout byte by byte; create, open, commit, cursor, parse, put and seal; the crash table of 7.7; fuzz `rawfile_open_fuzz` | 7.7 complete | Opus |
| T514 | `lib/rt/evwire/` | T512 | one fixture application per finding of 6.1 that fails with exactly that finding; the order (two faults, first reported); bench mode skips the strict-only findings; the budget bound computed exactly for a fixture with fan-out; a three-kind cycle; finding names | every finding has a failing fixture and a passing twin | Opus |
| T515 | `lib/rt/evplan/` | T514 | size function stable; build results per `evplan_rc`; `kind_of` lists for a fixture (order, handlers, targets, flags); views point at the right states; states zeroed and 64-aligned; `clear_states` clears one system only; `selector_named` | all accessors tested | Sonnet |
| T516 | `lib/rt/evstep/` | T513, T515 | input record bytes; FIFO order of a fan-out cascade; a handler sees state before its event; fold after handlers; seq, cause and time; one test per `ev_refusal` with test-only modules; no room; not an input; invalid input; `evstep_call`; `evstep_fold`; same input same bytes; fuzz `evstep_input_fuzz` | refusals all reachable and stored as specified | Opus |
| T517 | `lib/rt/evhost/` | T516 | open on a new file writes one OPEN group; push results; idle; outlets only after the sync; routed events in a later group; `group_steps` and group size bounds; round-robin order; refusal then refold equals a fresh fold; recovery equals live state; `EVHOST_CATALOG`, `EVHOST_SYSTEMS`, `EVHOST_SEQUENCE`; fail-stop on fsync and space; time from the wall clock; 0 when unsynced. Fixture systems live in `tests/` | contract of 3.8 tested clause by clause | Opus |
| T518 | `lib/rt/evreplay/` | T516 | same on a clean file; different on a changed handler (offset and byte); orphan on a crafted file; refusal steps replay the same; torn tail reported, not replayed; the file is never written (`simfs_steps`); states equal the host's | 8.2 complete | Opus |
| T519 | `lib/rt/evtest/` | T516 | open, fold, deliver, not handled, unknown kind, invalid, refusal, outputs replaced per deliver, numbering, state by name | 3.10 complete | Sonnet |
| T520 | `systems/demo_tally/counts/catalog/`, `systems/demo_kiosk/desk/catalog/`, `systems/demo_kiosk/foreign/` | T512 | each lock test; each layout check | lock files byte-identical to this file | Sonnet |
| T521 | `systems/demo_tally/counts/counter/` | T519, T520 | section 4.3 and its fuzz target | module as in 4.2 | Sonnet |
| T522 | `systems/demo_kiosk/desk/desk/` | T519, T520 | each outcome 1 to 5; label copied; `desk.book` folds; fuzz on `desk.ask` | module per 4.6, glue in the shape of 5.2 | Sonnet |
| T523 | `systems/demo_tally/system/`, `systems/demo_kiosk/system/`, `systems/demo_root/app/` | T521, T522 | `demo_wiring_test`: strict check OK; a copy with one route removed fails with `cross-system-without-link` | 4.4, 4.5 | Sonnet |
| T524 | `systems/demo_root/exit/` | T517, T518, T523 | section 9, every test; `demo_perf`; `demo_bench` | section 9 passes; the bench builds and runs on a scratch directory | Opus |
| T525 | `tools/evlock.py`, `tools/evborders.py`, `tools/evscopes.toml`, `tools/wave5-check.sh`, `tools/tests/` | — | Python `unittest` per finding of 6.2 and 6.3 on fixture trees under `tools/tests/fixtures/`; the hash vectors of this file computed from fixture struct text | every finding has a fixture; the vectors match | Sonnet |

Order, never more than four at once, and no two running tasks share a path:

| Round | Tasks |
|---|---|
| 1 | T510, T525 |
| 2 | T511, T513 |
| 3 | T512 (T513 may still run) |
| 4 | T514, T520 |
| 5 | T515 |
| 6 | T516 |
| 7 | T517, T518, T519 |
| 8 | T521, T522 |
| 9 | T523 |
| 10 | T524 |

T525 can run from round 1 because it reads only formats fixed in this file. T510 and T511 are small; the lead can
merge each within its round so the chain moves on.

## 11. Open questions for the lead

1. **The exported symbol is a descriptor, not `handle_event`.** Architecture §3.4 and gate-events G1 say a module
   exports exactly one symbol, "its entry point". Here it is the data symbol `<module>_module`, whose `handle`
   field is the entry (decision 16), because one function name for every module cannot link into one binary.
   *Recommendation:* accept, record it in `plan/wave5/decisions.md`, and tell the gate's builders that G1's
   allowed export is one `const` object per module.
2. **Part of the interim checks runs outside the build.** Lock growth against the base commit, the row lint and
   the border check are Python tools run by `tools/wave5-check.sh` before each merge, because a `c_test` cannot
   read git history or `BUCK` files and the product may not add build rules. *Recommendation:* accept; make
   `tools/wave5-check.sh` a required step of every merge until G1, G3 and G5 exist.
3. **Where the sample application lives.** It is placed at `systems/demo_kiosk`, `systems/demo_tally` and
   `systems/demo_root` so that it has exactly the shape and the scope rules of a product system.
   *Recommendation:* keep it after phase 6 as the reference every new system copies and as the runtime's
   integration test; it costs about 1,200 lines.

Not settled here, on purpose: how drivers get outlets that a crash cut off after the sync (host design, 7.6);
snapshots and the cache key by selector version (architecture §5), which wait for a measured need; shared module
instances such as timers (architecture §3.2), which arrive with the clock driver in phase 2.
