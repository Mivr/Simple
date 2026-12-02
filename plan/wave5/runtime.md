# Wave 5, phase 1: the event runtime

*2026-12-02 · revision 2 · status: design for review · binds: [plan/wave5.md](../wave5.md) sections 2, 3, 4 and 6,
[docs/architecture.md](../../docs/architecture.md), [plan/gate-events.md](../gate-events.md),
[plan/wave5/rulings.md](rulings.md) (sections A to I)*

This file designs the runtime of phase 1: the contract header, the declaration types, the catalog form and its
lock, instancing of generic modules, the sequencer with scopes and systems, the raw event file, recovery,
verification replay and the interim checks. It ends with what other designs can rely on, the split into tasks,
the open questions and the list of changes made in this revision. Nothing here is implemented.

The new runtime lives next to the old one. No existing module changes in phase 1; `systems/club` keeps running
on `lib/rt/rx` and `lib/rt/dlog` until phase 6.

Revision 2 applies every ruling of `rulings.md` that concerns the runtime and answers every finding of
`review-runtime.md` and of `review-consistency.md` that concerns it. Section 15 lists where each one is handled.

## 0. The shape in one page

```
host (one thread, phase 1)
├── lock file       taken before the raw file is opened, held while the host is open (one writer)
├── plan            built once at open: kind -> handler rows, fold rows, routes; instances with relocated slots;
│                   views; pointers to the typed state objects the system declarations own
├── per system      inbox (driver inputs, bytes)  ·  link cursor (reads routed records from committed groups)
├── group area      steps of any system are built here in place, as file records, one after another
└── raw event file  header · groups; each group = its records (append + sync) then a COMMIT record (append + sync)

one step of system S, input I
  write I as a record at the end of the group area          seq = next, cause = 0, time = wall clock now
  for each record R from I to the end of the area (FIFO = breadth first = seq order):
      copy R's head into a local ev_head
      for each handler row of R.kind, in instance order:     the handler sees every state as of R.seq - 1
          set the view's tail to R's tail; call the row's thunk; the thunk copies R's fixed part into a local
          the handler emits through typed emit functions: reserve, memcpy of the fixed part, tail as bytes
          when the call returns: check, number and seal every record that call committed, or refuse the step
      fold R into every fold row of R.kind, in selector order
  the step is complete when no record is left unprocessed

after the group: append_sync(records) -> append_sync(COMMIT) -> refold a refused system -> deliver outlets
                 -> link cursors may read the group
at open:         recover by folding -> OPEN group -> deliver again the outlets of the last step group
                 -> one rt.started step per system -> deliver its outlets
```

## 1. Decisions

"Settles" names the rule of the design, the ruling or the review finding that the decision answers; "new" is a
point no earlier text raised. `R n` is finding n of `review-runtime.md`, `C n` of `review-consistency.md`.

| # | Decision | Reason | Settles |
|---|---|---|---|
| 1 | A handler sees every state as of the event before the one it handles. For each event the runtime runs its handlers first, then folds it. The cascade is breadth first: if R emits X then Y, Y's handler sees X folded but none of X's children. | A handler is `decide(state, event)`; recovery folds and replay re-runs without a special case. | architecture §5, §15.2; R22; port R4 |
| 2 | A selector belongs to the module instance that owns its state. A module reads the selectors of its own subsystem and the system-scope selectors of its system, nothing else. | One owner per state; the border stays visible in declarations. | architecture §16 q7; ruling F1, F2 |
| 3 | No selector lags: every fold of an event runs before the next record is processed. | Consistency first; nothing measured asks for lag. | architecture §16 q8 |
| 4 | `kind` is `scope × 4096 + index`. Scope 0 is the runtime catalog `rt`, scopes 1 to 5 the subsystems of the system, scope 14 the slots of a module (never stored), scope 15 the system's foreign catalog. A catalog has at most 4,095 entries, so `0xFFFF` (`EV_NO_KIND`) is never a kind. | One queue per system needs one kind space; the index is stable because catalogs only grow. | architecture §6.2; R20 |
| 5 | A system's foreign catalog is an ordinary catalog of scope 15 that lists, by pointer, the external entries of other systems that the system stores. | A cross-system event is stored in both streams, each under its own system's numbering. | new |
| 6 | A library catalog (for example `roll`) defines entries once. A subsystem catalog lists such an entry by pointer; the entry keeps its library name and its hash in every catalog that lists it and is exempt from the catalog-prefix name rule. | Generic modules and drivers need entries shared by many subsystems. | ruling A10; C2; R4 |
| 7 | A module names kinds it does not own through **slots**: kinds of scope 14 whose index points into the module's `slots` list of entries. The plan relocates every slot per instance to a real kind of the instance's system. One instance per subsystem that lists the module; the instance learns its scope base and system number through its view. | A generic module is written once; an event reaches only the instance of its own subsystem because each subsystem's kind differs. | ruling A9; C2 |
| 8 | One physical queue per system, and it is the group area itself: the records of the step in progress are processed in place, oldest first. | No copy; processing order equals sequence order. | architecture §7 |
| 9 | Sequence numbers are per system and start at 1. The input gets its number when the step starts. Records committed by a handler call get theirs when that call returns and they are sealed, in commit order; the outputs of a refused call are discarded and never numbered. | File order equals sequence order. | R19 (rewording of the old decision 7) |
| 10 | `time_us` is the wall clock read once when a step starts: `sec × 1,000,000 + ms × 1,000`. When the port reports `PORTS_WALL_E_UNSYNCED`, or the absolute value of `sec` is above 9,223,372,036,853, it is `INT64_MIN`, which means "unknown". Time need not increase from step to step. | One stamp per step; the port promises no guesses; no overflow. | ruling C10; R20; port R8 |
| 11 | Events are never read or written through a typed pointer into byte storage. A fixed part is at most 256 bytes; the glue copies it into a local with `memcpy`; the tail is read in place as `const unsigned char *` and a length; the runtime copies a head into a local `ev_head` before reading it. | Behaviour must not depend on a compiler flag. | ruling A1; R13 |
| 12 | Selector state is a typed object. Each module declares one state struct for all its selectors; the system declaration defines one object of that struct per instance and hands its address to the plan. The runtime touches states only with `memset` and `memcpy`. | Folds and reads use the object's own type. | ruling A2; R13 |
| 13 | `evplan`, `evhost`, `evreplay` and `evtest` are real struct types, declared `static` by their users. The plan's tables are typed arrays the caller declares; `evplan_need` gives their sizes. | No byte array cast to a private struct. | ruling A3; R13, R15 |
| 14 | Every buffer, window and area the runtime is given is 8-aligned; the runtime refuses others with its `ARG` result. | Payloads stay 8-aligned for `memcpy` into locals. | ruling A4; R13 |
| 15 | `ev_scratch(out, &bytes)` gives a handler zeroed scratch memory of its module's declared `scratch_bytes` for one call. The application declares the scratch object, a union of every module's scratch type, so typed use of it is defined. | Parsers need an arena; scratch is never stored and never survives the call. | ruling A5; C1 |
| 16 | `ev_view_blob(view, hash, &bytes)` returns a read-only window on a blob, or `NULL`. In phase 1 the view has no blob function and the call always returns `NULL`. | The header freezes when T510 merges. | ruling A6; C1 |
| 17 | Dispatch is a table. Each handler row and fold row names the kind, its entry, the least length and a typed thunk of a common function type. No function grows with the number of kinds. | The `switch` broke the complexity limit. | ruling A7; C10 |
| 18 | Every wiring row (handler, emit, fold, input, outlet, route) names its entry next to its kind, and the wiring check requires that they agree after relocation. | A kind number from another catalog can no longer pass. | ruling A8; R11 |
| 19 | A module exports one `const ev_module` descriptor named `<module>_module`. | One `handle_event` per module cannot link into one binary. | ruling A13; runtime q1 |
| 20 | A nested fixed struct is allowed in an entry; its fields are flattened with dotted names. `char` arrays are a text field type of size 1. | host.md's payloads embed prefixes and text. | ruling A14; C12 |
| 21 | `ev_commit` only closes the reservation. When the handler returns, the step engine checks layout, values, reserved bytes and padding of every record that call committed, numbers and seals them, or refuses the step. | A handler can no longer change a sealed record. | ruling A15; R1 |
| 22 | The canonical text of an entry, and so its hash, holds each field's role; the order of tail parts is the field order. | A role change is a new entry, never a silent reinterpretation. | ruling B1; R2 |
| 23 | `validate` is split. The layout check (lengths, tail sums, reserved bytes zero) runs on every record, stored ones included. The value check (ranges) runs only on a driver input at push and on an emitted record when it is sealed. | A range may be tightened without making old data unreadable. | ruling B2; R2 |
| 24 | Tail part and tail count fields are at most 32 bits. Each part is checked against the bytes that remain; all size arithmetic is 64-bit. | No sum can wrap. | ruling B3; R10 |
| 25 | Group commit with two syncs: a group's records are appended and synced, then its COMMIT record is appended and synced. A group holds whole steps of any systems. | A valid COMMIT proves its group was durable before it. | ruling C1; R5 |
| 26 | A tail after the last committed group that contains no CRC-valid COMMIT was never acknowledged and is cut. A CRC-valid COMMIT anywhere after a damaged record means the file is corrupt. The end is clean only when the position equals the file size and the end of the last committed group. | Non-prefix tears are safe; damage to acknowledged data is never cut. | ruling C1, C2; R5, R16 |
| 27 | Outlets are delivered after their group's COMMIT is synced, at least once: after every open the host delivers again the outlets of the last committed step group. Consumers drop duplicates by system and sequence number. `deliver` returns `bool`; false closes the host. | Fail-stop leaves at most one group with outlets not yet delivered. | ruling C3; R3 |
| 28 | A failed write or sync is fail-stop. The file object truncates back to its synced end through the port; if that fails it poisons the process's guard, and every later open with that guard is refused. | A group past the last good sync is never trusted in this process. | ruling C4; R7 |
| 29 | One writer: the host takes a lock through `ports_lock_t` before it opens the file and holds it while open; without the lock the open fails. | Two writers corrupt the file. | ruling C5; R18 |
| 30 | A group is never filled past the smaller of the configured group size and the file's own. Any commit result other than success closes the host. A system whose step budget is above that limit is refused at open. | Every group fits the file it goes into. | ruling C6; R6 |
| 31 | A free-space reserve is configured. Below it, pushes are refused as full, so a restart always has room for its OPEN group and its start group. | A full disk must not keep the host down. | ruling C7; R22 |
| 32 | The used part of the group area is zeroed when it is reset. | A read past a record is deterministic, live and in replay. | ruling C8; R14 |
| 33 | Every reader of the file reads committed groups only, through `rawfile`. | Records of a torn group are cut and their numbers reused. | ruling C9; C18 |
| 34 | Links inside one process: each target system has one cursor over committed groups. A routed record is stored in the target's stream as a RECEIVED record naming its origin system, sequence number and offset. Each target's cursor position and each route's start offset are stored in the OPEN record; a route new to the file starts at the end of the file unless it is a backfill route into a system new to the file. | A later step by construction; the log is the resend buffer; a new route neither floods nor skips history by accident. | architecture §7, §8; ruling D2; R9 |
| 35 | A route may be many-to-one: several routes, from several systems or subsystems, may deliver one entry into one kind of the target. Inside one system, an instance may bind more kinds to one slot it handles or folds. | Front folds one entry from many subsystems as one kind. | ruling A10; C2 |
| 36 | Verification replay walks the file with a model cursor per target system and requires exactly-once delivery: each RECEIVED is the next routed record, through the right route, with equal payload. | A cursor bug can no longer pass replay. | ruling D1; R8 |
| 37 | The static step bound covers every input kind, every kind a route delivers into the system, `rt.started` and a routed refusal. | No step can exceed its budget at run time. | ruling D3; R17 |
| 38 | The order in which a host takes inputs is fixed (section 9.1): systems round-robin, the link cursor before the inbox. It is part of the replay contract, as are instance order and selector order. | Determinism; port.md may rely on exactly this and no more. | ruling D4, D5; R21; C15 |
| 39 | A refused step stores its input and one `rt.step_refused`. That record is an outlet of every system and carries its cause; for a routed input it is also routed back to the origin system. The system is refolded from the start of the file before anything is delivered. The host stops at a configured count of refusals. | A refusal is a defect, never silent, and bounded in cost. | ruling E1 to E3; R12 |
| 40 | A system may have system-scope selectors: fold-only module instances listed in the system declaration, folding external kinds only, readable by every subsystem of the system. | Shared reading without a sixth subsystem. | ruling F1; C5 |
| 41 | A selector with no fold rows is constant. Each instance may give initial content for its whole state object; the plan copies it at build and at every refold. | Declaration tables need constant state. | ruling A12; C19 |
| 42 | After every open, each system gets `rt.started` (payload: the count of starts) as one input step, before any pushed input. Modules may handle `rt.started` and fold any runtime kind; they may handle no other runtime kind and emit none. `evhost_starts` returns the count. | Timers, declarations and outgoing calls re-arm on start; drivers build connection ids from it. | ruling A11, G1; C3, C4 |
| 43 | A converted file may begin with an imported range closed by one IMPORT record. Recovery folds it like any other part. Verification replay folds it and re-runs nothing in it; links never deliver it. | Converted files can pass replay. | C17 |
| 44 | The interim checks are C tests that run in every build plus Python scripts that `tools/wave5-check.sh` runs; the lead runs that script against the integration branch before every merge. | A `c_test` cannot read git history or `BUCK` files. | ruling H1; runtime q2 |
| 45 | A configuration flag makes the step engine check, with CRC-32C over every state of the system, that no handler call changed any state. Every test and bench sets it. | Ruling H2 asks for it in the sanitizer build; see open question 1. | ruling H2; R21 |
| 46 | Phase 1 runs every system of a host on one thread. Snapshots, workers, links between machines and blobs are not built; section 8.10 says where room is left. | Phase 1 needs none of them. | architecture §7, §16 q14 |

## 2. Modules

### 2.1 Runtime modules

All under `lib/rt/`. Lines are code lines without tests, estimated from the contracts below and the size of
comparable existing code (`lib/rt/rxwire` 1,150, `lib/rt/dlog` 900, `lib/rt/rx` 1,300). Every module stays under
2,000 lines and every source file under 500; the column "Files" is the planned split.

| Module | What it does | Lines | Files | Depends on | Replaces |
|---|---|---|---|---|---|
| `evcontract` | The frozen module contract: the event head, `ev_out`, `ev_view`, the inline calls, the handler and fold types. Header only. | 140 | 1 header | nothing | `lib/rt/ev` (head), `rx_emit_t` |
| `evdecl` | Declaration types (entries, fields, catalogs, rows, modules, instances, subsystems, systems, routes, applications), the kind scheme, the limits, the runtime catalog `rt` and `runtime.lock`. | 420 | header 330, `src/evdecl_runtime.c` 90 | evcontract | `rxwire` tables, `ev_type_t` |
| `evcat` | Catalog and entry layout check, canonical text, entry hash, chain head, lock file check, layout and value checks. | 1,450 | check, text, lock, valid (4 files) | evdecl, mbedTLS SHA-256 | nothing |
| `rawfile` | The raw event file: record format, parse, put and seal, CRC-32C, create, open with the torn-tail rules, two-sync group commit, the guard, cursors. All I/O through `ports_kfs_t`. | 1,550 | record, crc, open, commit, cursor (5 files) | ports, core, evcontract | `lib/rt/dlog` |
| `evwire` | The structural wiring check (section 7.1, findings 1 to 21) and slot resolution. | 1,700 | names, catalogs, instances, rows, reads, routes, systems, report (8 files) | evcat, evdecl | `rxwire_validate` |
| `evbound` | The cascade graph per system: cycles, the static step bound, inbox size (findings 22 to 24). | 450 | graph, bound (2 files) | evplan, evwire | `RXW_RANK_CYCLE`, `RXW_QUEUE_BOUND` |
| `evplan` | Plan tables in caller arrays: kinds, handler, fold and route references, instances with relocated slots, views, states, initial content. | 1,200 | need, build, relocate, views, query (5 files) | evwire, evcat, evdecl | `rxindex` |
| `evstep` | The step engine: runs one step into an area, implements `ev_out`, seals at handler return, refuses steps, checks states, folds one stored event, calls one handler for the bench. No I/O. | 1,150 | run, out, seal, refuse, fold (5 files) | evplan, rawfile, evcat | `rx_step` |
| `evlink` | Links: the OPEN body (identity, link positions, route start offsets), the route table of a file, per-target cursors, the routed refusal. | 1,000 | body, identity, routes, cursor (4 files) | evplan, rawfile, evcat | the link part of `hub` |
| `evhost` | The host core: lock, open sequence, recovery fold, inboxes, input order, group building, commit, refold, outlets and redelivery, start group, refusal limit, free-space reserve. | 1,750 | open, recover, inbox, run, deliver, query (6 files) | evstep, evlink, evbound, evplan, rawfile, ports | `rx`, `hub`, the log part of `systems/club/root/app` |
| `evreplay` | Verification replay: re-runs every step after the imported range and compares byte for byte; model cursors; fold-only mode for projections. | 1,050 | walk, step, model, report (4 files) | evstep, evlink, evbound, evplan, rawfile | nothing |
| `evtest` | Module test bench (a test kit): one subsystem with its real state objects, fold events, deliver one event to one instance, read and re-parse its outputs. | 600 | bench, outputs (2 files) | evstep, evbound, evplan, evwire, rawfile | `hub` test helpers |

### 2.2 The sample application and the tools

The sample is the shape every product system copies, at the paths of ruling G8. host.md adds
`systems/demo_front`; nothing here depends on it.

| Path | What | Lines |
|---|---|---|
| `lib/mod/roll/catalog` | library catalog `roll` (entry `roll.present`), lock file, lock test | 90 |
| `lib/mod/roll` | generic module `roll.call`: on `rt.started` announces its instance with a constant label | 140 |
| `systems/demo_tally/counts/catalog` | catalog `tally.counts`, lock file, lock test | 120 |
| `systems/demo_tally/counts/counter` | module `counts.counter` | 160 |
| `systems/demo_tally/system` | the `tally` system declaration and its state objects | 50 |
| `systems/demo_kiosk/desk/catalog` | catalog `kiosk.desk`, lock file, lock test | 120 |
| `systems/demo_kiosk/desk/desk` | module `desk.desk` | 330 |
| `systems/demo_kiosk/foreign` | foreign catalog `kiosk.foreign`, lock file, lock test | 60 |
| `systems/demo_kiosk/system` | the `kiosk` system declaration and its state objects | 70 |
| `apps/demo/app` | the application declaration (systems, routes, plan table sizes) and its wiring test | 70 |
| `apps/demo/exit` | the phase 1 exit tests, the perf target and the bench binary | 1,100 in 4 test files and 1 binary |

Tools, Python 3 standard library only: `tools/evlock.py` (600 lines), `tools/evborders.py` (700),
`tools/evscopes.toml`, `tools/wave5-check.sh`, `tools/tests/`.

### 2.3 Existing modules

| Module | Phase 1 | Phase 6 |
|---|---|---|
| `lib/rt/ev`, `rx`, `rxwire`, `rxindex`, `elog`, `sel` | unchanged, still used by `systems/club` | retired |
| `lib/rt/dlog` | unchanged; the phase 5 converter reads its files | retired after phase 5 |
| `lib/rt/mbox` | unchanged | retired unless `plan/wave5/host.md` uses it for threads |
| `lib/sim/simfs`, `simfs_tab`, `simclock`, `simrng` | reused as they are (crash points, wall clock, seeds) | stay |
| `lib/sim/simhost`, `simnet` | unchanged; not used in phase 1 | stay |
| `lib/sim/trace` | unchanged; tied to the 96-byte `ev_t` | retired or rewritten (host design) |
| `lib/ds/textparts` | unchanged | retired: tails replace it |
| `systems/club/base/hub`, `systems/club/base/kit` | unchanged | retired |
| `lib/fmt/hmac` | unchanged | stays; `evcat` takes SHA-256 from mbedTLS directly, as `hmac` does |

There is no `ports_lock_t` adapter in the tree yet. Tests use a process-local fake written in each test that
needs one; the real adapter for `lib/io` is host.md's task. Until it lands, `demo_bench` uses the same fake.

## 3. Public headers

These are the contracts implementers build to. Every header uses an include guard and nothing else of the
preprocessor; there are no comments. The meaning of each declaration is in the tables after it; the implementer
copies those tables into the module's `README.md`. Every declared function has at most four parameters.

### 3.1 `lib/rt/evcontract/evcontract.h` (frozen once T510 merges)

```c
#ifndef LIB_RT_EVCONTRACT_EVCONTRACT_H
#define LIB_RT_EVCONTRACT_EVCONTRACT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    EV_HEAD_BYTES = 32,
    EV_ALIGN = 8,
    EV_MAX_FIXED_BYTES = 256,
    EV_MAX_EVENT_BYTES = 65536,
    EV_MAX_PAYLOAD_BYTES = EV_MAX_EVENT_BYTES - EV_HEAD_BYTES,
    EV_SCOPE_KINDS = 4096,
    EV_SCOPE_SLOT = 14,
    EV_NO_KIND = 0xFFFF,
    EV_BLOB_HASH_BYTES = 32
};

typedef struct {
    uint32_t len;
    uint16_t kind;
    uint16_t reserved;
    uint64_t seq;
    uint64_t cause;
    int64_t time_us;
} ev_head;

typedef struct {
    const unsigned char *bytes;
    uint32_t len;
    uint32_t reserved;
} ev_bytes;

typedef struct {
    const void *state;
    uint32_t bytes;
    uint32_t reserved;
} ev_view_read;

typedef struct ev_view ev_view;
typedef struct ev_out ev_out;

typedef const unsigned char *(*ev_blob_fn)(const ev_view *view, const unsigned char *hash, uint32_t *bytes);
typedef unsigned char *(*ev_reserve_fn)(ev_out *out, uint16_t kind, uint32_t len);
typedef void (*ev_commit_fn)(ev_out *out);
typedef void *(*ev_scratch_fn)(ev_out *out, uint32_t *bytes);

struct ev_view {
    const ev_view_read *reads;
    const uint16_t *slots;
    const unsigned char *tail;
    ev_blob_fn blob;
    void *host;
    uint32_t read_count;
    uint32_t tail_bytes;
    uint16_t slot_count;
    uint16_t system;
    uint16_t base;
    uint16_t reserved;
};

struct ev_out {
    ev_reserve_fn reserve;
    ev_commit_fn commit;
    ev_scratch_fn scratch;
    void *host;
};

typedef void (*ev_handle_fn)(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out);
typedef void (*ev_fold_fn)(void *state, const ev_head *head, const unsigned char *payload);

static inline unsigned char *ev_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    return out->reserve(out, kind, len);
}

static inline void ev_commit(ev_out *out) {
    out->commit(out);
}

static inline void *ev_scratch(ev_out *out, uint32_t *bytes) {
    return out->scratch(out, bytes);
}

static inline const void *ev_view_state(const ev_view *view, uint32_t index, uint32_t bytes) {
    if (index >= view->read_count || view->reads[index].bytes != bytes) return NULL;
    return view->reads[index].state;
}

static inline const unsigned char *ev_view_tail(const ev_view *view, uint32_t *bytes) {
    *bytes = view->tail_bytes;
    return view->tail;
}

static inline const unsigned char *ev_view_blob(const ev_view *view, const unsigned char *hash, uint32_t *bytes) {
    *bytes = 0;
    if (view->blob == NULL) return NULL;
    return view->blob(view, hash, bytes);
}

static inline uint16_t ev_view_kind(const ev_view *view, uint16_t index) {
    if (index >= view->slot_count) return EV_NO_KIND;
    return view->slots[index];
}

static inline uint16_t ev_view_base(const ev_view *view) {
    return view->base;
}

static inline uint16_t ev_view_system(const ev_view *view) {
    return view->system;
}

static inline bool ev_time_known(const ev_head *head) {
    return head->time_us != INT64_MIN;
}

_Static_assert(sizeof(ev_head) == EV_HEAD_BYTES, "the event head is 32 bytes");
_Static_assert(offsetof(ev_head, kind) == 4, "kind is at byte 4");
_Static_assert(offsetof(ev_head, reserved) == 6, "reserved is at byte 6");
_Static_assert(offsetof(ev_head, seq) == 8, "seq is at byte 8");
_Static_assert(offsetof(ev_head, cause) == 16, "cause is at byte 16");
_Static_assert(offsetof(ev_head, time_us) == 24, "time_us is at byte 24");
_Static_assert(EV_MAX_EVENT_BYTES % EV_ALIGN == 0, "the event cap keeps payloads aligned");
_Static_assert(EV_MAX_FIXED_BYTES % EV_ALIGN == 0, "the fixed part cap is aligned");

#endif
```

| Name | Meaning |
|---|---|
| `len` | payload bytes after the head: the entry's fixed part plus the tail in use |
| `kind` | `scope × 4096 + index` in the owning system's numbering (decision 4); never `EV_NO_KIND` |
| `reserved` | always 0; the layout check refuses anything else |
| `seq` | position in the owning system's stream, from 1 |
| `cause` | `seq` of the event whose handler emitted this one; 0 for an input (a driver input, a routed input or `rt.started`). Inside an imported range any value |
| `time_us` | wall clock of the step, microseconds since 1970 UTC; `INT64_MIN` when unknown; not necessarily increasing |
| `ev_bytes` | a read-only byte range; used for the tail argument of typed folds |
| `ev_view_read` | one declared read of the instance: the state object and its size |
| `ev_view` | everything a handler may read besides the fixed part of its event: its reads, the tail of the event being handled, the blob window, its relocated slots, its system number (index + 1) and its scope base (`scope × 4096`). The runtime owns it; a handler gets it `const` |
| `ev_out` | where a handler's outputs go; the runtime owns it |
| `ev_handle_fn` | the common type of a handler row's thunk: `head` points to the runtime's local copy of the head, `payload` to the record's payload in the group area, read-only, `head->len` bytes |
| `ev_fold_fn` | the common type of a fold row's thunk: `state` is the instance's state object plus the selector's offset |
| `ev_reserve` | returns `len` zeroed payload bytes, 8-aligned, inside the host's area, or `NULL` once the step is refused. `kind` may be a slot (scope 14), relocated for the calling instance. Called only by glue emit functions (section 5) |
| `ev_commit` | closes the open reservation. It checks nothing; checks and sealing happen when the handler returns (decision 21) |
| `ev_scratch` | the module's scratch memory, zeroed before this call, `*bytes` set to its declared `scratch_bytes`; `NULL` and 0 when it declares none |
| `ev_view_state` | the state object of the instance's `index`-th declared read when its size is `bytes`, else `NULL` |
| `ev_view_tail` | the tail of the event being handled, read in place, and its length; `NULL` and 0 when it has none |
| `ev_view_blob` | a read-only window on the blob with this 32-byte hash and its length, or `NULL` and 0; always `NULL` in phase 1. A module asks only for a blob named in an event it handles |
| `ev_view_kind` | the real kind of slot `index` for this instance, `EV_NO_KIND` past the slots |
| `ev_view_base`, `ev_view_system` | the instance's scope base and system number, for values a module writes into payloads |
| `ev_time_known` | false when `time_us` is `INT64_MIN` |

Every pointer from the view, from `ev_reserve`, from `ev_scratch` and the `head` and `payload` arguments is valid
only during the call. A handler keeps none of them. After a `NULL` from `ev_reserve` (through an emit function)
it returns.

### 3.2 `lib/rt/evdecl/evdecl.h`

```c
#ifndef LIB_RT_EVDECL_EVDECL_H
#define LIB_RT_EVDECL_EVDECL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"

enum {
    EV_SCOPE_RUNTIME = 0,
    EV_SCOPE_FIRST_SUBSYSTEM = 1,
    EV_SCOPE_LAST_SUBSYSTEM = 5,
    EV_SCOPE_FOREIGN = 15,
    EV_SCOPE_COUNT = 16,
    EV_SCOPE_LIBRARY = 16
};

enum {
    EV_MAX_SYSTEMS = 16,
    EV_MAX_SUBSYSTEMS = 5,
    EV_MAX_INSTANCES = 20,
    EV_MAX_SHARED = 8,
    EV_MAX_ENTRIES = 4095,
    EV_MAX_LIBRARIES = 16,
    EV_MAX_HANDLERS = 64,
    EV_MAX_EMITS = 16,
    EV_MAX_MOST = 64,
    EV_MAX_READS = 16,
    EV_MAX_SELECTORS = 8,
    EV_MAX_FOLDS = 64,
    EV_MAX_SLOTS = 64,
    EV_MAX_BINDS = 64,
    EV_MAX_FIELDS = 64,
    EV_MAX_ROUTES = 256,
    EV_MAX_INPUTS = 256,
    EV_MAX_OUTLETS = 256,
    EV_MAX_NAME_BYTES = 47,
    EV_MAX_STEP_BYTES = 16777216,
    EV_MAX_INBOX_BYTES = 67108864,
    EV_MAX_STATE_BYTES = 67108864,
    EV_MAX_SCRATCH_BYTES = 16777216
};

enum {
    EV_RECORD_EVENT_OVERHEAD = 48,
    EV_RECORD_RECEIVED_OVERHEAD = 64,
    EV_STEP_REFUSAL_BYTES = 80,
    EV_INBOX_ENTRY_OVERHEAD = 8
};

enum { EV_KIND_STEP_REFUSED = 0, EV_KIND_STARTED = 1, EV_NO_INSTANCE = 0xFFFF };

typedef enum { EV_U8 = 1, EV_U16, EV_U32, EV_U64, EV_I8, EV_I16, EV_I32, EV_I64, EV_CHAR } ev_scalar;

typedef enum { EV_PLAIN = 0, EV_RESERVED, EV_TAIL_PART, EV_TAIL_COUNT } ev_role;

typedef enum { EV_INTERNAL = 1, EV_EXTERNAL } ev_border;

typedef enum { EV_CONSUMED = 1, EV_RECORDED_ONLY } ev_use;

typedef enum { EV_TAIL_NONE = 0, EV_TAIL_TEXT, EV_TAIL_RECORDS } ev_tail_form;

typedef enum {
    EV_REFUSED_NONE = 0,
    EV_REFUSED_UNDECLARED_EMIT,
    EV_REFUSED_TOO_MANY_EMITS,
    EV_REFUSED_BAD_LENGTH,
    EV_REFUSED_INVALID_EMIT,
    EV_REFUSED_OPEN_RESERVATION,
    EV_REFUSED_COMMIT_WITHOUT_RESERVE,
    EV_REFUSED_OVER_BUDGET,
    EV_REFUSED_STATE_CHANGED
} ev_refusal;

typedef struct {
    uint64_t at_seq;
    uint64_t origin_seq;
    uint16_t reason;
    uint16_t module;
    uint16_t kind;
    uint16_t emit_kind;
    uint16_t origin_system;
    uint8_t reserved[6];
} ev_step_refused;

typedef struct {
    uint64_t starts;
} ev_started;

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
    ev_tail_form tail;
    uint32_t tail_max_bytes;
    uint32_t tail_record_bytes;
    const ev_field *tail_fields;
    uint16_t tail_field_count;
} ev_entry;

typedef struct ev_catalog ev_catalog;

struct ev_catalog {
    const char *name;
    uint16_t scope;
    const ev_entry *const *entries;
    uint16_t entry_count;
    const ev_catalog *const *libraries;
    uint16_t library_count;
};

typedef struct {
    uint16_t kind;
    uint16_t most;
    const ev_entry *entry;
} ev_emit;

typedef struct {
    uint16_t kind;
    uint32_t least;
    const ev_entry *entry;
    ev_handle_fn handle;
    const ev_emit *emits;
    uint16_t emit_count;
} ev_handler;

typedef struct {
    uint16_t kind;
    uint32_t least;
    const ev_entry *entry;
    ev_fold_fn fold;
} ev_fold;

typedef struct {
    const char *selector;
    uint32_t bytes;
} ev_read;

typedef struct {
    const char *name;
    uint32_t offset;
    uint32_t bytes;
    const ev_fold *folds;
    uint16_t fold_count;
} ev_selector;

typedef struct {
    const char *name;
    const ev_handler *handlers;
    uint16_t handler_count;
    const ev_read *reads;
    uint16_t read_count;
    const ev_selector *selectors;
    uint16_t selector_count;
    const ev_entry *const *slots;
    uint16_t slot_count;
    uint32_t state_bytes;
    uint32_t scratch_bytes;
} ev_module;

typedef struct {
    uint16_t slot;
    uint16_t kind;
} ev_bind;

typedef struct {
    const ev_module *module;
    void *state;
    const void *initial;
    uint32_t state_bytes;
    const ev_bind *binds;
    uint16_t bind_count;
} ev_instance;

typedef struct {
    const char *name;
    const ev_catalog *catalog;
    const ev_instance *instances;
    uint16_t instance_count;
} ev_subsystem;

typedef struct {
    uint16_t kind;
    const ev_entry *entry;
} ev_kind_ref;

typedef struct {
    const char *name;
    const ev_subsystem *subsystems;
    uint16_t subsystem_count;
    const ev_catalog *foreign;
    const ev_instance *shared;
    uint16_t shared_count;
    const ev_kind_ref *inputs;
    uint16_t input_count;
    const ev_kind_ref *outlets;
    uint16_t outlet_count;
    uint32_t step_bytes;
    uint32_t inbox_bytes;
} ev_system;

typedef struct {
    uint16_t from;
    uint16_t from_kind;
    uint16_t to;
    uint16_t to_kind;
    const ev_entry *entry;
    bool backfill;
} ev_route;

typedef struct {
    const char *name;
    const ev_system *const *systems;
    uint16_t system_count;
    const ev_route *routes;
    uint16_t route_count;
} ev_application;

extern const ev_entry ev_rt_step_refused_entry;
extern const ev_entry ev_rt_started_entry;
extern const ev_catalog ev_rt_catalog;

_Static_assert(sizeof(ev_step_refused) == 32, "rt.step_refused has a 32-byte fixed part");
_Static_assert(sizeof(ev_started) == 8, "rt.started has an 8-byte fixed part");
_Static_assert(EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + EV_MAX_ENTRIES - 1 < EV_NO_KIND, "no kind is EV_NO_KIND");
_Static_assert(EV_STEP_REFUSAL_BYTES == EV_RECORD_EVENT_OVERHEAD + 32, "a refusal is one 32-byte event record");

#endif
```

| Declaration | Rule |
|---|---|
| names | systems and subsystems: `[a-z][a-z0-9_]*`, 1 to 47 bytes. Selector, module, entry and catalog names: words of that form joined by `.`, 1 to 47 bytes. Field names: the same, the dots coming from nested structs (decision 20). The prefix rules are in section 6.3. |
| `ev_scalar` | `EV_CHAR` is a text byte of size 1 (`char` in the struct); it may only be `EV_PLAIN`, may not be bounded, and is compared and copied as a byte |
| `ev_field` | one field of a fixed part or of a tail record, in layout order. `count` is 1 for a scalar, the length for an array. `bounded` with `low`/`high` is the allowed range of every element, checked only by the value check. A signed field is compared as `int64_t`; an unsigned one as `uint64_t`, so its bounds must lie in `0 .. INT64_MAX` |
| `ev_role` | `EV_RESERVED`: must be all zero. `EV_TAIL_PART`: an unsigned scalar of at most 32 bits giving the byte length of one part of a text tail; parts follow each other in field order and fill the tail exactly. `EV_TAIL_COUNT`: an unsigned scalar of at most 32 bits giving the number of tail records. Tail record fields may be `EV_PLAIN` or `EV_RESERVED` only |
| `ev_entry` | `fixed_bytes` is at most 256 and a multiple of 8 when the entry has a tail; `use = EV_RECORDED_ONLY` exempts the kind from "every emitted kind has a consumer" |
| `ev_catalog.scope` | 0 for `rt`; 1 to 5, the subsystem's slot in its system, for a subsystem catalog; 15 for a foreign catalog; `EV_SCOPE_LIBRARY` for a library catalog. Part of every stored kind; never changes |
| `ev_catalog.libraries` | the library catalogs whose entries this subsystem catalog may list; empty for the other forms |
| `ev_emit` | one handler call emits at most `most` (1 to 64) records of `kind`; `kind` may be a slot |
| `ev_handler` | a handler row: the instance handles `kind` (absolute or a slot), whose entry is `entry` and whose least length is `least` (`entry->fixed_bytes`); `handle` is the row's typed thunk; `emits` is everything the call may emit |
| `ev_fold` | a fold row of a selector: `kind`, `entry`, `least` as above; `fold` is the typed thunk |
| `ev_read` | a selector the module reads, by name, and the size it expects. Position `k` in the list is index `k` of the view |
| `ev_selector` | a selector of the module: its part `[offset, offset + bytes)` of the module's state struct, and its fold rows. No fold rows: a constant selector |
| `ev_module.slots` | the entries the module names by slot; slot `i` is kind `EV_SCOPE_SLOT × 4096 + i` in the module's rows |
| `ev_module.state_bytes` | `sizeof` the module's state struct (0 when it has no selectors) |
| `ev_module.scratch_bytes` | the scratch the module needs per call, 0 for none |
| `ev_instance` | one instance of a module in a subsystem (or at system scope): its state object, of the module's state struct, `state_bytes = sizeof` that object; `initial` (may be NULL) an object of the same type copied into the state at build and refold; `binds` extra kinds for slots (section 6.1) |
| `ev_system.shared` | system-scope instances: fold-only modules over external kinds, readable by every subsystem (section 6.5) |
| `ev_system.inputs` | kinds a driver may push. `outlets`: kinds handed to the host after their group's COMMIT is synced; `rt.step_refused` is an outlet of every system without being listed. `rt.started` is an input of every system without being listed |
| `ev_system.step_bytes` | the byte budget of one step, records included; `inbox_bytes` the inbox for pending driver inputs, 0 when there are none |
| `ev_route` | records of `from_kind` that system `from` stores as EVENT records are copied into system `to` as `to_kind`; both are kinds of `entry`. `from` and `to` are indices into `systems`. `backfill` asks a route new to a file to start at the file's first record (section 9.2) |
| overheads | an EVENT record is `48 + round8(len)` bytes, a RECEIVED record `64 + round8(len)`, a refusal record 80, an inbox entry `8 + round8(len)` |
| `ev_step_refused` | payload of `rt.step_refused` (section 9.4) |
| `ev_started` | payload of `rt.started`: the count of starts of the file, this one included |

**The runtime catalog** `ev_rt_catalog`, defined in `src/evdecl_runtime.c`: name `rt`, scope 0, lock file
`lib/rt/evdecl/runtime.lock` (its lock test is in `lib/rt/evcat/tests`, because it needs `evcat`):

| Index | Entry | Fixed part (offset) | Tail | Border, use |
|---|---|---|---|---|
| 0 | `rt.step_refused` | `at_seq u64` (0), `origin_seq u64` (8), `reason u16` (16) 1..8, `module u16` (18), `kind u16` (20), `emit_kind u16` (22), `origin_system u16` (24), `reserved u8[6]` (26) | none | external, recorded only |
| 1 | `rt.started` | `starts u64` (0) | none | external, recorded only |

```
lock 1 rt 0
0 rt.step_refused 3b65ec69931ebb5f72ff3d928d4285f469b06ef02f06d8d762763ce83f290772
1 rt.started 2e489677a752d444c545ab05c14dea6a9fba765ec051720ee623cb688a0adc5e
head 2 9ddab19f7daf5b225aecf11596feb1e3554f5110987be66c3ddcefc38aabaecf
```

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
    EVCAT_FIXED_TOO_LARGE,
    EVCAT_ROLE,
    EVCAT_RANGE,
    EVCAT_TAIL,
    EVCAT_TOO_LARGE,
    EVCAT_LIBRARY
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
    EVCAT_TAIL_MISMATCH,
    EVCAT_OUT_OF_RANGE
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

evcat_rc evcat_check(const ev_catalog *catalog, evcat_report *report);
evcat_rc evcat_entry_check(const ev_entry *entry, evcat_report *report);
const ev_entry *evcat_entry(const ev_catalog *catalog, uint16_t kind);
uint32_t evcat_payload_max(const ev_entry *entry);
size_t evcat_canonical(const ev_entry *entry, char *text, size_t cap);
bool evcat_entry_hash(const ev_entry *entry, uint8_t hash[EVCAT_HASH_BYTES]);
bool evcat_head(const ev_catalog *catalog, uint16_t length, uint8_t head[EVCAT_HASH_BYTES]);
evcat_lock_rc evcat_lock_check(const ev_catalog *catalog, const uint8_t *text, size_t text_bytes,
                               evcat_lock_report *report);
evcat_validity evcat_layout(const ev_entry *entry, const unsigned char *payload, uint32_t len);
evcat_validity evcat_values(const ev_entry *entry, const unsigned char *payload, uint32_t len);

#endif
```

**`evcat_check`** reports the first failure; `report` (may be NULL) names the entry and field index or
`EVCAT_NO_INDEX`. Order: catalog fields; the listed libraries (each must pass `evcat_check` itself); then entries
in order, and inside an entry the rows below top to bottom, fields in order, tail fields last (`in_tail` true).
`evcat_entry_check` is the entry part alone.

| Code | When |
|---|---|
| `EVCAT_ARG` | NULL catalog, entry pointer, list with a non-zero count |
| `EVCAT_CATALOG_NAME` | the name breaks its form: `rt` for scope 0, `<system>.<subsystem>` for 1 to 5, `<system>.foreign` for 15, one word for a library |
| `EVCAT_SCOPE` | a scope other than 0, 1 to 5, 15 or `EV_SCOPE_LIBRARY`; scope 0 with a name other than `rt` |
| `EVCAT_TOO_MANY` | 0 or more than 4,095 entries; more than 16 libraries; more than 64 fields in a fixed part or a tail record |
| `EVCAT_ENTRY_NAME`, `EVCAT_ENTRY_TWICE` | entry name grammar or prefix (section 6.3); two entries with one name |
| `EVCAT_BORDER` | `border` or `use` outside its enum; an internal entry in a foreign or library catalog |
| `EVCAT_FIELD_NAME`, `EVCAT_FIELD_TWICE` | field name grammar; two fields of one part with one name |
| `EVCAT_SCALAR` | scalar outside `ev_scalar`, or `count` 0 |
| `EVCAT_ALIGNMENT` | an offset that is not a multiple of the scalar size |
| `EVCAT_PADDING` | the fields do not cover `[0, fixed_bytes)` (or `[0, tail_record_bytes)`) exactly, in order, without gaps; `fixed_bytes` 0 needs 0 fields |
| `EVCAT_FIXED_TOO_LARGE` | `fixed_bytes` above 256 |
| `EVCAT_ROLE` | `EV_TAIL_PART` or `EV_TAIL_COUNT` on a signed scalar, on `u64`, on `EV_CHAR` or on an array; `EV_RESERVED` on a signed scalar or `EV_CHAR`; a part or count role in a tail record |
| `EVCAT_RANGE` | `bounded` with `low > high`, a bound outside the scalar's range, a bound on `EV_CHAR`, an unsigned bound below 0 |
| `EVCAT_TAIL` | `EV_TAIL_NONE` with a tail size, record size, tail fields or part and count roles; `EV_TAIL_TEXT` with `tail_max_bytes` 0, record fields or a count role; `EV_TAIL_RECORDS` without exactly one count role, with a part role, with `tail_record_bytes` 0 or `tail_max_bytes` not a multiple of it; any tail with `fixed_bytes % 8 != 0` |
| `EVCAT_TOO_LARGE` | `32 + fixed_bytes + tail_max_bytes > 65,536`, computed in 64 bits |
| `EVCAT_LIBRARY` | a library catalog that lists libraries; an entry of a subsystem catalog without the catalog's prefix that is not an entry (the same pointer) of a listed library; a library entry whose name prefix is not its library's name |

**`evcat_entry`** returns the entry of `kind` (its low 12 bits index the catalog; the scope bits must equal the
catalog's scope) or NULL. **`evcat_payload_max`** is `fixed_bytes + tail_max_bytes`.

**Canonical text** (`evcat_canonical`, the input of the entry hash; ASCII, every line ends in `\n`, numbers in
decimal without leading zeros):

```
entry <entry name>
field <name> <type> <offset> <bytes> <role>      one line per fixed field, in order
tail none | tail text <max> | tail records <max> <record bytes>
record <name> <type> <offset> <bytes> <role>     one line per tail record field, records only
```

`<type>` is `u8 u16 u32 u64 i8 i16 i32 i64 char`, followed by `[<count>]` when `count > 1`; `<bytes>` is scalar
size × count; `<role>` is `plain`, `reserved`, `part` or `count`. The order of tail parts is the order of their
field lines. A nested struct's fields are lines of their own with dotted names, in layout order. Ranges, border
and use are not hashed: a range only feeds the value check, which never runs on stored records (decision 23). The
function returns the text length, or 0 when `cap` is too small or the entry fails `evcat_entry_check`.
`evcat_entry_hash` streams the same lines into SHA-256 one at a time; it needs no buffer above one line.

Test vectors:

```
entry counts.add
field ticket u64 0 8 plain
field counter u32 8 4 plain
field amount i32 12 4 plain
field label_bytes u16 16 2 part
field reserved u8[6] 18 6 reserved
tail text 32
```

SHA-256: `2cca27c1b8aa38ee28f27620054b4b0fbb27c54a9b70ae602ff518bf1bbe0e63`.

```
entry probe.nested
field call.scope u32 0 4 plain
field call.kind u16 4 2 plain
field call.reserved u16 6 2 reserved
field name char[16] 8 16 plain
field count u32 24 4 count
field reserved u32 28 4 reserved
tail records 64 8
record value i64 0 8 plain
```

SHA-256: `78943704ef089d2a9926e231a2e5dd607d8f83e4e39706d6e96a394045bd7c8a`. The struct behind it has a member
`struct { uint32_t scope; uint16_t kind; uint16_t reserved; } call;` followed by `char name[16]`; it lives in
`lib/rt/evcat/tests` and in `tools/tests/fixtures`.

**Chain**: `h(0) = SHA-256(catalog name)`, `h(n) = SHA-256(h(n-1) ‖ entry_hash(n))` over the 64 raw bytes.
`evcat_head(catalog, length, head)` gives `h(length)`; false when `length` exceeds the entry count. A foreign or
library catalog chains the entry hashes of the entries it lists under its own name. Vector: `h(0)` of
`tally.counts` is `40519ee37f65621cbe750abc45ec7a97a0109606d080bd8378e9b469967f128b`.

**Lock file** (one per catalog of every form, checked in, ASCII):

```
lock 1 <catalog name> <scope number, or the word library>
<index> <entry name> <entry hash, 64 lowercase hex>       one line per entry, index from 0
head <entry count> <h(entry count), 64 lowercase hex>
```

A library entry listed by a subsystem catalog appears in that catalog's lock with its own name and the same hash
as in its library's lock. Every line ends in `\n`; nothing else is allowed. **`evcat_lock_check`** walks the lock
in line order and returns the first problem:

| Code | When | `expected` |
|---|---|---|
| `EVCAT_LOCK_ARG` | NULL catalog, text or report | empty |
| `EVCAT_LOCK_SYNTAX` | a line that breaks the grammar, an index out of sequence, a missing last `\n`, text after the head line, the catalog failing `evcat_check` | empty |
| `EVCAT_LOCK_SCOPE` | the first line names another catalog or scope | the right first line |
| `EVCAT_LOCK_ENTRY_REMOVED` | a lock line whose index is past the catalog, or whose name is in no entry | empty |
| `EVCAT_LOCK_ENTRY_REORDERED` | a lock line whose name is at another index in the catalog | empty |
| `EVCAT_LOCK_ENTRY_CHANGED` | same index and name, another hash | the right line |
| `EVCAT_LOCK_STALE` | the catalog has more entries than the lock, or the head line is wrong | the first missing or the right head line |
| `EVCAT_LOCK_OK` | every line matches | empty |

`line` is the 1-based line of the problem; `entry` the entry index or `EVCAT_NO_INDEX`. A lock test prints
`expected`, so the author of a new entry copies the line from the failure.

**`evcat_layout`** checks one payload of `len` bytes against its entry, reading values with `memcpy`,
little-endian (a `_Static_assert` in the source refuses other hosts), all sizes in `uint64_t`:

1. `len < fixed_bytes`: `EVCAT_SHORT`. `len > fixed_bytes + tail_max_bytes`: `EVCAT_LONG`.
2. A non-zero byte in a reserved field: `EVCAT_NOT_ZERO`.
3. Text tail: `remaining = len - fixed_bytes`; for each part field in field order, a part above `remaining` is
   `EVCAT_TAIL_MISMATCH`, else `remaining -= part`; `remaining` must end at 0. Records tail: `count ×
   tail_record_bytes` (64-bit) must equal `len - fixed_bytes`. No tail: `len` must equal `fixed_bytes`.
4. Each tail record's reserved fields as in step 2.

A NULL entry, or a NULL payload with `len > 0`, is `EVCAT_SHORT`. **`evcat_values`** assumes a payload that passed
`evcat_layout` and checks every bounded element of the fixed part and of each tail record: outside its range is
`EVCAT_OUT_OF_RANGE`.

| Where | Layout | Values |
|---|---|---|
| `evhost_push` (driver input) | yes | yes |
| an emitted record, when its handler returns | yes, plus zero padding | yes |
| `rt.started` and refusal records the runtime writes | yes | yes |
| a record read from the file (recovery, refold, replay input, link cursor) | yes | no |
| `evtest_fold`, `evtest_deliver` | yes | yes |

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
    RAWFILE_MAX_BODY_BYTES = 16384,
    RAWFILE_MIN_GROUP_BYTES = RAWFILE_MAX_RECORD_BYTES,
    RAWFILE_MAX_GROUP_BYTES = 67108864,
    RAWFILE_MIN_WINDOW_BYTES = RAWFILE_MAX_RECORD_BYTES,
    RAWFILE_FILE_MODE = 0600
};

typedef enum {
    RAWFILE_EVENT = 1,
    RAWFILE_RECEIVED = 2,
    RAWFILE_OPEN = 3,
    RAWFILE_COMMIT = 4,
    RAWFILE_IMPORT = 5
} rawfile_type;

typedef enum {
    RAWFILE_OK = 0,
    RAWFILE_END,
    RAWFILE_ARG,
    RAWFILE_MISSING,
    RAWFILE_IO,
    RAWFILE_NO_SPACE,
    RAWFILE_CORRUPT,
    RAWFILE_REFUSED,
    RAWFILE_CLOSED,
    RAWFILE_POISONED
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
    uint64_t group;
    rawfile_origin origin;
    ev_head head;
    const unsigned char *payload;
    const unsigned char *body;
    uint32_t body_bytes;
    const unsigned char *bytes;
} rawfile_record;

typedef struct {
    uint16_t system;
    const rawfile_origin *origin;
    ev_head head;
} rawfile_event;

typedef bool (*rawfile_visit_fn)(void *context, const rawfile_record *record);

typedef struct {
    bool poisoned;
} rawfile_guard;

typedef struct {
    ports_kfs_t files;
    core_str_t name;
    rawfile_guard *guard;
    uint32_t group_max;
    bool read_only;
    unsigned char *buffer;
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
    rawfile_guard *guard;
    uint64_t synced_end;
    uint64_t next_group;
    uint32_t group_max;
    bool read_only;
    bool open;
} rawfile;

typedef struct {
    unsigned char *window;
    uint32_t window_cap;
    uint32_t window_bytes;
    uint64_t window_at;
    uint64_t offset;
} rawfile_cursor;

rawfile_rc rawfile_open(rawfile *file, const rawfile_open_args *args, rawfile_opened *opened);
rawfile_rc rawfile_commit(rawfile *file, unsigned char *group, uint32_t used, uint32_t cap);
void rawfile_close(rawfile *file);
bool rawfile_is_open(const rawfile *file);
uint64_t rawfile_synced_end(const rawfile *file);
uint32_t rawfile_group_max(const rawfile *file);

bool rawfile_cursor_init(rawfile_cursor *cursor, unsigned char *window, uint32_t window_cap, uint64_t offset);
rawfile_rc rawfile_next(const rawfile *file, rawfile_cursor *cursor, rawfile_record *record);

uint32_t rawfile_event_bytes(rawfile_type type, uint32_t len);
uint32_t rawfile_put_event(unsigned char *at, uint32_t cap, const rawfile_event *event);
uint32_t rawfile_put_body(unsigned char *at, uint32_t cap, rawfile_type type, ev_bytes body);
bool rawfile_seal(unsigned char *record, uint32_t cap);
bool rawfile_parse(const unsigned char *bytes, uint32_t available, uint64_t offset, rawfile_record *record);
uint32_t rawfile_crc32c(const void *bytes, size_t count);

#endif
```

The byte format is in section 8. The functions:

| Function | Contract |
|---|---|
| `rawfile_open` | `RAWFILE_POISONED` before any I/O when `guard` is poisoned. `RAWFILE_ARG` before any I/O for NULL pointers or `buffer` not 8-aligned, and before any visit when `buffer_bytes` is below the file's `group_max + 32` (for a new file, the given `group_max`, which must be `RAWFILE_MIN_GROUP_BYTES` to `RAWFILE_MAX_GROUP_BYTES`). A missing file is created with its header (one `replace`, mode 0600, `group_max` from the arguments); with `read_only` a missing file is `RAWFILE_MISSING`. Then it walks the file (section 8.4): the records of each committed group are visited in file order (EVENT, RECEIVED, OPEN, IMPORT; never COMMIT) once its COMMIT has been read and checked; a torn tail is cut with one `truncate` (with `read_only` it is reported, not cut). While a group is visited, `rawfile_synced_end` already includes it, so a cursor opened inside a visit can read up to its end. A visit returning false stops the open with `RAWFILE_REFUSED`, the file unchanged. Port failures are `RAWFILE_IO` (`RAWFILE_NO_SPACE` when creating finds no space); damage is `RAWFILE_CORRUPT`, file unchanged. On any result but `RAWFILE_OK` the file is closed. `opened` counts visited records and groups and gives the end after the cut and the bytes cut. |
| `rawfile_commit` | `group[0, used)` holds whole sealed records; `cap >= used + 32` and `used <= group_max`, else `RAWFILE_ARG` and nothing written; `RAWFILE_CLOSED` when not open or read-only; `used == 0` is an OK no-op. It appends `group[0, used)` with one `append_sync`, then writes the COMMIT record at `group + used` and appends those 32 bytes with a second `append_sync`. On OK `synced_end` grows by `used + 32`. On any failure of either call it calls the port's `truncate(name, synced_end)`; if that fails too, it sets `guard->poisoned`. Then it closes the file and returns `RAWFILE_NO_SPACE` for a port `E_NO_SPACE`, else `RAWFILE_IO`. |
| `rawfile_close` | marks the file closed; no I/O |
| `rawfile_cursor_init` | a cursor at `offset` over `window[0, window_cap)`; false when a pointer is NULL, `window` is not 8-aligned or `window_cap < RAWFILE_MIN_WINDOW_BYTES` |
| `rawfile_next` | the next EVENT, RECEIVED, OPEN or IMPORT record at or after the cursor and before `rawfile_synced_end` (COMMIT records are skipped), checked as at open. `RAWFILE_END` at the synced end; `RAWFILE_CORRUPT` for a bad record; `RAWFILE_IO` for a port failure; `RAWFILE_CLOSED` for a closed file. The pointers in `record` are valid until the next call on this cursor |
| `rawfile_event_bytes` | `48 + round8(len)` for EVENT, `64 + round8(len)` for RECEIVED, 0 for other types or `len > EV_MAX_PAYLOAD_BYTES` |
| `rawfile_put_event` | writes the frame, the origin (RECEIVED when `event->origin` is not NULL), the head as given, and zeroes payload and padding. Returns the record size, or 0 for a NULL pointer, a bad `len` or a size above `cap`. Does not seal |
| `rawfile_put_body` | writes and seals an OPEN or IMPORT record with `body`; returns its size, or 0 for another type, a body above `RAWFILE_MAX_BODY_BYTES` or a size above `cap` |
| `rawfile_seal` | computes the CRC over `[4, size)` and stores it at offset 0; false, and nothing written, when `size` is below 16, not a multiple of 8 or above `cap` |
| `rawfile_parse` | parses and checks one record that starts at `bytes`, of which `available` bytes are present; copies the head and the origin out with `memcpy`; `offset` is copied into the record, and `group` set to `offset`. False for anything that fails the checks of section 8.2 |
| `rawfile_record.group` | the offset of the first record of the record's group: exact in a visit of `rawfile_open`; for `rawfile_next`, the offset just after the last COMMIT the cursor passed, or the cursor's starting offset |
| `rawfile_crc32c` | CRC-32C, byte by byte from a 256-entry table; `"123456789"` gives `0xE3069283` |

A program without a host (the converter, dumps, the lake writer) uses exactly these functions: `rawfile_open`
with `read_only` and a visit to read committed groups, or `rawfile_open`, `rawfile_put_event`, `rawfile_seal`,
`rawfile_put_body` and `rawfile_commit` to write a new file.

### 3.5 `lib/rt/evwire/evwire.h`

```c
#ifndef LIB_RT_EVWIRE_EVWIRE_H
#define LIB_RT_EVWIRE_EVWIRE_H

#include <stdbool.h>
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
    EVWIRE_ENTRY_CLASH,
    EVWIRE_FOREIGN,
    EVWIRE_INSTANCE,
    EVWIRE_SLOT,
    EVWIRE_UNKNOWN_KIND,
    EVWIRE_ENTRY_MISMATCH,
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
    uint16_t instance;
    uint16_t kind;
    uint16_t other;
    uint64_t bytes;
    uint64_t limit;
    evcat_report catalog;
} evwire_report;

typedef struct {
    uint16_t system;
    uint16_t subsystem;
    uint16_t instance;
} evwire_place;

typedef struct {
    const ev_application *application;
    evwire_mode mode;
} evwire_args;

evwire_finding evwire_check(const evwire_args *args, evwire_report *report);
const char *evwire_finding_name(evwire_finding finding);
const ev_instance *evwire_instance(const ev_application *application, const evwire_place *place);
const ev_entry *evwire_kind_entry(const ev_application *application, uint16_t system, uint16_t kind);
uint16_t evwire_slot_kind(const ev_application *application, const evwire_place *place, uint16_t slot);

#endif
```

`evwire_check` runs findings 1 to 21 of section 7.1 in order and returns the first; findings 22 to 24 are
`evbound_check`'s. `report` (may be NULL) is fully written on every call: fields that do not apply are
`EVWIRE_NONE` or 0. A place names a subsystem instance (`subsystem` 0 to 4, `instance` its index) or a
system-scope instance (`subsystem` `EVWIRE_NONE`, `instance` its index in `shared`). `evwire_kind_entry` is the
entry of a kind of a system (`rt`, a subsystem catalog or the foreign catalog), or NULL. `evwire_slot_kind` is the
primary kind of a slot of the instance at `place` (section 6.1), or `EV_NO_KIND`. `evwire_finding_name` returns
the stable name of section 7.1, never NULL. The check needs no memory beyond its own frame.

### 3.6 `lib/rt/evbound/evbound.h`

```c
#ifndef LIB_RT_EVBOUND_EVBOUND_H
#define LIB_RT_EVBOUND_EVBOUND_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evwire/evwire.h"

evwire_finding evbound_check(evplan *plan, evwire_mode mode, evwire_report *report);
uint64_t evbound_step(const evplan *plan, uint16_t system, uint16_t kind, bool routed);

#endif
```

`evbound_check` runs findings 22 to 24 of section 7.1 on a built plan, using the `bound` and `pending` fields of
the plan's kind rows as its work space, and returns the first finding or `EVWIRE_OK`. In `EVWIRE_BENCH` mode only
`EVWIRE_CYCLE` is checked. `evbound_step` is the static bound of a step of `system` started by `kind`, as a
driver input or `rt.started` (`routed` false) or as a routed input (`routed` true), after a successful check;
otherwise 0.

### 3.7 `lib/rt/evplan/evplan.h`

```c
#ifndef LIB_RT_EVPLAN_EVPLAN_H
#define LIB_RT_EVPLAN_EVPLAN_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evwire/evwire.h"

enum { EVPLAN_NONE = 0xFFFF };

enum { EVPLAN_INPUT = 1, EVPLAN_ROUTED_IN = 2, EVPLAN_OUTLET = 4 };

typedef enum { EVPLAN_OK = 0, EVPLAN_ARG, EVPLAN_MEMORY, EVPLAN_WIRING } evplan_rc;

typedef struct {
    const ev_entry *entry;
    uint32_t handlers;
    uint32_t folds;
    uint32_t targets;
    uint16_t handler_count;
    uint16_t fold_count;
    uint16_t target_count;
    uint16_t flags;
    uint64_t bound;
    uint32_t pending;
    uint32_t reserved;
} evplan_kind;

typedef struct {
    uint16_t instance;
    uint16_t row;
    uint16_t selector;
    uint16_t route;
} evplan_ref;

typedef struct {
    const ev_module *module;
    void *state;
    const void *initial;
    uint16_t system;
    uint16_t subsystem;
    uint16_t scope;
    uint16_t number;
    uint16_t first_selector;
    uint16_t reserved;
    uint16_t slots[EV_MAX_SLOTS];
    ev_view_read reads[EV_MAX_READS];
    ev_view view;
} evplan_instance;

typedef struct {
    evplan_kind *kinds;
    uint32_t kind_cap;
    evplan_ref *refs;
    uint32_t ref_cap;
    evplan_instance *instances;
    uint32_t instance_cap;
} evplan_tables;

typedef struct {
    uint32_t kinds;
    uint32_t refs;
    uint32_t instances;
} evplan_counts;

typedef struct {
    uint32_t first_kind[EV_SCOPE_COUNT];
    uint16_t scope_entries[EV_SCOPE_COUNT];
    uint32_t first_instance;
    uint16_t instance_count;
    uint16_t selector_count;
    uint32_t step_bytes;
    uint32_t largest_input;
} evplan_system;

typedef struct {
    const ev_application *application;
    evwire_mode mode;
    evplan_tables tables;
    uint16_t system_count;
    bool built;
    evplan_system systems[EV_MAX_SYSTEMS];
} evplan;

typedef struct {
    const ev_application *application;
    evwire_mode mode;
    evplan_tables tables;
} evplan_args;

bool evplan_need(const ev_application *application, evplan_counts *counts);
evplan_rc evplan_build(evplan *plan, const evplan_args *args, evwire_report *report);
uint16_t evplan_system_count(const evplan *plan);
const evplan_kind *evplan_kind_of(const evplan *plan, uint16_t system, uint16_t kind);
evplan_kind *evplan_kind_work(evplan *plan, uint16_t system, uint16_t kind);
const evplan_ref *evplan_ref_at(const evplan *plan, uint32_t index);
uint16_t evplan_instance_count(const evplan *plan, uint16_t system);
evplan_instance *evplan_instance_at(const evplan *plan, uint16_t system, uint16_t number);
uint16_t evplan_selector_named(const evplan *plan, uint16_t system, const char *name);
const void *evplan_state(const evplan *plan, uint16_t system, uint16_t selector, uint32_t *bytes);
void evplan_clear_states(const evplan *plan, uint16_t system);
uint32_t evplan_step_bytes(const evplan *plan, uint16_t system);
uint32_t evplan_largest_input(const evplan *plan, uint16_t system);

#endif
```

| Item | Contract |
|---|---|
| numbering | `system` is the index in `application->systems`. Instances are numbered across the system: subsystems in declaration order and their instances in order, then the system-scope instances. Selectors likewise: instance order, then selector order. These orders are part of the replay contract (decision 38) |
| `evplan_need` | the table sizes the application needs: one kind row per entry of every catalog of every system (`rt`, subsystems, foreign), one reference per handler row, fold row and route target after relocation and binds, one instance per instance; false when the application fails the `EVWIRE_ARG` rules |
| `evplan_build` | `EVPLAN_ARG` for NULL arguments or a table pointer that is NULL with a non-zero capacity; `EVPLAN_MEMORY` when a capacity is below `evplan_need`; `EVPLAN_WIRING` when `evwire_check` in `mode` finds anything (the report says what). Else it fills the tables, relocates every slot (section 6.1), points each instance's view at its reads, slots, system number and scope base, copies every instance's `initial` into its state (zeroes the state when `initial` is NULL) and returns `EVPLAN_OK`. A failed build leaves the plan unusable: every accessor returns NULL, 0 or `EVPLAN_NONE` |
| `evplan_kind_of` | NULL for a kind with no entry in that system. Its handler references (instance, row) are in instance order; its fold references (instance, selector, row) in selector order; its targets (route index) in route order; `flags` has `EVPLAN_INPUT` for a declared input or `rt.started`, `EVPLAN_ROUTED_IN` when some route delivers into it, `EVPLAN_OUTLET` for a declared outlet or `rt.step_refused` |
| `evplan_kind_work` | the same row, writable, for `evbound` |
| `evplan_instance_at` | the instance, with its view; the step engine sets the view's tail fields around each handler call |
| `evplan_selector_named` | `<selector>` when that name is unique in the system, or `<subsystem>/<selector>` for a selector of a subsystem instance (two instances of one generic module carry the same selector name); `EVPLAN_NONE` when absent or ambiguous |
| `evplan_state` | the selector's part of its instance's state object and its size |
| `evplan_clear_states` | copies `initial` into every instance state of the system, or zeroes it; `memcpy` and `memset` only |
| `evplan_largest_input` | the largest inbox entry an input of the system can need: `8 + round8(payload max)` |

### 3.8 `lib/rt/evstep/evstep.h`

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
    const evplan *plan;
    void *scratch;
    uint32_t scratch_bytes;
    bool check_states;
} evstep_engine;

typedef struct {
    uint16_t system;
    bool stored;
    const rawfile_origin *origin;
    ev_head head;
    const unsigned char *payload;
} evstep_input;

typedef struct {
    unsigned char *bytes;
    uint32_t used;
    uint32_t cap;
} evstep_area;

typedef struct {
    uint64_t next_seq;
    uint32_t start;
    uint32_t bytes;
    uint32_t records;
    ev_refusal reason;
    uint16_t instance;
    uint16_t kind;
    uint16_t emit_kind;
    uint64_t at_seq;
} evstep_result;

typedef struct {
    uint16_t system;
    uint16_t instance;
    ev_head head;
    const unsigned char *payload;
} evstep_call_args;

evstep_rc evstep_run(const evstep_engine *engine, const evstep_input *input, evstep_area *area,
                     evstep_result *result);
evstep_rc evstep_call(const evstep_engine *engine, const evstep_call_args *call, evstep_area *area,
                      evstep_result *result);
void evstep_fold(const evplan *plan, uint16_t system, const ev_head *head, const unsigned char *payload);

#endif
```

**`evstep_run`** checks, writing nothing on failure: NULL arguments, an unknown system, an area or scratch not
8-aligned, `area->used > area->cap` (`EVSTEP_ARG`); `area->cap - area->used < evplan_step_bytes(system)`
(`EVSTEP_NO_ROOM`); an input that is not an input of the system (`EVSTEP_NOT_INPUT`: a driver input, `origin`
NULL, whose kind is not `EVPLAN_INPUT`; a routed input whose kind is not `EVPLAN_ROUTED_IN` and is not a routed
`rt.step_refused`); a payload failing `evcat_layout`, or `evcat_values` unless `stored` (`EVSTEP_INVALID`).
`stored` is set for every input read from the file: a routed record taken from a link cursor and every input that
replay re-runs. It then
writes the input record at `area->used` with `seq = input->head.seq`, `cause = 0`, `time_us =
input->head.time_us`, seals it, and processes records in place, oldest first, as section 0 shows:

1. Copy the record's head into a local `ev_head` with `memcpy`.
2. For each handler reference of its kind, in order: with `check_states`, take the CRC-32C of every state object
   of the system; zero the module's scratch (its `scratch_bytes` only); set the instance view's tail to the
   record's tail (`payload + entry->fixed_bytes`, `len - fixed_bytes`, or NULL and 0); call the row's thunk with
   the view, the local head, the payload in the area and the step's `ev_out`; clear the tail fields; check and
   seal every record the call committed (table below); with `check_states`, compare the CRCs.
3. Fold the record into every fold reference of its kind, in order, through the row's thunk with the instance's
   state plus the selector's offset.

The step's `ev_out`:

| Call | Effect, or refusal | When |
|---|---|---|
| `reserve` | `EV_REFUSED_OPEN_RESERVATION` | a reservation of this call is still open |
| `reserve` | `EV_REFUSED_UNDECLARED_EMIT` | `kind`, a slot relocated for the instance first, is not in this handler row's emits |
| `reserve` | `EV_REFUSED_TOO_MANY_EMITS` | this call already committed `most` records of `kind` |
| `reserve` | `EV_REFUSED_BAD_LENGTH` | `len` outside `[fixed_bytes, fixed_bytes + tail_max_bytes]` of the kind's entry |
| `reserve` | `EV_REFUSED_OVER_BUDGET` | the record would pass `start + step_bytes - EV_STEP_REFUSAL_BYTES` |
| `reserve` | success | writes frame and head (`len`, real `kind`, `reserved` 0, `seq` 0, `cause` = handled record's `seq`, `time_us` = step time), zeroes payload and padding, returns the payload |
| `commit` | `EV_REFUSED_COMMIT_WITHOUT_RESERVE` | no open reservation |
| `commit` | success | closes the reservation; nothing is checked yet |
| `scratch` | — | the module's scratch, already zeroed for this call |

When the handler call returns:

| Check, in order | Refused with |
|---|---|
| a reservation is still open | `EV_REFUSED_OPEN_RESERVATION` |
| every committed record: `evcat_layout`, `evcat_values`, zero padding after the payload | `EV_REFUSED_INVALID_EMIT` |
| with `check_states`: a state CRC differs | `EV_REFUSED_STATE_CHANGED` |
| none failed | each committed record gets the next `seq` in commit order and is sealed |

After the first refusal every `reserve` returns NULL and every `commit` does nothing; when the handler returns,
the step is cut back to the end of the input record, the bytes after it are zeroed, and one `rt.step_refused`
record is added and sealed: `seq` = input `seq + 1`, `cause` = input `seq`, `time_us` = step time, payload as in
section 9.4. The result is `EVSTEP_REFUSED`; the system's states have folded part of the step and must be
refolded by the caller. `result` gives the step's first byte, its bytes and records, `next_seq`, and for a
refusal the reason, instance, handled kind, attempted kind (`EV_NO_KIND` if none) and the `seq` being handled.
The engine keeps no state between calls: the same input against the same states gives the same bytes.

**`evstep_call`** calls one instance's handler on one event, without cascade and without folds, with the same
`ev_out`, the same checks at return and the same sealing. Outputs are written at `area->used`, numbered from
`head.seq + 1`, with `cause = head.seq` and `time_us = head.time_us`. `EVSTEP_ARG` when the instance does not
handle `head.kind`; a refusal discards the outputs and returns `EVSTEP_REFUSED` with the reason, writing no
`rt.step_refused` record.

**`evstep_fold`** folds one stored record into every fold reference of its kind in `system`, through the rows'
thunks; `head` is the caller's local copy of the record's head and `payload` its payload. It does nothing for a
kind with no entry.

### 3.9 `lib/rt/evlink/evlink.h`

```c
#ifndef LIB_RT_EVLINK_EVLINK_H
#define LIB_RT_EVLINK_EVLINK_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/rawfile/rawfile.h"

typedef enum {
    EVLINK_OK = 0,
    EVLINK_END,
    EVLINK_ARG,
    EVLINK_IO,
    EVLINK_CORRUPT,
    EVLINK_CATALOG,
    EVLINK_SYSTEMS,
    EVLINK_ORDER,
    EVLINK_BACKFILL,
    EVLINK_SKIPPED,
    EVLINK_MISMATCH
} evlink_rc;

typedef struct {
    uint64_t since;
    bool known;
} evlink_route;

typedef struct {
    uint64_t next;
    rawfile_cursor cursor;
    rawfile_record record;
    uint16_t kind;
    bool ready;
    bool known;
} evlink_target;

typedef struct {
    const evplan *plan;
    const rawfile *file;
    unsigned char *windows;
    uint32_t window_bytes;
    bool replay;
} evlink_args;

typedef struct {
    evlink_args args;
    uint64_t starts;
    uint64_t import_end;
    uint64_t opened_at;
    bool opened;
    bool imported;
    evlink_route routes[EV_MAX_ROUTES];
    evlink_target targets[EV_MAX_SYSTEMS];
} evlink;

typedef struct {
    uint16_t target;
    uint16_t kind;
    rawfile_record record;
} evlink_delivery;

bool evlink_init(evlink *links, const evlink_args *args);
evlink_rc evlink_apply(evlink *links, const rawfile_record *record);
evlink_rc evlink_begin(evlink *links);
uint32_t evlink_body(const evlink *links, unsigned char *body, uint32_t cap);
evlink_rc evlink_peek(evlink *links, uint16_t target, evlink_delivery *delivery);
void evlink_take(evlink *links, uint16_t target);
bool evlink_routed(const evlink *links, const rawfile_record *record, uint16_t target, uint16_t *kind);
uint64_t evlink_pending(evlink *links, uint16_t target);
uint64_t evlink_starts(const evlink *links);
uint64_t evlink_import_end(const evlink *links);

#endif
```

| Function | Contract |
|---|---|
| `evlink_init` | false for NULL pointers, `windows` not 8-aligned, or `window_bytes` below `RAWFILE_MIN_WINDOW_BYTES`; the windows are `system_count × window_bytes` bytes, one per target. Every route and target starts unknown, `starts` 0 |
| `evlink_apply` | takes one visited record. OPEN: the identity checks of section 8.5 (`EVLINK_SYSTEMS`, `EVLINK_CATALOG`); the start number, each listed target's position and each listed route's `since` become current, matched to this build's routes by (from, from kind, to, to kind); in replay mode it first requires that no routed record lies between a target's model position and the stored position (`EVLINK_SKIPPED`). IMPORT: records `import_end`; a second IMPORT or one after an OPEN is `EVLINK_ORDER`. RECEIVED in target T: in recovery mode T's position becomes at least the end of the origin record (`origin.offset + 48 + round8(len)`); in replay mode the model cursor's next routed record into T must have the origin's system, `seq` and offset, the record's kind must be its mapped kind, the payloads must be byte-equal, and the origin's offset must lie before the record's group (`EVLINK_MISMATCH`); then the model cursor takes it. Other records: nothing |
| `evlink_begin` | host only, after recovery. With `E` the synced end before the OPEN group is written: a route not listed in the last OPEN gets `since = E`, or, when it is a backfill route into a target that the last OPEN did not list, `since = max(64, import_end)`; a backfill route into a listed target is `EVLINK_BACKFILL`. A target the last OPEN did not list starts at `E`, or at the smallest `since` of its backfill routes. `starts` grows by 1 |
| `evlink_body` | writes the OPEN body of section 8.3 for the coming start; returns its size, 0 when it does not fit `cap` |
| `evlink_peek` | the next record routed into `target` at or after its position and before the synced end: an EVENT record of another system that a route delivers into `target` with `since <= offset`, or an EVENT `rt.step_refused` whose payload names `target` as its origin system. Records passed over move the position. `EVLINK_END` when there is none yet; `EVLINK_IO`, `EVLINK_CORRUPT` from the cursor. The record's pointers are valid until the next call for this target |
| `evlink_take` | moves the target's position past the peeked record |
| `evlink_routed` | whether `record` is routed into `target`, and as which kind |
| `evlink_pending` | the number of routed records into `target` after its position and before the synced end |
| `evlink_starts` | the count of starts: the last OPEN's start number, plus 1 after `evlink_begin` |

### 3.10 `lib/rt/evhost/evhost.h`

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
#include "lib/rt/evlink/evlink.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evwire/evwire.h"
#include "lib/rt/rawfile/rawfile.h"

enum { EVHOST_NONE = 0xFFFF, EVHOST_MAX_GROUP_STEPS = 4096, EVHOST_LOCK_DEADLINE = 1 };

typedef enum {
    EVHOST_OK = 0,
    EVHOST_IDLE,
    EVHOST_ARG,
    EVHOST_MEMORY,
    EVHOST_WIRING,
    EVHOST_LOCKED,
    EVHOST_POISONED,
    EVHOST_IO,
    EVHOST_NO_SPACE,
    EVHOST_CORRUPT,
    EVHOST_CATALOG,
    EVHOST_SYSTEMS,
    EVHOST_SEQUENCE,
    EVHOST_LINKS,
    EVHOST_GROUP,
    EVHOST_OUTLET,
    EVHOST_REFUSALS,
    EVHOST_NOT_OPEN,
    EVHOST_NOT_INPUT,
    EVHOST_INVALID,
    EVHOST_FULL
} evhost_rc;

typedef bool (*evhost_deliver_fn)(void *context, uint16_t system, const ev_head *head,
                                  const unsigned char *payload);

typedef struct {
    void *context;
    evhost_deliver_fn deliver;
} evhost_outlet;

typedef struct {
    unsigned char *bytes;
    size_t size;
} evhost_memory;

typedef struct {
    const ev_application *application;
    ports_kfs_t files;
    core_str_t file_name;
    ports_lock_t lock;
    core_str_t lock_key;
    ports_wall_t wall;
    evhost_outlet outlet;
    rawfile_guard *guard;
    evplan_tables tables;
    evhost_memory memory;
    void *scratch;
    uint32_t scratch_bytes;
    uint32_t group_bytes;
    uint32_t window_bytes;
    uint16_t group_steps;
    uint16_t refusal_limit;
    uint64_t reserve_bytes;
    bool check_states;
} evhost_config;

typedef struct {
    evhost_rc rc;
    evwire_report wiring;
    rawfile_rc file;
    evlink_rc links;
    uint16_t system;
    uint64_t seq;
    uint64_t offset;
    uint64_t records;
    uint64_t torn_bytes;
    uint64_t redelivered;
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
    uint32_t at;
    uint32_t first;
    uint32_t used;
    uint32_t cap;
    uint32_t entries;
    uint32_t reserved;
} evhost_inbox;

typedef struct {
    evhost_config config;
    evplan plan;
    rawfile file;
    evlink links;
    evhost_inbox inboxes[EV_MAX_SYSTEMS];
    uint64_t next_seq[EV_MAX_SYSTEMS];
    unsigned char *area;
    uint32_t area_cap;
    uint32_t group_limit;
    unsigned char *spare_window;
    uint64_t last_step_group;
    uint16_t last_system;
    uint16_t refusals;
    bool open;
    bool delivering;
    bool low_space;
} evhost;

size_t evhost_memory_bytes(const evhost_config *config);
evhost_rc evhost_open(evhost *host, const evhost_config *config, evhost_report *report);
evhost_rc evhost_push(evhost *host, const evhost_input *input);
evhost_rc evhost_run(evhost *host, evhost_ran *ran);
void evhost_close(evhost *host);
bool evhost_is_open(const evhost *host);
uint64_t evhost_starts(const evhost *host);
uint64_t evhost_next_seq(const evhost *host, uint16_t system);
uint64_t evhost_synced_end(const evhost *host);
uint16_t evhost_selector(const evhost *host, uint16_t system, const char *name);
const void *evhost_state(const evhost *host, uint16_t system, uint16_t selector, uint32_t *bytes);

#endif
```

The fields of `evhost` are private; they are in the header so that the type is real (decision 13). Users declare
the host `static`.

**Memory.** `evhost_memory_bytes` is the group area (`group_bytes + 32`), one window per system for its link
cursor plus one spare window for refolds and redelivery (`window_bytes` each), and every system's inbox
(`inbox_bytes`, rounded to 8); 0 when the application fails the `EVWIRE_ARG` rules or a size is out of range:
`group_bytes` outside `RAWFILE_MIN_GROUP_BYTES .. RAWFILE_MAX_GROUP_BYTES` or below some system's `step_bytes`,
`window_bytes` below `RAWFILE_MIN_WINDOW_BYTES`, `group_steps` outside `1 .. EVHOST_MAX_GROUP_STEPS`,
`refusal_limit` 0, or `reserve_bytes` below the floor `16 + RAWFILE_MAX_BODY_BYTES + 64 + Σ (step_bytes + 32)`
over the systems (the OPEN group and a start group of one group per system). The plan's tables are separate
typed arrays (`evplan_need`); the scratch object is the application's union of every module's scratch type, at
least the largest `scratch_bytes`.

**`evhost_open`** fills `report` (may be NULL) and returns the first failure. The sequence is section 9.5.

| Result | When | After |
|---|---|---|
| `EVHOST_ARG` | NULL host or config; NULL `deliver`; a port table with a NULL entry; memory, tables or scratch not 8-aligned; a bad size as above; scratch below the largest `scratch_bytes` | not open |
| `EVHOST_MEMORY` | `memory.size < evhost_memory_bytes(config)` or a table capacity below `evplan_need` | not open |
| `EVHOST_LOCKED` | `lock.acquire(lock_key, EVHOST_LOCK_DEADLINE)` does not return OK: one attempt, no wait; nothing else has been touched, the plan tables included | not open |
| `EVHOST_WIRING` | `evplan_build` or `evbound_check` in strict mode finds something; `report.wiring` says what | not open, lock released |
| `EVHOST_POISONED` | `rawfile_open` gave `RAWFILE_POISONED` | not open, lock released |
| `EVHOST_GROUP` | the file's `group_max` is above `group_bytes`, or some system's `step_bytes` is above `min(group_bytes, group_max)` | not open, lock released, file unchanged |
| `EVHOST_IO`, `EVHOST_NO_SPACE`, `EVHOST_CORRUPT` | `rawfile_open`, a commit of the OPEN or start group, or a cursor read failed (`report.file` holds the rawfile result) | not open, lock released, file as rawfile leaves it |
| `EVHOST_CATALOG`, `EVHOST_SYSTEMS` | an OPEN record names a catalog identity that is not a prefix of this build's, or systems that are not this build's first systems (section 8.5) | not open, lock released, file unchanged |
| `EVHOST_LINKS` | IMPORT after an OPEN or twice; a backfill route into a target the last OPEN listed (`report.links`) | not open, lock released, file unchanged |
| `EVHOST_SEQUENCE` | a stored record whose `seq` is not its system's next number, whose kind has no entry, or whose payload fails `evcat_layout` | not open, lock released, file unchanged |
| `EVHOST_OUTLET` | `deliver` returned false during redelivery or the start group | not open, lock released; the groups written stay |
| `EVHOST_REFUSALS` | the start group's refusals reached `refusal_limit` | as above |
| `EVHOST_OK` | recovered, OPEN group committed, outlets of the last step group delivered again, start group committed and delivered | open, lock held |

`report.records` counts folded records, `report.torn_bytes` the bytes cut, `report.redelivered` the outlets
delivered again.

**`evhost_push`** copies a driver input into the system's inbox: `EVHOST_NOT_OPEN`; `EVHOST_ARG` (NULL, unknown
system, NULL payload with `len > 0`); `EVHOST_NOT_INPUT` (kind not in the system's `inputs`); `EVHOST_INVALID`
(`evcat_layout` or `evcat_values` fails); `EVHOST_FULL` (the inbox has no room, or free space was below
`reserve_bytes` at the last check; nothing changes); else `EVHOST_OK`. Push returns no sequence number (ruling
G1): the input is numbered when its step starts. A push from inside `deliver` is allowed.

**Inbox.** A FIFO of entries `{u16 kind, u16 0, u32 len, payload, zero padding to 8}` in `inbox_bytes` bytes. An
entry never wraps: when the space left at the end is too small it is skipped and the entry starts at 0. A push
that does not fit, skip included, is `EVHOST_FULL`.

**`evhost_run`** runs one group (section 9.1): `EVHOST_NOT_OPEN`; `EVHOST_ARG` when called from inside
`deliver`; `EVHOST_IDLE` when no step ran; `EVHOST_IO`, `EVHOST_NO_SPACE` when the commit failed and
`EVHOST_CORRUPT`, `EVHOST_IO` when a link cursor read failed (the host closes); `EVHOST_OUTLET` when `deliver`
returned false (the host closes after the group is committed); `EVHOST_REFUSALS` when this run reached
`refusal_limit` refusals since open (the host closes after delivering); else `EVHOST_OK`. `ran` (may be NULL)
counts steps, records, bytes, refusals and outlets.

**`evhost_close`** releases the lock and closes the file; it does nothing on a closed host. After any close
`evhost_is_open` is false, `evhost_state` NULL, `evhost_next_seq`, `evhost_starts` and `evhost_synced_end` 0, and
`evhost_selector` `EVHOST_NONE`, so nothing of a group that did not commit leaks out.

`evhost_starts` is the count of starts of the file, this one included. `evhost_next_seq` is the next number of a
system. `evhost_selector` maps a selector name, as `evplan_selector_named` accepts it, to its system-wide number.
`evhost_state` returns the state and its size.

### 3.11 `lib/rt/evreplay/evreplay.h`

```c
#ifndef LIB_RT_EVREPLAY_EVREPLAY_H
#define LIB_RT_EVREPLAY_EVREPLAY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evlink/evlink.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evwire/evwire.h"
#include "lib/rt/rawfile/rawfile.h"

typedef enum {
    EVREPLAY_SAME = 0,
    EVREPLAY_ARG,
    EVREPLAY_MEMORY,
    EVREPLAY_WIRING,
    EVREPLAY_MISSING,
    EVREPLAY_POISONED,
    EVREPLAY_IO,
    EVREPLAY_CORRUPT,
    EVREPLAY_CATALOG,
    EVREPLAY_SYSTEMS,
    EVREPLAY_SEQUENCE,
    EVREPLAY_ORPHAN,
    EVREPLAY_LINK,
    EVREPLAY_DIFFERENT
} evreplay_rc;

typedef struct {
    const ev_application *application;
    ports_kfs_t files;
    core_str_t file_name;
    rawfile_guard *guard;
    evplan_tables tables;
    unsigned char *memory;
    size_t memory_bytes;
    void *scratch;
    uint32_t scratch_bytes;
    uint32_t group_bytes;
    uint32_t window_bytes;
    bool fold_only;
} evreplay_config;

typedef struct {
    evreplay_rc rc;
    evwire_report wiring;
    evlink_rc links;
    uint64_t steps;
    uint64_t imported;
    uint64_t records;
    uint64_t torn_bytes;
    uint64_t pending;
    uint16_t system;
    uint64_t step_seq;
    uint64_t offset;
    uint32_t byte;
} evreplay_report;

typedef struct {
    evreplay_config config;
    evplan plan;
    rawfile file;
    evlink links;
    uint64_t next_seq[EV_MAX_SYSTEMS];
    unsigned char *area;
    uint32_t area_cap;
    uint32_t compared;
    uint32_t produced;
    uint16_t step_system;
    bool in_step;
    bool refused;
    evreplay_report report;
} evreplay;

size_t evreplay_memory_bytes(const evreplay_config *config);
evreplay_rc evreplay_run(evreplay *replay, const evreplay_config *config, evreplay_report *report);
uint64_t evreplay_next_seq(const evreplay *replay, uint16_t system);
uint16_t evreplay_selector(const evreplay *replay, uint16_t system, const char *name);
const void *evreplay_state(const evreplay *replay, uint16_t system, uint16_t selector, uint32_t *bytes);

#endif
```

`evreplay_run` never writes the file: it opens it with `read_only` and its own guard check. Memory is the group
area (`group_bytes + 32`), one model-cursor window per system and one spare window. Results: `EVREPLAY_SAME` when
every step after the imported range re-ran to the stored bytes and every link check held; `EVREPLAY_DIFFERENT` at
the first byte that differs, with the step's system, the `seq` of its input, the file offset of the differing
record and the byte inside it; `EVREPLAY_ORPHAN` when a record that is not an input appears where a step must
start; `EVREPLAY_LINK` when a model cursor check fails (`report.links` says which); the others as for
`evhost_open`. `report.imported` counts records of the imported range; `report.pending` counts routed records not
yet delivered at the end of the file, over all targets (0 for a file whose host ran to idle). With `fold_only`
it re-runs nothing and checks no link: it folds every record and leaves the states for a projection (port.md R7).
Section 10.2 has the algorithm.

### 3.12 `lib/rt/evtest/evtest.h` (test kit)

```c
#ifndef LIB_RT_EVTEST_EVTEST_H
#define LIB_RT_EVTEST_EVTEST_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evwire/evwire.h"

enum { EVTEST_MAX_KINDS = 512, EVTEST_MAX_REFS = 1024, EVTEST_MAX_INSTANCES = EV_MAX_INSTANCES + EV_MAX_SHARED };

typedef enum {
    EVTEST_OK = 0,
    EVTEST_ARG,
    EVTEST_MEMORY,
    EVTEST_WIRING,
    EVTEST_UNKNOWN_KIND,
    EVTEST_NOT_HANDLED,
    EVTEST_INVALID,
    EVTEST_REFUSED,
    EVTEST_OUTPUT
} evtest_rc;

typedef struct {
    const ev_subsystem *subsystem;
    const ev_catalog *foreign;
    const ev_instance *shared;
    uint16_t shared_count;
    const char *module;
    unsigned char *area;
    uint32_t area_bytes;
    void *scratch;
    uint32_t scratch_bytes;
} evtest_config;

typedef struct {
    uint16_t kind;
    uint32_t len;
    const void *payload;
    int64_t time_us;
} evtest_event;

typedef struct {
    evtest_config config;
    ev_system system;
    const ev_system *systems[1];
    ev_application application;
    evplan plan;
    evplan_kind kinds[EVTEST_MAX_KINDS];
    evplan_ref refs[EVTEST_MAX_REFS];
    evplan_instance instances[EVTEST_MAX_INSTANCES];
    uint16_t instance;
    uint64_t next_seq;
    uint32_t outputs;
    uint32_t output_bytes;
    ev_refusal refusal;
} evtest;

evtest_rc evtest_open(evtest *bench, const evtest_config *config, evwire_report *report);
evtest_rc evtest_fold(evtest *bench, const evtest_event *event);
evtest_rc evtest_deliver(evtest *bench, const evtest_event *event);
uint32_t evtest_output_count(const evtest *bench);
bool evtest_output(const evtest *bench, uint32_t index, ev_head *head, const unsigned char **payload);
ev_refusal evtest_refusal(const evtest *bench);
const void *evtest_state(const evtest *bench, const char *selector, uint32_t *bytes);
uint64_t evtest_next_seq(const evtest *bench);

#endif
```

The bench builds, inside itself, an application with one system named `bench` that holds `subsystem` (all its
instances, with the state objects the test declared), `foreign` and `shared`, and plans it in `EVWIRE_BENCH`
mode; `evbound_check` runs in that mode too. A subsystem larger than the bench tables is `EVTEST_MEMORY`.
`evtest_fold` checks layout and values, gives the event the next `seq` and folds it into every fold row of its
kind. `evtest_deliver` checks the event (`EVTEST_UNKNOWN_KIND`, `EVTEST_INVALID`), requires that the instance named
`module` handles it (`EVTEST_NOT_HANDLED`), gives it the next `seq`, drops the previous outputs and calls the
handler once through `evstep_call` with `check_states` set; it folds nothing. Then it re-parses every output with
`rawfile_parse`, `evcat_layout` and `evcat_values`; any failure is `EVTEST_OUTPUT` (a runtime defect, never a module
one). Outputs keep their order; `evtest_output` copies the head into `*head` and sets `*payload`, or returns false
past the count. A test declares the bench `static` (R15): it is about 40 KB.

## 4. How a module is written

The sample application has two systems. `kiosk` takes asks from a driver and answers them; `tally` keeps 64
counters. A valid ask crosses to `tally` as `counts.add` and comes back as `counts.added` or `counts.refused`. A
generic module, `roll.call`, has one instance in `tally.counts` and one in `kiosk.desk`; on every start each
instance announces itself with `roll.present`, and kiosk folds both announcements into one selector.

| System | Subsystem (scope) | Instance | Handles | Emits (most per call) | Selectors |
|---|---|---|---|---|---|
| kiosk | desk (1) | `desk.desk` | `desk.ask` | `desk.answer` 1, `desk.waiting` 1, `counts.add` (slot 0) 1 | `desk.book`, `desk.roster` |
| kiosk | | | `counts.added` (slot 1) | `desk.answer` 1 | |
| kiosk | | | `counts.refused` (slot 2) | `desk.answer` 1 | |
| kiosk | desk (1) | `roll.call` | `rt.started` | `roll.present` (slot 0) 1 | `roll.label` (constant) |
| tally | counts (1) | `counts.counter` | `counts.add` | `counts.added` 1, `counts.refused` 1 | `counts.totals` |
| tally | counts (1) | `roll.call` | `rt.started` | `roll.present` (slot 0) 1 | `roll.label` (constant) |

Routes: `counts.add` kiosk → tally; `counts.added`, `counts.refused` and `roll.present` tally → kiosk. The last one
delivers into kiosk's own `roll.present` kind, so kiosk's `desk.roster` folds the announcements of both instances
as one kind (many-to-one). `kiosk` declares `desk.ask` as input and `desk.answer` as outlet; `tally` has neither.

The worked example is `counts.counter`. Section 4.6 shows what `desk.desk` adds (a tail, slots for another
system's entries) and section 4.7 the generic module.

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
    COUNTS_REFUSED = COUNTS_SCOPE * EV_SCOPE_KINDS + 2,
    COUNTS_ROLL_PRESENT = COUNTS_SCOPE * EV_SCOPE_KINDS + 3
};

enum {
    COUNTS_COUNTERS = 64,
    COUNTS_COUNTER_MAX = 1000,
    COUNTS_LABEL_MAX = 32,
    COUNTS_AMOUNT_LIMIT = 1000,
    COUNTS_TOTAL_LIMIT = 5000,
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

extern const ev_entry counts_add_entry;
extern const ev_entry counts_added_entry;
extern const ev_entry counts_refused_entry;
extern const ev_catalog counts_catalog;

#endif
```

`counts_catalog.c` (the descriptor rows):

```c
#include "systems/demo_tally/counts/catalog/counts_catalog.h"

#include "lib/mod/roll/catalog/roll_catalog.h"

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

const ev_entry counts_add_entry = {
    .name = "counts.add", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(counts_add),
    .fields = counts_add_fields, .field_count = sizeof counts_add_fields / sizeof counts_add_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = COUNTS_LABEL_MAX};

const ev_entry counts_added_entry = {
    .name = "counts.added", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(counts_added),
    .fields = counts_added_fields, .field_count = sizeof counts_added_fields / sizeof counts_added_fields[0]};

const ev_entry counts_refused_entry = {
    .name = "counts.refused", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(counts_refused),
    .fields = counts_refused_fields, .field_count = sizeof counts_refused_fields / sizeof counts_refused_fields[0]};

static const ev_entry *const counts_entries[] = {
    &counts_add_entry, &counts_added_entry, &counts_refused_entry, &roll_present_entry};

static const ev_catalog *const counts_libraries[] = {&roll_library};

const ev_catalog counts_catalog = {
    .name = "tally.counts",
    .scope = COUNTS_SCOPE,
    .entries = counts_entries,
    .entry_count = sizeof counts_entries / sizeof counts_entries[0],
    .libraries = counts_libraries,
    .library_count = sizeof counts_libraries / sizeof counts_libraries[0],
};
```

Rules for this file: one `static const ev_field <entry>_fields[]` and one `const ev_entry <entry>_entry` per own
entry, rows with designated initializers in struct order, the field name string equal to the member named in
`offsetof` (a nested member as `a.b`), counts by `sizeof`; library entries are listed by pointer and never
redefined. These are what `tools/evlock.py lint` reads (section 7.3). Index 3 is the library entry
`roll.present`, appended because catalogs only grow.

`counts.lock` (the real hashes of the layouts above):

```
lock 1 tally.counts 1
0 counts.add 2cca27c1b8aa38ee28f27620054b4b0fbb27c54a9b70ae602ff518bf1bbe0e63
1 counts.added 4f24554a1848cdacdcfcf3ed3da2e693c142ae5d0ffad3a0a5a30ce851e256f2
2 counts.refused 4a8d03e211073fe79c8654829e5d1e141906da60edbd21375c797a50058659a3
3 roll.present 991fd5d5d7e8c2538a64043aa4260277f9ed2c8c0e18076e7238834edbfcda83
head 4 ac585859fe1f175e5a3577948c386853d94f043dab16d9568d58e4a72db23156
```

`BUCK`:

```python
load("@gate//rules:c.bzl", "c_embed", "c_library", "c_test")

c_library(
    name = "catalog",
    srcs = ["counts_catalog.c"],
    headers = ["counts_catalog.h"],
    deps = ["//lib/mod/roll/catalog:catalog"],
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
| `src/counter_glue.h`, `src/counter_glue.c` | author now, in the fixed shape of section 5 | yes, generated |
| `tests/counter_test.c`, `tests/counter_fuzz.c` | author | no |

`counter.h` (the module's public header: its descriptor, its state struct and the selector types other modules of
`counts` may read):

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

typedef struct {
    counter_totals totals;
} counter_state;

_Static_assert(sizeof(counter_totals) == 520, "the totals state is 520 bytes");

extern const ev_module counter_module;

#endif
```

`src/counter_glue.h`:

```c
#ifndef SYSTEMS_DEMO_TALLY_COUNTS_COUNTER_SRC_COUNTER_GLUE_H
#define SYSTEMS_DEMO_TALLY_COUNTS_COUNTER_SRC_COUNTER_GLUE_H

#include <stdbool.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"
#include "systems/demo_tally/counts/counter/counter.h"

const counter_totals *counter_read_totals(const ev_view *view);
bool counter_emit_added(ev_out *out, const counts_added *event);
bool counter_emit_refused(ev_out *out, const counts_refused *event);

void counter_on_add(const ev_view *view, const ev_head *head, const counts_add *event, ev_out *out);
void counter_totals_on_added(counter_totals *state, const ev_head *head, const counts_added *event);

#endif
```

`src/counter_glue.c` (the fixed shape; section 5.2 states it item by item):

```c
#include <stddef.h>
#include <string.h>

#include "systems/demo_tally/counts/counter/src/counter_glue.h"

static void counter_thunk_add(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    counts_add event;
    memcpy(&event, payload, sizeof event);
    counter_on_add(view, head, &event, out);
}

static void counter_totals_thunk_added(void *state, const ev_head *head, const unsigned char *payload) {
    counts_added event;
    memcpy(&event, payload, sizeof event);
    counter_totals_on_added(state, head, &event);
}

static const ev_emit counter_add_emits[] = {
    {.kind = COUNTS_ADDED, .most = 1, .entry = &counts_added_entry},
    {.kind = COUNTS_REFUSED, .most = 1, .entry = &counts_refused_entry},
};

static const ev_handler counter_handlers[] = {
    {.kind = COUNTS_ADD, .least = sizeof(counts_add), .entry = &counts_add_entry, .handle = counter_thunk_add,
     .emits = counter_add_emits, .emit_count = sizeof counter_add_emits / sizeof counter_add_emits[0]},
};

static const ev_fold counter_totals_folds[] = {
    {.kind = COUNTS_ADDED, .least = sizeof(counts_added), .entry = &counts_added_entry,
     .fold = counter_totals_thunk_added},
};

static const ev_selector counter_selectors[] = {
    {.name = "counts.totals", .offset = offsetof(counter_state, totals), .bytes = sizeof(counter_totals),
     .folds = counter_totals_folds, .fold_count = sizeof counter_totals_folds / sizeof counter_totals_folds[0]},
};

static const ev_read counter_reads[] = {
    {.selector = "counts.totals", .bytes = sizeof(counter_totals)},
};

const ev_module counter_module = {
    .name = "counts.counter",
    .handlers = counter_handlers,
    .handler_count = sizeof counter_handlers / sizeof counter_handlers[0],
    .reads = counter_reads,
    .read_count = sizeof counter_reads / sizeof counter_reads[0],
    .selectors = counter_selectors,
    .selector_count = sizeof counter_selectors / sizeof counter_selectors[0],
    .state_bytes = sizeof(counter_state),
};

const counter_totals *counter_read_totals(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(counter_totals));
}

bool counter_emit_added(ev_out *out, const counts_added *event) {
    unsigned char *payload = ev_reserve(out, COUNTS_ADDED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool counter_emit_refused(ev_out *out, const counts_refused *event) {
    unsigned char *payload = ev_reserve(out, COUNTS_REFUSED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
```

Every access to an event is a `memcpy` between a local of the entry's struct type and bytes; every access to state
goes through the state object's own type (`counter_totals_on_added` receives the `void *` the plan computed from
`&tally_counter_state` plus the selector's offset). Nothing in this file depends on the compiler's aliasing rules.

`src/counter_on.c` (what the author really writes):

```c
#include <stdbool.h>
#include <stdint.h>

#include "systems/demo_tally/counts/counter/src/counter_glue.h"

static void refuse(ev_out *out, const counts_add *event, uint16_t reason) {
    counts_refused refused = {.ticket = event->ticket, .counter = event->counter, .reason = reason};
    (void)counter_emit_refused(out, &refused);
}

static void confirm(ev_out *out, const counts_add *event, int64_t total) {
    counts_added added = {.ticket = event->ticket, .total = total, .counter = event->counter};
    (void)counter_emit_added(out, &added);
}

static bool total_fits(int64_t total) {
    return total >= -COUNTS_TOTAL_LIMIT && total <= COUNTS_TOTAL_LIMIT;
}

void counter_on_add(const ev_view *view, const ev_head *head, const counts_add *event, ev_out *out) {
    const counter_totals *totals = counter_read_totals(view);
    int64_t total;
    (void)head;
    if (totals == NULL) return;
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

The handler needs no checks of `counter >= 1`, of the amount's range or of the reserved bytes: the layout and value
checks ran on the event before any handler saw it (a driver input at push, an emitted record when sealed; a routed
record was value-checked when its origin sealed it).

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

The bench, its area and the state object are `static`: the sealed `-Wframe-larger-than=512` applies to tests too.

```c
#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"
#include "systems/demo_tally/counts/counter/counter.h"

enum { AREA_BYTES = 4096 };

static _Alignas(8) unsigned char bench_area[AREA_BYTES];
static counter_state bench_counter_state;
static evtest bench;

static const ev_instance bench_instances[] = {
    {.module = &counter_module, .state = &bench_counter_state, .state_bytes = sizeof bench_counter_state},
};

static const ev_subsystem bench_subsystem = {
    .name = "counts", .catalog = &counts_catalog, .instances = bench_instances, .instance_count = 1};

static bool open_bench(void) {
    evtest_config config = {.subsystem = &bench_subsystem, .module = "counts.counter", .area = bench_area,
                            .area_bytes = sizeof bench_area};
    evwire_report report;
    return evtest_open(&bench, &config, &report) == EVTEST_OK;
}

static evtest_rc deliver_add(uint32_t counter, int32_t amount) {
    counts_add add = {.ticket = 7, .counter = counter, .amount = amount};
    evtest_event event = {.kind = COUNTS_ADD, .len = sizeof add, .payload = &add, .time_us = 1000};
    return evtest_deliver(&bench, &event);
}

static evtest_rc fold_added(uint32_t counter, int64_t total) {
    counts_added added = {.ticket = 3, .total = total, .counter = counter};
    evtest_event event = {.kind = COUNTS_ADDED, .len = sizeof added, .payload = &added, .time_us = 900};
    return evtest_fold(&bench, &event);
}

static void check_only_output(ctest_t *t, uint16_t kind, const void *expected, uint32_t bytes) {
    ev_head head = {0};
    const unsigned char *payload = NULL;
    CHECK_EQ_U64(t, evtest_output_count(&bench), 1);
    CHECK(t, evtest_output(&bench, 0, &head, &payload));
    if (payload == NULL) return;
    CHECK_EQ_U64(t, head.kind, kind);
    CHECK_EQ_MEM(t, payload, head.len, expected, bytes);
}

static void t_add_to_empty_counter_confirms_amount(ctest_t *t) {
    counts_added expected = {.ticket = 7, .total = 25, .counter = 3};
    CHECK(t, open_bench());
    CHECK_EQ_I64(t, deliver_add(3, 25), EVTEST_OK);
    check_only_output(t, COUNTS_ADDED, &expected, sizeof expected);
}

static void t_add_builds_on_folded_total(ctest_t *t) {
    counts_added expected = {.ticket = 7, .total = 15, .counter = 3};
    CHECK(t, open_bench());
    CHECK_EQ_I64(t, fold_added(3, 40), EVTEST_OK);
    CHECK_EQ_I64(t, deliver_add(3, -25), EVTEST_OK);
    check_only_output(t, COUNTS_ADDED, &expected, sizeof expected);
}

static void t_add_to_counter_past_64_is_refused_unknown(ctest_t *t) {
    counts_refused expected = {.ticket = 7, .counter = 65, .reason = COUNTS_REFUSED_UNKNOWN};
    CHECK(t, open_bench());
    CHECK_EQ_I64(t, deliver_add(65, 1), EVTEST_OK);
    check_only_output(t, COUNTS_REFUSED, &expected, sizeof expected);
}

static void t_add_past_total_limit_is_refused_full(ctest_t *t) {
    counts_refused expected = {.ticket = 7, .counter = 2, .reason = COUNTS_REFUSED_FULL};
    CHECK(t, open_bench());
    CHECK_EQ_I64(t, fold_added(2, COUNTS_TOTAL_LIMIT), EVTEST_OK);
    CHECK_EQ_I64(t, deliver_add(2, 1), EVTEST_OK);
    check_only_output(t, COUNTS_REFUSED, &expected, sizeof expected);
}

static void t_folded_added_sets_total(ctest_t *t) {
    uint32_t bytes = 0;
    const counter_totals *totals;
    CHECK(t, open_bench());
    CHECK_EQ_I64(t, fold_added(5, -12), EVTEST_OK);
    totals = evtest_state(&bench, "counts.totals", &bytes);
    CHECK(t, totals != NULL && bytes == sizeof(counter_totals));
    if (totals == NULL) return;
    CHECK_EQ_I64(t, totals->total[4], -12);
    CHECK_EQ_U64(t, totals->changes, 1);
}

static void t_add_with_counter_zero_is_invalid(ctest_t *t) {
    CHECK(t, open_bench());
    CHECK_EQ_I64(t, deliver_add(0, 1), EVTEST_INVALID);
}

CTEST_SUITE("counter",
            {"add_to_empty_counter_confirms_amount", t_add_to_empty_counter_confirms_amount},
            {"add_builds_on_folded_total", t_add_builds_on_folded_total},
            {"add_to_counter_past_64_is_refused_unknown", t_add_to_counter_past_64_is_refused_unknown},
            {"add_past_total_limit_is_refused_full", t_add_past_total_limit_is_refused_full},
            {"folded_added_sets_total", t_folded_added_sets_total},
            {"add_with_counter_zero_is_invalid", t_add_with_counter_zero_is_invalid})
```

`evtest_open` rebuilds the plan, which copies initial content or zeroes `bench_counter_state`, so every test
starts from an empty state. `tests/counter_fuzz.c` opens the same bench once, takes the fuzzer's bytes as a
`counts.add` payload (kind fixed, `len` = input size up to `COUNTS_ADD_BYTES + COUNTS_LABEL_MAX`) and delivers it;
the only allowed results are `EVTEST_OK` and `EVTEST_INVALID`, and `EVTEST_OK` must leave exactly one output.

A test may depend on other modules of its own subsystem (ruling G7) when the handler reads their selectors: it
lists their instances in its bench subsystem with their own static state objects.

### 4.4 The system declaration: `systems/demo_tally/system/`

The system declaration owns the state objects (decision 12) and gives each instance its initial content.

```c
#include "systems/demo_tally/system/tally_system.h"

#include "lib/mod/roll/roll.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"
#include "systems/demo_tally/counts/counter/counter.h"

static counter_state tally_counter_state;
static roll_state tally_roll_state;
static const roll_state tally_roll_initial = {.label = {.len = 5, .text = "tally"}};

static const ev_instance tally_counts_instances[] = {
    {.module = &counter_module, .state = &tally_counter_state, .state_bytes = sizeof tally_counter_state},
    {.module = &roll_module, .state = &tally_roll_state, .initial = &tally_roll_initial,
     .state_bytes = sizeof tally_roll_state},
};

static const ev_subsystem tally_subsystems[] = {
    {.name = "counts", .catalog = &counts_catalog, .instances = tally_counts_instances,
     .instance_count = sizeof tally_counts_instances / sizeof tally_counts_instances[0]},
};

const ev_system tally_system = {
    .name = "tally",
    .subsystems = tally_subsystems,
    .subsystem_count = sizeof tally_subsystems / sizeof tally_subsystems[0],
    .step_bytes = 1024,
};
```

`kiosk_system` (`systems/demo_kiosk/system/`) is the same shape: instances `desk.desk` (state `desk_state`) and
`roll.call` (initial label `"kiosk desk"`) in subsystem `desk`, `.foreign = &kiosk_foreign`, `.inputs =
{{DESK_ASK, &desk_ask_entry}}`, `.outlets = {{DESK_ANSWER, &desk_answer_entry}}`, `.step_bytes = 1024` and
`.inbox_bytes = 8192`. The foreign catalog `kiosk.foreign` lives next to it in `systems/demo_kiosk/foreign/`.

### 4.5 The application: `apps/demo/app/`

```c
#include "apps/demo/app/demo_app.h"

#include "lib/mod/roll/catalog/roll_catalog.h"
#include "systems/demo_kiosk/desk/catalog/desk_catalog.h"
#include "systems/demo_kiosk/foreign/kiosk_foreign.h"
#include "systems/demo_kiosk/system/kiosk_system.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"
#include "systems/demo_tally/system/tally_system.h"

static const ev_system *const demo_systems[] = {&kiosk_system, &tally_system};

static const ev_route demo_routes[] = {
    {.from = DEMO_KIOSK, .from_kind = KIOSK_FOREIGN_COUNTS_ADD, .to = DEMO_TALLY, .to_kind = COUNTS_ADD,
     .entry = &counts_add_entry},
    {.from = DEMO_TALLY, .from_kind = COUNTS_ADDED, .to = DEMO_KIOSK, .to_kind = KIOSK_FOREIGN_COUNTS_ADDED,
     .entry = &counts_added_entry},
    {.from = DEMO_TALLY, .from_kind = COUNTS_REFUSED, .to = DEMO_KIOSK, .to_kind = KIOSK_FOREIGN_COUNTS_REFUSED,
     .entry = &counts_refused_entry},
    {.from = DEMO_TALLY, .from_kind = COUNTS_ROLL_PRESENT, .to = DEMO_KIOSK, .to_kind = DESK_ROLL_PRESENT,
     .entry = &roll_present_entry},
};

const ev_application demo_application = {
    .name = "demo",
    .systems = demo_systems,
    .system_count = sizeof demo_systems / sizeof demo_systems[0],
    .routes = demo_routes,
    .route_count = sizeof demo_routes / sizeof demo_routes[0],
};
```

`demo_app.h` declares `enum { DEMO_KIOSK = 0, DEMO_TALLY = 1 };`, `enum { DEMO_PLAN_KINDS = 15, DEMO_PLAN_REFS = 15,
DEMO_PLAN_INSTANCES = 4 };` and `extern const ev_application demo_application;`. Whoever opens a host on it
declares the tables (`static evplan_kind kinds[DEMO_PLAN_KINDS];` and so on). Its test `demo_wiring_test`
requires: `evplan_need` equals those three sizes; `evplan_build` and `evbound_check` in strict mode return OK; a
copy of the application with the first route removed fails with `cross-system-without-link`.

### 4.6 What `desk.desk` adds

The kiosk catalogs, layouts and locks:

| Catalog | Index | Entry | Fixed part (offset) | Tail | Border |
|---|---|---|---|---|---|
| `kiosk.desk` (scope 1) | 0 | `desk.ask` | `request u32` (0) 0..255, `counter u32` (4), `amount i32` (8), `label_bytes u16` (12) part 0..32, `reserved u8[2]` (14) | text 32 | internal |
| | 1 | `desk.waiting` | `request u32` (0) 0..255, `reserved u32` (4) | none | internal |
| | 2 | `desk.answer` | `total i64` (0), `counter u32` (8), `request u32` (12) 0..255, `outcome u16` (16) 1..5, `reserved u8[6]` (18) | none | internal |
| | 3 | `roll.present` | the library entry (section 4.7) | text 32 | external |
| `kiosk.foreign` (15) | 0, 1, 2 | `counts.add`, `counts.added`, `counts.refused` | the `tally.counts` entries, by pointer | | external |

```
lock 1 kiosk.desk 1
0 desk.ask 67bc7c7a9002a2b808dd1cdc718b8262295a456bfb4f49a5af99d441e93bdb1b
1 desk.waiting c8917c5286ac9eecf22a0f97fcf0a4f1a737bd3032a938ee0e32ec7cbdf633e1
2 desk.answer 6979e5a72dee58bdcf11c3acba34a139e54abf45cc3efd7b75054677902d5f02
3 roll.present 991fd5d5d7e8c2538a64043aa4260277f9ed2c8c0e18076e7238834edbfcda83
head 4 097f85c15312ac62bf1266a0f66db726d2f3700c96ed8449c0605c907c65fd46
```

```
lock 1 kiosk.foreign 15
0 counts.add 2cca27c1b8aa38ee28f27620054b4b0fbb27c54a9b70ae602ff518bf1bbe0e63
1 counts.added 4f24554a1848cdacdcfcf3ed3da2e693c142ae5d0ffad3a0a5a30ce851e256f2
2 counts.refused 4a8d03e211073fe79c8654829e5d1e141906da60edbd21375c797a50058659a3
head 3 d310f87e184606706fb9e48654806fecfea0ccf81fff91ad1dd1865ffb89e634
```

`systems/demo_kiosk/foreign/kiosk_foreign.h` names the foreign kinds for the routes; the desk module does not use
them. It names tally's entries by slot, so it can never confuse tally's numbering with kiosk's (R11):

```c
enum {
    DESK_SLOT_COUNTS_ADD = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    DESK_SLOT_COUNTS_ADDED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    DESK_SLOT_COUNTS_REFUSED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2
};

static const ev_entry *const desk_slots[] = {&counts_add_entry, &counts_added_entry, &counts_refused_entry};
```

The plan relocates each slot to the kind of kiosk that lists that entry: none of the three is in `kiosk.desk`, so
each resolves to its index in `kiosk.foreign` (section 6.1).

Behaviour: `desk.ask` with a request already in `desk.book` answers outcome 5 (duplicate); with `counter` 0 or
above 1,000, or an amount outside ±1,000, answers outcome 4 (rejected) at once; otherwise emits `counts.add`
(ticket = request, label copied) and `desk.waiting`. `counts.added` answers outcome 1 with the total;
`counts.refused` answers 2 (full) or 3 (unknown counter). `desk.book` folds `desk.ask` (marks the request seen),
`desk.waiting` (waiting + 1) and `desk.answer` (marks it answered; waiting − 1 for outcomes 1 to 3); its state is
`{uint64_t seen[4]; uint64_t answered[4]; uint32_t waiting; uint32_t reserved;}`, 72 bytes. `desk.roster` folds
`roll.present` (`DESK_ROLL_PRESENT`, kiosk's own kind, which also receives tally's announcements) into
`{uint64_t presents[16];}`, 128 bytes, counting per system number. The module's state struct is `desk_state {
desk_book book; desk_roster roster; }`.

The tail and the slot emit add these glue functions, of the fixed shape:

```c
unsigned char *desk_emit_counts_add(ev_out *out, const counts_add *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, DESK_SLOT_COUNTS_ADD, COUNTS_ADD_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
```

and the author's code that uses them, reading the tail of `desk.ask` in place:

```c
static void desk_forward(const ev_view *view, ev_out *out, const desk_ask *event) {
    counts_add add = {.ticket = event->request, .counter = event->counter, .amount = event->amount,
                      .label_bytes = event->label_bytes};
    desk_waiting waiting = {.request = event->request};
    uint32_t label_bytes = 0;
    const unsigned char *label = ev_view_tail(view, &label_bytes);
    unsigned char *tail = desk_emit_counts_add(out, &add, label_bytes);
    if (tail == NULL) return;
    if (label_bytes > 0) memcpy(tail, label, label_bytes);
    ev_commit(out);
    (void)desk_emit_waiting(out, &waiting);
}
```

A tail entry's emit function returns the tail to fill; the author fills it and calls `ev_commit`. An entry without
a tail has an emit function that commits itself and returns `bool`.

### 4.7 A generic module: `lib/mod/roll/`

The library catalog `lib/mod/roll/catalog/`:

| Catalog | Index | Entry | Fixed part (offset) | Tail | Border |
|---|---|---|---|---|---|
| `roll` (library) | 0 | `roll.present` | `starts u64` (0), `system u16` (8) 1..16, `base u16` (10), `label_bytes u16` (12) part 0..32, `reserved u16` (14) | text 32 | external |

```
lock 1 roll library
0 roll.present 991fd5d5d7e8c2538a64043aa4260277f9ed2c8c0e18076e7238834edbfcda83
head 1 ab4c676b8b295fb4d01d96cf03a2390f975944b4c6a7950389a44e20fc9b4b78
```

`roll_catalog.h` declares `typedef struct { uint64_t starts; uint16_t system; uint16_t base; uint16_t
label_bytes; uint16_t reserved; } roll_present;`, `extern const ev_entry roll_present_entry;` and `extern const
ev_catalog roll_library;` (`.scope = EV_SCOPE_LIBRARY`, no libraries of its own). It defines no kind numbers: a
library entry has a kind only where a catalog lists it.

`roll.h`:

```c
typedef struct {
    uint16_t len;
    uint16_t reserved;
    char text[32];
} roll_label;

typedef struct {
    roll_label label;
} roll_state;

extern const ev_module roll_module;
```

The glue names `roll.present` only by slot and `rt.started` by its runtime kind, which is the same in every system:

```c
enum { ROLL_SLOT_PRESENT = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0, ROLL_LABEL_MAX = 32 };

static const ev_entry *const roll_slots[] = {&roll_present_entry};

static const ev_emit roll_started_emits[] = {
    {.kind = ROLL_SLOT_PRESENT, .most = 1, .entry = &roll_present_entry},
};

static const ev_handler roll_handlers[] = {
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = roll_thunk_started, .emits = roll_started_emits, .emit_count = 1},
};

static const ev_selector roll_selectors[] = {
    {.name = "roll.label", .offset = offsetof(roll_state, label), .bytes = sizeof(roll_label)},
};
```

`roll.label` has no fold rows: it is a constant selector, filled from the instance's `initial` object at build
and at every refold. The handler:

```c
void roll_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    const roll_label *label = roll_read_label(view);
    roll_present present = {.starts = event->starts, .system = ev_view_system(view), .base = ev_view_base(view)};
    unsigned char *tail;
    (void)head;
    if (label == NULL || label->len > ROLL_LABEL_MAX) return;
    present.label_bytes = label->len;
    tail = roll_emit_present(out, &present, label->len);
    if (tail == NULL) return;
    memcpy(tail, label->text, label->len);
    ev_commit(out);
}
```

In `tally.counts`, slot 0 relocates to `COUNTS_ROLL_PRESENT` (4099); in `kiosk.desk` to `DESK_ROLL_PRESENT`
(4099 too, in kiosk's numbering). Each instance's `ev_view_base` is 4096 and its `ev_view_system` is its system
number, so the two announcements differ in the payload, never in how the module was written.

### 4.8 What a module author writes

1. A catalog, if the subsystem owns entries: structs, rows, entries, the catalog, its lock and lock test
   (section 4.1). A library catalog is the same with `EV_SCOPE_LIBRARY` and entries named `<library>.<word>`.
2. In `<module>.h`: the selector state types, the module's state struct `<module>_state` holding one member per
   selector, and `extern const ev_module <module>_module;`.
3. In `src/<module>_on.c`: one function per handled kind, `void <module>_on_<event>(const ev_view *view, const
   ev_head *head, const <entry> *event, ev_out *out)`. It reads state only through `<module>_read_<selector>`,
   the event's tail only through `ev_view_tail`, emits only through `<module>_emit_<entry>`, and returns after a
   false or NULL from an emit function.
4. In `src/<module>_fold.c`: one function per (selector, kind), `void <module>_<selector>_on_<event>(<state>
   *state, const ev_head *head, const <entry> *event)`, with a fourth parameter `ev_bytes tail` when the entry has
   a tail.
5. The glue, item by item as section 5.2 says, nothing else.
6. Tests on the bench (section 4.3), with every bench, area and state object `static`.

A system author writes the system declaration (section 4.4): one state object per instance, initial content where
wanted, binds where a slot needs one, inputs, outlets, budgets. An application author writes the routes and the
plan table sizes (section 4.5).

## 5. Dispatch, typed emit and typed read before the generator

### 5.1 Choice

Table dispatch with typed thunks (ruling A7), hand-written now in a fixed shape in two files per module
(`src/<module>_glue.h`, `src/<module>_glue.c`), which G4 later generates instead. Every function in the glue is a
few lines with complexity 1 or 2 whatever the number of kinds, so the glue meets the function limits as it is. The
common function types (`ev_handle_fn`, `ev_fold_fn`) take `const unsigned char *payload`; each thunk copies the
fixed part into a local of the entry's type, so no function pointer is cast and no payload is read through a typed
pointer.

### 5.2 Glue items

| Glue item | Shape |
|---|---|
| handler thunk | `static void <module>_thunk_<event>(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out)`: `<entry> event; memcpy(&event, payload, sizeof event); <module>_on_<event>(view, head, &event, out);` |
| fold thunk | `static void <module>_<selector>_thunk_<event>(void *state, const ev_head *head, const unsigned char *payload)`: the same copy, then the typed fold; for a tail entry it also builds `ev_bytes tail = {payload + sizeof event, head->len - sizeof event}` |
| emit table per handler | `static const ev_emit <module>_<event>_emits[]`, rows `{.kind, .most, .entry}` |
| handler table | `static const ev_handler <module>_handlers[]`, rows `{.kind, .least = sizeof(<entry>), .entry = &<entry>_entry, .handle = <thunk>, .emits, .emit_count}` |
| fold table per selector | `static const ev_fold <module>_<selector>_folds[]`, rows `{.kind, .least, .entry, .fold}` |
| selector table | `static const ev_selector <module>_selectors[]`, rows `{.name, .offset = offsetof(<module>_state, <member>), .bytes = sizeof(<type>), .folds, .fold_count}`; no folds for a constant selector |
| read table | `static const ev_read <module>_reads[]`, rows `{.selector = "<name>", .bytes = sizeof(<type>)}` |
| slot table | `static const ev_entry *const <module>_slots[]` and `enum { <MODULE>_SLOT_<ENTRY> = EV_SCOPE_SLOT * EV_SCOPE_KINDS + <i> }`, only when the module names entries it does not own or is generic |
| descriptor | `const ev_module <module>_module = {...}` with `.state_bytes = sizeof(<module>_state)` and `.scratch_bytes`, the only non-static object |
| read accessor | `const <type> *<module>_read_<selector>(const ev_view *view)` returning `ev_view_state(view, <k>, sizeof(<type>))`, `k` the row of that selector in the read table |
| emit function, no tail | `bool <module>_emit_<entry>(ev_out *out, const <entry> *event)`: reserve `sizeof *event`, `memcpy` in, `ev_commit`, true; false on NULL |
| emit function, tail | `unsigned char *<module>_emit_<entry>(ev_out *out, const <entry> *event, uint32_t tail_bytes)`: reserve `<ENTRY>_BYTES + tail_bytes`, `memcpy` the fixed part in, return the tail; NULL on NULL |

The tables are the declared wiring of the module. When G4 exists, the same lists move into the build file and the
generator writes both glue files from them.

### 5.3 Undeclared emits and reads fail, never silently

| Mistake | Where it fails |
|---|---|
| emitting a kind that has no emit function | build: the function does not exist |
| an emit function for a kind that no emit row declares | `tools/evborders.py`, rule `glue-emit-undeclared`; at run time the step is refused with `EV_REFUSED_UNDECLARED_EMIT`, stored, and the module's tests fail |
| emitting a declared kind from a handler whose row does not declare it | run time: `EV_REFUSED_UNDECLARED_EMIT` (the check is per row) |
| emitting more than `most` | run time: `EV_REFUSED_TOO_MANY_EMITS` |
| changing an emitted record after `ev_commit` | impossible through the glue: the handler holds only its local copy; a raw write still fails at the return check or the CRC |
| writing state through a view pointer | `-Wcast-qual` for a cast; any other route: `EV_REFUSED_STATE_CHANGED` in every test (decision 45) |
| reading a selector that has no accessor | build |
| `ev_reserve(`, `ev_view_state(`, `out->` or `view->` in a module source other than `src/*_glue.c` | `tools/evborders.py`, rule `raw-contract-call` (R21) |
| a read accessor whose index or size does not match its row | `tools/evborders.py`, rule `glue-read-mismatch` |
| a thunk whose local type is not the struct of its row's entry, or a row whose `.least` is not that struct's size | `tools/evborders.py`, rule `thunk-entry-mismatch`; the wiring check also requires `least == entry->fixed_bytes` |
| a row whose kind and entry disagree, after relocation | wiring check: `entry-mismatch` (R11) |
| a read row naming a selector outside the subsystem and not system-scope, an unknown one, or with the wrong size | wiring check: `read-outside-subsystem`, `selector-unknown`, `read-size` |
| a handled or emitted kind the system does not know, or an internal kind of another subsystem | wiring check: `kind-unknown`, `internal-event-crosses-subsystem` |

### 5.4 Rules every author can rely on and must follow

- The cascade is breadth first (decision 1): when one call emits X then Y, the handlers of X run, then those of
  Y; Y's handler sees X folded but none of X's children. A decision that must see X's consequences belongs in
  X's handler chain, not Y's.
- A handler keeps no pointer between calls: the view, the payload, the tail, scratch and reserved memory are valid
  only during the call.
- Locals of entry structs count against the 512-byte frame: one fixed part is at most 256 bytes, so a handler
  holds at most one large local at a time.
- Time may be unknown (`ev_time_known`) and need not increase.
- An emit function's false or NULL means the step is already refused; the handler returns at once.
- A module never handles a runtime kind other than `rt.started`, never emits one, and may fold both.

## 6. Instancing, library catalogs, routes and shared state

### 6.1 Slots and how the plan relocates them

A module names a kind it does not own by **slot**: kind `EV_SCOPE_SLOT × 4096 + i`, where `i` indexes the
module's `slots` list. A generic module names every non-runtime kind by slot; a system module uses slots for
entries of other systems (as `desk.desk` does) and absolute kinds for its own subsystem and its system's other
subsystems. Slot kinds are never stored: the plan replaces them per instance, and `ev_reserve` replaces a slot
kind before anything is written.

For the instance at place P (system S, subsystem B with scope s), slot `i` resolves as follows:

| Slot | Primary kind | Further kinds |
|---|---|---|
| `slots[i]` names an entry | the first bind of slot `i`, if the instance has one; else `s × 4096 + j` when B's catalog lists that entry (the same pointer) at index `j`; else `15 × 4096 + j` when S's foreign catalog lists it at `j`; else unresolved (`EVWIRE_SLOT`) | every further bind of slot `i` |
| `slots[i]` is NULL (an open slot) | the first bind of slot `i`; else none, and the slot is inert | none |

- A handler row or fold row with a slot kind gets one plan reference per resolved kind, primary and further:
  this is how one instance handles or folds the same entry arriving as several kinds (many-to-one inside a
  system, decision 35).
- An emit row with a slot kind allows the primary kind only. `ev_reserve` with a slot kind writes the primary
  kind; an inert open slot is `EV_REFUSED_UNDECLARED_EMIT`.
- An open slot may appear only in emit rows, with `.entry = NULL`; its entry is the bound kind's entry. It lets a
  generic module emit kinds the instance's subsystem defines (host.md's `unwrap` emits each subsystem's typed
  requests this way): the system declaration binds slot `k` to the kind, and the module emits through a glue
  function that takes the slot and a byte payload.
- A bind `{slot, kind}` names a kind of S: of B, of another subsystem of S (then external), of the foreign
  catalog, or of `rt`. Its entry must be `slots[slot]` for a named slot.

The plan stores the primary kinds in `evplan_instance.slots`; the view's `slots` points at them, so
`ev_view_kind(view, i)` gives the real kind of slot `i` (for example to compare it with a kind a declaration
table names).

### 6.2 What an instance learns from its view

| Accessor | Value | Use |
|---|---|---|
| `ev_view_system` | the system number, index + 1 | identify the system in a payload |
| `ev_view_base` | `scope × 4096` of the instance's subsystem; 0 for a system-scope instance | identify the subsystem in a payload (host.md's `scope` fields); `base + index` is the kind of entry `index` of the subsystem's own catalog |
| `ev_view_kind` | the primary kind of a slot | compare kinds, fill a kind into a payload |

One instance per subsystem that lists the module (a second one is `name-twice`). Because each subsystem's kinds
differ, an event on a subsystem's bus reaches only that subsystem's instance, without any filter at run time.

### 6.3 Names, library catalogs and what the lock files contain

| Thing | Name | Notes |
|---|---|---|
| system, subsystem | one word | |
| subsystem catalog | `<system>.<subsystem>` | scope 1 to 5 |
| own entry | `<subsystem>.<word>` | the last part of its catalog's name |
| library catalog | `<library>`, one word | `EV_SCOPE_LIBRARY`; in `lib/mod/<library>/catalog` or a library's own `catalog` directory; may not share its name with a subsystem of any system that lists it |
| library entry | `<library>.<word>` | defined once; listed by pointer in every subsystem catalog that uses it; same name and hash everywhere; exempt from the subsystem prefix rule |
| foreign catalog | `<system>.foreign` | scope 15; lists other systems' external entries by pointer, under their owners' names |
| runtime catalog | `rt` | entries `rt.<word>` |
| system module, its selectors | `<subsystem>.<word>` | |
| generic module, its selectors | `<library>.<word>` | the library must be listed by the instance's subsystem catalog |
| system-scope module, its selectors | `<system>.<word>` | |

Within one system a name means one entry object: two different entries with one name are `entry-name-clash`,
while one library entry listed by three subsystems is fine and gives three kinds.

Lock files:

| Lock | First line | Lines |
|---|---|---|
| subsystem catalog | `lock 1 <system>.<subsystem> <scope>` | every entry it lists, own and library, at its index, with its hash |
| library catalog | `lock 1 <library> library` | the library's entries |
| foreign catalog | `lock 1 <system>.foreign 15` | the listed entries |
| `rt` | `lock 1 rt 0` | the runtime entries |

A library entry's hash is the same in its library's lock and in every lock that lists it; `tools/evlock.py`
reports `library-hash-mismatch` otherwise. Growing a library means appending to its lock; a subsystem picks up the
new entry by appending it to its own catalog and lock.

### 6.4 Routes

A route copies EVENT records of `from_kind` of system `from` into system `to` as `to_kind`. The three kinds
(`from_kind`, `to_kind`, the route's `entry`) name one entry. Allowed shapes:

| Shape | Example | Rule |
|---|---|---|
| one to one | `counts.add` kiosk (foreign) → tally (own) | the usual case |
| one to many | one kind routed to two systems | one route per target |
| many to one | `reply.rows` from five subsystems of two systems into Front's one `reply.rows` kind | several routes with one (`to`, `to_kind`) |
| into an own kind | tally's `roll.present` into kiosk's own `roll.present` | `to_kind` may be an external kind of a subsystem of `to`, not only a foreign one |

Two routes with one (`from`, `from_kind`, `to`) are refused: one record would arrive twice. A RECEIVED record is
never routed on; only EVENT records are.

A route is **new to a file** when the last OPEN record does not list it. A new route starts at the end of the file
(its `since` is the synced end before the new OPEN group), so a new route never replays history by accident. A
**backfill** route starts at the first record after the imported range instead, and is allowed only into a
system that the last OPEN did not list (a new system); a backfill route into a system already in the file is
refused at open (`EVHOST_LINKS`), because its cursor would have to move back over records other routes already
delivered. Open question 3 asks whether more is needed.

### 6.5 System-scope selectors

`ev_system.shared` lists instances of fold-only modules (`systems/<S>/shared/<module>`): no handler rows, no
slots. Their selectors fold external kinds only (of any subsystem of S, of S's foreign catalog, or `rt`), and every
module of every subsystem of S may read them. A read resolves in the reader's own subsystem first, then among the
system-scope selectors. A copy of another system's state is such a selector over that system's external events as
they arrive on a link (ruling F3). System-scope instances are numbered after all subsystem instances, and they do
not count against the five subsystems or the twenty instances of a subsystem.

### 6.6 Constant selectors and initial content

A selector with no fold rows is constant. Its content comes from the instance's `initial` object, which has the
module's state struct type and is copied over the whole state object at build and before every refold; a NULL
`initial` means zeroes. A selector with folds may also start from initial content. The runtime touches the state
object only with `memcpy` and `memset` (decision 12).

### 6.7 What the wiring check verifies for these

| Rule | Finding |
|---|---|
| a library listed by a subsystem catalog passes its own check; every non-prefixed entry is a listed library's | `catalog-layout` (`EVCAT_LIBRARY`) |
| one name, one entry object, per system | `entry-name-clash` |
| an instance's `state_bytes` equals its module's; selector parts lie inside the state and do not overlap | `instance-malformed` |
| a system-scope instance has no handler rows and no slots | `instance-malformed` |
| every named slot resolves; binds name kinds of the system whose entry is the slot's; open slots only in emit rows | `slot-unresolved` |
| every row's entry is the entry of its kind after relocation; `least` equals the entry's fixed size | `entry-mismatch` |
| an instance of scope s touches internal kinds of scope s only; a system-scope selector folds external kinds only | `internal-event-crosses-subsystem` |
| a module appears at most once per subsystem | `name-twice` |
| routes: kinds external, one entry, no duplicate delivery | `route-malformed` |
| reads: own subsystem or system scope | `read-outside-subsystem`, `selector-unknown` |

## 7. Interim checks

All checks are written so that the gate can take them over: the C checks keep running inside the product; the
Python checks are the gate's G1, G3 and G4 judges in waiting, reading the same files the gate will read.

| Check | Where it runs | Reads | Fails on |
|---|---|---|---|
| Wiring | `evplan_build` (which runs `evwire_check`) and `evbound_check` inside `evhost_open`, `evreplay_run`, `evtest_open`; the c_test `apps/<app>/app/tests/<app>_wiring_test` of every application; fixtures in `lib/rt/evwire/tests` and `lib/rt/evbound/tests` | the C declarations | every finding of 7.1 |
| Catalog lock | the c_test `<catalog dir>/tests/<name>_lock_test` of every catalog of every form; `tools/evlock.py lint`, `check`, `grows <base>` | the descriptor rows, the struct text, the lock files, the lock files on the base commit | 7.3 |
| Border | `tools/evborders.py` | `tools/evscopes.toml`, every `BUCK` under `systems/`, `apps/` and `lib/mod`, `lib/drv`, `lib/edge`, `lib/view`, the module sources | 7.4 |
| States unchanged by handlers | the step engine, with `check_states`, in every test and bench | the state objects | `EV_REFUSED_STATE_CHANGED` |

`tools/wave5-check.sh <base-rev>` runs `evlock.py lint`, `evlock.py check`, `evlock.py grows <base-rev>` and
`evborders.py`, and exits non-zero on any finding. The lead runs it against the integration branch before every
merge, next to the tests in both modes (ruling H1); a task runs it too, but its result does not replace the
lead's. The C checks run in every test run, so an agent cannot pass its tests with a broken wiring or a stale lock;
the Python checks compare with the base commit, so a lock edited to match a changed struct fails at merge.

### 7.1 The wiring check

`evwire_check` returns the first of findings 1 to 21 in this order; `evbound_check` then checks 22 to 24.
"Strict only" findings are skipped in `EVWIRE_BENCH`.

| # | Finding | Name | When |
|---|---|---|---|
| 1 | `EVWIRE_ARG` | `declaration-malformed` | NULL where a pointer is needed; a list NULL with a count; a row with a NULL thunk; a row with a NULL entry other than an emit row of an open slot; an instance with a NULL state and `state_bytes > 0` |
| 2 | `EVWIRE_TOO_MANY` | `too-many` | a limit of `evdecl.h` passed: systems, subsystems, instances per subsystem, system-scope instances, handlers, emits, `most` 0 or above 64, reads, selectors, folds per selector, slots, binds, routes, inputs, outlets; `state_bytes` or `scratch_bytes` above the cap |
| 3 | `EVWIRE_NAME` | `name-malformed` | a system, subsystem, module or selector name breaks the grammar or its prefix rule (section 6.3) |
| 4 | `EVWIRE_NAME_TWICE` | `name-twice` | two systems or two subsystems of a system with one name; a module twice in a subsystem; two selectors with one name in a subsystem; a system-scope selector named like any other selector of the system |
| 5 | `EVWIRE_CATALOG` | `catalog-layout` | `evcat_check` fails on `rt`, a subsystem catalog or a foreign catalog (`report.catalog`) |
| 6 | `EVWIRE_SCOPE` | `scope-taken` | two subsystems of a system with one scope; a subsystem catalog whose scope is not 1 to 5; a foreign catalog whose scope is not 15 |
| 7 | `EVWIRE_ENTRY_CLASH` | `entry-name-clash` | two different entry objects with one name among the catalogs of one system |
| 8 | `EVWIRE_FOREIGN` | `foreign-not-owned` | strict only: a foreign entry that no subsystem catalog of another system lists, or that a subsystem catalog of its own system lists |
| 9 | `EVWIRE_INSTANCE` | `instance-malformed` | section 6.7 |
| 10 | `EVWIRE_SLOT` | `slot-unresolved` | a slot kind past the module's slots; a named slot that does not resolve; a bind past the slots, to a kind with no entry, to a kind whose entry is not the slot's, or twice to one kind; an open slot outside an emit row; a slot row whose entry is not `slots[i]` |
| 11 | `EVWIRE_UNKNOWN_KIND` | `kind-unknown` | an absolute kind in a row, input, outlet or route with no entry in its system |
| 12 | `EVWIRE_ENTRY_MISMATCH` | `entry-mismatch` | a row, input, outlet or route whose entry is not the entry of its kind after relocation; `least` not equal to the entry's `fixed_bytes` |
| 13 | `EVWIRE_RUNTIME_KIND` | `runtime-kind` | a handler row of a scope-0 kind other than `rt.started`; any emit of a scope-0 kind; an input, outlet or route naming a scope-0 kind |
| 14 | `EVWIRE_HANDLER_TWICE` | `handler-twice` | two handler rows of one instance, or two fold rows of one selector, that resolve to one kind; one kind twice in a row's emits after relocation |
| 15 | `EVWIRE_INTERNAL_CROSSES` | `internal-event-crosses-subsystem` | an instance of scope s handles, emits or folds an internal kind of scope t ≠ s (1 to 5); a system-scope selector folds an internal kind; a route names an internal kind |
| 16 | `EVWIRE_UNKNOWN_SELECTOR` | `selector-unknown` | a read names no selector of its subsystem, of any subsystem, or of the system scope |
| 17 | `EVWIRE_READ_OUTSIDE` | `read-outside-subsystem` | a read names a selector of another subsystem that is not system-scope |
| 18 | `EVWIRE_READ_SIZE` | `read-size` | a read's `bytes` differs from the selector's |
| 19 | `EVWIRE_ROUTE` | `route-malformed` | `from` or `to` out of range or equal; `from_kind` not an external kind of `from` (subsystem or foreign); `to_kind` not an external kind of `to`; the kinds' entries and `entry` not one object; two routes with one `from`, `from_kind` and `to` |
| 20 | `EVWIRE_CROSS_WITHOUT_LINK` | `cross-system-without-link` | strict only: an instance of S emits a foreign kind with no route from S, or a handler or fold row of S consumes a foreign kind that no route delivers into S |
| 21 | `EVWIRE_NO_SUBSCRIBER` | `event-without-subscriber` | strict only: a kind an instance of S emits, or an input of S, with no handler row, fold row, route from S or outlet of S, whose entry is not `EV_RECORDED_ONLY` |
| 22 | `EVWIRE_CYCLE` | `cascade-cycle` | the graph with an edge k → j for every handler reference of k whose row may emit j has a cycle; `kind` is a kind on it |
| 23 | `EVWIRE_STEP_BUDGET` | `step-budget-exceeded` | strict only: for some start kind of S (below), its bound plus `EV_STEP_REFUSAL_BYTES` exceeds `step_bytes`; `bytes` is the bound, `limit` the budget |
| 24 | `EVWIRE_INBOX` | `inbox-too-small` | `step_bytes` 0 or above `EV_MAX_STEP_BYTES`; a system with inputs whose `inbox_bytes` is below `evplan_largest_input` or above the cap |

### 7.2 The bound

For a kind `k` of system S, `rec(k)` is `48 + round8(fixed + tail max)`. The cascade bound is `C(k) = rec(k) +
Σ over handler references h of k, Σ over the emits (j, most) of h's row after relocation: most × C(j)`, computed
without recursion in reverse topological order (Kahn's algorithm over the graph of finding 22, using the plan's
`bound` and `pending` fields), with saturating 64-bit sums. The start kinds of S and their bounds:

| Start kind | Bound |
|---|---|
| every declared input, and `rt.started` | `C(k)` |
| every kind a route delivers into S | `C(k) + 16` (a RECEIVED record is 16 bytes longer) |
| a routed `rt.step_refused` | `64 + 32 = 96` (no handler may take it; folds add nothing) |

This is `step-budget-exceeded` of G5 as a byte count and finding 22 its `cascade-cycle`; both replace today's
start-up rules (`RXW_RANK_CYCLE`, `RXW_QUEUE_BOUND` in `lib/rt/rxwire/rxwire.h`). The sample's bounds, each plus
80 for a refusal, against 1,024: kiosk `desk.ask` 328, `rt.started` 152, routed `counts.added` 160,
`counts.refused` 152, `roll.present` 112, refusal 96; tally routed `counts.add` 256, `rt.started` 152. The kiosk
inbox needs `8 + 48 = 56` bytes and has 8,192.

### 7.3 The catalog lock check

| Part | Where | What it proves |
|---|---|---|
| layout | `evcat_check` in the lock test | no implicit padding, aligned fields, fixed part at most 256, roles and tail rules, the 64 KB cap; offsets come from `offsetof`, so the compiler confirms them |
| lock matches catalog | `evcat_lock_check` in the lock test | the lock file equals what the rows hash to: `entry-changed`, `entry-removed`, `entry-reordered`, `lock-stale` |
| rows match structs | `tools/evlock.py lint` | in each catalog `.c`, every field row's name equals the member in its `offsetof` (dotted for nested structs), its scalar equals the member's type (`uint8_t` … `int64_t`, `char`), its `count` the array length, and the rows list every leaf member in struct order; findings `row-name`, `row-type`, `row-count`, `row-missing`; an entry defined in a catalog whose prefix it does not carry is `library-entry-redefined` |
| hash from the struct text | `tools/evlock.py check` | an independent Python implementation builds the canonical text from the struct text (flattening nested structs) and the rows' roles and tail data, and compares the hashes with the lock; a library entry's hash must equal its library lock's (`library-hash-mismatch`). The C and Python implementations must agree, which is what the gate's G3 scanner will do |
| only grows | `tools/evlock.py grows <base-rev>` | every lock file on the base commit is, line for line, a prefix of the current one apart from its head line; a removed lock file fails; finding `lock-not-extending-base` |

A catalog of any form without a lock file or without a `*_lock_test` target in its `BUCK` is a finding of
`tools/evborders.py` (`catalog-without-lock`). Lock growth is enforced when the lead runs the script before a merge
(R21): inside its own task an agent could regenerate a lock and pass its tests, and the merge step is what stops
that.

### 7.4 The border check

`tools/evscopes.toml` (product-owned now; G1's gate-owned scope file later, with the same content):

```toml
[[application]]
name = "demo"
root = "apps/demo"
systems = ["systems/demo_kiosk", "systems/demo_tally"]

[libraries]
module_may_use = ["lib/rt/evcontract", "lib/rt/evdecl", "lib/base/core", "lib/fmt", "lib/ds", "lib/view",
                  "lib/mod/*/catalog"]
test_may_use = ["lib/rt/evtest", "lib/rt/evcat", "lib/rt/evplan", "lib/rt/evwire", "lib/sim"]
```

Path kinds (ruling G8):

| Path | Kind | Rules |
|---|---|---|
| `systems/<S>/<B>/catalog` | catalog | may use `lib/rt/evdecl`, library catalogs and other systems' `catalog` targets |
| `systems/<S>/<B>/<M>` | module | module rules |
| `systems/<S>/shared/<M>` | system-scope module | module rules; `shared` is not a subsystem name |
| `systems/<S>/foreign` | foreign catalog | catalog rules |
| `systems/<S>/system` | system declaration | may use the modules and catalogs of S, generic modules and library catalogs |
| `apps/<A>/**` | composition | anything a system declaration may use, every system of the application, `lib/rt`, `lib/drv`, `lib/io` |
| `lib/mod/<L>` | generic module | module rules; may not use anything under `systems/` |
| `lib/mod/<L>/catalog` | library catalog | catalog rules |
| `lib/drv/**` | driver | may use ports and `lib/io`; no module may use it |
| `lib/edge/**` | edge library | pure; only drivers may use it |
| `lib/view/**` | view library | stateless; modules may use it |

`tools/evborders.py` reads each `BUCK` with Python's `ast` (Starlark parsed as Python syntax; `deps` and
`exported_deps` must be literal lists) and reports:

| Finding | When |
|---|---|
| `target-without-scope` | a target under `systems/` or `apps/` in no declared system or application root |
| `module-reaches-host` | a module, generic module or catalog depends on something under `lib/` outside `module_may_use` (for example `lib/rt/evhost`, `lib/io`, `lib/sim`, `lib/drv`, `lib/edge`) |
| `crosses-subsystem` | a module depends on anything of another subsystem except its `catalog` target |
| `crosses-system` | a module, catalog, foreign catalog or system declaration depends on anything of another system except a `catalog` target |
| `generic-reaches-system` | a target under `lib/mod` depends on anything under `systems/` or `apps/` |
| `test-reaches-component` | a module's test depends on a module of another subsystem or on a system declaration; modules of its own subsystem are allowed (ruling G7) |
| `catalog-without-lock` | a catalog directory of any form without a `*.lock` file, a `c_embed` of it, or a `*_lock_test` |
| `application-without-wiring-test` | an application without `apps/<A>/app/tests/*_wiring_test.c` registered as a `c_test` |
| `raw-contract-call` | `ev_reserve(`, `ev_view_state(`, `out->` or `view->` in a module source other than `src/*_glue.c` |
| `glue-emit-undeclared` | in a glue file, a kind passed to `ev_reserve` that is in no `ev_emit` row of the same file |
| `glue-read-mismatch` | an accessor's `ev_view_state(view, k, sizeof(T))` where row `k` of the read table does not say `sizeof(T)` |
| `thunk-entry-mismatch` | a thunk's local type differs from the struct of its row's `.entry`, or `.least` is not `sizeof` that struct |
| `glue-shape` | a glue file that does not match the shape of section 5.2 |

The source rules are textual and rely on the fixed shape and on the fixed parameter names `view` and `out`.

### 7.5 Handlers do not change state

With `check_states`, the step engine takes CRC-32C of every state object of the system before each handler call
and after it returns; a difference refuses the step with `EV_REFUSED_STATE_CHANGED`. A handler can change state
only by a const-dropping cast (`-Wcast-qual` stops it), an integer round trip or a stray write; this catches all
three in every test. `evtest` always sets the flag; the exit tests and the bench set it; production leaves it off
because it costs one pass over all state per handler call. Ruling H2 asks for it in the sanitizer build only; the
runtime cannot tell the build mode without the preprocessor, so the flag stands in for it (open question 1).

## 8. The raw event file

### 8.1 Header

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

### 8.2 Records

Every record starts 8-aligned with a 16-byte frame:

| Offset | Bytes | Field |
|---|---|---|
| 0 | 4 | CRC-32C of bytes `[4, size)` |
| 4 | 4 | `size`, the whole record, a multiple of 8 |
| 8 | 2 | system number (index + 1); 0 for OPEN, COMMIT and IMPORT |
| 10 | 1 | type: 1 EVENT, 2 RECEIVED, 3 OPEN, 4 COMMIT, 5 IMPORT |
| 11 | 1 | zero |
| 12 | 4 | detail: the origin system number for RECEIVED, the body bytes for OPEN and IMPORT, else 0 |

| Type | After the frame | Size |
|---|---|---|
| EVENT | the 32-byte head at 16, payload at 48, zero padding to 8 | `48 + round8(len)` |
| RECEIVED | `origin_seq u64` at 16, `origin_offset u64` at 24, head at 32, payload at 64, zero padding | `64 + round8(len)` |
| OPEN | the body (8.3) at 16, zero padding | `16 + round8(body bytes)`, body at most 16,384 |
| COMMIT | `group_bytes u32` at 16, `records u32` at 20, `group_number u64` at 24 | 32 |
| IMPORT | the body (8.3) at 16, zero padding | `16 + round8(body bytes)` |

A record is valid when: `size` is at least 16, a multiple of 8, at most `RAWFILE_MAX_RECORD_BYTES`, and fits the
bytes present; the CRC matches; the type is known; zero fields are zero; for EVENT and RECEIVED the head's
`reserved` is 0, `len` at most `EV_MAX_PAYLOAD_BYTES`, `size` equals the formula and padding is zero; for RECEIVED
the origin system is not 0 and not its own system; for COMMIT `size` is 32 and system 0. Event records carry their
`seq`, so nothing else numbers them. All arithmetic on sizes and offsets is 64-bit.

### 8.3 OPEN and IMPORT bodies

The OPEN body, written by the host at every start:

| Offset | Bytes | Field |
|---|---|---|
| 0 | 2 | system count `n` |
| 2 | 2 | route count `r` |
| 4 | 4 | zero |
| 8 | 8 | start number: the count of OPEN records in the file, this one included |
| 16 | per system | 48 bytes of name, zero-padded; `u64` link position (the offset its cursor examines next); `u16` catalog count `c`; 6 zero bytes; then `c` × {`u16` scope, 2 zero bytes, `u32` entry count, 32 bytes chain head} |
| after the systems | `r` × 16 | `u16` from system number, `u16` from kind, `u16` to system number, `u16` to kind, `u64` since |

The catalogs of a system are listed in scope order: 0 (`rt`), its subsystems, 15 (foreign) when it has one. The
largest body is `16 + 16 × (64 + 7 × 40) + 256 × 16 = 9,616` bytes, under the 16,384 cap.

The IMPORT body, written once by a converter (section 10.3):

| Offset | Bytes | Field |
|---|---|---|
| 0 | 2 | system count `n` |
| 2 | 6 | zero |
| 8 | `n` × 8 | the last imported `seq` of each system, 0 for none |

### 8.4 Reading, torn tails and corruption

The reader walks records from byte 64, keeping `C`, the end of the last committed group (64 at first), `N`, the
number of that group (0 at first), and the records since `C` in its buffer. A valid COMMIT at `p` whose
`group_bytes` equals `p - C`, whose `records` equals their count and whose `group_number` is `N + 1` closes a
group: its records are visited in order, `C` moves past the COMMIT and `N` grows by 1. A COMMIT that does not
match in any of the three is an invalid record at `p` (ruling C2).

When the walk meets the end of the file, or an invalid record at offset `p`:

| Situation | Verdict |
|---|---|
| `p` equals the file size and equals `C` | clean end |
| the bytes after `C` are more than `group_max + 32` | `RAWFILE_CORRUPT`, nothing changed |
| some 8-aligned offset in `[C, end)` holds a COMMIT frame whose CRC is valid (whether or not it matches) | `RAWFILE_CORRUPT`, nothing changed |
| otherwise | torn tail: one `truncate` to `C`, `torn_bytes = end - C` |
| a bad header (size below 64, magic, version, sizes, CRC, `group_max` out of range) | `RAWFILE_CORRUPT` |

The reasoning: a host appends a group's records and syncs them, and only then appends and syncs its COMMIT
(decision 25). So a CRC-valid COMMIT is on disk only after its whole group was durable; any damage before such a
COMMIT is damage to data that was or could have been acknowledged, and is never cut. Bytes after the last
committed group with no COMMIT among them were never acknowledged: whatever the disk kept of them (a prefix, a
subset of pages, zeros where a page was lost), cutting them loses nothing a consumer saw. A host that sees a
failed write stops (decision 28), so at most one unacknowledged group can follow the last COMMIT; a longer tail is
damage. Damage inside an earlier group stops the walk before that group's COMMIT, which the scan then finds, so it
is always `RAWFILE_CORRUPT`, also when a torn group follows it (the two-fault case of R5).

### 8.5 Catalog identity and systems

An OPEN record names, per system, the length and chain head of each catalog. At open, for every OPEN record in the
file, system `i` must be the application's system `i` by name, and the file may not list more systems than the
build has (else `EVHOST_SYSTEMS`); for each listed catalog this build's catalog of that scope must be at least as
long, with `evcat_head(catalog, length)` equal to the stored head (else `EVHOST_CATALOG`). Since catalogs and the
list of systems only grow, a file written by an older build always opens in a newer one, and a forked catalog never
does. Routes and their start offsets are stored too (section 9.2), so a changed route set is visible and handled,
never silent (R9).

### 8.6 The write path of one group, and fail-stop

1. `evhost_run` picks a system and an input; reads the wall clock once for the step.
2. `evstep_run` writes the input record at the end of the group area and processes the step in place; each
   handler call's records are checked and sealed when it returns. On a refusal the step is cut back to the input,
   the rest of its bytes zeroed and the refusal record sealed.
3. More steps follow until the group closes (section 9.1).
4. `rawfile_commit` appends the group's records with one `append_sync`, then appends its COMMIT record with a
   second `append_sync`.
5. On OK: the synced end moves; a refused system is refolded; outlets of the group are delivered in file order;
   link cursors may now read the group; the used part of the area is zeroed and the area reset.
6. On any failure: `rawfile` calls the port's `truncate(synced_end)`, which fsyncs, so nothing of the group stays
   in the page cache as if it were durable (R7). If the truncate fails too, the guard is poisoned and every later
   open with it is refused, in this process; the operator restarts the process. The file closes, the host
   closes and releases its lock, and nothing of the group has been delivered. The states the host built for the
   group are never shown: every state accessor returns NULL once closed.

A whole group past the last OK commit is never trusted within one process: after a failed commit the only way on
is `evhost_open`, which reads the file again and cuts anything not committed.

### 8.7 One writer, free space and the area

| Rule | How |
|---|---|
| one writer (C5, R18) | `evhost_open` calls `lock.acquire(lock_key, EVHOST_LOCK_DEADLINE)` once, without waiting, before it opens the file; anything but OK is `EVHOST_LOCKED`. The lock is held while the host is open and released by `evhost_close` and by every close on failure. The lock key is the caller's, normally the file's path plus `.lock` |
| free-space reserve (C7, R22) | at open and at the start of every `evhost_run` the host calls `free_bytes`; below `reserve_bytes`, `evhost_push` returns `EVHOST_FULL` until a later check finds room. Steps from links and the start group still run. The floor of `reserve_bytes` (section 3.10) is room for an OPEN group and a start group, so a restart after a full disk can always reach its first push |
| zeroed area (C8, R14) | after every commit, and after a cut-back refusal, the used part of the group area is zeroed with `memset`; a read past a record then sees zeros live and in replay. Poisoning the area for ASan is not done: it needs a preprocessor conditional, which the style forbids |
| group limit (C6, R6) | the host fills a group up to `min(group_bytes, file group_max)`; a system whose `step_bytes` is above that is refused at open (`EVHOST_GROUP`) |

### 8.8 Crash points

| Crash during | File after | Next open |
|---|---|---|
| building steps (nothing written) | old content | recovers the old state; the inputs of the group are lost and were never acknowledged |
| the records' `append_sync` | old content, or old plus any part of the records | no COMMIT after the last group: cut |
| between the two syncs, or the COMMIT's append | old plus the whole group, maybe part of the COMMIT | no valid COMMIT: cut |
| the COMMIT's fsync | old plus group plus COMMIT, or less | kept whole, or cut |
| refolding or delivering outlets | the whole group | kept; its outlets are delivered again at open, because it is the last step group |
| the truncate after a failed commit | old content, or old plus the uncommitted group | cut |
| creating the file (`replace`) | absent or the whole header | creates again, or opens an empty file |
| the cut at open (`truncate`) | old length or the cut length | cuts again if needed |
| the OPEN group or the start group | as for any group | as for any group; the OPEN group is never a step group, so redelivery still finds the last step group before it |

### 8.9 Crash-point tests on `lib/sim/simfs`

In `lib/rt/rawfile/tests` (task T513). "Walk" means a reopen and the list of visited records.

| Test | Fault or file | Expected |
|---|---|---|
| `create_crash_at_each_step_leaves_no_partial_header` | `SIMFS_FAULT_CRASH` k = 1..4 during the creating `replace` | reopen creates the file again or opens it empty |
| `crash_at_records_append_keeps_old_groups` | `CRASH` at step 1 of the records' `append_sync` | the old groups, nothing cut |
| `crash_at_records_fsync_cuts_the_group` | `CRASH` at the records' fsync | the group is durable without a COMMIT: cut, `torn_bytes` = its size |
| `crash_at_commit_append_cuts_the_group` | `CRASH` at the COMMIT's append | cut |
| `crash_at_commit_fsync_keeps_the_group` | `CRASH` at the COMMIT's fsync | the group is visited whole |
| `torn_records_at_every_byte_are_cut` | `SIMFS_FAULT_TORN_APPEND` for every `j` from 0 to the size of a three-record group | reopen cuts exactly `j` bytes and visits only the earlier groups |
| `torn_commit_at_every_byte_is_cut` | `TORN_APPEND` on the COMMIT append, `j` from 0 to 31 | reopen cuts the group and the `j` bytes |
| `lost_page_inside_uncommitted_group_is_cut` | a file made with `replace`: committed groups, then a 3-page group with its middle page zeroed and no COMMIT | cut to the last COMMIT (the non-prefix tear of R5) |
| `whole_records_without_commit_are_cut` | committed groups, then whole valid records and no COMMIT | cut (R16) |
| `valid_commit_over_damaged_group_is_corrupt` | a group with one flipped byte and its valid COMMIT | `RAWFILE_CORRUPT`, size unchanged |
| `damaged_group_then_torn_group_is_corrupt` | a damaged committed group followed by a torn group, together under `group_max + 32` | `RAWFILE_CORRUPT` |
| `mismatched_commit_is_corrupt` | a CRC-valid COMMIT with a wrong `records` count | `RAWFILE_CORRUPT` |
| `long_uncommitted_tail_is_corrupt` | a tail longer than `group_max + 32` | `RAWFILE_CORRUPT` |
| `records_fsync_failure_truncates_and_closes` | `SIMFS_FAULT_FSYNC_IO` on the records' fsync | `RAWFILE_IO`, closed, file length back to the synced end, guard clean, reopen visits no trace of the group |
| `commit_fsync_failure_truncates_and_closes` | `FSYNC_IO` on the COMMIT's fsync | the same |
| `failed_truncate_poisons_the_guard` | `TORN_APPEND` on the records and `FSYNC_IO` k = 1, which then hits the truncate's fsync | `RAWFILE_IO`; the guard is poisoned; every open with it is `RAWFILE_POISONED`, read-only included |
| `no_space_closes_file` | `SIMFS_FAULT_NO_SPACE` | `RAWFILE_NO_SPACE`, closed |
| `group_above_group_max_is_refused` | `used = group_max + 8` | `RAWFILE_ARG`, `simfs_steps` unchanged |
| `unaligned_buffer_or_window_is_refused` | buffer or window at an odd address | `RAWFILE_ARG`, false |
| `cut_crash_cuts_again` | `CRASH` at either step of the cutting `truncate` | the next open cuts or finds it cut; same visits |
| `read_only_open_changes_nothing` | a torn tail, `read_only` | torn bytes reported, `simfs_steps` unchanged |
| `commit_writes_two_syncs` | a clean commit | `simfs_fsyncs` grows by 2 |

A fuzz target `rawfile_open_fuzz` writes the fuzzer's bytes as the file with `replace` and opens it twice: no
crash, the result is `RAWFILE_OK` or `RAWFILE_CORRUPT`, and when the first open is OK the second visits the same
records and cuts nothing. A second target `rawfile_parse_fuzz` parses the fuzzer's bytes as one record.

### 8.10 Room left for later phases

| Later need | Room left now |
|---|---|
| links between machines | RECEIVED records carry the origin system and `seq`, so duplicates can be dropped by (stream, seq); OPEN records carry catalog identities for the prefix check of architecture §6.2 |
| splitting the file, archive | `origin_offset`, link positions and route start offsets are byte offsets in this file; a split file will need them relative to its part. Nothing else depends on one file |
| snapshots | each instance's state is one object; a snapshot is a copy of every state object with the `seq` and file offset it reflects. It would bound refolds (decision 39) |
| threads | systems share only the group area and the file; a later design can give each thread its own area and serialise only the commit |
| blobs | `ev_view.blob` is in the frozen header; phase 2 fills it |
| per-person encryption, workers | nothing in the format prevents them; not designed here |

## 9. Running: order, links, outlets, refusals, open

### 9.1 The order in which a host takes inputs

`evhost_run` builds one group:

1. `EVHOST_NOT_OPEN` when closed; `EVHOST_ARG` when called from inside `deliver`.
2. The free-space check of 8.7.
3. Turns go round the systems in index order, starting after the system that took the last step (system 0 after
   open). At its turn a system is **ready** when its link cursor has a readable routed record (`evlink_peek` is
   OK) or its inbox holds an entry. A ready system takes exactly one step when the group still has
   `evplan_step_bytes` free: the link's record if there is one, else the oldest inbox entry. The step's time is
   read from the wall clock once.
4. The group closes when `group_steps` steps ran, a step was refused, a ready system did not fit, or a whole round
   took no step.
5. No step: `EVHOST_IDLE`.
6. `rawfile_commit`; any result but OK closes the host (8.6).
7. A refused system is refolded (9.4); a read failure there closes the host with `EVHOST_IO` or `EVHOST_CORRUPT`.
8. The outlets of the group are delivered in file order (9.3).
9. Refusals are counted; at `refusal_limit` the host closes with `EVHOST_REFUSALS`.
10. The used part of the area is zeroed; `EVHOST_OK`.

What a ported design may rely on, and nothing more (ruling D5):

| Property | Holds |
|---|---|
| one system's driver inputs | in push order |
| routed records into one system | in file order of their origins, across all routes and sources, each exactly once |
| a routed record against driver inputs | every routed record whose group committed before a system's turn is taken before that system's inbox; inbox inputs wait while the link has records |
| a record and its delivery | the delivery is in a later group than the origin |
| a step's records | contiguous in the file, in `seq` order, one group |
| `rt.started` | the first step of each system after every open, before any link or inbox input |
| between systems | only the round-robin above; no promise of how many groups later a routed record arrives |

The order is deterministic: the same file, the same pushes between the same `evhost_run` calls and the same
wall-clock readings give the same bytes. Instance order and selector order within a system are part of the replay
contract too: reordering instances in a system declaration changes the `seq` of emitted events and the meaning of
`rt.step_refused.module`, so a file written before the change replays `DIFFERENT` (R21).

### 9.2 Links

| Aspect | Rule |
|---|---|
| cursor | one per target system, over committed groups only (`rawfile_next` stops at the synced end) |
| what is routed into T | an EVENT record of another system S whose kind is the `from_kind` of a route S → T with `since <= offset`, as that route's `to_kind`; and an EVENT `rt.step_refused` whose payload names T as `origin_system`, as `rt.step_refused` |
| stored as | a RECEIVED record in T: origin system, origin `seq`, origin offset; head `len` and payload copied; `kind` the target kind; `seq` T's next; `cause` 0; `time_us` the step's time |
| check | the routed payload passes `evcat_layout` when read; a failure closes the host with `EVHOST_CORRUPT` |
| position at open | the last OPEN's stored position for T, moved past the origin of every later RECEIVED in T; for a target new to the file, the end of the file (or the smallest `since` of its backfill routes) |
| routes at open | each route keeps the `since` of the last OPEN; a new route gets the end of the file; a backfill route into a new target the first record after the imported range |
| stored at every open | each target's position and each route's (`from`, `from_kind`, `to`, `to_kind`, `since`) in the OPEN record |

Every start therefore scans no history for a new system, and a route added later delivers only what is written
after it, unless it is declared a backfill route into a new system (R9, ruling D2).

### 9.3 Outlets

| Aspect | Rule |
|---|---|
| what | records of a system whose kind is one of its declared outlets, plus every `rt.step_refused` record of the system, EVENT or RECEIVED |
| when | after the group's COMMIT is synced and after any refold, in file order across systems |
| how | `deliver(context, system, &head, payload)` with a local copy of the head and the payload in the group area or a window, valid during the call |
| false | the host closes with `EVHOST_OUTLET`; the group is committed, so its outlets are delivered again at the next open |
| at least once | after every open, once the OPEN group is committed, the host delivers again every outlet of the last committed step group (the last group with any EVENT or RECEIVED record). Fail-stop guarantees that no earlier group can hold undelivered outlets: a group's delivery ends before the next group is built (ruling C3, R3) |
| duplicates | identified by (system, `head->seq`); consumers drop them. host.md says what each driver does with one |
| inside `deliver` | `evhost_push` is allowed; `evhost_run` is `EVHOST_ARG` |

### 9.4 Refusals

A step that breaks a declaration is refused (section 3.8). The record:

| Field | Value |
|---|---|
| head | `seq` = input `seq + 1`, `cause` = input `seq`, `time_us` = the step's time |
| `at_seq` | `seq` of the record being handled when the refusal happened (the input's for a check at return of the input's handler) |
| `origin_seq`, `origin_system` | from the RECEIVED input's origin; 0 for a driver input or `rt.started` |
| `reason` | the `ev_refusal`, 1 to 8 |
| `module` | the system-wide instance number, or `EV_NO_INSTANCE` |
| `kind`, `emit_kind` | the kind being handled; the kind the instance tried to emit, or `EV_NO_KIND` |

| Rule | How |
|---|---|
| never silent (E1, R12) | `rt.step_refused` is an outlet of every system. For a routed input it is also routed back: the origin system's link cursor takes it as a RECEIVED record, which is an outlet there too |
| refold before delivery (E2) | the refused system's states are cleared (initial content or zeroes) and every record of the system from byte 64 to the synced end is folded, with the layout check only, through the spare window; only then are outlets delivered, so `deliver` never sees a half-folded state |
| bounded cost (E3) | a refusal is a defect, not a normal path. The host counts refusals since open and closes itself at `refusal_limit`. One refold costs a pass over the file; it is measured in the exit check and recorded. Snapshots would bound it; they are not in this wave |
| the input counts | the input of a refused step is stored and folded like any input, because recovery folds every stored record. A module that must forget it folds `rt.step_refused` and keys its state by `cause` |

### 9.5 The open sequence

1. Arguments, sizes and alignment (`EVHOST_ARG`, `EVHOST_MEMORY`).
2. The lock, one attempt (`EVHOST_LOCKED`).
3. `evplan_build` and `evbound_check` in strict mode (`EVHOST_WIRING`).
4. `rawfile_open` with the recovery visit of section 10.1, creating the file with `group_max = group_bytes` when
   it is missing. The group area is the walk's buffer; a file whose `group_max` is above `group_bytes` makes
   `rawfile_open` return `RAWFILE_ARG`, which the host reports as `EVHOST_GROUP`.
5. The group limit (`EVHOST_GROUP`).
6. `evlink_begin`: new routes, new targets, backfill (`EVHOST_LINKS`); the start number grows by 1.
7. The OPEN group: one OPEN record with `evlink_body`, committed with two syncs.
8. Redelivery: a cursor over the last step group found by the walk delivers its outlets again, in file order.
9. The start group: one `rt.started` step per system, in index order, payload `{starts}`, time from the wall
   clock; groups close as in 9.1 when the next would not fit; each is committed, a refused system refolded, its
   outlets delivered and its refusals counted.
10. The free-space check; the host is open.

## 10. Replay

### 10.1 Recovery by folding (`evhost_open`)

The visit of step 4 above, per record:

| Record | Action |
|---|---|
| OPEN | `evlink_apply`: systems and catalog identities (8.5), start number, link positions, route start offsets |
| IMPORT | `evlink_apply`: the end of the imported range; refused after an OPEN or a second time |
| EVENT, RECEIVED of system S | S must be a system of the build (`EVHOST_SYSTEMS`); the kind must have an entry in S and pass `evcat_layout` (`EVHOST_SEQUENCE`); `seq` must be S's next number (`EVHOST_SEQUENCE`); fold it with `evstep_fold`; for RECEIVED, `evlink_apply` moves S's link position; the record's group becomes the last step group |

No handler runs, and no value check runs (decision 23): a range tightened since the file was written never stops
a start. A refused step is recovered the same way: its input and its `rt.step_refused` are folded like any other
record, so the state equals that of a host that never ran the refused part. The refold after a refusal in
`evhost_run` is the same fold for one system, after clearing its states.

### 10.2 Verification replay (`evreplay_run`)

`evreplay` opens the file with `read_only`, builds a plan of its own in strict mode, runs `evbound_check`, and
replays inside the visit, with `evlink` in replay mode:

1. A record inside the imported range is checked (layout, `seq`) and folded; nothing is re-run and no link is
   checked. With `fold_only`, every record is treated so.
2. Outside a step, a record must start one: an EVENT with `cause` 0 (a driver input or `rt.started`) or a
   RECEIVED. OPEN records are checked by `evlink_apply` (8.5, and that no stored position skips a routed record)
   and skipped. Anything else is `EVREPLAY_ORPHAN`.
3. A RECEIVED input is first checked against the model cursor of its system (decision 36): it must be the next
   record routed into the system after the cursor, by origin system, `seq` and offset; its kind must be the route's
   target kind; its payload must equal the origin's byte for byte; and the origin must lie in an earlier group
   (`EVREPLAY_LINK`).
4. `evstep_run` runs on replay's own area with the stored input: same system, kind, payload, `seq`, `time_us`
   and origin, `stored` set (no value check on the input), `check_states` set.
5. The produced records must equal the stored ones byte for byte, compared as the visit delivers them: frames,
   origins, heads (`len`, `kind`, `reserved`, `seq`, `cause`, `time_us`), payloads, padding and CRCs. The first
   differing byte ends the replay with `EVREPLAY_DIFFERENT`. A step whose records cross into another group, or
   that is unfinished at the end of the file, is `EVREPLAY_DIFFERENT` too.
6. After a refused step, the system's states are cleared and refolded from byte 64 to the end of the current group,
   as the host does.
7. At the end, `report.pending` counts routed records not yet delivered to their targets.

Because each step's state is the fold of all earlier records, a replay that ends `EVREPLAY_SAME` also proves that
the folded states equal those recovery builds; the exit tests compare them anyway. A torn tail is reported
(`torn_bytes`) and not replayed. A range tightened since a record was sealed makes the re-run refuse where the live
run did not: replay then reports `EVREPLAY_DIFFERENT`, which is right, since the current code would not produce
that file.

### 10.3 The imported range

A converted file (port.md, phase 5) begins with groups the converter writes through `rawfile`, followed by one
group holding only an IMPORT record. Rules:

| Rule | Where checked |
|---|---|
| at most one IMPORT; none after an OPEN | recovery and replay (`EVHOST_LINKS`, `EVREPLAY_SEQUENCE`) |
| `seq` numbers in the range start at 1 per system and are contiguous; the IMPORT body's last `seq` of each system equals the last one stored | recovery (`EVHOST_SEQUENCE`), replay |
| every record passes `evcat_layout` and has an entry in its system | recovery, replay |
| `cause` may be anything, including 0 and the `seq` of an `imported_call` event; `time_us` need not increase | nothing checks them |
| RECEIVED records may appear; the converter writes each in a group after its origin | not checked inside the range |
| links never deliver a record of the range | the first OPEN after it marks every route and target new, so they start at the end; a backfill route starts after the IMPORT record |

Recovery folds the range like any part of the file. Verification replay folds it and re-runs nothing in it
(`report.imported` counts it), then replays everything after it. Without an IMPORT record the whole file is
replayed.

## 11. Phase 1 exit check

All in `apps/demo/exit/` (task T529), on `lib/sim/simfs` with `simclock` as the wall clock, in release and under
the sanitizers, with `check_states` set. Hosts, replays, tables, areas and simfs storage are `static`. The fake
lock is a process-local object in the test source.

The scenario: 64 asks. A fixed prefix of 16 reaches every outcome: requests 0 to 5 add 900 to counter 3 (the
sixth passes 5,000: outcome 2, full); request 6 has counter 0 and request 7 amount 1,500 (outcome 4, rejected);
requests 8 and 9 name counters 66 and 70 (outcome 3, unknown); requests 0, 1 and 2 are asked again (outcome 5,
duplicate); requests 10 to 12 are ordinary. 48 more come from a seeded `simrng` (seed 11): requests 13 to 60,
counters 1 to 70, amounts −900 to 900, labels of 0 to 32 bytes. Group 128 KiB, window 72 KiB, `group_steps` 8,
`refusal_limit` 8, `reserve_bytes` the floor. The harness is the driver: it pushes asks, runs the host until idle,
advances the clock 1 ms per run call, and records every delivered outlet. Each test must finish within the
10-second ctest limit; the scenario size is chosen for that and may be lowered only by the lead.

| Test | What it proves |
|---|---|
| `demo_run_answers_every_ask` | every request has at least one delivered `desk.answer` and exactly one `desk.answer` record in the file; outcomes and totals equal a model computed in the test; every outcome 1 to 5 occurs; `desk.book` and `counts.totals` equal the model |
| `answers_leave_only_after_their_commit_sync` | at each `deliver` call, `simfs_fsyncs` has grown by 2 since the group's commit began, and the answer's record lies below `evhost_synced_end` |
| `cross_system_delivery_is_exactly_once` | walking the file in the test: every RECEIVED names the next routed record of its target by system, `seq` and offset, through the right route, with an equal payload and an origin in an earlier group; no routed record is left undelivered; `evreplay_run` agrees (`EVREPLAY_SAME`, `pending` 0) |
| `recovery_matches_live_state` | after the run the test copies every state, closes the host, opens a new one on the same simfs: byte-equal states and equal next numbers |
| `crash_at_every_write_point_recovers` | let K be `simfs_steps` of a clean run. For k = 1..K: a fresh simfs, `SIMFS_FAULT_CRASH` k, run until the host fails; reopen gives `EVHOST_OK`; `evreplay_run` gives `EVREPLAY_SAME` and states equal to the reopened host's; the harness pushes again every request that has no delivered answer and is not marked seen in `desk.book`, and runs to idle. Then every request has at least one delivered `desk.answer` over both runs, the file has exactly one `desk.answer` record per request, and the final `counts.totals` equals the clean run's |
| `torn_group_at_every_byte_recovers` | for each of the first four step groups of the clean run, every `j` from 0 to the records' size, and every `j` from 0 to 31 on its COMMIT: `SIMFS_FAULT_TORN_APPEND` `j`; reopen cuts the uncommitted group, replay is `EVREPLAY_SAME`, the continuation ends as above |
| `sync_failure_stops_host_and_recovers` | `SIMFS_FAULT_FSYNC_IO` on the records' fsync, then in a second run on the COMMIT's fsync: `evhost_run` returns `EVHOST_IO`, push returns `EVHOST_NOT_OPEN`, `evhost_state` is NULL, no outlet of that group was delivered, the file is back at the synced end, reopen recovers |
| `failed_truncate_refuses_reopen` | `TORN_APPEND` on the records and `FSYNC_IO` on the truncate: `EVHOST_IO`, then `evhost_open` with the same guard is `EVHOST_POISONED`; a fresh guard (a new process) opens and cuts |
| `full_disk_stops_host_and_recovers` | `SIMFS_FAULT_NO_SPACE`: `EVHOST_NO_SPACE`, then as above with a larger limit |
| `free_space_reserve_refuses_pushes` | a space limit that leaves less than `reserve_bytes`: pushes are `EVHOST_FULL` while routed steps still run; raising the limit lets pushes through; a restart at the low limit still opens |
| `second_writer_is_refused` | a second host with the same lock key while the first is open: `EVHOST_LOCKED`, the file unchanged |
| `replay_of_clean_run_is_same` | `EVREPLAY_SAME`, steps equal the number of inputs (asks, routed records, `rt.started`), states equal the host's |
| `replay_finds_changed_handler` | an application variant whose tally uses a test-only counter that adds `amount + 1`: `EVREPLAY_DIFFERENT`, system tally, the offset of the first `counts.added` record whose total differs |
| `refused_step_is_stored_routed_back_and_replayed` | a variant whose test-only counter emits an undeclared kind for counter 7: tally's file part holds the routed input and `rt.step_refused` (reason 1, `cause` the input's `seq`, origin kiosk); kiosk receives it as a RECEIVED record; both are delivered as outlets; inside `deliver` tally's states already equal a fresh refold; replay is `EVREPLAY_SAME` |
| `refusal_limit_stops_host` | the same variant with `refusal_limit` 2 and three asks on counter 7: `EVHOST_REFUSALS` after the group holding the second refusal is delivered |
| `every_start_is_announced_by_both_instances` | after the clean run `desk.roster` counts one `roll.present` from each system; after two more opens, each run to idle, three from each; the two instances' payloads differ only in `system` and the label |
| `outlets_of_last_group_are_delivered_again` | close after a run; reopen: `report.redelivered` equals the outlets of the last step group, each with the same (system, `seq`) as before |
| `converted_prefix_replays` | a file written by the test through `rawfile`: an imported range of asks, routed records and answers with arbitrary causes, then IMPORT; a host opens it, runs the scenario's last 16 asks; replay is `EVREPLAY_SAME` with `imported` equal to the range's records, and no imported record was delivered by a link |

Measurements, written down by the lead in `plan/wave5/decisions.md` with the machine and the date:

| Target | How | Reported |
|---|---|---|
| `demo_perf` (`c_perf`, sizes 1,000 and 4,000 asks, seed 1) | `perf_run` opens a fresh host on a fresh simfs in static storage, pushes `n` asks, runs to idle and returns a digest of the states | instructions per stored record at both sizes (the ratio shows linearity); `wall_ns_median` as a cross-check only |
| `demo_bench <directory> <asks> <group_steps>` (`c_binary`) | on `lib/io/posix_fs` and `lib/io/posix_clock`; 100,000 asks; `group_steps` 1 and 64; three runs each, median | one JSON line: asks, records, bytes, groups, fsyncs, seconds, nanoseconds per record, records per second |
| `demo_bench --sync-probe <directory>` | 1,000 `append_sync` calls of 4 KiB and 1,000 of 32 bytes, alternating | median microseconds of each: the second size is the cost of the COMMIT's own sync (ruling C1) |
| `demo_bench --refold <directory> <asks>` | `asks` asks, then one refusing ask through the test-only variant | nanoseconds of the refold, bytes refolded, nanoseconds per MiB (ruling E3) |

Nanoseconds per event is the run's monotonic time divided by the records stored (inputs, cascade, RECEIVED and
runtime records alike); events per second is its inverse. The bench writes under a directory the lead gives, on
`/data`, and uses the fake lock until a `ports_lock_t` adapter exists.

The phase is done when every test above passes in both modes on the `wave5` branch, `tools/wave5-check.sh` is
clean, and the measurements are written down.

## 12. What other designs can rely on

This section is complete on its own: `host.md` and `port.md` can be revised against it without reading the rest.
Names are exact; "§" points into this file only for detail.

### 12.1 For `host.md`

| Item | Exact form | Limits and rules |
|---|---|---|
| contract header | `lib/rt/evcontract/evcontract.h`, frozen when T510 merges | nothing else may change it |
| event head | `ev_head {uint32_t len; uint16_t kind; uint16_t reserved; uint64_t seq; uint64_t cause; int64_t time_us;}`, 32 bytes | `time_us` is `INT64_MIN` when unknown (`ev_time_known`), not necessarily increasing |
| handler | `void <module>_on_<event>(const ev_view *view, const ev_head *head, const <entry> *event, ev_out *out)`; `event` is a local copy | four parameters; nothing kept after return |
| typed fold | `void <module>_<selector>_on_<event>(<state type> *state, const ev_head *head, const <entry> *event)`, plus `ev_bytes tail` for a tail entry | |
| reading | `ev_view_state(view, index, bytes)` (through glue accessors), `ev_view_tail(view, &bytes)` | tails are bytes; tail records are copied out with `memcpy` |
| emitting | glue emit functions: `bool <module>_emit_<entry>(ev_out *, const <entry> *)`; with a tail `unsigned char *<module>_emit_<entry>(ev_out *, const <entry> *, uint32_t tail_bytes)` then `ev_commit(out)` | fixed part at most 256 bytes; event at most 65,536 bytes; at most `most` (≤ 64) records of a kind per call, as declared |
| scratch | `void *ev_scratch(ev_out *out, uint32_t *bytes)`; module field `scratch_bytes` | zeroed before each call of that module; at most 16 MiB; the application declares the scratch object as a union of every module's scratch type and passes it in `evhost_config.scratch` |
| blobs | `const unsigned char *ev_view_blob(const ev_view *view, const unsigned char *hash, uint32_t *bytes)` | always NULL in phase 1; phase 2 installs the blob function through one new `evhost` call; the header does not change; only blobs named in a handled event |
| instance identity | `ev_view_system(view)` (index + 1), `ev_view_base(view)` (`scope × 4096`, 0 at system scope), `ev_view_kind(view, slot)` | for payload fields such as host.md's `scope`; never compute a kind to emit, use a slot |
| kinds | `scope × 4096 + index`; subsystems 1 to 5, foreign 15, slots `EV_SCOPE_SLOT` 14, runtime 0 | at most 4,095 entries per catalog; `EV_NO_KIND` 0xFFFF |
| runtime kinds | 0 `rt.step_refused` (`ev_step_refused`, 32 bytes, §9.4), 1 `rt.started` (`ev_started {uint64_t starts;}`) | modules may handle only `rt.started`, may fold both, may emit neither |
| start event | one `rt.started` step per system after every open, before any link or pushed input | replaces host.md's `host.started` |
| generic modules | `lib/mod/<library>/`, module name `<library>.<word>`, kinds by slot (`ev_module.slots`), one instance per subsystem that lists the module (`ev_instance`) | an event of a subsystem reaches only its instance |
| open slots | `slots[i] = NULL`, emit rows only, `.entry = NULL`; the system declaration binds the kind (`ev_bind {slot, kind}`) | how `unwrap` emits each subsystem's typed requests |
| fan-in | extra binds on a handled or folded slot | one instance takes the same entry as several kinds of its system |
| library catalogs | `ev_catalog` with `scope = EV_SCOPE_LIBRARY`, name `<library>`, entries `<library>.<word>`, own lock `lock 1 <library> library`; subsystem catalogs list the entries by pointer and name the library in `libraries` | same name and hash in every catalog; a library name may not equal a subsystem name of a system that lists it |
| constant selectors | a selector with no fold rows; the content comes from the instance's `initial` object | copied at build and every refold |
| system-scope selectors | `ev_system.shared`, modules at `systems/<S>/shared/<module>`, names `<system>.<word>` | fold-only, external kinds only, readable by every subsystem of S; at most 8 per system |
| states | one object per instance of the module's state struct, declared in the system declaration | at most 64 MiB per instance; the runtime uses `memcpy`/`memset` only |
| routes | `ev_route {from, from_kind, to, to_kind, entry, backfill}` | one-to-one, one-to-many, many-to-one; at most 256; §6.4 |
| driver input | `evhost_push(evhost *, const evhost_input *)` with `evhost_input {uint16_t system; uint16_t kind; uint32_t len; const void *payload;}` | results `OK`, `NOT_OPEN`, `ARG`, `NOT_INPUT`, `INVALID`, `FULL` (inbox full or free space below the reserve); no sequence number; allowed inside `deliver` |
| count of starts | `uint64_t evhost_starts(const evhost *)` | 1 on a new file's first open; a connection id can be (starts, counter) |
| outlets | `bool deliver(void *context, uint16_t system, const ev_head *head, const unsigned char *payload)` in `evhost_outlet` | declared outlets (`ev_system.outlets`) and `rt.step_refused`; after the COMMIT sync; file order; at least once (the last step group again after every open); duplicates by (system, `head->seq`); false closes the host |
| host calls | `evhost_memory_bytes`, `evhost_open`, `evhost_push`, `evhost_run`, `evhost_close`, `evhost_is_open`, `evhost_starts`, `evhost_next_seq`, `evhost_synced_end`, `evhost_selector`, `evhost_state` | `evhost_run` builds one group; `EVHOST_IDLE` when nothing ran |
| configuration | `evhost_config` (§3.10): files, file name, `ports_lock_t` lock and key, wall clock, outlet, guard, plan tables, memory, scratch, group bytes, window bytes, group steps, refusal limit, free-space reserve, `check_states` | a `ports_lock_t` adapter for `lib/io` is host.md's to write |
| input order | §9.1 table | nothing more may be assumed |
| ticks | a clock tick is an ordinary driver input of the systems that declare it (ruling G10) | stored like every input |
| limits | 16 systems; 5 subsystems; 20 instances per subsystem, generic ones included; 64 handler rows, 8 selectors, 16 reads, 64 slots per module; 16 emits per row; 64 folds per selector; step ≤ 16 MiB; inbox ≤ 64 MiB | |
| paths | `systems/<system>/<subsystem>/<module>`, `apps/<application>/`, `lib/mod/`, `lib/drv/`, `lib/edge/`, `lib/view/`; modules may use `lib/view` and library catalogs | §7.4 |
| module tests | `evtest` bench (§3.12); a test may depend on modules of its own subsystem | no recording `ev_out`: deliver one event and read the outputs |

### 12.2 For `port.md`

| Need | What the runtime gives |
|---|---|
| R1 catalog pieces | the catalog form of §4.1, the lock (§3.3), the layout and value checks, table dispatch and glue (§5); nested structs with dotted names and `char` text fields |
| R2 system-scope selectors | §6.5; copies of another system's state are such selectors over its external events arriving on a link |
| R3 delivery | a RECEIVED record in the target stream (§8.2) holding the origin system, `seq` and offset; order as in §9.1; a delivery is always in a later group than its origin, so the converter writes deliveries in a following group |
| R4 read rule | a handler sees state before its event; the cascade is breadth first |
| R5 start event | `rt.started`, payload `starts`; a sync state that "folds only events since the last start" folds `rt.started` and resets |
| R6 offline file access | `rawfile_open` with `read_only` and a visit reads committed groups only (the lake writer, dumps); `rawfile_open`, `rawfile_put_event`, `rawfile_seal`, `rawfile_put_body` and `rawfile_commit` write a new file (the converter) |
| R7 projections | `evreplay_run` with `fold_only`, then `evreplay_selector` and `evreplay_state` |
| R8 numbers and time | `seq` from 1 per system, contiguous; `time_us` need not increase; inside the imported range `cause` may be anything, 0 included; after it, `cause` 0 means an input |
| converted files | the imported range of §10.3: groups written by the converter, then one IMPORT group; replay folds the range and re-runs nothing in it; links never deliver it |
| `imported_call` | must be an entry of a subsystem catalog, named `<subsystem>.imported_call` |
| R9 parse budget | no larger budget: a step is at most 16 MiB and a call emits at most 64 of a kind; a large answer is parsed as a walk of bounded steps (ruling G11) |
| R10 clock | ticks are ordinary inputs pushed by the clock driver (ruling G10) |
| subsystem counts | at most 5 subsystems per system and 20 instances per subsystem, generic instances counted (ruling F4); system-scope instances are not subsystems |
| module tests | may depend on modules of the same subsystem (ruling G7) |
| not given | a read by `cause`; any cross-system order beyond §9.1; snapshots |

## 13. Tasks

Every task: one worktree `/data/simple-wt/<T>`, branch `task/<T>`, the rules of `plan/wave5.md` section 2, the
style rules (`tasks/STYLE.md` in the private repository), a `README.md` per module with the contract tables of
this file, every public behaviour tested by a test named after it, both modes, `tools/wave5-check.sh` clean once
T522 is merged. Headers of section 3 are copied exactly; a task that finds one wrong stops and reports. One task
holds one module; a task may also hold the one catalog directory that module needs (ruling H4, as read in open
question 2). "Opus" marks the stronger model; the reason is given where ruling H5 applies.

| Task | Paths | Depends on | Tests the implementer writes (by behaviour) | Done when | Model |
|---|---|---|---|---|---|
| T510 | `lib/rt/evcontract/` | — | head layout and offsets; each inline call reaches its function pointer; `ev_view_state` refuses an index past `read_count` and a wrong size; `ev_view_tail`; `ev_view_blob` NULL without a blob function; `ev_view_kind` past the slots; `ev_time_known` | header byte-identical to 3.1 | Sonnet |
| T511 | `lib/rt/evdecl/` with `runtime.lock` | T510 | `rt.step_refused` and `rt.started` layouts; the runtime rows; every kind below `EV_NO_KIND`; overheads match 8.2 | header identical to 3.2; rows as 3.2 | Sonnet |
| T512 | `lib/rt/evcat/` | T511 | one test per `evcat_rc`; both canonical vectors of 3.3; every lock of this file as a fixture (layouts copied into `tests/`); the runtime lock test; one test per `evcat_lock_rc` with its `expected`; each `evcat_validity`, both tail forms; wrap seeds (parts summing past 2^32, count × size past 2^32); unsigned bounds compared as unsigned; fuzz `evcat_lock_fuzz`, `evcat_layout_fuzz` | all vectors match; fuzzers clean | Opus: parsers (lock files, payload layouts) |
| T513 | `lib/rt/rawfile/` | T510 | CRC vector; header and every record layout byte by byte; put, body, seal and parse with their caps; create, open, commit, cursor; the table of 8.9; fuzz `rawfile_open_fuzz`, `rawfile_parse_fuzz` | 8.9 complete | Opus: file format and parser |
| T514 | `lib/rt/evwire/` | T512 | one fixture application per finding 1 to 21 that fails with exactly that finding, and a passing twin; the order (two faults, the first reported); bench mode skips strict-only findings; slot resolution order (bind, own, foreign); open slots; fan-in binds; library and generic names; finding names | every finding has a failing fixture and a passing twin | Opus: decides what wiring is allowed, the gate's judge in waiting |
| T515 | `lib/rt/evplan/` | T514 | `evplan_need` exact for fixtures; build results; kind rows (order, flags, targets); relocation per instance and fan-in references; views (reads, slots, system, base); initial content copied, zero without; `clear_states` touches one system; `selector_named` with ambiguity; a failed build leaves accessors empty | all accessors tested | Sonnet |
| T516 | `lib/rt/evbound/` | T515 | a three-kind cycle; the bound of a fan-out fixture exactly; routed +16; `rt.started`; routed refusal 96; budget finding with bytes and limit; inbox finding; bench mode checks cycles only; `evbound_step` | 7.2 complete | Sonnet |
| T517 | `lib/rt/evstep/` | T513, T515 | input record bytes; FIFO of a fan-out cascade; a handler sees state before its event; folds after handlers; `seq` at return in commit order; `cause` and time; slot relocation at reserve; one test per `ev_refusal` with fixture modules, including a write after `ev_commit` and a state change; refusal record bytes; cut-back zeroes; scratch zeroed and sized; the tail set only during the call; `evstep_call`; `evstep_fold`; same input, same bytes; fuzz `evstep_input_fuzz` | 3.8 complete | Opus: the engine every module trusts to seal records |
| T518 | `lib/rt/evlink/` | T513, T515 | OPEN body bytes; identity checks; route start offsets; new targets; backfill rules; position after RECEIVED; peek and take order across routes; many-to-one; routed refusal; replay mode: skipped, mismatch of origin, kind, payload, group; pending; fuzz on OPEN body decoding | 3.9 complete | Opus: file format |
| T519 | `lib/rt/evhost/` | T516, T517, T518 | each `evhost_open` result; the open sequence of 9.5 step by step; lock; poison; group limit; push results; inbox wrap; the order of 9.1 (link before inbox, round robin, every close rule); outlets after the second sync; redelivery; `deliver` false; push inside `deliver`; run inside `deliver`; refold before delivery; refusal limit; free-space reserve; accessors after close; start group; time unknown when unsynced and on overflow; a route added later starts at the end; backfill into a new system; fixture systems live in `tests/` | 3.10 tested clause by clause | Opus |
| T520 | `lib/rt/evreplay/` | T516, T517, T518 | same on a clean file; different (offset and byte); orphan; each link mismatch; refused steps replay the same; torn tail reported; the file is never written (`simfs_steps`); imported range folded and not re-run; IMPORT order; `fold_only` states; pending | 10.2, 10.3 complete | Opus |
| T521 | `lib/rt/evtest/` | T516, T517 | open, fold, deliver, not handled, unknown kind, invalid, refusal, outputs replaced per deliver, re-parse of outputs, numbering, state by name, a subsystem too large for the bench | 3.12 complete | Sonnet |
| T522 | `tools/evlock.py`, `tools/evborders.py`, `tools/evscopes.toml`, `tools/wave5-check.sh`, `tools/tests/` | — | Python `unittest` per finding of 7.3 and 7.4 on fixture trees under `tools/tests/fixtures/`; every hash vector and lock of this file computed from fixture struct text, the nested probe included | every finding has a fixture; the vectors match | Opus: parses C struct text and BUCK files |
| T523 | `lib/mod/roll/catalog/`, `lib/mod/roll/` | T512, T521 | the library lock test; on `rt.started` one `roll.present` with starts, system, base and label; a label above 32 emits nothing; the constant selector holds the initial label; two benches in two subsystems relocate the slot differently | 4.7 | Sonnet |
| T524 | `systems/demo_tally/counts/catalog/`, `systems/demo_tally/counts/counter/` | T523 | the lock tests; section 4.3; the fuzz target | 4.1 to 4.3 | Sonnet |
| T525 | `systems/demo_kiosk/desk/catalog/`, `systems/demo_kiosk/desk/desk/` | T524 | the lock test; each outcome 1 to 5; the label copied; `desk.book` folds; `desk.roster` counts announcements of both kinds; fuzz on `desk.ask` | 4.6 | Sonnet |
| T526 | `systems/demo_tally/system/` | T524 | each instance's `state_bytes` matches its module; a one-system application of tally passes the wiring check in bench mode | 4.4 | Sonnet |
| T527 | `systems/demo_kiosk/foreign/`, `systems/demo_kiosk/system/` | T525 | the foreign lock test; the kiosk declaration as for T526 | 4.4, 4.6 | Sonnet |
| T528 | `apps/demo/app/` | T526, T527 | `demo_wiring_test` as 4.5 says | 4.5 | Sonnet |
| T529 | `apps/demo/exit/` | T519, T520, T528 | section 11, every test; `demo_perf`; `demo_bench` | section 11 passes; the bench runs on a scratch directory | Opus |

Order, never more than four at once, and no two running tasks share a path:

| Round | Tasks |
|---|---|
| 1 | T510, T522 |
| 2 | T511, T513 |
| 3 | T512 (T513 may still run) |
| 4 | T514 |
| 5 | T515 |
| 6 | T516, T517 |
| 7 | T518, T521 |
| 8 | T519, T520, T523 |
| 9 | T524 |
| 10 | T525, T526 |
| 11 | T527 |
| 12 | T528 |
| 13 | T529 |

T522 can run from round 1 because it reads only formats fixed in this file. T510 freezes the contract header when
it merges; T511 is small and the lead can merge it within its round so the chain moves on.

## 14. Open questions for the lead

1. **Ruling H2 cannot be applied as written.** "In the sanitizer build" needs the code to know its build mode,
   and the only way inside C is a preprocessor conditional, which the style forbids. Implemented instead: a
   `check_states` flag (decision 45, section 7.5) that every test, the bench and the exit check set; since every
   test runs in both modes, the check runs in the sanitizer build and in release. *Recommendation:* accept; if the
   gate ever exposes the mode as a constant, switch to it.
2. **Ruling H4 is read as "a module task may also hold one catalog directory".** Twenty task numbers (H3) cannot
   hold twelve runtime modules, the tools and the sample with every catalog directory as a task of its own (24
   would be needed). Three tasks pair a module with the catalog it needs (T523, T524, T525) and one pairs the
   kiosk system declaration with its foreign catalog (T527). *Recommendation:* accept this reading; otherwise
   grant T690-range numbers or three more runtime numbers.
3. **Backfill only into a new system.** Ruling D2 allows a backfill route; a backfill into a system that the file
   already knows would have to move its one cursor back over records other routes already delivered, so it is
   refused at open (section 6.4). *Recommendation:* accept; a later need is met with a per-route cursor, which
   the OPEN body already has room for.
4. **Typed scratch needs a union object.** `ev_scratch` returns host memory; typed use of byte storage is what
   ruling A1 forbids for events. The application therefore declares the scratch object as a union of every
   module's scratch type (decision 15). *Recommendation:* accept; host.md lists the scratch type of each of its
   modules.
5. **No request for `-fno-strict-aliasing`.** Review finding 13 asked to request it. After rulings A1 to A4 no
   runtime or module code reads byte storage through a typed pointer, so nothing needs it. *Recommendation:* record
   in `decisions.md` that LTO stays off for `lib/rt` and for modules, and do not ask for the flag.
6. **Refold cost.** A refold reads the whole file (ruling E3). With the refusal limit it is bounded per run, not
   per file. *Recommendation:* keep, and decide on snapshots from the `--refold` measurement.

## 15. Changes in this revision

One line per ruling and per finding: where it is handled now. "Declined" says why in the same line.

| Item | Where |
|---|---|
| Ruling A1 (strict C, fixed part copied, tails as bytes, heads copied) | decision 11; 3.1; 3.4 (`rawfile_record` holds a copied head); 3.8 step 1; 4.2; 5.2 |
| Ruling A2 (typed state objects) | decision 12; 3.2 `ev_instance`; 4.4; 6.6 |
| Ruling A3 (real handle types, static in tests) | decision 13; 3.7, 3.10, 3.11, 3.12; 4.3 |
| Ruling A4 (8-alignment) | decision 14; 3.4, 3.8, 3.9, 3.10 |
| Ruling A5 (scratch) | decision 15; 3.1 `ev_scratch`; 3.2 `scratch_bytes`; 3.8 step 2; open question 4 |
| Ruling A6 (blob window) | decision 16; 3.1 `ev_view_blob` |
| Ruling A7 (table dispatch, typed thunks) | decision 17; 3.2 rows; 5.1, 5.2 |
| Ruling A8 (rows name entries) | decision 18; 3.2; 7.1 finding 12 |
| Ruling A9 (instancing) | decision 7; 6.1, 6.2; 4.7 |
| Ruling A10 (library catalogs, many-to-one routes) | decisions 6, 35; 6.3, 6.4; 4.5, 4.7 |
| Ruling A11 (`rt.started`) | decision 42; 3.2 runtime catalog; 9.5 step 9; 7.1 finding 13 |
| Ruling A12 (constant selectors) | decision 41; 6.6; 4.7 |
| Ruling A13 (descriptor export) | decision 19 |
| Ruling A14 (nested structs, `char`) | decision 20; 3.2 `EV_CHAR`; 3.3 second vector; 7.3 |
| Ruling A15 (sealing at handler return) | decision 21; 3.8 return table; 3.12 re-parse |
| Ruling B1 (roles in the hash) | decision 22; 3.3 canonical text; every hash and lock recomputed (3.2, 3.3, 4.1, 4.6, 4.7) |
| Ruling B2 (layout and value checks) | decision 23; 3.3 table; 10.1 |
| Ruling B3 (32-bit tail fields, 64-bit arithmetic) | decision 24; 3.3 `EVCAT_ROLE`, `evcat_layout`; T512 wrap seeds |
| Ruling C1 (COMMIT with its own sync) | decisions 25, 26; 3.4 `rawfile_commit`; 8.4, 8.6, 8.9; 11 `--sync-probe` |
| Ruling C2 (clean end, mismatched COMMIT) | 8.4 |
| Ruling C3 (outlets at least once, `deliver` returns bool) | decision 27; 9.3; 9.5 step 8; 11 |
| Ruling C4 (fail-stop, truncate back, poisoned guard) | decision 28; 3.4 `rawfile_guard`; 8.6 |
| Ruling C5 (one writer) | decision 29; 3.10 lock; 8.7 |
| Ruling C6 (group limit, any failure closes) | decision 30; 3.10 `EVHOST_GROUP`; 8.7 |
| Ruling C7 (free-space reserve) | decision 31; 3.10 floor; 8.7 |
| Ruling C8 (zeroing the area) | decision 32; 8.7; 3.8 cut-back |
| Ruling C9 (committed groups only) | decision 33; 3.4 last paragraph; 12.2 R6 |
| Ruling C10 (minor points; unknown time `INT64_MIN`) | decision 10; findings R19, R20, R22 below |
| Ruling D1 (model cursor) | decision 36; 3.9 replay mode; 10.2 step 3; 11 `cross_system_delivery_is_exactly_once` |
| Ruling D2 (link positions in OPEN, backfill) | decision 34; 8.3; 9.2; 6.4; open question 3 |
| Ruling D3 (bound covers routed kinds) | decision 37; 7.2 |
| Ruling D4 (input order stated) | decision 38; 9.1 |
| Ruling D5 (nothing beyond the stated order) | 9.1 second table; 12.2 |
| Ruling E1 (refusal is an outlet, routed back) | decision 39; 9.4; 9.2; 3.9 `evlink_peek` |
| Ruling E2 (refold before delivery) | 9.1 step 7; 9.4 |
| Ruling E3 (refusal limit, cost measured) | 3.10 `refusal_limit`; 9.4; 11 `--refold`; open question 6 |
| Ruling F1 (system-scope selectors) | decision 40; 6.5; 3.2 `shared` |
| Ruling F2 (no reads of other subsystems) | decision 2; 7.1 finding 17 |
| Ruling F3 (copies as system-scope selectors) | 6.5; 12.2 R2 |
| Ruling F4 (port.md counts generic instances) | port.md's to apply; limits stated in 12.2 |
| Ruling G1 (driver interface stays; count of starts) | 3.10 `evhost_push`, `evhost_starts`; 12.1 |
| Ruling G7 (tests may use own subsystem's modules) | 4.3 last paragraph; 7.4 `test-reaches-component` |
| Ruling G8 (paths) | 2.2; 4.4, 4.5; 7.4 path kinds |
| Ruling G10 (ticks) | 12.1, 12.2: ordinary inputs |
| Ruling G11 (bounded parse walks) | 12.2 R9 |
| Ruling H1 (Python checks, run by the lead) | decision 44; section 7 introduction; 7.3 |
| Ruling H2 (handlers do not change state) | decision 45; 7.5; open question 1 (not applicable as written) |
| Ruling H3 (T510–T529) | section 13 |
| Ruling H4 (one module per task) | section 13; open question 2 |
| Ruling H5 (stronger model) | section 13, model column with reasons |
| Ruling I (runtime questions 1 to 3) | decisions 19, 44; 2.2 (sample kept at the G8 paths) |
| R1 sealing after commit | ruling A15 |
| R2 roles and ranges not in the hash | rulings B1, B2; hashes recomputed |
| R3 outlets of a durable group lost; exit test | ruling C3; 11 `crash_at_every_write_point_recovers` rewritten, `outlets_of_last_group_are_delivered_again` |
| R4 header against host.md | rulings A5, A6, A10, A11, A12; push without `seq` kept (ruling G1); path stays `lib/rt/evcontract`, host.md adopts it |
| R5 non-prefix tears | ruling C1 (second sync) instead of the group-number verdict; 8.9 `lost_page_inside_uncommitted_group_is_cut`, `damaged_group_then_torn_group_is_corrupt` |
| R6 group larger than the file's | ruling C6 |
| R7 reopen after failed sync | ruling C4 |
| R8 exactly-once proof | ruling D1 |
| R9 route set changes | ruling D2 |
| R10 wrap in validate | ruling B3 |
| R11 kind confusion | ruling A8; slots for other systems' entries (4.6) |
| R12 refusal silent and costly | rulings E1 to E3; 9.4 "the input counts" |
| R13 aliasing and alignment | rulings A1 to A4; its third point declined: nothing needs the flag now (open question 5) |
| R14 stale area bytes | ruling C8; ASan poisoning declined: it needs a preprocessor conditional |
| R15 tests' locals exceed the frame | 4.3, 11: static benches, hosts and replays |
| R16 clean-end ambiguity | ruling C2; 8.9 `whole_records_without_commit_are_cut` |
| R17 budget for routed kinds | ruling D3 |
| R18 single writer | ruling C5 |
| R19 refusal `seq`; OPEN in replay; decision 7 wording | 3.8, 9.4 (`seq` = input + 1); 10.2 step 2; decision 9 |
| R20 time overflow; `used > cap`; unsigned compare; `NONE` collision; capacities | decision 10; 3.8; 3.2 `ev_field`; decision 4 (4,095 entries); 3.4 `rawfile_put_event`, `rawfile_seal` |
| R21 raw-call bypass; state hashing; `grows` by the lead; order in the replay contract | 7.4 `raw-contract-call`; 7.5; 7.3; 9.1 |
| R22 breadth first for authors; free-space reserve; accessors after close; outcomes 2, 4, 5; cursor read failure | 5.4; 8.7; 3.10 `evhost_close`; 11 scenario; 3.10 `evhost_run` |
| R23 (the review's "not checked" list) | ext4 tears made safe by ruling C1; the 10-second limit kept with the lead able to lower the scenario; handle sizes now real structs; module sizes re-estimated in 2.1 |
| C1 header lacks scratch, blob, base | rulings A5, A6; `ev_view.base`, `ev_view.system`, `ev_view_kind` (3.1) |
| C2 instancing, library entries, many-to-one | rulings A9, A10; section 6 |
| C3 no start event | ruling A11 |
| C4 driver interface | ruling G1; outlet signature 9.3; FULL behaviour per driver is host.md's |
| C5 reads across subsystems | ruling F; 6.5 |
| C10 switch glue breaks complexity | ruling A7 |
| C11 module tests reach state | ruling G7; 4.3 |
| C12 nested structs and `char` | ruling A14 |
| C13 border paths and allowlists | 7.4: `lib/view` and library catalogs in `module_may_use`; kinds for `lib/mod`, `lib/drv`, `lib/edge`, `lib/view`, `apps/` |
| C15 ticks and delivery order | 9.1; ruling G10 |
| C16 parse bound | ruling G11; 12.2 R9 |
| C17 converted files and replay | decision 43; 10.3; 3.4 `RAWFILE_IMPORT`; 11 `converted_prefix_replays` |
| C19 constant selectors | ruling A12 |
| C21 sample paths | ruling G8; 2.2 |
| C23 one task per module | ruling H4; section 13 |

Hashes recomputed in this revision, all with roles in the canonical text: the entries `rt.step_refused` (its
fixed part also grew to 32 bytes), `rt.started` (new), `roll.present` (new), `counts.add`, `counts.added`,
`counts.refused`, `desk.ask`, `desk.waiting`, `desk.answer`, `probe.nested` (new); the chain heads of `rt`,
`roll`, `tally.counts`, `kiosk.desk` and `kiosk.foreign`. `h(0)` of `tally.counts` is unchanged, since it hashes
the name only.
