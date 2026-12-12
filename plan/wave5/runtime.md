# Wave 5, phase 1: the event runtime

*2026-12-03 · revision 5 · status: design for review · binds: [plan/wave5.md](../wave5.md) sections 2, 3, 4 and 6,
[docs/architecture.md](../../docs/architecture.md), [plan/gate-events.md](../gate-events.md),
[plan/wave5/rulings.md](rulings.md) (sections A to I and K to AN)*

This file designs the runtime of phase 1: the contract header, the declaration types, the catalog form and its
lock, instancing of generic modules, the sequencer with scopes and systems, the raw event file, recovery,
verification replay and the interim checks. It ends with what other designs can rely on, the split into tasks,
the open questions and the list of changes made in this revision. Nothing here is implemented.

The new runtime lives next to the old one. No existing module changes in phase 1; `systems/club` keeps running
on `lib/rt/rx` and `lib/rt/dlog` until phase 6.

Revision 2 applied every ruling of `rulings.md` sections A to I that concerns the runtime and answered every
finding of `review-runtime.md` and of `review-consistency.md` that concerns it. Revision 3 applied sections L, M
and N and answered the 13 findings of `review-runtime-2.md`. Revision 4 applies sections O, P and Q, answers the
10 findings and six leftovers of `review-runtime-3.md`, and adds what `host.md` section 12 asks of this file.
Section 3.1 and the lock-file format are unchanged since revision 3; the border check's scope file gains three
include lists (section 7.4). Section 15 lists where each item is handled. Nothing here
assumes a generic argument table: arguments are checked by each subsystem's own modules (ruling K), and the
runtime only carries the envelope and its tail as bytes.

## 0. The shape in one page

```
host (one thread, phase 1)
├── lock file       taken before the raw file is opened, held while the host is open (one writer)
├── plan            built once at open: kind -> handler rows, fold rows, routes; instances with relocated slots;
│                   views; pointers to the typed state objects the system declarations own
├── per system      inbox (driver inputs, bytes)  ·  link cursor (reads routed records from committed groups)
├── group area      steps of any system are built here in place, as file records, one after another
└── raw event file  header with a random file value · groups; each group = its records (append + sync), then a
                    COMMIT record carrying the file value (append + sync)

one step of system S, input I
  write I as a record at the end of the group area          seq = next, cause = 0, time = the step's stamp:
                                                            wall clock now for a driver input or rt.started,
                                                            the origin record's time for a routed input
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
at open:         recover by folding -> OPEN group (the host is open: pushes accepted) -> deliver again,
                 marked "again", the outlets of the last step group -> one rt.started step per system
                 -> deliver its outlets -> inputs pushed meanwhile run at the first evhost_run
each turn:       a system alternates between its link cursor and its inbox; no step starts below the step mark
                 of free space
```

## 1. Decisions

"Settles" names the rule of the design, the ruling or the review finding that the decision answers; "new" is a
point no earlier text raised. `R n` is finding n of `review-runtime.md`, `C n` of `review-consistency.md`, `R2-n`
of `review-runtime-2.md`.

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
| 10 | Every record of a step carries the step's one stamp `time_us`. Only a step started by a driver input, and the `rt.started` step, read the wall clock, once when the step starts: `sec × 1,000,000 + ms × 1,000`; when the port reports `PORTS_WALL_E_UNSYNCED`, or the absolute value of `sec` is above 9,223,372,036,853, it is `INT64_MIN`, which means "unknown". A step started by a routed record carries that record's `time_us` at its origin, so a call carries its admission time through every system it touches; its `rt.step_refused`, if any, carries the same. A redelivered outlet carries its stored stamp; records of an imported range carry what the converter took from the old record. Time within one system's stream is therefore not monotonic, and nothing in the runtime, in replay or in any check assumes it is. | The host stamps the first event and the rest follow; the port promises no guesses; no overflow. | ruling C10, N1; R20; port R8 |
| 11 | Events are never read or written through a typed pointer into byte storage. A fixed part is at most 256 bytes; the glue copies it into a local with `memcpy`; the tail is read in place as `const unsigned char *` and a length; the runtime copies a head into a local `ev_head` before reading it. | Behaviour must not depend on a compiler flag. | ruling A1; R13 |
| 12 | Selector state is a typed object. Each module declares one state struct for all its selectors; the system declaration defines one object of that struct per instance and hands its address to the plan. The runtime touches states only with `memset` and `memcpy`. | Folds and reads use the object's own type. | ruling A2; R13 |
| 13 | `evplan`, `evhost`, `evreplay` and `evtest` are real struct types, declared `static` by their users. The plan's tables are typed arrays the caller declares; `evplan_need` gives their sizes. | No byte array cast to a private struct. | ruling A3; R13, R15 |
| 14 | Every buffer, window and area the runtime is given is 8-aligned; the runtime refuses others with its `ARG` result. | Payloads stay 8-aligned for `memcpy` into locals. | ruling A4; R13 |
| 15 | `ev_scratch(out, &bytes)` gives a handler zeroed scratch memory of its module's declared `scratch_bytes` for one call. The application declares the scratch object, a union of every module's scratch type, so typed use of it is defined. | Parsers need an arena; scratch is never stored and never survives the call. | ruling A5; C1 |
| 16 | `ev_view_blob(view, hash, &bytes)` returns a read-only window on a blob, or `NULL`. A host gets its blob window through `evhost_set_blobs` before it opens (section 3.10); the step engine passes a request on only when the 32-byte hash appears in the payload of the event being handled. Without a window, which is every phase 1 application, the call returns `NULL`. | The header freezes when T510 merges; the install call is outside it. | ruling A6, P, Q7; C1 |
| 17 | Dispatch is a table. Each handler row and fold row names the kind, its entry, the least length and a typed thunk of a common function type. No function grows with the number of kinds. | The `switch` broke the complexity limit. | ruling A7; C10 |
| 18 | Every wiring row (handler, emit, fold, input, outlet, route) names its entry next to its kind, and the wiring check requires that they agree after relocation. | A kind number from another catalog can no longer pass. | ruling A8; R11 |
| 19 | A module exports one `const ev_module` descriptor named `<module>_module`. | One `handle_event` per module cannot link into one binary. | ruling A13; runtime q1 |
| 20 | A nested fixed struct is allowed in an entry; its fields are flattened with dotted names. `char` arrays are a text field type of size 1. | host.md's payloads embed prefixes and text. | ruling A14; C12 |
| 21 | `ev_commit` only closes the reservation. When the handler returns, the step engine checks layout, values, reserved bytes and padding of every record that call committed, numbers and seals them, or refuses the step. | A handler can no longer change a sealed record. | ruling A15; R1 |
| 22 | The canonical text of an entry, and so its hash, holds each field's role; the order of tail parts is the field order. | A role change is a new entry, never a silent reinterpretation. | ruling B1; R2 |
| 23 | `validate` is split. The layout check (lengths, tail sums, reserved bytes zero) runs on every record, stored ones included. The value check (ranges) runs on a driver input at push, on an emitted record when it is sealed, and on every record the converter writes. Each field's range is in its lock line, outside the hash; the lock-growth check lets a range only widen, and a tighter range needs a new entry. | Ranges protect new input, not memory: stored, routed and imported records reach folds without a value check, so decision 47 applies. | ruling B2, M3; R2; R2-3 |
| 24 | Tail part and tail count fields are at most 32 bits. Each part is checked against the bytes that remain; all size arithmetic is 64-bit. | No sum can wrap. | ruling B3; R10 |
| 25 | Group commit with two syncs: a group's records are appended and synced, then its COMMIT record is appended and synced. A group holds whole steps of any systems. The header holds a random 64-bit file value written at creation; every COMMIT carries it, and no event ever does. | A valid COMMIT proves its group was durable before it; a payload cannot forge one. | ruling C1, M1; R5; R2-1 |
| 26 | A tail after the last committed group that contains no COMMIT frame (CRC-valid and carrying the file's value) was never acknowledged and is cut. Such a frame anywhere after a damaged record means the file is corrupt. The end is clean only when the position equals the file size and the end of the last committed group. | Non-prefix tears are safe; damage to acknowledged data is never cut; bytes inside a torn payload never count. | ruling C1, C2, M1; R5, R16; R2-1 |
| 27 | Outlets are delivered after their group's COMMIT is synced, at least once: after every open the host delivers again, with the flag `again` set, the outlets of the last committed step group, limited to kinds that were outlets in the OPEN before that group and still are. Redelivery happens once the OPEN group is committed, when the host is already open and accepts pushes. A redelivered outlet that requests an effect is never performed: its driver pushes the effect's unknown-outcome result, from inside `deliver` if it likes, and that input runs after the start group. Consumers drop duplicates by system and sequence number. `deliver` returns `bool`; false closes the host. | Fail-stop leaves at most one group with outlets not yet delivered; a driver that lost its memory must not act twice, and must be able to say so. | ruling C3, J10, M2, Q1; R3; R2-2, R2-12; R3-1 |
| 28 | A failed write or sync is fail-stop. The file object truncates back to its synced end through the port; if that fails it poisons the process's guard and writes the poison mark `<file>.poisoned`. Every later open with that guard, and every open that finds the mark, is refused. Only an operator command clears the mark, after a reboot or after `evreplay` verified the file. | A group past the last good sync is never trusted, in this process or the next. | ruling C4, M9; R7; R2-10 |
| 29 | One writer: the host takes a lock through `ports_lock_t` before it opens the file and holds it while open; without the lock the open fails. | Two writers corrupt the file. | ruling C5; R18 |
| 30 | A group is never filled past the smaller of the configured group size and the file's own. Any commit result other than success closes the host. A system whose step budget is above that limit is refused at open. | Every group fits the file it goes into. | ruling C6; R6 |
| 31 | Free space has three marks (section 8.7): the floor F (room for one OPEN group and one start group), the step mark S = F + one group + slack, and the push mark P = S + a configured reserve of at least the drain bound `Σ inbox_inputs × step_bytes`. Every inbox is capped by a declared number of inputs as well as by bytes. No step from any source starts below S; pushes are refused as full below P, so queued inputs drain first. The open sequence is exempt. | A full disk must not keep the host down; a reserve sized by the smallest possible input would be gigabytes. | ruling C7, M6, Q6; R22; R2-6 |
| 32 | The used part of the group area is zeroed when it is reset. | A read past a record is deterministic, live and in replay. | ruling C8; R14 |
| 33 | Every reader of the file reads committed groups only, through `rawfile`. A reader in another process may see the last group after its COMMIT is appended and before it is synced; a power loss can still remove that group, and its numbers are then reused. A reader that keeps copies (the lake writer) checks at its next run that the last group it copied still ends with the same COMMIT (offset, `group_number`, CRC) and drops its copy if not. | Records of a torn group are cut and their numbers reused. | ruling C9, Q5; C18; R3-4 |
| 34 | Links inside one process: each target system has one cursor over committed groups. A routed record is stored in the target's stream as a RECEIVED record naming its origin system, sequence number and offset. Each target's cursor position and each route's start offset are stored in the OPEN record; a route new to the file starts at the end of the file unless it is a backfill route into a system new to the file. | A later step by construction; the log is the resend buffer; a new route neither floods nor skips history by accident. | architecture §7, §8; ruling D2; R9 |
| 35 | A route may be many-to-one: several routes, from several systems or subsystems, may deliver one entry into one kind of the target. Inside one system, an instance may bind more kinds to one slot; a bound kind of another subsystem is allowed only for a slot the module only folds. | Front folds one entry from many subsystems as one kind; an event is handled only by the instance of its own subsystem. | ruling A9, A10, M9; C2; R2-9 |
| 36 | Verification replay walks the file with a model cursor per target system and requires exactly-once delivery: each RECEIVED is the next routed record, through the right route, with equal payload. | A cursor bug can no longer pass replay. | ruling D1; R8 |
| 37 | The static step bound covers every input kind, every kind a route delivers into the system, `rt.started` and a routed refusal. | No step can exceed its budget at run time. | ruling D3; R17 |
| 38 | The order in which a host takes inputs is fixed (section 9.1): systems round-robin; a system with both a routed record and an inbox input ready takes the source it did not take last time, starting with the inbox after open. It is part of the replay contract, as are instance order and selector order. | Determinism without starving driver inputs; port.md may rely on exactly this and no more. | ruling D4, D5, M7; R21; C15; R2-7 |
| 39 | A refused step stores its input and one `rt.step_refused`. That record is an outlet of every system and carries its cause; for a routed input it is also routed back to the origin system. The system is refolded from the start of the file before anything is delivered. The host stops at a configured count of refusals. | A refusal is a defect, never silent, and bounded in cost. | ruling E1 to E3; R12 |
| 40 | A system may have system-scope selectors: fold-only module instances listed in the system declaration, folding external kinds only, readable by every subsystem of the system. | Shared reading without a sixth subsystem. | ruling F1; C5 |
| 41 | A selector with no fold rows is constant. Each instance may give initial content for its whole state object; the plan copies it at build and at every refold. | Declaration tables need constant state. | ruling A12; C19 |
| 42 | After every open, each system gets `rt.started` (payload: the count of starts) as one input step, before any routed or pushed input (inputs pushed during redelivery included). Modules may handle `rt.started` and fold any runtime kind; they may handle no other runtime kind and emit none. `evhost_starts` returns the count. | Timers, declarations and outgoing calls re-arm on start; drivers build connection ids from it. | ruling A11, G1; C3, C4 |
| 43 | A converted file may begin with an imported range, opened by an IMPORT record marked begun and closed by one marked ended. The begun mark is written by the same `replace` that creates the file, so a converter that dies leaves no file or a file with the mark. A file with a begun mark and no ended mark cannot be opened by a host. Recovery folds the range like any other part. Verification replay folds it and re-runs nothing in it; links never deliver it, and nothing in it is ever redelivered. | Converted files can pass replay; a half-finished conversion is never served. | C17; ruling M5, Q3; R2-5; R3-3 |
| 44 | The interim checks are C tests that run in every build plus Python scripts that `tools/wave5-check.sh` runs; the lead runs that script against the integration branch before every merge. | A `c_test` cannot read git history or `BUCK` files. | ruling H1; runtime q2 |
| 45 | A configuration flag makes the step engine check around every handler call that the call wrote nothing outside its open reservations: every state of the application, the step's bytes before the call, a 4,096-byte guard window after its records, the scratch past its size and the plan; around every fold call that the fold wrote nothing outside its own selector; and, when the step ends, the seal of every record of the step and zeroes over the rest of the area (section 3.8 as merged with T517b; revision 4 checked the system's states only); the host then checks the group's bytes before commit. Every test sets it except the performance targets. | Ruling H2 asks for it; a raw write into an earlier record, resealed or not, is caught as a refusal, not as a corrupt file or a replay difference. | ruling H2, L, M9; R21; R2-11; the T517 review |
| 46 | Phase 1 runs every system of a host on one thread. Snapshots, workers, links between machines and blobs are not built; section 8.10 says where room is left. | Phase 1 needs none of them. | architecture §7, §16 q14 |
| 47 | A value used as an index, a size or a count in a fold or a handler is bounds-checked in code. The fuzz targets feed out-of-range fixed parts to folds as well as to handlers. | Ranges protect new input, not memory. | ruling M3; R2-3 |
| 48 | `rawfile_commit` verifies the CRC of every record of the group before its first append, always. On a mismatch it writes nothing and returns `RAWFILE_DAMAGED`; the host closes and the unacknowledged group is lost. | A stray write into an earlier step of the group must not make the file fail to open; it costs about 130 µs per 128 KiB group, small next to two fsyncs. | ruling Q5; R3-5 |

## 2. Modules

### 2.1 Runtime modules

All under `lib/rt/`. Lines are code lines without tests, estimated from the contracts below and the size of
comparable existing code (`lib/rt/rxwire` 1,150, `lib/rt/dlog` 900, `lib/rt/rx` 1,300). No module is planned
above 1,700 lines (ruling Q4) and no source file above 500; the column "Files" is the planned split. Revision 4
re-estimated every module above 1,000 lines file by file (the "Files" column gives each file's estimate) and split
the two that passed 1,700: the inbox leaves `evhost` (`evinbox`) and the reach findings (now 17 to 22) leave `evwire`
(`evreach`).

| Module | What it does | Lines | Files | Depends on | Replaces |
|---|---|---|---|---|---|
| `evcontract` | The frozen module contract: the event head, `ev_out`, `ev_view`, the inline calls, the handler and fold types. Header only. | 140 | 1 header | nothing | `lib/rt/ev` (head), `rx_emit_t` |
| `evdecl` | Declaration types (entries, fields, catalogs, rows, modules, instances, subsystems, systems, routes, applications), the kind scheme, the limits, the runtime catalog `rt` and `runtime.lock`. | 420 | header 330, `src/evdecl_runtime.c` 90 | evcontract | `rxwire` tables, `ev_type_t` |
| `evcat` | Catalog and entry layout check, canonical text, entry hash, chain head, lock file check with range lines, layout and value checks. | 1,500 | check, text, lock, valid (4 files) | evdecl, mbedTLS SHA-256 | nothing |
| `rawfile` | The raw event file: record format, parse, put and seal, CRC-32C, create with the file value (and the begun mark of a converted file), open with the torn-tail rules, two-sync group commit with the CRC check before it, the guard and the poison mark, cursors. All I/O through `ports_kfs_t`. | 1,600 | record and crc 380, open 450, create 120, commit 250, poison 100, cursor 300 (6 files) | ports, core, evcontract | `lib/rt/dlog` |
| `evwire` | The structural wiring check, findings 1 to 16 of section 7.1, and slot resolution. | 1,200 | names 200, catalogs 200, instances 250, rows and slots 450, report 100 (5 files) | evcat, evdecl | `rxwire_validate` |
| `evreach` | The reach findings 17 to 22 of section 7.1: reads, routes, links between systems, kinds without a consumer (section 3.14). | 700 | reads 200, routes 300, systems 200 (3 files) | evwire, evcat, evdecl | `rxwire_validate` |
| `evplan` | Plan tables in caller arrays: kinds, handler, fold and route references, instances with relocated slots, views, states, initial content; the cascade graph per system with its cycle check, static step bound and inbox size (findings 23 to 25), run by `evplan_build` after `evwire_check` and `evreach_check`. | 1,650 | need 150, build 300, relocate 300, views 200, query 200, graph 250, bound 250 (7 files) | evreach, evwire, evcat, evdecl | `rxindex`, `RXW_RANK_CYCLE`, `RXW_QUEUE_BOUND` |
| `evstep` | The step engine: runs one step into an area, implements `ev_out`, seals at handler return, refuses steps, checks states and re-verifies seals at step end, passes blob requests named in the handled event to the installed window, folds one stored event, calls one handler for the bench. No I/O. | 1,300 | run 300, out 300, seal 200, refuse 200, fold 150, blob 150 (6 files) | evplan, rawfile, evcat | `rx_step` |
| `evlink` | Links: the OPEN body (identity, link positions, route start offsets, outlet sets), the IMPORT body and its marks, the route table of a file, per-target cursors, the prior outlet set, the routed refusal. | 1,150 | body 300, identity 150, routes 250, import 150, cursor 300 (5 files) | evplan, rawfile, evcat | the link part of `hub` |
| `evinbox` | One system's inbox: the FIFO of driver inputs capped by bytes and by a count of inputs, the push checks, the alternation between link and inbox (section 3.13). No I/O. | 400 | fifo 250, push 150 (2 files) | evplan, evcat, evcontract | the queue part of `rx` |
| `evhost` | The host core: lock, open sequence, recovery fold, input order, group building, commit, refold, outlets and redelivery, start group, refusal limit, free-space marks, the blob window. | 1,600 | open 400, recover 250, run 350, space 150, deliver 300, query 150 (6 files) | evinbox, evstep, evlink, evplan, rawfile, ports | `rx`, `hub`, the log part of `systems/club/root/app` |
| `evreplay` | Verification replay: re-runs every step after the imported range and compares byte for byte; model cursors over the routes of the OPEN records; fold-only mode for projections. | 1,200 | walk 400, step 300, model 300, report 200 (4 files) | evstep, evlink, evplan, rawfile | nothing |
| `evtest` | Module test bench (a test kit): one subsystem with its real state objects, fold events, deliver one event to one instance, read and re-parse its outputs. | 600 | bench, outputs (2 files) | evstep, evplan, evwire, rawfile | `hub` test helpers |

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

Tools, Python 3 standard library only: `tools/evlock.py` (700 lines), `tools/evborders.py` (800),
`tools/evscopes.toml`, `tools/wave5-check.sh`, `tools/tests/`.

### 2.3 Existing modules

| Module | Phase 1 | Phase 6 |
|---|---|---|
| `lib/rt/ev`, `rx`, `rxwire`, `rxindex`, `elog`, `sel` | unchanged, still used by `systems/club` | retired |
| `lib/rt/dlog` | unchanged; the phase 5 converter reads its files | retired after phase 5 |
| `lib/rt/mbox` | unchanged | retired unless `plan/wave5/host.md` uses it for threads |
| `lib/sim/simfs` | gains the fault `SIMFS_FAULT_DIE` and `bool simfs_revive(simfs_t *fs)` (task T513), documented in `lib/sim/simfs/README.md`; nothing else changes, every existing test still passes. Tears aimed at a later append are armed by a test wrapper around the port, not by simfs (ruling Q2) | stays |
| `lib/sim/simfs_tab`, `simclock`, `simrng` | reused as they are (crash points, wall clock, seeds; `simrng_port` gives the file value) | stay |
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

typedef struct ev_head {
    uint32_t len;
    uint16_t kind;
    uint16_t reserved;
    uint64_t seq;
    uint64_t cause;
    int64_t time_us;
} ev_head;

typedef struct ev_bytes {
    const unsigned char *bytes;
    uint32_t len;
    uint32_t reserved;
} ev_bytes;

typedef struct ev_view_read {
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
| `time_us` | the step's stamp, microseconds since 1970 UTC: the wall clock when a driver input or `rt.started` started the step, the origin record's stamp when a routed record did (decision 10); `INT64_MIN` when unknown; not monotonic within a stream, across steps or systems |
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
    EV_MAX_INBOX_INPUTS = 65536,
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
    EV_REFUSED_STATE_CHANGED,
    EV_REFUSED_SEAL_BROKEN,
    EV_REFUSED_BLOB_WINDOWS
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
    uint16_t group;
    uint16_t group_most;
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
    uint32_t inbox_inputs;
} ev_system;

typedef struct {
    uint16_t from;
    uint16_t from_kind;
    uint16_t into;
    uint16_t into_kind;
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
| `ev_field` | one field of a fixed part or of a tail record, in layout order. `count` is 1 for a scalar, the length for an array. `bounded` with `low`/`high` is the allowed range of every element, checked only by the value check and recorded in the lock, never hashed; it may only widen (decision 23). A signed field is compared as `int64_t`; an unsigned one as `uint64_t`, so its bounds must lie in `0 .. INT64_MAX`. A range never makes a fold or handler safe: values used as an index, size or count are checked in code (decision 47) |
| `ev_role` | `EV_RESERVED`: must be all zero. `EV_TAIL_PART`: an unsigned scalar of at most 32 bits giving the byte length of one part of a text tail; parts follow each other in field order and fill the tail exactly. `EV_TAIL_COUNT`: an unsigned scalar of at most 32 bits giving the number of tail records. Tail record fields may be `EV_PLAIN` or `EV_RESERVED` only |
| `ev_entry` | `fixed_bytes` is at most 256 and a multiple of 8 when the entry has a tail; `use = EV_RECORDED_ONLY` exempts the kind from "every emitted kind has a consumer" |
| `ev_catalog.scope` | 0 for `rt`; 1 to 5, the subsystem's slot in its system, for a subsystem catalog; 15 for a foreign catalog; `EV_SCOPE_LIBRARY` for a library catalog. Part of every stored kind; never changes |
| `ev_catalog.libraries` | the library catalogs whose entries this subsystem catalog may list; empty for the other forms |
| `ev_emit` | one handler call emits at most `most` (1 to 64) records of `kind`; `kind` may be a slot; rows of one handler row with the same `group` (1 to 65,535; 0 is none) emit at most `group_most` (1 to 64, equal on every row of the group) records together (P766, ruling CV) |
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
| `ev_system.step_bytes` | the byte budget of one step, records included; `inbox_bytes` the inbox for pending driver inputs, 0 when there are none; `inbox_inputs` the most inputs the inbox holds at once (1 to `EV_MAX_INBOX_INPUTS` when the system has inputs, else 0). The drain bound of the free-space rule is `inbox_inputs × step_bytes` (ruling Q6) |
| `ev_route` | records of `from_kind` that system `from` stores as EVENT records are copied into system `into` as `into_kind`; both are kinds of `entry`. `from` and `into` are indices into `systems`. `backfill` asks a route new to a file to start at the first record after the imported range, `max(64, import_end)` (section 9.2) |
| overheads | an EVENT record is `48 + round8(len)` bytes, a RECEIVED record `64 + round8(len)`, a refusal record 80, an inbox entry `8 + round8(len)` |
| `ev_step_refused` | payload of `rt.step_refused` (section 9.4) |
| `ev_started` | payload of `rt.started`: the count of starts of the file, this one included |

**The runtime catalog** `ev_rt_catalog`, defined in `src/evdecl_runtime.c`: name `rt`, scope 0, lock file
`lib/rt/evdecl/runtime.lock` (its lock test is in `lib/rt/evcat/tests`, because it needs `evcat`):

| Index | Entry | Fixed part (offset) | Tail | Border, use |
|---|---|---|---|---|
| 0 | `rt.step_refused` | `at_seq u64` (0), `origin_seq u64` (8), `reason u16` (16) 1..10 (10 since T517c, 3.8 "Blob windows"), `module u16` (18), `kind u16` (20), `emit_kind u16` (22), `origin_system u16` (24), `reserved u8[6]` (26) | none | external, recorded only |
| 1 | `rt.started` | `starts u64` (0) | none | external, recorded only |

```
lock 1 rt 0
0 rt.step_refused 3b65ec69931ebb5f72ff3d928d4285f469b06ef02f06d8d762763ce83f290772
range field reason 1 10
1 rt.started 2e489677a752d444c545ab05c14dea6a9fba765ec051720ee623cb688a0adc5e
head 2 9ddab19f7daf5b225aecf11596feb1e3554f5110987be66c3ddcefc38aabaecf
```

The entry hashes and the head are those of revision 2: the reason range grew from 1..8 to 1..9 when
`EV_REFUSED_SEAL_BROKEN` was added and to 1..10 with `EV_REFUSED_BLOB_WINDOWS` (T517c), and ranges are not hashed.
Growing it is a widening, which the lock-growth check allows.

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
    evcat_rc result;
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
    EVCAT_LOCK_RANGE_CHANGED,
    EVCAT_LOCK_STALE
} evcat_lock_rc;

typedef struct {
    evcat_lock_rc result;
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
| `EVCAT_TAIL` | `EV_TAIL_NONE` with a tail size, record size, tail fields or part and count roles; `EV_TAIL_TEXT` with `tail_max_bytes` 0, without a part field, with record fields or with a count role; `EV_TAIL_RECORDS` without exactly one count role, with a part role, with `tail_record_bytes` 0 or `tail_max_bytes` not a multiple of it; any tail with `fixed_bytes % 8 != 0` |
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

`<type>` is `u8 u16 u32 u64 i8 i16 i32 i64 char`, followed by `[<count>]` when `count > 1`; `<bytes>` is scalar size
× count; `<role>` is `plain`, `reserved`, `part` or `count`. The order of tail parts is the order of their field
lines. A nested struct's fields are lines of their own with dotted names, in layout order. Ranges, border and use
are not hashed. A range is recorded in the lock instead (below), where the growth check lets it only widen (decision
23). The function returns the text length, or 0 when `cap` is too small or the entry fails `evcat_entry_check`.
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
range field <field name> <low> <high>                    after its entry line: one per bounded fixed field
range record <field name> <low> <high>                   then one per bounded tail record field
head <entry count> <h(entry count), 64 lowercase hex>
```

Ruling M3 puts each field's range "in its lock line". A field has no line of its own in the old format, and all
of an entry's ranges on its entry line would pass the 160-byte line limit, so each bounded field gets one range
line under its entry, in field order; unbounded fields have none. Bounds are decimal, `low` signed. The range
lines are outside the hash and outside the head. A library entry listed by a subsystem catalog appears in that
catalog's lock with its own name, the same hash and the same range lines as in its library's lock. Every line
ends in `\n`; nothing else is allowed. **`evcat_lock_check`** walks the lock
in line order and returns the first problem:

| Code | When | `expected` |
|---|---|---|
| `EVCAT_LOCK_ARG` | NULL catalog, text or report | empty |
| `EVCAT_LOCK_SYNTAX` | a line that breaks the grammar, an index out of sequence, a missing last `\n`, text after the head line, the catalog failing `evcat_check` | empty |
| `EVCAT_LOCK_SCOPE` | the first line names another catalog or scope | the right first line |
| `EVCAT_LOCK_ENTRY_REMOVED` | a lock line whose index is past the catalog, or whose name is in no entry | empty |
| `EVCAT_LOCK_ENTRY_REORDERED` | a lock line whose name is at another index in the catalog | empty |
| `EVCAT_LOCK_ENTRY_CHANGED` | same index and name, another hash | the right line |
| `EVCAT_LOCK_RANGE_CHANGED` | under an entry line, a range line that differs from the entry's ranges, one missing, or one too many | the right range line, empty for one too many |
| `EVCAT_LOCK_STALE` | the catalog has more entries than the lock, or the head line is wrong | the first missing or the right head line |
| `EVCAT_LOCK_OK` | every line matches | empty |

`line` is the 1-based line of the problem; `entry` the entry index or `EVCAT_NO_INDEX`. A lock test prints
`expected`, so the author of a new entry copies the line from the failure. The C check only asks that the lock
equals the build; that a range only widens is checked against history by `tools/evlock.py grows` (section 7.3).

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
`EVCAT_OUT_OF_RANGE`. Records read from the file get the layout check only, so a fold or handler must never rely
on a range for memory safety (decision 47).

| Where | Layout | Values |
|---|---|---|
| `evhost_push` (driver input) | yes | yes |
| an emitted record, when its handler returns | yes, plus zero padding | yes |
| `rt.started` and refusal records the runtime writes | yes | yes |
| a record read from the file (recovery, refold, replay input, link cursor) | yes | no |
| a record the converter writes (section 10.3) | yes | yes |
| `evtest_fold`, `evtest_deliver` | yes | yes, unless the event is marked `stored` (layout only, as in recovery) |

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
    RAWFILE_COMMIT_BYTES = 40,
    RAWFILE_EVENT_HEAD_AT = RAWFILE_FRAME_BYTES,
    RAWFILE_RECEIVED_HEAD_AT = RAWFILE_FRAME_BYTES + RAWFILE_ORIGIN_BYTES,
    RAWFILE_MAX_RECORD_BYTES = RAWFILE_RECEIVED_HEAD_AT + EV_MAX_EVENT_BYTES,
    RAWFILE_MAX_BODY_BYTES = 32768,
    RAWFILE_MIN_GROUP_BYTES = RAWFILE_MAX_RECORD_BYTES,
    RAWFILE_MAX_GROUP_BYTES = 67108864,
    RAWFILE_MIN_WINDOW_BYTES = RAWFILE_MAX_RECORD_BYTES,
    RAWFILE_MAX_NAME_BYTES = 55,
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
    RAWFILE_POISONED,
    RAWFILE_DAMAGED,
    RAWFILE_UNSAVED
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
    ports_random_t random;
    core_str_t name;
    rawfile_guard *guard;
    uint32_t group_max;
    bool read_only;
    bool import;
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
    bool poisoned;
    bool saved;
    uint64_t saved_at;
} rawfile_opened;
enum {
    RAWFILE_CUT_HEAD_BYTES = 48,
    RAWFILE_CUT_LIMIT_GROUPS = 64,
    RAWFILE_FIRST_GROUP_MAX = RAWFILE_FRAME_BYTES + RAWFILE_MAX_BODY_BYTES + RAWFILE_COMMIT_BYTES
};

typedef struct {
    ports_kfs_t files;
    core_str_t name;
    rawfile_guard *guard;
    uint64_t value;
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
rawfile_rc rawfile_unpoison(ports_kfs_t files, core_str_t name);

bool rawfile_cursor_init(rawfile_cursor *cursor, unsigned char *window, uint32_t window_cap, uint64_t offset);
rawfile_rc rawfile_next(const rawfile *file, rawfile_cursor *cursor, rawfile_record *record);

uint32_t rawfile_event_bytes(rawfile_type type, uint32_t len);
uint32_t rawfile_put_event(unsigned char *place, uint32_t cap, const rawfile_event *event);
uint32_t rawfile_put_body(unsigned char *place, uint32_t cap, rawfile_type type, ev_bytes body);
bool rawfile_seal(unsigned char *record, uint32_t cap);
bool rawfile_parse(const unsigned char *bytes, uint32_t available, uint64_t offset, rawfile_record *record);
uint32_t rawfile_crc32c(const void *bytes, size_t count);

#endif
```

The byte format is in section 8. The functions:

| Function | Contract |
|---|---|
| `rawfile_open` | `RAWFILE_POISONED` before any I/O when `guard` is poisoned. `RAWFILE_ARG` before any I/O for NULL pointers, `buffer` not 8-aligned or a `name` above `RAWFILE_MAX_NAME_BYTES` (so that `<name>.poisoned` is a valid key), and before any visit when `buffer_bytes` is below the file's `group_max + 40` (for a new file, the given `group_max`, which must be `RAWFILE_MIN_GROUP_BYTES` to `RAWFILE_MAX_GROUP_BYTES`). Then it probes the poison mark `<name>.poisoned` with `read_all(mark, NULL, 0)`: found (OK or TOO_BIG) is `RAWFILE_POISONED` for a writable open; a read-only open sets `opened->poisoned` and goes on, so that `evreplay` can verify the file. A missing file is created with its header (one `replace`, mode 0600, `group_max` from the arguments, the file value from 8 bytes of `random`; a NULL `random.ops` is `RAWFILE_ARG`, a failed `fill` is `RAWFILE_IO`, both with nothing written; `random` is not used for an existing file). With `import` set, that same `replace` writes the header followed by the first group: one IMPORT record with a begun body (section 8.3) and its COMMIT, group number 1, 128 bytes in all, so a converter that dies leaves no file or a file a host refuses (ruling Q3); `import` on an existing file is `RAWFILE_ARG`, nothing touched. With `read_only` a missing file is `RAWFILE_MISSING`. The file value is read from the header into `file->value`; no function returns it and the runtime never copies it into an event. Then it walks the file (section 8.4): the records of each committed group are visited in file order (EVENT, RECEIVED, OPEN, IMPORT; never COMMIT) once its COMMIT has been read and checked; a torn tail is cut with one `truncate` (with `read_only` it is reported, not cut). While a group is visited, `rawfile_synced_end` already includes it, so a cursor opened inside a visit can read up to its end. A visit returning false stops the open with `RAWFILE_REFUSED`, the file unchanged. Port failures are `RAWFILE_IO` (`RAWFILE_NO_SPACE` when creating finds no space); damage is `RAWFILE_CORRUPT`, file unchanged. On any result but `RAWFILE_OK` the file is closed. `opened` counts visited records and groups and gives the end after the cut and the bytes cut. |
| `rawfile_commit` | `group[0, used)` holds whole sealed records; `cap >= used + 40` and `used <= group_max`, else `RAWFILE_ARG` and nothing written; `RAWFILE_CLOSED` when not open or read-only; `used == 0` is an OK no-op. Before any I/O it parses every record of `group[0, used)` and verifies its CRC, always (decision 48); a record that fails is `RAWFILE_DAMAGED`, nothing written, the file closed, the guard untouched (the file is valid; the group was never acknowledged). It then appends `group[0, used)` with one `append_sync`, then writes the COMMIT record, with the file value, at `group + used` and appends those 40 bytes with a second `append_sync`. On OK `synced_end` grows by `used + 40`. On any failure of either call it calls the port's `truncate(name, synced_end)`; if that fails too, it sets `guard->poisoned` and writes the poison mark `<name>.poisoned` with `replace` (content: the synced end in decimal and `\n`; a failure of that write is ignored, the guard still holds). Then it closes the file and returns `RAWFILE_NO_SPACE` for a port `E_NO_SPACE`, else `RAWFILE_IO`. |
| `rawfile_unpoison` | removes the poison mark of `name` with `remove`; NOT_FOUND counts as OK. Only the operator command of the host's binary calls it, after a reboot or after `evreplay` verified the file (section 8.6). It does not reset any process's guard |
| `rawfile_close` | marks the file closed; no I/O |
| `rawfile_cursor_init` | a cursor at `offset` over `window[0, window_cap)`; false when a pointer is NULL, `window` is not 8-aligned or `window_cap < RAWFILE_MIN_WINDOW_BYTES` |
| `rawfile_next` | the next EVENT, RECEIVED, OPEN or IMPORT record at or after the cursor and before `rawfile_synced_end` (COMMIT records are skipped, after their file value is compared with the header's), checked as at open. `RAWFILE_END` at the synced end; `RAWFILE_CORRUPT` for a bad record; `RAWFILE_IO` for a port failure; `RAWFILE_CLOSED` for a closed file. The pointers in `record` are valid until the next call on this cursor |
| `rawfile_event_bytes` | `48 + round8(len)` for EVENT, `64 + round8(len)` for RECEIVED, 0 for other types or `len > EV_MAX_PAYLOAD_BYTES` |
| `rawfile_put_event` | writes the frame, the origin (RECEIVED when `event->origin` is not NULL), the head as given, and zeroes payload and padding. Returns the record size, or 0 for a NULL pointer, a bad `len` or a size above `cap`. Does not seal |
| `rawfile_put_body` | writes and seals an OPEN or IMPORT record with `body`; returns its size, or 0 for another type, a body above `RAWFILE_MAX_BODY_BYTES` or a size above `cap` |
| `rawfile_seal` | computes the CRC over `[4, size)` and stores it at offset 0; false, and nothing written, when `size` is below 16, not a multiple of 8 or above `cap` |
| `rawfile_parse` | parses and checks the structure of one record that starts at `bytes`, of which `available` bytes are present; copies the head and the origin out with `memcpy`; `offset` is copied into the record, and `group` set to `offset`. False for anything that fails the checks of section 8.2 except the file value, which it cannot know: for a COMMIT, `body` and `body_bytes` point at its bytes 16 to 40 (`group_bytes`, `records`, `group_number`, `file_value`), and the walk of `rawfile_open` and `rawfile_next` compare the value with the header's (R3-10a) |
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
    EVWIRE_MODULE_CLASH,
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

`evwire_check` runs findings 1 to 16 of section 7.1 in order and returns the first. Findings 17 to 22 are
`evreach_check`'s (section 3.14), which a caller runs only after `evwire_check` returned `EVWIRE_OK`; findings 23 to
25 need a built plan and are run by `evplan_build` (section 3.6). The `evwire_finding` enum and `evwire_report` stay
in this header and cover all 25; each finding's value is its number. Revision 5 adds finding 16,
`EVWIRE_MODULE_CLASH` (ruling S3), at the end of `evwire_check`'s findings, so the values of 1 to 15 are those of
revision 4 and the later ones move up by one. `report` (may be NULL) is fully written on every call: fields that
do not apply are `EVWIRE_NONE` or 0. A place names a subsystem instance (`subsystem` 0 to 4, `instance` its index)
or a system-scope instance (`subsystem` `EVWIRE_NONE`, `instance` its index in `shared`). `evwire_kind_entry` is the
entry of a kind of a system (`rt`, a subsystem catalog or the foreign catalog), or NULL. `evwire_slot_kind` is the
primary kind of a slot of the instance at `place` (section 6.1), or `EV_NO_KIND`. `evwire_finding_name` returns the
stable name of section 7.1, never NULL. The check needs no memory beyond its own frame.

Where the text left room, the merged implementation (T515a, `lib/rt/evwire/README.md`) decided, and these choices
are the contract:

- The report's `other` for a row is its row number counted across the module: handler rows 0 to H−1 in order,
  then the fold rows of every selector in selector and row order. An emit row is reported with its handler row's
  number and its own kind. On `EVWIRE_OK` every field is cleared; `catalog` is then `{EVCAT_OK, EVCAT_NO_INDEX,
  EVCAT_NO_INDEX, false}`.
- A NULL name (application, system, subsystem, module, selector, read) is finding 1, not 3.
- Finding 4 compares module names: two instances with one module name in one subsystem, or two at system scope,
  are finding 4 even when the module objects differ; finding 16 covers two subsystems, and a subsystem against
  the system scope.
- A selector of 0 bytes is finding 9.
- A bind to another subsystem's kind passes only on a slot that fold rows use and no handler or emit row uses; a
  slot no row uses does not qualify. "Twice to one kind" in finding 10 is one slot bound twice to one kind; two
  slots bound to one kind are finding 14 when rows of both resolve to it.
- Findings 11 to 13 and 15 skip a route whose `from` or `into` is outside the systems; finding 20 (`evreach`)
  reports it.
- An application with zero systems passes.
- Finding 3 checks that a subsystem catalog's name ends in `.<subsystem>`, not its system word; section 6.3 says
  where the system word is checked.

### 3.6 The bound, inside `evplan`

Revision 2 had a module `evbound` for the cascade graph. It needed the plan's kind rows as its work space and
`evplan` had nothing else to give it, so revision 3 folds it into `evplan` as two source files (`graph`, `bound`)
behind the `evplan` header. The module list, the dependencies and the task list lose one module and one task.

`evplan_build` calls `evreach_check` only: the merged `evreach_check` runs `evwire_check` in the same mode first and
returns its finding and report unchanged, so findings 1 to 22 run once (revision 5; calling both would run findings
1 to 16 twice). It then runs its own rules (section 3.7: `state-shared` before the tables are filled; the three link
rules after) and findings 23 to 25 of section 7.1 after it has filled the tables, using the `bound` and `pending`
fields of the plan's kind rows as its work space; in `EVWIRE_BENCH` mode only `EVWIRE_CYCLE` is checked. A finding
is `EVPLAN_WIRING`, with the report filled as for `evwire_check`; each own rule has its own result code. Hosts,
replays and benches report every result other than `EVPLAN_OK`, `EVPLAN_ARG` and `EVPLAN_MEMORY` as their wiring
result (`EVHOST_WIRING`, `EVREPLAY_WIRING`, `EVTEST_WIRING`). `evplan_step_bound(plan, system, kind, routed)` is the
static bound of a step of `system` started by `kind`, as a driver input or `rt.started` (`routed` false) or as a
routed input (`routed` true), on a built plan; otherwise 0.

### 3.7 `lib/rt/evplan/evplan.h`

```c
#ifndef LIB_RT_EVPLAN_EVPLAN_H
#define LIB_RT_EVPLAN_EVPLAN_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evreach/evreach.h"
#include "lib/rt/evwire/evwire.h"

enum { EVPLAN_NONE = 0xFFFF };

enum { EVPLAN_INPUT = 1, EVPLAN_ROUTED_IN = 2, EVPLAN_OUTLET = 4, EVPLAN_EMITTED = 8 };

typedef enum {
    EVPLAN_OK = 0,
    EVPLAN_ARG,
    EVPLAN_MEMORY,
    EVPLAN_WIRING,
    EVPLAN_STATE_SHARED,
    EVPLAN_ROUTED_UNREAD,
    EVPLAN_ROUTE_UNFED,
    EVPLAN_FOREIGN_INPUT
} evplan_rc;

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
const char *evplan_result_name(evplan_rc result);
uint16_t evplan_system_count(const evplan *plan);
const evplan_kind *evplan_kind_of(const evplan *plan, uint16_t system, uint16_t kind);
const evplan_ref *evplan_ref_at(const evplan *plan, uint32_t index);
uint16_t evplan_instance_count(const evplan *plan, uint16_t system);
evplan_instance *evplan_instance_at(const evplan *plan, uint16_t system, uint16_t number);
uint16_t evplan_selector_named(const evplan *plan, uint16_t system, const char *name);
const void *evplan_state(const evplan *plan, uint16_t system, uint16_t selector, uint32_t *bytes);
void evplan_clear_states(const evplan *plan, uint16_t system);
uint32_t evplan_step_bytes(const evplan *plan, uint16_t system);
uint32_t evplan_largest_input(const evplan *plan, uint16_t system);
uint64_t evplan_step_bound(const evplan *plan, uint16_t system, uint16_t kind, bool routed);

#endif
```

| Item | Contract |
|---|---|
| numbering | `system` is the index in `application->systems`. Instances are numbered across the system: subsystems in declaration order and their instances in order, then the system-scope instances. Selectors likewise: instance order, then selector order. These orders are part of the replay contract (decision 38) |
| `evplan_need` | the table sizes the application needs: one kind row per entry of every catalog of every system (`rt`, subsystems, foreign), one reference per handler row, fold row and route target after relocation and binds, one instance per instance; false when the application fails the `EVWIRE_ARG` rules |
| `evplan_build` | `EVPLAN_ARG` for NULL arguments or a table pointer that is NULL with a non-zero capacity; `EVPLAN_MEMORY` when a capacity is below `evplan_need`; `EVPLAN_WIRING` when `evreach_check` in `mode` (which runs `evwire_check` first) finds anything (the report says what); `EVPLAN_STATE_SHARED` when two instances of the application, in one system or in two, have state objects that overlap (the rule `state-shared` below). Else it fills the tables, relocates every slot (section 6.1), points each instance's view at its reads, slots, system number and scope base; in strict mode runs the link rules `routed-without-reader`, `route-without-source` and `foreign-input-without-route` in that order (below); runs findings 23 to 25 (section 3.6; `EVPLAN_WIRING` again), copies every instance's `initial` into its state (zeroes the state when `initial` is NULL) and returns `EVPLAN_OK`. A failed build leaves the plan unusable: every accessor returns NULL, 0 or `EVPLAN_NONE` |
| state objects (`state-shared`, revision 5) | every instance's state object is its own: for any two instances of the application with `state_bytes > 0`, in one system or in two, the ranges `[state, state + state_bytes)` do not overlap. Compared as `uintptr_t` ranges (a start address alone would miss a partial overlap), pairwise in instance order, system by system: at most 16 × 108 instances, about 1.5 million comparisons at worst, once per build. Checked in both modes after both wiring checks pass and before any table or state is written. The report: `finding` `EVWIRE_OK`; `system`, `subsystem`, `instance` the later instance's place; `other` the earlier instance's number across its system; `kind` the earlier instance's system index (no kind applies); `bytes` the overlap in bytes. An instance with `state_bytes` 0 has no object and is skipped. The same `ev_instance` listed by two subsystems is caught too. Revision 5 adds `initial`: an instance's `initial` object, `[initial, initial + state_bytes)`, may not overlap any state object of the application, its own included (a copy onto itself or into a state another instance folds would make the content depend on the order of copies and folds); two instances may share one `initial` object, which is only read. Same result and walk (each instance's `initial` against every state, in instance order, after the state pairs); the report names the instance whose `initial` overlaps in `system`, `subsystem`, `instance`, the instance whose state it overlaps in `kind` (system) and `other` (number, possibly its own), `bytes` the overlap and `limit` 1 (0 for two states) |
| link rules (revision 5) | Strict mode only, like findings 21 and 22 (a bench holds one subsystem without its system's routes and inputs). Each closes a case findings 1 to 22 let through; each reports `finding` `EVWIRE_OK`, fields that do not apply `EVWIRE_NONE` or 0, and returns the first case in the walk order given. **`routed-without-reader`** (`EVPLAN_ROUTED_UNREAD`): a kind of S with `EVPLAN_ROUTED_IN` whose entry is not `EV_RECORDED_ONLY`, with no handler and no fold reference and no `EVPLAN_OUTLET`. A route out of S does not count, because a RECEIVED record is never routed on (6.4); finding 22 counts it, so a record routed into S and only "consumed" by a route out would be stored and never read (R2-13). Walk: systems, then kinds in kind-row order; report `system` S, `kind` the kind, `other` the first route delivering into it. **`route-without-source`** (`EVPLAN_ROUTE_UNFED`): a route whose `from_kind` has neither `EVPLAN_INPUT` nor `EVPLAN_EMITTED` in system `from`: nothing there stores it as an EVENT record (only an input or an emit does; a fold reads, and a RECEIVED record is not forwarded), so the route can never carry anything. Walk: routes in order; report `system` `from`, `kind` `from_kind`, `other` the route index. **`foreign-input-without-route`** (`EVPLAN_FOREIGN_INPUT`): an input of S whose kind is of scope 15 and has no target (no route from S of it). A foreign kind is another system's entry that S stores because it crosses a link (6.3); an input of it that never leaves S is either dead (nothing consumes it, or its entry is `EV_RECORDED_ONLY`, which finding 22 lets through) or S using another system's entry as its own, which belongs in S's own catalog or a library. Walk: systems, then inputs in order; report `system` S, `kind` the input kind, `other` the input index |
| `evplan_result_name` | the stable name of a result: `ok`, `argument`, `memory`, `wiring`, `state-shared`, `routed-without-reader`, `route-without-source`, `foreign-input-without-route`; `unknown-result` otherwise; never NULL |
| `evplan_kind_of` | NULL for a kind with no entry in that system. Its handler references (instance, row) are in instance order; its fold references (instance, selector, row) in selector order; its targets (route index) in route order; `flags` has `EVPLAN_INPUT` for a declared input or `rt.started`, `EVPLAN_ROUTED_IN` when some route delivers into it, `EVPLAN_OUTLET` for a declared outlet or `rt.step_refused`, `EVPLAN_EMITTED` when an emit row of an instance of the system has it as primary kind after relocation |
| `evplan_instance_at` | the instance, with its view. It returns a writable row from a `const evplan *` on purpose: `const` covers the `evplan` object, and the tables are the caller's arrays. The only writes any user of a built plan makes are the step engine's to the four per-call fields of the calling instance's view (`tail`, `tail_bytes`, `blob`, `host`), set just before the handler call and cleared just after; states change only through fold thunks and `evplan_clear_states`. Nothing else of a built plan is written after `evplan_build`, and with `check_states` the engine verifies that around every handler call (3.8) |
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

enum { EVSTEP_BLOB_WINDOWS = 2 };

typedef const unsigned char *(*evstep_blob_fn)(void *context, const unsigned char *hash, uint32_t *bytes);

typedef struct {
    const evplan *plan;
    void *scratch;
    uint32_t scratch_bytes;
    bool check_states;
    evstep_blob_fn blobs;
    void *blob_context;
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

**The reservation of a step (P714, ruling BN3).** `uint32_t evstep_reservation(const evplan *plan, uint16_t system,
uint16_t kind, bool routed)` is the one place the rule lives; `evstep_run` checks room, input size and the reserve
limit with it, and the host closes a group with it (`evhost_group_fits`), so both use the same number
(`the_host_and_the_engine_reserve_the_same_bytes`). With `bound = evplan_step_bound(plan, system, kind, routed)`:
in a strict plan with `bound > 0` and `bound + EV_STEP_REFUSAL_BYTES <= step_bytes` it is `bound +
EV_STEP_REFUSAL_BYTES`; in a plan not built strict, or with the bound unknown, it is `step_bytes`. A step therefore
reserves the bound of its own start kind (finding 24 of a strict build proves that bound covers every byte the
step can write), not its system's largest; a step that would pass its bound is refused `EV_REFUSED_OVER_BUDGET` as
before. `step_bytes` stays the limit of finding 24, of the marks of 8.7 and of `EVHOST_GROUP`.

**`evstep_run`** checks, writing nothing on failure: NULL arguments, an unknown system, an area or scratch not
8-aligned, `area->used > area->cap` (`EVSTEP_ARG`); `area->cap - area->used` below the step's reservation
(`EVSTEP_NO_ROOM`; the reservation is `evstep_reservation(plan, system, kind, routed)`, below); an input that is not an input of the system (`EVSTEP_NOT_INPUT`: a driver input, `origin` NULL,
whose kind is not `EVPLAN_INPUT`; a routed input whose kind is not `EVPLAN_ROUTED_IN` and is not a routed
`rt.step_refused`); a payload failing `evcat_layout`, or `evcat_values` unless `stored` (`EVSTEP_INVALID`). `stored`
is set for every input read from the file: a routed record taken from a link cursor and every input that replay
re-runs. `input->payload` must not point into the area and must stay unchanged until the call returns. It then
writes the input record at `area->used` with `seq = input->head.seq`, `cause = 0`, `time_us = input->head.time_us`
(the caller's choice: the host passes the wall clock for a driver input or `rt.started` and the origin record's
stamp for a routed input, decision 10; the engine never reads a clock), seals it, and processes records in place,
oldest first, as section 0 shows:

1. Copy the record's head into a local `ev_head` with `memcpy`.
2. For each handler reference of its kind, in order: with `check_states`, take the digests of "Memory a handler may
   not write" below (every state object of the application, the step's bytes before the call) and zero the whole
   engine scratch; without it, zero the module's scratch only (its `scratch_bytes`); set the instance view's tail
   to the record's tail (`payload + entry->fixed_bytes`, `len - fixed_bytes`, or NULL and 0); when `engine->blobs`
   is set, set the view's `blob` to the engine's blob function and its `host` to a local `{blobs, blob_context,
   payload, len}` of the call; with `check_states`, take the digest of the plan; call the row's thunk with the
   view, the local head, the payload in the area and the step's `ev_out`; with `check_states`, take the plan's
   digest again; clear the tail, `blob` and `host` fields; run the checks at return (table below).
3. Fold the record into every fold reference of its kind, in order, through the row's thunk with the instance's
   state plus the selector's offset; with `check_states` every fold call is checked too (below, "What a fold may
   write").
4. When no record is left, and only with `check_states`: verify the CRC of every record of the step again, the
   input included, then check that the whole area past the step's last record, `[end, cap)`, is zero. A handler
   can reach an earlier record only through a cast that drops `const` or an integer round trip, but such a write
   would otherwise surface as `RAWFILE_CORRUPT` at the next open (R2-11). A record that no longer verifies refuses
   the step with `EV_REFUSED_SEAL_BROKEN`, a non-zero byte with `EV_REFUSED_INVALID_EMIT`, both naming no instance;
   the refusal then writes the input record again from `input` before cutting back, since its bytes in the area
   may be the ones changed.

The step's `ev_out`:

| Call | Effect, or refusal | When |
|---|---|---|
| `reserve` | `EV_REFUSED_OPEN_RESERVATION` | a reservation of this call is still open |
| `reserve` | `EV_REFUSED_UNDECLARED_EMIT` | `kind`, a slot relocated for the instance first, is not in this handler row's emits |
| `reserve` | `EV_REFUSED_TOO_MANY_EMITS` | this call already committed `most` records of `kind` |
| `reserve` | `EV_REFUSED_BAD_LENGTH` | `len` outside `[fixed_bytes, fixed_bytes + tail_max_bytes]` of the kind's entry |
| `reserve` | `EV_REFUSED_OVER_BUDGET` | the record would pass `start + reservation - EV_STEP_REFUSAL_BYTES` (the step's reservation, below; `step_bytes` before P714) |
| `reserve` | success | writes frame and head (`len`, real `kind`, `reserved` 0, `seq` 0, `cause` = handled record's `seq`, `time_us` = step time), zeroes payload and padding, returns the payload |
| `commit` | `EV_REFUSED_COMMIT_WITHOUT_RESERVE` | no open reservation |
| `commit` | success | closes the reservation; nothing is checked yet |
| `scratch` | — | the module's scratch, already zeroed for this call |

When the handler call returns:

| Check, in order | Refused with |
|---|---|
| with `check_states`: the plan's digest changed during the call (compared right after the call, before the engine clears the view fields and reads the plan again) | `EV_REFUSED_STATE_CHANGED` |
| a reservation is still open | `EV_REFUSED_OPEN_RESERVATION` |
| every committed record, in commit order: head as reserved (`seq` 0, `reserved` 0, `cause`, `time_us`), size inside the call's bytes, frame (`rawfile_parse`: type, system, sizes, zero padding), `evcat_layout`, `evcat_values`, its kind declared and counted against `most` again, the count of records equal to the commits | `EV_REFUSED_INVALID_EMIT` (`emit_kind` the failing record's kind) |
| with `check_states`: the digest of the step's bytes before the call differs | `EV_REFUSED_SEAL_BROKEN` |
| with `check_states`: a non-zero byte in the guard window past what the call committed | `EV_REFUSED_INVALID_EMIT` (`emit_kind` `EV_NO_KIND`) |
| with `check_states`: a non-zero byte in the engine scratch past the module's `scratch_bytes` | `EV_REFUSED_STATE_CHANGED` |
| with `check_states`: the digest of the state objects of the application differs | `EV_REFUSED_STATE_CHANGED` |
| none failed | each committed record gets the next `seq` in commit order and is sealed |

At the end of the step, with `check_states`, a record whose seal no longer verifies, or a non-zero byte past the
step's last record, refuses the step (step 4 above).

After the first refusal every `reserve` returns NULL and every `commit` does nothing; when the handler returns,
the step is cut back to the end of the input record, the bytes after it are zeroed (with `check_states`, every byte
up to `area->cap`, so a stray byte past the step goes too), and one `rt.step_refused`
record is added and sealed: `seq` = input `seq + 1`, `cause` = input `seq`, `time_us` = step time, payload as in
section 9.4. The result is `EVSTEP_REFUSED`; the system's states have folded part of the step and must be
refolded by the caller. `result` gives the step's first byte, its bytes and records, `next_seq`, and for a
refusal the reason, instance, handled kind, attempted kind (`EV_NO_KIND` if none) and the `seq` being handled.
The engine keeps no state between calls: the same input against the same states gives the same bytes.

**Blobs.** The engine's blob function, behind `ev_view_blob`, returns `NULL` and 0 unless the 32 bytes of `hash`
appear in the payload of the record being handled (fixed part or tail, at any offset); otherwise it returns what
`blobs(blob_context, hash, bytes)` returns. So a module reads only a blob named in an event it handles (decision
16), and a replay given the same window reads the same bytes. With `blobs` NULL, `ev_view_blob` returns `NULL`, as
section 3.1 says for phase 1.

**Blob windows, T517c (merged; ruling AC3).** The blob driver (`lib/drv/blobs`, merged) serves the blob function
from `BLOBS_WINDOWS` (2) buffers used in turn, and the engine set no limit on how many blobs one handler call reads;
so a handler that asks for a third blob is handed the first buffer again, and its first pointer then shows the third
blob's bytes, silently (`host.md` 4.4 "T548b" item 6). The host's `window_bytes` and `spare_window` are the event
file's link windows, not blob windows, and give none. The rule:

- **At most `EVSTEP_BLOB_WINDOWS` (2) blob windows per handler call.** The engine counts the requests it passes to
  the blob function in one handler call. A request it does not pass (a hash not named in the handled record, no blob
  function, a NULL argument) is answered `NULL` and 0 as today and not counted, since it reaches no buffer; a passed
  request counts whether the blob is found or not, since the driver takes its next buffer before it reads.
- **A third passed request is never passed.** `ev_view_blob` returns `NULL` with `*bytes` 0, what the contract
  (3.1) says a read that finds nothing returns, and the call is refused with a reason of its own,
  `EV_REFUSED_BLOB_WINDOWS` (10), `emit_kind` `EV_NO_KIND`, naming the calling instance and the handled kind,
  exactly as `reserve` refuses: from then on every `reserve` returns `NULL` and every `commit` does nothing, and when
  the handler returns the step is cut back and the `rt.step_refused` record written (in `evstep_call`:
  `EVSTEP_REFUSED` with the reason). A module must never ask for a third window, so it is a refusal and not a quiet
  "no window": a `NULL` alone reads like a missing blob, and a module that probed would act on a false "missing"
  without anyone seeing it. The count is always on, production included; it costs one comparison per request.
- **A window is valid until the handler call that got it returns.** The count starts again at each handler call, so
  the next call of the same step (the cascade) may reuse both buffers. When a call returns, the engine clears the
  view's `blob` and `host` (merged), so `ev_view_blob` through a view kept past its call answers `NULL` and 0
  without reaching the blob function. A pointer cannot be kept anywhere the engine lets a module write between calls:
  a handler's states are read-only (`EV_REFUSED_STATE_CHANGED` with `check_states`), its scratch is zeroed before
  every call (and guarded with `check_states`), and a module global is outside the engine's sight as any global is
  (the list of what stays undetected above), which 4.8 item 10 forbids. `check_states` adds no check of its own
  here: a stale window cannot be told from a fresh one by the bytes, so the rule is enforced by the count and by
  clearing the view, not by a digest.
- **A handler that needs three blobs** reads two, writes what it needs of them into an internal event it emits
  (with the third blob's hash in its payload, so that blob is named there), and the handler of that event, a later
  call in the same step's cascade, reads the third with two windows of its own. Scratch cannot carry the bytes,
  since it is zeroed before each call.

Why two, and why the engine's number. Two is what the merged driver keeps valid at once, and it covers comparing or
combining two blobs in one call; a larger number would cost every host a further `BLOBS_BYTES_MAX` (1 MiB) of
window memory for a need no module has. The number is a promise between the engine and the blob function a host,
replay or test installs, not part of what a module's bytes mean: `evcontract.h` is frozen and does not say how many
windows exist, and `evdecl.h` carries only the reason, because the reason is stored. So `EVSTEP_BLOB_WINDOWS` is in
`evstep.h`, and every blob function given to `evhost_set_blobs`, `evreplay_config.blobs` or the kit keeps that many
windows valid at once (the driver asserts `BLOBS_WINDOWS >= EVSTEP_BLOB_WINDOWS`, `host.md` T548b). Why a reason of
its own, where 7.5 kept the memory checks to reasons 1 to 9: those checks run only with `check_states`, in tests,
where the developer has the module and the kind; this one runs in production, where the stored record is all an
operator has, and "blob windows" names the cause, which no existing reason does.

**The same in replay and in the kit.** The count sits in the engine's handler call (`evstep_handle`), which
`evstep_run` and `evstep_call` share; the host and replay step with `evstep_run`, the bench delivers with
`evstep_call`, and the kit does both. So a module that reads a third blob is refused in its kit test, whatever blob
function the test gives (one that keeps every blob in memory too), and not first in production; and a step the host
refused for it is refused in replay with the same record, so replay stays `SAME`.

**As merged.** `evdecl.h` (3.2) gained `EV_REFUSED_BLOB_WINDOWS` (10), appended; `runtime.lock` (3.2) widened
`reason` to 1..10, its hashes and head unchanged; `evstep.h` (the block above) gained `EVSTEP_BLOB_WINDOWS`. The
blocks of 3.2 and 3.8 are the merged headers and lock. The implementer's notes: the bench's chain fixture gained a
kind, `chain.more` (the event that carries the remaining hashes to a later call), inserted before `chain.seen`,
whose number moved by one (a fixture of the tests, no lock); and in the kit a refused step leaves the
`rt.step_refused` record as its one output (`bench.outputs` 1, read with `evtest_output(bench, 0, ...)`; the input
is not an output), which is how a kit test reads the refusal record's fields besides `evtest_kit_refusal`.

**`evstep_call`** calls one instance's handler on one event, without cascade and without folds, with the same
`ev_out`, the same checks at return and the same sealing. Outputs are written at `area->used`, numbered from
`head.seq + 1`, with `cause = head.seq` and `time_us = head.time_us`. `EVSTEP_ARG` when the instance does not
handle `head.kind`; a refusal discards the outputs and returns `EVSTEP_REFUSED` with the reason, writing no
`rt.step_refused` record. Its budget is `evplan_step_bytes(system) - EV_STEP_REFUSAL_BYTES` from `area->used`:
the room a handler would have if the event were the input of its own step and took no room. It is an upper
bound, not the room inside a real cascade; what makes every real step fit is finding 24 of a strict build. The
bench plans in bench mode, which does not check budgets, so the bench refuses only a call that no step could
hold.

**`evstep_fold`** folds one stored record into every fold reference of its kind in `system`, through the rows'
thunks; `head` is the caller's local copy of the record's head and `payload` its payload. It does nothing for a
kind with no entry.

**Memory a handler may not write** (merged with T517b, under the lead's rulings on its report: a fixed guard
window per call and one full pass over the area at the end of the step, instead of revision 5's pass over
`[end, cap)` per call; the checks run around fold calls too). A handler may write only the payload of its open
reservation (before `ev_commit`) and its module's scratch (`scratch_bytes` of its module); a fold only its own
selector's bytes of its instance's state. `ev_reserve` zeroes the record's whole span (frame, head, payload,
padding) before it returns, in every mode, so no record can hold a byte left in the area by anything earlier.

With `check_states`, around every handler call of `evstep_run` and `evstep_call` the engine checks the rest of the
runtime's memory; a change anywhere is a refusal. `start` is the step's first byte, `first` the offset where the
call's own records begin, `end` the end of what it committed; the guard window is the internal constant
`EVSTEP_GUARD_BYTES`, 4,096 bytes:

| Region the handler may not write | Check, with what | Refusal |
|---|---|---|
| the step's bytes before the call, `[start, first)`: the input, the handled record and every earlier record of the step, resealed or not; for `evstep_call`, `[0, used)` plus the `head.len` bytes of `call->payload` | a chained CRC-32C (`rawfile_crc32c` over 1,024-byte blocks): before the call, the previous call's digest extended over the bytes sealed since; after it, one full pass | `EV_REFUSED_SEAL_BROKEN`, the calling instance |
| the guard window past what the call committed, `[end, end + 4,096)`, cut at `area->cap` | must be zero, 8 bytes at a time through a `uint64_t` | `EV_REFUSED_INVALID_EMIT`, `emit_kind` `EV_NO_KIND`, the calling instance; no instance when the byte lies in a part of the window that no check had seen zero before the call (below) |
| the engine scratch past the module's size | the whole engine scratch is zeroed before the call; the part past the module's `scratch_bytes` must be zero after it | `EV_REFUSED_STATE_CHANGED` |
| the plan: the `evplan` object, kind rows, references and instances (views and `reads` included) up to the counts in use, which the engine computes once per step | a chained CRC-32C taken after the four per-call view fields are set, compared right after the call, before they are cleared | `EV_REFUSED_STATE_CHANGED` |
| every state object of every system | a chained 64-bit word digest of each instance's state (P702, `lib/rt/evstep/README.md`), before and after the call | `EV_REFUSED_STATE_CHANGED` |

**Past the guard window.** A stray byte past the reservation is caught at once and attributed when it lies in the
call's guard window. One farther away is caught when the step ends (step 4: `[end, cap)` must be zero) and names
no instance (`module` `EV_NO_INSTANCE`, `emit_kind` `EV_NO_KIND`, `kind` and `at_seq` the step's input's), as the
step-end seal check does; none survives a step. Attribution is exact: the engine remembers how far past `end` the
area was last seen zero (all of it after the entry check, `end + 4,096` after each later check). A non-zero byte in
the part of a window seen zero before the call can only be the call's write and names it; one beyond can be an
earlier call's far stray that a later window reached, so it refuses as at step end, naming no instance. A far stray
that a later `reserve` of the same step covers is zeroed by that `reserve` and never reaches a record.
`evstep_call` ends with the same pass over `[end, cap)`.

**What a fold may write.** With `check_states`, around every fold call of a step the engine checks, in this order:
the plan (digest before and after, `EV_REFUSED_STATE_CHANGED`); the step's records `[start, end)` (the streamed
digest, `EV_REFUSED_SEAL_BROKEN`); the guard window after the step's last record (`EV_REFUSED_INVALID_EMIT`); every
state of the application except the fold's own selector bytes (one chained digest before and one after, the owned
bytes left out of their instance's CRC, `EV_REFUSED_STATE_CHANGED`). The refusal names the instance whose fold
ran, the kind folded and its `seq`. `evstep_fold` (recovery and replay's `fold_only`) does not check.

On entry, with `check_states`, `evstep_run` and `evstep_call` require `[used, cap)` to be zero (`EVSTEP_ARG`,
nothing written; checked last among the argument checks), so a non-zero byte after a call is that call's write.
The callers keep it so: the host zeroes its area at open and the committed bytes after every commit, replay
likewise, and the bench zeroes its outputs before each call. A refusal with the flag zeroes `[start, cap)`, so the
area then holds exactly the input and the refusal.

The area before `start`, the earlier steps of the group, is not checked per call: refusing the current step could
not undo a change to an earlier step, so it is the host's check. With `check_states` the host keeps a digest of `[0,
used)` of its area (a chain of per-record CRC-32C values, 3.10), extended after each step over the step's records,
and before `rawfile_commit` recomputes it in one pass; a difference is `EVHOST_DAMAGED`, nothing of the group is
written and the host closes (decision 48). Replay compares every byte with the file and needs no such check.

The digests of the step's bytes and of the plan are 32 bits; the state digest is 64 bits since P702 and always
finds a change inside one 8-byte word. A change that leaves one unchanged is missed with probability 2^-32 (2^-64
for states) per changed region per call: enough for a check that exists to catch defects in tests, and no defence against a module written to
forge a collision of a digest it cannot read, which is a matter for review and the gate.

**Cost, measured** (`lib/rt/evstep/README.md`: the lab system, a step of 13 records, 7 handler calls and 13 fold
calls, release build):

| Area | Flag off | Flag on, state digest of one system only (T517) | Flag on, `[end, cap)` per call (revision 5 as first written) | Flag on, as merged |
|---|---|---|---|---|
| 8 KiB | 9.4 µs | 20.3 µs | 218 µs | 591 µs |
| 8 MiB | 9.3 µs | 20.1 µs | 4,573 µs | 1,718 µs |

A checked handler call or fold call costs about 30 µs with the lab's plan, and most of it is the two passes of the
plan digest: the plan is about 5 KB (a 1,864-byte `evplan`, 480 bytes per instance, 48 per kind row), read through
the byte-wise `rawfile_crc32c`. **Known limit:** that cost grows with the plan, at roughly 3 µs per KB per checked
call, so a bench or host test of an application with a 60 KB plan (about a hundred instances) spends about 0.35 ms
on every handler and fold call. It is a cost of tests only (production leaves the flag off); a developer sees slow
suites, never a wrong result. The area costs two passes per step, the entry check and the step-end pass, about
0.85 ms each over 8 MiB, instead of one per call. A faster CRC-32C (by eight bytes at a time, or the CPU's
instruction behind the same function) would cut both without changing any result.

**Without `check_states` (production)** the only guarantee beyond the checks at return is the zeroing at
`reserve`, the input record written whole by `rawfile_put_event` and the zeroes over what a refusal cuts back, so a
stray write never becomes part of a later record. Detected then: a record of the step that no longer parses when
the loop reaches it (`EV_REFUSED_SEAL_BROKEN`), every check at return on the call's own records, and at commit a
record of the group whose seal is broken (`RAWFILE_DAMAGED`, `EVHOST_DAMAGED`). **Known limit:** not detected in
production are a change to the input, the handled record or an earlier record that the loop has passed (resealed,
it is committed), a byte past the reservation (it never enters a record: the next `reserve` over it zeroes it, and
one past every later record stays in the free area, which the host zeroes only up to `used`, until a later
`reserve` over it zeroes it), a byte past the
declared scratch, a write into the plan (the per-call view fields are reset by the engine; anything else stays)
and a write into any state. Such a defect changes what later handlers see; an operator sees it only as
`EVREPLAY_DIFFERENT` in a verification replay or as states that differ after a refold. Every test runs with the
flag on to find it first.

**With `check_states`, still undetected:** a write into memory outside the runtime's model (the engine's own
frame, the caller's `input->payload` during `evstep_run`, globals of a module, the area before `start`, which is
the host's check at commit); a wrong value a fold writes into its own selector (a fold defect, not a memory
fault); a stray byte that the same step then covers with a later `reserve`; a 32-bit digest collision.

**Choices of the merged engine, now the contract** (`lib/rt/evstep/README.md`): `EVSTEP_ARG` also covers `used` not
a multiple of 8, an area not 8-aligned, `seq` 0 or within `EV_MAX_STEP_BYTES` of `UINT64_MAX` (the numbers of a
step must not wrap), an origin naming system 0 or the input's own system, a payload inside the area, and an engine
scratch below the largest `scratch_bytes` of a module of the system (a scratch smaller than a module declares is an
argument error, not a refusal). An input record that cannot fit the step's reservation together with the refusal
record is `EVSTEP_NO_ROOM`, checked after `EVSTEP_INVALID`. A record of the step that no longer parses when the loop reaches
it is `EV_REFUSED_SEAL_BROKEN` whether or not `check_states` is set: the engine cannot process it. A handler or fold
reference that does not resolve (an index out of range, a NULL thunk, a `len` below `least`) is skipped: a built
plan never holds one, a write into the plan is refused with the check on, so only memory corruption outside the
runtime's model can produce one, and skipping keeps the engine total and bounded; tests need not reach it. The
state digest is one chained 32-bit value per call, so the frame stays under 512 bytes for any instance count.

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
    EVLINK_MISMATCH,
    EVLINK_IMPORT,
    EVLINK_DROPPED
} evlink_rc;

typedef struct {
    uint16_t from;
    uint16_t from_kind;
    uint16_t into;
    uint16_t into_kind;
    uint64_t since;
    bool known;
} evlink_route;

typedef struct {
    uint16_t count;
    uint16_t kinds[EV_MAX_OUTLETS];
} evlink_outlets;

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
    uint64_t last_step_group;
    uint16_t route_count;
    uint8_t import_state;
    bool opened;
    bool stepped_since_open;
    evlink_route routes[EV_MAX_ROUTES];
    evlink_target targets[EV_MAX_SYSTEMS];
    evlink_outlets latest[EV_MAX_SYSTEMS];
    evlink_outlets prior[EV_MAX_SYSTEMS];
    uint64_t dropped_offset;
    uint16_t dropped_route;
    bool dropped;
    uint8_t dropped_reserved[5];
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
uint64_t evlink_last_step_group(const evlink *links);
bool evlink_prior_outlet(const evlink *links, uint16_t system, uint16_t kind);
bool evlink_dropped_at(const evlink *links, uint16_t *route, uint64_t *offset);

#endif
```

| Function | Contract |
|---|---|
| `evlink_init` | false for NULL pointers, `windows` not 8-aligned, or `window_bytes` below `RAWFILE_MIN_WINDOW_BYTES`; the windows are `system_count × window_bytes` bytes, one per target. Every route and target starts unknown, `starts` 0 |
| `evlink_apply` | takes one visited record. OPEN: the identity checks of section 8.5 (`EVLINK_SYSTEMS`, `EVLINK_CATALOG`); the start number, each listed target's position, the stored route table (from, from kind, to, to kind, `since`) and each system's outlet set become current; when a step group was seen since the previous OPEN, the previous outlet sets are kept first as the prior ones (`latest` is copied to `prior`). In recovery mode routes are matched to this build's routes by the tuple; in replay mode the model routes are the stored ones, whatever this build declares (R2-12), and it first requires that no routed record lies between a target's model position and the stored position (`EVLINK_SKIPPED`). IMPORT (section 8.3): a begun mark, with system count 0, must be the first record of the file (at byte 64, written by the creating `replace`), an ended mark must follow a begun one with no OPEN between, and either one twice is `EVLINK_ORDER`; the ended mark sets `import_end` to the end of its group. EVENT or RECEIVED after `import_end`: its group becomes the last step group. RECEIVED in target T: in recovery mode T's position becomes at least the end of the origin record (`origin.offset + 48 + round8(len)`); in replay mode the model cursor's next routed record into T must have the origin's system, `seq` and offset, the record's kind must be its mapped kind, its `len`, `time_us` and payload must equal the origin's, and the origin's offset must lie before the record's group (`EVLINK_MISMATCH`); then the model cursor takes it. Other records: nothing |
| `evlink_begin` | host only, after recovery (replay mode: `EVLINK_ARG`). It first clears the dropped-record fields. `EVLINK_IMPORT` when the file has a begun mark and no ended mark: a conversion did not finish, and a host may not open it (decision 43). Then the removed-route search (T518b, below): `EVLINK_DROPPED`, with nothing else changed, so a second call answers the same. With `E` the synced end before the OPEN group is written: a route not listed in the last OPEN gets `since = E`, or, when it is a backfill route into a target that the last OPEN did not list, `since = max(64, import_end)`; a backfill route into a listed target is `EVLINK_BACKFILL`. A target the last OPEN did not list starts at `E`, or at the smallest `since` of its backfill routes. `starts` grows by 1 |
| `evlink_body` | writes the OPEN body of section 8.3 for the coming start, with this build's routes and each system's declared outlets; returns its size, 0 when it does not fit `cap` |
| `evlink_peek` | the next record routed into `target` at or after its position and before the synced end: an EVENT record of another system that a route delivers into `target` with `since <= offset`, or an EVENT `rt.step_refused` whose payload names `target` as its origin system. Records passed over move the position. `EVLINK_END` when there is none yet; `EVLINK_IO`, `EVLINK_CORRUPT` from the cursor. The record's pointers are valid until the next call for this target |
| `evlink_take` | moves the target's position past the peeked record |
| `evlink_routed` | whether `record` is routed into `target`, and as which kind |
| `evlink_pending` | the number of routed records into `target` after its position and before the synced end |
| `evlink_starts` | the count of starts: the last OPEN's start number, plus 1 after `evlink_begin` |
| `evlink_last_step_group` | the offset of the first record of the last committed group after `import_end` that holds an EVENT or RECEIVED record, or 0 when there is none; an OPEN or IMPORT group is never a step group, so nothing of an imported range is ever redelivered |
| `evlink_dropped_at` | after an `evlink_begin` that returned `EVLINK_DROPPED`: true, with the removed route's index in the last OPEN's stored table (0-based) and the offset of the first undelivered record it carried. It answers from the handle's fields `dropped_offset`, `dropped_route` and `dropped` (ruling W4), which every `evlink_begin` clears first, so it answers the same until the next live `evlink_begin`, whatever is peeked, taken or read in between. False before the first `evlink_begin`, after one that found nothing, and for NULL pointers |
| `evlink_prior_outlet` | true when `kind` is `rt.step_refused`, or is listed as an outlet of `system` in the OPEN record in force at the last step group (the last OPEN before it); false when there is no such OPEN. Redelivery asks this and this build's `EVPLAN_OUTLET` flag, and needs both (R2-12) |

**The removed-route search** (T518b, merged; 6.4). In live mode, after the import check and before any route or
target is placed (so before backfill placement and `EVLINK_BACKFILL`), `evlink_begin` takes each route that the
last OPEN listed and this build lacks (no route of the build has its `from`, `from_kind`, `into` and `into_kind`),
in the order of the stored table, and reads the file from the larger of the route's `since` and its target's
position (already moved past the origin of every later RECEIVED) up to the synced end, looking for an EVENT of its
`from_kind` in its source system. The first one found is `EVLINK_DROPPED`; the host reports it as `EVHOST_LINKS`
with `report.links` `EVLINK_DROPPED`, and nothing is written. Each removed route is judged alone: a new route of
the same kinds, into the same or another target, starts at `E` and never carries the old records, so it does not
rescue them. A record before the start point, or in a torn or unsynced tail, does not count. When the last OPEN
lies at or past the synced end there is nothing after it to lose and the search is skipped. Cost: one read from
the start point to the synced end per removed route, through `evlink`'s windows, at most 256 routes; the search
clobbers the windows, so `evlink_begin` also forgets every cursor cache. The operator's remedy: restore the route,
or run a build that still has it until `evlink_pending` of its target is 0, then the build without it.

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
#include "lib/rt/evinbox/evinbox.h"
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
    EVHOST_FULL,
    EVHOST_LOW_SPACE,
    EVHOST_DAMAGED,
    EVHOST_UNSAVED
} evhost_rc;

typedef struct {
    uint16_t system;
    bool again;
    ev_head head;
    const unsigned char *payload;
} evhost_delivery;

typedef bool (*evhost_deliver_fn)(void *context, const evhost_delivery *delivery);

typedef const unsigned char *(*evhost_blob_fn)(void *context, const unsigned char *hash, uint32_t *bytes);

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
    ports_random_t random;
    evhost_outlet outlet;
    rawfile_guard *guard;
    evplan_tables tables;
    evhost_memory memory;
    void *scratch;
    uint32_t scratch_bytes;
    uint32_t group_bytes;
    uint32_t window_bytes;
    uint32_t block_bytes;
    uint16_t group_steps;
    uint16_t refusal_limit;
    uint64_t reserve_bytes;
    bool check_states;
} evhost_config;

typedef struct {
    evhost_rc result;
    evwire_report wiring;
    rawfile_rc file;
    evlink_rc links;
    uint16_t system;
    uint64_t seq;
    uint64_t offset;
    uint64_t records;
    uint64_t torn_bytes;
    uint64_t redelivered;
    uint64_t free_bytes;
    bool saved;
    uint64_t saved_at;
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
    evhost_config config;
    evplan plan;
    rawfile file;
    evlink links;
    evinbox inboxes[EV_MAX_SYSTEMS];
    uint64_t next_seq[EV_MAX_SYSTEMS];
    unsigned char *area;
    uint32_t area_cap;
    uint32_t group_limit;
    unsigned char *spare_window;
    uint64_t floor_bytes;
    uint64_t step_mark;
    uint64_t push_mark;
    uint64_t free_bytes;
    evhost_blob_fn blobs;
    void *blob_context;
    uint16_t last_system;
    uint16_t refusals;
    bool open;
    bool delivering;
    bool starting;
} evhost;

size_t evhost_memory_bytes(const evhost_config *config);
void evhost_set_blobs(evhost *host, evhost_blob_fn window, void *context);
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

typedef struct {
    uint64_t free_bytes;
    uint64_t step_mark;
    uint64_t push_mark;
} evhost_space;

bool evhost_space_read(const evhost *host, evhost_space *space);

#endif
```

The fields of `evhost` are private; they are in the header so that the type is real (decision 13). Users declare
the host `static`.

**Memory.** `evhost_memory_bytes` is the group area (`group_bytes + 40`), one window per system for its link
cursor plus one spare window for refolds and redelivery (`window_bytes` each), and every system's inbox
(`inbox_bytes`, rounded to 8); 0 when the application fails the `EVWIRE_ARG` rules or a size is out of range:
`group_bytes` outside `RAWFILE_MIN_GROUP_BYTES .. RAWFILE_MAX_GROUP_BYTES` or below some system's `step_bytes`,
`window_bytes` below `RAWFILE_MIN_WINDOW_BYTES`, `block_bytes` not a power of two in `512 .. 65536`,
`group_steps` outside `1 .. EVHOST_MAX_GROUP_STEPS`, `refusal_limit` 0, or `reserve_bytes` below the drain
bound `D = Σ over systems inbox_inputs × step_bytes`. The inboxes are `evinbox` objects inside the host
(section 3.13).

**Free-space marks** (decision 31, section 8.7), with `slack = 2 × block_bytes` per group (one block for each of
its two appends):

| Mark | Value | Use |
|---|---|---|
| floor `F` | `(16 + RAWFILE_MAX_BODY_BYTES + 40 + slack) + Σ over systems (step_bytes + 40 + slack)`; after T514b (ruling AA2) `cut +` that, with `cut = 48 + group_bytes + 40 + slack` | room for one OPEN group and a start group of up to one group per system; after T514b also for one saved cut (8.4b, 8.7) |
| step mark `S` | `F + group_bytes + 40 + slack` | no step from any source starts while free space is below it |
| push mark `P` | `S + reserve_bytes` | `evhost_push` is `EVHOST_FULL` while free space is below it |

`reserve_bytes` is at least the drain bound `D`, so that the inputs already queued can always drain between `P`
and `S` (ruling Q6). Revision 3's bound, `floor(inbox_bytes / smallest entry) × step_bytes`, assumed an inbox full
of the smallest input, each with a worst-case step, which for the first application came to about 13.5 GiB; the
declared count `inbox_inputs` replaces that guess. Section 8.7 gives the demo's figures; `host.md` and `port.md`
compute theirs with the same formula. The plan's tables are separate
typed arrays (`evplan_need`); the scratch object is the application's union of every module's scratch type, at
least the largest `scratch_bytes`.

**The group area** (revision 5, section 3.8 "Memory a handler may not write"). The host zeroes its group area at
open and zeroes the bytes of a group after it is committed (or cut), so every step starts on zeroes after `used`.
With `check_states` it keeps a digest of `[0, used)`, extended after each step over that step's records, and
recomputes it in one pass before `rawfile_commit`: a difference means a later step changed an earlier step's
records, resealed or not, and is `EVHOST_DAMAGED` from `evhost_run`, with nothing of the group written and the host
closed, as for `RAWFILE_DAMAGED` (decision 48).

*The digest as merged (T519b).* `rawfile_crc32c` takes no seed, so the digest is not one running CRC, as revision 5
first said, but a chain over records: starting from 0, for each record of the area in order, `digest =
rawfile_crc32c({digest, rawfile_crc32c(record)})`, the pair being two `uint32_t` values (8 bytes), where a record's
bytes run from its frame for the `size` its frame states (checked: at least the frame, a multiple of 8, inside
`used`; a walk that does not land exactly on `used` is `EVHOST_DAMAGED`). The step extends the chain over the
records it added, `[start, used)`; the commit walks `[0, used)` from 0 and compares. It cannot be defeated by
construction short of forging a CRC collision: each record's CRC covers its whole span, frame and `size` field
included, so moving bytes between records, splitting one or merging two changes the bytes of at least one record
and the number or the values of the links; and the mix, a CRC of 8 bytes, is a bijection in each of its two inputs
when the other is fixed, so a change that alters exactly one record's CRC always changes the result. A change
missed is one whose record CRCs collide, with probability 2^-32 per group, as for every digest of 3.8. No change
is needed.

**`evhost_open`** fills `report` (may be NULL) and returns the first failure. The sequence is section 9.5.

| Result | When | After |
|---|---|---|
| `EVHOST_ARG` | NULL host or config; NULL `deliver`; a port table with a NULL entry; memory, tables or scratch not 8-aligned; a bad size as above; scratch below the largest `scratch_bytes`; `file_name` above `RAWFILE_MAX_NAME_BYTES` (checked here, so that a `RAWFILE_ARG` from `rawfile_open` always means a group size, R3-10b) | not open |
| `EVHOST_MEMORY` | `memory.size < evhost_memory_bytes(config)` or a table capacity below `evplan_need` | not open |
| `EVHOST_LOCKED` | `lock.acquire(lock_key, EVHOST_LOCK_DEADLINE)` does not return OK: one attempt, no wait; nothing else has been touched, the plan tables included | not open |
| `EVHOST_WIRING` | `evplan_build` in strict mode finds something (`EVPLAN_WIRING` or `EVPLAN_STATE_SHARED`); `report.wiring` says what | not open, lock released |
| `EVHOST_POISONED` | `rawfile_open` gave `RAWFILE_POISONED`: this process's guard, or the poison mark on disk | not open, lock released |
| `EVHOST_GROUP` | the file's `group_max` is above `group_bytes`, or some system's `step_bytes` is above `min(group_bytes, group_max)` | not open, lock released; nothing written but a torn tail, which `rawfile_open` has already cut (bytes never acknowledged) |
| `EVHOST_IO`, `EVHOST_NO_SPACE`, `EVHOST_CORRUPT`, `EVHOST_DAMAGED` | `rawfile_open`, a commit of the OPEN or start group, a cursor read or the free-space reading failed (`report.file` holds the rawfile result; `EVHOST_DAMAGED` for `RAWFILE_DAMAGED`) | not open, lock released, file as rawfile leaves it |
| `EVHOST_CATALOG`, `EVHOST_SYSTEMS` | an OPEN record names a catalog identity that is not a prefix of this build's, or systems that are not this build's first systems (section 8.5) | not open, lock released, file unchanged |
| `EVHOST_LINKS` | IMPORT marks out of order or twice; a begun import with no ended mark (`EVLINK_IMPORT`: a conversion in progress or interrupted); a removed route with undelivered records (`EVLINK_DROPPED`, T518b); a backfill route into a target the last OPEN listed (`report.links` says which) | not open, lock released; nothing written but a torn tail, which `rawfile_open` has already cut (bytes never acknowledged) |
| `EVHOST_SEQUENCE` | a stored record whose `seq` is not its system's next number, whose kind has no entry, or whose payload fails `evcat_layout` | not open, lock released, file unchanged |
| `EVHOST_OUTLET` | `deliver` returned false during redelivery or the start group | not open, lock released; the groups written stay, and inputs pushed during redelivery are dropped with the inbox (a supervisor that restarts at once appends an OPEN group and a start group each time; it should back off, section 9.3) |
| `EVHOST_REFUSALS` | the start group's refusals reached `refusal_limit` | as above |
| `EVHOST_OK` | recovered, OPEN group committed, outlets of the last step group delivered again, start group committed and delivered | open, lock held; inputs pushed during redelivery wait in their inboxes |

`report.records` counts folded records, `report.torn_bytes` the bytes cut, `report.redelivered` the outlets
delivered again, `report.free_bytes` the free space read just before the OPEN group (9.5 step 7), which is also
the reading the push mark uses until the first `evhost_run`. Open does not check the marks: the open sequence is
exempt (ruling M6), and `F` is what it needs.

**The host is open from the OPEN group on** (ruling Q1). Once the OPEN group is committed, `evhost_is_open` is true
and `evhost_push`, `evhost_starts`, `evhost_next_seq`, `evhost_synced_end`, `evhost_selector` and `evhost_state`
work, so a driver can push an unknown-outcome result from inside a redelivery's `deliver`. Such an input waits in
its inbox: the start group takes only `rt.started` steps, so it runs at a later `evhost_run`, after its system's
`rt.started`. `evhost_run` and `evhost_close` inside `deliver` stay `EVHOST_ARG` and a no-op. If the open fails
after that point, the host closes as the table says and the pushed inputs are lost with the inbox; the next open
delivers the same outlets again, so the driver pushes its result again, unless a group of the start had already
committed: then nothing is redelivered (section 9.3, "answers to effects", a stated limit).

**`evhost_set_blobs`** installs the blob window (host.md section 12): `window(context, hash, &bytes)` returns a
read-only window on the blob with that hash, or `NULL`. It is called before `evhost_open`; on an open host it does
nothing, and `evhost_open` keeps what it set (a `static` host starts with none). The host hands the window to its
step engine, which passes on only requests for a hash named in the handled event (section 3.8, decision 16). A
NULL host does nothing.

**`evhost_push`** copies a driver input into the system's inbox with `evinbox_push`: `EVHOST_NOT_OPEN`;
`EVHOST_ARG` (NULL, unknown system, NULL payload with `len > 0`); `EVHOST_NOT_INPUT` (kind not in the system's
`inputs`); `EVHOST_INVALID` (`evcat_layout` or `evcat_values` fails); `EVHOST_FULL` (the inbox holds
`inbox_inputs` entries or has no room for the bytes, or free space was below the push mark `P` at the last
reading; nothing changes); else `EVHOST_OK`. Push returns no sequence number (ruling G1): the input is numbered
when its step starts. A push from inside `deliver` is allowed, during redelivery too.

**`evhost_run`** runs one group (section 9.1): `EVHOST_NOT_OPEN`; `EVHOST_ARG` when called from inside `deliver`;
`EVHOST_LOW_SPACE` when some input or routed record is ready but free space, read with `free_bytes` at the start of
the call, is below the step mark `S` (nothing runs, the host stays open, the caller retries later; a failing
`free_bytes` is `EVHOST_IO` and closes the host); `EVHOST_IDLE` when no step ran; `EVHOST_IO`, `EVHOST_NO_SPACE`
when the commit failed, `EVHOST_DAMAGED` when it found a changed record (`RAWFILE_DAMAGED`) or, with `check_states`,
the area's digest differed (nothing of the group written, the host closes) and `EVHOST_CORRUPT`, `EVHOST_IO` when a
link cursor read failed (the host closes); `EVHOST_OUTLET` when `deliver` returned false (the host closes after the
group is committed); `EVHOST_REFUSALS` when this run reached `refusal_limit` refusals since open (the host closes
after delivering); else `EVHOST_OK`. `ran` (may be NULL) counts steps, records, bytes, refusals and outlets.

**Choices of the merged host (T519b), now the contract** (`lib/rt/evhost/README.md`):

- System numbers in the API, `evhost_input.system`, `evhost_delivery.system` and `report.system`, are system
  indices, 0-based, in the order of `application->systems`; the file stores numbers (index + 1).
- A damaged inbox (`evinbox_peek` false while the inbox holds entries), or a driver input whose step the engine
  cannot run (any `evstep_run` result but done or refused), is `EVHOST_DAMAGED` from `evhost_run`, and the host
  closes. The input is taken from the inbox only after its step ran.
- A routed input the engine cannot take is `EVHOST_CORRUPT`, and the host closes; the routed record stays in the
  file, untaken.
- A driver input and `rt.started` carry the wall clock in microseconds, or unknown time (`INT64_MIN`) when the wall
  clock is not synced, the seconds are outside ±9,223,372,036,853, or the milliseconds are above 999.

**The space figures, `evhost_space_read`** (T519d, merged; ruling W6; the last declarations of the block above).
It copies three figures the host already keeps: `free_bytes`, the host's last reading of `files.free_bytes` (taken
at open, 9.5 step 7, and at the start of every `evhost_run` on an open host outside `deliver`, including runs that
then answer `EVHOST_IDLE` or `EVHOST_LOW_SPACE`); `step_mark`, the mark `S` of 8.7 (`F + group_bytes + 40 +
slack`); and `push_mark`, the mark `P` (`S + reserve_bytes`). The marks are computed once at open from the
configuration; the floor `F` is not reported. It reads no port, so a failing file system port cannot reach it:
a failed reading at the start of `evhost_run` is `EVHOST_IO` there and closes the host, after which this call is
false. It is true on an open host, from the OPEN group on (ruling Q1), so also during redelivery and inside any
`deliver`, where it answers the reading the push path uses at that moment (at open, the one of step 7). It is false,
with `*space` zeroed when `space` is not NULL, for a NULL argument and for a host that is not open: before
`evhost_open`, after a failed open (also one that fails during redelivery or the start group), after
`evhost_close`, and after any result of `evhost_run` that closes the host. It writes only `*space` and changes
nothing in the host. The figures are exactly those the host compares: `evhost_push` answers `EVHOST_FULL` for
space when `free_bytes < push_mark` (after its argument, kind and payload checks, so the answer is the same as
for a full inbox), and `evhost_run` answers `EVHOST_LOW_SPACE` when something is ready and `free_bytes <
step_mark`; with nothing ready it answers `EVHOST_IDLE` whatever the space. A caller that must know whether pushes
are refused for space reads `free_bytes < push_mark` here.

**`evhost_close`** releases the lock and closes the file; it does nothing on a closed host, and nothing when
called from inside `deliver` (a driver stops the host by returning false from `deliver`). After any close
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
#include "lib/rt/evstep/evstep.h"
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
    EVREPLAY_IMPORT,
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
    evstep_blob_fn blobs;
    void *blob_context;
    bool fold_only;
} evreplay_config;

typedef struct {
    evreplay_rc result;
    evwire_report wiring;
    evlink_rc links;
    uint64_t steps;
    uint64_t imported;
    uint64_t unrouted;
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
    bool unrouted_step;
    uint8_t unrouted_reserved[7];
} evreplay;

size_t evreplay_memory_bytes(const evreplay_config *config);
evreplay_rc evreplay_run(evreplay *replay, const evreplay_config *config, evreplay_report *report);
uint64_t evreplay_next_seq(const evreplay *replay, uint16_t system);
uint16_t evreplay_selector(const evreplay *replay, uint16_t system, const char *name);
const void *evreplay_state(const evreplay *replay, uint16_t system, uint16_t selector, uint32_t *bytes);

#endif
```

`evreplay_run` never writes the file: it opens it with `read_only` and its own guard check; a poison mark on disk
does not stop it, because verifying the file is how an operator may clear the mark (section 8.6).

**Memory** (revision 5, sixth edit, from T520): `evreplay_memory_bytes` is `2 × round8(group_bytes + 40) +
(systems + 1) × window_bytes`: the step area (one group and its COMMIT), the walk buffer `rawfile_open` reads
groups into (it cannot share the step area, because a group's steps are re-run while the walk buffer still holds
that group), one model-cursor window per system and one spare window for the refold and the import check. The
caller provides `memory` of at least that size, 8-aligned; the `evreplay` value, the plan tables (at least
`evplan_need`), `scratch` (at least the largest `scratch_bytes`) and `guard`; replay allocates nothing else, and a
`group_bytes` below the file's `group_max` is `EVREPLAY_ARG` (the walk buffer could not hold a group the file
allows). Revision 5 as first written counted one group area only.

Results: `EVREPLAY_SAME` when every step after the imported range re-ran to the stored bytes, apart from the steps
of removed routes that `report.unrouted` counts (below), and every link check held; `EVREPLAY_DIFFERENT` at
the first byte that differs, with the step's system, the `seq` of its input, the file offset of the differing
record and the byte inside it; `EVREPLAY_ORPHAN` when a record that is not an input appears where a step must
start; `EVREPLAY_LINK` when a model cursor check fails (`report.links` says which); `EVREPLAY_IMPORT` for a begun
import with no ended mark, unless `fold_only`; the others as for `evhost_open`. The model routes are those of the
OPEN records, so a route this build removed does not fail an older file: a RECEIVED record delivered by such a
route is still checked by the model cursor, but this build has no route for it, so `evstep_run` would answer
`EVSTEP_NOT_INPUT`; replay folds that record and every record of its stored step, re-runs none of them, and counts
them in `report.unrouted` (10.2 step 4). `EVREPLAY_SAME` with `unrouted` 0 says every step was re-run; with
`unrouted` N it says "same, but N records of removed routes were folded and not re-run". `report.imported` counts
records of the imported range; `report.pending` counts routed records not
yet delivered at the end of the file, over all targets (0 for a file whose host ran to idle). With `fold_only`
it re-runs nothing and checks no delivery: `evlink` runs in recovery mode, so the identities of every OPEN record
and the order of IMPORT marks are still checked (10.2 wins over revision 5's "checks no link"); it folds every
record and leaves the states for a projection (port.md R7).
`blobs` and `blob_context` are the blob window the steps were run with (NULL for none); a step whose handler read a
blob replays the same only with the same window. Like the host, replay zeroes its group area before the first step
and after each group it has compared, so the engine's zero check on entry (3.8) holds. `evreplay_next_seq`,
`evreplay_selector` and `evreplay_state` answer only after a replay that ended `EVREPLAY_SAME` (0, `EVPLAN_NONE`
and NULL otherwise), so no caller reads states of a file that was not judged; with `fold_only` they answer after
the fold, which is `SAME` unless a check of 10.2 step 1 failed.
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
#include "lib/rt/evstep/evstep.h"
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
    const char *system_name;
    const ev_subsystem *subsystem;
    const ev_catalog *foreign;
    const ev_instance *shared;
    uint16_t shared_count;
    const char *module;
    unsigned char *area;
    uint32_t area_bytes;
    void *scratch;
    uint32_t scratch_bytes;
    uint16_t system_number;
} evtest_config;

typedef struct {
    uint16_t kind;
    uint32_t len;
    const void *payload;
    int64_t time_us;
    bool stored;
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

typedef struct {
    unsigned char *journal;
    uint32_t journal_bytes;
    uint32_t step_bytes;
    const ev_kind_ref *inputs;
    uint16_t input_count;
    evstep_blob_fn blobs;
    void *blob_context;
} evtest_kit_config;

typedef struct {
    ev_refusal reason;
    uint16_t instance;
    uint16_t kind;
    uint16_t emit_kind;
    uint64_t at_seq;
    const char *module;
} evtest_refusal_info;

typedef struct {
    uint16_t kind;
    uint32_t len;
    const void *payload;
} evtest_expect;

typedef struct {
    evtest bench;
    evtest_kit_config extra;
    uint32_t journal_used;
    evtest_refusal_info refusal;
    bool spoiled;
    uint32_t delivered_crc;
    uint32_t delivered_len;
    uint16_t delivered_kind;
    uint8_t delivered_reserved[6];
} evtest_kit;

evtest_rc evtest_kit_open(evtest_kit *kit, const evtest_config *config, const evtest_kit_config *extra,
                          evwire_report *report);
evtest_rc evtest_kit_fold(evtest_kit *kit, const evtest_event *event);
evtest_rc evtest_kit_preset(evtest_kit *kit, const char *selector, const void *bytes, uint32_t len);
evtest_rc evtest_kit_deliver(evtest_kit *kit, const evtest_event *event);
evtest_rc evtest_kit_step(evtest_kit *kit, const evtest_event *event);
evtest_rc evtest_kit_fold_outputs(evtest_kit *kit);
evtest_rc evtest_kit_refold(evtest_kit *kit);
evtest_refusal_info evtest_kit_refusal(const evtest_kit *kit);
bool evtest_kit_spoiled(const evtest_kit *kit);
bool evtest_output_is(const evtest *bench, uint32_t index, const evtest_expect *expected);
bool evtest_only_output(const evtest *bench, const evtest_expect *expected);
evtest_rc evtest_kit_start(evtest_kit *kit, uint64_t starts, int64_t time_us);
evtest_rc evtest_kit_fold_delivery(evtest_kit *kit, const evtest_event *event);
bool evtest_outputs_caused_by(const evtest *bench, uint64_t cause, int64_t time_us);

#endif
```

The bench builds, inside itself, an application with one system named `system_name` (the name of the system the
subsystem belongs to; NULL is `EVTEST_ARG`) that holds `subsystem` (all its
instances, with the state objects the test declared), `foreign` and `shared`, and plans it in `EVWIRE_BENCH`
mode, which runs the cycle check of section 3.6. A subsystem larger than the bench tables is `EVTEST_MEMORY`.
`evtest_fold` checks layout and values (layout only when the event is marked `stored`, as recovery does), gives the
event the next `seq` and folds it into every fold row of its kind. `evtest_deliver` checks the event the same way
(`EVTEST_UNKNOWN_KIND`, `EVTEST_INVALID`), requires that the instance named
`module` handles it (`EVTEST_NOT_HANDLED`), gives it the next `seq`, drops the previous outputs (zeroing their
bytes, so the engine's zero check on entry holds, 3.8) and calls the
handler once through `evstep_call` with `check_states` set; it folds nothing. Then it re-parses every output with
`rawfile_parse`, `evcat_layout` and `evcat_values`; any failure is `EVTEST_OUTPUT` (a runtime defect, never a module
one). Outputs keep their order; `evtest_output` copies the head into `*head` and sets `*payload`, or returns false
past the count. A test declares the bench `static` (R15): it is about 40 KB. `stored` is how a test and a fuzz
target feed a fold or a handler an out-of-range value that only a stored, routed or imported record can carry
(decision 47).

**The kit** (T521b, merged; ruling T6 accepted it as additive). The block above is the merged header: 3.12 as
first merged, plus the include of `evstep.h` (for `evstep_blob_fn`) and everything after `evtest_next_seq`. The
kit, `evtest_kit`, wraps an unchanged `evtest` and adds what a host does around a handler. Its implementer's
choices, each checked against the merged code and `lib/rt/evtest/README.md`, are in the table:

| Declaration | Semantics |
|---|---|
| `evtest_kit_config` | `journal` (8-aligned, `journal_bytes` long, or NULL and 0): where the kit keeps a copy of every fold and preset, so it can refold; no journal is a journal of capacity 0. `inputs`: kinds the kit's system declares as driver inputs, so `evtest_kit_step` can run them (NULL and 0 for none). `step_bytes`: the system's step budget for `evtest_kit_step` (0: the area, at most `EV_MAX_STEP_BYTES`). `blobs`, `blob_context`: the blob window handed to the engine on every delivery and step (NULL: none, as today) |
| `evtest_kit_open` | `evtest_open` with the same config and the same results, then the extras: the kit's system also declares `inputs` and `step_bytes` (wiring in `EVWIRE_BENCH` mode as today; an input kind without an entry is `EVTEST_WIRING` with `EVWIRE_UNKNOWN_KIND`, another entry `EVWIRE_ENTRY_MISMATCH`, a runtime kind `EVWIRE_RUNTIME_KIND`, more than 256 `EVWIRE_TOO_MANY`); `journal_used` 0, `spoiled` false. `EVTEST_ARG` for a NULL `extra`, a journal not 8-aligned, or `journal_bytes` above 0 with a NULL `journal` |
| `evtest_kit_fold` | `evtest_fold` with the same checks and results, then appends the event to the journal. A journal too small for it, or none, is `EVTEST_MEMORY`: nothing folded, no number taken |
| `evtest_kit_preset` | copies `len` bytes into the named selector's state (`len` must equal the selector's size, else `EVTEST_ARG`; an unknown selector `EVTEST_ARG`) and journals it, so that refolds reapply it in order. It stands for "a stored record made the state this", for values no fold reaches in a test's time (a count at `UINT32_MAX`) |
| `evtest_kit_deliver` | `evtest_deliver` with the same checks and results, with the blob window. On `EVTEST_REFUSED` it fills `refusal` from the engine's `evstep_result` (reason, the instance and its module name, the kind, the emit kind, `at_seq`), then refolds: every state is reset to its initial content or zeroes and the journal is folded again in order, so a handler's illegal write is undone; with no journal the kit is marked `spoiled` instead |
| `evtest_kit_step` | runs `evstep_run` on the kit's system with the event as a driver input (`check_states` set, the blob window, `stored` as given): every handling instance of the subsystem is called in plan order, every record is folded as it is reached, and the cascade runs breadth first, as in a host. The event's kind must be one of `inputs` (else `EVTEST_NOT_HANDLED`), so `rt.started`, which no system declares as an input, cannot be stepped. The step needs `step_bytes` of journal room before it runs (else `EVTEST_MEMORY`, nothing runs), as a host does not start a step below its step mark. Afterwards the input record is removed from the area and the step's other records are moved to offset 0, so `evtest_output_count` and `evtest_output` on `&kit->bench` index the step's records after the input, a refusal record included. `EVTEST_OK` for a completed step (the input and every output journaled, since the engine folded them); `EVTEST_REFUSED` for a refused one, `refusal` filled from the `rt.step_refused` record, then the refold of `evtest_kit_deliver`, after which the input and the refusal record are folded and journaled as a host's recovery would; `EVTEST_INVALID` and `EVTEST_UNKNOWN_KIND` as for a delivery |
| `evtest_kit_fold_outputs` | folds the outputs of the last `evtest_kit_deliver` into every fold row of their kinds, in order, journaled, as the host folds a step's records; their `seq` and `cause` are those the delivery gave. When the first output's `seq` is already in the journal (after a step, or a second call) it does nothing; after a refusal it is `EVTEST_ARG`; without room for every output `EVTEST_MEMORY`, none folded. It never folds the delivered input (T521c) |
| `evtest_kit_refold` | resets every state (initial content or zeroes) and folds the journal again, after reading it all back; `EVTEST_OK`, or `EVTEST_ARG` without a journal or for one that does not read back (nothing changed); `evtest_next_seq` is not changed. A test may compare a state before and after to prove the module's folds are a function of the records alone |
| `evtest_kit_refusal` | the last refusal; every kit call clears it first unless the kit is spoiled, so after a call that was not refused it is `EV_REFUSED_NONE`, `EV_NO_INSTANCE`, `EV_NO_KIND` twice, `at_seq` 0, `module` NULL |
| `evtest_kit_spoiled` | true after any refusal with no journal (no journal means capacity 0, so nothing can be refolded), or a refusal whose refold finds a journal that does not read back; every later kit call that returns a result is then `EVTEST_ARG` until `evtest_kit_open`, and `evtest_kit_refusal` keeps the refusal that spoiled it |
| `evtest_output_is` | true when output `index` exists and has `expected->kind`, `len` and payload bytes |
| `evtest_only_output` | true when there is exactly one output and it is as `expected` |

**The journal entry** is 8-aligned: `{u16 kind, u16 selector, u32 len, i64 time_us, u8 stored, u8[7] 0, u64 seq, u64
cause, payload, zeroes to 8}`, 40 bytes plus the payload rounded to 8. A record keeps its own `seq` and `cause`
(selector 0), because a fold may depend on them and a refold must rebuild that state; a preset has kind `EV_NO_KIND`,
the selector's number, `len` its size and zero time, flag, `seq` and `cause`. Revision 5's 24-byte entry without `seq`
and `cause` could not do that. Folds and deliveries made directly on `&kit->bench` with the bench functions still work
but are not journaled, so a refold leaves them out; reads are always fine. The kit adds about 100 bytes to the bench's
48,320; it is declared `static`, as the bench is. A reader of the journal caps an event entry's `len` at
`EV_MAX_PAYLOAD_BYTES` and a preset's at `EV_MAX_STATE_BYTES` (after T521e, below).

**What the kit is for.** It gives a module test capabilities the bench lacks (refold after an illegal write, the
refusal's instance and kinds, the blob window, a whole step with every handler and the cascade, presets of state
no fold reaches in a test's time, the outputs folded as a host folds them); it is not a line saver. Rewriting the
three demo kits on it took their test support from 224 to 209, 80 to 73 and 174 to 155 lines, 7 to 19 lines per
module and not the 40 lines per test file revision 5 estimated, which counted the helpers each kit has once.

**Three gaps, closed by T521c (merged)**: the last three declarations of the block, and the four `delivered_` fields
at the end of `evtest_kit`. Ported modules need them: ruling V1 makes every module that waits for a driver's answer
handle `rt.started`, and a reply from another system arrives as a routed input.

| Gap | Decision |
|---|---|
| no way to step `rt.started` | `evtest_kit_start` is what a restart does to the kit's system: it refolds every state from the journal, as recovery does from the file, then runs one `rt.started` step with payload `{starts}` and the given time, exactly as `evtest_kit_step` runs a step (every handler, the cascade, every record folded and journaled, outputs at offset 0, a refusal refolded). Results as `evtest_kit_step`; `EVTEST_MEMORY` without journal room for `step_bytes`; `EVTEST_ARG` for `starts` 0. This is how a module proves 4.8 item 9's `a_wait_open_at_a_restart_is_settled` |
| no way to step a routed input as a host would | no new call: list the routed kind in `inputs` and step it with `stored` true and the origin's `time_us`. A module cannot tell that step from the host's step of the RECEIVED record: its view, head, payload, `stored` and time are the same, and the origin is not visible to handlers or folds; only the record's frame in the file differs, which a module never reads. T521c proves it with a test against a host step of a two-system twin |
| `fold_outputs` never folds the delivered input | `evtest_kit_fold_delivery` folds what a host step folds after the one handler ran: the delivered input (given again by the caller, with the `seq` and time the delivery gave it, checked to be the last delivery's: the same kind, length and payload CRC-32C, else `EVTEST_ARG`), then every output, in order, journaled. `EVTEST_ARG` after a refused delivery, or when the input is already journaled; `EVTEST_MEMORY` without room for all, nothing folded. `fold_outputs` keeps its meaning |
| reading an output's `seq`, `cause` and time by hand | `evtest_outputs_caused_by` is true when there is at least one output and every output has `cause` equal to `cause`, `time_us` equal to `time_us`, and `seq` numbered `cause + 1` onward in order, which is the numbering of a delivery (3.12, "Deliver in detail" of the README). After a step it is false whenever the cascade made a record caused by another output, so a step test reads heads with `evtest_output` |

The four `delivered_` fields hold the last delivery's kind, length and payload CRC for `evtest_kit_fold_delivery`'s
check; they are appended, so every earlier member keeps its offset (as ruling W4 did for `evlink`). T521c's tests
(`lib/rt/evtest/README.md` lists them; `tests/evtest_kit_host_test.c` runs a real host beside the kit): a start
after a fold of a pending request settles it (a fixture module that waits); `starts` 0; a start that refuses; a
start without journal room; the routed-input equivalence against a host twin; a delivery folded whole with its input
and outputs, the state equal to a host step's; the wrong input given back; a second fold of the delivery;
`evtest_outputs_caused_by` true after a delivery with three outputs, false for a wrong cause, a wrong time, no
output, and after a cascading step; every merged kit and module test unchanged.

**The system number, T521d (merged; ruling AA3).** `evtest_config.system_number`, the last member of the block
above, is the number `ev_view_system` answers in every handler of the bench and the kit: 0 means 1, as before; 1 to
`EV_MAX_SYSTEMS` is that number; above is `EVTEST_ARG` from `evtest_open` and `evtest_kit_open`. The bench writes it
into the system field of every instance view it builds, and a reset or refold keeps it. Record frames inside the
bench still carry system 1 (no module reads a frame), and the bench's application still holds one system at index
0. So a module that puts its system number into an event can be tested as any system, and the routed-input
equivalence holds for every system, not only the first: `tests/evtest_system_number_test.c`
(`default_system_number_is_one`, `a_bench_of_system_three_sees_three`, `a_kit_of_system_two_sees_two_after_a_refold`,
`system_number_past_the_cap_is_arg`, `system_number_does_not_depend_on_the_system_name`) and, against a real host,
`roll_as_the_second_system_announces_two_as_the_host_does` and `a_routed_input_steps_as_the_host_steps_it_in_system_two`
in `tests/evtest_kit_host_test.c`.

**A preset larger than an event, T521e (proposed; ruling AL4).** As merged, `evtest_kit_preset` journals a selector
of any size (a selector may be as large as its instance's state, up to `EV_MAX_STATE_BYTES`; `lib/mod/endpoints`'
table is 552,120 bytes), but the journal's reader, `evtest_journal_entry_at` in `src/evtest_journal.c`, refuses
every entry whose `len` is above `EV_MAX_PAYLOAD_BYTES` (65,488), the cap of an event's payload. A preset above it is
written and applied, and then never read back:

- `evtest_kit_refold` answers `EVTEST_ARG` and changes nothing (the finding of T553's implementer);
- `evtest_kit_start` answers `EVTEST_ARG` before its step (it refolds first), and a refused `evtest_kit_deliver` or
  `evtest_kit_step` cannot refold, so the kit is spoiled;
- silently, `evtest_journal_has_seq` ends its walk at that entry, so the records journaled after it are not found:
  `evtest_kit_fold_outputs` after a step folds the step's outputs a second time, and `evtest_kit_fold_delivery`
  accepts a delivery that is already journaled.

The cap is right for an event entry and wrong for a preset, which stands for a selector's state, whose size the plan
fixes. The interim rule of AL4 (build a large state by folding records) stays possible but is no substitute: a value
no fold reaches in a test's time is what a preset is for (3.12, the `evtest_kit_preset` row), and a full table is
such a value. So the bench is fixed, not limited. **The fix:** `evtest_journal_entry_at` caps an entry by its kind:
an event entry (any kind other than `EVTEST_PRESET_KIND`) at `EV_MAX_PAYLOAD_BYTES`, as now; a preset entry at
`EV_MAX_STATE_BYTES`, and `preset_holds` still requires its `len` to equal its selector's size. One condition in one
function; no header change (the entry's `len` is `u32`, and `evtest_journal_need` already computes in 64 bits). A test
that presets a large selector gives the kit a journal that holds it (40 bytes plus the selector rounded to 8), in
static storage. Tests, on a test-only fixture whose module has one selector of 131,072 bytes, a fold of one small
kind into it and a handler that emits that kind (`tests/large_fixture.c`, `tests/large_fixture.h`), in
`tests/evtest_kit_large_preset_test.c`:

- `a_preset_larger_than_an_event_refolds` (preset a pattern, fold one record, refold: `EVTEST_OK`, the state equals
  the pattern with that fold applied, byte for byte);
- `a_refused_delivery_after_a_large_preset_refolds_and_is_not_spoiled` (a refusing delivery after the preset:
  `EVTEST_REFUSED`, `evtest_kit_spoiled` false, the state equals the preset);
- `outputs_after_a_large_preset_are_folded_once` (a step after the preset, then `evtest_kit_fold_outputs`: `EVTEST_OK`
  and nothing folded again; a delivery after the preset folded with `evtest_kit_fold_delivery`, then the same call
  again: `EVTEST_ARG`);
- `a_preset_entry_past_the_state_cap_does_not_read_back` and
  `an_event_entry_past_the_payload_cap_still_does_not_read_back` (a journal edited by the test: refold `EVTEST_ARG`,
  nothing changed);
- `a_start_after_a_large_preset_steps` (`evtest_kit_start` after the preset: `EVTEST_OK`, the state the preset);
- every merged kit test unchanged.

### 3.13 `lib/rt/evinbox/evinbox.h`

Split out of `evhost` in revision 4 (ruling Q4); the section is added at the end so that the numbers of 3.1 to 3.12,
which other designs cite, stay as they were.

```c
#ifndef LIB_RT_EVINBOX_EVINBOX_H
#define LIB_RT_EVINBOX_EVINBOX_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evplan/evplan.h"

typedef enum { EVINBOX_OK = 0, EVINBOX_ARG, EVINBOX_NOT_INPUT, EVINBOX_INVALID, EVINBOX_FULL } evinbox_rc;

typedef struct {
    uint16_t kind;
    uint32_t len;
    const unsigned char *payload;
} evinbox_entry;

typedef struct {
    const evplan *plan;
    uint16_t system;
    unsigned char *bytes;
    uint32_t cap;
    uint32_t first;
    uint32_t end;
    uint32_t entries;
    uint32_t max_entries;
    bool inbox_next;
} evinbox;

bool evinbox_init(evinbox *inbox, const evplan *plan, uint16_t system, unsigned char *bytes);
evinbox_rc evinbox_push(evinbox *inbox, const evinbox_entry *entry);
bool evinbox_peek(const evinbox *inbox, evinbox_entry *entry);
void evinbox_take(evinbox *inbox);
void evinbox_link_taken(evinbox *inbox);
bool evinbox_first(const evinbox *inbox, bool link_ready);
uint32_t evinbox_count(const evinbox *inbox);
void evinbox_clear(evinbox *inbox);
bool evinbox_sound(const evinbox *inbox);

#endif
```

| Function | Contract |
|---|---|
| `evinbox_init` | an empty inbox of system `system` over `bytes`, which holds the system's `inbox_bytes` (rounded to 8) and is 8-aligned; `max_entries` is the system's `inbox_inputs`; `inbox_next` true. False for NULL pointers, an unbuilt plan, an unknown system or unaligned bytes |
| `evinbox_push` | `EVINBOX_ARG` for NULL, or a NULL payload with `len > 0`; `EVINBOX_NOT_INPUT` when `kind` is not a declared input of the system (`rt.started` is not pushed); `EVINBOX_INVALID` when `evcat_layout` or `evcat_values` fails; `EVINBOX_FULL` when the inbox holds `max_entries` entries or the entry does not fit; else it copies the entry in and returns `EVINBOX_OK`. Nothing changes on a failure |
| entry format | `{u16 kind, u16 0, u32 len, payload, zero padding to 8}`. An entry never wraps: when the space left at the end is too small it is skipped and the entry starts at 0; a push that does not fit, skip included, is `EVINBOX_FULL` |
| `evinbox_peek` | the oldest entry, its payload in the inbox and valid until the next take or push; false when empty, and false when the stored entry is damaged (a kind of 0, a non-zero reserved field, a `len` above `EV_MAX_PAYLOAD_BYTES`, an entry that runs past `end` or `cap`), the output untouched (as merged) |
| `evinbox_take` | drops the oldest entry and zeroes its bytes; `inbox_next` becomes false. When the oldest entry is damaged it drops the whole inbox as `evinbox_clear` does, so damaged storage is never read past its bounds (as merged) |
| `evinbox_link_taken` | the system took a routed record: `inbox_next` becomes true |
| `evinbox_first` | true when the next step of the system takes the inbox: the inbox has an entry and either `link_ready` is false or `inbox_next` is true. This is the alternation of 9.1 (ruling M7); after `evinbox_init` and `evinbox_clear` the inbox comes first |
| `evinbox_count` | the number of entries |
| `evinbox_clear` | drops every entry, zeroes the used bytes, `inbox_next` true; the host calls it at close |

The module does no I/O and reads no clock. The host keeps one `evinbox` per system in `evhost.inboxes`, checks the
push mark before it calls `evinbox_push`, and asks `evinbox_first` at each turn. The merged module also refuses a
push into an inbox whose fields are unsound (`EVINBOX_ARG`: `cap`, `first` or `end` not multiples of 8 or past
`cap`, `entries` above `max_entries`) and checks every length and offset it reads back before use.

**Known limits** (`decisions.md`, found by the implementer of `lib/rt/evinbox`; stated here, nothing in this
section changes what T519b builds):

- *Damaged inbox storage.* The inbox lives in the host's memory, so damage means a stray write of the process. A
  damaged oldest entry makes `evinbox_peek` false while `evinbox_count` is not 0, and `evinbox_take` then drops
  every waiting input. Consequence: the inputs queued at that moment are lost, and none of them was stored. A host
  that takes regardless loses them silently; the merged host (T519b) treats a false peek with inputs waiting as
  damage: `EVHOST_DAMAGED`, the host closes (3.10). T519c adds `evinbox_sound`, which also covers damaged fields (an
  `entries` that reads 0 hides everything behind it).
- *An input taken whose step cannot be written.* The host takes the input from the inbox once its step has run; when
  the group holding that step then fails to commit (`EVHOST_IO`, `EVHOST_NO_SPACE`, `EVHOST_DAMAGED`), the host
  stops and the input cannot be put back. It is lost together with every input still queued, since the inbox is
  memory and is cleared at close. `EVHOST_OK` from a push means queued, not stored; an input is durable only once
  its step's group is committed, and its effect is known only from an outlet. What an operator sees: the host stops
  with the failure; after a reopen, an input whose outlet never arrived must be pushed again by its driver, which is
  what section 11's crash test does for every ask without a delivered answer whose request is not taken (forwarded
  or answered, 4.6).

### 3.14 `lib/rt/evreach/evreach.h`

Split out of `evwire` in revision 4 (ruling Q4): findings 17 to 22 of section 7.1 (16 to 21 before revision 5),
which follow reads, routes and consumers across subsystems and systems.

```c
#ifndef LIB_RT_EVREACH_EVREACH_H
#define LIB_RT_EVREACH_EVREACH_H

#include "lib/rt/evwire/evwire.h"

evwire_finding evreach_check(const evwire_args *args, evwire_report *report);

#endif
```

`evreach_check` runs `evwire_check` in the same mode first and, when that returns a finding, returns the same
finding with the same report and walks nothing (the merged implementation, T515b; revision 4 left this open). It
then runs findings 17 to 22 in order, returning the first, with `report` written as `evwire_check`
writes it. In `EVWIRE_BENCH` mode it skips the strict-only findings 21 and 22. It uses `evwire_kind_entry`,
`evwire_instance` and `evwire_slot_kind`, and no memory beyond its own frame. Its other choices, now the contract:
a read resolves in the reader's own subsystem first, then among the system-scope selectors, and a system-scope
reader resolves among the system-scope selectors only (reading a subsystem's selector is finding 18); finding 20
names the end at fault in `system` (`from`, else `into`; `from` for equal ends and for a repeated route). Finding
20's clauses on the kinds and the entry cannot fire through this header, because `evwire_check` has already
passed findings 11, 12, 13 and 15 for every route in range; they are kept so that the check holds on its own if
its internal functions are ever called without `evwire_check`, and no test is required to reach them.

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
    {.name = "counter", .scalar = EV_U32, .offset = offsetof(counts_refused, counter), .count = 1},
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
`roll.present`, appended because catalogs only grow. `counts.refused.counter` has no range: a refusal echoes the
counter it was given, and a stored or routed `counts.add` may carry any value (decision 47); in revision 2 it was
`1..1000`, and dropping a bound is a widening.

`counts.lock` (the real hashes of the layouts above):

```
lock 1 tally.counts 1
0 counts.add 2cca27c1b8aa38ee28f27620054b4b0fbb27c54a9b70ae602ff518bf1bbe0e63
range field counter 1 1000
range field amount -1000 1000
range field label_bytes 0 32
1 counts.added 4f24554a1848cdacdcfcf3ed3da2e693c142ae5d0ffad3a0a5a30ce851e256f2
range field total -5000 5000
range field counter 1 64
2 counts.refused 4a8d03e211073fe79c8654829e5d1e141906da60edbd21375c797a50058659a3
range field reason 1 2
3 roll.present 991fd5d5d7e8c2538a64043aa4260277f9ed2c8c0e18076e7238834edbfcda83
range field system 1 16
range field label_bytes 0 32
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

c_test(
    name = "counts_rows_test",
    srcs = ["tests/counts_rows_test.c"],
    deps = [":catalog", "//lib/mod/roll/catalog:catalog", "//lib/rt/evcat:evcat"],
)

c_test(
    name = "counts_payload_test",
    srcs = ["tests/counts_payload_test.c"],
    deps = [":catalog", "//lib/rt/evcat:evcat"],
)

c_test(
    name = "counts_catalog_test",
    srcs = ["tests/counts_catalog_test.c"],
    deps = [":catalog", ":counts_lock", "//lib/mod/roll/catalog:catalog", "//lib/rt/evcat:evcat"],
)
```

The merged catalog has three more tests beside the lock test: `counts_catalog_test` (name, scope, kind numbers, kind
to entry, the lock's lines, hashes, head and ranges), `counts_rows_test` (every row against its struct, entry
attributes, offsets, largest payloads) and `counts_payload_test` (every range at its edge and one past, lengths,
tails and reserved bytes). Every catalog of a system has the same four.

`tests/counts_lock_test.c`:

```c
#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"
#include "systems/demo_tally/counts/catalog/counts_lock.h"

static void t_counts_catalog_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&counts_catalog, &report), EVCAT_OK);
}

static void t_counts_lock_matches_catalog(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&counts_catalog, counts_lock, counts_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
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
| `tests/counter_edges_test.c`, `tests/counter_output_test.c`, `tests/counter_fold_test.c` | author | no |
| `tests/counter_bench.h`, `tests/counter_bench.c` | author: the module's test kit (section 3.12, the kit) | no |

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
    int64_t held;
    (void)head;
    if (totals == NULL) return;
    if (event->counter == 0u || event->counter > COUNTS_COUNTERS) {
        refuse(out, event, COUNTS_REFUSED_UNKNOWN);
        return;
    }
    held = totals->total[event->counter - 1u];
    if (!total_fits(held) || !total_fits(held + event->amount)) {
        refuse(out, event, COUNTS_REFUSED_FULL);
        return;
    }
    confirm(out, event, held + event->amount);
}
```

The handler checks `counter` against both ends of `total[]` itself, although the range of `counts.add.counter` is
`1..1000`: `counter` is an index, and a value used as an index, a size or a count is bounds-checked in code
(decision 47). Ranges protect new input, not memory. A driver input is value-checked at push and an emitted record
when it is sealed, but a routed record is delivered with `stored` set (layout only), and a record of an imported
range or one written under an older, wider range reaches handlers and folds the same way. The same holds for
arithmetic (ruling T1): a value read from state was put there by a fold, and a fold applies stored records, so the
held total is any `int64_t` (a stored `counts.added` may carry `INT64_MAX`) and adding to it unchecked is a signed
overflow. The handler therefore checks the held total with `total_fits` before it adds; a held total within the
limit plus any `int32_t` amount cannot overflow, and `total_fits` bounds the result. A counter whose held total is
outside the limit refuses every addition as full. Reserved bytes need no check: the layout check runs on every
record.

`src/counter_fold.c`:

```c
#include "systems/demo_tally/counts/counter/src/counter_glue.h"

void counter_totals_on_added(counter_totals *state, const ev_head *head, const counts_added *event) {
    (void)head;
    if (event->counter == 0u || event->counter > COUNTS_COUNTERS) return;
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

c_library(
    name = "bench",
    srcs = ["tests/counter_bench.c"],
    headers = ["tests/counter_bench.h"],
    exported_deps = [":counter", "//lib/rt/evtest:evtest", "//systems/demo_tally/counts/catalog:catalog"],
)

c_test(
    name = "counter_test",
    srcs = ["tests/counter_test.c"],
    deps = [":bench", "//lib/rt/evtest:evtest"],
)

c_test(
    name = "counter_edges_test",
    srcs = ["tests/counter_edges_test.c"],
    deps = [":bench", "//lib/rt/evtest:evtest"],
)

c_test(
    name = "counter_output_test",
    srcs = ["tests/counter_output_test.c"],
    deps = [":bench", "//lib/rt/evtest:evtest"],
)

c_test(
    name = "counter_fold_test",
    srcs = ["tests/counter_fold_test.c"],
    deps = [":bench", "//lib/rt/evtest:evtest"],
)

c_fuzz(
    name = "counter_fuzz",
    srcs = ["tests/counter_fuzz.c"],
    deps = [":bench", "//lib/rt/evtest:evtest"],
)
```

### 4.3 The test: `tests/counter_test.c`

The tests run on the module's kit `tests/counter_bench.c`, written on the bench kit of 3.12 (T521b rewrote it
there). The kit, its area, its journal and the state object are `static`: the sealed `-Wframe-larger-than=512`
applies to tests too.

`tests/counter_bench.c`:

```c
#include <stdbool.h>
#include <stdint.h>

#include "systems/demo_tally/counts/counter/tests/counter_bench.h"

enum { BENCH_AREA_BYTES = 4096, BENCH_JOURNAL_BYTES = 65536 };

static _Alignas(8) unsigned char bench_area[BENCH_AREA_BYTES];
static counter_state bench_counter_state;
static _Alignas(8) unsigned char bench_journal[BENCH_JOURNAL_BYTES];
static evtest_kit kit;

static const ev_instance bench_instances[] = {
    {.module = &counter_module, .state = &bench_counter_state, .state_bytes = sizeof bench_counter_state},
};

static const ev_subsystem bench_subsystem = {
    .name = "counts", .catalog = &counts_catalog, .instances = bench_instances, .instance_count = 1};

bool counter_bench_open(void) {
    evtest_config config = {.system_name = "demo_tally", .subsystem = &bench_subsystem, .module = "counts.counter",
                            .area = bench_area, .area_bytes = sizeof bench_area};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

evtest *counter_bench_get(void) {
    return &kit.bench;
}

const counter_totals *counter_bench_totals(void) {
    return evtest_state(&kit.bench, "counts.totals", NULL);
}

evtest_rc counter_bench_deliver(uint16_t kind, const void *bytes, uint32_t length, bool stored) {
    evtest_event event = {.kind = kind, .len = length, .payload = bytes, .time_us = 1000, .stored = stored};
    return evtest_kit_deliver(&kit, &event);
}

evtest_rc counter_bench_fold(uint16_t kind, const void *bytes, uint32_t length, bool stored) {
    evtest_event event = {.kind = kind, .len = length, .payload = bytes, .time_us = 900, .stored = stored};
    return evtest_kit_fold(&kit, &event);
}

evtest_rc counter_bench_add(uint32_t counter, int32_t amount, bool stored) {
    counts_add add = {.ticket = 7, .counter = counter, .amount = amount};
    return counter_bench_deliver(COUNTS_ADD, &add, sizeof add, stored);
}

evtest_rc counter_bench_added(uint32_t counter, int64_t total, bool stored) {
    counts_added added = {.ticket = 3, .total = total, .counter = counter};
    return counter_bench_fold(COUNTS_ADDED, &added, sizeof added, stored);
}

```

`tests/counter_test.c`:

```c
#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/demo_tally/counts/counter/tests/counter_bench.h"

static void t_add_to_empty_counter_confirms_amount(ctest_t *test) {
    counts_added expected = {.ticket = 7, .total = 25, .counter = 3};
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_add(3, 25, false), EVTEST_OK);
    CHECK(test, evtest_only_output(counter_bench_get(), &(evtest_expect){COUNTS_ADDED, sizeof expected, &expected}));
}

static void t_add_builds_on_folded_total(ctest_t *test) {
    counts_added expected = {.ticket = 7, .total = 15, .counter = 3};
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_added(3, 40, false), EVTEST_OK);
    CHECK_EQ_I64(test, counter_bench_add(3, -25, false), EVTEST_OK);
    CHECK(test, evtest_only_output(counter_bench_get(), &(evtest_expect){COUNTS_ADDED, sizeof expected, &expected}));
}

static void t_add_to_counter_past_64_is_refused_unknown(ctest_t *test) {
    counts_refused expected = {.ticket = 7, .counter = 65, .reason = COUNTS_REFUSED_UNKNOWN};
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_add(65, 1, false), EVTEST_OK);
    CHECK(test, evtest_only_output(counter_bench_get(), &(evtest_expect){COUNTS_REFUSED, sizeof expected, &expected}));
}

static void t_add_past_total_limit_is_refused_full(ctest_t *test) {
    counts_refused expected = {.ticket = 7, .counter = 2, .reason = COUNTS_REFUSED_FULL};
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_added(2, COUNTS_TOTAL_LIMIT, false), EVTEST_OK);
    CHECK_EQ_I64(test, counter_bench_add(2, 1, false), EVTEST_OK);
    CHECK(test, evtest_only_output(counter_bench_get(), &(evtest_expect){COUNTS_REFUSED, sizeof expected, &expected}));
}

static void t_folded_added_sets_total(ctest_t *test) {
    uint32_t bytes = 0;
    const counter_totals *totals;
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_added(5, -12, false), EVTEST_OK);
    totals = evtest_state(counter_bench_get(), "counts.totals", &bytes);
    CHECK(test, totals != NULL && bytes == sizeof(counter_totals));
    if (totals == NULL) return;
    CHECK_EQ_I64(test, totals->total[4], -12);
    CHECK_EQ_U64(test, totals->changes, 1);
}

static void t_add_with_counter_zero_is_invalid(ctest_t *test) {
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_add(0, 1, false), EVTEST_INVALID);
}

static void t_stored_add_with_counter_zero_is_refused_unknown(ctest_t *test) {
    counts_refused expected = {.ticket = 7, .counter = 0, .reason = COUNTS_REFUSED_UNKNOWN};
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_add(0, 1, true), EVTEST_OK);
    CHECK(test, evtest_only_output(counter_bench_get(), &(evtest_expect){COUNTS_REFUSED, sizeof expected, &expected}));
}

static void t_stored_added_past_64_changes_nothing(ctest_t *test) {
    uint32_t bytes = 0;
    const counter_totals *totals;
    CHECK(test, counter_bench_open());
    CHECK_EQ_I64(test, counter_bench_added(500, 7, true), EVTEST_OK);
    totals = evtest_state(counter_bench_get(), "counts.totals", &bytes);
    CHECK(test, totals != NULL);
    if (totals == NULL) return;
    CHECK_EQ_U64(test, totals->changes, 0);
}

CTEST_SUITE("counter",
            {"add_to_empty_counter_confirms_amount", t_add_to_empty_counter_confirms_amount},
            {"add_builds_on_folded_total", t_add_builds_on_folded_total},
            {"add_to_counter_past_64_is_refused_unknown", t_add_to_counter_past_64_is_refused_unknown},
            {"add_past_total_limit_is_refused_full", t_add_past_total_limit_is_refused_full},
            {"folded_added_sets_total", t_folded_added_sets_total},
            {"add_with_counter_zero_is_invalid", t_add_with_counter_zero_is_invalid},
            {"stored_add_with_counter_zero_is_refused_unknown", t_stored_add_with_counter_zero_is_refused_unknown},
            {"stored_added_past_64_changes_nothing", t_stored_added_past_64_changes_nothing})
```

`evtest_kit_open` rebuilds the plan, which copies initial content or zeroes `bench_counter_state`, and empties
the journal, so every test starts from an empty state.

The merged module has three more test files on the same kit (`counter_bench_open`, `_get`, `_totals`, `_deliver`,
`_fold`, `_add`, `_added`; the `bench` library in `BUCK`, on which `counter_test` now depends too):

| File | Covers | Names a later module copies |
|---|---|---|
| `counter_edges_test.c` | every counter, amount and total edge; refusals; `stored`; adds to a stored total past the limit (ruling T1) | `add_to_a_stored_total_past_the_limit_is_refused_full` (stored totals `INT64_MAX`, `INT64_MIN`, one past each limit, each with a lowering and a raising amount), `stored_folded_total_past_the_limit_refuses_a_lowering_add`, `stored_extreme_amounts_are_refused_full`, `add_reads_only_its_own_counter` |
| `counter_output_test.c` | output bytes pinned, head fields (`cause`, `time_us`), tails, unhandled kinds, no state change by a delivery | `added_bytes_are_pinned_exactly`, `a_delivery_changes_no_state`, `a_short_or_dirty_add_is_invalid_even_stored`, `the_module_handles_nothing_but_add` |
| `counter_fold_test.c` | the fold from an empty and from a full state, value limits, `stored` | `stored_fold_past_a_value_limit_is_applied`, `stored_fold_outside_the_array_changes_nothing_in_a_full_state`, `opening_again_empties_a_full_state` |

`tests/counter_fuzz.c` opens the same bench for every input. It first folds up to 8 stored `counts.added` records
(the count from the second byte, 10 bytes each): counters chosen among 0 to 70, 1000, `UINT32_MAX` and 1 to 64;
totals near `INT64_MAX`, near `INT64_MIN`, within -6000..6000 or any 64-bit value, so the handler meets held totals
past the limit and at the ends of `int64_t` (ruling T1). Only then does it deliver the rest as a `counts.add`
payload or fold it as a `counts.added` payload (kind fixed, `len` the size left, up to the entry's largest payload),
marked `stored` when the first byte is odd, so that out-of-range fixed parts reach the fold and the handler as they
would from the file (decision 47); a flag in the first byte may aim the add at the last preset counter. The only
allowed results are `EVTEST_OK` and `EVTEST_INVALID`; a delivery leaves the state unchanged and, with
`EVTEST_OK`, exactly one output equal to the model's (refusal reason or new total); a fold leaves exactly the
model's state; the sanitizers see no access outside `total[]` and no signed overflow. The merged model sums in
`__int128`, which is not standard C; section 4.8 asks later modules to model in standard C (the check of
`counter_on_add`, held total first, needs no wider type).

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

`kiosk_system` (`systems/demo_kiosk/system/`, merged with T527) is the same shape: instances `desk.desk` (state
`desk_state`) and `roll.call` (initial label `"kiosk desk"`) in subsystem `desk`, `.foreign = &kiosk_foreign`,
`.inputs = {{DESK_ASK, &desk_ask_entry}}`, `.outlets = {{DESK_ANSWER, &desk_answer_entry}}`, `.step_bytes = 1024`,
`.inbox_bytes = 8192` and `.inbox_inputs = 64` (64 asks of at most `8 + 48 = 56` bytes take 3,584 bytes, so the
count, not the bytes, is what fills first). The foreign catalog `kiosk.foreign` lives next to it in
`systems/demo_kiosk/foreign/`.

**What the wiring check reports for each system alone** (as T526 and T527 built and tested it; the system
benches build a one-system application with no routes):

| Application | Bench mode | Strict mode |
|---|---|---|
| tally alone | no finding; the plan builds | `evwire_check` passes; `evreach_check`, so `evplan_build`, reports finding 22 `event-without-subscriber` for `COUNTS_REFUSED` (4098): system 0, subsystem 0, instance 0 (`counts.counter`), `other` 0, the emit row; nobody in tally handles a refusal. `evplan_build` is `EVPLAN_WIRING`, the plan not built |
| kiosk alone | no finding; the plan builds | `evwire_check` reports finding 8 `foreign-not-owned` for `KIOSK_FOREIGN_COUNTS_ADD` (61440): system 0, `other` `EVWIRE_NONE`, since no subsystem of another system lists `counts.add`; `evplan_build` is `EVPLAN_WIRING` with the same finding |

A system alone is therefore tested in bench mode, and in strict mode only for these stated findings; strict mode
is for whole applications.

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
    {.from = DEMO_KIOSK, .from_kind = KIOSK_FOREIGN_COUNTS_ADD, .into = DEMO_TALLY, .into_kind = COUNTS_ADD,
     .entry = &counts_add_entry},
    {.from = DEMO_TALLY, .from_kind = COUNTS_ADDED, .into = DEMO_KIOSK, .into_kind = KIOSK_FOREIGN_COUNTS_ADDED,
     .entry = &counts_added_entry},
    {.from = DEMO_TALLY, .from_kind = COUNTS_REFUSED, .into = DEMO_KIOSK, .into_kind = KIOSK_FOREIGN_COUNTS_REFUSED,
     .entry = &counts_refused_entry},
    {.from = DEMO_TALLY, .from_kind = COUNTS_ROLL_PRESENT, .into = DEMO_KIOSK, .into_kind = DESK_ROLL_PRESENT,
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

`demo_app.h` declares `enum { DEMO_KIOSK = 0, DEMO_TALLY = 1 };`, `enum { DEMO_PLAN_KINDS = 15, DEMO_PLAN_REFS = 16,
DEMO_PLAN_INSTANCES = 4 };` (`DEMO_PLAN_REFS` 15 before T525c) and `extern const ev_application demo_application;`.
Whoever opens a host on it declares the tables (`static evplan_kind kinds[DEMO_PLAN_KINDS];` and so on). Its test
`demo_wiring_test` requires: `evplan_need` equals those three sizes; `evwire_check` and `evreach_check` in strict mode
find nothing and `evplan_build` in strict mode returns `EVPLAN_OK` (every emitted kind has a reader: `counts.added` is
folded by `counts.totals` and routed, `counts.refused` and `roll.present` are routed into kiosk, kiosk's answers are
an outlet and folded by `desk.book`); a copy of the application with the first route removed fails with finding 21
`cross-system-without-link` (`EVPLAN_WIRING`): system 0 (kiosk), subsystem 0, instance 0 (`desk.desk`), kind
`KIOSK_FOREIGN_COUNTS_ADD` (61440), `other` 0, the handler row of `desk.ask`, whose emit of the foreign kind has no
route from kiosk. Each system's own wiring test keeps the one-system results of 4.4.

### 4.6 What `desk.desk` adds

The kiosk catalogs, layouts and locks:

| Catalog | Index | Entry | Fixed part (offset) | Tail | Border |
|---|---|---|---|---|---|
| `kiosk.desk` (scope 1) | 0 | `desk.ask` | `request u32` (0) 0..255, `counter u32` (4), `amount i32` (8), `label_bytes u16` (12) part 0..32, `reserved u8[2]` (14) | text 32 | internal |
| | 1 | `desk.waiting` | `request u32` (0) 0..255, `reserved u32` (4) | none | internal |
| | 2 | `desk.answer` | `total i64` (0), `counter u32` (8), `request u32` (12) 0..255, `outcome u16` (16) 1..6, `reserved u8[6]` (18) | none | internal |
| | 3 | `roll.present` | the library entry (section 4.7) | text 32 | external |
| `kiosk.foreign` (15) | 0, 1, 2 | `counts.add`, `counts.added`, `counts.refused` | the `tally.counts` entries, by pointer | | external |

```
lock 1 kiosk.desk 1
0 desk.ask 67bc7c7a9002a2b808dd1cdc718b8262295a456bfb4f49a5af99d441e93bdb1b
range field request 0 255
range field label_bytes 0 32
1 desk.waiting c8917c5286ac9eecf22a0f97fcf0a4f1a737bd3032a938ee0e32ec7cbdf633e1
range field request 0 255
2 desk.answer 6979e5a72dee58bdcf11c3acba34a139e54abf45cc3efd7b75054677902d5f02
range field request 0 255
range field outcome 1 6
3 roll.present 991fd5d5d7e8c2538a64043aa4260277f9ed2c8c0e18076e7238834edbfcda83
range field system 1 16
range field label_bytes 0 32
head 4 097f85c15312ac62bf1266a0f66db726d2f3700c96ed8449c0605c907c65fd46
```

```
lock 1 kiosk.foreign 15
0 counts.add 2cca27c1b8aa38ee28f27620054b4b0fbb27c54a9b70ae602ff518bf1bbe0e63
range field counter 1 1000
range field amount -1000 1000
range field label_bytes 0 32
1 counts.added 4f24554a1848cdacdcfcf3ed3da2e693c142ae5d0ffad3a0a5a30ce851e256f2
range field total -5000 5000
range field counter 1 64
2 counts.refused 4a8d03e211073fe79c8654829e5d1e141906da60edbd21375c797a50058659a3
range field reason 1 2
head 3 d310f87e184606706fb9e48654806fecfea0ccf81fff91ad1dd1865ffb89e634
```

`systems/demo_kiosk/foreign/kiosk_foreign.h` (merged with T527) names the foreign kinds for the routes; the desk
module does not use them. It names tally's entries by slot, so it can never confuse tally's numbering with kiosk's
(R11). The slot enum is in `src/desk_glue.h`, the slot table in `src/desk_glue.c`:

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

**Behaviour** (as merged with T525 under rulings T1 to T4, and with T525c under rulings AE1, AE5, AE6 and AG1).
Outcomes of `desk.answer`: 1 added (with the total), 2 full, 3 unknown counter, 4 rejected, 5 duplicate, 6 other
(`DESK_OUTCOME_OTHER`: refused for a reason this desk does not know, or the forward's step refused in tally, ruling
T3). A request is **taken** when `desk.book` marks it forwarded or answered, and **open** when it is marked forwarded
and not answered; both marks come only from folds of the desk's own records (`desk.waiting`, `desk.answer`).

| Input | Condition, in order | Output |
|---|---|---|
| `desk.ask` | request above 255, or no `desk.book` view | nothing |
| | the request is taken | `desk.answer` outcome 5 |
| | `counter` outside 1..1000 or `amount` outside -1000..1000 | `desk.answer` outcome 4 |
| | the tail's length is above 32 or differs from `label_bytes` | nothing |
| | otherwise | `counts.add` (ticket = request, label copied), then `desk.waiting` |
| `counts.added` | ticket above 255, no view, or the request is not open | nothing (ruling T4) |
| | otherwise | `desk.answer` outcome 1 with the total |
| `counts.refused` | ticket above 255, no view, or the request is not open | nothing (ruling T4) |
| | reason full / unknown counter / any other value | `desk.answer` outcome 2 / 3 / 6 (ruling T3) |
| `rt.step_refused`, routed back (kind 0) | no view, `origin_seq` 0, or `origin_system` other than `ev_view_system(view)` | nothing |
| | no open request up to 255 whose `sent` equals `origin_seq` | nothing (ruling T4) |
| | otherwise | `desk.answer` outcome 6 for that request, `total` 0, `counter` 0 (ruling AE5) |

Every reply the desk receives for an open request up to 255 is answered, whatever it says: a module that waits for
another system's reply always completes the conversation (rulings T2, T3). A reply is answered once (ruling T4):
the reply handlers read `desk.book` and answer only an open request, so a repeated reply, a reply to a request never
forwarded and a reply after a stored answer emit nothing. The label check in `forward` cannot fire through the
runtime, since the layout check requires the tail's length to equal `label_bytes` even for a stored record; it
guards the copy on its own.

**Two findings of rulings AE1 and AE5 (T525c, merged at 93101f8 under ruling AG1).**

*The duplicate.* Until T525c the desk decided a duplicate from a `seen` bit that the fold of its INPUT `desk.ask` set.
If the ask's step was refused after the desk forwarded it (some handler of the same cascade breaking its contract),
the forward and `desk.waiting` were dropped, but the ask was folded and `seen` set; the asker's retry was then
answered outcome 5, a duplicate, and no first answer ever came. By the rule of 9.4 that was a fault of the worked
example. As merged: `desk.book`'s first bitmap is `forwarded` (same offset as `seen`), marked by the fold of the
desk's own `desk.waiting`; the desk no longer folds `desk.ask`; a request is taken when it is forwarded or answered,
and open when it is forwarded and not answered. Without a refused step every outcome is as before: a valid ask is
forwarded exactly when it is first seen, and an invalid one is answered at once, which marks it answered. One
consequence is visible in a test name: a request answered (by a stored answer) but never forwarded is now taken, so a
later ask for it is a duplicate (`a_request_answered_but_never_forwarded_is_a_duplicate`, which was
`a_request_answered_but_never_asked_is_not_a_duplicate`).

*The refused forward* (ruling AE5, and T3: a module that waits for another system's reply always completes the
conversation). When tally refuses the step of a forwarded `counts.add`, tally's `rt.step_refused` is routed back to
kiosk as a RECEIVED record of kind 0 (9.4 "never silent"); before T525c no kiosk module handled it and the desk has no
deadline, so the request stayed open and `waiting` stayed raised. As merged:

- **What identifies the request** (ruling AE6). The routed refusal's payload is tally's `ev_step_refused`:
  `origin_seq` is the `seq` of the kiosk record that tally's step took as its input, the desk's own foreign
  `counts.add`; `origin_system` is kiosk's number; `at_seq`, `module`, `kind` and `emit_kind` are tally's and name
  nothing of the desk; `reason` is 1 to 10. The refused input's payload, and so the ticket, is not in it. So the desk
  remembers, per request, the `seq` of the `counts.add` it forwarded: `desk_book` gained `uint64_t sent[256]` (2,048
  bytes; the book grew from 72 to 2,120 bytes, `desk_state` from 200 to 2,248). By AE1 it is set by a fold of the
  desk's OWN record, and the record is the forwarded `counts.add` itself: `desk.book` has a fold row on the slot
  `DESK_SLOT_COUNTS_ADD` (in kiosk it relocates to the foreign kind `kiosk.foreign`'s `counts.add`), whose fold
  `desk_book_on_counts_add` sets `sent[ticket] = head->seq` for a `ticket` up to 255. The head's `seq` is exactly the
  `origin_seq` a refusal of that record carries, and the payload's `ticket` is the request, so the match assumes
  nothing about the order or number of records `forward` commits. The record is folded in kiosk like any record of
  the step: `evstep` folds every record of a step after its handlers, outputs included, and kiosk stores it as an
  EVENT record before its link carries it to tally, so the host's refold, recovery, replay and the kit fold it the
  same way. `seq` is never 0, so 0 in `sent` means none. T516c (merged) lets the strict wiring check take the row:
  finding 21 passes a fold row of a foreign kind that a route carries out of the system (7.1).
- **The handler** `desk_on_step_refused(view, head, const ev_step_refused *event, out)`, on kind 0 with the entry
  `ev_rt_step_refused_entry`, `least` 32, emitting `desk.answer` at most once; T516c lets finding 13 take a handler
  row of `rt.step_refused`. Checks in code (T1): the view and book are there; `event->origin_system` equals
  `ev_view_system(view)` and `event->origin_seq` is not 0, else nothing. It then looks for the one request up to 255
  that is open and whose `sent` equals `event->origin_seq` (a loop of at most 256 comparisons); none found is
  nothing. Found: `desk.answer` with that `request`, `outcome` 6, `total` 0 and `counter` 0, since the desk does not
  keep the counter asked (the asker matches answers by `request`).
- **Its folds.** None new: `desk.answer` outcome 6 marks the request answered and lowers `waiting`, as before.
- **T4 for it.** A refusal for a request never forwarded, for one already answered, or a second refusal naming the
  same `counts.add` (after the first answer was folded) answers nothing, because the request is no longer open; a
  refusal that is not about a forward of the desk (its `origin_seq` matches no `sent`) answers nothing.
- **Nothing else changed.** The desk catalog and `desk.lock` are unchanged (no entry is added); `kiosk.foreign` is
  unchanged; no route is declared (the refusal is routed back by the runtime); the kiosk system declares no new
  input (a routed refusal is not an input of the system's declaration). The desk has one handler row more and one
  fold row of `desk.book` swapped (`desk.ask` out, `counts.add` in), so the plan's reference count,
  `DEMO_PLAN_REFS` in `apps/demo/app`, went from 15 to 16; `DEMO_PLAN_KINDS` stays 15. Since kiosk now handles
  kind 0, its routed refusal's start bound is T516c's `max(96, C(0) + 16)` = `80 + 72 + 16` = 168 (7.2); tally's
  stays 96; both are far below the step budget of 1,024.

**As built** (the notes of T525c, `decisions.md`; ruling AG1). Seven merged test files outside the row's first paths
read the old field or opened a request through the ask's fold, and joined the task under AG1:
`desk_conversation_test.c`, `desk_output_test.c`, `desk_stored_test.c`, `desk_test.c`, `desk_edges_test.c` of the
desk, `systems/demo_kiosk/system/tests/kiosk_plan_test.c` (`check_label_and_book_after` reads `forwarded`, `answered`
and every `sent`, all 0 after the start; the row had said the plan tests need no change, which was wrong), and
`apps/demo/exit/tests/demo_run_test.c` and `exit_crash.c` (the harness re-pushes an ask whose request is not
*taken*, forwarded or answered, where it read `seen`; `exit_kit` depends on `//systems/demo_kiosk/foreign` for the
slot's kind). A test that opened a request by folding an ask now opens it as a host does (the ask's step, or the fold
of the desk's own `desk.waiting`), so it still proves what its name says; the 2,120-byte book is kept in static
storage in tests (stack limit 512 bytes). No test was deleted. Five merged tests were renamed because their names
stated what AE1 makes false or what the larger book changed:

| Old name | New name | File |
|---|---|---|
| `ask_fold_marks_the_request_seen_and_nothing_else` | `ask_fold_changes_nothing` | `desk_fold_test.c` |
| `a_request_can_be_seen_waiting_and_answered` | `a_request_can_be_forwarded_waiting_and_answered` | `desk_fold_test.c` |
| `selector_sizes_are_seventy_two_and_one_hundred_twenty_eight` | `selector_sizes_are_2120_and_128` | `desk_fold_test.c` |
| `a_request_answered_but_never_asked_is_not_a_duplicate` | `a_request_answered_but_never_forwarded_is_a_duplicate` | `desk_test.c` |
| `plan_sizes_are_fifteen_fifteen_and_four` | `plan_sizes_are_fifteen_sixteen_and_four` | `apps/demo/app/tests/demo_wiring_test.c` |

The row named the first, second and fifth; the third and fourth are the ones the row missed. New tests:
`waiting_fold_marks_the_request_forwarded` and `counts_add_fold_sets_sent_up_to_255_and_nothing_else` in the fold
test; the file `desk_refused_test.c` (below); `a_refusal_in_tally_is_answered_by_the_desk` in `apps/demo/exit`
(section 11). The other merged test names of the desk stand, including those that say "seen" for an asked request
(`ask_for_a_seen_request_answers_outcome_five`): they describe the asker's view, and their checks follow AE1. Each
guard mutation (the answered check, matching `seq - 1`, the ask's fold marking again) fails directed tests and the
fuzz; the fuzz ran 200,000 inputs in 438 s locally.

The listings below are the merged code.

**Folds** (rulings T2, AE1). `desk.book` folds `desk.waiting` (marks the request forwarded; `waiting` + 1, only below
`UINT32_MAX`), kiosk's `counts.add`, the desk's own forwarded record (`sent[ticket]` = its `seq`, for a ticket up to
255), and `desk.answer` (for outcome 5 nothing: a duplicate answers the repeated ask, not the conversation, ruling
T5; for every other outcome marks the request answered, and `waiting` - 1 for outcomes 1, 2, 3 and 6, only above 0;
outcome 4 leaves it). It does not fold `desk.ask`. A stored answer with nothing waiting leaves `waiting` at 0. The
fold of `desk.answer` does not look at the bitmaps: a stored answer is folded as given. `desk.roster` folds
`roll.present` (`DESK_ROLL_PRESENT`, kiosk's own kind, which also receives tally's announcements) into
`presents[16]`, counting per system number; the 64-bit count is left unchecked (it needs 2^64 folds).

**Defect at merge, fixed by T525b (ruling T5, merged).** Because T525's fold of `desk.answer` marked the
request answered for outcome 5 as well, a duplicate ask that arrives while the first ask's reply is still on its
way closed the first conversation: when `counts.added` or `counts.refused` came back, the request was no longer
open, nothing was answered, and `waiting` stayed one too high. The first ask then never got an answer. In section
11's scenario that happened whenever a repeated ask (requests 0, 1 and 2 asked again) was taken before tally's reply
to the first; which comes first depends on the host's turn order. The fix: the fold of `desk.answer` marks the
request answered for every outcome except 5 (a duplicate answers the repeated ask, not the conversation). Its
tests: `tests/desk_conversation_test.c` (`a_duplicate_before_the_reply_does_not_close_the_conversation`, the same
before each kind of refusal, `two_duplicates_before_the_reply_leave_the_conversation_open`,
`a_reply_then_a_duplicate_then_the_same_reply_is_answered_once`, and four more),
`a_duplicate_answer_leaves_the_request_open` in the fold test, and a second fuzz phase that folds every output of
up to 48 asks and replies and checks `waiting` after each. T529 depends on T525b.

**Bounds in code** (decision 47, ruling T1): `request` indexes the `forwarded` and `answered` bitmaps, `ticket`
indexes `sent` and `system` indexes `presents`, so every fold of `desk.book` returns at once for a request or ticket
above 255, and the `desk.roster` fold for a system outside 1 to 16. The handlers emit nothing for a request (or
ticket) above 255: an answer could not carry it, since `desk.answer.request` is `0..255`, and such a value can only
come from a stored, routed or imported record. The refusal handler compares `origin_seq` only and indexes nothing
with it. `tests/desk_fuzz.c` first folds up to 12 stored records of five kinds (`desk.ask`, which no row folds any
more, `desk.waiting`, `desk.answer`, `roll.present`, `counts.add`) with extreme fields, then delivers one payload of
the four handled kinds (`rt.step_refused` with out-of-range fields, or naming a held `sent`) or folds one of the
five, stored or not; its model marks `forwarded` from `desk.waiting` and `sent` from `counts.add`.

`desk.h`:

```c
#ifndef SYSTEMS_DEMO_KIOSK_DESK_DESK_DESK_H
#define SYSTEMS_DEMO_KIOSK_DESK_DESK_DESK_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/demo_kiosk/desk/catalog/desk_catalog.h"

enum { DESK_BITMAP_WORDS = 4, DESK_ROSTER_SYSTEMS = 16 };

typedef struct {
    uint64_t forwarded[DESK_BITMAP_WORDS];
    uint64_t answered[DESK_BITMAP_WORDS];
    uint32_t waiting;
    uint32_t reserved;
    uint64_t sent[256];
} desk_book;

typedef struct {
    uint64_t presents[DESK_ROSTER_SYSTEMS];
} desk_roster;

typedef struct {
    desk_book book;
    desk_roster roster;
} desk_state;

_Static_assert(sizeof(desk_book) == 2120, "the book state is 2,120 bytes");
_Static_assert(sizeof(desk_roster) == 128, "the roster state is 128 bytes");

extern const ev_module desk_module;

#endif
```

`src/desk_on.c`:

```c
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/demo_kiosk/desk/desk/src/desk_glue.h"

static void answer(ev_out *out, const desk_answer *event) {
    (void)desk_emit_answer(out, event);
}

static bool marked(const uint64_t *bitmap, uint32_t request) {
    return ((bitmap[request / 64u] >> (request % 64u)) & 1u) != 0u;
}

static bool is_taken(const desk_book *book, uint32_t request) {
    return marked(book->forwarded, request) || marked(book->answered, request);
}

static bool is_open(const desk_book *book, uint32_t request) {
    return marked(book->forwarded, request) && !marked(book->answered, request);
}

static bool ask_is_valid(const desk_ask *event) {
    return event->counter >= 1u && event->counter <= DESK_COUNTER_MAX && event->amount >= -DESK_AMOUNT_LIMIT &&
           event->amount <= DESK_AMOUNT_LIMIT;
}

static void forward(const ev_view *view, ev_out *out, const desk_ask *event) {
    counts_add add = {.ticket = event->request, .counter = event->counter, .amount = event->amount,
                      .label_bytes = event->label_bytes};
    desk_waiting waiting = {.request = event->request};
    uint32_t label_bytes = 0;
    const unsigned char *label = ev_view_tail(view, &label_bytes);
    unsigned char *tail;
    if (label_bytes > DESK_LABEL_MAX || label_bytes != event->label_bytes) return;
    tail = desk_emit_counts_add(out, &add, label_bytes);
    if (tail == NULL) return;
    if (label_bytes > 0) memcpy(tail, label, label_bytes);
    ev_commit(out);
    (void)desk_emit_waiting(out, &waiting);
}

void desk_on_ask(const ev_view *view, const ev_head *head, const desk_ask *event, ev_out *out) {
    const desk_book *book = desk_read_book(view);
    desk_answer reply = {.counter = event->counter, .request = event->request};
    (void)head;
    if (book == NULL || event->request > DESK_REQUEST_MAX) return;
    if (is_taken(book, event->request)) {
        reply.outcome = DESK_OUTCOME_DUPLICATE;
        answer(out, &reply);
    } else if (!ask_is_valid(event)) {
        reply.outcome = DESK_OUTCOME_REJECTED;
        answer(out, &reply);
    } else {
        forward(view, out, event);
    }
}

void desk_on_added(const ev_view *view, const ev_head *head, const counts_added *event, ev_out *out) {
    const desk_book *book = desk_read_book(view);
    desk_answer reply = {.total = event->total, .counter = event->counter, .request = (uint32_t)event->ticket,
                         .outcome = DESK_OUTCOME_ADDED};
    (void)head;
    if (book == NULL || event->ticket > DESK_REQUEST_MAX || !is_open(book, reply.request)) return;
    answer(out, &reply);
}

void desk_on_refused(const ev_view *view, const ev_head *head, const counts_refused *event, ev_out *out) {
    const desk_book *book = desk_read_book(view);
    desk_answer reply = {.counter = event->counter, .request = (uint32_t)event->ticket};
    (void)head;
    if (book == NULL || event->ticket > DESK_REQUEST_MAX || !is_open(book, reply.request)) return;
    if (event->reason == COUNTS_REFUSED_FULL) reply.outcome = DESK_OUTCOME_FULL;
    else if (event->reason == COUNTS_REFUSED_UNKNOWN) reply.outcome = DESK_OUTCOME_UNKNOWN;
    else reply.outcome = DESK_OUTCOME_OTHER;
    answer(out, &reply);
}

static bool sent_request(const desk_book *book, uint64_t origin_seq, uint32_t *request) {
    for (uint32_t index = 0; index <= DESK_REQUEST_MAX; index++) {
        if (book->sent[index] == origin_seq && is_open(book, index)) {
            *request = index;
            return true;
        }
    }
    return false;
}

void desk_on_step_refused(const ev_view *view, const ev_head *head, const ev_step_refused *event, ev_out *out) {
    const desk_book *book = desk_read_book(view);
    desk_answer reply = {.total = 0, .counter = 0, .outcome = DESK_OUTCOME_OTHER};
    (void)head;
    if (book == NULL || event->origin_seq == 0u || event->origin_system != ev_view_system(view)) return;
    if (!sent_request(book, event->origin_seq, &reply.request)) return;
    answer(out, &reply);
}
```

`src/desk_fold.c`:

```c
#include <stdint.h>

#include "systems/demo_kiosk/desk/desk/src/desk_glue.h"

static void mark(uint64_t *bitmap, uint32_t request) {
    bitmap[request / 64u] |= (uint64_t)1 << (request % 64u);
}

static bool counts_against_waiting(uint16_t outcome) {
    return (outcome >= DESK_OUTCOME_ADDED && outcome <= DESK_OUTCOME_UNKNOWN) || outcome == DESK_OUTCOME_OTHER;
}

void desk_book_on_waiting(desk_book *state, const ev_head *head, const desk_waiting *event) {
    (void)head;
    if (event->request > DESK_REQUEST_MAX) return;
    mark(state->forwarded, event->request);
    if (state->waiting < UINT32_MAX) state->waiting++;
}

void desk_book_on_counts_add(desk_book *state, const ev_head *head, const counts_add *event, ev_bytes tail) {
    (void)tail;
    if (event->ticket > DESK_REQUEST_MAX) return;
    state->sent[event->ticket] = head->seq;
}

void desk_book_on_answer(desk_book *state, const ev_head *head, const desk_answer *event) {
    (void)head;
    if (event->request > DESK_REQUEST_MAX) return;
    if (event->outcome == DESK_OUTCOME_DUPLICATE) return;
    mark(state->answered, event->request);
    if (counts_against_waiting(event->outcome) && state->waiting > 0u) state->waiting--;
}

void desk_roster_on_present(desk_roster *state, const ev_head *head, const roll_present *event, ev_bytes tail) {
    (void)head;
    (void)tail;
    if (event->system < 1u || event->system > DESK_ROSTER_SYSTEMS) return;
    state->presents[event->system - 1u]++;
}
```

What T525c added to `src/desk_glue.c`, of the fixed shape of 5.2 (the handler thunk of kind 0, the tail fold thunk
of the slot `DESK_SLOT_COUNTS_ADD`, the emit row, the fourth handler row and the fold rows of `desk.book`):

```c
static void desk_thunk_step_refused(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                    ev_out *out) {
    ev_step_refused event;
    memcpy(&event, payload, sizeof event);
    desk_on_step_refused(view, head, &event, out);
}

static void desk_book_thunk_counts_add(void *state, const ev_head *head, const unsigned char *payload) {
    counts_add event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    desk_book_on_counts_add(state, head, &event, tail);
}

static const ev_emit desk_step_refused_emits[] = {
    {.kind = DESK_ANSWER, .most = 1, .entry = &desk_answer_entry},
};
```

The fourth row of `desk_handlers`, after the three rows of `desk.ask`, `counts.added` and `counts.refused`:

```c
    {.kind = EV_KIND_STEP_REFUSED, .least = sizeof(ev_step_refused), .entry = &ev_rt_step_refused_entry,
     .handle = desk_thunk_step_refused, .emits = desk_step_refused_emits,
     .emit_count = sizeof desk_step_refused_emits / sizeof desk_step_refused_emits[0]},
```

The fold rows of `desk.book`:

```c
static const ev_fold desk_book_folds[] = {
    {.kind = DESK_SLOT_COUNTS_ADD, .least = sizeof(counts_add), .entry = &counts_add_entry,
     .fold = desk_book_thunk_counts_add},
    {.kind = DESK_WAITING, .least = sizeof(desk_waiting), .entry = &desk_waiting_entry,
     .fold = desk_book_thunk_waiting},
    {.kind = DESK_ANSWER, .least = sizeof(desk_answer), .entry = &desk_answer_entry,
     .fold = desk_book_thunk_answer},
};
```

The tail, the slot emit and the read are glue functions of the fixed shape, unchanged:

```c
const desk_book *desk_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(desk_book));
}

unsigned char *desk_emit_counts_add(ev_out *out, const counts_add *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, DESK_SLOT_COUNTS_ADD, COUNTS_ADD_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
```

A tail entry's emit function returns the tail to fill; the author fills it and calls `ev_commit`. An entry without
a tail has an emit function that commits itself and returns `bool`.

The merged module's tests, on the kit `tests/desk_bench.c` (written on the bench kit of 3.12; it holds a stand-in
`kiosk.foreign`, `desk_bench_foreign`, so the module is tested without the kiosk system):

| File | Covers | Names section 11 and later modules rely on |
|---|---|---|
| `desk_test.c` | outcomes 1 to 5, the label, duplicates, ruling T4 | `ask_for_a_seen_request_answers_outcome_five`, `a_seen_request_is_a_duplicate_before_it_is_rejected`, `a_repeated_reply_is_not_answered_again`, `a_repeated_refusal_is_not_answered_again`, `a_reply_to_a_request_never_asked_is_not_answered`, `a_reply_after_a_stored_answer_is_not_answered`, `a_first_reply_for_a_seen_unanswered_request_is_answered`, `a_request_answered_but_never_forwarded_is_a_duplicate` |
| `desk_edges_test.c` | every counter, amount, request, label and ticket edge and one past | `request_two_hundred_fifty_six_is_refused_as_invalid`, `refused_with_ticket_two_fifty_six_answers_nothing` |
| `desk_output_test.c` | output bytes pinned, head fields, no state change, unhandled kinds | `duplicate_answer_bytes_are_pinned_exactly` |
| `desk_fold_test.c` | both selectors from an empty and a full state, edges, rulings T2 and AE1 | `answer_fold_for_outcome_six_lowers_waiting`, `answer_fold_with_nothing_waiting_leaves_waiting_zero`, `waiting_fold_saturates_at_the_top_of_its_type`, `ask_fold_changes_nothing`, `waiting_fold_marks_the_request_forwarded`, `counts_add_fold_sets_sent_up_to_255_and_nothing_else`, `a_request_can_be_forwarded_waiting_and_answered`, `selector_sizes_are_2120_and_128` |
| `desk_stored_test.c` | stored records with extreme fields folded before the delivery; unknown refusal reasons | `stored_refusal_with_an_unknown_reason_answers_other`, `after_extreme_stored_folds_state_holds_only_the_in_range_part` |
| `desk_conversation_test.c` | ruling T5: duplicates before, between and after replies (T525b) | `a_duplicate_before_the_reply_does_not_close_the_conversation`, `two_duplicates_before_the_reply_leave_the_conversation_open` |
| `desk_refused_test.c` (T525c) | on a kit whose subsystem also holds a test-only instance that refuses on `desk.waiting` when a flag is set: a refused step leaves the conversation open (4.8 item 11); the routed refusal answered once, matched by the `seq` of the desk's own `counts.add` in either order of the records (4.8 item 12); never for another system number, a request never forwarded, one already answered or a second refusal | `a_refused_step_leaves_the_conversation_open`, `a_rejected_ask_repeated_is_a_duplicate`, `a_refusal_routed_back_is_answered`, `the_book_remembers_the_seq_of_its_own_counts_add`, `a_third_record_between_them_does_not_break_the_match`, `a_second_refusal_for_the_same_forward_answers_nothing`, `a_refusal_for_a_request_never_forwarded_answers_nothing`, `a_refusal_from_another_system_number_answers_nothing`, `a_refusal_after_the_reply_answers_nothing`, `a_retry_after_an_answered_refusal_is_a_duplicate` |
| `desk_fuzz.c` | the stored extremes of five kinds, then one delivery of the four handled kinds or one fold; a second phase of up to 48 unstored asks, replies and routed refusals (right and wrong `seq`) over 8 requests, every output folded | the model's bitmaps, `sent` and `waiting` after each step |

### 4.7 A generic module: `lib/mod/roll/`

The library catalog `lib/mod/roll/catalog/`:

| Catalog | Index | Entry | Fixed part (offset) | Tail | Border |
|---|---|---|---|---|---|
| `roll` (library) | 0 | `roll.present` | `starts u64` (0), `system u16` (8) 1..16, `base u16` (10), `label_bytes u16` (12) part 0..32, `reserved u16` (14) | text 32 | external |

```
lock 1 roll library
0 roll.present 991fd5d5d7e8c2538a64043aa4260277f9ed2c8c0e18076e7238834edbfcda83
range field system 1 16
range field label_bytes 0 32
head 1 ab4c676b8b295fb4d01d96cf03a2390f975944b4c6a7950389a44e20fc9b4b78
```

`catalog/roll_catalog.h` (as merged with T523; the constants are the ones section 5.2 requires of a catalog
header). It defines no kind numbers: a library entry has a kind only where a catalog lists it, and the library
catalog has `.scope = EV_SCOPE_LIBRARY` and no libraries of its own:

```c
#ifndef LIB_MOD_ROLL_CATALOG_ROLL_CATALOG_H
#define LIB_MOD_ROLL_CATALOG_ROLL_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum { ROLL_PRESENT_BYTES = 16, ROLL_PRESENT_SYSTEM_MAX = 16, ROLL_PRESENT_LABEL_MAX = 32 };

typedef struct {
    uint64_t starts;
    uint16_t system;
    uint16_t base;
    uint16_t label_bytes;
    uint16_t reserved;
} roll_present;

_Static_assert(sizeof(roll_present) == ROLL_PRESENT_BYTES, "roll.present has a 16-byte fixed part");
_Static_assert(offsetof(roll_present, system) == 8, "system is at byte 8");
_Static_assert(offsetof(roll_present, base) == 10, "base is at byte 10");
_Static_assert(offsetof(roll_present, label_bytes) == 12, "label_bytes is at byte 12");
_Static_assert(offsetof(roll_present, reserved) == 14, "reserved is at byte 14");

extern const ev_entry roll_present_entry;
extern const ev_catalog roll_library;

#endif
```

`roll.h`:

```c
#ifndef LIB_MOD_ROLL_ROLL_H
#define LIB_MOD_ROLL_ROLL_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

typedef struct {
    uint16_t len;
    uint16_t reserved;
    char text[32];
} roll_label;

typedef struct {
    roll_label label;
} roll_state;

extern const ev_module roll_module;

#endif
```

The glue names `roll.present` only by slot and `rt.started` by its runtime kind, which is the same in every system.
`src/roll_glue.h`:

```c
#ifndef LIB_MOD_ROLL_SRC_ROLL_GLUE_H
#define LIB_MOD_ROLL_SRC_ROLL_GLUE_H

#include <stdint.h>

#include "lib/mod/roll/catalog/roll_catalog.h"
#include "lib/mod/roll/roll.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"

enum { ROLL_SLOT_PRESENT = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0, ROLL_LABEL_MAX = 32 };

const roll_label *roll_read_label(const ev_view *view);
unsigned char *roll_emit_present(ev_out *out, const roll_present *event, uint32_t tail_bytes);

void roll_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);

#endif
```

`src/roll_glue.c`, with its read table, its slot table and the descriptor's name `roll.call`:

```c
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/roll/src/roll_glue.h"

static void roll_thunk_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    roll_on_started(view, head, &event, out);
}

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

static const ev_read roll_reads[] = {
    {.selector = "roll.label", .bytes = sizeof(roll_label)},
};

const ev_module roll_module = {
    .name = "roll.call",
    .handlers = roll_handlers,
    .handler_count = sizeof roll_handlers / sizeof roll_handlers[0],
    .reads = roll_reads,
    .read_count = sizeof roll_reads / sizeof roll_reads[0],
    .selectors = roll_selectors,
    .selector_count = sizeof roll_selectors / sizeof roll_selectors[0],
    .slots = roll_slots,
    .slot_count = sizeof roll_slots / sizeof roll_slots[0],
    .state_bytes = sizeof(roll_state),
};

const roll_label *roll_read_label(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(roll_label));
}

unsigned char *roll_emit_present(ev_out *out, const roll_present *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, ROLL_SLOT_PRESENT, ROLL_PRESENT_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
```

`roll.label` has no fold rows: it is a constant selector, filled from the instance's `initial` object at build
and at every refold. The handler, `src/roll_on.c`:

```c
#include <stdint.h>
#include <string.h>

#include "lib/mod/roll/src/roll_glue.h"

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
6. Tests on the bench (section 4.3), with every bench, area and state object `static`, and a fuzz target that
   feeds `stored` payloads, out-of-range fixed parts included, to every fold and handler.
7. A bounds check in code for every value a fold or handler uses as an index, a size or a count (decision 47).
   A range in the catalog never replaces it.
8. The three rules of rulings T1, T3 and T4, each with the tests that show it (checklist; the names are the
   counter's and the desk's, and a module uses the same pattern with its own words):

| Rule | The author's code | Tests it requires |
|---|---|---|
| T1: values from events and from state are checked before use as an index, a size or a count, and before arithmetic; a state value is whatever a stored record put there | check the operands so that no signed operation can overflow and no unsigned one wraps unnoticed (the counter checks the held total with `total_fits` before it adds) | a stored record with each extreme value (`INT64_MAX`, `INT64_MIN`, one past each limit, indices past the array) folded, then a delivery that reads it: `add_to_a_stored_total_past_the_limit_is_refused_full`, `stored_fold_outside_the_array_changes_nothing_in_a_full_state`; a fuzz target that folds stored records with extreme values first and only then delivers or folds a payload, `stored` on and off; the fuzz model in standard C (no `__int128`: check the operands as the module does) |
| T3: a module that waits for another system's reply always completes the conversation | a branch for "a value I do not know" that still answers (the desk answers outcome 6 for any refusal reason other than the two it knows); every outcome that ends a wait lowers the waiting count | `stored_refusal_with_an_unknown_reason_answers_other`; `answer_fold_for_outcome_six_lowers_waiting` |
| T4: a reply is answered once | the reply handlers read the module's own book and answer only an open request (the desk: forwarded and not answered, both marks from its own records, AE1); the folds never look at the book (a stored answer is folded as given, floors and saturation included) | `a_repeated_reply_is_not_answered_again`, `a_reply_to_a_request_never_asked_is_not_answered`, `a_reply_after_a_stored_answer_is_not_answered`, `a_first_reply_for_a_seen_unanswered_request_is_answered` |

   T2 is the same discipline for folds (a count floors at 0 and saturates at its type's top:
   `answer_fold_with_nothing_waiting_leaves_waiting_zero`, `waiting_fold_saturates_at_the_top_of_its_type`).
   An answer to a repeated request must not close the first request's conversation (4.6, T525b).
9. **A module that waits for a driver's answer settles every wait itself** (9.3 "answers to effects", a stated limit
   of the runtime): a driver's answer can be lost in a crash and its request is then never delivered again. Every
   wait still open when the module handles `rt.started` ends as "outcome unknown", and every wait has a deadline,
   after which it ends as "no answer"; an answer that comes after the wait ended, or twice, changes nothing.
   **A deadline is a count of seconds left, never a time** (ruling AE2, `host.md` 6.7 and D18): the fold of the
   module's own record that opens the wait sets it (the go, the forward, the hold), and the fold of every
   `clock.tick`, of known time or not, lowers it by the tick's `1 + missed`, stopping at 0; the handler of the tick
   decides "this tick brings it to 0" with the same function the fold uses, and ends the wait in that step. No
   decision compares two wall-clock stamps, so a clock set back or forward neither delays nor hurries a wait, and a
   long stall (a large `missed`) ends at its first tick every wait whose count it covers. The same holds for holds,
   retries, periods, give-ups and ages (AF1: the age of the sign-in keys). A count set outside a tick step may be
   marked fresh, so the next tick lowers nothing and the deadline ends at most one second late (`outcall`'s
   `fresh`). **Data times stay times** (ruling AH1): a comparison of a tick's time with data (an event's time, the
   local day, a pull window, a token's `exp` and `nbf`) is a wall-clock comparison, and a stamp may still be written
   into a record for people and drivers to read (`outcall.go`'s `start_by_us` and `deadline_us`); a clock set wrong
   then shows wrong data, as today, and never stalls or ends a conversation. **Required tests:**
   `a_wait_open_at_a_restart_is_settled`, `a_wait_with_no_answer_ends_at_its_deadline`,
   `an_answer_after_the_wait_ended_changes_nothing`, and for every deadline, hold or age the four names of
   `port.md` D39: `a_wall_clock_set_back_does_not_delay_a_deadline`, `a_wall_clock_set_forward_does_not_end_one_early`,
   `a_long_stall_ends_every_deadline_at_the_first_tick` and `a_count_set_outside_a_tick_starts_at_the_next_tick`
   (`outcall`'s `tests/outcall_count_test.c` has the first three and the fourth as
   `a_deadline_set_outside_a_tick_starts_at_the_next`). `outcall` is the model (`lib/mod/outcall/README.md`,
   "Deadlines in seconds"): `UNKNOWN` for a call in flight at `rt.started`, `LOST` when `lost_left_s`, set by the
   fold of the call's own `outcall.go` to 5 + its budget in whole seconds + 15 (21 to 35), reaches 0.
10. **At most two blob windows per handler call, each valid only until the call returns** (3.8 "Blob windows",
   T517c): a third `ev_view_blob` that reaches the blob function refuses the step (`EV_REFUSED_BLOB_WINDOWS`); a
   handler that needs a third blob emits an internal event naming it and reads it in that event's handler; a window
   pointer is never kept in a global or put in a record. **Required test** (on the kit, for a module that reads
   blobs): `two_windows_in_one_call_hold_their_own_bytes`, and the module's own third-blob path through the cascade.
11. **A conversation changes only in folds of the module's own records** (ruling AE1, 9.4 "The rule for modules").
   The fold of an input records only that it was seen, with what it says; opening, advancing or closing a
   conversation, and deciding that a later input is a duplicate, rest on records the module emitted. **Required
   test** (on the kit, for every module with a conversation): `a_refused_step_leaves_the_conversation_open`. Run the
   module's opening input with `evtest_kit_step` (a journal is needed, so the kit can restore the state) in a bench
   whose subsystem holds, besides the module, a test-only instance that handles one of the module's own emitted kinds
   and refuses (its handler reserves a kind it does not declare: `EV_REFUSED_UNDECLARED_EMIT`), switched on for this
   one step by a flag of the test; then: the step is `EVTEST_REFUSED` and its one output is the `rt.step_refused`
   record; the module's state equals the state before the step except for what the input's fold may record; and with
   the flag off, the retry of the same input (or the next `clock.tick`, for a module with a deadline) completes the
   conversation with the answer it would have given. The merged kit expresses this as it is (`evtest_config.subsystem`
   takes any instances; a refused `evtest_kit_step` refolds the journal and folds the input and the refusal record,
   as a host does); no kit change is needed.
12. **A module that forwards a request to another system completes the conversation when that system refuses the
   step** (rulings AE5 and T3; 9.4 "never silent", after T516c). It remembers its request by the request record
   itself: a fold of the record it sends (its own emitted record, a foreign kind routed out of its system, which
   T516c lets a fold row name) stores that record's `seq` under the request the payload names; the routed
   `rt.step_refused` carries the same number as `origin_seq`. It handles that refusal, checks `origin_system`
   against `ev_view_system`, and answers the asker once (the demo desk: outcome 6). It never derives the number from
   a neighbouring record's position. **Required tests** (on the kit): `a_refusal_routed_back_is_answered` (forward a
   request with `evtest_kit_step`, read the `seq` of the forwarded record from the outputs, deliver an
   `rt.step_refused` naming it with `evtest_kit_deliver`, since a routed refusal is not an input the kit can step,
   and fold the delivery: one answer, and the conversation closed) and `the_book_remembers_the_seq_of_its_own_<record>`.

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
| fold thunk | `static void <module>_<selector>_thunk_<event>(void *state, const ev_head *head, const unsigned char *payload)`: the same copy, then the typed fold; for a tail entry it also takes `uint32_t fixed = sizeof event;` and builds `ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};` (exact text below) |
| emit table per handler | `static const ev_emit <module>_<event>_emits[]`, rows `{.kind, .most, .entry}`, optionally `.group, .group_most` (P766) |
| handler table | `static const ev_handler <module>_handlers[]`, rows `{.kind, .least = sizeof(<entry>), .entry = &<entry>_entry, .handle = <thunk>, .emits, .emit_count}` |
| fold table per selector | `static const ev_fold <module>_<selector>_folds[]`, rows `{.kind, .least, .entry, .fold}` |
| selector table | `static const ev_selector <module>_selectors[]`, rows `{.name, .offset = offsetof(<module>_state, <member>), .bytes = sizeof(<type>), .folds, .fold_count}`; no folds for a constant selector |
| read table | `static const ev_read <module>_reads[]`, rows `{.selector = "<name>", .bytes = sizeof(<type>)}` |
| slot table | `static const ev_entry *const <module>_slots[]` and `enum { <MODULE>_SLOT_<ENTRY> = EV_SCOPE_SLOT * EV_SCOPE_KINDS + <i> }`, only when the module names entries it does not own or is generic |
| descriptor | `const ev_module <module>_module = {...}` with `.state_bytes = sizeof(<module>_state)` and `.scratch_bytes`, the only non-static object; in a family member `src/<module>_glue_<n>.c` (after T522e, 7.4) the one descriptor is `<module>_<n>_module`, and the member holds no slot enum, accessor or emit function |
| read accessor | `const <type> *<module>_read_<selector>(const ev_view *view)` returning `ev_view_state(view, <k>, sizeof(<type>))`, `k` the row of that selector in the read table |
| emit function, no tail | `bool <module>_emit_<entry>(ev_out *out, const <entry> *event)`: reserve `sizeof *event`, `memcpy` in, `ev_commit`, true; false on NULL |
| emit function, tail | `unsigned char *<module>_emit_<entry>(ev_out *out, const <entry> *event, uint32_t tail_bytes)`: reserve `<ENTRY>_BYTES + tail_bytes`, `memcpy` the fixed part in, return the tail; NULL on NULL |
| emit function, open slot | `unsigned char *<module>_emit_slot(ev_out *out, const ev_view *view, uint16_t slot, uint32_t bytes)`: returns `ev_reserve(out, ev_view_kind(view, slot), bytes)`; the handler fills the `bytes` and calls `ev_commit(out)`; at most one per glue file, only in a file with an emit row of `.entry = NULL` (exact text below) |

Exact text of the tail fold thunk (changed in revision 5) and the open-slot emit (added in revision 5), as
`tools/evborders.py` must accept it after token normalisation
(`<m>` the module, `<sel>` the selector, `<event>` the entry's word, `<type>` its struct); it compiles without a cast
and without a warning under the sealed flags of `gate/docs/toolchain.md` (clang 19 and gcc), and the fold thunk's
earlier form, `{payload + sizeof event, head->len - sizeof event}`, is no longer accepted because it fails
`-Wmissing-field-initializers` (the `reserved` member):

```c
static void <m>_<sel>_thunk_<event>(void *state, const ev_head *head, const unsigned char *payload) {
    <type> event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    <m>_<sel>_on_<event>(state, head, &event, tail);
}

unsigned char *<m>_emit_slot(ev_out *out, const ev_view *view, uint16_t slot, uint32_t bytes) {
    return ev_reserve(out, ev_view_kind(view, slot), bytes);
}
```

The open-slot emit reserves the primary kind of the slot. A kind that no emit row of the calling handler declares
after relocation, an inert open slot and a slot past the module's slots (`EV_NO_KIND`) are refused at run time with
`EV_REFUSED_UNDECLARED_EMIT` (6.1). `glue-emit-undeclared` accepts its
`ev_reserve(out, ev_view_kind(view, slot), bytes)` when the file has at least one emit row with `.entry = NULL`, and
reports it otherwise.

The tables are the declared wiring of the module. When G4 exists, the same lists move into the build file and the
generator writes both glue files from them.

### 5.3 Undeclared emits and reads fail, never silently

| Mistake | Where it fails |
|---|---|
| emitting a kind that has no emit function | build: the function does not exist |
| an emit function for a kind that no emit row declares | `tools/evborders.py`, rule `glue-emit-undeclared`; at run time the step is refused with `EV_REFUSED_UNDECLARED_EMIT`, stored, and the module's tests fail |
| emitting a declared kind from a handler whose row does not declare it | run time: `EV_REFUSED_UNDECLARED_EMIT` (the check is per row) |
| emitting more than `most` | run time: `EV_REFUSED_TOO_MANY_EMITS` |
| changing an emitted record after `ev_commit` | impossible through the glue: the handler holds only its local copy; a raw write into a record of the same call fails at the return check; one into an earlier record of the step (the handled record included), even resealed by the module, fails the digest of the step's bytes after the call, `EV_REFUSED_SEAL_BROKEN`; one into an earlier step of the group fails the host's digest before commit, `EVHOST_DAMAGED`; in every test (decision 45, section 3.8) |
| writing state through a view pointer | `-Wcast-qual` for a cast; any other route: `EV_REFUSED_STATE_CHANGED` in every test (decision 45), for the states of every system |
| writing past its reservation into the rest of the area | in every test: a byte in the 4,096-byte guard window past what the call committed is refused when the call returns, `EV_REFUSED_INVALID_EMIT` naming the call; a byte farther away when the step ends, naming no instance; in production the bytes are zeroed at the next `reserve` over them and never reach a record (3.8) |
| writing past its declared scratch, or into the plan (its own view, another instance's view, the tables) | in every test: `EV_REFUSED_STATE_CHANGED` (3.8) |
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
- Time may be unknown (`ev_time_known`) and is not monotonic: a step started by a routed record carries the
  stamp its call got where it was admitted, which may be older than the last step of this system (decision 10).
- An emit function's false or NULL means the step is already refused; the handler returns at once.
- A module never handles a runtime kind other than `rt.started`, never emits one, and may fold both.
- Ranges protect new input, not memory (decision 47). A value used as an index, a size or a count is
  bounds-checked in code, in folds and handlers alike: records read from the file, routed records and imported
  records get the layout check only, and a range written under an older build may have been wider.
- A generic module names kinds it does not own only through slots. A non-runtime absolute kind in `lib/mod` glue is
  `tools/evborders.py` rule `generic-absolute-kind`.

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
  requests this way): the system declaration binds slot `k` to the kind, and the module emits through the glue
  function `<module>_emit_slot(out, view, slot, bytes)` of 5.2, which reserves the bound kind; the handler fills the
  bytes and calls `ev_commit`.
- A bind `{slot, kind}` names a kind of S: of B, of the foreign catalog, or of `rt`. Its entry must be
  `slots[slot]` for a named slot. A bind to a kind of another subsystem of S (an external one) is allowed only for
  a slot that the module uses in fold rows alone; on a slot that a handler row or an emit row uses it is
  `slot-unresolved`. Otherwise the instances of one generic module in B1 and B2 could both handle B1's events, and
  both answer (ruling A9, R2-9).

The plan stores the primary kinds in `evplan_instance.slots`; the view's `slots` points at them, so
`ev_view_kind(view, i)` gives the real kind of slot `i` (for example to compare it with a kind a declaration
table names).

### 6.2 What an instance learns from its view

| Accessor | Value | Use |
|---|---|---|
| `ev_view_system` | the system number, index + 1 | identify the system in a payload |
| `ev_view_base` | `scope × 4096` of the instance's subsystem; 0 for a system-scope instance | identify the subsystem in a payload (host.md's `scope` fields); `base + index` is the kind of entry `index` of the subsystem's own catalog |
| `ev_view_kind` | the primary kind of a slot | compare kinds, fill a kind into a payload |

One instance per subsystem that lists the module (a second one is `name-twice`; two different module objects with
one name in one system are `module-name-clash`). Because each subsystem's kinds
differ, an event on a subsystem's bus reaches only that subsystem's instance, without any filter at run time.

### 6.3 Names, library catalogs and what the lock files contain

| Thing | Name | Notes |
|---|---|---|
| system, subsystem | one word | |
| subsystem catalog | `<system>.<subsystem>` | scope 1 to 5; finding 3 checks the `.<subsystem>` ending, `tools/evlock.py lint` the system word against the directory `systems/<system>/<subsystem>/catalog` (`catalog-name-path`, revision 5) |
| own entry | `<subsystem>.<word>` | the last part of its catalog's name |
| library catalog | `<library>`, one word | `EV_SCOPE_LIBRARY`; in `lib/mod/<library>/catalog` or a library's own `catalog` directory; may not share its name with a subsystem of any system that lists it |
| library entry | `<library>.<word>` | defined once; listed by pointer in every subsystem catalog that uses it; same name and hash everywhere; exempt from the subsystem prefix rule |
| foreign catalog | `<system>.foreign` | scope 15; lists other systems' external entries by pointer, under their owners' names; the system word is checked like a subsystem catalog's (`catalog-name-path`) |
| runtime catalog | `rt` | entries `rt.<word>` |
| system module, its selectors | `<subsystem>.<word>` | |
| generic module, its selectors | `<library>.<word>` | the library must be listed by the instance's subsystem catalog |
| system-scope module, its selectors | `<system>.<word>` | finding 3 compares the first word with the name of the system that holds the instance, in both modes; a test bench's one system carries the real system's name (`evtest_config.system_name`, 3.12), so a bench with system-scope instances passes |
| a module's C prefix `<m>` | the last name of its package's directory | not its module name (`people.ask` may live in `people_ask`). The glue `src/<m>_glue.c` and the external names `<m>_module`, `<m>_state`, `<m>_emit_*`, `<m>_read_*`, `<m>_on_*` and `<M>_SLOT_*` come from it, and an application is one link, so the last names of the modules, system-scope modules and generic modules (`lib/mod/<L>` and `lib/mod/<L>/<M>`) one application links are unique, and none is a library's name (`port.md` D50, ruling AI3); `tools/evborders.py` reports a repeat as `module-basename-twice` (T600f, 7.4) |

Within one system a name means one entry object: two different entries with one name are `entry-name-clash`,
while one library entry listed by three subsystems is fine and gives three kinds.

Lock files:

| Lock | First line | Lines |
|---|---|---|
| subsystem catalog | `lock 1 <system>.<subsystem> <scope>` | every entry it lists, own and library, at its index, with its hash, each followed by its range lines |
| library catalog | `lock 1 <library> library` | the library's entries and their range lines |
| foreign catalog | `lock 1 <system>.foreign 15` | the listed entries and their range lines |
| `rt` | `lock 1 rt 0` | the runtime entries and their range lines |

A library entry's hash and range lines are the same in its library's lock and in every lock that lists it;
`tools/evlock.py` reports `library-hash-mismatch` or `library-range-mismatch` otherwise. The same holds for an entry
a foreign catalog lists and its owner's lock. Growing a library means appending to its lock; a subsystem picks up
the new entry by appending it to its own catalog and lock.

### 6.4 Routes

A route copies EVENT records of `from_kind` of system `from` into system `into` as `into_kind`. The three kinds
(`from_kind`, `into_kind`, the route's `entry`) name one entry. Allowed shapes:

| Shape | Example | Rule |
|---|---|---|
| one to one | `counts.add` kiosk (foreign) → tally (own) | the usual case |
| one to many | one kind routed to two systems | one route per target |
| many to one | `reply.rows` from five subsystems of two systems into Front's one `reply.rows` kind | several routes with one (`into`, `into_kind`) |
| into an own kind | tally's `roll.present` into kiosk's own `roll.present` | `into_kind` may be an external kind of a subsystem of `into`, not only a foreign one |

Two routes with one (`from`, `from_kind`, `into`) are refused: one record would arrive twice. A RECEIVED record is
never routed on; only EVENT records are.

A route is **new to a file** when the last OPEN record does not list it. A new route starts at the end of the file
(its `since` is the synced end before the new OPEN group), so a new route never replays history by accident. A
**backfill** route starts at the first record after the imported range instead, and is allowed only into a
system that the last OPEN did not list (a new system); a backfill route into a system already in the file is
refused at open (`EVHOST_LINKS`), because its cursor would have to move back over records other routes already
delivered. Ruling L accepts this.

Every OPEN record stores the full route table with each route's `since` (section 8.3). Recovery matches it to this
build's routes; verification replay builds its model routes from it, so a route that a later build removed does
not make an older file fail replay (R2-12).

**A removed route with undelivered records stops the open** (T518b, merged; until then a known limit found by the
implementer of `lib/rt/evlink`). When a new build leaves out a route that the last OPEN listed while records of its
`from_kind` wait untaken by its target, `evlink_begin` returns `EVLINK_DROPPED` and the host refuses the open
with `EVHOST_LINKS`, nothing written (3.9 "The removed-route search"). Before T518b such records were passed over
silently. A route whose target has taken everything it carries is removed without a finding.
The model cursor of replay finds a RECEIVED that names the wrong record, but it uses the same route lookup as the
host, so a fault in that lookup would mislead both alike; section 11's `cross_system_delivery_is_exactly_once`
therefore matches routes itself.

### 6.5 System-scope selectors

`ev_system.shared` lists instances of fold-only modules (`systems/<S>/shared/<module>`): no handler rows, no slots.
Their selectors fold external kinds only (of any subsystem of S, of S's foreign catalog, or `rt`), and every module
of every subsystem of S may read them. A read resolves in the reader's own subsystem first, then among the
system-scope selectors; a system-scope module reads system-scope selectors only. A copy of another system's state is
such a selector over that system's external events as they arrive on a link (ruling F3). System-scope instances are
numbered after all subsystem instances, and they do not count against the five subsystems or the twenty instances of
a subsystem.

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
| every named slot resolves; binds name kinds of the system whose entry is the slot's; a bind to another subsystem's kind only on a slot used by fold rows alone; open slots only in emit rows | `slot-unresolved` |
| every row's entry is the entry of its kind after relocation; `least` equals the entry's fixed size | `entry-mismatch` |
| an instance of scope s touches internal kinds of scope s only; a system-scope selector folds external kinds only | `internal-event-crosses-subsystem` |
| a module appears at most once per subsystem | `name-twice` |
| every instance has its own state object: no two state ranges of the application overlap, in one system or in two | `state-shared`, refused by `evplan_build` with `EVPLAN_STATE_SHARED` (3.7), not a wiring finding |
| a module name belongs to one module object per system, across its subsystems and its system scope; the same generic module may have an instance in several subsystems (ruling S3) | `module-name-clash` |
| routes: kinds external, one entry, no duplicate delivery | `route-malformed` |
| a routed-in kind has a reader in its target; a route's kind is stored as an EVENT in its source; a foreign-kind input is routed out | `routed-without-reader`, `route-without-source`, `foreign-input-without-route` of `evplan_build` (3.7) |
| reads: own subsystem or system scope | `read-outside-subsystem`, `selector-unknown` |

## 7. Interim checks

All checks are written so that the gate can take them over: the C checks keep running inside the product; the
Python checks are the gate's G1, G3 and G4 judges in waiting, reading the same files the gate will read.

| Check | Where it runs | Reads | Fails on |
|---|---|---|---|
| Wiring | `evplan_build` (which runs `evreach_check`, itself running `evwire_check` first, then its own rules and the bound) inside `evhost_open`, `evreplay_run`, `evtest_open`; the c_test `apps/<app>/app/tests/<app>_wiring_test` of every application; fixtures in `lib/rt/evwire/tests`, `lib/rt/evreach/tests` and `lib/rt/evplan/tests` | the C declarations | every finding of 7.1 and the own rules of `evplan_build` (3.7) |
| Catalog lock | the c_test `<catalog dir>/tests/<name>_lock_test` of every catalog of every form; `tools/evlock.py lint`, `check`, `grows <base>` | the descriptor rows, the struct text, the lock files with their range lines, the lock files on the base commit | 7.3 |
| Border | `tools/evborders.py` | `tools/evscopes.toml`, every `BUCK` under `systems/`, `apps/` and `lib/mod`, `lib/drv`, `lib/edge`, `lib/view`, `lib/rt`, the module sources | 7.4 |
| Memory unchanged by handlers | the step engine, with `check_states`, in every test except the performance targets; the host before each commit | around each handler call: the state objects of the application, the step's bytes before the call, a 4,096-byte guard window past its records, scratch past the module's size, the plan; around each fold call: the plan, the step's records, the window, every state but the fold's selector; at step end: every record's seal and the area past the step; the group before commit | `EV_REFUSED_STATE_CHANGED`, `EV_REFUSED_SEAL_BROKEN`, `EV_REFUSED_INVALID_EMIT`, `EVHOST_DAMAGED` |

`tools/wave5-check.sh <base-rev>` runs `evlock.py lint`, `evlock.py check`, `evlock.py grows <base-rev>` and
`evborders.py`, and exits non-zero on any finding. The lead runs it against the integration branch before every
merge, next to the tests in both modes (ruling H1); a task runs it too, but its result does not replace the
lead's. The C checks run in every test run, so an agent cannot pass its tests with a broken wiring or a stale lock;
the Python checks compare with the base commit, so a lock edited to match a changed struct fails at merge.

### 7.1 The wiring check

`evwire_check` returns the first of findings 1 to 16 in this order; `evreach_check` runs `evwire_check` first and
then returns the first of 17 to 22 (section 3.14); `evplan_build` calls `evreach_check`, applies its own rules
(3.7) and then checks 23 to 25 on the built plan (section 3.6). The names are those of revision 3;
revision 5 adds finding 16, `module-name-clash` (ruling S3), as the last of `evwire_check`, and moves revision 4's
findings 16 to 24 to 17 to 25.
"Strict only" findings are skipped in `EVWIRE_BENCH`.

| # | Finding | Name | When |
|---|---|---|---|
| 1 | `EVWIRE_ARG` | `declaration-malformed` | NULL where a pointer is needed; a list NULL with a count; a row with a NULL thunk; a row with a NULL entry other than an emit row of an open slot; an instance with a NULL state and `state_bytes > 0` |
| 2 | `EVWIRE_TOO_MANY` | `too-many` | a limit of `evdecl.h` passed: systems, subsystems, instances per subsystem, system-scope instances, handlers, emits, `most` 0 or above 64, reads, selectors, folds per selector, slots, binds, routes, inputs, outlets; `state_bytes` or `scratch_bytes` above the cap |
| 3 | `EVWIRE_NAME` | `name-malformed` | a system, subsystem, module or selector name breaks the grammar or its prefix rule (section 6.3): a system-scope module's first word is not its system's name, in bench mode too; a subsystem catalog's name does not end in `.<subsystem>`; a subsystem named like a library its system's catalogs list |
| 4 | `EVWIRE_NAME_TWICE` | `name-twice` | two systems or two subsystems of a system with one name; two instances with one module name in a subsystem or at system scope; two selectors with one name in a subsystem; a system-scope selector named like any other selector of the system |
| 5 | `EVWIRE_CATALOG` | `catalog-layout` | `evcat_check` fails on `rt`, a subsystem catalog or a foreign catalog (`report.catalog`) |
| 6 | `EVWIRE_SCOPE` | `scope-taken` | two subsystems of a system with one scope; a subsystem catalog whose scope is not 1 to 5; a foreign catalog whose scope is not 15 |
| 7 | `EVWIRE_ENTRY_CLASH` | `entry-name-clash` | two different entry objects with one name among the catalogs of one system |
| 8 | `EVWIRE_FOREIGN` | `foreign-not-owned` | strict only: a foreign entry that no subsystem catalog of another system lists, or that a subsystem catalog of its own system lists |
| 9 | `EVWIRE_INSTANCE` | `instance-malformed` | section 6.7 |
| 10 | `EVWIRE_SLOT` | `slot-unresolved` | a slot kind past the module's slots; a named slot that does not resolve; a bind past the slots, to a kind with no entry, to a kind whose entry is not the slot's, or twice to one kind; a bind to a kind of another subsystem on a slot that a handler row or an emit row uses; an open slot outside an emit row; a slot row whose entry is not `slots[i]` |
| 11 | `EVWIRE_UNKNOWN_KIND` | `kind-unknown` | an absolute kind in a row, input, outlet or route with no entry in its system |
| 12 | `EVWIRE_ENTRY_MISMATCH` | `entry-mismatch` | a row, input, outlet or route whose entry is not the entry of its kind after relocation; `least` not equal to the entry's `fixed_bytes` |
| 13 | `EVWIRE_RUNTIME_KIND` | `runtime-kind` | a handler row of a scope-0 kind other than `rt.started` (and, after T516c, `rt.step_refused`, which a module handles only as a refusal routed back to it, 9.4); any emit of a scope-0 kind; an input, outlet or route naming a scope-0 kind |
| 14 | `EVWIRE_HANDLER_TWICE` | `handler-twice` | two handler rows of one instance, or two fold rows of one selector, that resolve to one kind; one kind twice in a row's emits after relocation |
| 15 | `EVWIRE_INTERNAL_CROSSES` | `internal-event-crosses-subsystem` | an instance of scope s handles, emits or folds an internal kind of scope t ≠ s (1 to 5); a system-scope selector folds an internal kind; a route names an internal kind |
| 16 | `EVWIRE_MODULE_CLASH` | `module-name-clash` | two different `ev_module` objects with one name among the instances of one system, subsystem and system-scope instances together (ruling S3); `subsystem` and `instance` name the later instance, `other` the earlier one's number across the system (section 3.7). The same module object in several subsystems is not a clash; two instances with one module name in one subsystem or both at system scope are finding 4 |
| 17 | `EVWIRE_UNKNOWN_SELECTOR` | `selector-unknown` | a read names no selector of its subsystem, of any subsystem, or of the system scope |
| 18 | `EVWIRE_READ_OUTSIDE` | `read-outside-subsystem` | a read names a selector of another subsystem that is not system-scope; a system-scope reader names a subsystem's selector (it may read system-scope selectors only) |
| 19 | `EVWIRE_READ_SIZE` | `read-size` | a read's `bytes` differs from the selector's |
| 20 | `EVWIRE_ROUTE` | `route-malformed` | `from` or `into` out of range or equal; `from_kind` not an external kind of `from` (subsystem or foreign); `into_kind` not an external kind of `into`; the kinds' entries and `entry` not one object; two routes with one `from`, `from_kind` and `into`. `system` names the end at fault (`from`, else `into`; `from` for equal ends and a repeat). The clauses on kinds and entry cannot fire after `evwire_check` passed (findings 11 to 13, 15) and are kept so the check holds alone (3.14) |
| 21 | `EVWIRE_CROSS_WITHOUT_LINK` | `cross-system-without-link` | strict only: an instance of S emits a foreign kind with no route from S, or a handler or fold row of S consumes a foreign kind that no route delivers into S; after T516c a fold row of a foreign kind that a route carries out of S passes, since it folds S's own emitted records (ruling AE1: a forwarding module remembers its request by the request record itself) |
| 22 | `EVWIRE_NO_SUBSCRIBER` | `event-without-subscriber` | strict only: a kind an instance of S emits, an input of S, or a kind a route delivers into S, with no handler row, fold row, route from S or outlet of S, whose entry is not `EV_RECORDED_ONLY` (a routed record nobody consumes would be stored and never read, R2-13). A route from S counts here even for a routed-in kind; `evplan_build`'s `routed-without-reader` closes that case (3.7) |
| 23 | `EVWIRE_CYCLE` | `cascade-cycle` | the graph with an edge k → j for every handler reference of k whose row may emit j has a cycle; `kind` is a kind on it |
| 24 | `EVWIRE_STEP_BUDGET` | `step-budget-exceeded` | strict only: for some start kind of S (below), its bound plus `EV_STEP_REFUSAL_BYTES` exceeds `step_bytes`; `bytes` is the bound, `limit` the budget |
| 25 | `EVWIRE_INBOX` | `inbox-too-small` | `step_bytes` 0 or above `EV_MAX_STEP_BYTES`; a system with inputs whose `inbox_bytes` is below `evplan_largest_input` or above the cap, or whose `inbox_inputs` is 0 or above `EV_MAX_INBOX_INPUTS`; a system without inputs whose `inbox_bytes` or `inbox_inputs` is not 0 |

Section 3.5 lists the choices T515a made where this table left room (row numbers in `other`, NULL names, finding
4 against 16, empty selectors, binds, routes out of range, an application with no systems); they are the contract.
Four rules are not wiring findings but results of `evplan_build` (section 3.7), because the finding enum of 3.5
is frozen and every application reaches a host, a replay or a bench only through `evplan_build`: overlapping
state objects (`state-shared`, `EVPLAN_STATE_SHARED`) and, in strict mode, the link rules: a kind routed into S
that no handler, fold or outlet of S takes (`routed-without-reader`, `EVPLAN_ROUTED_UNREAD`), a route whose source
system never stores its kind as an EVENT record (`route-without-source`, `EVPLAN_ROUTE_UNFED`), and an input of a
foreign kind that no route carries out (`foreign-input-without-route`, `EVPLAN_FOREIGN_INPUT`).

The caps of ruling F4 belong to finding 2, `too-many`, of the C wiring check and not to `tools/evborders.py`: at
most `EV_MAX_SUBSYSTEMS` (5) subsystems per system, `EV_MAX_INSTANCES` (20) instances per subsystem with generic
instances counted, and `EV_MAX_SHARED` (8) system-scope instances. They count instances, and a generic module has
one directory and many instances, so a count of directories would miss them. T515a has a fixture for each.

### 7.2 The bound

For a kind `k` of system S, `rec(k)` is `48 + round8(fixed + tail max)`. The cascade bound is `C(k) = rec(k) + Σ over
handler references h of k, Σ over the emits (j, most) of h's row after relocation: most × C(j)`, computed without
recursion in reverse topological order (Kahn's algorithm over the graph of finding 23, using the plan's `bound` and
`pending` fields), with saturating 64-bit sums. The start kinds of S and their bounds:

| Start kind | Bound |
|---|---|
| every declared input, and `rt.started` | `C(k)` |
| every kind a route delivers into S | `C(k) + 16` (a RECEIVED record is 16 bytes longer) |
| a routed `rt.step_refused` | `64 + 32 = 96` when no module of S handles kind 0 (folds add nothing); after T516c, when one does (a refusal routed back, 9.4), `max(96, C(0) + 16)` |

This is `step-budget-exceeded` of G5 as a byte count and finding 23 its `cascade-cycle`; both replace today's start-up
rules (`RXW_RANK_CYCLE`, `RXW_QUEUE_BOUND` in `lib/rt/rxwire/rxwire.h`). The sample's bounds, each plus 80 for a
refusal, against 1,024: kiosk `desk.ask` 328, `rt.started` 152, routed `counts.added` 160, `counts.refused` 152,
`roll.present` 112, routed refusal 168 since T525c (the desk handles kind 0: `C(0)` = 80 + 72 for one `desk.answer`,
plus 16; 96 before); tally routed `counts.add` 256, `rt.started` 152, routed refusal 96. The kiosk inbox needs `8 + 48
= 56` bytes and has 8,192; it holds at most 64 inputs, so its drain bound is `64 × 1,024 = 65,536` bytes (8.7).

### 7.3 The catalog lock check

| Part | Where | What it proves |
|---|---|---|
| layout | `evcat_check` in the lock test | no implicit padding, aligned fields, fixed part at most 256, roles and tail rules, the 64 KB cap; offsets come from `offsetof`, so the compiler confirms them |
| lock matches catalog | `evcat_lock_check` in the lock test | the lock file equals what the rows hash to, and its range lines equal the rows' ranges: `entry-changed`, `entry-removed`, `entry-reordered`, `range-changed`, `lock-stale` |
| rows match structs | `tools/evlock.py lint` | in each catalog `.c`, every field row's name equals the member in its `offsetof` (dotted for nested structs), its scalar equals the member's type (`uint8_t` … `int64_t`, `char`), its `count` the array length, and the rows list every leaf member in struct order; findings `row-name`, `row-type`, `row-count`, `row-missing`; a catalog's `.name` that is not `<S>.<B>` under `systems/<S>/<B>/catalog`, `<S>.foreign` under `systems/<S>/foreign` or `<L>` under `lib/mod/<L>/catalog` is `catalog-name-path` (revision 5); an entry defined in a catalog whose prefix it does not carry is `library-entry-redefined` |
| hash from the struct text | `tools/evlock.py check` | an independent Python implementation builds the canonical text from the struct text (flattening nested structs) and the rows' roles and tail data, and compares the hashes and the range lines with the lock; a library entry's hash and range lines must equal its library lock's (`library-hash-mismatch`, `library-range-mismatch`). The C and Python implementations must agree, which is what the gate's G3 scanner will do |
| only grows | `tools/evlock.py grows <base-rev>` | the entry lines of every lock file on the base commit are, line for line, a prefix of the current entry lines; a removed lock file fails (`lock-not-extending-base`). Ranges may only widen (ruling M3): a field bounded on the base must now be unbounded or have a `low` no higher and a `high` no lower; a field unbounded on the base must stay unbounded, since adding a bound tightens (`range-tightened`). Tightening needs a new entry |

A catalog of any form without a lock file or without a `*_lock_test` target in its `BUCK` is a finding of
`tools/evborders.py` (`catalog-without-lock`). Lock growth is enforced when the lead runs the script before a merge
(R21): inside its own task an agent could regenerate a lock and pass its tests, and the merge step is what stops
that.

### 7.4 The border check

`tools/evscopes.toml` (product-owned now; G1's gate-owned scope file later, with the same content), its border part
as merged (the `[limits]` part that follows it is `tools/evlimits.py`'s, `plan/wave5.md` section 2):

```toml
[[application]]
name = "demo"
root = "apps/demo"
systems = [{ name = "kiosk", root = "systems/demo_kiosk" }, { name = "tally", root = "systems/demo_tally" },
           "systems/demo_front"]
[[application]]
name = "club"
root = "apps/club"
systems = ["systems/venue", "systems/money", "systems/outside", "systems/front"]

[libraries]
module_may_use = ["lib/rt/evcontract", "lib/rt/evdecl", "lib/base/core", "lib/fmt", "lib/ds", "lib/view",
                  "lib/mod/*/catalog"]
test_may_use = ["lib/rt/evtest", "lib/rt/evcat", "lib/rt/evplan", "lib/rt/evwire", "lib/sim", "lib/mod"]
driver_may_use = ["lib/rt/evhost", "lib/rt/evcontract", "lib/mod/*/catalog", "lib/edge", "lib/fmt", "lib/io",
                  "lib/base"]
edge_may_use = ["lib/fmt", "lib/io/rs256", "lib/view/caller", "lib/mod/*/catalog", "lib/base"]
view_may_use = ["lib/fmt", "lib/base", "lib/mod/*/catalog", "lib/rt/evcontract"]
runtime_may_use = ["lib/base"]

[legacy]
roots = ["systems/club", "lib/rt/ev", "lib/rt/elog", "lib/rt/dlog", "lib/rt/mbox", "lib/rt/rx", "lib/rt/rxindex",
         "lib/rt/rxwire", "lib/rt/sel"]
```

An application's system is `systems/<dir>`, the system named `<dir>`, or `{ name = "<name>", root = "systems/<dir>" }`
(T522c: the demo's systems `kiosk` and `tally` live in `systems/demo_kiosk` and `systems/demo_tally`); one root has one
name and one name one root, and `evlock.py lint` checks a catalog's system word against that name
(`catalog-name-path`). **The club application** (ruling AI2, merged at 9f7ddb4): the lead added the `club` entry, its
root `apps/club` and its four systems `systems/venue`, `systems/money`, `systems/outside` and `systems/front` once,
before phase 3, with the lines `port.md` revision 6 gives (its 4.8), together with `lib/fmt/euro`, `tools/convert`,
`tools/bench`, `tools/lake` and `tools/loggen` in the limits' `checked` list; it reported 0 findings before any club
package existed. The rule that only T562b and T563d edit the file held for phase 2; in phase 3 the lead edits it, at
merge, with the lines a design gives, and no port task does. **Tests may use `lib/mod`** (ruling AM2, merged at
2f01d11): `test_may_use` gained `lib/mod`, so a module's test may compose real generic modules (`host.md` 4.13 tests
`signin.fetch` with `outcall.queue`); product code is unchanged, and a module still may not depend on another module.

Each list entry is a path prefix: it allows that directory and everything under it, and `*` matches one path part.
The lists bound a target's direct `deps` and `exported_deps`. The last three lists are new in revision 4: they are
`host.md`'s include lists for drivers, edge libraries and view libraries (its section 12, ruling P Q2b and Q7),
written in this file's prefix form (`lib/fmt/**` there is `lib/fmt` here). A target may also use targets under its
own kind's root: a driver other drivers, an edge library other edge libraries, a view library other view libraries.

Revision 5 adds three things. `runtime_may_use` bounds the packages under `lib/rt` (kind "runtime", own root
`lib/rt`): the runtime uses `lib/base` (`core`, `ports`) and other runtime packages; mbedTLS comes from the `gate//`
cell, which no list bounds. The eight runtime packages that predate wave 5 join `[legacy] roots`, so a legacy root
is now a system or application root or `lib/rt/<word>`; their targets are counted, not checked. And the test rule:
a test target (`c_test`, `c_fuzz`, `c_perf`, `c_mutants`) of every kind may use `test_may_use` and its own kind's
root, besides what a target of its kind may use. For a module that is `module_may_use` and the modules of its own
subsystem (ruling G7, as before); for a driver, edge library, view library or runtime package it is its kind's list,
so such a test is checked against that list, `test_may_use` and its kind's root.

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
| `lib/mod/<L>/<M>`, `<M>` not `catalog` | generic module (ruling AM1, merged at c7156ae) | every rule of `lib/mod/<L>`; `<m>` is the last directory, so its glue is `src/<M>_glue.c` (`lib/mod/mcpserve/reply` has `src/reply_glue.c`); a package one level deeper (`lib/mod/<L>/<M>/<X>`) has no scope (`target-without-scope`) |
| `lib/drv/**` | driver | may use `driver_may_use` and other drivers; no module may use it |
| `lib/edge/**` | edge library | pure; may use `edge_may_use` and other edge libraries; only drivers may use it |
| `lib/view/**` | view library | stateless; may use `view_may_use` and other view libraries; modules may use it |
| `lib/rt/<M>` | runtime | may use `runtime_may_use` and other runtime packages; modules reach it only through `module_may_use` (`evcontract`, `evdecl`), drivers through `driver_may_use`; legacy packages counted, not checked (revision 5) |

`tools/evborders.py` reads each `BUCK` with Python's `ast` (Starlark parsed as Python syntax; `deps` and
`exported_deps` must be literal lists) and reports:

| Finding | When |
|---|---|
| `target-without-scope` | a target under `systems/` or `apps/` in no declared system or application root, or under `lib/mod` deeper than `lib/mod/<L>/<M>` |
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
| `library-reaches-outside` | a target under `lib/drv`, `lib/edge`, `lib/view` or `lib/rt` (outside `[legacy] roots`) depends on something outside its kind's list and its kind's own root, and for a test target also outside `test_may_use` (new in revision 4; `lib/rt` and the test rule in revision 5) |
| `module-too-large` | a package with more than 2,000 code lines: the `*.c` and `*.h` files of its directory and its subdirectories, without `tests/` and without a subdirectory that has its own `BUCK`; a code line is one with anything but white space once comments are blanked. Every package the check scans, of every kind, legacy roots excepted (new in revision 5) |
| `generic-absolute-kind` | in a glue file under `lib/mod`, a kind written as a number or as a constant of a catalog other than `rt` instead of a slot; only `EV_KIND_STARTED` and the other runtime kinds may appear absolute (R2-9) |
| `module-basename-twice` | two module, system-scope module or generic module packages that one application links (those under its systems' roots and every one under `lib/mod`) with one last directory name: they would define the same C symbols in one link (`port.md` D50, ruling AI3; T600f, merged at 4b522d0). Catalog, foreign and system directories are not modules; legacy roots and packages of no application are not counted. One finding per name, at the first package's `BUCK`, naming every package and the application |

The source rules are textual and rely on the fixed shape and on the fixed parameter names `view` and `out`.

**One module object per kind: a numbered glue family (T522e, then T558b; proposed).** The check takes exactly one
glue file per package, `src/<m>_glue.c` with one descriptor (a second `descriptor` item is `glue-shape`), and reads no
other source for descriptors. `lib/mod/call` needs sixteen module objects, `call.unwrap_1` to `call.unwrap_16`, one per
envelope kind, because a handler row's kind is fixed in its descriptor (the sixteen kinds `call.request_1` to
`call.request_16`). T558 put unwrap 1 in `src/call_glue.c` and the other fifteen descriptors, with their own handler, emit,
fold, selector, read and slot tables and their own thunks, in `src/call_modules.c`, which the check never reads:
fifteen of sixteen descriptors escape `glue-shape`, `thunk-entry-mismatch`, `glue-read-mismatch`,
`glue-emit-undeclared` and `generic-absolute-kind` (the notes of T558). Two ways were open:

- (a) **The check learns a numbered family** in one package: `src/<m>_glue_<n>.c` for n = 2, 3, ..., each a glue
  file of 5.2 holding one more descriptor. A change to `tools/evborders.py` and its tests, and a move of fifteen
  blocks of `lib/mod/call` into fifteen files; nothing in the runtime, the contract or the wiring check changes.
- (b) **A handler row gains an open slot for its input kind**, bound by the system declaration, so one module object
  is instantiated sixteen times. That changes the frozen `evdecl.h` meaning of a handler row (an open slot is allowed
  only in an emit row, finding 10), `evwire` (findings 10 and 12), `evplan`'s relocation and bound (a handler
  reference known only after binding), `evstep`'s dispatch, the glue shape (a handler row with `.entry = NULL` has no
  struct for `thunk-entry-mismatch`, and the entry a handler's slot names is what lets the wiring check prove the
  thunk's type). Each of the four systems would then bind its own envelope kind to one shared `call.unwrap`.

**Chosen: (a).** It is the smaller change, it keeps every descriptor checked by exactly the rules that check
`src/<m>_glue.c` today, and a generator can still produce every file (a family is N glue files from one declaration
with N entries). (b) would reopen merged runtime contracts for one library. To close the escape for good, the check
also refuses what T558 did: a descriptor or a table of 5.2 in a module source that is not a glue file.

The rules (T522e):

1. **Family files.** In a module, system-scope module or generic module package, `src/<m>_glue_<n>.c` with `n`
   written in decimal without a leading zero, `n` from 2 to 16 (`EV_MAX_SYSTEMS`: the call family has one member per
   system number, the largest family there is), is a family member; the members' numbers are exactly 2 to N (no
   gap). `src/<m>_glue.c` is member 1 and must exist. Any other `src/*_glue_*.c`, and a member out of order (a gap,
   `_1`, `_02`, `_17`), is `glue-shape`. Member files go through `raw-contract-call` like any non-glue source,
   since they hold no accessor (rule 2), so they need no exemption.
2. **What a member holds.** The items of 5.2 with `<m>` the package's last name, as in `src/<m>_glue.c`: handler and
   fold thunks (static, calling the module's one `<m>_on_<event>` and `<m>_<selector>_on_<event>`), emit tables,
   one handler table, fold tables, one selector table, one read table, one slot table, and one descriptor named
   `<m>_<n>_module` with the file's own `n`; its `.state_bytes` is `sizeof(<m>_state)` or 0, as for member 1. A
   member may not hold the slot enum, an accessor, an emit function or `<m>_emit_slot`: those are defined once, in
   `src/<m>_glue.c` (and `src/<m>_glue.h`), and serve every member. Anything else is `glue-shape`.
3. **What is checked in each member**: the shape (rule 2); `thunk-entry-mismatch` for its handler and fold rows;
   `generic-absolute-kind` for its rows when the package is under `lib/mod`; `glue-read-mismatch` of every accessor
   of member 1 against the member's read table (its thunks call the same handlers, which read through those
   accessors); `glue-emit-undeclared` of every kind member 1's emit functions reserve against the member's emit
   rows, and, when member 1 has `<m>_emit_slot`, an emit row with `.entry = NULL` in the member.
4. **The new finding `declaration-outside-glue`**: in a module, system-scope module or generic module package, a
   source other than its glue files (`src/<m>_glue.c` and its members; `tests/` and subdirectories with their own
   `BUCK` excluded) that defines an object of type `ev_module`, `ev_handler`, `ev_fold`, `ev_selector`, `ev_read` or
   `ev_emit`, or a slot table `const ev_entry *const <name>[]` (textual: such a type at the start of a definition
   with `=`; an `extern` declaration in a header is not a definition). On the merged tree it reports
   `lib/mod/call/src/call_modules.c` and nothing else; catalog packages, system declarations and `apps/` (the exit
   check's test variants) are not module packages.

`<m>.h` declares `extern const ev_module <m>_<n>_module;` for each member; D50's list of a module's external names
gains `<m>_<n>_module`.

**T558b**, after T522e: `lib/mod/call/src/call_modules.c` is removed and its fifteen descriptors become
`src/call_glue_2.c` to `src/call_glue_16.c`, member n holding the static thunks `call_thunk_request` and
`call_starts_thunk_started`, the slot table `{&call_request_<n>_entry, &call_asked_entry}`, its emit, handler, fold,
selector and read tables and `const ev_module call_<n>_module` named `"call.unwrap_<n>"`. The symbols
`call_unwrap_2_module` to `call_unwrap_16_module` become `call_2_module` to `call_16_module`; `call_module` stays
unwrap 1. Behaviour, state, the catalog and `call.lock` are unchanged. The package grows from about 440 to about
1,000 code lines (fifteen files of about 45), under the 2,000 of `module-too-large`. `port.md` D48 and its rows T650b
and T676b use the new names (`call_2_module` for Money, `call_3_module` for Outside).

**Merge order.** T522e alone would make `tools/wave5-check.sh` fail on the tree (`declaration-outside-glue` on
`call_modules.c`), and T558b alone would move the fifteen into files nothing checks yet. So T558b's worktree merges
T522e's branch first, and the lead merges the two as one batch and verifies once (as ruling AJ2 does for Front's
table): before the batch the fifteen are unchecked, after it every descriptor is checked and the tree is clean.

### 7.5 Handlers write only their reservations

With `check_states`, the step engine checks around every handler call that the handler wrote nothing but the
payload of its open reservations (section 3.8, "Memory a handler may not write", as merged with T517b): the state
objects of every system (CRC-32C digest, `EV_REFUSED_STATE_CHANGED`), the step's bytes before the call (digest, so
a record changed and resealed by the module is caught too, `EV_REFUSED_SEAL_BROKEN`), a 4,096-byte guard window
past what the call committed (must be zero, `EV_REFUSED_INVALID_EMIT`), the scratch past the module's declared size
(zeroed before, must be zero after, `EV_REFUSED_STATE_CHANGED`) and the plan's object and tables (digest,
`EV_REFUSED_STATE_CHANGED`). Around every fold call it checks that the fold wrote nothing but its own selector's
bytes: the plan, the step's records, the guard window after them and every other state. When the step ends, the
same flag verifies the seal of every record of the step again and that the area past the step's last record is
zero (a far stray, refused naming no instance). The host checks the earlier steps of a group with one digest
before each commit (`EVHOST_DAMAGED`). A handler can reach this memory only by a const-dropping cast
(`-Wcast-qual` stops it), an integer round trip or a stray write; the checks catch all three in every test. A
checked call costs about 30 µs with the lab's 5 KB plan, mostly the plan digest, and the area two passes per step
(3.8 gives the figures and the limit this sets on large plans); the digests are 32 bits (64 for states), enough for a
check against defects. `evtest` always sets the flag; every test of section 11 sets it except
`demo_perf` and `demo_bench`, which measure production and leave it off, as production does. Ruling H2 asked for it
in the sanitizer build only; the runtime cannot tell the build mode without the preprocessor, so the flag stands in
for it, which ruling L accepts.

The new cases use existing refusal reasons, chosen by what was broken: a record (`EV_REFUSED_SEAL_BROKEN`, now
naming the calling instance), bytes outside the call's records in the area (`EV_REFUSED_INVALID_EMIT`, with
`emit_kind` `EV_NO_KIND`), or memory the handler may only read (`EV_REFUSED_STATE_CHANGED`). The refusal names the
module and the handled kind, which is what a developer needs; a new reason would widen `reason` beyond 1 to 9, and
so change the merged `evdecl.h`, `runtime.lock` and its lock test, and the refusal tables `host.md` and `port.md`
cite, for no difference in what any caller does. Without the flag, production keeps the guarantee 3.8 states:
every record byte is written by the engine or inside an open reservation, so a stray write never enters a later
record.
T517c is different and adds reason 10, `EV_REFUSED_BLOB_WINDOWS` (3.8 "Blob windows", ruling AC3): its check runs
in production too, where the stored record is all an operator has, so it names its cause.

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
| 24 | 8 | the file value: 64 random bits from `ports_random_t` at creation (ruling M1) |
| 32 | 28 | zero |
| 60 | 4 | CRC-32C of bytes 0 to 59 |

It is written once, with `replace`, when the file is created. The file value never appears in an event: no
function returns it, the runtime never copies header bytes into a record, and a tool that copies raw file bytes
(a dump, the lake writer) must not copy them into events either. It is what makes a COMMIT unforgeable from inside
a payload (8.4). The format version stays 1: phase 1 has written no file yet.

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
| RECEIVED | `origin_seq u64` at 16, `origin_offset u64` at 24, head at 32, payload at 64, zero padding; the head's `time_us` is the origin record's (decision 10), so the origin's time needs no field of its own | `64 + round8(len)` |
| OPEN | the body (8.3) at 16, zero padding | `16 + round8(body bytes)`, body at most 32,768 |
| COMMIT | `group_bytes u32` at 16, `records u32` at 20, `group_number u64` at 24, `file_value u64` at 32 | 40 |
| IMPORT | the body (8.3) at 16, zero padding | `16 + round8(body bytes)` |

A record is valid when: `size` is at least 16, a multiple of 8, at most `RAWFILE_MAX_RECORD_BYTES`, and fits the
bytes present; the CRC matches; the type is known; zero fields are zero; for EVENT and RECEIVED the head's
`reserved` is 0, `len` at most `EV_MAX_PAYLOAD_BYTES`, `size` equals the formula and padding is zero; for RECEIVED
the origin system is not 0 and not its own system; for COMMIT `size` is 40, system 0 and `file_value` equal to the
header's. Event records carry their `seq`, so nothing else numbers them. All arithmetic on sizes and offsets is
64-bit.

### 8.3 OPEN and IMPORT bodies

The OPEN body, written by the host at every start:

| Offset | Bytes | Field |
|---|---|---|
| 0 | 2 | system count `n` |
| 2 | 2 | route count `r` |
| 4 | 4 | zero |
| 8 | 8 | start number: the count of OPEN records in the file, this one included |
| 16 | per system | 48 bytes of name, zero-padded; `u64` link position (the offset its cursor examines next); `u16` catalog count `c`; `u16` outlet count `o`; 4 zero bytes; then `c` × {`u16` scope, 2 zero bytes, `u32` entry count, 32 bytes chain head}; then `o` × `u16` outlet kind, zero-padded to 8 |
| after the systems | `r` × 16 | `u16` from system number, `u16` from kind, `u16` to system number, `u16` to kind, `u64` since |

The catalogs of a system are listed in scope order: 0 (`rt`), its subsystems, 15 (foreign) when it has one. The
outlets are the system's declared outlets in declaration order; `rt.step_refused` is implied and not listed. The
routes are this build's routes in declaration order. The largest body is `16 + 16 × (64 + 7 × 40 + 512) + 256 ×
16 = 17,808` bytes, so `RAWFILE_MAX_BODY_BYTES` grows from 16,384 to 32,768 (revision 2's largest body, without
outlet sets, was 9,616). The demo's body is `16 + (64 + 3 × 40 + 8) + (64 + 2 × 40) + 4 × 16 = 416` bytes, an OPEN
record of 432.

The IMPORT body, written by a converter (section 10.3):

| Offset | Bytes | Field |
|---|---|---|
| 0 | 2 | system count `n` |
| 2 | 2 | state: 1 begun, 2 ended |
| 4 | 4 | zero |
| 8 | `n` × 8 | for an ended mark, the last imported `seq` of each system, 0 for none |

A begun mark has system count 0, so its body is 8 bytes and its record 24. It is the only record of the first group
of the file, and `rawfile_open` with `import` writes it, with that group's COMMIT, in the same `replace` that writes
the header: 64 + 24 + 40 = 128 bytes, all or nothing (ruling Q3). An ended mark is the only record of its group and
closes the imported range; `import_end` is the end of that group, after its COMMIT. A file with a begun mark and no
ended mark holds a conversion in progress or an interrupted one (ruling M5); since the begun mark exists from the
file's first durable moment, no window remains in which a converted file looks like an ordinary empty one (R3-3).

### 8.4 Reading, torn tails and corruption

The reader walks records from byte 64, keeping `C`, the end of the last committed group (64 at first), `N`, the
number of that group (0 at first), and the records since `C` in its buffer. A valid COMMIT at `p` whose
`group_bytes` equals `p - C`, whose `records` equals their count and whose `group_number` is `N + 1` closes a
group: its records are visited in order, `C` moves past the COMMIT and `N` grows by 1. A COMMIT that does not
match in any of the three is an invalid record at `p` (ruling C2).

A **COMMIT frame** below is 40 bytes at an 8-aligned offset that parse as a COMMIT record with a valid CRC **and
carry the file's value** at 32. Bytes that look like a COMMIT but carry another value are not one, wherever they
are (ruling M1).

When the walk meets the end of the file, or an invalid record at offset `p`:

| Situation | Verdict |
|---|---|
| `p` equals the file size and equals `C` | clean end |
| the bytes after `C` are more than `group_max + 40` | `RAWFILE_CORRUPT`, nothing changed |
| some 8-aligned offset in `[C, end)` holds a COMMIT frame (whether or not it matches) | `RAWFILE_CORRUPT`, nothing changed |
| after T514b: no COMMIT verified in the whole file (`C` is 64) and the bytes after it are more than `RAWFILE_FIRST_GROUP_MAX` | `RAWFILE_CORRUPT`, nothing changed (8.4b) |
| otherwise | torn tail: one `truncate` to `C`, `torn_bytes = end - C`; after T514b, only once the bytes are saved (8.4b) |
| a bad header (size below 64, magic, version, sizes, CRC, `group_max` out of range) | `RAWFILE_CORRUPT` |

The reasoning: a host appends a group's records and syncs them, and only then appends and syncs its COMMIT
(decision 25). So a COMMIT frame is on disk only after its whole group was durable; any damage before such a frame
is damage to data that was or could have been acknowledged, and is never cut. Bytes after the last committed group
with no COMMIT frame among them were never acknowledged: whatever the disk kept of them (a prefix, a subset of
pages, zeros where a page was lost), cutting them loses nothing a consumer saw. A host that sees a failed write
stops (decision 28), so at most one unacknowledged group can follow the last COMMIT; a longer tail is damage.
Damage inside an earlier group stops the walk before that group's COMMIT, which the scan then finds, so it is
always `RAWFILE_CORRUPT`, also when a torn group follows it (the two-fault case of R5).

A payload is author-controlled and 8-aligned, so in revision 2 an event whose payload held a well-formed COMMIT
could make a torn group look damaged: the scan found the frame inside the payload, and the host refused to start
(R2-1). A payload cannot hold the file value, which is random per file and never exposed, except by a 2⁻⁶⁴ guess;
so the scan now counts only real COMMIT records.

**Known limit: a damaged last COMMIT** (`decisions.md`, found by the implementer of `lib/rt/rawfile`). If the 40
bytes of the last group's COMMIT record are damaged on disk after it was synced, no COMMIT frame follows `C`, and
the table above calls that group a torn tail and cuts it, although it was acknowledged: its outlets were
delivered, and the next steps reuse its numbers. A torn tail left by a crash at the COMMIT's append looks the same
byte for byte, so the reader cannot tell them apart. What an operator sees: `evhost_open` returns `EVHOST_OK` with
`report.torn_bytes` equal to the whole group plus its 40 COMMIT bytes, and `evreplay` is `SAME` on what remains;
consumers that saw the group's outlets hold answers whose records are gone, and a consumer that drops duplicates
by (system, `seq`) may drop the different record that later takes a reused number. Damage anywhere else is
detected and refuses the open. The cure (a second copy of the COMMIT, or a committed-up-to mark elsewhere) changes
the file format; it is listed in section 14 and must be settled before the format holds real data. After T514b
the cut bytes are kept in the side file (8.4b), so an operator can put the group back; the limit remains that the
runtime cannot tell, and opens on what remains.

### 8.4b A cut never destroys bytes (T514b, merged; rulings AA1, AA2)

A truncation is the only act of the runtime that destroys bytes, and its trigger is a judgement ("these bytes are a
tear") that can be wrong: a damaged last COMMIT, or a header resealed with another file value, which leaves no
COMMIT that verifies (T529b's `resealed_commit_and_header_answer_as_stated`: a 35,640-byte file cut whole, the
host open on an empty file). The rule, for the owner's priority of safety over disk: **the runtime never destroys a
byte of an event file it did not write in the current open.** A cut by `rawfile_open` is made only after the bytes
it removes are saved, whole and synced, in a side file; the truncation back to the synced end after a failed append
(8.6) removes only bytes this open wrote and never acknowledged, and is unchanged.

**The side file** is `<name>.cut` next to the event file (the name is at most 55 bytes, so at most 59; the poison
mark is `<name>.poisoned`), mode 0600, written only with `append_sync`. It is a sequence of cut records, each a
48-byte head followed by the cut bytes, with no padding:

| Offset | Size | Field |
|---|---|---|
| 0 | 8 | magic, the ASCII bytes `rawcut01` |
| 8 | 4 | `crc`: `rawfile_crc32c` of the 8 bytes `{u32 crc of bytes 12 to 47 of this head, u32 crc of the cut bytes}` |
| 12 | 4 | 0 |
| 16 | 8 | `offset`: where the cut begins in the event file (`C`) |
| 24 | 8 | `length`: the bytes cut (`end - C`), at most `group_max + 40` |
| 32 | 8 | `file_size`: the event file's size before the cut (`offset + length`) |
| 40 | 4 | `header_crc`: `rawfile_crc32c` of the event file's 64-byte header as it stands, which names the file without copying its value |
| 44 | 4 | `group_max` of the event file |
| 48 | `length` | the cut bytes, exactly as they were |

All integers are little-endian. The side file may end in a torn record (a crash inside an append); a reader walks
records from 0 and, at a head that is not whole, does not verify or runs past the end, looks for the next `rawcut01`
starting at the NEXT BYTE after that head's first byte, and goes on, reporting the bytes it skipped. Not 8 bytes on:
a head append torn after 1 to 7 bytes is followed by the next open's whole record at that unaligned offset, which an
8-byte stride never finds (the notes of T514b; `lib/rt/rawfile/tests/rawfile_side.c` is the reader that does it
right, and an operator tool follows it). A reader trusts a record only when its `offset`, `file_size` and
`header_crc` fit the event file beside it, since a payload can carry bytes that look like a side record. The runtime
itself never reads the side file's content: no host, no replay, no recovery. The one thing it reads is its size, by
`read_all` with a capacity of 0.

**Order of a cut** (`rawfile_open`, writable, verdict torn tail with `end > C`; as built, `src/rawfile_cut.c`):

1. Read the side file's size by `read_all` with a capacity of 0 (`NOT_FOUND`: 0). If the record, `48 + length`,
   would take the side file past `RAWFILE_CUT_LIMIT_GROUPS × (group_max + 88)` (64 cuts of the largest size), stop:
   `RAWFILE_UNSAVED`. A record that ends exactly at the limit is written. The size found is `saved_at`.
2. Compute both CRCs over the bytes the walk already holds: the walk read `[C, end)` into its buffer to judge the
   tail (at most `group_max + 40` bytes, which the buffer holds), so there is no second read.
3. `append_sync(<name>.cut, head, 48)`, which creates the file and syncs its directory the first time.
4. `append_sync(<name>.cut, bytes, length)`. `opened.saved` is now true and `opened.saved_at` set.
5. `truncate(<name>, C)`. A failure poisons the guard and writes the poison mark `<name>.poisoned`, as a failed
   truncate after a commit does (8.6), and the open fails with the port's error; the bytes are saved. (The open
   before T514b did not poison on a failed cut; "as today" in the proposal was wrong, and the merged code poisons:
   `a_failed_truncate_after_the_save_poisons_as_before`.)

A failure of step 1, 3 or 4 (`E_IO`, `E_NO_SPACE`, `E_NAME`) is `RAWFILE_UNSAVED`: the open fails, the
event file is not touched, the guard is not poisoned (nothing of the event file was written) and `opened.torn_bytes`
says what would have been cut. A read-only open (replay, offline readers) never writes the side file and never
cuts, as today.

**What a crash leaves**, at each point (the crash-point tests of 8.9 kill `simfs` at every step of a cut):

| The process dies | Event file | Side file | Next open |
|---|---|---|---|
| before or inside step 3 | whole | as before, or a torn head at its end | the same cut again: a whole record is appended after the torn one |
| between 3 and 4, or inside 4 | whole | a head without all its bytes | the same: a whole record after it |
| between 4 and 5 | whole | a whole record | the same cut again: a second, identical record (the reader shows both; they compare equal) |
| inside 5 | the old length or `C` (the port's promise) | a whole record | the same cut, or a clean end |
| after 5 | cut at `C` | a whole record | a clean end |

At every point every cut byte is in the event file or in a whole side record, so no crash loses one. A torn side
record holds only bytes the event file still has, because the event file is cut only after the record is whole and
synced.

**Growth and removal.** Each cut adds at most `group_max + 88` bytes, and at most one cut happens per open; the
limit of step 1 stops a host that keeps cutting (a disk that tears every group, or a writer that keeps replacing the
header) after 64 cuts, failing closed with `RAWFILE_UNSAVED` until the operator acts. The runtime never removes,
truncates or rewrites the side file; the operator reads it with the tool `host.md` gives the root (or any reader of
the format above), keeps or puts back what it holds, and moves it away. **A full disk** (ruling AA2: both). When the
side file cannot be written for want of space the open is `RAWFILE_UNSAVED`, as above, since other processes can
fill the disk whatever the host keeps free. In addition the floor `F` of 8.7 holds one saved cut, `cut = 48 +
group_bytes + 40 + slack`, so that when the host's own writes filled the disk to its marks and a group tore, the
next open can still save what it cuts and goes on (8.7 gives the formula and why it holds). A side file that already
holds earlier cuts takes space like any other file, so the marks measured after it are measured with it.

**No COMMIT and more than a first group: a refusal, not a cut.** The first group of every file a host writes is its
first OPEN group, at most `RAWFILE_FIRST_GROUP_MAX` = `16 + RAWFILE_MAX_BODY_BYTES + 40` = 32,824 bytes; a converted
file's first group, the begun IMPORT mark, is committed by the creating `replace`. So a file in which no COMMIT
verifies (`C` is 64) and more than 32,824 bytes follow the header cannot be a fresh file torn in its first group;
it is damage (a replaced header, or a writer that is not this runtime), and `rawfile_open` refuses it:
`RAWFILE_CORRUPT`, nothing changed, read-only opens included. Up to 32,824 bytes the two cannot be told apart: a
fresh file torn in its OPEN group and a short file with a replaced header look the same (a COMMIT frame with another
file value cannot serve as evidence, since a payload can hold one, ruling M1), so that case is cut, and saved. A
writer other than the host that uses `rawfile` (tests, the converter) keeps its first group within the same bound,
or its torn first group is refused rather than cut.

**What a caller sees.** `rawfile_open` reports the save in `opened.saved` and `opened.saved_at` (the side record's
offset in `<name>.cut`, the size found in step 1). The host's open calls `rawfile_open` in `src/evhost_recover.c`,
which is where `RAWFILE_UNSAVED` maps to `EVHOST_UNSAVED` (not open, lock released, nothing written) and where
`report.saved` and `report.saved_at` are copied. The root prints, on an open that cut: `<program>: cut <torn_bytes>
bytes from the end of <name> at offset <C>; saved in <name>.cut at <saved_at>`, and on `EVHOST_UNSAVED`:
`<program>: cannot save the torn end of <name> to <name>.cut (<reason>); nothing cut; not starting`, with the exit
code `host.md` gives a failed open. `host.md` writes both lines into its section 7.2.

**Header changes, merged.** `rawfile.h` (3.4) gained `RAWFILE_UNSAVED`, `rawfile_opened.saved` and `saved_at`, and
the enum of `RAWFILE_CUT_HEAD_BYTES`, `RAWFILE_CUT_LIMIT_GROUPS` and `RAWFILE_FIRST_GROUP_MAX`; `evhost.h` (3.10)
gained `EVHOST_UNSAVED`, `evhost_report.saved` and `saved_at`; every new value and member is appended, so every
existing one keeps its number and offset. The blocks of 3.4 and 3.10 are the merged headers. `evreplay.h` does not
change: replay opens read-only, never cuts and never reads the side file; it reports `torn_bytes` as before, and the
refusal of a commitless long file as `EVREPLAY_CORRUPT`.

**Stated weak points** (the notes of T514b). A payload can hold bytes that look like a side record, so a reader
checks a record against the event file (above). An event file named `x` beside one named `x.cut` would share the
side file's name; the root never names an event file so.

### 8.5 Catalog identity and systems

An OPEN record names, per system, the length and chain head of each catalog. At open, for every OPEN record in the
file, system `i` must be the application's system `i` by name, and the file may not list more systems than the
build has (else `EVHOST_SYSTEMS`); for each listed catalog this build's catalog of that scope must be at least as
long, with `evcat_head(catalog, length)` equal to the stored head (else `EVHOST_CATALOG`). Since catalogs and the
list of systems only grow, a file written by an older build always opens in a newer one, and a forked catalog never
does. Routes with their start offsets, and each system's outlet set, are stored too (sections 9.2 and 9.3), so a
changed route or outlet set is visible and handled, never silent (R9, R2-12).

### 8.6 The write path of one group, and fail-stop

1. `evhost_run` checks free space against the step mark (8.7), picks a system and an input, and fixes the step's
   stamp: the wall clock read once for a driver input, the routed record's own `time_us` for a link input
   (decision 10).
2. `evstep_run` writes the input record at the end of the group area and processes the step in place; each
   handler call's records are checked and sealed when it returns, and with `check_states` every seal of the step
   is verified again when it ends. On a refusal the step is cut back to the input, the rest of its bytes zeroed
   and the refusal record sealed.
3. More steps follow until the group closes (section 9.1).
4. `rawfile_commit` appends the group's records with one `append_sync`, then appends its COMMIT record, which
   carries the file value, with a second `append_sync`.
5. On OK: the synced end moves; a refused system is refolded; outlets of the group are delivered in file order;
   link cursors may now read the group; the used part of the area is zeroed and the area reset.
6. On any failure: `rawfile` calls the port's `truncate(synced_end)`, which fsyncs, so nothing of the group stays
   in the page cache as if it were durable (R7). If the truncate fails too, the guard is poisoned and the poison
   mark `<file>.poisoned` is written with `replace`; every later open with that guard, and every writable open
   that finds the mark, is `RAWFILE_POISONED`. The file closes, the host closes and releases its lock, and nothing
   of the group has been delivered. The states the host built for the group are never shown: every state accessor
   returns NULL once closed.

A whole group past the last OK commit is never trusted within one process: after a failed commit the only way on
is `evhost_open`, which reads the file again and cuts anything not committed. After a poison, a new process is not
enough (R2-10): Linux may keep the failed pages in its page cache as if written, so a new process could read a
valid COMMIT over a group whose fsync failed and adopt it. The mark stops every writable open until an operator
clears it with the host binary's command, which calls `rawfile_unpoison`. The rule for the operator, stated in the
command's help: clear the mark only after a reboot (which drops the page cache), or after `evreplay_run` has
verified the file (`EVREPLAY_SAME`); a read-only open, and so `evreplay`, is not stopped by the mark. If the mark
itself cannot be written, the guard still stops this process, and the operator learns of the failure from the
host's `EVHOST_IO` report; that case is the limit of what a dying disk allows.

### 8.7 One writer, free space and the area

| Rule | How |
|---|---|
| one writer (C5, R18) | `evhost_open` calls `lock.acquire(lock_key, EVHOST_LOCK_DEADLINE)` once, without waiting, before it opens the file; anything but OK is `EVHOST_LOCKED`. The lock is held while the host is open and released by `evhost_close` and by every close on failure. The lock key is the caller's, normally the file's path plus `.lock` |
| free space (C7, R22, M6) | the marks `F`, `S` and `P` of section 3.10. At the start of every `evhost_run` the host calls `free_bytes`. Below `S` no step starts from any source (links, inbox, backfill): `evhost_run` returns `EVHOST_LOW_SPACE` and the host stays open. Below `P`, `evhost_push` returns `EVHOST_FULL`, so inputs already queued drain first. The open sequence is exempt: it needs at most `F`, which a host that stopped at `S` left free |
| block slack | a file system allocates whole blocks, so one append can take a whole new block beyond its bytes: `slack = 2 × block_bytes` per group, one for each of its two appends |
| zeroed area (C8, R14) | after every commit, and after a cut-back refusal, the used part of the group area is zeroed with `memset`; a read past a record then sees zeros live and in replay. Poisoning the area for ASan is not done: it needs a preprocessor conditional, which the style forbids |
| group limit (C6, R6) | the host fills a group up to `min(group_bytes, file group_max)`; a system whose `step_bytes` is above that is refused at open (`EVHOST_GROUP`) |

Why `S` holds: the check runs once per group, and one group writes at most `group_bytes + 40` bytes plus the slack
of its two appends. So after any group at least `F` stays free, and a restart has room for its OPEN group (at most
`16 + RAWFILE_MAX_BODY_BYTES + 40` plus slack) and for a start group of at most one group per system; after T514b
also for one saved cut, the term `cut` below.

**One saved cut in the floor** (T514b, ruling AA2). The open sequence starts, after a crash, with the cut of
8.4b, which needs room before it frees any: it appends the 48-byte head and then the cut bytes to `<file>.cut` with
two `append_sync` calls, each of which may take one whole new block beyond its bytes, and only then truncates the
event file. The cut bytes are at most `group_max + 40`, and `group_max` is at most `group_bytes`, because the open
refuses a file whose `group_max` is larger (`EVHOST_GROUP`) and the marks are fixed from the configuration before
the file is read; a commitless first group is at most 32,824 bytes, below `RAWFILE_MIN_GROUP_BYTES + 40`. So one
saved cut needs at most `cut = 48 + group_bytes + 40 + slack`, and `F` gains that term. The truncation that follows
gives the event file's blocks back, but the floor does not count on it: the OPEN group and the start group are
covered without it. With the floor raised, a host that stopped at `S`, or crashed in a group it began at or above
`S`, leaves at least `F` free, so the next open can save its cut, write its OPEN group and run its start group; only
space taken by others can make the save fail, and that is `EVHOST_UNSAVED`.

**The formula** every application uses, `host.md` and `port.md` included (ruling Q6; `cut` from T514b, ruling AA2):

```
slack = 2 × block_bytes
cut   = 48 + group_bytes + 40 + slack
F     = cut + (16 + 32,768 + 40 + slack) + Σ over systems (step_bytes + 40 + slack)
S     = F + group_bytes + 40 + slack
D     = Σ over systems with inputs (inbox_inputs × step_bytes)
P     = S + reserve_bytes,  reserve_bytes >= D  (the host refuses a smaller one at open)
```

`D` is exact for the inbox: every queued input runs as one step of at most `step_bytes`, and at most
`inbox_inputs` are queued. A system's `inbox_inputs` is a declared count, chosen for how many inputs its drivers
may have waiting at once; it replaces revision 3's `floor(inbox_bytes / smallest entry)`, which assumed an inbox
full of the smallest input and came to about 13.5 GiB for the first application.

The demo's figures (block 4,096, so slack 8,192; group 131,072; both systems `step_bytes` 1,024; kiosk
`inbox_inputs` 64; tally has no inputs). The merged code and tests hold the first column; T514b changes them to the
second:

| Value | Computation | Bytes, merged | Bytes, after T514b |
|---|---|---|---|
| `cut` | `48 + 131,072 + 40 + 8,192` | (none) | 139,352 |
| `F` | `cut + (16 + 32,768 + 40 + 8,192) + 2 × (1,024 + 40 + 8,192)` | 59,528 | 198,880 |
| `S` | `F + 131,072 + 40 + 8,192` | 198,832 | 338,184 |
| `D` | `64 × 1,024` | 65,536 | 65,536 |
| `P` with `reserve_bytes = D` | `S + 65,536` | 264,368 | 403,720 |

The host's own test pair (`lib/rt/evhost/tests`: group `RAWFILE_MIN_GROUP_BYTES` 65,568, block 512, so slack 1,024;
two systems of `step_bytes` 1,024; reserve 12,288) goes from `F` 38,024, `S` 104,656, `P` 116,944 to `F` 104,704
(`cut` 66,680), `S` 171,336, `P` 183,624.

`host.md` 7.3 and `port.md` 4.8 carry the club's marks and `host.md` 7.3 the host demo's (block 4,096, `group_bytes`
the largest `step_bytes`); `D` does not change, and `F`, `S` and `P` each grow by that application's `cut`:

| Value | Club (`group_bytes` 8,388,608) | Host demo (`group_bytes` 1,048,576) |
|---|---|---|
| `cut` | `48 + 8,388,608 + 40 + 8,192` = 8,396,888 | `48 + 1,048,576 + 40 + 8,192` = 1,056,856 |
| `F` | 15,802,584 → 24,199,472 | 1,639,600 → 2,696,456 |
| `S` | 24,199,424 → 32,596,312 | 2,696,408 → 3,753,264 |
| `P` | 87,113,984 (83.1 MiB) → 95,510,872 (91.1 MiB) | 8,004,824 (7.6 MiB) → 9,061,680 (8.6 MiB) |

The sentence for the host designer, for `host.md` 7.3 (the formula row of 0.2, the free-space row of 1.2 and the row
of its section 13 that cite these figures take them too; `port.md` 4.8 and its Q1 likewise): "After T514b (ruling
AA2) the floor holds one saved cut, `cut = 48 + group_bytes + 40 + slack` (`runtime.md` 8.7), so `F = cut + (16 +
32,768 + 40 + 8,192) + Σ (step_bytes + 40 + 8,192)`: for the club `cut` is 8,396,888 and `F` 24,199,472, `S`
32,596,312, `P` 95,510,872 (91.1 MiB); for the demo `cut` is 1,056,856 and `F` 2,696,456, `S` 3,753,264, `P`
9,061,680 (8.6 MiB); `D` is unchanged."

Revision 3's figures were the same `F` and `S`, a drain bound of 349,184 and `P` 548,016; revision 2's floor was
18,576 bytes and applied to pushes only (R2-6).

### 8.8 Crash points

| Crash during | File after | Next open |
|---|---|---|
| building steps (nothing written) | old content | recovers the old state; the inputs of the group are lost and were never acknowledged |
| the records' `append_sync` | old content, or old plus any part of the records | no COMMIT frame after the last group: cut |
| between the two syncs, or the COMMIT's append | old plus the whole group, maybe part of the COMMIT | no COMMIT frame: cut |
| the COMMIT's fsync | old plus group plus COMMIT, or less | kept whole, or cut |
| refolding or delivering outlets | the whole group | kept; its outlets are delivered again, marked `again`, at open, because it is the last step group |
| the truncate after a failed commit | old content, or old plus the uncommitted group | cut |
| writing the poison mark | the mark absent or whole (`replace`) | with the mark: `EVHOST_POISONED` until cleared; without it: as a crash in the truncate, and the operator reboots as for any crash |
| creating the file (`replace`) | absent or the whole header | creates again, or opens an empty file |
| creating a converted file (`replace` with `import`) | absent, or the header with the begun group | the converter creates again; a host open of the absent file creates an ordinary empty file (nothing was converted), and of the other is `EVHOST_LINKS` |
| the cut at open (`truncate`) | old length or the cut length | cuts again if needed |
| the OPEN group or the start group | as for any group | as for any group; the OPEN group is never a step group, so redelivery still finds the last step group before it |
| a converter between its begun and ended marks | a begun mark, maybe some groups | `EVHOST_LINKS` (`EVLINK_IMPORT`): the conversion is run again on a new file |

### 8.9 Crash-point tests on `lib/sim/simfs`

In `lib/rt/rawfile/tests` (task T514). They use the fault `SIMFS_FAULT_DIE` (task T513, ruling M4): the k-th step
after arming completes, the crash is applied, and from then on every call returns `E_IO` with no effect until
`simfs_revive`. That is what a dead process looks like: `rawfile_commit`'s own truncate after the failure also
fails, so the file keeps exactly what the crash left. Each DIE test then revives simfs and reopens **with a fresh
guard**, as a new process would. `SIMFS_FAULT_CRASH`, after which the caller keeps running, stays for the cases
where the process survives the failure and the expected outcome is "file back at the synced end". "Walk" means a
reopen and the list of visited records.

**Aiming a fault at a later append** (ruling Q2). simfs's `TORN_APPEND` fires on the first later `append_sync`
larger than `j`, and DIE counts steps, so neither can by itself pick, say, the COMMIT append of the third group.
Each test file that needs it has a small wrapper `tear_port`: a `ports_kfs_t` whose operations forward to simfs and
count `append_sync` calls, and which arms the given simfs fault (`TORN_APPEND j` with `DIE 2` behind it, or `DIE
k`) just before the n-th call. It is test code, about 60 lines, written in each test file that uses it
(`lib/rt/rawfile/tests` and `apps/demo/exit`); simfs is not changed for it.

| Test | Fault or file | Expected |
|---|---|---|
| `create_die_at_each_step_leaves_no_partial_header` | `SIMFS_FAULT_DIE` k = 1..4 during the creating `replace`; revive | reopen creates the file again or opens it empty |
| `die_at_records_append_keeps_old_groups` | `DIE` at step 1 of the records' `append_sync`; revive | the old groups, nothing cut |
| `die_at_records_fsync_cuts_the_group` | `DIE` at the records' fsync; revive | the group is durable without a COMMIT: cut, `torn_bytes` = its size |
| `die_at_commit_append_cuts_the_group` | `DIE` at the COMMIT's append; revive | cut, `torn_bytes` = the group's size |
| `die_at_commit_fsync_keeps_the_group` | `DIE` at the COMMIT's fsync; revive | the group is visited whole, nothing cut |
| `torn_records_at_every_byte_are_cut` | through `tear_port`, before the records' append of the second group: `TORN_APPEND` `j` for every `j` from 0 to the size of its three records, with `DIE` 2 so that the truncate that follows dies; revive | reopen cuts exactly `j` bytes and visits only the first group |
| `torn_commit_at_every_byte_is_cut` | through `tear_port`, before the COMMIT append of the second group: `TORN_APPEND` `j` from 0 to 39, with `DIE` 2; revive | reopen cuts the group's records and the `j` bytes |
| `create_converted_die_at_each_step_is_absent_or_marked` | `DIE` k = 1..4 during the creating `replace` with `import`; revive | the file is absent, or a read-only walk visits exactly one record, the begun IMPORT, at byte 64 |
| `import_on_existing_file_is_refused` | `import` set, the file exists | `RAWFILE_ARG`, `simfs_steps` unchanged |
| `damaged_record_in_group_is_not_written` | a sealed group with one byte of an earlier record changed after sealing | `rawfile_commit` is `RAWFILE_DAMAGED`, `simfs_steps` unchanged, file closed, guard clean; reopen visits the earlier groups only (R3-5) |
| `parse_checks_structure_and_walk_checks_value` | a COMMIT record with another file's value | `rawfile_parse` is true and `body` points at bytes 16 to 40; the walk treats it as an invalid record (R3-10a) |
| `forged_commit_in_payload_of_torn_group_is_cut` | a group whose EVENT payload holds a 40-byte COMMIT record with a valid CRC, a matching `group_bytes`, `records` and `group_number`, and a guessed value (0, and the value of another file), torn before its real COMMIT | cut, never `RAWFILE_CORRUPT` (R2-1) |
| `commit_with_another_files_value_is_invalid` | a group closed by a COMMIT copied from another file with equal sizes | the COMMIT is an invalid record: the group is a torn tail and is cut |
| `lost_page_inside_uncommitted_group_is_cut` | a file made with `replace`: committed groups, then a 3-page group with its middle page zeroed and no COMMIT | cut to the last COMMIT (the non-prefix tear of R5) |
| `whole_records_without_commit_are_cut` | committed groups, then whole valid records and no COMMIT | cut (R16) |
| `valid_commit_over_damaged_group_is_corrupt` | a group with one flipped byte and its valid COMMIT | `RAWFILE_CORRUPT`, size unchanged |
| `damaged_group_then_torn_group_is_corrupt` | a damaged committed group followed by a torn group, together under `group_max + 40` | `RAWFILE_CORRUPT` |
| `mismatched_commit_is_corrupt` | a COMMIT frame with a wrong `records` count | `RAWFILE_CORRUPT` |
| `long_uncommitted_tail_is_corrupt` | a tail longer than `group_max + 40` | `RAWFILE_CORRUPT` |
| `records_fsync_failure_truncates_and_closes` | `SIMFS_FAULT_FSYNC_IO` on the records' fsync (the process survives) | `RAWFILE_IO`, closed, file length back to the synced end, guard clean, no poison mark, reopen visits no trace of the group |
| `commit_fsync_failure_truncates_and_closes` | `FSYNC_IO` on the COMMIT's fsync | the same |
| `crash_reported_then_truncated_keeps_synced_end` | `SIMFS_FAULT_CRASH` at the COMMIT's append (the process survives) | `RAWFILE_IO`; the file is back at the synced end; reopen with the same guard visits no trace of the group |
| `failed_truncate_poisons_guard_and_disk` | `TORN_APPEND` on the records and `FSYNC_IO` k = 1, which then hits the truncate's fsync | `RAWFILE_IO`; the guard is poisoned and `<name>.poisoned` exists; every writable open is `RAWFILE_POISONED`, with that guard and with a fresh one; a read-only open with a fresh guard succeeds and reports `poisoned`; after `rawfile_unpoison` a fresh guard opens and cuts |
| `no_space_closes_file` | `SIMFS_FAULT_NO_SPACE` | `RAWFILE_NO_SPACE`, closed |
| `group_above_group_max_is_refused` | `used = group_max + 8` | `RAWFILE_ARG`, `simfs_steps` unchanged |
| `unaligned_buffer_or_window_is_refused` | buffer or window at an odd address | `RAWFILE_ARG`, false |
| `cut_die_cuts_again` | `DIE` at either step of the cutting `truncate`; revive | the next open cuts or finds it cut; same visits |
| `read_only_open_changes_nothing` | a torn tail, `read_only` | torn bytes reported, `simfs_steps` unchanged |
| `commit_writes_two_syncs` | a clean commit | `simfs_fsyncs` grows by 2 |
| `file_value_is_random_and_kept` | two files created with `simrng` seeds 1 and 2 | header bytes 24 to 31 differ between them, equal the first 8 bytes each `simrng` port gives, and every COMMIT carries them |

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
2. The free-space check of 8.7: `free_bytes`, compared with the step mark `S`; when some system is ready (step 3)
   and free space is below `S`, `EVHOST_LOW_SPACE` and nothing runs.
3. Turns go round the systems in index order, starting after the system that took the last step (system 0 after
   open). At its turn a system is **ready** when its link cursor has a readable routed record (`evlink_peek` is OK)
   or its inbox holds an entry. A ready system takes exactly one step when the group still has the reservation
   of that step free (`evstep_reservation` for the kind of the input it would take, 3.8; `evplan_step_bytes` before
   P714). When only one source is ready it takes that one (`evinbox_first`). When both are, it takes the source it
   did not take at its last step (ruling M7); after every open it starts with the inbox. The step's stamp is the
   wall clock, read once, for an inbox input, and the routed record's own `time_us` for a link input (decision 10).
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
| a routed record against driver inputs | a system with both ready alternates: link, inbox, link, inbox; after open it starts with the inbox. Neither source can starve the other: a backlog on the link delays an inbox input by at most one step of that system |
| a record and its delivery | the delivery is in a later group than the origin |
| a step's records | contiguous in the file, in `seq` order, one group, one `time_us` |
| time | a routed step carries its origin's stamp, so `time_us` within one stream is not monotonic (decision 10) |
| `rt.started` | the first step of each system after every open, before any link or inbox input |
| between systems | only the round-robin above; no promise of how many groups later a routed record arrives |

The alternation is held per system in its inbox (`evinbox.inbox_next`, section 3.13) and depends only on the steps
taken since open. It is part of the replay contract (ruling M7) as the rest of this order is: the same file, pushes
and `evhost_run` calls give the same bytes. Verification replay re-runs the stored steps in file order, so it needs
no copy of the rule, and nothing new is stored. The order is deterministic: the same file, the same pushes between
the same `evhost_run` calls and the same wall-clock readings give the same bytes. Instance order and selector order
within a system are part of the replay contract too: reordering instances in a system declaration changes the `seq`
of emitted events and the meaning of `rt.step_refused.module`, so a file written before the change replays
`DIFFERENT` (R21).

### 9.2 Links

| Aspect | Rule |
|---|---|
| cursor | one per target system, over committed groups only (`rawfile_next` stops at the synced end) |
| what is routed into T | an EVENT record of another system S whose kind is the `from_kind` of a route S → T with `since <= offset`, as that route's `into_kind`; and an EVENT `rt.step_refused` whose payload names T as `origin_system`, as `rt.step_refused` |
| stored as | a RECEIVED record in T: origin system, origin `seq`, origin offset; head `len`, `time_us` and payload copied from the origin; `kind` the target kind; `seq` T's next; `cause` 0. Every record of the step carries that same `time_us` |
| check | the routed payload passes `evcat_layout` when read; a failure closes the host with `EVHOST_CORRUPT`. No value check: handlers and folds bounds-check in code (decision 47) |
| position at open | the last OPEN's stored position for T, moved past the origin of every later RECEIVED in T; for a target new to the file, the end of the file (or the smallest `since` of its backfill routes) |
| routes at open | each route keeps the `since` of the last OPEN; a new route gets the end of the file; a backfill route into a new target the first record after the imported range |
| stored at every open | each target's position and each route's (`from`, `from_kind`, `into`, `into_kind`, `since`) in the OPEN record |

Every start therefore scans no history for a new system, and a route added later delivers only what is written
after it, unless it is declared a backfill route into a new system (R9, ruling D2).

### 9.3 Outlets

| Aspect | Rule |
|---|---|
| what | records of a system whose kind is one of its declared outlets, plus every `rt.step_refused` record of the system, EVENT or RECEIVED |
| when | after the group's COMMIT is synced and after any refold, in file order across systems |
| how | `deliver(context, &delivery)` with `evhost_delivery {system, again, head, payload}`: a local copy of the head, the payload in the group area or a window, valid during the call; `again` is false |
| false | the host closes with `EVHOST_OUTLET`; the group is committed, so its outlets are delivered again at the next open |
| at least once | after every open, once the OPEN group is committed and the host is open (it accepts pushes), the host delivers again, with `again` true, every outlet of the last committed step group (the last group after the imported range with any EVENT or RECEIVED record). Only kinds that are outlets both in the OPEN in force when that group was written and in this build are delivered again, plus `rt.step_refused` (R2-12). Fail-stop guarantees that no earlier group can hold undelivered outlets: a group's delivery ends before the next group is built (ruling C3, R3) |
| redelivered effects | a delivery with `again` true may already have been acted on by a process that died. A driver never performs an effect request delivered again: it pushes the effect's unknown-outcome result (ruling J10, M2), from inside `deliver` or later, and the module that asked decides from that. The push succeeds during redelivery (ruling Q1); the input runs after its system's `rt.started`. Only replies and other harmless outlets may be acted on again |
| answers to effects (stated limit) | **redelivery covers outlets, not the answers drivers push for them.** An answer (a result, or the unknown-outcome input of a redelivered request) is in memory until the group holding its step commits. Redelivery repeats only the last step group, so once any later group commits (a start group, a tick, a step of any system) and the process then dies before the answer's group commits, the answer is lost and its request is never delivered again. Members: the unknown-outcome input pushed during redelivery when the start group commits and the process dies (merged test `crash_after_the_start_group_loses_a_pushed_unknown_outcome`); three that need no crash (`review-evhost.md`, ruling V3): the start group commits and then `deliver` returns false, or the refusal limit is reached, on a start-group outlet, so the open fails and the pushed input goes with the inbox; any `evhost_close` before the first `evhost_run` commits a group; a restart after an `EVHOST_LOW_SPACE` stop, where a push during redelivery is always `EVHOST_FULL`; a result of an effect the driver performed in this process while another group committed (with `clock.tick` every second, any effect that takes a second is exposed); a held input (a driver holding a result on `EVHOST_FULL`); and every other driver answer to an outlet (`io.blob_stored` after blob parts, `http.closed` after `http.send`). The runtime does not close it: **every module that waits for a driver's answer settles each wait itself**: every wait still open when it handles `rt.started` ends as "outcome unknown", and every wait has a due time compared on `clock.tick` steps (decision 18 of `host.md`) after which it ends as "no answer". A late or duplicate answer then changes nothing. Section 4.8 item 9 names the tests |
| time | a delivered or redelivered outlet carries its stored `time_us`; redelivery stamps nothing |
| duplicates | identified by (system, `head.seq`); consumers that keep memory drop them. host.md says what each driver does with one |
| inside `deliver` | `evhost_push` is allowed; `evhost_run` is `EVHOST_ARG`; `evhost_close` does nothing. A driver stops the host by returning false |
| restarts | `deliver` returning false, or the refusal limit, closes the host. Each restart appends an OPEN group and a start group, so a supervisor that restarts at once can grow the file without bound; it backs off (doubling from one second, for example) and reports. The open sequence is exempt from the free-space marks, so only the back-off bounds this growth |

### 9.4 Refusals

A step that breaks a declaration is refused (section 3.8). The record:

| Field | Value |
|---|---|
| head | `seq` = input `seq + 1`, `cause` = input `seq`, `time_us` = the step's stamp (for a routed input, its origin's) |
| `at_seq` | `seq` of the record being handled when the refusal happened (the input's for a check at return of the input's handler; the input's for a broken seal found at step end) |
| `origin_seq`, `origin_system` | from the RECEIVED input's origin; 0 for a driver input or `rt.started` |
| `reason` | the `ev_refusal`, 1 to 10; 10 is `EV_REFUSED_BLOB_WINDOWS` (a third blob window in one handler call, 3.8, T517c) |
| `module` | the system-wide instance number, or `EV_NO_INSTANCE` |
| `kind`, `emit_kind` | the kind being handled; the kind the instance tried to emit, or `EV_NO_KIND` |

With `check_states`, the memory checks of section 3.8 (revision 5) refuse with the reasons 1 to 9 that existed: a
change to the step's bytes before the call, resealed or not, is `EV_REFUSED_SEAL_BROKEN` naming the calling instance
(at step end it still names `EV_NO_INSTANCE`); a non-zero byte in the guard window past the call's records is
`EV_REFUSED_INVALID_EMIT` with `emit_kind` `EV_NO_KIND`, naming the calling instance, and one farther away, found
when the step ends, the same naming `EV_NO_INSTANCE`; a change to any state, to the scratch past the module's size
or to the plan is `EV_REFUSED_STATE_CHANGED` (section 7.5 gives the reason for not adding reasons). A fold that
writes outside its selector is refused with the same reasons, naming the fold's instance, the kind folded and its
`seq` as `at_seq`. (A clarification of what `evstep` produces as merged with T517b; the host stores the refusal
record `evstep` writes and builds nothing new for it.)

| Rule | How |
|---|---|
| never silent (E1, R12) | `rt.step_refused` is an outlet of every system. For a routed input it is also routed back: the origin system's link cursor takes it as a RECEIVED record, which is an outlet there too and keeps the stamp. No route is declared for it: `evlink_routed` sends an EVENT `rt.step_refused` to the system its `origin_system` field names, as kind 0 there, and that system steps it as a routed input (`evstep` accepts kind 0 from any origin). After T516c a module of that system may handle it (ruling AE5): the module that forwarded the refused input answers its asker (4.8 item 12) |
| refold before delivery (E2) | the refused system's states are cleared (initial content or zeroes) and every record of the system from byte 64 to the synced end is folded, with the layout check only, through the spare window; only then are outlets delivered, so `deliver` never sees a half-folded state |
| bounded cost (E3) | a refusal is a defect, not a normal path. The host counts refusals since open and closes itself at `refusal_limit`. One refold costs a pass over the file; it is measured in the exit check and recorded. Snapshots would bound it; they are not in this wave |
| the input counts | the input of a refused step is stored and folded like any input, because recovery folds every stored record. A module that must forget it folds `rt.step_refused`: in the refused system it keys its state by the record's `cause` (the input's `seq`); in the origin system, where the refusal arrives as a RECEIVED record with `cause` 0, by `origin_seq` (R2-13). Since ruling AE1 a module needs no such forgetting for its conversations: it changes them only in folds of its own records (below) |

**What a refused step stores and folds** (the merged code: `evstep_run` and `evstep_refusal_record`, the host's
`evhost_group_step`, `evhost_group_finish` and `evhost_refold`, recovery's fold in `evhost_recover.c`, replay's
`end_step` and `evreplay_refold`, the kit's `recover_step`). Within a step the engine handles a record with every
handler of its kind and only then folds it, record by record in file order; at the first refusal it stops, cuts the
area back to the end of the input record, zeroes the rest and writes the refusal record after the input.

| | Driver input | Routed input | `rt.started` |
|---|---|---|---|
| stored in the refused system | the input as an EVENT record (its `seq`), then `rt.step_refused` (`seq + 1`, `cause` = the input's `seq`, `origin_seq` and `origin_system` 0) | the input as a RECEIVED record with its origin, then `rt.step_refused` with `origin_seq` and `origin_system` of that origin | `rt.started` as an EVENT record, then `rt.step_refused` (origin 0); the start group is committed at once and the next system's start step goes on |
| folded live, during the step | the input only if all its handlers returned without a refusal (then its folds ran); every output up to the record whose handler refused, each after its own handlers | the same | the same |
| outputs of the cascade | cut back and zeroed: never stored, never folded in the end (their live folds are undone by the refold), never routed, never delivered | the same | the same |
| folded after the step | the group closes after the refused step (no further step joins it), commits, and the host clears the system's states and folds every stored record of the system from byte 64: so the input and the `rt.step_refused` record are folded, whether or not the input was folded live | the same, the input as a RECEIVED record | the same |
| at recovery and in replay | recovery folds every stored record, so the same two; replay runs the step again, compares the two records byte for byte, and refolds the system up to the refusal record: the same state | the same | the same |
| in the kit (`evtest_kit_step`) | the kit refolds its journal (the state before the step), then folds and journals the input and the refusal record: the same state as a host; the refusal record is the step's one output | the same, with `stored` true | the kit's start (`evtest_kit_start`) the same |
| other systems | untouched; `rt.step_refused` is an outlet | the refusal is also routed back: the origin system's link takes it as a RECEIVED record, folded there by any fold of `rt.step_refused` | untouched |

`evtest_kit_deliver` and the plain bench's `evtest_deliver` call one handler without folds; a refused delivery
leaves the state as before the delivery (the kit refolds its journal) and folds nothing, so only `evtest_kit_step`
shows what a host does with a refused step.

**The rule for modules** (ruling AE1, with AD1 the whole rule for folds). A module changes the state of a
conversation (opens, advances or closes one, or decides what a later input is answered) only in the fold of a record
it emitted itself. The fold of an input may record only that the input was seen, with what it says: a count, a
total, a last value shown to people, a fact the input carries (a sale, a bank line), or a mark that the module reads
together with its own records and never alone to decide an answer. After a refused step the input is folded and the
module's own records of that step are gone, so a conversation is then exactly as before the step, and the next
retry, the next tick or the module's deadline completes it. Duplicate detection is a decision: it must rest on the
module's own records (a request is taken once the module stored its answer or its forward), not on an input's fold,
or a retry after a refused step is answered as a duplicate with no first answer. The demo desk did exactly that
(4.6; fixed by T525c). The test every module with a conversation has is 4.8 item 11.

**Not folding the input of a refused step** (asked by the lead; not adopted here, 9.4's behaviour unchanged).
The alternative: a refused step leaves every state untouched, the input stored for the record but not folded. What
it costs: every reader that folds the file (the host's refold and recovery, replay's refold, the kit's journal,
`apps/demo/exit`'s model, every selector over the log that later designs add) must skip an input that the next
record of its system cancels (`rt.step_refused` with `cause` equal to its `seq`), a one-record look-ahead in each
walk, and "state is the fold of every stored record" becomes "of every stored record not cancelled", the one
invariant that full replay and selectors rest on. It gives nothing the rule above does not: under AE1 an input's
fold changes no conversation, so a refused input that is folded leaves every conversation as it was; and it would
lose a fact that a driver input carries and a module folds (a sale, a bank line) whenever some later handler of its
step is refused, while the driver has already let the input go. A refused step is a defect, counted and capped
(`refusal_limit`); the cheaper and safer place for its consequences is the module rule and its test, not every
reader of the file. The better rule is the current one with AE1.

### 9.5 The open sequence

1. Arguments, sizes and alignment (`EVHOST_ARG`, `EVHOST_MEMORY`); a file name above `RAWFILE_MAX_NAME_BYTES` is
   `EVHOST_ARG` here (R3-10b).
2. The lock, one attempt (`EVHOST_LOCKED`).
3. `evplan_build` in strict mode, the reach findings and the bound included (`EVHOST_WIRING`); the inboxes are
   initialised empty, each with the inbox first.
4. `rawfile_open` with the recovery visit of section 10.1, creating the file with `group_max = group_bytes` and a
   file value from `random` when it is missing. A poisoned guard or a poison mark is `EVHOST_POISONED`. The group
   area is the walk's buffer; a file whose `group_max` is above `group_bytes` makes `rawfile_open` return
   `RAWFILE_ARG`, which the host reports as `EVHOST_GROUP` (the name was checked in step 1, so nothing else can).
5. The group limit (`EVHOST_GROUP`).
6. `evlink_begin`: an unfinished import, new routes, new targets, backfill (`EVHOST_LINKS`); the start number
   grows by 1.
7. The free-space reading: `free_bytes`, kept for the push mark and reported in `report.free_bytes` (a failure is
   `EVHOST_IO`). No mark is checked (ruling M6).
8. The OPEN group: one OPEN record with `evlink_body`, committed with two syncs. **From here the host is open**
   (ruling Q1): pushes are accepted against the push mark of step 7, and the accessors answer.
9. Redelivery: a cursor over the last step group found by the walk (`evlink_last_step_group`, never inside the
   imported range) delivers again, with `again` true, each record whose kind passes `evlink_prior_outlet` and this
   build's `EVPLAN_OUTLET` flag, in file order. A driver may push from inside `deliver`; the input waits in its
   inbox.
10. The start group: one `rt.started` step per system, in index order, payload `{starts}`, stamped from the wall
    clock; nothing else runs, so `rt.started` stays every system's first step, before every routed input and every
    input pushed in step 9 (decision 42). Groups close as in 9.1 when the next would not fit; each is committed, a
    refused system refolded, its outlets delivered (`again` false) and its refusals counted.
11. `evhost_open` returns `EVHOST_OK`; every system's next source is the inbox. Inputs pushed in step 9 run at the
    first `evhost_run`.

A failure in steps 9 to 10 closes the host (`EVHOST_OUTLET`, `EVHOST_REFUSALS`, or the commit's result); inputs
pushed in step 9 are lost with the inbox and, since they were never committed, never acknowledged. If no group of
step 10 committed, the next open delivers the same outlets again, and the driver pushes again. **Once a start group
has committed it is the last step group, and nothing before it is ever redelivered:** an input pushed in step 9
that has not run in a committed group when the process dies is lost for good, and so is its request's chance of an
answer. This is the stated limit of 9.3 "answers to effects"; the waiting module settles it at its next
`rt.started` or at its deadline (4.8 item 9).

## 10. Replay

### 10.1 Recovery by folding (`evhost_open`)

The visit of step 4 above, per record:

| Record | Action |
|---|---|
| OPEN | `evlink_apply`: systems and catalog identities (8.5), start number, link positions, route table, outlet sets |
| IMPORT | `evlink_apply`: a begun mark must be the first record; an ended mark sets `import_end`; anything else is out of order (`EVHOST_LINKS`) |
| EVENT, RECEIVED of system S | S must be a system of the build (`EVHOST_SYSTEMS`); the kind must have an entry in S and pass `evcat_layout` (`EVHOST_SEQUENCE`); `seq` must be S's next number (`EVHOST_SEQUENCE`); fold it with `evstep_fold`; for RECEIVED, `evlink_apply` moves S's link position; after `import_end`, the record's group becomes the last step group |

Nothing checks `time_us`: it may be unknown, and it need not grow (decision 10). No handler runs, and no value
check runs (decision 23): ranges only widen, and a stored value outside today's range reaches folds, which check
bounds in code (decision 47). A refused step is recovered the same way: its input and its `rt.step_refused` are
folded like any other record, so the state equals that of a host that never ran the refused part. The refold after
a refusal in `evhost_run` is the same fold for one system, after clearing its states. After the walk,
`evlink_begin` refuses a begun import without an ended mark.

### 10.2 Verification replay (`evreplay_run`)

`evreplay` opens the file with `read_only`, builds a plan of its own in strict mode (the bound included), and
replays inside the visit, with `evlink` in replay mode, whose model routes come from the OPEN records (R2-12):

1. A record inside the imported range is checked (layout, `seq`) and folded; nothing is re-run and no link is
   checked. With `fold_only`, every record is treated so. A begun mark without an ended mark is `EVREPLAY_IMPORT`
   unless `fold_only`.
2. Outside a step, a record must start one: an EVENT with `cause` 0 (a driver input or `rt.started`) or a
   RECEIVED. OPEN records are checked by `evlink_apply` (8.5, and that no stored position skips a routed record)
   and skipped. Anything else is `EVREPLAY_ORPHAN`.
3. A RECEIVED input is first checked against the model cursor of its system (decision 36): it must be the next
   record routed into the system after the cursor, by the routes of the OPEN in force, by origin system, `seq` and
   offset; its kind must be the route's target kind; its `len`, `time_us` and payload must equal the origin's byte
   for byte; and the origin must lie in an earlier group (`EVREPLAY_LINK`). The cursor compares a record with its
   own origin only; it never compares stamps of different records, so streams whose time goes back pass.
4. `evstep_run` runs on replay's own area with the stored input: same system, kind, payload, `seq`, `time_us`
   and origin, `stored` set (no value check on the input), `check_states` set, the area's `used` the input's
   offset in its group. **A RECEIVED of a removed route** (revision 5, sixth edit): when the OPEN in force had the
   route and this build does not, the model cursor of step 3 still checks the record, but `evstep_run` answers
   `EVSTEP_NOT_INPUT`. Replay then folds the record with `evstep_fold` and, with it, every following stored record
   of the same system and group that cannot start a step (an EVENT with `cause` other than 0), since the old
   build's step wrote them; none is re-run or compared. Each such step counts in `report.steps`, and each of its
   records in `report.unrouted`; the result stays `EVREPLAY_SAME` if nothing else fails. An operator tells "same"
   (`unrouted` 0) from "same, but N records of removed routes were folded and not re-run" (`unrouted` N). Any
   other `EVSTEP_NOT_INPUT` (an EVENT with `cause` 0 that is not an input of this build) is `EVREPLAY_ORPHAN`,
   `EVSTEP_INVALID` is `EVREPLAY_SEQUENCE`, and `EVSTEP_NO_ROOM` is `EVREPLAY_DIFFERENT` at byte 0. The folded
   step ends at the first record that does not qualify: a record of another system, of another group, or one that
   can start a step. A later record of the same system in that group with a `cause` is then outside any step and
   `EVREPLAY_ORPHAN` (step 7). A host writes a step's records together, so only an edited file can differ (T520,
   as built). The handle marks this folding with its own field `unrouted_step` (T520b, merged), so `refused` means
   only a refused step.
5. The produced records must equal the stored ones byte for byte, compared as the visit delivers them: frames,
   origins, heads (`len`, `kind`, `reserved`, `seq`, `cause`, `time_us`), payloads, padding and CRCs. The first
   differing byte ends the replay with `EVREPLAY_DIFFERENT`. A step whose records cross into another group, or
   that is unfinished at the end of the file, is `EVREPLAY_DIFFERENT` too.
6. After a refused step, the system's states are cleared and refolded from byte 64 to the end of that step, through
   the spare window. A host closes the group at a refusal (9.1 step 4), so in a host's file the step ends its
   group and this is the host's refold; in an edited file a later record of the group is still re-run and
   compared, not folded (T520's choice; revision 5 as first written said "to the end of the current group").
7. After a step, a stored record of the step's system that the re-run did not produce is outside the step: an
   EVENT with `cause` other than 0 there is `EVREPLAY_ORPHAN` (the old code emitted something today's does not,
   or a record was inserted).
8. At the end, a step still open is `EVREPLAY_DIFFERENT` at the offset where its next record should have been, a
   begun import without an ended mark is `EVREPLAY_IMPORT` (not with `fold_only`), and `report.pending` counts
   routed records not yet delivered to their targets.

Choices T520 made where this section was silent, now the contract: `fold_only` runs `evlink` in recovery mode
(identities and the order of IMPORT marks still checked, delivery not); IMPORT marks out of order are
`EVREPLAY_SEQUENCE`, and so is an ended mark whose last `seq` of a system differs from the last record walked; a
file whose `group_max` is above the configured `group_bytes` is `EVREPLAY_ARG`, judged before any record; the
query functions answer only after `EVREPLAY_SAME` (3.11).

**What replay does not prove** (stated limits). `EVREPLAY_SAME` proves that the stored outputs follow from the
stored inputs under this build, not that the inputs are what the drivers sent:

- A driver input whose payload or stamp was changed and resealed (CRC recomputed) replays as `SAME` when the
  outputs of its step do not depend on the changed bytes; when they do, the step is `DIFFERENT` at its first
  output. The input itself is taken as given.
- The OPEN fields that only place cursors and outlet sets (positions, `since`, outlet kinds) are checked only as
  far as `evlink_apply` checks them: a stored position may not skip a routed record, but one changed and resealed
  in a way that skips nothing replays the same.
- The imported range is trusted: its records are checked for system, layout and `seq` and folded, never re-run,
  and the links inside it are not checked (10.3).
- Steps of removed routes (step 4) are folded, not re-run; `report.unrouted` counts their records.
- A torn tail is reported, not judged, and `pending` records may never be delivered.
- With `fold_only` nothing is re-run and no delivery is checked.

Because each step's state is the fold of all earlier records, a replay that ends `EVREPLAY_SAME` also proves that
the folded states equal those recovery builds; the exit tests compare them anyway. A torn tail is reported
(`torn_bytes`) and not replayed. Ranges never tighten (decision 23), so the re-run's value checks on emitted
records refuse only where the code changed; then replay reports `EVREPLAY_DIFFERENT`, which is right, since the
current code would not produce that file.

**What only replay catches** (found by T529b's `resealed_records_answer_as_stated`). Recovery checks a record's
seal, system, kind, layout and `seq`, not its meaning: a RECEIVED whose payload, `cause` or `time_us` was changed and
resealed (CRC recomputed) is accepted by the host, which opens and folds it, and so is a driver input or an output
changed the same way. Only replay catches them: `EVREPLAY_LINK` for a RECEIVED whose payload or time no longer
equals its origin's, `EVREPLAY_ORPHAN` for a driver input given a `cause`, `EVREPLAY_DIFFERENT` for an output whose
payload, `cause` or `time_us` changed, or for an input change its step's outputs depend on (an input change they do
not depend on replays `SAME`, as "What replay does not prove" says). An
operator who suspects tampering runs replay; the host's own checks are against damage, not against a writer who
reseals.

### 10.3 The imported range

A converted file (port.md, phase 5) begins with a group holding only a begun IMPORT mark, written by the creating
`replace` (`rawfile_open` with `import`, ruling Q3), then the groups the converter writes through `rawfile`, then
one group holding only an ended IMPORT mark (8.3, ruling M5). The converter runs `evcat_layout` and `evcat_values`
on every record it writes and stops on a failure (ruling M3): a value today's ranges refuse stops the conversion;
the range is then widened before converting again, and the data is never changed (ruling O5). It sets each head's
`time_us` from the old record's stamp (ruling N1). Rules:

| Rule | Where checked |
|---|---|
| a begun mark first, one ended mark after it, no OPEN between, neither twice | recovery (`EVHOST_LINKS`), replay (`EVREPLAY_SEQUENCE`) |
| a begun mark without an ended mark: no host may open the file | recovery (`EVHOST_LINKS`, `EVLINK_IMPORT`), replay (`EVREPLAY_IMPORT` unless `fold_only`) |
| `seq` numbers in the range start at 1 per system and are contiguous; the ended mark's last `seq` of each system equals the last one stored | recovery (`EVHOST_SEQUENCE`), replay |
| every record passes `evcat_layout` and has an entry in its system | recovery, replay |
| every record passes `evcat_values` when written | the converter |
| `cause` may be anything, including 0 and the `seq` of an `imported_call` event; `time_us` is the old stamp and need not increase | nothing checks them |
| RECEIVED records may appear; the converter writes each in a group after its origin | not checked inside the range |
| links never deliver a record of the range | the first OPEN after it marks every route and target new, so they start at the end; a backfill route starts after the ended mark |
| nothing of the range is ever redelivered | the last step group is searched only after `import_end` (`evlink_last_step_group`), and OPEN and IMPORT groups are never step groups |

Recovery folds the range like any part of the file. Verification replay folds it and re-runs nothing in it
(`report.imported` counts it), then replays everything after it. Without IMPORT marks the whole file is replayed.

## 11. Phase 1 exit check

All in `apps/demo/exit/` (task T529), on `lib/sim/simfs` with `simclock` as the wall clock, in release and under the
sanitizers, with `check_states` set (except `demo_perf` and `demo_bench`, which measure production). Hosts, replays,
tables, areas and simfs storage are `static`. The fake lock is a process-local object in the test source.

The scenario: 64 asks. A fixed prefix of 16 reaches every outcome: requests 0 to 5 add 900 to counter 3 (the sixth
passes 5,000: outcome 2, full); request 6 has counter 0 and request 7 amount 1,500 (outcome 4, rejected); requests 8
and 9 name counters 66 and 70 (outcome 3, unknown); requests 0, 1 and 2 are asked again (outcome 5, duplicate);
requests 10 to 12 are ordinary. 48 more come from a seeded `simrng` (seed 11): requests 13 to 60, counters 1 to 70,
amounts −900 to 900, labels of 0 to 32 bytes. Group 128 KiB, window 72 KiB, block 4 KiB, `group_steps` 8,
`refusal_limit` 8, kiosk `inbox_inputs` 64, `reserve_bytes` the drain bound 65,536 (section 8.7: `S` 198,832, `P`
264,368; after T514b `S` 338,184, `P` 403,720), file value from `simrng` seed 5. The harness is the driver: it
pushes all 64 asks, in request order, before its first `evhost_run`, then runs the host until idle, advances the
clock 1 ms per run call, and records every delivered outlet with its `again` flag (R3-6). It also stands in for an
effect driver: it treats each `desk.answer` it receives as an effect request, counts an effect for it when `again`
is false, and when `again` is true counts nothing and records an unknown outcome instead (ruling J10). Each ask is
identified by the `seq` of its `desk.ask` record; an answer is matched to its ask by following `cause` back through
the step to that record (the answer's `cause` is either the `desk.ask` itself or a RECEIVED `counts.added` or
`counts.refused`, whose origin's `cause` chain leads to the `counts.add` that the ask's step emitted). No test
compares the `time_us` of two different records except to require equality inside one step or across a route
(decision 10).

**Time limit** (ruling Q5, R3-9). Each test target must finish within the 10-second ctest limit under the
sanitizers. The crash and tear tests are therefore split into several `c_test` targets, each a fixed range of the
iterations below, so that a target runs at most about 250 iterations; at the review's estimate of up to 10 ms per
iteration under the sanitizers, that is at most 2.5 s. T529 records the measured time of every target in both
modes in its README; a target above 5 s in either mode is split again by halving its range, and the lead alone may
lower the scenario.

| Test | Targets | Iterations per target |
|---|---|---|
| `crash_at_every_write_point_recovers` | `crash_points_1`, `crash_points_2`: k in the first and second half of 1..K (K, the clean run's `simfs_steps`, is about 150 to 200) | at most 100 |
| `redelivered_effect_is_not_performed` | `redelivery_points_1`, `redelivery_points_2`, split the same way | at most 100 |
| `torn_group_at_every_byte_recovers` | `torn_group_<g>_head` and `torn_group_<g>_tail` for g = 1..4: the head takes the record boundaries in the first half of the group's records, the tail the rest and the COMMIT | at most 250 (a group of eight ask steps has about 25 record boundaries, so about 210 + 40) |
| every other test | one target each | one scenario run, two at most |

| Test | What it proves |
|---|---|
| `demo_run_answers_every_ask` | every ask (each `desk.ask` record, so requests 0, 1 and 2 count twice) has exactly one `desk.answer` record matched to it by `cause` and at least one delivered answer; outcomes and totals equal a model computed in the test, which follows the desk of 4.6 (the fold rules of rulings T2 and AE1; a reply answered only for an open request, forwarded and not answered, ruling T4; a duplicate answered 5 without closing the first ask's conversation, T525b); every outcome 1 to 5 occurs, and 6 does not, since tally refuses only with reasons 1 and 2 and no step is refused; `desk.book` (with `waiting` 0 at the end; after T525c every request 0 to 60 answered, and forwarded exactly when its first ask was not rejected) and `counts.totals` equal the model (R2-8). Whether a repeated ask is taken before or after tally's reply to the first depends on the turn order; the test holds either way only with T525b, which is why T529 depends on it |
| `routed_steps_carry_the_origin_stamp` | every RECEIVED record and every record of its step carry the `time_us` of the origin record, and so every `desk.answer` of outcome 1 to 3 carries its ask's stamp although the clock moved on; kiosk's stream holds a stamp lower than an earlier one at least once (a routed `counts.added` taken after a later queued ask, by the alternation), and recovery and replay accept it (ruling N1, R3-6) |
| `answers_leave_only_after_their_commit_sync` | at each `deliver` call, `simfs_fsyncs` has grown by 2 since the group's commit began, and the answer's record lies below `evhost_synced_end` |
| `cross_system_delivery_is_exactly_once` | walking the file in the test with `rawfile` alone and matching routes itself from `demo_application.routes`, without `evlink` (whose route lookup the host and the model cursor share, 6.4): every RECEIVED names the next routed record of its target by system, `seq` and offset, through the right route, with an equal payload and an origin in an earlier group; per route, the count of EVENT records of its `from_kind` in its source equals the count of RECEIVED records it delivered; no routed record is left undelivered; `evreplay_run` agrees (`EVREPLAY_SAME`, `pending` 0, `unrouted` 0) |
| `recovery_matches_live_state` | after the run the test copies every state, closes the host, opens a new one on the same simfs: byte-equal states and equal next numbers |
| `crash_at_every_write_point_recovers` | let K be `simfs_steps` of a clean run. For k = 1..K: a fresh simfs, `SIMFS_FAULT_DIE` k, run until the host fails, then `simfs_revive` and a new host with a fresh guard (a new process): reopen gives `EVHOST_OK`; `evreplay_run` gives `EVREPLAY_SAME` and states equal to the reopened host's; the harness pushes again every ask that has no delivered answer and whose request is not taken in `desk.book` (marked forwarded or answered; it read `seen` before T525c), in their original order (they are a suffix of the 64, since the inbox is FIFO, R3-10c), and runs to idle. Then every ask has at least one delivered answer over both runs and exactly one `desk.answer` record matched to it by `cause`, and the final `counts.totals` equals the clean run's (ruling M4, R2-8) |
| `redelivered_effect_is_not_performed` | for every k from 1 to K: DIE k, revive, reopen, run to idle, with the harness counting effects over both processes. No `desk.answer` is counted as an effect twice, and every answer delivered again arrives with `again` true and is recorded as an unknown outcome. For each, the harness pushes from inside `deliver` a stand-in for the unknown-outcome result: a `desk.ask` for request 200 + n, counter 1, amount 0. The push returns `EVHOST_OK`, `evhost_synced_end` and `evhost_starts` answer during that `deliver`, and the stand-in's step comes after kiosk's `rt.started` of that open (ruling Q1, R3-1). The k of the first file step after a group's delivery is the case of R2-2: that group is delivered, then redelivered at open (ruling M2) |
| `torn_group_at_every_byte_recovers` | for each of the first four step groups of the clean run (the first is the start group), through the test's `tear_port` (8.9) armed just before that group's records append: `TORN_APPEND` `j` for `j` from 0 to the records' size at every record boundary ±8 (clamped to the group), then, armed before its COMMIT append, every `j` from 0 to 39; each with `DIE` 2 on the truncate that follows; revive; reopen cuts the uncommitted group, replay is `EVREPLAY_SAME`, the continuation ends as above (ruling Q2) |
| `sync_failure_stops_host_and_recovers` | `SIMFS_FAULT_FSYNC_IO` on the records' fsync, then in a second run on the COMMIT's fsync: `evhost_run` returns `EVHOST_IO`, push returns `EVHOST_NOT_OPEN`, `evhost_state` is NULL, no outlet of that group was delivered, the file is back at the synced end, reopen recovers |
| `failed_truncate_refuses_reopen` | `TORN_APPEND` on the records and `FSYNC_IO` on the truncate: `EVHOST_IO`; then `evhost_open` is `EVHOST_POISONED` with the same guard and with a fresh guard (the mark on disk, R2-10); `evreplay_run` still verifies the file; after `rawfile_unpoison` a fresh guard opens and cuts |
| `full_disk_stops_host_and_recovers` | `SIMFS_FAULT_NO_SPACE`: `EVHOST_NO_SPACE`, then as above with a larger limit |
| `free_space_marks_hold` | a 65th push while 64 asks are queued is `EVHOST_FULL` (the count, Q6); after some steps, a `NO_SPACE` limit leaving free space between `S` and `P`: pushes are `EVHOST_FULL` while the queued asks and routed records still run; then a limit leaving less than `S`: `evhost_run` is `EVHOST_LOW_SPACE` with asks queued and routed records pending, nothing is written, the host stays open; a close and a restart at that limit open (`EVHOST_OK`, the OPEN and start groups fit in `F`); raising the limit lets everything drain (ruling M6) |
| `link_and_inbox_alternate` | kiosk with 20 asks queued while 20 routed `counts.added` records are pending: kiosk's steps alternate between RECEIVED and `desk.ask` inputs, starting with an ask after open, until one source is empty (ruling M7) |
| `unfinished_import_is_refused` | a file created with `import` and two converted groups but no ended mark: `evhost_open` is `EVHOST_LINKS` (`EVLINK_IMPORT`), the file unchanged; `evreplay_run` is `EVREPLAY_IMPORT`, and with `fold_only` it folds. Then for k = 1..4, DIE k during the creating `replace` of a converted file, revive: the file is absent, or `evhost_open` is `EVHOST_LINKS` (ruling M5, Q3, R3-3) |
| `stray_write_into_earlier_step_is_not_committed` | with `check_states` off for this target, as in production: a variant whose test-only counter writes one byte backwards from its tail pointer into the previous step's record in the same group: `evhost_run` is `EVHOST_DAMAGED`, nothing of the group is written, and reopen gives `EVHOST_OK` with the earlier groups (R3-5) |
| `raw_write_into_handled_record_is_refused` | a variant whose test-only counter writes through a const-dropping cast into the `counts.add` it handles: the step is refused with reason 9 (`EV_REFUSED_SEAL_BROKEN`), the file stays valid and reopens (R2-11) |
| `second_writer_is_refused` | a second host with the same lock key while the first is open: `EVHOST_LOCKED`, the file unchanged |
| `replay_of_clean_run_is_same` | `EVREPLAY_SAME`, steps equal the number of inputs (asks, routed records, `rt.started`), states equal the host's |
| `replay_finds_changed_handler` | an application variant whose tally uses a test-only counter that adds `amount + 1`: `EVREPLAY_DIFFERENT`, system tally, the offset of the first `counts.added` record whose total differs |
| `refused_step_is_stored_routed_back_and_replayed` | a variant whose test-only counter emits an undeclared kind for counter 7: tally's file part holds the routed input and `rt.step_refused` (reason 1, `cause` the input's `seq`, origin kiosk); kiosk receives it as a RECEIVED record; both are delivered as outlets; inside `deliver` tally's states already equal a fresh refold; replay is `EVREPLAY_SAME` |
| `refusal_limit_stops_host` | the same variant with `refusal_limit` 2 and three asks on counter 7: `EVHOST_REFUSALS` after the group holding the second refusal is delivered |
| `a_refusal_in_tally_is_answered_by_the_desk` (T525c) | the same variant: requests 0, 1 and 2 asked, request 1 on counter 7. Tally stores one refusal, kiosk receives it, and the desk answers request 1 once with outcome 6, `total` 0, `counter` 0, its `cause` the `seq` of kiosk's RECEIVED refusal, delivered once; requests 0 and 2 are answered outcome 1; the host's states equal `exit_model.c`'s fold (`desk.book` with `waiting` 0); replay `EVREPLAY_SAME` (rulings AE5, T3). `refused_step_is_stored_routed_back_and_replayed` and `refusal_limit_stops_host` pass unchanged: the desk's answers are outlets they do not count |
| `every_start_is_announced_by_both_instances` | after the clean run `desk.roster` counts one `roll.present` from each system; after two more opens, each run to idle, three from each; the two instances' payloads differ only in `system` and the label |
| `outlets_of_last_group_are_delivered_again` | close after a run; reopen: `report.redelivered` equals the outlets of the last step group, each with the same (system, `seq`, `time_us`) as before and `again` true |
| `outlet_set_of_the_file_limits_redelivery` | a variant build that adds `desk.waiting` as an outlet: its first open redelivers no `desk.waiting` record of a group written by the old build (R2-12) |
| `removed_route_still_replays` | a file written with the demo's four routes, replayed by the nearest valid variant without the `roll.present` route: tally gains a fold-only module that consumes `roll.present`, so its wiring stays complete, and the route is removed: `EVREPLAY_SAME`, `report.unrouted` the folded `roll.present` steps of kiosk, states equal the host's (R2-12). The literal variant (the route removed, nothing else) is not a valid application: tally's `roll.present` then has no subscriber, and replay's strict plan refuses it before reading the file (`EVREPLAY_WIRING`, `EVWIRE_NO_SUBSCRIBER`), which `removed_route_variant_as_stated_fails_the_wiring_check` pins |
| `converted_prefix_replays` | a file written by the test through `rawfile`: a begun mark, an imported range of asks, routed records and answers with arbitrary causes and stamps that go back in time, then an ended mark; a host opens it, redelivers nothing (`report.redelivered` 0), runs the scenario's last 16 asks; replay is `EVREPLAY_SAME` with `imported` equal to the range's records, and no imported record was delivered by a link |

**Clarifications** (revision 5, eighth edit; none adds a requirement). Every test above can be asserted on the
merged runtime under rulings T2 to T5, V1 and W4:

- No test requires a pushed input to survive a restart. "Every ask" means every `desk.ask` record; a pushed ask
  whose step never committed has none. In `crash_at_every_write_point_recovers`, a repeated ask (requests 0 to 2)
  lost in the crash while its request is already taken is not pushed again by the rule above and has no
  record, so it needs no answer.
- In `redelivered_effect_is_not_performed`, the stand-in pushed during redelivery runs because each iteration has
  one crash only: the stated limit of 9.3 (ruling V1) needs a second death after the start group commits.
- `removed_route_still_replays` is `EVREPLAY_SAME` with `report.unrouted` counting the folded RECEIVED
  `roll.present` records of kiosk (10.2 step 4); `cross_system_delivery_is_exactly_once` requires `unrouted` 0
  because its build has every route. Revision 5 named the literal variant, which the runtime rightly refuses
  (T529's finding); the row above names the variant the merged test uses.
- `demo_run_answers_every_ask` holds with T525b whatever the turn order; the desk's waits are on routed records,
  which are durable, so V1's rule does not apply to it.

**As merged (T529, T529b, T525c).** `apps/demo/exit` holds every test above, 68 test targets (67 with T529b, and
`a_refusal_in_tally_is_answered_by_the_desk` of T525c) and 99 ctest cases with 22 negatives (each proves that its
check catches a planted fault), all under 2.1 s in both modes. T529b widened it
with: `removed_route_with_pending_records_is_refused` (T518b on the demo, the file unchanged) and its twin that
opens once the record is delivered; `crash_twice_at_every_pair_recovers` (a death at every write point, then a
second death at each of the second process's first 16 file steps); `crash_during_reopen_recovers` and
`reopen_limit` (ruling V1's crash form pinned with its exact condition); `crash_during_redelivery_recovers` (a death
before or inside every redelivered `deliver`); `damaged_records_are_refused` and
`damaged_commit_and_header_are_refused` (one byte flipped at listed places: `EVHOST_CORRUPT`, nothing changed, no
poison; a damaged last COMMIT cut as a torn tail, the stated limit of 8.4); `resealed_records_answer_as_stated`
and `resealed_commit_and_header_answer_as_stated` (CRCs recomputed: what the host accepts and what replay catches,
10.2 "What only replay catches"); `damaged_inbox_stops_the_host` (T519c on the demo).

**What it does not cover** (`apps/demo/exit/README.md`, "Stated limits"): a third crash, and a second one past the
second process's first 16 file steps; a death at the very instant inside `deliver` (it is modelled as a death at the
next file step); damage of more than one byte, a lost page inside a committed group, damage to an OPEN or IMPORT
body, damage combined with a crash; ruling V1's three forms without a crash on the demo (they are pinned on the
fixture systems of `lib/rt/evhost/tests/evhost_limit_test.c`); blob windows; a real lock (no `ports_lock_t` adapter
exists yet, so `second_writer_is_refused` and `demo_bench` use the fake lock). Past request 255 the demo's
measurements mostly time the duplicate path. One case changes with T514b (8.4b): a header resealed with another
file value, which today cuts the whole 35,640-byte file and opens empty, becomes `EVHOST_CORRUPT`.

Measurements, written down by the lead in `plan/wave5/decisions.md` with the machine and the date:

| Target | How | Reported |
|---|---|---|
| `demo_perf` (`c_perf`, sizes 1,000 and 4,000 asks, seed 1) | `perf_run` opens a fresh host on a fresh simfs in static storage, pushes `n` asks, runs to idle and returns a digest of the states | instructions per stored record at both sizes (the ratio shows linearity); `wall_ns_median` as a cross-check only |
| `demo_bench <directory> <asks> <group_steps>` (`c_binary`) | on `lib/io/posix_fs` and `lib/io/posix_clock`; 100,000 asks; `group_steps` 1 and 64; three runs each, median | one JSON line: asks, records, bytes, groups, fsyncs, seconds, nanoseconds per record, records per second |
| `demo_bench --sync-probe <directory>` | 1,000 `append_sync` calls of 4 KiB and 1,000 of 40 bytes, alternating | median microseconds of each: the second size is the cost of the COMMIT's own sync (ruling C1) |
| `demo_bench --refold <directory> <asks>` | `asks` asks, then one refusing ask through the test-only variant | nanoseconds of the refold, bytes refolded, nanoseconds per MiB (ruling E3) |

Nanoseconds per event is the run's monotonic time divided by the records stored (inputs, cascade, RECEIVED and
runtime records alike); events per second is its inverse. The bench writes under a directory the lead gives, on
`/data`, and uses the fake lock until a `ports_lock_t` adapter exists.

The phase is done when every test above passes in both modes on the `wave5` branch, `tools/wave5-check.sh` is
clean, and the measurements are written down.

## 12. What other designs can rely on

This section is complete on its own: `host.md` and `port.md` can be revised against it without reading the rest.
Names are exact; "§" points into this file only for detail.

What changed for the two designs since the versions they cite (`host.md` cites version 4, `port.md` version 3):
the wiring findings are numbered 1 to 16, 17 to 22 and 23 to 25, because `module-name-clash` (ruling S3) is
finding 16 ("wiring findings" below; `host.md` 0.2 and its section 13 still say 1 to 15, 16 to 21, 22 to 24 and
"findings 1 to 24"); a module name belongs to one module object per system ("module names"); the tail fold
thunk has an exact new form and open slots have an emit function ("typed fold", "emitting", "open slots"); a
package has at most 2,000 code lines and `lib/rt` has a scope ("limits", "paths"); the blob install call, which
`port.md` still lists as missing (its Q2 and Appendix A), has been declared since version 4 ("blobs"). Names of
one or two letters are gone: `ev_route` has `into` and `into_kind` instead of `to` and `to_kind` ("routes"), and the
reports of `evcat`, `evhost` and `evreplay` have `result` instead of `rc`.

### 12.1 For `host.md`

| Item | Exact form | Limits and rules |
|---|---|---|
| contract header | `lib/rt/evcontract/evcontract.h`, frozen when T510 merges | nothing else may change it |
| event head | `ev_head {uint32_t len; uint16_t kind; uint16_t reserved; uint64_t seq; uint64_t cause; int64_t time_us;}`, 32 bytes | `time_us` is `INT64_MIN` when unknown (`ev_time_known`) |
| time | one stamp per step, on every record of the step. A driver input's step and `rt.started` read the wall clock; a step started by a routed record carries that record's stamp from its origin, so a call keeps its admission time through every system; a routed-back `rt.step_refused` keeps the stamp too; a redelivered outlet carries its stored stamp; an imported record carries its old stamp (ruling N1) | not monotonic within a stream; nothing may assume it is |
| bounds | a value a handler or fold uses as an index, a size or a count is checked in code; a stored, routed or imported record gets the layout check only (decision 47) | ranges only widen (lock range lines); tightening needs a new entry |
| handler | `void <module>_on_<event>(const ev_view *view, const ev_head *head, const <entry> *event, ev_out *out)`; `event` is a local copy | four parameters; nothing kept after return |
| typed fold | `void <module>_<selector>_on_<event>(<state type> *state, const ev_head *head, const <entry> *event)`, plus `ev_bytes tail` for a tail entry | the thunk builds the tail as `uint32_t fixed = sizeof event; ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};` (§5.2, exact text) |
| reading | `ev_view_state(view, index, bytes)` (through glue accessors), `ev_view_tail(view, &bytes)` | tails are bytes; tail records are copied out with `memcpy` |
| emitting | glue emit functions: `bool <module>_emit_<entry>(ev_out *, const <entry> *)`; with a tail `unsigned char *<module>_emit_<entry>(ev_out *, const <entry> *, uint32_t tail_bytes)` then `ev_commit(out)`; through an open slot `unsigned char *<module>_emit_slot(ev_out *out, const ev_view *view, uint16_t slot, uint32_t bytes)`, fill `bytes`, then `ev_commit(out)` | fixed part at most 256 bytes; event at most 65,536 bytes; at most `most` (≤ 64) records of a kind per call, as declared |
| scratch | `void *ev_scratch(ev_out *out, uint32_t *bytes)`; module field `scratch_bytes` | zeroed before each call of that module; at most 16 MiB; the application declares the scratch object as a union of every module's scratch type and passes it in `evhost_config.scratch` |
| blobs | `const unsigned char *ev_view_blob(const ev_view *view, const unsigned char *hash, uint32_t *bytes)`; the install call `typedef const unsigned char *(*evhost_blob_fn)(void *context, const unsigned char *hash, uint32_t *bytes);` and `void evhost_set_blobs(evhost *host, evhost_blob_fn window, void *context);`, called before `evhost_open` (§3.10) | the view's `ev_blob_fn` is the step engine's, which calls the window only for a hash whose 32 bytes appear in the payload of the handled event and returns NULL otherwise; NULL when nothing is installed (every phase 1 application); the header does not change; `evreplay_config.blobs` takes the same window for replay |
| instance identity | `ev_view_system(view)` (index + 1), `ev_view_base(view)` (`scope × 4096`, 0 at system scope), `ev_view_kind(view, slot)` | for payload fields such as host.md's `scope`; never compute a kind to emit, use a slot |
| kinds | `scope × 4096 + index`; subsystems 1 to 5, foreign 15, slots `EV_SCOPE_SLOT` 14, runtime 0 | at most 4,095 entries per catalog; `EV_NO_KIND` 0xFFFF |
| runtime kinds | 0 `rt.step_refused` (`ev_step_refused`, 32 bytes, §9.4), 1 `rt.started` (`ev_started {uint64_t starts;}`) | modules may handle `rt.started`, and `rt.step_refused` only as a refusal routed back to them (T516c, 9.4); may fold both; may emit neither |
| start event | one `rt.started` step per system after every open, before any link or pushed input | replaces host.md's `host.started` |
| generic modules | `lib/mod/<library>/`, module name `<library>.<word>`, kinds by slot (`ev_module.slots`), one instance per subsystem that lists the module (`ev_instance`) | an event of a subsystem reaches only its instance |
| module names | one module object per name in a system, across its subsystems and its system scope (ruling S3); one generic module may have an instance in each subsystem | finding 16 `module-name-clash`; a module twice in one subsystem is finding 4 `name-twice` |
| open slots | `slots[i] = NULL`, emit rows only, `.entry = NULL`; the system declaration binds the kind (`ev_bind {slot, kind}`); the module emits with `<module>_emit_slot` (§5.2) | how `unwrap` emits each subsystem's typed requests and `mcpserve` the envelopes; an inert or undeclared slot refuses the step (`EV_REFUSED_UNDECLARED_EMIT`) |
| fan-in | extra binds on a handled or folded slot | one instance takes the same entry as several kinds of its system |
| library catalogs | `ev_catalog` with `scope = EV_SCOPE_LIBRARY`, name `<library>`, entries `<library>.<word>`, own lock `lock 1 <library> library`; subsystem catalogs list the entries by pointer and name the library in `libraries` | same name and hash in every catalog; a library name may not equal a subsystem name of a system that lists it |
| constant selectors | a selector with no fold rows; the content comes from the instance's `initial` object | copied at build and every refold |
| system-scope selectors | `ev_system.shared`, modules at `systems/<S>/shared/<module>`, names `<system>.<word>` | fold-only, external kinds only, readable by every subsystem of S; at most 8 per system |
| refused steps and folds | 9.4 "What a refused step stores and folds": the input and `rt.step_refused` are stored and folded (live or at the refold that follows, at recovery, in replay, in the kit); the cascade's outputs are dropped; a routed input's refusal is routed back | ruling AE1: a module changes a conversation only in folds of its own records; an input's fold records only that it was seen; every module with a conversation has `a_refused_step_leaves_the_conversation_open` on the kit (4.8 item 11); `host.md` 3.8 (T560b) and its sweep apply it |
| states | one object per instance of the module's state struct, declared in the system declaration; no two state objects of an application overlap, in one system or in two | at most 64 MiB per instance; the runtime uses `memcpy`/`memset` only; an overlap is `EVPLAN_STATE_SHARED`, so `EVHOST_WIRING` at open; an instance's `initial` object may not overlap any state, its own included |
| handler memory | a handler writes only the payload of its open reservations; with `check_states` (every test, not production) the engine refuses a write anywhere else in the area (within the 4,096-byte guard window when the call returns, farther when the step ends), the scratch past the module's size, the plan or any state, and a record changed and resealed, and a fold that writes outside its own selector (§3.8, §7.5); the host refuses to commit a group whose earlier steps changed (`EVHOST_DAMAGED`) | reasons stay 1 to 9: `EV_REFUSED_SEAL_BROKEN`, `EV_REFUSED_INVALID_EMIT`, `EV_REFUSED_STATE_CHANGED`; in production a stray write never enters a later record, and anything else shows as a replay difference |
| routes | `ev_route {from, from_kind, into, into_kind, entry, backfill}` | one-to-one, one-to-many, many-to-one; at most 256; §6.4; a route must be fed (an input or an emit of its kind in `from`) and read (a handler, fold or outlet of its kind in `into`), "plan rules" |
| driver input | `evhost_push(evhost *, const evhost_input *)` with `evhost_input {uint16_t system; uint16_t kind; uint32_t len; const void *payload;}` | results `OK`, `NOT_OPEN`, `ARG`, `NOT_INPUT`, `INVALID`, `FULL` (the inbox holds `inbox_inputs` inputs or has no room for the bytes, or free space is below the push mark `P`); no sequence number; allowed inside `deliver`, during the redelivery of an open too (§9.5) |
| count of starts | `uint64_t evhost_starts(const evhost *)` | 1 on a new file's first open; a connection id can be (starts, counter) |
| outlets | `bool deliver(void *context, const evhost_delivery *delivery)` in `evhost_outlet`, with `evhost_delivery {uint16_t system; bool again; ev_head head; const unsigned char *payload;}` | declared outlets (`ev_system.outlets`) and `rt.step_refused`; after the COMMIT sync; file order; at least once (the last step group again after every open, `again` true, only kinds that were outlets when it was written and still are); duplicates by (system, `head.seq`); false closes the host; `evhost_close` inside `deliver` does nothing |
| redelivered effects | a delivery with `again` true that requests an effect is never performed: the driver pushes that effect's unknown-outcome result (ruling J10, M2), from inside `deliver` if it likes; redelivery runs once the host is open, so the push succeeds, and the input runs after its system's `rt.started` (ruling Q1) | only replies and other harmless outlets may be acted on again. **Stated limit (§9.3 "answers to effects"): an answer a driver pushes is lost if the process dies before its group commits and a later group committed; the request is then never redelivered. Every module waiting for a driver's answer ends each open wait at `rt.started` as "outcome unknown" and each wait at a due time checked on `clock.tick`, with the tests `a_wait_open_at_a_restart_is_settled`, `a_wait_with_no_answer_ends_at_its_deadline`, `an_answer_after_the_wait_ended_changes_nothing` (§4.8 item 9).** In host.md: `outcall` (UNKNOWN at start, LOST at `deadline_us` + 15 s) and so `signin.fetch`, which waits on `outcall`; `mcpserve` (`due_us` 100 s, calls cleared by `rt.started`); the `http.send` path (the pending call leaves at `last`, `http.closed` or `rt.started`) are covered; the owner of a blob stream waiting for `io.blob_stored` is not stated (host.md "the owner starts its stream again" says neither when nor by what) |
| restarts | every open appends an OPEN group and a start group; the host is open (pushes and accessors work) from the OPEN group on, before redelivery | a supervisor backs off after `EVHOST_OUTLET` or `EVHOST_REFUSALS` |
| host calls | `evhost_memory_bytes`, `evhost_open`, `evhost_push`, `evhost_run`, `evhost_close`, `evhost_is_open`, `evhost_starts`, `evhost_next_seq`, `evhost_synced_end`, `evhost_selector`, `evhost_state` | `evhost_run` builds one group; `EVHOST_IDLE` when nothing ran; `EVHOST_LOW_SPACE` when work is ready but free space is below the step mark `S` (the host stays open; retry later); `EVHOST_DAMAGED` when a record of the group was changed after its seal (nothing written, the host closes); plus `evhost_set_blobs`; after T519d, `evhost_space_read(const evhost *, evhost_space *)` with `evhost_space {uint64_t free_bytes; uint64_t step_mark; uint64_t push_mark;}`: the last reading and the marks `S` and `P`, no port read, false with zeroes on a host that is not open; with nothing ready `evhost_run` is `EVHOST_IDLE` whatever the space, so pushes are refused for space exactly when `free_bytes < push_mark` (§3.10 "The space figures") |
| configuration | `evhost_config` (§3.10): files, file name (at most 55 bytes), `ports_lock_t` lock and key, wall clock, `ports_random_t` (the file value at creation), outlet, guard, plan tables, memory, scratch, group bytes, window bytes, block bytes, group steps, refusal limit, push reserve, `check_states` | a `ports_lock_t` adapter for `lib/io` is host.md's to write; `reserve_bytes` at least the drain bound `D` (§3.10, §8.7) |
| inbox | `ev_system.inbox_bytes` and `ev_system.inbox_inputs` (the most inputs queued at once, 1 to 65,536 for a system with inputs) | free-space marks: `F = (16 + 32,768 + 40 + slack) + Σ (step_bytes + 40 + slack)`, after T514b `cut +` that with `cut = 48 + group_bytes + 40 + slack` (ruling AA2, 8.7), `S = F + group_bytes + 40 + slack`, `D = Σ inbox_inputs × step_bytes`, `P = S + reserve_bytes` with `reserve_bytes >= D`, `slack = 2 × block_bytes` (ruling Q6); host.md and port.md state their figures with this formula |
| poison | `<file>.poisoned` next to the file after a failed sync and a failed truncate; every writable open is `EVHOST_POISONED` until the host binary's operator command calls `rawfile_unpoison` | the command's rule: only after a reboot or an `evreplay_run` that returned `EVREPLAY_SAME`; the file name is at most 55 bytes |
| cuts and the side file | after T514b: **the runtime never destroys a byte of an event file it did not write in the current open.** A torn tail is cut only after it is saved whole and synced in `<file>.cut` (§8.4b, format there); a file with no verifying COMMIT and more than 32,824 bytes after its header is refused (`EVHOST_CORRUPT`), not cut | a side file that cannot be written (I/O, no space, above 64 cuts' worth) fails the open closed: `EVHOST_UNSAVED`, nothing cut; the floor `F` holds one saved cut (8.7, ruling AA2), so a disk the host itself filled to its marks never makes a save fail; the operator reads, keeps and removes `<file>.cut`, the runtime never does; the root prints a line for each cut and for `EVHOST_UNSAVED` (§8.4b) |
| input order | §9.1 table: round robin over systems; a system with both ready alternates link and inbox, starting with the inbox after open (ruling M7) | nothing more may be assumed; a port step "copied before the next tick" is no longer guaranteed when routed records are pending |
| imports | a host never opens a file with a begun IMPORT mark and no ended mark (`EVHOST_LINKS`); nothing of an imported range is redelivered or routed | §10.3 |
| ticks | a clock tick is an ordinary driver input of the systems that declare it (ruling G10) | stored like every input |
| limits | 16 systems; 5 subsystems; 20 instances per subsystem, generic ones included; 8 system-scope instances; 64 handler rows, 8 selectors, 16 reads, 64 slots per module; 16 emits per row; 64 folds per selector; step ≤ 16 MiB; inbox ≤ 64 MiB; a package at most 2,000 code lines, tests not counted | the counts are finding 2 `too-many` of the wiring check; the package size is `module-too-large` of `tools/evborders.py` (§7.4) |
| wiring findings | `evwire_check` findings 1 to 16, `evreach_check` 17 to 22, `evplan_build` 23 to 25 (`cascade-cycle`, `step-budget-exceeded`, `inbox-too-small`); the value of each `evwire_finding` is its number; names as in revision 3 plus `module-name-clash` | §7.1; the bound of §7.2 is unchanged |
| plan rules | `evplan_build` results besides `EVPLAN_WIRING`: `EVPLAN_STATE_SHARED` (no two state objects overlap), and in strict mode `EVPLAN_ROUTED_UNREAD` (a kind routed into S needs a handler, fold or outlet of S; a route out does not count, RECEIVED records are never routed on), `EVPLAN_ROUTE_UNFED` (a route's `from_kind` must be an input or an emitted kind of `from`), `EVPLAN_FOREIGN_INPUT` (an input of a foreign kind must be routed out); names from `evplan_result_name` | §3.7; each is `EVHOST_WIRING` at open |
| paths | `systems/<system>/<subsystem>/<module>`, `apps/<application>/`, `lib/mod/<library>` and `lib/mod/<library>/<module>` (AM1), `lib/drv/`, `lib/edge/`, `lib/view/`; modules may use `lib/view` and library catalogs; drivers, edge libraries and view libraries may use the lists `driver_may_use`, `edge_may_use`, `view_may_use` of `tools/evscopes.toml` (host.md's lists) and their own kind's root; `lib/rt` packages `runtime_may_use` (`lib/base`) and `lib/rt`; a test of any kind also `test_may_use` | §7.4; finding `library-reaches-outside` |
| module tests | `evtest` bench (§3.12) with `evtest_config.system_name` the real system's name; a test may depend on modules of its own subsystem and on the generic modules of `lib/mod` (AM2) | no recording `ev_out`: deliver one event and read the outputs |

### 12.2 For `port.md`

| Need | What the runtime gives |
|---|---|
| R1 catalog pieces | the catalog form of §4.1, the lock (§3.3), the layout and value checks, table dispatch and glue (§5); nested structs with dotted names and `char` text fields |
| R2 system-scope selectors | §6.5; copies of another system's state are such selectors over its external events arriving on a link |
| R3 delivery | a RECEIVED record in the target stream (§8.2) holding the origin system, `seq` and offset, never routed on, so a ported system that relays a kind must handle it and emit its own (12.1 "plan rules"); order as in §9.1; a delivery is always in a later group than its origin, so the converter writes deliveries in a following group |
| R4 read rule | a handler sees state before its event; the cascade is breadth first |
| R5 start event | `rt.started`, payload `starts`; a sync state that "folds only events since the last start" folds `rt.started` and resets |
| R6 offline file access | `rawfile_open` with `read_only` and a visit reads committed groups only (the lake writer, dumps; a read-only open is not stopped by a poison mark); `rawfile_open` with a `ports_random_t` (and `import` for a converted file), `rawfile_put_event`, `rawfile_seal`, `rawfile_put_body` and `rawfile_commit` write a new file (the converter). A tool that copies raw file bytes never copies them into an event: the header's file value must stay out of every payload (ruling O). A reader in another process may see the last group before its COMMIT is synced; the lake writer checks at its next run that the last group it copied still ends with the same COMMIT (offset, `group_number`, CRC) and drops it if not (decision 33) |
| R7 projections | `evreplay_run` with `fold_only`, then `evreplay_selector` and `evreplay_state` |
| R8 numbers and time | `seq` from 1 per system, contiguous; `time_us` is the step's stamp, which a routed step takes from its origin, so it is not monotonic within a stream (ruling N1): the head carries "when this call was admitted", and a payload keeps a time field only where the time is data; inside the imported range `cause` may be anything, 0 included; after it, `cause` 0 means an input |
| event files | the guarantee of 12.1 "cuts and the side file": after T514b no byte of an event file is destroyed unless the current open wrote it; a cut is saved in `<file>.cut` first, and a long commitless file is refused |
| converted files | the imported range of §10.3: the converter creates the file with `import`, so its first group, a begun IMPORT mark, is part of the creating `replace`; then the converted groups, then a group with the ended mark; a host refuses a file whose import did not end; the converter runs `evcat_layout` and `evcat_values` on every record it writes, widens a range rather than change data (ruling O5), and sets each head's `time_us` from the old record's stamp; replay folds the range and re-runs nothing in it; links never deliver it and nothing in it is redelivered |
| free space | the formula of 12.1 "inbox" (ruling Q6); port.md states each ported system's `inbox_inputs` and the resulting `D` and `P` |
| ranges | each field's range is in its lock line and may only widen (`evlock.py grows`); a ported module bounds-checks in code every value it uses as an index, a size or a count, and its fuzz target feeds stored payloads to folds and handlers (decision 47) |
| `imported_call` | must be an entry of a subsystem catalog, named `<subsystem>.imported_call` |
| R9 parse budget | no larger budget: a step is at most 16 MiB and a call emits at most 64 of a kind; a large answer is parsed as a walk of bounded steps (ruling G11) |
| R10 clock | ticks are ordinary inputs pushed by the clock driver (ruling G10) |
| subsystem counts | at most 5 subsystems per system and 20 instances per subsystem, generic instances counted (ruling F4); system-scope instances are not subsystems, at most 8; all three are finding 2 `too-many` |
| module names | one module object per name in a system (ruling S3, finding 16 `module-name-clash`): Money's shared `money.sales` and `money.ledger` and modules `sales` and `ledger` of its subsystem `money` clash, so one pair is renamed (`review-consistency-2.md` finding 3) |
| module size | at most 2,000 code lines per package, tests not counted (`module-too-large`, §7.4) |
| blobs | `ev_view_blob` with the install call `evhost_set_blobs` (12.1 "blobs"; declared since version 4, so `port.md`'s Q2 is answered) |
| module tests | may depend on modules of the same subsystem (ruling G7) and on the generic modules of `lib/mod` (AM2); the bench takes the system's name (`evtest_config.system_name`), so system-scope instances can be benched |
| refused steps and folds | as 12.1: the input of a refused step is folded, its outputs are not; a Money or Venue module closes or answers a conversation only through folds of its own records (ruling AE1), and has `a_refused_step_leaves_the_conversation_open`; a module that forwards a request to another system handles the routed `rt.step_refused` of that request and answers its asker (ruling AE5, after T516c; 4.8 item 12), with `a_refusal_routed_back_is_answered` |
| states | no two instances share or overlap a state object, across systems too, and no `initial` object overlaps a state (`EVPLAN_STATE_SHARED`); a ported module that kept one state for several instances needs one object each |
| handler memory | as 12.1 "handler memory": a ported module's tests run with `check_states`, which refuses any write outside its reservations; a module that relied on scratch past its declared size or on writing into its view fails there |
| driver answers | **a ported module that waits for a driver's answer (a sync module's result, an unknown-outcome handler) follows §4.8 item 9: it settles every wait open at `rt.started`, and every wait whose count of seconds left a `clock.tick` brings to 0 (AE2; data times stay times, AH1), with the tests named there; the runtime does not redeliver a request whose answer was lost in a crash (§9.3)** |
| not given | a read by `cause`; any cross-system order beyond §9.1; snapshots |

## 13. Tasks

Every task: one worktree `/data/simple-wt/<T>`, branch `task/<T>`, the rules of `plan/wave5.md` section 2, the
style rules (`tasks/STYLE.md` in the private repository), a `README.md` per module with the contract tables of
this file, every public behaviour tested by a test named after it, both modes, `tools/wave5-check.sh` clean once
T522 is merged. Headers of section 3 are copied exactly; a task that finds one wrong stops and reports. One task
holds one module; a task may also hold the one catalog directory that module needs (ruling H4, as ruling L
accepts it). "Opus" marks the stronger model; the reason is given where ruling H5 applies.

| Task | Paths | Depends on | Tests the implementer writes (by behaviour) | Done when | Model |
|---|---|---|---|---|---|
| T510 (merged) | `lib/rt/evcontract/` | — | head layout and offsets; each inline call reaches its function pointer; `ev_view_state` refuses an index past `read_count` and a wrong size; `ev_view_tail`; `ev_view_blob` NULL without a blob function; `ev_view_kind` past the slots; `ev_time_known` | header byte-identical to 3.1 | Sonnet |
| T511 (merged) | `lib/rt/evdecl/` with `runtime.lock` | T510 | `rt.step_refused` and `rt.started` layouts; the runtime rows, `reason` bounded 1..9; `EV_REFUSED_SEAL_BROKEN` is 9; `ev_system.inbox_inputs` and `EV_MAX_INBOX_INPUTS`; every kind below `EV_NO_KIND`; overheads match 8.2 | header identical to 3.2; rows and `runtime.lock` (with its range line) as 3.2 | Sonnet |
| T512 (merged) | `lib/rt/evcat/` | T511 | one test per `evcat_rc`, a text tail without a part field among the `EVCAT_TAIL` cases; both canonical vectors of 3.3; ranges change no hash; every lock of this file, range lines included, as a fixture (layouts copied into `tests/`); the runtime lock test; one test per `evcat_lock_rc` with its `expected`, `EVCAT_LOCK_RANGE_CHANGED` for a changed, a missing and an extra range line; each `evcat_validity`, both tail forms; wrap seeds (parts summing past 2^32, count × size past 2^32); unsigned bounds compared as unsigned; fuzz `evcat_lock_fuzz`, `evcat_layout_fuzz` | all vectors and locks match; fuzzers clean | Opus: parsers (lock files, payload layouts) |
| T513 (merged) | `lib/sim/simfs/` | — | `SIMFS_FAULT_DIE` k at every step of `replace`, `append_sync`, `truncate` and `remove` leaves the durable state that `CRASH` k leaves; after it every table call, reads and `free_bytes` included, returns `E_IO` with 0 steps and no effect; DIE `arg` 0 is refused by `simfs_fault` (false); DIE armed in one call fires in a later one (counts run across calls); a call that fails before its first step (ARG, NAME, NOT_FOUND, NO_SPACE) leaves DIE armed; while dead, `simfs_fault` arms nothing and returns false, and `simfs_fault(NONE)` does not revive; `bool simfs_revive(simfs_t *fs)` makes calls work again on the durable state, disarms every fault and returns true, and returns false for NULL or an uninitialised simfs; `simfs_init` clears the dead state; `DIE` 2 after a `TORN_APPEND` keeps the torn bytes; every existing simfs test passes unchanged | `lib/sim/simfs/README.md` documents DIE and revive (the header gains only the enum value and the prototype, no comments, `plan/wave5.md` style rule); the old suite is untouched and green (ruling M4, Q2, R3-8) | Sonnet: a small, fully specified addition to a simulation |
| T514 (merged) | `lib/rt/rawfile/` | T510, T513 | CRC vector; header (file value at 24) and every record layout byte by byte, the 40-byte COMMIT; put, body, seal and parse with their caps, parse checking structure only and giving a COMMIT's bytes 16 to 40; create with a `simrng` port, create with `import` (header and begun group in one `replace`), open, commit with the CRC check before it (`RAWFILE_DAMAGED`), cursor; the poison mark and `rawfile_unpoison`; read-only open of a marked file; the table of 8.9, with the `tear_port` test wrapper; fuzz `rawfile_open_fuzz`, `rawfile_parse_fuzz` | 8.9 complete, on DIE where it says DIE | Opus: file format and parser |
| T515a (merged) | `lib/rt/evwire/` | T512 | one fixture application per finding 1 to 16 that fails with exactly that finding, and a passing twin, including a handled slot bound to another subsystem's kind (`slot-unresolved`, with a fold-only twin that passes); `module-name-clash`: a system-scope `money.sales` and a module `money.sales` of subsystem `money`, its twin with `money.sales_book`, and one generic module in two subsystems, which passes; `too-many` for six subsystems, for 21 instances in one subsystem (generic ones among them) and for nine system-scope instances, with twins at 5, 20 and 8; the order (two faults, the first reported); bench mode skips strict-only findings; slot resolution order (bind, own, foreign); open slots; fan-in binds; library and generic names; finding names of all 25 | every finding 1 to 16 and each cap has a failing fixture and a passing twin | Opus: decides what wiring is allowed, the gate's judge in waiting |
| T515b (merged) | `lib/rt/evreach/` | T515a | one fixture application per finding 17 to 22 that fails with exactly that finding, and a passing twin, including a route into a kind nobody consumes (`event-without-subscriber`); a route whose `from` or `into` is past the systems, which `evwire_check` passes and finding 20 reports; the order; bench mode skips findings 21 and 22 | 3.14 complete; every finding 17 to 22 has a failing fixture and a passing twin | Opus: as T515a |
| T516 (merged) | `lib/rt/evplan/` (with the bound) | T515b | `evplan_need` exact for fixtures; build results, a finding of each of `evwire_check` and `evreach_check` reported through `evplan_build` (one call of `evreach_check`, no second `evwire_check`); each link rule in strict mode with its report, and skipped in bench mode: `EVPLAN_ROUTED_UNREAD` for a kind routed into S whose only "consumer" is a route out of S, its twin with a fold row of S on that kind; `EVPLAN_ROUTE_UNFED` for a route whose `from_kind` nothing in `from` emits or takes as input (a fold of it there does not help), its twin with an emit row; `EVPLAN_FOREIGN_INPUT` for an input of a foreign kind with no route out (one with a `EV_RECORDED_ONLY` entry and nothing consuming it, one handled in S), its twin with a route out; the demo passes all three; `EVPLAN_EMITTED` set on primary emit kinds after relocation; `evplan_result_name` for every result; `EVPLAN_STATE_SHARED` for two instances on one state object (in one system, and in two systems), for two state objects whose ranges overlap without sharing a start (one inside a larger array at an offset), each with its report, and a passing twin whose objects lie end to end; nothing written to any table or state on that result; kind rows (order, flags, targets); relocation per instance and fan-in references; views (reads, slots, system, base); initial content copied, zero without; `clear_states` touches one system; `selector_named` with ambiguity; a failed build leaves accessors empty; a three-kind cycle; the bound of a fan-out fixture exactly; routed +16; `rt.started`; routed refusal 96; budget finding with bytes and limit; inbox finding; bench mode checks cycles only; `evplan_step_bound`; the demo's 7.2 figures | 3.6, 3.7 and 7.2 tested clause by clause | Sonnet |
| T516b (merged) | `lib/rt/evplan/` | T516 | `state-shared` covers `initial` (3.7 "state objects"): an instance whose `initial` is its own state object fails; one whose `initial` lies inside another instance's state at an offset fails; one whose `initial` overlaps its own state partially (the state inside a larger array, the initial a few bytes before it) fails; each with its report (`limit` 1, `kind` and `other` the state's instance); twins: an `initial` in its own `const` object passes, and two instances sharing one `initial` object pass; the README's `memmove` note says the overlap is now refused | 3.7 "state objects" tested clause by clause | Sonnet |
| T517 (merged) | `lib/rt/evstep/` | T514, T516 | input record bytes; FIFO of a fan-out cascade; a handler sees state before its event; folds after handlers; `seq` at return in commit order; `cause`; every record of a step carries the input's `time_us`, whatever it is; slot relocation at reserve; one test per `ev_refusal` with fixture modules, including a write after `ev_commit`, a state change, and a raw write into the handled record (`EV_REFUSED_SEAL_BROKEN`, input record rewritten); refusal record bytes; cut-back zeroes; scratch zeroed and sized; the tail set only during the call; the blob function: a hash named in the handled payload reaches the window, another hash and a NULL window give NULL; `evstep_call`; `evstep_fold`; same input, same bytes; fuzz `evstep_input_fuzz` | 3.8 complete | Opus: the engine every module trusts to seal records |
| T517b (merged) | `lib/rt/evstep/` | T517 | the memory checks of 3.8 "Memory a handler may not write", each with a cheating `probe.act` behaviour and a behaving twin, with the flag on and off: a change to the handled record, the input and an earlier record of the step, each also resealed with `rawfile_seal` (`EV_REFUSED_SEAL_BROKEN` naming the calling instance); one byte written past the reservation, inside and past the step's budget (`EV_REFUSED_INVALID_EMIT`, `emit_kind` `EV_NO_KIND`); one byte past the declared scratch, the own view's `tail` and another instance's `reads`, a kind row and a reference (`EV_REFUSED_STATE_CHANGED`); a write into a state of another system; a non-zero byte past `used` on entry is `EVSTEP_ARG` with the flag and accepted without it; the same for `evstep_call`, its payload included; with the flag off: the cheats are not refused, the records stay valid and a later record never carries a stray byte (`reserve` zeroes its whole span); every refusal's area exactly the input plus the refusal; the fuzz target's guards extended to the plan; the costs measured in the README | 3.8 tested clause by clause, "Memory a handler may not write" included | Opus: the guarantee every module test rests on |
| T518 (merged) | `lib/rt/evlink/` | T514, T516 | OPEN body bytes with outlet sets; identity checks; route start offsets; new targets; backfill rules; IMPORT marks (begun first, at byte 64 with system count 0, ended once, `EVLINK_IMPORT` for begun without ended, `import_end`); last step group never inside the range; prior outlet set across OPENs with and without step groups between; position after RECEIVED; peek and take order across routes; many-to-one; routed refusal; replay mode: model routes from OPEN (a route this build removed still checks), skipped, mismatch of origin, kind, `time_us`, payload, group; pending; fuzz on OPEN and IMPORT body decoding | 3.9 complete | Opus: file format |
| T519a (merged) | `lib/rt/evinbox/` | T516 | init; push results, `EVINBOX_FULL` by count and by bytes, nothing changed on a failure; the skip at the end; FIFO order; peek and take; zeroed bytes after take and clear; `evinbox_first` for each combination of an empty or non-empty inbox, a ready or idle link and `inbox_next`, and the alternation over a sequence of takes; fuzz `evinbox_fuzz` over push and take sequences | 3.13 complete | Sonnet |
| T519b (merged) | `lib/rt/evhost/` | T517b, T518, T519a | the group area zeroed at open and after every commit; with `check_states`, a later step that changes an earlier step's record in the group, resealed or not, makes `evhost_run` `EVHOST_DAMAGED` with nothing of the group written, and without the flag the resealed change is committed (the documented production gap); each `evhost_open` result, `EVHOST_ARG` for a long file name, `EVHOST_LINKS` for an unfinished import, `EVHOST_DAMAGED`; the open sequence of 9.5 step by step, the host open from the OPEN group: a push inside a redelivery's `deliver` returns OK and its step follows `rt.started`, the accessors answer during redelivery, `report.free_bytes` read before the OPEN group, pushed inputs dropped when the open then fails; lock; poison by guard and by mark; group limit; push results, `FULL` by count and below `P`; `LOW_SPACE` below `S` with inputs and with routed records, host still open; the open exempt from the marks; the order of 9.1 (round robin, alternation through `evinbox_first`, every close rule); a routed step stamped with its origin's `time_us`, a driver step and `rt.started` from the wall clock, unknown when unsynced and on overflow; outlets after the second sync with `again` false; redelivery with `again` true, limited to prior and current outlets; `deliver` false; push, run and close inside `deliver`; refold before delivery; refusal limit; accessors after close; start group; `evhost_set_blobs` before open reaches the engine, on an open host does nothing; a route added later starts at the end; backfill into a new system; fixture systems live in `tests/` | 3.10 tested clause by clause | Opus |
| T518b (merged) | `lib/rt/evlink/` (`evlink.h`, `src/evlink_routes.c`, tests), `lib/rt/evhost/src/evhost_recover.c` (one mapping line), `lib/rt/evhost/tests` | T519b; parallel with T519c (no file in common but `lib/rt/evhost/BUCK` if a test target is added) | `evlink_begin` in live mode, for each route the last OPEN listed and this build lacks, looks for an EVENT of its `from_kind` in its source system at or after the larger of its `since` and its target's position, up to the synced end; if one exists it returns `EVLINK_DROPPED` and keeps the route's index in the last OPEN and the record's offset for `evlink_dropped_at`; the host maps `EVLINK_DROPPED` to `EVHOST_LINKS` (`report.links` `EVLINK_DROPPED`), the file unchanged. Tests: a removed route with nothing pending opens; one pending record gives `EVLINK_DROPPED` with route and offset, and through the host `EVHOST_LINKS` with `simfs_steps` unchanged; a removed route whose records all lie before its target's position opens; a route removed and a new route of the same kinds into another target; a removed route whose source system is gone (`EVHOST_SYSTEMS` first, as today); replay mode unchanged (`EVLINK_ARG` from `evlink_begin`); `evreplay` on such a file unchanged | 6.4 and 3.9 state the rule; the header change below merged | Sonnet |
| T519c (merged) | `lib/rt/evinbox/` (`evinbox.h`, `src`, tests), `lib/rt/evhost/src/evhost_run.c`, `src/evhost_push.c`, `lib/rt/evhost/tests` | T519b; parallel with T518b | `evinbox_sound`: true when the fields are sound (the checks `evinbox_push` makes for `EVINBOX_ARG`) and, when `entries` is above 0, the oldest entry passes `evinbox_peek`'s checks. The host calls it at each system's turn before it reads `evinbox_count`, and in `evhost_push` before `evinbox_push`; false is `EVHOST_DAMAGED` from `evhost_run` (the host closes, nothing taken, the file untouched) and from `evhost_push` (likewise). The merged host already stops on a false `evinbox_peek` with entries waiting; T519c adds the field check that a damaged `entries` or `first` would hide. Tests: each damaged field (`first`, `end` past `cap` or unaligned, `entries` above `max_entries`, `entries` 0 with bytes waiting, a kind of 0, a reserved field, a `len` past `end`) makes `evinbox_sound` false and the host stop with `EVHOST_DAMAGED`; an empty, a full and a wrapped inbox are sound; a reopen after the stop gives `EVHOST_OK`  Also (ruling V3, the review's test gaps): the accessors `evhost_state`, `evhost_selector` and `evhost_next_seq` during redelivery; pushed inputs dropped when the open fails after the start group commits (pinned as the stated limit of 9.3); `doubled` as the check where `effects_twice` only counts; the fuzz target checks delivery (an outlet only after its group is synced, every outlet delivered, none twice without `again`); the README's crash table corrected (the start group's own outlets are redelivered) | 3.13 and 3.10 state the rule; the header change below merged | Sonnet |
| T519d (merged) | `lib/rt/evhost/` (`evhost.h`, `src/evhost_query.c`, tests, `README.md`) | T519c (it works in the same package; the two cannot run together) | `evhost_space_read` as 3.10 "The space figures": `space_read_is_false_before_open`, `space_read_is_false_after_a_failed_open`, `space_read_is_false_after_close`, `space_read_is_false_after_a_run_that_closes_the_host` (a failing `free_bytes` port at the start of a run: `EVHOST_IO`, then false), `space_read_answers_during_redelivery` (the reading of open step 7), `space_read_answers_inside_deliver`, `space_read_marks_equal_the_section_8_7_figures` (the demo's S 198,832 and P 264,368), `push_is_full_exactly_below_the_push_mark` (free space `P - 1`, `P` and `P + 1`: `FULL`, `OK`, `OK`, and `free_bytes < push_mark` agrees each time), `run_is_low_space_exactly_below_the_step_mark` (likewise at `S - 1`, `S`, `S + 1` with an input ready), `an_idle_run_still_refreshes_the_reading` (nothing ready, space below `P`: `IDLE`, and the reading below `push_mark`; space restored and one run: at or above), `space_read_writes_nothing` (the host's bytes and the file unchanged, `simfs_steps` unchanged), NULL arguments | 3.10 "The space figures" holds; `evhost.h` is the 3.10 block with the two declarations appended; host.md's T546b may start | Sonnet |
| T520 (merged) | `lib/rt/evreplay/` | T517b, T518 | the group area zeroed before the first step and after each group; same on a clean file; different (offset and byte); orphan, a stored record left over after a step included; each link mismatch; a route removed since the file was written, `SAME` with `report.unrouted` equal to the folded records, with a target handler that emitted records in the old build (all folded, none `ORPHAN`) and one that emitted none, and `unrouted` 0 on a file without removed routes; `evreplay_memory_bytes` equal to `2 × round8(group_bytes + 40) + (systems + 1) × window_bytes` and `EVREPLAY_MEMORY` one byte below; a file whose `group_max` is above `group_bytes` is `ARG`; the query functions answer nothing after a result other than `SAME`; the refold after a refused step ends at the step; stamps going back in time; refused steps replay the same; torn tail reported; the file is never written (`simfs_steps`); a poison mark does not stop it; a step that read a blob replays the same with the same window; imported range folded and not re-run; IMPORT marks out of order; `EVREPLAY_IMPORT`; `fold_only` states, also on an unfinished import; pending | 10.2, 10.3 complete | Opus |
| T520b (merged) | `lib/rt/evreplay/` | T520 | the tests under "T520b" in 10.2 | 3.11 with `unrouted_step`; the merged replay tests unchanged | Sonnet |
| T521 (merged) | `lib/rt/evtest/` | T516b, T517b | open, fold, deliver, not handled, unknown kind, invalid, `stored` skips the value check only, refusal, outputs replaced per deliver (and their bytes zeroed), re-parse of outputs, numbering, state by name, a subsystem too large for the bench; `system_name` NULL is `EVTEST_ARG`; a bench with a system-scope instance named after `system_name` opens, one named after another system fails finding 3 | 3.12 complete | Sonnet |
| T521b (merged) | `lib/rt/evtest/` | T521 (ruling T6) | the tests listed in 3.12 (the kit): the merged tests unchanged; kit open, journal, preset, blob window, refusal detail, refold and spoiled, fold of outputs against a host step, a step over two handling instances and a cascade, the expectation helpers; each module kit rewritten on it in a branch | 3.12b becomes 3.12, and `evtest.h` equals it | Sonnet |
| T521c (merged) | `lib/rt/evtest/` | T521b | the tests listed under "Three gaps, and T521c" in 3.12: start, routed-input equivalence, delivery folded whole, `evtest_outputs_caused_by` | 3.12 with the T521c declarations; every merged kit and module test unchanged | Sonnet |
| T522 (merged) | `tools/evlock.py`, `tools/evborders.py`, `tools/evscopes.toml`, `tools/wave5-check.sh`, `tools/tests/` | — | Python `unittest` per finding of 7.3 and 7.4 on fixture trees under `tools/tests/fixtures/`, `range-tightened` (narrowed and newly bounded), a widening that passes, `library-range-mismatch`, `generic-absolute-kind` and `library-reaches-outside` (for each of the three new lists, and a driver using another driver) included; every hash vector and lock of this file, range lines included, computed from fixture struct text, the nested probe included | every finding has a fixture; the vectors match | Opus: parses C struct text and BUCK files |
| T522b (merged) | `tools/evborders.py`, `tools/evlock.py`, `tools/evscopes.toml`, `tools/tests/` | T522 | the changes for the check scripts listed under revision 5 in section 15: `module-too-large` (2,001 code lines fail, 2,000 pass; lines under `tests/`, comment lines, blank lines and a subdirectory with its own `BUCK` not counted); `library-reaches-outside` for `lib/rt` (a runtime package on `lib/io` fails, on `lib/base` passes, a legacy `lib/rt/rx` is counted, not checked); the test rule (a driver test on `lib/io` and on `lib/sim` passes, a view library test on `lib/io` fails); the tail fold thunk of 5.2 accepted and its earlier form refused (`glue-shape`); the open-slot emit accepted with an emit row of `.entry = NULL` and `glue-emit-undeclared` without one; `catalog-name-path` in `tools/evlock.py lint` (a subsystem catalog named for another system fails, `<S>.<B>` passes; the same for a foreign and a library catalog) | every new case has a fixture; `tools/wave5-check.sh` passes on the integration branch with `lib/rt` scanned | Sonnet |
| T523 (merged) | `lib/mod/roll/catalog/`, `lib/mod/roll/` | T512, T521 | the library lock test; on `rt.started` one `roll.present` with starts, system, base and label; a label above 32 emits nothing; the constant selector holds the initial label; two benches in two subsystems relocate the slot differently | 4.7 | Sonnet |
| T524 (merged) | `systems/demo_tally/counts/catalog/`, `systems/demo_tally/counts/counter/` | T523 | the lock tests; section 4.3, the stored cases included; the fuzz target over handler and fold | 4.1 to 4.3 | Sonnet |
| T525 (merged) | `systems/demo_kiosk/desk/catalog/`, `systems/demo_kiosk/desk/desk/` | T524 | (merged with rulings T2 to T4: outcome 6, the fold floor and saturation, a reply answered once) the lock test; each outcome 1 to 6; the label copied; `desk.book` folds; `desk.roster` counts announcements of both kinds; stored requests above 255 and systems outside 1..16 change nothing and emit nothing; fuzz `desk_fuzz` with stored payloads of all five kinds | 4.6 | Sonnet |
| T525b (merged) | `systems/demo_kiosk/desk/desk/` | T525 (ruling T5) | the fold of `desk.answer` marks the request answered for every outcome except 5; `a_duplicate_before_the_reply_does_not_close_the_conversation`, `a_duplicate_answer_leaves_the_request_open`; the existing tests unchanged except where they pinned the old marking; the fuzz model follows | 4.6 "Defect at merge" | Sonnet |
| T526 (merged) | `systems/demo_tally/system/` | T524 | each instance's `state_bytes` matches its module; a one-system application of tally passes the wiring check in bench mode | 4.4 | Sonnet |
| T527 (merged) | `systems/demo_kiosk/foreign/`, `systems/demo_kiosk/system/` | T525 | the foreign lock test; the kiosk declaration as for T526 | 4.4, 4.6 | Sonnet |
| T528 (merged) | `apps/demo/app/` | T526, T527 | `demo_wiring_test` as 4.5 says | 4.5 | Sonnet |
| T529 (merged) | `apps/demo/exit/` | T519b, T520, T525b, T528 (not T518b or T519c) | section 11, every test, split into the targets of its time-limit table, with the `tear_port` wrapper; `demo_perf`; `demo_bench` | section 11 passes with every target under 10 s in both modes, the times recorded; the bench runs on a scratch directory | Opus |
| T529b (merged) | `apps/demo/exit/` | T529, T518b, T519c | the widening of section 11 "As merged": removed routes, two crashes, reopen and redelivery deaths, damage and reseals, inbox damage | section 11 passes with its 67 targets | Opus |
| T514b (merged) | `lib/rt/rawfile/`: `rawfile.h`, `src/rawfile_cut.c` (the cut, as built; the proposal named `src/rawfile_walk.c`), tests, `README.md`. `lib/rt/evhost/`: `evhost.h`, `src/evhost_open.c` (the mapping to `EVHOST_UNSAVED`, `saved`, `saved_at`), `src/evhost_memory.c` (`evhost_marks`: the `cut` term of 8.7), `README.md` (the result table, the `F` row and the demo's figures), and the tests whose pinned figures change: `tests/evhost_space_test.c` (`PAIR_FLOOR` 104,704, `PAIR_STEP_MARK` 171,336, `PAIR_PUSH_MARK` 183,624, `DEMO_FLOOR` 198,880, `DEMO_STEP_MARK` 338,184, `DEMO_PUSH_MARK` 403,720), `tests/evhost_push_test.c` and `tests/evhost_limit_test.c` (the same `PAIR_` figures), `tests/evhost_space_read_test.c` (`DEMO_STEP_MARK`, `DEMO_PUSH_MARK`, and the `cut` term in its own `floor_of`). `apps/demo/exit/`: `tests/exit.h` (`EXIT_STEP_MARK` 338,184, `EXIT_PUSH_MARK` 403,720), the one changed expectation of `resealed_header_answers_as_section_8_states`, `README.md`. Checked and unchanged: `apps/demo/exit/tests/free_space_test.c` (its marks come from `exit.h`; its large limit, 1 MiB, is above the new `P`), `full_disk_test.c` (its 512 KiB limit is above the new `P`, and its failure is a failed append cut back by 8.6, not a cut), `lib/drv/loop` (tests leave 100 bytes, below every mark; the README gives no figure), `lib/rt/evtest/README.md` and the exit README's bench tables (no mark) | T519d, T529b (merged); rulings AA1 and AA2 (given); nothing of the runtime is in flight | The design is 8.4b: the side file `<file>.cut` and its record (48-byte head: `rawcut01`, crc, 0, offset, length, file size, header CRC, `group_max`; then the bytes), the order of a cut (1 size probe and limit, 2 read `[C, end)`, 3 append the head, 4 append the bytes, 5 truncate) with the table of what a crash at each point leaves, `RAWFILE_UNSAVED` for a failure of steps 1 to 4, the refusal of a commitless file longer than `RAWFILE_FIRST_GROUP_MAX`, the caller's fields and the root's two lines, and the two header diffs (`rawfile.h`, `evhost.h`); and 8.7, the `cut` term. Tests, rawfile: `torn_tail_is_saved_before_the_cut` (the side record byte for byte against 8.4b's table, both CRCs), `a_second_cut_appends_a_second_record`, `crash_at_every_step_of_a_cut_keeps_every_byte` (`DIE` k at every `simfs` step of steps 3 to 5; after revive every cut byte is in the event file or a whole side record, and the reopen ends clean), `torn_side_record_is_followed_by_a_whole_one` (`TORN_APPEND` on the head and on the bytes), `side_file_that_cannot_be_written_fails_closed` (`E_IO` and `E_NO_SPACE` on each append, the size probe failing: `RAWFILE_UNSAVED`, the event file unchanged, guard not poisoned), `side_file_at_its_limit_fails_closed` (at the limit and one byte under), `read_only_open_writes_no_side_file`, `a_clean_file_writes_no_side_file`, `no_commit_and_more_than_a_first_group_is_corrupt` (32,825 bytes after the header: `RAWFILE_CORRUPT`, read-only too), `a_torn_first_group_is_cut_and_saved` (32,824 bytes), `a_failed_truncate_after_the_save_poisons_as_before`, `side_record_vector` (pinned bytes of one record). evhost: `open_reports_the_saved_cut`, `open_fails_unsaved_and_releases_the_lock`, `replay_never_reads_the_side_file` (the side file absent, present and full of garbage: the same report), `the_floor_leaves_room_for_one_saved_cut` (the simulated disk's limit set so that the host's own writes leave exactly `F` free after the records of a group of `group_bytes`, a crash at that group's COMMIT append, revive, reopen under the same limit: `EVHOST_OK`, `report.saved`, the side record whole, the OPEN and start groups written), `a_disk_filled_by_others_gives_unsaved` (a torn group, then a limit that leaves no room at all: `EVHOST_UNSAVED`, the event file and side file unchanged, the lock released; a later open with room: `EVHOST_OK` and the cut saved), the space tests with the figures above. exit: the resealed header with another file value is `EVHOST_CORRUPT`, replay `EVREPLAY_CORRUPT`, the file unchanged; every other exit test unchanged with the new marks | 8.4b and the `cut` term of 8.7 hold; the headers of 3.4 and 3.10 equal their blocks with the 8.4b diffs applied; every merged test passes, those listed with their new figures and the one exit case changed as stated | Opus: the cut is the runtime's one destructive act |
| T521d (merged) | `lib/rt/evtest/`: `evtest.h` (the diff of 3.12), `src/evtest_open.c` (the check of `system_number` and its write into every instance view after `evplan_build`), `src/evtest_kit.c` and `src/evtest_journal.c` (a reset and a refold keep it), `README.md` (the "system number" difference from a host is gone), tests: a new `tests/evtest_system_number_test.c` and `tests/evtest_kit_host_test.c` with `tests/rest_host.c` (the two comparisons with a real host) | T521c (merged); ruling AA3 (given); nothing of the runtime is in flight | 3.12 "The system number, T521d": `default_system_number_is_one`, `a_bench_of_system_three_sees_three`, `a_kit_of_system_two_sees_two_after_a_refold`, `system_number_past_the_cap_is_arg`, `roll_as_the_second_system_announces_two_as_the_host_does`, `a_routed_input_steps_as_the_host_steps_it_in_system_two` | `ev_view_system` in the bench equals `system_number` (1 when it is 0); the routed-input equivalence holds for system 2 against a real host; every merged test unchanged | Sonnet |
| T517c (merged) | `lib/rt/evdecl/`: `evdecl.h`, `runtime.lock`, `src/evdecl_runtime.c` (the `reason` row's high bound 10), `README.md` (reasons, the row), `tests/evdecl_layout_test.c` (`seal_broken_is_nine_and_is_the_last_reason` becomes `blob_windows_is_ten_and_is_the_last_reason`, `EV_REFUSED_SEAL_BROKEN` still 9) and `tests/evdecl_runtime_rows_test.c` (`reason` bounded 1..10). `lib/rt/evcat/tests/fixtures/runtime.lock` (the same range line). `lib/rt/evstep/`: `evstep.h`, `src/evstep_internal.h` (a count in `evstep_blob_call`), `src/evstep_blob.c`, `src/evstep_handle.c`, `README.md` (Blobs, the reasons), `tests/evstep_input_fuzz.c` (its bound becomes `EV_REFUSED_BLOB_WINDOWS`), a new `tests/evstep_blob_test.c`. `lib/rt/evtest/`: `tests/evtest_kit_window_test.c`, the chain fixture's blob reader, `README.md` ("Blob window"). `lib/rt/evreplay/`: one test, `README.md` (one line). `lib/drv/blobs/`: `tests/blobs_window_test.c` (one test) and `README.md` (the window's lifetime: the engine now holds a handler to two) | T517b, T548 (merged); ruling AC3 (given). It shares no path with T514b (`rawfile`, `evhost`, `apps/demo/exit`) and may run beside it. T548b (`host.md`) waits for it | 3.8 "Blob windows" and its three header diffs. evstep: `a_third_window_in_one_call_is_refused` (an event naming three blobs, a blob function with three separate buffers so no bytes could be wrong: the function is called twice, the third `ev_view_blob` is `NULL` and 0, the step is refused with `EV_REFUSED_BLOB_WINDOWS` naming the reader, `emit_kind` `EV_NO_KIND`, a record emitted before the third read is gone; with and without `check_states`; through `evstep_call`: `EVSTEP_REFUSED` with the reason; a request for an unnamed hash and one for a missing blob: the first not counted, the second counted), `two_windows_in_one_call_hold_their_own_bytes` (a blob function of two buffers used in turn, as the driver's: the handler reads two blobs, then checks both windows' bytes after the second read and emits their CRCs; the step completes and both CRCs are right), `a_window_does_not_outlive_its_call` (a handler reads two blobs and emits an internal event naming two more; its handler, in the same cascade, reads two without refusal; `ev_view_blob` through the first handler's view, kept by the test, answers `NULL` and 0 after that handler returned and the blob function's call count does not move). kit (`evtest_kit_window_test.c`): the same three by the same names, through `evtest_kit_deliver` and `evtest_kit_step`. replay: `replay_refuses_a_third_window_as_the_host_did` (a file whose step the host refused for blob windows replays `SAME` with the same blob function). drv/blobs: `a_third_window_reads_nothing_not_wrong_bytes` (three blobs stored with `blobs_put`, an event naming all three through a real host with `evhost_set_blobs`: the stored `rt.step_refused` has reason 10, no output carries a byte of the third blob, and the driver was asked twice) | the rule of 3.8 holds in the engine, the kit, replay and through the host with the real driver; the headers of 3.2 and 3.8 equal their blocks with the diffs applied, the locks with the range line; every merged test passes, the three named above changed as stated | Sonnet: a count, a reason and tests in a settled engine |
| T516c (merged) | `lib/rt/evwire/`: `src/evwire_kinds.c` (`runtime_refused`: a handler row of `rt.step_refused` is allowed, as one of `rt.started` is; an emit of a scope-0 kind, and an input, outlet or route naming one, stay finding 13), `README.md` (finding 13), `tests/evwire_kinds_test.c`. `lib/rt/evreach/`: `src/evreach_links.c` (`unlinked`: a FOLD row of a foreign kind passes finding 21 when a route carries that kind into the system or out of it; a handler row still needs a route into it; an emit row is unchanged), `README.md` (finding 21), its tests. `lib/rt/evplan/`: `src/evplan_budget.c` (the start bound of a routed refusal in a system is `EVPLAN_ROUTED_REFUSAL`, or, when the system handles kind 0, `max(EVPLAN_ROUTED_REFUSAL, bound of kind 0 + EVPLAN_RECEIVED_EXTRA)`, in finding 24 and in `evplan_step_bound(plan, system, EV_KIND_STEP_REFUSED, true)`), `README.md`, `tests/evplan_bound_test.c`. No header changes | ruling AE5 (given) | evwire: `runtime_kind_handled_or_emitted` changes: a handler row of `rt.step_refused` now passes (`a_handler_of_a_routed_refusal_passes`), an emit of either runtime kind is still `EVWIRE_RUNTIME_KIND`; new `a_fold_and_a_handler_of_a_refusal_in_one_module_pass`; `an_input_of_a_runtime_kind_is_a_wiring_failure` (evtest) unchanged. evreach: `a_fold_of_an_own_routed_out_foreign_kind_passes` (the demo with a fold row of kiosk's `counts.add` in `desk.book`, strict), `a_handler_of_an_own_routed_out_foreign_kind_is_still_finding_21`, `a_fold_of_a_foreign_kind_routed_neither_way_is_finding_21`. evplan: `a_handled_routed_refusal_counts_its_handlers_in_the_budget` (a handler of kind 0 that may emit one 1,000-byte record: its bound is the record plus the refusal's, and a `step_bytes` one byte short of bound plus 80 is finding 24 naming kind 0), `an_unhandled_routed_refusal_keeps_its_fixed_bound`; evstep (no code change): `a_routed_refusal_steps_its_handler` (a RECEIVED kind-0 input with an origin runs the handler, its output sealed) | findings 13, 21 and 24 as stated; every other merged test unchanged | Sonnet |
| T525c (merged) | `systems/demo_kiosk/desk/desk/`: `desk.h` (`desk_book.seen` renamed `forwarded`, same offset; `uint64_t sent[256]` appended, the book 2,120 bytes and its `_Static_assert`), `src/desk_fold.c` (`desk_book_on_ask` removed; `desk_book_on_waiting` also marks `forwarded`; new `desk_book_on_counts_add` sets `sent[ticket] = head->seq` for a ticket up to 255), `src/desk_glue.h` and `src/desk_glue.c` (the fold row and thunk of `desk.ask` removed from `desk.book`; a fold row of `DESK_SLOT_COUNTS_ADD` with its thunk added to `desk.book`; a handler row of kind 0, `EV_KIND_STEP_REFUSED`, entry `ev_rt_step_refused_entry`, `least` 32, emitting `desk.answer` at most once, and its thunk), `src/desk_on.c` (taken: `forwarded` or `answered`; open: `forwarded` and not `answered`; `desk_on_step_refused`), `README.md`, tests: `tests/desk_fold_test.c`, and under ruling AG1 `tests/desk_conversation_test.c`, `desk_output_test.c`, `desk_stored_test.c`, `desk_test.c` and `desk_edges_test.c`, `tests/desk_fuzz.c` (its model marks `forwarded` from `desk.waiting` and `sent` from `counts.add`, and it feeds `rt.step_refused` payloads, out-of-range fields included, to the new handler), a new `tests/desk_refused_test.c`. `systems/demo_kiosk/system/` (`README.md`: the desk handles the routed refusal; `tests/kiosk_plan_test.c`, which reads `forwarded`, `answered` and `sent`: the row first said the plan tests need no change, which AG1 corrected). `apps/demo/exit/`: `tests/exit_model.c` (`fold_kiosk` marks `forwarded` on `desk.waiting` and `sent` on kiosk's `counts.add`, not `seen` on `desk.ask`), under AG1 `tests/demo_run_test.c` and `tests/exit_crash.c` (part of `exit_kit`, which may depend on `//systems/demo_kiosk/foreign`), a new `tests/refusal_answer_test.c`, `BUCK`, `README.md`. `apps/demo/app/`: `demo_app.h` (`DEMO_PLAN_REFS` 15 → 16: one handler row more, one fold row swapped), `tests/demo_wiring_test.c` (`plan_sizes_are_fifteen_fifteen_and_four` becomes `plan_sizes_are_fifteen_sixteen_and_four`), `README.md`; the desk catalog, `desk.lock`, `kiosk.foreign`, the routes and the kiosk system's inputs unchanged | T525b (merged), T516c; rulings AE1, AE4, AE5 (given) | 4.6 "Two findings of rulings AE1 and AE5". Desk, the duplicate: `a_refused_step_leaves_the_conversation_open` (4.8 item 11: the ask stepped with a refusing test instance on `desk.waiting`; `EVTEST_REFUSED`, one output, the `rt.step_refused` record; the book unchanged, `waiting` 0, request not forwarded; the retry is forwarded with `counts.add` and `desk.waiting`, and `counts.added` then answers outcome 1), `a_rejected_ask_repeated_is_a_duplicate`, `ask_fold_changes_nothing`, `waiting_fold_marks_the_request_forwarded`, `the_book_remembers_the_seq_of_its_own_counts_add` (after a forward, `sent[request]` equals the `seq` of the `counts.add` read from the step's output records, found by kind, and the fold of a `counts.add` alone sets it), `a_third_record_between_them_does_not_break_the_match` (since `forward` cannot be varied without changing the module, the test shows independence from order directly: it folds a `counts.add` and a `desk.waiting` for one request with `seq` values far apart and in both orders, then delivers a refusal naming the `counts.add`'s `seq`: answered; one naming the `desk.waiting`'s `seq`, or the `counts.add`'s minus 1: nothing). Desk, the refused forward: `a_refusal_routed_back_is_answered` (4.8 item 12: forward request 7, deliver a refusal naming the forwarded `counts.add`'s `seq` with kiosk's system number, fold the delivery: one `desk.answer` request 7, outcome 6, total 0, counter 0; `waiting` back to 0; request 7 answered), `a_second_refusal_for_the_same_forward_answers_nothing`, `a_refusal_for_a_request_never_forwarded_answers_nothing` (a `seq` no `sent` holds, and `origin_seq` 0), `a_refusal_from_another_system_number_answers_nothing`, `a_refusal_after_the_reply_answers_nothing` (`counts.added` answered first), `a_retry_after_an_answered_refusal_is_a_duplicate`. Changed: `ask_fold_marks_the_request_seen_and_nothing_else` gives way to `ask_fold_changes_nothing`; `a_request_can_be_seen_waiting_and_answered` becomes `a_request_can_be_forwarded_waiting_and_answered`; as built also `a_request_answered_but_never_asked_is_not_a_duplicate` becomes `a_request_answered_but_never_forwarded_is_a_duplicate` and `selector_sizes_are_seventy_two_and_one_hundred_twenty_eight` becomes `selector_sizes_are_2120_and_128` (4.6 "As built"); new `counts_add_fold_sets_sent_up_to_255_and_nothing_else`; the fuzz model as above. Exit, on the real host: `a_refusal_in_tally_is_answered_by_the_desk` in `refusal_answer_test.c`, with the merged test-only tally of `apps/demo/exit/variant` (`variant_undeclared_application`, whose counter refuses the step of a `counts.add` for counter `VARIANT_REFUSING_COUNTER` 7 by emitting an undeclared kind; no demo module changes): asks for requests 0, 1 and 2, request 1 on counter 7; tally stores the refusal, kiosk receives it and the desk answers request 1 with outcome 6, delivered once, its `cause` the kiosk's RECEIVED refusal's `seq`; requests 0 and 2 answered outcome 1; `desk.book` and `waiting` 0 equal `exit_model.c`'s fold; replay `SAME`. `refused_step_is_stored_routed_back_and_replayed` and `refusal_limit_test` pass unchanged (the kiosk refusal is still delivered once; the desk's answers are extra outlets they do not count) | the rule of 9.4 holds for the desk and every forward tally refuses is answered; outcomes 1 to 6 as before when no step is refused; `apps/demo/exit` passes | Opus: two module changes, the end-to-end case and the model in one task |
| T521e | `lib/rt/evtest/`: `src/evtest_journal.c` (`evtest_journal_entry_at` caps an entry by its kind: an event entry at `EV_MAX_PAYLOAD_BYTES`, a preset entry, kind `EVTEST_PRESET_KIND`, at `EV_MAX_STATE_BYTES`), `tests/large_fixture.c` and `tests/large_fixture.h` (a test-only catalog and module with one selector of 131,072 bytes, a fold of one small kind into it and a handler that emits that kind), `tests/evtest_kit_large_preset_test.c`, `BUCK` (the fixture library and the test target), `README.md` (the journal entry's cap). No header changes | nothing (ruling AL4 given) | 3.12 "A preset larger than an event": `a_preset_larger_than_an_event_refolds`, `a_refused_delivery_after_a_large_preset_refolds_and_is_not_spoiled`, `outputs_after_a_large_preset_are_folded_once`, `a_start_after_a_large_preset_steps`, `a_preset_entry_past_the_state_cap_does_not_read_back`, `an_event_entry_past_the_payload_cap_still_does_not_read_back`; journals and the fixture's state in static storage | a preset of any selector size refolds, and no later journal walk stops at it; every merged kit and module test unchanged; the new target under 5 s in both modes | Sonnet |
| T522e | `tools/evborders.py` (`glue_paths` finds the family `src/<m>_glue_<n>.c`; the member rules of 7.4 "One module object per kind" rules 1 to 3, by reusing `read_glue`, `check_lists`, `thunk_findings`, `absolute_findings` with the member's descriptor name `<m>_<n>_module`, and checking member 1's accessors and reserved kinds against each member's read and emit tables; the new finding `declaration-outside-glue`, rule 4), `tools/tests/test_evborders.py`, and fixture edits under `tools/tests/fixtures/demo` only if a test needs a file it cannot write as an edit | nothing; beside T521e (no common path) | on the fixture tree with edits, as the merged tests do, on a family of `lib/mod/roll` (members 2 and 3 copied from its glue with their own slot tables): `test_a_numbered_family_is_checked_like_the_first_glue` (no finding); `test_a_member_thunk_of_the_wrong_type_is_thunk_entry_mismatch`; `test_a_member_descriptor_named_like_the_first_is_glue_shape` (`roll_module` in member 2) and `..._with_another_number_is_glue_shape` (`roll_3_module` in member 2); `test_an_accessor_emit_function_or_slot_enum_in_a_member_is_glue_shape`; `test_a_member_read_row_that_disagrees_with_an_accessor_is_glue_read_mismatch`; `test_a_member_without_the_emit_row_of_a_reserved_kind_is_glue_emit_undeclared` (and without the `.entry = NULL` row when member 1 has `<m>_emit_slot`); `test_an_absolute_kind_in_a_generic_member_is_generic_absolute_kind`; `test_a_gap_a_leading_zero_member_one_or_seventeen_is_glue_shape`; `test_a_family_without_the_first_glue_is_glue_shape`; `test_a_descriptor_or_table_outside_glue_is_reported` (each of `ev_module`, `ev_handler`, `ev_fold`, `ev_selector`, `ev_read`, `ev_emit` and a slot table in `src/<m>_extra.c` of a system module, a system-scope module and a generic module); `test_an_extern_declaration_is_not_reported`; `test_tests_catalogs_system_declarations_and_apps_are_not_reported`; every merged tool test unchanged | the rules of 7.4 "One module object per kind"; on the real tree `tools/evborders.py` reports exactly one finding, `declaration-outside-glue` at `lib/mod/call/src/call_modules.c` (listed in the report), and none after T558b's branch is merged onto it | Sonnet |
| T558b | `lib/mod/call/`: `call.h` (`call_unwrap_<n>_module` renamed `call_<n>_module`, n = 2 to 16), `src/call_modules.c` removed, `src/call_glue_2.c` to `src/call_glue_16.c` new (7.4 "T558b": member n holds the static thunks `call_thunk_request` and `call_starts_thunk_started`, `call_slots` `{&call_request_<n>_entry, &call_asked_entry}`, `call_request_emits`, `call_handlers`, `call_starts_folds`, `call_selectors`, `call_reads` and `const ev_module call_<n>_module` named `"call.unwrap_<n>"`), `README.md` (the symbol and file tables), `tests/call_bench.c` (the sixteen names), `tests/call_descriptor_test.c` | T522e (its branch merged into T558b's worktree first; the lead merges the two as one batch) | `descriptors_two_to_sixteen_share_one_thunk_and_one_fold` gives way to `descriptors_one_to_sixteen_differ_only_in_name_and_request_entry` (for every n: one handler row on `CALL_SLOT_REQUEST` with `call_request_<n>_entry` and `least` `sizeof(call_request)`, one emit row `asked` at most once, one selector `call.starts` folding `rt.started` only, one read, two slots, `state_bytes` `sizeof(call_state)`, no scratch), since each member now has its own thunks and tables; every other merged test of the package unchanged by name and expectation (`numbers_1_to_4_unwrap_only_their_own_address` and its three twins prove all sixteen behave alike), the fuzz included | `tools/wave5-check.sh` clean on the batch: no `declaration-outside-glue`, and no glue finding in any of the sixteen files; every merged test of `lib/mod/call` passes; the package under 2,000 code lines | Sonnet |

The header changes of T514b, T517c, T518b, T519c, T519d, T520b, T521c and T521d are merged and in their blocks in
section 3 (the runtime lock of 3.2 with them). T525c changed `desk.h` by one field name and one appended array, given
in its row; T516c changed no header. T521e, T522e and T558b change no header of section 3.

**As built: T516c (merged at 8308f8f) and T525c (merged at 93101f8).** T516c merged as its row gives it: findings 13,
21 and 24 loosened exactly as stated, 15 tests added (the row's seven named tests of `evwire`, `evreach` and `evplan`,
and eight more: `a_refusal_handler_emitting_a_runtime_kind_is_finding_13`,
`an_emit_of_either_runtime_kind_is_still_finding_13`, `each_input_outlet_and_route_of_a_runtime_kind_is_finding_13`,
`a_refusal_handler_beside_a_runtime_input_is_finding_13`, `a_fold_routed_only_out_of_another_system_is_finding_21`,
`a_fold_of_an_unlisted_foreign_kind_is_still_kind_unknown`, `a_handled_routed_refusal_counts_its_whole_cascade`,
`an_unhandled_refusal_keeps_its_bound_beside_a_handled_one`), none removed; at its merge the demo's plan sizes and
both refusal bounds (96) were unchanged. The row's evstep test `a_routed_refusal_steps_its_handler` was not written
(no `lib/rt/evstep` path was in the row); its claim is proven by T525c's `a_refusal_routed_back_is_answered` (a kit
delivery through `evstep_call`) and, on the real host, `a_refusal_in_tally_is_answered_by_the_desk`. Its implementer
answered the brief's question on cascades: a refusal of a refusal's step cannot cascade within a step, since kind 0 is
never emitted (finding 13), so it has no edge into it in the plan; across steps, a module that answers a refusal by
forwarding again could ping-pong between systems as any two forwarding modules could, which rulings T3 and T4 forbid
(the desk answers outcome 6 and forwards nothing). T525c merged under ruling AG1, as 4.6 "As built" and its row
(corrected above) give it: 1,265 result files and 11,322 tests per mode, the exit check passes; since then the kiosk's
routed refusal bound is 168 (7.2).

**What remains of the runtime.** Every task of the runtime's plan has merged, the exit check (T529, T529b) and the
follow-ups T514b, T516c, T517c, T521d and T525c included; the border check gained AM1, AM2 and T600f's
`module-basename-twice` (7.4), edited by the lead and by T600f. The follow-ups, in order:

| Task | Waits for |
|---|---|
| T521e (a preset larger than an event reads back from the kit's journal; ruling AL4) | nothing; may run now |
| T522e (the border check: a numbered glue family, and `declaration-outside-glue`) | nothing; may run now, beside T521e |
| T558b (`lib/mod/call`'s fifteen descriptors into checked glue files) | T522e's branch; merged with T522e as one batch. Money's and Outside's system declarations (T650b, T676b) wait for it (`port.md` D48, risk 17) |

Start order: T521e and T522e at once (no common path: `lib/rt/evtest` and `tools`); T558b once T522e's tests pass on
its branch (T558b's worktree merges `task/T522e`); the lead then merges T522e and T558b together and runs
`tools/wave5-check.sh` once on the result, and T521e on its own whenever it is done. Three tasks, at most two at
once, under the limit of four; no open task of `host.md` or `port.md` has a path in `lib/mod/call`, `lib/rt/evtest`
or `tools/evborders.py`.

What moved in revision 5: T515a gains finding 16 and the cap fixtures, T515b's findings become 17 to 22, and T522b
takes the check-script changes, since T522 has merged. After the reviews of T516 and T517, T516b adds `initial` to
`state-shared` and T517b the memory checks of 3.8; T519b, T520 and T521 now depend on them. What moved in revision
4: `evwire` splits into T515a (`evwire`, then findings 1 to 15) and T515b (`evreach`, then findings 16 to 21), and
`evhost` into T519a (`evinbox`) and T519b (`evhost`), with ruling N2's letters, so no other number moves. Changed
contracts, by task: T511 (`inbox_inputs`), T513 (only DIE, with its four open points settled; no tear counter), T514
(create with `import`, `RAWFILE_DAMAGED`, parse without the file value, the `tear_port` wrapper in its tests), T516
(runs both wiring checks), T517 (the blob function), T518 (the begun mark's place and body), T519b (open from the
OPEN group, blobs, long names, `EVHOST_DAMAGED`), T520 (blob window), T522 (three include lists and
`library-reaches-outside`), T529 (tests and targets of section 11). Revision 3 had made the simulated file system
fault T513, moved rawfile to T514 and evwire to T515, and folded `evbound` into `evplan` (T516).

Order, never more than four at once, and no two running tasks share a path. Every task of the rounds below has
merged, and so have the follow-ups marked merged in the table above: T522b took the changes to 5.2 and 7.4 listed
under revision 5 in section 15, and T516b and T517b the changes from the reviews of T516 and T517.

| Round | Tasks | Paths |
|---|---|---|
| 1 | T510, T513, T522 | `lib/rt/evcontract`, `lib/sim/simfs`, `tools` |
| 2 | T511, T514 | `lib/rt/evdecl`, `lib/rt/rawfile` |
| 3 | T512 (T514 may still run) | `lib/rt/evcat` |
| 4 | T515a, T522b | `lib/rt/evwire`, `tools` |
| 5 | T515b | `lib/rt/evreach` |
| 6 | T516 | `lib/rt/evplan` |
| 7 | T517, T518, T519a, then T516b and T517b beside T518 and T519a | `lib/rt/evstep`, `lib/rt/evlink`, `lib/rt/evinbox`, `lib/rt/evplan` |
| 8 | T519b, T520, T521 | `lib/rt/evhost`, `lib/rt/evreplay`, `lib/rt/evtest` |
| 9 | T523 | `lib/mod/roll` |
| 10 | T524 | `systems/demo_tally/counts` |
| 11 | T525, T526 | `systems/demo_kiosk/desk`, `systems/demo_tally/system` |
| 12 | T527 | `systems/demo_kiosk/foreign`, `systems/demo_kiosk/system` |
| 13 | T528 | `apps/demo/app` |
| 14 | T529 | `apps/demo/exit` |

At most three tasks run at once (rounds 1, 3 with T514 still running, 7 and 8), under the limit of four; the paths
column shows that no two tasks of a round share a directory, and each task's dependencies merge in an earlier round.
The `evwire` split adds round 5; the inbox split adds none, because T519a runs beside T517 and T518. T522 can run
from round 1 because it reads only formats fixed in this file, and T522b beside T515a for the same reason. T510
freezes the contract header when it merges; T511 is small and the lead can merge it within its round so the chain
moves on.

Each task's tests prove its "done when": the claim is the section it implements, and the tests list one test per
clause of that section (each result code, each table row, each figure this file gives). Where a claim rests on
another task's code, the test sits with the claim: DIE's semantics in T513, the file's reaction to it in T514, the
host's in T519b, the whole chain in T529.

## 14. Open questions for the lead

Ruling R accepted the six questions of revision 4, ruling O the seven of revision 3, and ruling L the six of revision
2. Items 15 to 17 are new in the fifteenth edit. The questions below are new; the first is a place where the
instruction could not be applied word for word, and the text holds the closest working design.

1. **What a library's test may use (7.4).** The instruction says a test may use `test_may_use` plus its own kind's
   root. A driver's test that includes `lib/io` or `lib/base/ports` headers, as the driver itself does, would then
   fail. Implemented: a test of a driver, edge library, view library or runtime package may also use its kind's
   list, as a module's test already may use `module_may_use`. *Recommendation:* accept.
2. **`module-too-large` counts every package**, not only event modules: drivers, edge and view libraries, runtime
   packages and catalogs too, since the frame's limit (module 2,000 code lines, as `port.md`'s limits row cites it)
   names no kind. *Recommendation:* accept; the largest planned package is 1,700 lines.
3. **Citations in the other designs.** `host.md` 0.2 and its section 13 cite the version 4 numbers (findings 1 to
   15, 16 to 21, 22 to 24; "findings 1 to 24"); `port.md` cites version 3, lists the blob install call as missing,
   and gives Money two module pairs that now clash (`module-name-clash`). Section 12 states the current forms.
   *Recommendation:* each design updates its citations in its next pass; `port.md` renames one Money pair.
4. **The desk's duplicate (4.6)** and 5. **"additive" for the bench (3.12b)**: settled by rulings T5 and T6.
6. **A removed route with undelivered records (6.4)** and 7. **damaged inbox storage (3.13)**: accepted by ruling T6;
   now tasks T518b and T519c in section 13.
8. **The damaged last COMMIT (8.4)** needs a file-format change (a second copy of the COMMIT, or a committed-up-to
   mark elsewhere). *Recommendation:* a separate design item before any real data is written in the format; not
   in phase 1.
9. **A cut never destroys bytes (8.4b, T514b)**, 10. **the side file on a full disk** and 11. **the bench's system
   number (T521d)**: settled by rulings AA1 to AA3. On a full disk both hold: `EVHOST_UNSAVED` when the side file
   cannot be written, and a floor `F` that holds one saved cut (8.7).
12. **Blob windows (3.8, T517c; ruling AC3) and `host.md` 4.4 item 6.** The host designer's text answers a third
   request `NULL` and 0 only; this design also refuses the step, with the new reason 10 `EV_REFUSED_BLOB_WINDOWS`,
   because a `NULL` alone reads as a missing blob. *For the host designer:* item 6 and its test
   `a_third_window_reads_nothing_not_wrong_bytes` take the refusal (the step is refused, reason 10); T517c writes that
   test in `lib/drv/blobs/tests/blobs_window_test.c`, so T548b keeps only its `_Static_assert`.
13. **The desk never answers a request whose tally step was refused**: settled by ruling AE5, specified in 4.6 and
    T525c, with the runtime part T516c, both merged; the text below is the question as asked, whose `seq`-minus-1 idea
    4.6 replaces by a fold of the desk's own `counts.add`. (Found while checking the demo against ruling AE1; ruling
    T3 says a module that waits for another system's reply always completes the conversation). Tally's
    `rt.step_refused` is routed back to kiosk (`refused_step_is_stored_routed_back_and_replayed` shows it), but no
    kiosk module handles it and the desk has no deadline, so the request stays open and `waiting` stays raised.
    *Recommendation:* the desk handles the routed `rt.step_refused` and answers outcome 6 ("other") for the request
    whose `counts.add` it names: the refusal's `origin_seq` is the seq of that `counts.add`, which is the seq of the
    desk's own `desk.waiting` minus 1 (the forward commits the two in that order), so the fold of `desk.waiting`
    records it per request (256 × 8 bytes more in `desk.book`, an own record, as AE1 asks). A task after T525c, in the
    same package, with `a_refused_tally_step_is_answered_as_other`; or, if ruled otherwise, a stated limit of the
    demo.
14. **Not folding a refused step's input** (9.4): not adopted; ruled so by AE4.
15. **T522e and T558b merged as one batch** (7.4 "Merge order"). The border check's new finding would fail the tree on
    `lib/mod/call/src/call_modules.c` until T558b moves the fifteen descriptors, and T558b's files are checked only
    once T522e exists. *Recommendation:* the lead merges the two branches together and verifies once, as ruling AJ2
    does for Front's table; the alternative order (T558b first, its files unchecked until T522e) leaves T558b's
    implementer without the check it is written for.
16. **The unwrap symbols are renamed** `call_2_module` to `call_16_module` by T558b (the family's descriptor is
    `<m>_<n>_module`); `call_module` stays. `port.md` D48 and the rows T650b and T676b name `call_unwrap_2_module` and
    `call_unwrap_3_module` and already say "the declarations after it use its names". *Recommendation:* accept; the
    port designer writes the new names at the next pass. Keeping the old names would need the check to accept a
    second word in a member's descriptor name, for no gain.
17. **Ruling AJ4 and what `module-basename-twice` finds.** AJ4 says T600f's check finds names that meet across a
    module and a catalog entry word (`resv` beside `resv_change`). As merged (509f3a3) it finds only two module
    packages of one application with one last directory name; it reads no catalog. A module `<m>` and a catalog
    name `<subsystem>_<word>` that meet define one external C name twice only for the cases `port.md` D50 lists, and
    that fails the link of the application, so it cannot ship silently; a type name that meets fails only a source
    that includes both headers. *Recommendation:* keep the check as merged and leave those cases to the catalog
    tasks' own check that D50 asks for; if the lead wants them found at the merge check, a finding
    `module-meets-catalog-name` (the module's prefix against every entry word of its application's catalogs, by D50's
    rule) is a small T522f after T522e, in the same files.

## 15. Changes in this revision

One line per ruling and per finding: where it is handled now. "Declined" says why in the same line.

### Revision 5

Two small edits while the runtime is built. The first leaves sections 3.1 to 3.4 and 8 unchanged; the second, ordered
by the lead, renames identifiers of one or two letters, which changes the header texts of 3.2, 3.3 and 3.4 but no byte
format, no lock line and no hash (none of the names is part of a catalog entry). The third answers what the
implementer of `evwire` found; it changes no header block of 3.1 to 3.5, only the headers of 3.7 (a result code) and
3.12 (a config field), which are not built yet. The fourth answers what the implementer of `evreach` found; it changes
no header block of 3.1 to 3.5 or 3.14, only the `evplan` header of 3.7 (three result codes, the flag `EVPLAN_EMITTED`,
`evplan_result_name`), which T516 has not started. The fifth answers the reviews of `evstep` (T517) and `evplan`
(T516); it changes no header block, adds no refusal reason and leaves `evdecl.h` and `runtime.lock` as merged. The
sixth brings the text in line with what was merged up to T527 and ruled (T1 to T4): it changes no merged header block;
it changes the 3.11 header of `evreplay` (T520, not merged) by one report field, `unrouted`; it replaces the section 4
listings, lock texts and `BUCK` files with the merged ones, and proposes 3.12b, T521b and T525b. The seventh follows
the merge of the host core (T519b) and rulings T5 and T6; it changes no merged header block. The eighth follows the
merges of T518b, T520 and T521b and rulings V and W: 3.9 and 3.12 become the merged headers, and T520b and T521c
propose additive changes. The ninth adds the space figures (ruling W6). The tenth follows the merges of T519c, T519d,
T520b, T521c, T529 and T529b: it changes no merged header block, and proposes two additive tasks, T514b (8.4b, a cut
never destroys bytes) and T521d (the bench's system number). The eleventh follows rulings AA1 to AA3: 8.4b accepted,
the floor `F` raised by one saved cut (8.7), T514b and T521d made complete. The twelfth follows the merges of T521d
and T548 and ruling AC3: 3.12 the merged header, and T517c proposed (3.8 "Blob windows"), which adds one refusal
reason. The thirteenth follows the merges of T514b and T517c and ruling AE1: the merged headers and lock, 8.4b and 3.8
as built, and what a refused step stores and folds (9.4). The fourteenth follows rulings AE4 and AE5: the desk answers
a refusal routed back (T525c), which needs a handler of `rt.step_refused` to pass the wiring check (T516c). The
fifteenth follows the merges of T516c and T525c, the border check's edits AM1, AM2 and T600f and the scope edit AI2,
and rulings AE2, AH1, AL4 and the notes of T558: it changes no header block of section 3; it proposes T521e (the kit's
journal reads back a large preset), T522e (a numbered glue family and `declaration-outside-glue`) and T558b. Finding
numbers in the tables of revisions 2 to 4 below are those of their revision; a finding numbered 16 or above there is
one higher now.

**What the check scripts must change (task T522b):**

- `tools/evscopes.toml`: the new list `runtime_may_use = ["lib/base"]`; `[legacy] roots` gains `lib/rt/ev`,
  `lib/rt/elog`, `lib/rt/dlog`, `lib/rt/mbox`, `lib/rt/rx`, `lib/rt/rxindex`, `lib/rt/rxwire` and `lib/rt/sel`.
- `tools/evborders.py`: `lib/rt` joins the scanned roots as kind "runtime" (own root `lib/rt`, list
  `runtime_may_use`), and a legacy root may be `lib/rt/<word>`.
- `library-reaches-outside` covers `lib/rt`, and a test target (`c_test`, `c_fuzz`, `c_perf`, `c_mutants`) of a
  driver, edge library, view library or runtime package may also use `test_may_use`.
- The new finding `module-too-large`: a package above 2,000 code lines, `tests/` and subdirectories with their own
  `BUCK` not counted, comments and blank lines not counted.
- `glue-shape` accepts the tail fold thunk of 5.2 in its new form and no longer the old one, and accepts the
  open-slot emit `<m>_emit_slot`; the exact text is in 5.2.
- `glue-emit-undeclared` accepts `ev_reserve(out, ev_view_kind(view, slot), bytes)` when the file has an emit row
  with `.entry = NULL`, and reports it otherwise.
- `tools/evlock.py lint`: the new finding `catalog-name-path` (7.3): an `ev_catalog`'s `.name` must be `<S>.<B>`
  under `systems/<S>/<B>/catalog`, `<S>.foreign` under `systems/<S>/foreign`, `<L>` under `lib/mod/<L>/catalog`.

Nothing else in 7.3 or 7.4 changes. `module-name-clash` and the caps are C findings (T515a), not script findings.

| Item | Where |
|---|---|
| Ruling S3 (a module name is unique within a system) | 3.5 `EVWIRE_MODULE_CLASH`, the enum values equal the finding numbers; 7.1 finding 16 `module-name-clash`, later findings 17 to 25; 6.2; 6.7 row; 2.1, 3.6, 3.7 `evplan_build`, 3.14, 7.2 numbers; T515a fixtures, T515b numbers; 12.1 "module names", "wiring findings"; 12.2 "module names" |
| Check scripts: tests of drivers, edge and view libraries had no list | 7.4 test rule (`test_may_use`, the kind's list and the kind's own root); `library-reaches-outside` row; 12.1 "paths"; open question 1 |
| Check scripts: the tail fold thunk needed a cast | 5.2 fold thunk row and its exact text: `uint32_t fixed = sizeof event;` and a designated initializer, free of warnings under the sealed flags (clang 19, gcc), no cast; the old form failed `-Wmissing-field-initializers`; 12.1 "typed fold" |
| Check scripts: the open-slot emit had no shape | 5.2 row "emit function, open slot" and its exact text; 6.1; `glue-emit-undeclared` rule in 5.2; 12.1 "emitting", "open slots" |
| Caps on subsystems and modules per subsystem | 7.1 after the table: finding 2 `too-many` of the C check owns subsystems (5), instances per subsystem (20) and system-scope instances (8); T515a fixtures at 6, 21, 9 with twins; 12.1 "limits"; 12.2 "subsystem counts" |
| Module size limit | 7.4 `module-too-large`; T522b; 12.1 "limits"; 12.2 "module size"; open question 2 |
| A scope for `lib/rt` | 7.4 `runtime_may_use`, `[legacy] roots`, path kind `lib/rt/<M>`, `library-reaches-outside`; section 7 table "Border"; T522b; 12.1 "paths" |
| Section 12 against `host.md` and `port.md` | 12 introduction (what changed since the versions they cite); 12.1 rows above; 12.2 "blobs" (`port.md`'s Q2 is answered); open question 3 |
| T522 merged | 13: T522b with the script changes, round 4; T515a and T515b rows; the line on running tasks |
| Ruling R (the six questions of revision 4 accepted) | 14 rewritten with three new questions |
| Header | revision 5; rulings A to I and K to S |
| Lead: no identifier of one or two letters (`tools/evlimits.py`), 3.2 | `ev_route.to` → `into`, `ev_route.to_kind` → `into_kind`; 4.5 route initialisers; 6.4 text and table; 7.1 finding 20; 9.2 table; 12.1 "routes" |
| Same, 3.3 | `evcat_report.rc` → `result`, `evcat_lock_report.rc` → `result` |
| Same, 3.4 | parameter `at` of `rawfile_put_event` and `rawfile_put_body` → `place` |
| Same, 3.9 | `evlink_route.to` → `into`, `evlink_route.to_kind` → `into_kind` |
| Same, 3.10 | `evhost_report.rc` → `result` |
| Same, 3.11 | `evreplay_report.rc` → `result` |
| Same, 4.1 | the lock test: parameter `t` → `test` of both test functions, local `rc` → `result` |
| Same, 4.3 | the counter test: parameter `t` → `test` of `check_only_output` and of the eight test functions |
| Same, checked and kept | 3.5 to 3.8, 3.12 to 3.14, the rest of section 4, the glue shapes of 5.2 and section 6 have no such name; `simfs_revive(simfs_t *fs)` (2.3, T513) keeps `fs`, the name every function of the merged `lib/sim/simfs/simfs.h` uses; every function the text declares or shows has at most four parameters, so none is regrouped |
| `evwire` review: state aliasing | 3.7 `EVPLAN_STATE_SHARED` and the row "state objects" (`state-shared`: no two state ranges of the application overlap, compared as address ranges); 3.6; 3.10 `EVHOST_WIRING` row; 6.7 row; 7.1 note (why `evplan_build`: the 3.5 enum is frozen, and every application reaches a host, replay or bench only through `evplan_build`); T516 fixtures; 12.1 "states"; 12.2 "states" |
| `evwire` review: the bench's system name | 3.12 `evtest_config.system_name` replaces the fixed name `bench`; 4.3 `open_bench`; 6.3 rows; 7.1 finding 3; T521; 12.1 and 12.2 "module tests" |
| `evwire` review: the catalog's system word | a gap, closed in `tools/evlock.py lint` by `catalog-name-path` (7.3; 6.3 rows; T522b; the script list above); finding 3 keeps the `.<subsystem>` ending |
| `evwire` review: the implementer's other choices | 3.5 prose after the header (row numbers in `other`, NULL names, finding 4 against 16, empty selectors, binds, routes out of range, zero systems); 7.1 rows 3, 4, 16 and the note after the table; T515b fixture for a route out of range |
| `evreach` review 1: a routed-in kind whose only "consumer" is a route out | refused: 3.7 link rule `routed-without-reader`, `EVPLAN_ROUTED_UNREAD`; 7.1 finding 22 note and the note after the table; 6.7 row; T516; 12.1 "plan rules" |
| `evreach` review 2: a route whose kind its source never stores as an EVENT | refused: 3.7 `route-without-source`, `EVPLAN_ROUTE_UNFED`, using the new kind flag `EVPLAN_EMITTED`; T516; 12.1 "routes", "plan rules" |
| `evreach` review 3: an input of a foreign kind with no route out | refused: 3.7 `foreign-input-without-route`, `EVPLAN_FOREIGN_INPUT`; T516; 12.1 "plan rules" |
| `evreach` review 4: finding 20's kind and entry clauses unreachable | 3.14 prose and 7.1 row 20: unreachable through the header, kept so the check holds alone, no test required to reach them |
| `evreach` review 5: `evwire_check` ran twice | `evplan_build` calls `evreach_check` only, which runs `evwire_check` first and returns its finding unchanged: 3.6, 3.7 `evplan_build` row, 3.14 prose, section 7 "Wiring" row, 7.1 intro; T516 |
| `evreach` choices adopted | 3.14 prose, 6.5, 7.1 rows 18 and 20: a system-scope reader reads system-scope selectors only (finding 18); finding 20 names the end at fault; row 20 says `into` where it still said `to` |
| Order and names of `evplan_build`'s results | 3.6; 3.7 header (`evplan_rc` with `EVPLAN_ROUTED_UNREAD`, `EVPLAN_ROUTE_UNFED`, `EVPLAN_FOREIGN_INPUT`; `evplan_result_name`) and rows "link rules", `evplan_result_name`, `evplan_kind_of`; order: arguments, memory, `evreach_check`, `state-shared`, the tables, the three link rules (strict only), findings 23 to 25, initial content |
| `evstep` review 1: a write past the reservation | 3.8 "Memory a handler may not write": the area past the call's records must be zero after each call (`EV_REFUSED_INVALID_EMIT`), the area must be zero past `used` on entry (`EVSTEP_ARG`); `reserve` zeroes the record's whole span, so in production a stray byte never enters a record; 3.10, 3.11, 3.12 zero their areas; 5.3; 7.5; 9.4; T517b, T519b, T520, T521 |
| `evstep` review 2: a write past the declared scratch | 3.8: the whole engine scratch is zeroed before the call with the check on and the part past the module's size must be zero after it (`EV_REFUSED_STATE_CHANGED`); 5.3; 7.5; T517b |
| `evstep` review 3: a write into the plan's views or tables | 3.8: a digest of the `evplan` object and its tables after the engine set the per-call view fields, compared before it clears them (`EV_REFUSED_STATE_CHANGED`); 3.7 `evplan_instance_at` says what the engine may write in a `const` plan (the four per-call view fields only), so no header changes; T517b |
| `evstep` review 4: a record changed and resealed | 3.8: a digest of the step's bytes before each call, compared after it (`EV_REFUSED_SEAL_BROKEN`, naming the calling instance); earlier steps of the group: the host's digest before commit, `EVHOST_DAMAGED` (3.10), because refusing the current step could not undo them; production gap stated; decision 45; T517b, T519b |
| `evstep` review 5: digest collisions | 3.8 and 7.5: 32-bit digests kept, a miss has probability 2^-32 per changed region per call, enough for a check against defects; forging is for review and the gate |
| `evstep` review: refusal reasons | 7.5, 9.4: the new cases map onto `EV_REFUSED_SEAL_BROKEN`, `EV_REFUSED_INVALID_EMIT` and `EV_REFUSED_STATE_CHANGED`; `reason` stays 1 to 9, `evdecl.h`, `runtime.lock` and its test unchanged |
| `evstep` review: the implementer's choices | 3.8 "Choices of the merged engine": the extra argument checks, `EVSTEP_NO_ROOM` after `EVSTEP_INVALID`, a record that no longer parses mid-step, references that do not resolve are skipped (and why), the one chained digest; `evstep_call`'s budget defined as `step_bytes - EV_STEP_REFUSAL_BYTES` from `area->used` |
| `evstep` review: states of every system | 3.8 step 2 and the memory table; 7.5; decision 45 |
| `evplan` review 6: `initial` overlapping a state | 3.7 "state objects": `state-shared` covers `initial`, its own state included, report `limit` 1; T516b; 12.1 and 12.2 "states" |
| Performance targets | 7.5 and 11: `demo_perf` and `demo_bench` run without `check_states`, like production |
| Sixth edit: memory checks as merged (T517b) | 3.8 steps 2 to 4, the table of checks at return, "Memory a handler may not write" (guard window of 4,096 bytes per call, the step-end pass over `[end, cap)`, attribution, folds checked, entry check, `[start, cap)` zeroed at a refusal, measured cost, what stays undetected with and without the flag); 5.3; 7 row "Memory unchanged by handlers"; 7.5; 9.4 (a clarification); 12.1; decision 45 |
| Sixth edit: known limits | 3.8 (production gap, cost of the plan digest); 3.13 (damaged inbox storage, an input taken whose step cannot be written); 6.4 (a removed route drops undelivered records; the shared route lookup); 8.4 (a damaged last COMMIT, a clarification); follow-ups in 14 items 6 to 8 |
| Sixth edit: the counter (T524, T524b) | 4.1 and 4.2 `BUCK` as merged (the three extra catalog tests, the `bench` library and three extra module tests); 4.2 file table; 4.3 the extra test files and their names, the fuzz target folding stored extremes first (ruling T1) |
| Sixth edit: the desk (T525, rulings T2 to T4) | 4.6: outcome 6 and range 1..6 in the table and the lock, the merged `desk.h`, `desk_on.c`, `desk_fold.c` and glue, the behaviour and fold rules, the test names; the duplicate defect and T525b; 11 `demo_run_answers_every_ask`; the T525 row |
| Sixth edit: roll (T523) | 4.7: the merged `roll_catalog.h` with its constants, `roll.h`, `roll_glue.h`, `roll_glue.c` (read table, slots, `roll.call`), `roll_on.c` |
| Sixth edit: the author's rules | 4.8 item 8: rulings T1, T3, T4 (and T2) as a checklist with the test names |
| Sixth edit: wiring of each system alone | 4.4 table (tally strict: finding 22 for `COUNTS_REFUSED`; kiosk strict: finding 8 for `KIOSK_FOREIGN_COUNTS_ADD`; both pass in bench mode); 4.5 `demo_wiring_test` results, finding 21 with its place |
| Sixth edit: the bench | 3.12b proposed, T521b in 13; 3.12 unchanged |
| Fifteenth edit: T525c as built (ruling AG1) | 4.5 `DEMO_PLAN_REFS` 16; 4.6 rewritten as merged: the behaviour table with "taken" and "open" and the row of the routed `rt.step_refused`, "Two findings" in the past, "As built" (the seven test files of AG1, `kiosk_plan_test.c`, the five renamed tests with old and new names, the new tests, the mutations), the folds, the bounds, the listings of `desk.h`, `desk_on.c`, `desk_fold.c` and what T525c added to the glue, the test table with `desk_conversation_test.c`, `desk_refused_test.c` and the fuzz; 3.13 and 11 (`demo_run_answers_every_ask`, the crash test's re-push rule, the clarification) read "taken" where they read "seen"; 11 the row `a_refusal_in_tally_is_answered_by_the_desk` and 68 targets; 4.8 T4 row; 13 the T525c row corrected (AG1 paths, the two missed renames) and marked merged |
| Fifteenth edit: T516c as built | 7.2 the start bound of a routed refusal when S handles kind 0, and the demo's figures (kiosk 168 since T525c, tally 96); 12.1 "runtime kinds"; 13 the T516c row marked merged, its 15 tests, the unwritten evstep test and where its claim is proven, the answer on cascades |
| Fifteenth edit: the border check as merged (AM1, AM2, T600f, AI2, T522c) | 7.4 the scope file as merged (the `{ name, root }` form, the club application, `test_may_use` with `lib/mod`), the club edit and who edits the file in phase 3, the path kind `lib/mod/<L>/<M>`, `target-without-scope` one level deeper, the finding `module-basename-twice`; 6.3 the row "a module's C prefix" (`port.md` R6, D50); 12.1 "paths" and "module tests", 12.2 "module tests" |
| Fifteenth edit: deadlines (rulings AE2, AH1; `port.md` R1) | 4.8 item 9: a deadline is a count of seconds left set by the fold of the module's own record and lowered by `1 + missed` per tick; data times stay times; the four test names of `port.md` D39; `outcall`'s `lost_left_s` as the model; items 9 to 12 in order; 12.2 "driver answers" |
| Fifteenth edit: the bench's large preset (ruling AL4) | 3.12 "A preset larger than an event": what fails (refold, start, a refused delivery, and silently `fold_outputs` and `fold_delivery`), why the fix is right for the bench, the fix, its tests; the journal paragraph; T521e in 13 |
| Fifteenth edit: the unwrap descriptors (notes of T558) | 5.2 descriptor row (a family member's descriptor); 7.4 "One module object per kind": options (a) and (b), (a) chosen and why, rules 1 to 4 with `declaration-outside-glue`, T558b's files and names, the merge order; 13 rows T522e and T558b, what remains and the start order; 14 items 15 and 16 |
| Fifteenth edit: notes checked and already in | T514b's notes (8.4b and 8.7, since the thirteenth edit), T520's (10.2 step 4 and 3.11, eighth and tenth edits), section 11's removed-route wording (tenth edit): no change. Ruling AJ4 against the merged check: 14 item 17 |
| Fourteenth edit: the routed refusal (rulings AE4, AE5) | 4.6 "Two findings": the refused forward (what identifies the request, `sent[256]` from the fold of the desk's own `counts.add`, its `seq` and `ticket`, with finding 21 lifted for it by T516c, the handler and its checks, T4, nothing else changes); 4.8 item 12 with `a_refusal_routed_back_is_answered` and the request remembered by its own record; 7.1 findings 13 and 21; 9.4 "never silent"; T516c new and T525c complete in 13; 14 items 13 and 14 settled |
| Thirteenth edit: refused steps (ruling AE1) | 9.4 "What a refused step stores and folds" (the table), "The rule for modules", "Not folding the input of a refused step" (not adopted); 4.8 item 11 with `a_refused_step_leaves_the_conversation_open`; 4.6 the desk's finding; 12.1 and 12.2 "refused steps and folds"; T525c in 13; 14 items 13 and 14 |
| Thirteenth edit: T514b as built | 3.4 and 3.10 the merged headers; 8.4b order of a cut as built (no second read, the limit's boundary, `saved_at`, the poisoning truncate), the reader's scan from the next byte, where `EVHOST_UNSAVED` is mapped, the weak points; 13 |
| Thirteenth edit: T517c as built | 3.2 the merged `evdecl.h` and `runtime.lock` (reason 1..10), 3.8 the merged `evstep.h`, "As merged" with the implementer's notes; 9.4 the reason row; 13 |
| Twelfth edit: blob windows (ruling AC3) | 3.8 "Blob windows" (the rule, the third request refused with `EV_REFUSED_BLOB_WINDOWS`, the lifetime, three blobs through the cascade, why two and why the engine's, replay and the kit, the diffs of `evdecl.h`, `runtime.lock` and `evstep.h`); 3.2 and 9.4 the reason range; 7.5; 4.8 item 10; T517c in 13 |
| Twelfth edit: T521d merged | 3.12 the merged `evtest.h` with `system_number` and the merged tests; 13 |
| Eleventh edit: the full disk (ruling AA2) | 8.7 "One saved cut in the floor", the formula with `cut`, the demo's figures merged and after T514b, the test pair's, the club's and the host demo's, the sentence for `host.md` 7.3; 8.4b "A full disk"; 3.10 `F` row; 11 the exit check's marks; 12.1 "inbox"; T514b's paths, figures and two tests |
| Eleventh edit: rulings AA1 and AA3 | 8.4b heading; T514b and T521d rows complete (paths by file, dependencies, every test by name); what remains of phase 1; 14 items 9 to 11 settled |
| Tenth edit: a cut never destroys bytes | 8.4 table (the long commitless file refused; the torn row saved first), known limits; 8.4b new (the rule, the side file `<file>.cut`, the record format, the order and crash points, `RAWFILE_UNSAVED`, the limit, the refusal, what the caller and root see, the header diffs of `rawfile.h` and `evhost.h`); 12.1 "cuts and the side file"; 12.2 "event files"; T514b in 13; 14 items 9 and 10 |
| Tenth edit: the exit check as merged (T529, T529b) | 11 `removed_route_still_replays` (the nearest valid variant; the literal one fails the wiring check, pinned by its own test), "As merged", "What it does not cover"; 10.2 "What only replay catches" (a resealed RECEIVED payload, `cause` or `time_us` is accepted by the host) |
| Tenth edit: the bench's system number | 3.12 the T521d diff and its tests; T521d in 13; 14 item 11 |
| Tenth edit: merges | 3.10 and 3.13 the merged `evhost.h` and `evinbox.h` (T519c, T519d); 3.11 the merged `evreplay.h` (T520b), 10.2 step 4; 3.12 the merged `evtest.h` (T521c); 13 T519c, T519d, T520b, T521c, T529, T529b merged, the order paragraph, what remains of phase 1 |
| Ninth edit: the space figures (ruling W6) | 3.10 "The space figures" with the `evhost_space_read` block; 12.1 "host calls"; T519d in 13 and in what remains of phase 1 |
| Eighth edit: links (T518b, ruling W4) | 3.9 the merged `evlink.h` with `EVLINK_DROPPED`, `evlink_dropped_at` and the four handle fields; the removed-route search (order, lifetime, skipped search, no rescue by a new route); 6.4; 3.10 `EVHOST_LINKS` row |
| Eighth edit: the kit (T521b) | 3.12 is the merged header; the kit's choices (no journal is capacity 0, step room, `fold_outputs` and the journal, refusal clearing and source, outputs at 0, the 40-byte entry); what the kit is for, the estimate corrected; T521c proposed; 4.3 the merged `counter_bench.c`, `counter_test.c` and `BUCK`; 4.6 the desk kit |
| Eighth edit: review of the host (V3) | 9.3 three no-crash cases; 3.10 `EVHOST_GROUP` and `EVHOST_LINKS` "nothing written but a torn tail"; the T519c row carries the review's test gaps |
| Eighth edit: replay (T520's notes) | 10.2 step 4, where a removed route's folded step ends; 3.11 `fold_only` still checks identities and IMPORT order; T520b proposed |
| Eighth edit: tasks and the exit check | 13 merged tasks marked, T520b, T521c, T529b, what remains of phase 1; 11 clarifications |
| Seventh edit: answers to effects | 9.3 row "answers to effects", 9.5 last paragraph, 3.10 "The host is open", 4.8 item 9, 12.1 "redelivered effects", 12.2 "driver answers": a stated limit (a driver's answer lost in a crash is never asked for again; the merged test `crash_after_the_start_group_loses_a_pushed_unknown_outcome`), covered by every waiting module at `rt.started` and by a `clock.tick` deadline, with three required tests |
| Seventh edit: the host's digest and choices | 3.10 "The group area" (the chain of per-record CRC-32C values, why it holds), 3.8; 3.10 "Choices of the merged host" (0-based system indices, `EVHOST_DAMAGED` for a damaged inbox or an unrunnable driver input, `EVHOST_CORRUPT` for an unrunnable routed input, unknown time above 999 ms); 3.13 the input is taken after its step ran |
| Seventh edit: tasks | 13: T518b and T519c rows with their header additions; T529 needs neither; T521b and T525b accepted (T5, T6), T525b merged; 4.6 the merged `desk_fold.c` and tests; 14 items 4 to 7 settled |
| Sixth edit: replay (T520's report) | 3.11 header `unrouted`, memory formula `2 × round8(group_bytes + 40) + (systems + 1) × window_bytes`, results, queries after `SAME`; 10.2 steps 4, 6 to 8, T520's choices, what replay does not prove; T520 row; 11 `cross_system_delivery_is_exactly_once` matches routes itself |

### Revision 4

`R3-n` is finding n of `review-runtime-3.md`, `L-n` its leftover n. **Formats T522 reads:** section 7.4 gains the
three lists `driver_may_use`, `edge_may_use`, `view_may_use` in `tools/evscopes.toml`, the "own kind's root" rule,
the path-kind rows for `lib/drv`, `lib/edge`, `lib/view`, and the finding `library-reaches-outside`. Lock files,
range lines, the findings of 7.3 and the other findings of 7.4 are unchanged; so is section 3.1.

| Item | Where |
|---|---|
| Ruling Q1, R3-1 (push during redelivery) | decisions 27, 42; section 0; 3.10 "The host is open from the OPEN group on", `report.free_bytes`, `EVHOST_OUTLET` row; 9.3; 9.5 rewritten (free-space reading at step 7, open at step 8, redelivery step 9, start group step 10); 12.1 driver input, redelivered effects, restarts; T519b tests; 11 `redelivered_effect_is_not_performed` pushes from inside `deliver` |
| Ruling Q2, R3-2 (aiming tears) | 2.3; 8.9 `tear_port` wrapper, `torn_records_at_every_byte_are_cut`, `torn_commit_at_every_byte_is_cut`; 11 `torn_group_at_every_byte_recovers`; T513 keeps only DIE |
| Ruling Q3, R3-3 (begun mark in the creating write) | decision 43; 3.4 `rawfile_open_args.import`; 3.9 `evlink_apply`; 8.3 (begun body 8 bytes, system count 0; 128 bytes created at once); 8.8 row; 8.9 `create_converted_die_at_each_step_is_absent_or_marked`, `import_on_existing_file_is_refused`; 10.3; 11 `unfinished_import_is_refused`; 12.2 |
| Ruling Q4, R3-7 (no module above 1,700) | 2.1 re-estimated file by file; `evinbox` (3.13, T519a) out of `evhost` (1,600); `evreach` (3.14, T515b) out of `evwire` (1,150); section 13; open question 3 |
| Ruling Q5, R3-4 (reader before the COMMIT sync) | decision 33; 12.2 R6 |
| Ruling Q5, R3-5 (stray write into an earlier step) | decision 48; 3.4 `rawfile_commit`, `RAWFILE_DAMAGED`; 3.10 `EVHOST_DAMAGED`; 8.9 `damaged_record_in_group_is_not_written`; 11 `stray_write_into_earlier_step_is_not_committed` |
| Ruling Q5, R3-6 (backwards stamp) | 11 scenario (all 64 asks pushed before the first run), `routed_steps_carry_the_origin_stamp` asserts on kiosk |
| Ruling Q5, R3-8 (DIE details) | 2.3; T513 (`bool simfs_revive`, init clears, `NONE` does not, nothing armed while dead, `arg >= 1`, pre-step failures leave DIE armed, `README.md` instead of header comments, the four missing tests) |
| Ruling Q5, R3-9 (exit tests within 10 s) | 11 "Time limit" table: crash and redelivery tests in two targets of at most 100 iterations, tear test in eight targets of at most 250 |
| Ruling Q5, R3-10a (parse cannot check the value) | 3.4 `rawfile_parse`, `rawfile_next`; 8.9 `parse_checks_structure_and_walk_checks_value` |
| Ruling Q5, R3-10b (long name reported as group) | 3.10 `EVHOST_ARG` row; 9.5 steps 1 and 4 |
| Ruling Q5, R3-10c (order of re-pushed asks) | 11 `crash_at_every_write_point_recovers` |
| Ruling Q6 (inbox count and drain bound) | decision 31; 3.2 `ev_system.inbox_inputs`, `EV_MAX_INBOX_INPUTS`; 3.10 memory and marks; 3.13; 4.4 (kiosk 64); 7.1 finding 24; 7.2; 8.7 formula and figures; 11 scenario, `free_space_marks_hold`; 12.1 inbox; 12.2 free space |
| Ruling Q7, P Q1 (blob install call) | decision 16; 3.8 engine fields and "Blobs"; 3.10 `evhost_blob_fn`, `evhost_set_blobs`; 3.11 `evreplay_config.blobs`; 12.1 blobs; T517, T519b, T520; open questions 2 and 6 |
| Ruling Q7, P Q2b (include lists) | 7.4 scope file, path kinds, `library-reaches-outside`; 12.1 paths; T522; open question 1 |
| Ruling P Q2 (delivery interface owned here) | unchanged: `evhost_delivery` and `evhost_deliver_fn` of 3.10 |
| Ruling O (seven questions accepted) | section 14 introduction; 12.2 R6 and converted files (O5, O7) |
| L-1 (10.3 against O5) | 10.3: the range is widened, data never changed |
| L-2 (backfill start) | 3.2 `ev_route` |
| L-3 (`rt.started` before routed inputs) | decision 42 |
| L-4 (`report.free_bytes`) | 3.10; 9.5 step 7 |
| L-5 (rulings bound) | header and introduction |
| L-6 (COMMIT value in parse) | as R3-10a |
| Read-through | `evlink_apply` compares `len`, `time_us` and payload as 10.2 does; section 0 shows the open host; 9.1 names `evinbox_first` |
| Recomputed | drain bound 349,184 → `D` 65,536 (kiosk 64 × 1,024); `P` 548,016 → 264,368; `F` 59,528 and `S` 198,832 unchanged; creating a converted file writes 128 bytes; hashes, locks, COMMIT, OPEN body and 7.2 bounds unchanged |

### Revision 3

Section and step numbers in this table are those of revision 3.

`R2-n` is finding n of `review-runtime-2.md`.

| Item | Where |
|---|---|
| Ruling M1, R2-1 (forged COMMIT) | decisions 25, 26; 3.4 (`random` in the open args, `file->value`, `RAWFILE_COMMIT_BYTES` 40); 3.10 `evhost_config.random`; 8.1 file value at 24; 8.2 COMMIT 40 bytes with `file_value` at 32; 8.4 "COMMIT frame", tail bound `group_max + 40`; 8.9 `forged_commit_in_payload_of_torn_group_is_cut`, `commit_with_another_files_value_is_invalid`, `file_value_is_random_and_kept`; 11 sync probe 40 bytes |
| Ruling M2, R2-2 (redelivered effects) | decision 27; 3.10 `evhost_delivery` with `again`, `evhost_deliver_fn`; 9.3; 9.5 step 8; 12.1 outlets and redelivered effects; 11 `redelivered_effect_is_not_performed` |
| Ruling M3, R2-3 (ranges protect input, not memory; replaces the last sentence of B2) | decisions 23, 47; 3.2 `ev_field`, runtime lock; 3.3 lock format with range lines, `EVCAT_LOCK_RANGE_CHANGED`, the value-check table; 4.1 (`counts.refused.counter` unbounded), 4.2 bounds checks in the handler and the fold, 4.3 stored tests and fuzz, 4.6 desk bounds, 4.8 items 6 and 7; 5.4; 6.3; 7.3 `range-changed`, `range-tightened`, `library-range-mismatch`; 10.1, 10.2, 10.3 converter value check; 12.1, 12.2 ranges |
| Ruling M4, R2-4 (dead-process fault) | 2.3; new task T513 in `lib/sim/simfs`; 8.9 rewritten on `SIMFS_FAULT_DIE`, CRASH kept for surviving processes (`crash_reported_then_truncated_keeps_synced_end`); 11 crash tests on DIE with revive and a fresh guard |
| Ruling M5, R2-5 (imports) | decision 43; 3.9 `EVLINK_IMPORT`, IMPORT marks, `evlink_last_step_group`; 3.10 `EVHOST_LINKS`; 3.11 `EVREPLAY_IMPORT`; 8.3 IMPORT state field; 8.8 last row; 9.5 steps 6 and 8; 10.1, 10.3; 11 `unfinished_import_is_refused`, `converted_prefix_replays` |
| Ruling M6, R2-6 (free space for every source) | decision 31; 3.10 marks `F`, `S`, `P`, `block_bytes`, `EVHOST_LOW_SPACE`; 8.7 with the demo's figures; 9.1 step 2; 11 `free_space_marks_hold`; open questions 3 and 4 |
| Ruling M7, R2-7 (alternating link and inbox) | decision 38; 3.10 `inbox_next`; 9.1 step 3 and table; 12.1 input order; 11 `link_and_inbox_alternate` |
| Ruling M8, R2-8 (exit assertions per ask) | 11 scenario (answers matched by `cause`), `demo_run_answers_every_ask`, `crash_at_every_write_point_recovers` |
| Ruling M9, R2-9 (binds across subsystems) | decision 35; 6.1; 6.7; 7.1 finding 10; 7.4 `generic-absolute-kind`; 5.4 |
| Ruling M9, R2-10 (poison on disk) | decision 28; 3.4 `rawfile_unpoison`, `RAWFILE_MAX_NAME_BYTES`, `opened.poisoned`; 3.11; 8.6; 8.8; 8.9 `failed_truncate_poisons_guard_and_disk`; 11 `failed_truncate_refuses_reopen`; 12.1 poison; open question 6 |
| Ruling M9, R2-11 (seals re-verified at step end) | decision 45; 3.2 `EV_REFUSED_SEAL_BROKEN` (reason range 1..9); 3.8 step 4; 5.3; 7.5; 9.4; 11 `raw_write_into_handled_record_is_refused` |
| Ruling M9, R2-12 (routes and outlets from the file) | decision 27; 3.9 stored route table, `evlink_outlets`, `evlink_prior_outlet`; 6.4; 8.3 outlet sets (largest body 17,808, `RAWFILE_MAX_BODY_BYTES` 32,768); 9.3; 10.2; 11 `outlet_set_of_the_file_limits_redelivery`, `removed_route_still_replays` |
| Ruling M9, R2-13 (smaller gaps) | 7.1 finding 21 covers routed kinds nobody consumes; 3.3 `EVCAT_TAIL` refuses a text tail without a part field; 9.4 keys by `origin_seq` in the origin system; 3.10 and 9.3 on `evhost_close` inside `deliver` and supervisor back-off |
| Ruling N1 (time follows the chain) | decision 10; section 0; 3.1 `time_us`; 3.8 input stamp; 4.8 (5.4 time bullet); 8.2 RECEIVED; 8.6 step 1; 9.1 step 3 and table; 9.2; 9.3 time row; 9.4; 9.5 step 9; 10.1; 10.2 step 3 (stamps compared only with their own origin); 10.3; 11 scenario and `routed_steps_carry_the_origin_stamp`; 12.1 time; 12.2 R8; open question 1 |
| Ruling N2 (lettered task numbers) | not needed: twenty numbers suffice after folding `evbound` into `evplan` (section 13) |
| Ruling L (answers to revision 2's questions) | decision 45; 6.4; 7.5; section 13 introduction; section 14 introduction |
| Ruling K (arguments checked in subsystems) | checked: nothing in this file assumes a generic argument table; the runtime carries the call envelope and its tail as bytes (introduction) |
| Module list | `evbound` folded into `evplan` (3.6; 1,650 lines, 7 files); `rawfile` 1,650 (poison file), `evlink` 1,150 (import file), `evhost` 1,900 (space file), `evcat` 1,500, `evwire` 1,750, `evstep` 1,200, `evreplay` 1,150; `lib/sim/simfs` gains DIE |
| Task list | T513 simfs DIE (new, round 1); rawfile T513 → T514; evwire T514 → T515; evbound and evplan → T516; T517 to T529 unchanged; rounds recomputed with a path column |
| Recomputed | entry hashes, chain heads and `h(0)` unchanged (ranges are not hashed; recomputed and equal); every lock block, now with range lines; COMMIT 32 → 40 and every `+ 32` that followed it; OPEN body maximum 9,616 → 17,808 and the demo's 416; `RAWFILE_MAX_BODY_BYTES` 16,384 → 32,768; floor 18,576 → `F` 59,528, `S` 198,832, `P` 548,016; 7.2 bounds unchanged (the refusal stays 80, no catalog grew); struct sizes unchanged (`ev_step_refused` 32, `counter_totals` 520, `desk_state` 200) |

### Revision 2

Kept as written for revision 2. Its "open question" numbers are those of revision 2, which ruling L answered.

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
| Ruling B2 (layout and value checks) | decision 23; 3.3 table; 10.1 (its last sentence replaced by M3 in revision 3) |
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
