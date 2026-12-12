# Wave 5: the lead's rulings on the design reviews

*2026-12-02 · binding for `runtime.md`, `host.md` and `port.md`*

Three reviews found that the three designs do not fit together and that the runtime is not yet safe to build
(`review-consistency.md`, `review-runtime.md`, `review-host.md`). Each ruling below settles one or more
findings. `C n` is finding n of the consistency review, `R n` of the runtime review, `H n` of the host review.
A design file is revised until it contradicts no ruling. Where a ruling says "as the review proposes", the
"Resolution" or "Change" text of that finding is the ruling.

Order of revision: `runtime.md` first, then `host.md` and `port.md` against the revised runtime, then one
more consistency pass. No implementation task starts before that pass is clean.

## A. The module contract (settles C1, C2, C3, C19, C24, R1, R4, R13)

1. **Strictly defined C. Events are never read or written through a typed pointer into byte storage.**
   - A catalog entry's fixed part is at most 256 bytes. Anything longer is tail.
   - The glue copies the fixed part into a local struct with `memcpy` and passes the handler a pointer to
     that local. The tail is read in place as bytes (`const unsigned char *` and a length); character access
     is defined. A tail of records is read record by record with `memcpy`.
   - A handler emits by filling a local struct and calling a typed emit function, which reserves, copies the
     fixed part with `memcpy`, and returns a byte pointer to the tail for the handler to fill.
   - The runtime reads a head only after copying it into a local `ev_head`.
   - This refines "events are read in place" of the design: the large part still is; the small fixed part is
     copied so that behaviour does not depend on a compiler flag. The 512-byte frame limit holds.
2. **Selector state is a typed object, declared where the system is composed.** The system declaration
   defines one object of each state's real type and hands its address to the plan. Folds and reads then use
   the object's own type. The runtime clears and copies states with `memset` and `memcpy` only.
3. **Handles are real struct types** in their headers (`evplan`, `evhost`, `evreplay`, `evtest`), not byte
   arrays cast to a private struct. Tests declare them `static` (R15).
4. **Every buffer, window and area the runtime is given must be 8-aligned**; the runtime refuses others.
5. **Scratch memory.** `ev_scratch(out, &bytes)` is in the contract header. A module declares
   `scratch_bytes`; the host owns one area of the largest declared size, zeroed before every handler call.
   Scratch is never stored and never survives the call.
6. **Blob window.** The contract header has `ev_view_blob(view, hash, &bytes)`, returning a read-only byte
   window or NULL when the blob is not present. Until the blob driver exists (phase 2) it always returns
   NULL. A module may ask only for a blob named in an event it handles.
7. **Dispatch is a table, not a `switch`.** The module descriptor has one row per handled kind: the kind,
   the entry it must be, the least length, and a function of the common type. Each row's function is a small
   typed thunk in the glue. The same holds for folds. No function grows with the number of kinds (C10).
8. **Every wiring row names its entry** (a `const ev_entry *`) next to its kind, and the wiring check
   requires that they agree (R11).
9. **Instancing.** A generic module is written once against kinds relative to its own scope. The plan
   relocates them per instance; the instance learns its scope base through the view. One instance per
   subsystem that lists it. An event on a subsystem's bus reaches only that subsystem's instance.
10. **Library catalogs.** An entry defined by a library keeps its own name and hash in every catalog that
    lists it, and is exempt from the catalog-prefix name rule. A route may be many-to-one: one entry
    arriving from several subsystems or systems is folded or handled as one kind in the receiver.
11. **`rt.started`.** The runtime catalog gains `rt.started`. After every open, each system gets it as one
    input step. Modules may handle it; handling any other runtime kind stays forbidden.
12. **Constant selectors.** A selector may have initial content and no fold. The plan copies the content at
    build and at every refold.
13. **A module exports one `const ev_module` descriptor** named `<module>_module`; there is no shared
    `handle_event` symbol. The typed handler shape is `<module>_on_<event>(view, head, event, out)`.
14. **A nested fixed struct is allowed** in an entry and is flattened with dotted field names, hashed the
    same way by every tool. `char` arrays are allowed as a text field type of size 1 (C12).
15. **Sealing.** `ev_commit` only closes the reservation. When the handler returns, the step engine validates
    and seals every record that call committed, and checks that padding and reserved bytes are zero. The test
    bench re-parses every output (R1).

## B. Catalog identity and `validate` (settles R2, R10)

1. Roles are layout. The canonical text of an entry includes each field's role and the order of tail parts.
2. `validate` is split. The layout check (lengths, tail sums, reserved bytes zero) runs everywhere, stored
   events included. The value check (ranges) runs only on a driver input at push and on an emitted event when
   it is sealed, never on a stored or routed record. A range may therefore be tightened without making old
   data unreadable.
3. Tail part and tail count fields are at most 32 bits. Each part is checked against the bytes that remain;
   all size arithmetic is done in 64 bits. Fuzz seeds cover the wrap cases.

## C. The raw event file (settles R3, R5, R6, R7, R16, R18, R19, R20, R22, C18)

1. **The COMMIT record is written with its own sync.** A group's records are appended and synced first; then
   the COMMIT record is appended and synced. A valid COMMIT therefore proves its group was durable.
   - No valid COMMIT after the last good group: the tail was never acknowledged and is cut.
   - A valid COMMIT whose group is damaged: the file is corrupt and the host refuses to start.
   - The cost is a second sync per group. It is measured in the phase 1 exit check and recorded.
2. **Clean end** means the position equals the file size and equals the end of the last committed group. A
   COMMIT whose byte count, record count or group number does not match is an invalid record.
3. **Outlets are delivered at least once.** At open, after its OPEN group, the host delivers again every
   outlet of the last committed step group. Consumers drop duplicates by system and sequence number.
   `deliver` returns `bool`; false stops the host, it never drops.
4. **A failed write or sync is fail-stop for the process.** The file object remembers the synced end, truncates
   back to it through the port, and if that fails refuses every reopen in this process.
5. **One writer.** The host takes a lock file through `ports_lock_t` before opening and holds it; without it
   the open fails.
6. A group is never filled past the smaller of the configured group size and the file's own. Any commit
   result other than success closes the host. A step budget above the file's group size is refused at open.
7. A reserve of free space is configured; below it, pushes are refused as full, so that a restart always has
   room for its OPEN group.
8. The used part of the group area is zeroed when it is reset.
9. Every reader of the file, the lake writer included, reads committed groups only, through `rawfile`.
10. The minor points of R19, R20 and R22 are adopted as the review proposes. "Unknown time" is `INT64_MIN`.

## D. Events across systems (settles R8, R9, R17, C15 delivery order)

1. Verification replay, and a check test, walk the file with a model cursor per target system and require
   exactly-once delivery as R8 proposes.
2. Each target's link position is stored in the OPEN record. A route that is new to a file starts at the end
   of the file unless it is declared as a backfill route.
3. The static step bound covers every input kind and every kind a route delivers into the system.
4. `runtime.md` states the order in which a host takes inputs: which system next, and inbox against link
   cursor. The order is deterministic and is part of the replay contract, as are module order and selector
   order within a system (R21).
5. A ported design may not rely on a particular order between two systems beyond what `runtime.md` states.

## E. Refusals (settles R12)

1. `rt.step_refused` is an outlet of every system and carries its `cause`. For a routed input the refusal is
   also routed back to the origin system.
2. The system is refolded before anything is delivered.
3. A refusal is a defect in a module, not a normal path. The refold reads the file from the start. The host
   counts refusals and stops itself at a configured count per run. The cost of one refold is measured in the
   phase 1 exit check. Snapshots would bound it; they are not in this wave.

## F. State shared inside a system (settles C5, C20; `gate-events.md` section 8 question 2)

1. **A system may have system-scope selectors.** Such a selector folds external events only, is readable by
   every subsystem of the system, and is not a subsystem. The design already names system state next to
   subsystem state (architecture, section 5).
2. A module still reads no selector of another subsystem. What another subsystem publishes, it publishes as
   external events; a system-scope selector is the only shared reading of them.
3. A copy of another system's state is a system-scope selector over that system's external events as they
   arrive on a link. `port.md` drops the `copies` directories as subsystems.
4. `port.md` counts the generic module instances in each subsystem's total and keeps every subsystem at or
   under 20 modules and every system at 5 subsystems.

## G. Host and port: one model (settles C4, C6, C7, C9 in part, C11, C13, C14, C15, C16, C21, C22)

1. **Driver to core.** The runtime's interface stands: inputs are named by system and kind; a push returns
   no sequence number. A connection is identified by a value the socket driver makes itself (the count of
   starts of the file, and a counter), stored in the received-request event. `runtime.md` exposes the count
   of starts. `host.md` lists the outlets each system must declare and says what each driver does when a
   push is refused as full.
2. **Arguments.** Replaced by section K.
3. **Requests.** Front emits one envelope kind per target system, routed only to that system; each
   subsystem's `unwrap` re-emits it as the typed request. Every chain ends in one closing `answered` event.
4. **Families and actions** are declared by the application's Front table; tools by the subsystem that
   answers them.
5. **The caller conversation** is the one in `host.md`, in generic code. `port.md` drops its own.
6. **The view sees the request.** Where a reply needs fields of the request, the subsystem copies them into
   its `answered` event.
7. **Module tests** may depend on modules of their own subsystem, never on another's. Views are tested with
   the runtime's bench.
8. **Paths.** Systems are `systems/<system>/<subsystem>/<module>`. An application's declaration, composition
   root and binary are `apps/<application>/`. The first application is `apps/club`; the sample is `apps/demo`
   with the systems `systems/demo_kiosk`, `systems/demo_tally` and `systems/demo_front`. Generic pure modules
   are `lib/mod/`, drivers `lib/drv/`, edge libraries `lib/edge/`, view libraries `lib/view/`. The border
   check knows each of these kinds.
9. **`systems/club` is not edited** before phase 6. A new library that needs logic from it copies the logic.
10. **The clock.** The clock driver has a periodic binding: it pushes one `clock.tick` input per second into
    each system that declares it. Ticks are stored like every event. The conformance check that an idle server
    appends nothing is changed to "appends nothing but ticks"; the owner reviews this.
11. **Large outside answers** are parsed as a walk of bounded steps: a parse position in state, advanced by a
    continuation event. There are no workers in this wave.
12. **The first application's composition** (its four system declarations, foreign catalogs, routes, Front
    wiring, root and binary) gets its own tasks in `port.md`.
13. **Outlets lost in a crash** are covered by ruling C3; `host.md` says how each driver treats a duplicate.

## H. Checks, tasks and numbering (settles C8, C10, C23, C30, R21, runtime questions 2 and 3)

1. The lock-growth check, the row lint and the border check are Python scripts run by
   `tools/wave5-check.sh`. Running it against the integration branch is a required step of every merge; the
   lead runs it, not the task. They are temporary and go when the gate takes them over.
2. In the sanitizer build the step engine checks that no handler changed any selector state.
3. Task numbers: runtime `T510`–`T529`, host `T530`–`T569`, port phase 3 `T600`–`T609`, Venue `T610`–`T629`,
   Front `T630`–`T639`, Money `T640`–`T669`, Outside `T670`–`T689`, phases 5 and 6 `T690`–`T699`.
4. One task, one module. Standing exception: a task may hold one catalog directory together with its lock
   file and lock test. Every other multi-module task is split.
5. A parser, an access decision or a file format is a task for the stronger model.

## I. Open questions answered

| Question | Ruling |
|---|---|
| runtime 1: descriptor export | Yes (A13) |
| runtime 2: Python checks | Yes, as H1 |
| runtime 3: keep the sample | Yes, at the paths of G8 |
| host 1: scratch | Yes (A5) |
| host 2: library entries in many catalogs | Yes (A10) |
| host 3: `call.request` on every link | No: one envelope per target system (G3) |
| host 4: constant selectors | Yes (A12) |
| host 5: push returns a sequence number | No (G1). Unsynced time is `INT64_MIN` |
| host 6: blobs through the view | Yes (A6) |
| port 1: ticks | Kept, as G10 |
| port 2: drop `clubd import` | Left out of the new binary; listed for the owner in `decisions.md` |
| port 3: lake writer | A small C program that prints committed records through `rawfile`, and a conversion to Parquet by an existing engine outside the server. No Parquet writer is written by hand |
| port 4: keep `text_missing` | Yes |
| port 5: notification order | Accepted, within D4 and D5 |
| port 6: reads of other subsystems | As F |
| port 7: owner runs the real conversion | Yes |
| port 8: old code changes only for production fixes | Yes, and it binds every design (G9) |

## J. The host review (settles H B1 to B6, M1 to M11, m1 to m10)

Where no ruling is given for a finding, its "Change" text is the ruling.

1. **Addresses (B1).** A subsystem is addressed by `{system, slot}`, never by a bare scope number. The
   address is used in the call envelope, declaration rows, driver bindings, clock wakes and blob stream
   names. `unwrap` is silent for any address but its own. The endpoint table keys rows by address and refuses
   a second tool with a name already taken. The envelope is routed to the addressed system only (G3). A
   two-system test in which both systems use slot 1 proves it.
2. **Captured secrets fail closed (B2).** A request that carries capture rules gets back only the status and
   one captured or not-captured flag per rule; its body is never stored, in an event or in a blob. If any
   rule fails the outcome is a bad answer and nothing is captured. The store holds values of up to 4,096
   bytes. The test scans every pushed payload and every blob file for the invented secrets.
3. **One absolute deadline for an outgoing call (B3).** The request event carries a start-by time and a
   deadline on the wall clock. The driver never starts an exchange after start-by, and reports a timeout
   with no exchange instead. "Lost" is reported only after the deadline can no longer be met. The simulation
   counts exchanges per logical request.
4. **A driver never drops an input (B4).** When a push is refused as full, the driver keeps the input and
   pushes it again on its next turn, in order. While it holds one, the socket driver accepts no connection
   and the HTTPS driver starts no exchange. Inboxes are sized for the stated worst case.
5. **Keys start empty (M1).** After every start the key store is empty until a fetch succeeds, as today.
   Keys are tied to the issuer, and a fetch replaces the whole store.
6. **The caller directory (M2)** compares emails as `people` does. An ask for a known email is answered with
   the holder. A known caller resumes every call parked on that email. The directory is seeded when Front
   starts next to an existing `people` state.
7. **The reply timeout (M3)** is 100 seconds. On expiry the client gets a tool result marked as an error
   with a fixed text saying the outcome is unknown, not a 500. A timer armed in a step with unknown time is
   armed from the next known time.
8. **The one thread (M4).** No new connection is accepted while an outgoing request is queued. Read and send
   deadlines count only the time in which the socket driver could act.
9. **What is stored of a request (M5).** Every request leaves an event. For a request the edge refuses (it
   cannot be framed, it is too large, its token is forged in enforce mode) the event is a digest: status,
   lengths and verdict, without the bytes. A body is not copied where the answer can only be 403, 404 or 405.
   The designer removes repeated copies of one body where that needs no driver to read other events. The
   stored bytes per kind of request are measured in phase 3.
10. **Outgoing effects are classified (M6).** Each operation of each connector is one of: deduplicates by
    key, can be asked what happened, neither, or read only. Each has a stated handler for an unknown outcome.
    For an operation that can be asked, the handler asks before any repeat. This is required by section 10
    of the design and is a change from today, where a call in flight at a crash is simply sent again. "Retry
    after" is capped at 3,600 seconds.
11. **Arguments of connectors stay 56 bytes (M7).**
12. **Credential templates (M8)** gain base64, base64url, hex-decoding of a secret, truncation and JSON
    string escaping, composable over a run of segments. Every real credential form, the derived
    per-reservation token included, has a test. No derived credential is ever passed in an event.
13. **Secrets are bound to hosts (M9).** Each configured secret names the hosts it may be sent to; the driver
    refuses any other. Captured secrets live in their own namespace and cannot shadow a configured one.
14. **Argument checks (M10)** are as section K.
15. **A client always gets an answer (M11).** A view that overflows emits a fixed error row or today's cut
    text. A refused step of Front still produces a reply for its connection, through the refusal outlet
    (ruling E1).
16. **Calls from before a restart (m9)** are dropped at start by the modules that hold them; `unwrap` refuses
    an envelope from an earlier start.
17. **Presentation rows (m5)** are accepted only from the application's Front table, with at most one server
    row. Declared state follows what Front accepted.
18. **Client-visible differences (m3)** are all listed in `host.md` section 1.1. The query string is removed
    from the canonical request. The 503 for unknown time keeps today's order after the framing statuses.

## K. Arguments (replaces G2 and J14; settles C6 in part, H M10)

The measurement is `plan/wave5/arguments.md`: 99 actions, 380 arguments, 62 distinct formats, 698 error texts.
A plain field table (name, type, required, trim, length, range, choice, constant texts) expresses 4 of the 99
actions fully. The other 95 need cross-field rules, state lookups, texts that contain the value, a check
order that field order cannot give, or two JSON types for one field. A generic checker cannot reproduce
today's answers, and "same answers as the old code" is the proof this wave rests on. So:

1. **Arguments are checked in the subsystem, in today's order, with today's texts.** Each tool group has a
   pure `ask` module in its subsystem. It receives the call envelope, whose tail is the raw arguments object
   as the client sent it, parses it, runs the checks in the order the old tool ran them, and emits either the
   typed request or the closing `answered` event with the argument error.
2. **Front checks nothing about arguments** beyond what the MCP protocol itself requires (a well-formed
   call, a known tool). It does not trim, convert or reorder.
3. **One library for reading arguments** (`lib/view/args`): a typed reader for each of the 62 formats, one
   copy each; the six unknown-key rules; required, optional and default handling; fields that accept two
   JSON types; and the builder of error texts. An `ask` module is then a short sequence of calls in the old
   order. Helpers that exist in several differing copies today keep their differences as separate, named
   readers; nothing is unified that would change an answer.
4. **Declaration rows still carry each tool's name, description and input schema**, byte for byte as today,
   because that is what clients list. They do not drive checking.
5. **A check that reads state** stays where it is today: in the `ask` module when the old tool looked the
   state up before submitting, in the handler when the old event module rejected the command.
6. **The 12 disagreements between code, schemas and descriptions** (`arguments.md` section 7) are carried
   over unchanged and listed as known defects in `port.md`.
7. **The phase 3 checkpoint ports two subsystems, not one:** `people`, and `reservations` as a case with
   cross-field rules, state lookups and value-dependent texts. The measurement of lines before and after is
   taken on both, because `people` alone would flatter the result.
8. **What this means for size.** Tool modules do not vanish into rows. Each splits into an `ask` module
   (arguments to request) and views (answer to reply rows), both pure. What goes away is the dispatch, the
   submit plumbing, the registry and the duplicated helpers. How much smaller the result is, is measured in
   phase 3, not assumed.

## L. Questions from the revised runtime design

| Question | Ruling |
|---|---|
| The check that no handler changed any state is switched by a flag every test sets, not by the build mode (H2) | Accepted. The style forbids the preprocessor conditional the other way needs |
| A module task may also hold the one catalog directory it needs (H4) | Accepted, as the catalog exception already allows |
| A backfill route is allowed only into a system the file does not know yet (D2) | Accepted |
| Typed scratch: the application declares one union object of every module's scratch type | Accepted. `host.md` lists each generic module's scratch type |
| Link-time optimisation stays off for `lib/rt` and for modules | Accepted and recorded in `decisions.md` |
| Snapshots | Decided after the refold cost is measured in the phase 1 exit check |
| Not asking for `-fno-strict-aliasing` (R13) and not poisoning the area for the address sanitizer (R14) | Accepted: no code reads byte storage through a typed pointer any more, and the area is zeroed in both modes |

## M. The second runtime review (`review-runtime-2.md`: 3 blockers, 5 major, 5 minor)

All 23 first findings are fixed. The new findings are ruled as follows; where nothing more is said, the
finding's "Change" text is the ruling.

1. **A COMMIT cannot be forged from a payload (finding 1).** The file header holds a random 64-bit value
   written at creation, and every COMMIT carries it. The tail scan counts only frames that carry the file's
   value. The value never appears in an event.
2. **A redelivered effect request is never performed (finding 2).** Delivery carries a flag that says "again".
   A driver that receives an effect request again pushes that effect's unknown-outcome result instead of
   acting. Only replies and other harmless outlets may be acted on again. An exit test with a counting fake
   driver proves that no effect is seen twice across a crash after delivery.
3. **Ranges protect new input, not memory (finding 3). This replaces the last sentence of ruling B2.**
   - A value used as an index, a size or a count in a fold or a handler is bounds-checked in code. The fuzz
     targets feed out-of-range fixed parts to folds as well as to handlers.
   - Each field's range is recorded in its lock line, outside the hash. The lock-growth check allows a range
     only to widen. Tightening a range needs a new entry.
   - The converter runs the value check on every record it writes.
4. **A crash in simulation must behave like a dead process (finding 4).** The simulated file system gains a
   fault after which every call fails until it is revived. It is a task of its own in `lib/sim/simfs` and may
   break no existing test. The crash tests of the raw event file and of the exit check are rewritten on it:
   crash, revive, reopen.
5. **Imports (finding 5).** A conversion in progress is marked in the file, and a file with an unfinished
   import cannot be opened by a host. Nothing of an imported range is ever redelivered.
6. **Free space (finding 6).** No step starts, from any source, while free space is below the floor plus one
   group plus slack; pushes are refused at a higher mark so that queued inputs drain first. The open sequence
   is exempt.
7. **Input order (finding 7).** A system alternates between its link and its inbox. The rule is part of the
   replay contract.
8. **The exit assertions (finding 8)** count one answer per ask, matched by `cause`.
9. **Findings 9 to 13** are adopted as proposed. The poison mark of a file whose sync and truncate both failed
   is written to disk and checked at every open (finding 10). With the state check on, the seal of every record
   of a step is verified again when the step ends (finding 11).

## N. Questions from the revised port design

1. **Time follows the chain, across systems too. This overrides the port design's choice to keep time stamps
   in payloads.** The owner's rule is that the host stamps the first event and the rest follow. So:
   - only an input from a driver is stamped from the wall clock;
   - a step started by an event that arrived on a link carries the time stamp of the event at its origin, not
     a fresh one;
   - every event of that step carries the same stamp, as before.
   A call therefore carries its admission time through every system it touches, in the head. Payloads keep a
   time field only where the time is data (the arrival time of a reservation, the date of a night), never
   for "when this happened". The converter sets the head's time from the old record's stamp.
   Time within one system's stream is then not monotonic; nothing may assume it is. `runtime.md` states this.
2. **Task numbers.** A number may hold related tasks told apart by a letter; each lettered task is one module,
   one worktree, one branch.
3. **Removal tasks** may delete one dependency layer each, so the tree builds after every merge.
4. **Phase 3 has 33 tasks.** Accepted: all of it is needed again in phase 4.
5. **The extra tick after a writing request is dropped.** Watchers and connectors react at the next second.
   Recorded for the owner.
6. **One `call.asked` kind per subsystem.** `unwrap` re-emits the envelope as that kind; the `ask` modules
   pick their tool rows. `host.md` defines the entry.
7. **`people` re-sends the caller directory after every start.** Accepted.
8. **Size.** The port design estimates about 80,000 code lines for the ported application against 70,386
   today, with the host libraries not counted. The estimate is recorded in `decisions.md`; the measurement
   of phase 3 decides what is done about it before phase 4.

## O. Questions from the third version of the runtime design

| Question | Ruling |
|---|---|
| `rt.started` is stamped from the wall clock, with the host as the origin of that chain | Accepted |
| Each bounded field has its own `range` line in the lock file | Accepted |
| The step mark of the free-space rule uses the 40-byte COMMIT | Accepted |
| `host.md` uses the inbox drain bound for the push reserve and treats a low-space result as an alert | Accepted; `host.md` states it |
| The converter value-checks every record; where old data is outside a range, the range is widened before converting and the data is never changed | Accepted |
| When the poison mark cannot be written, the supervisor must reboot or verify the file after any commit that ended in an I/O error | Accepted; it goes into the operator notes of phase 6 |
| The file's random value stays secret only if raw file bytes never enter events | Accepted and recorded in `decisions.md`: no module, view or driver may copy raw file bytes into an event |

## P. Questions from the revised host design

| Question | Ruling |
|---|---|
| Q1: the blob install call | `runtime.md` adds it as `host.md` section 12 declares it |
| Q2: the delivery struct with the "again" flag | The runtime owns this interface (ruling G1). `runtime.md` version 3 defines it; `host.md` uses that definition. If the two differ, `host.md` changes |
| Q2b: what drivers, edge libraries and view libraries may include | Accepted as listed; `runtime.md` puts it into the border check's scope file |
| Q3: sixteen `call.unwrap_n` descriptors over shared thunks | Accepted; no runtime change |
| Q4: Front's `http` and `mcp` subsystems are one subsystem `mcp` | Accepted. Front is then `mcp`, `access` and `notify` |
| Q5: no timer module; due times are checked on `clock.tick` | Accepted |
| Q6: no endpoint rows, a constant path | **Declined.** The owner decided that HTTP endpoints are set up with events, like tools. The application's Front table declares the `/mcp` endpoint as a row, the endpoint table holds it, and the route module answers from that table. One row today; a second path is then a row, not code |
| Q7: the envelope holds no admission time | Accepted (ruling N1); `port.md` drops the field |
| Q8: a `<NAME>_HOSTS` line per secret in the credentials file | Accepted; listed for the owner as an operator change at cut-over |
| Q9: the edge exception to "drivers parse nothing" | Recorded in `decisions.md`: edge libraries and capture rules are the only parsing in a driver's call path; they are pure, fuzzed and judged as libraries |
| Q10: the five client-visible differences of `host.md` section 1.1 | Listed for the owner in `decisions.md`; work continues |
| Q11: a `clock` library that holds only `clock.tick` | Accepted |
| Q12: the 656-byte key record becomes a stored format, pinned by an assertion and a lock test | Accepted |

## Q. The third runtime review (`review-runtime-3.md`: no blockers, 3 major, 7 minor) and the host design's gap

The verdict is "yes, for named tasks only". T510 (the contract header) and T522 (the check scripts) start
now; their merge waits for the final consistency pass. The rest of phase 1 starts after the edit below.

1. **Finding 1.** A driver must be able to push the unknown-outcome result while outlets are delivered again.
   Redelivery therefore happens when the host is open and accepts pushes, as the review proposes.
2. **Finding 2: option (a).** The tear tests arm their faults through a small wrapper around the storage port
   in each test, just before the n-th append. The simulated file system is not changed for this.
3. **Finding 3.** The import-begun mark is part of the write that creates the file, so a converter that dies
   leaves either no file or a file a host refuses.
4. **Finding 7.** The inbox is split out of the host core into its own module before the host core's task
   starts. No module is planned above 1,700 lines.
5. **Findings 4 to 6 and 8 to 10** are adopted as proposed. The exit crash tests are sized or split so that
   each test target runs inside the 10-second limit under the sanitizers.
6. **The free-space reserve (gap found by `host.md`).** As written, the push reserve assumes an inbox filled
   with the smallest possible input, each causing a worst-case step, which comes to about 13.5 GiB for the
   first application. An inbox is therefore capped by a declared number of inputs as well as by bytes, and
   the drain bound is that number times the step budget. `runtime.md` recomputes the marks for the demo, and
   `host.md` and `port.md` state the numbers for theirs.
7. **`runtime.md` adds** the blob install call and the include lists for drivers, edge libraries and view
   libraries (ruling P, Q1 and Q2b).

## R. Questions from the fourth version of the runtime design

| Question | Ruling |
|---|---|
| A target may also use its own kind's root (a driver may use other drivers, a view library other view libraries) | Accepted |
| "A blob named in the handled event" is checked by searching the payload for the hash, not by a field role | Accepted: a role would change hashes and the lock format |
| The wiring check is split into `evwire` and `evreach` | Accepted |
| Exit test times are estimates; the exit task halves any target that runs over 5 seconds | Accepted |
| The drain bound covers steps from the inbox, not from links, so a backlog of routed events can still reach low space | Accepted: low space from routed events is an alert, the host stays open and takes no pushes until space returns |
| Replay needs the same blob window; blobs that stored events name are kept | Accepted; `host.md` states the retention rule for the blob driver |

## S. The final consistency pass (`review-consistency-2.md`: 2 blockers, 4 major, 3 minor)

Its three answers: the contract header and the check scripts may be merged; the rest of phase 1 may start;
phase 2 may not be planned from `host.md` until findings 1 and 2 are fixed. The contract header was merged
on 2026-12-02 and is frozen. Where nothing more is said, a finding's resolution text is the ruling.

1. **Finding 1.** `host.md` applies ruling Q6: every system declares the number of inputs its inbox may hold,
   the reserve is that number times the step budget, and the free-space figure an operator sees is
   recomputed. `port.md` gives the inbox figures of the four systems and cites only numbers that exist.
2. **Finding 2: the key fetch is generic code of the host design, built in phase 2.** Fetching the sign-in
   keys of the issuer is access infrastructure, not a matter of the first application. `host.md` gains the
   module and its task, so that its own exit tests and the phase 3 parity runs can sign callers in.
   `port.md` keeps only the wiring of it into Front.
3. **Finding 3.** A module name is unique within a system, across its subsystems and its system scope.
   `runtime.md` adds the wiring finding before the wiring task starts; `port.md` renames the shared modules.
4. **Finding 4.** `host.md` removes the "when" fields from its payloads (ruling N1).
5. **Finding 5.** Every task of `host.md` and `port.md` names the exact runtime tasks it depends on.
6. **Finding 6.** Two tasks that edit one catalog directory never run at once; `host.md` orders them.
7. The partly open first-round findings 15 and 29 are closed by rulings 2 and 1 above.

## T. Found by the lead while merging T524 (the demo counter)

**T1. Arithmetic on a value read from state is checked like an index.** Decision 47 says a value used as an index,
a size or a count is bounds-checked in code, because a stored, routed or imported record is checked for layout
only. The worked example of `runtime.md` 4.2 applied that to `counter` and not to the sum: its fold stores the total
of a stored `counts.added` as given (a test pins `INT64_MAX`), and the handler then computed `total + amount`
unchecked, a signed overflow, which is undefined behaviour in a pure module that every later author copies. Rule:
a handler or a fold that computes with a value read from state or from an event checks the operands first, so that
no signed operation can overflow and no unsigned one can wrap unnoticed, whatever a stored record put there. The
fuzz target of every module folds stored records with extreme values BEFORE it delivers, not only presets state
"at the limits". Section 4.2's handler and text are corrected; task T524b fixes the merged module, adds the tests
`add_to_a_stored_total_past_the_limit_is_refused_full` (both signs, under the sanitizers) and extends the fuzz. The
port design's checklist for module authors gains this line.

**T2. The demo desk (found by T525's implementer applying T1).** Section 4.6's fold of `desk.answer` lowered
`waiting` unconditionally; a stored answer folded with nothing waiting wrapped it to `UINT32_MAX`. Ruled: the fold
lowers `waiting` only when it is above zero, and the fold of `desk.waiting` saturates at `UINT32_MAX`. The 64-bit
presence counts are left as they are (2^64 folds).

**T3. A module that waits for another system's reply always completes the conversation.** The desk answered
nothing for a `counts.refused` whose reason it did not know, so the asker would wait for ever, and an older kiosk
would silently drop answers the day tally gains a third reason. Ruled: `desk.answer.outcome` gains value 6, "refused
for a reason this desk does not know" (`DESK_OUTCOME_OTHER`); the handler answers 6 for every reason other than
the two it knows; outcome 6 lowers `waiting` like 1 to 3. The range line of `outcome` in the lock becomes `1 6`; no
entry hash changes. For the port: every handler of a reply from another system has a branch for "a value I do not
know" that still answers the original asker, and a test named for it. The runtime designer brings section 4.6,
its lock text and section 11 in line with the merged code.

**T4. A reply is answered once.** As section 4.6 gave them, the desk's handlers of `counts.added` and
`counts.refused` never read `desk.book`: a repeated reply was answered again and a reply for a request never asked
was answered too, each lowering `waiting` once more. In the application replies from outside arrive at least once,
so the example must show the pattern: the handler of a reply reads the book and emits nothing unless the request is
seen and not yet answered. The fold stays as T2 rules it. For the port: every handler of a reply checks that the
conversation is open before it acts, and has the tests `a_repeated_reply_is_not_answered_again` and
`a_reply_to_a_request_never_asked_is_not_answered` under those names.

## U. The edge token check (T544 stopped on gaps in `host.md`)

**U1. `edgetoken_run` is declared.** `host.md` named the function and never declared it; today's takes seven
parameters. Fixed interface: `edgetoken_verdict_t edgetoken_run(const edgetoken_input_t *input, void *scratch,
size_t scratch_cap, edgetoken_result_t *out)` with `edgetoken_input_t {core_str_t token; const signin_store *keys;
const edgetoken_config_t *config; int64_t now_utc;}`. A NULL `input`, `keys`, `config` or `out` is `E_ARG`. All
other types, enumerator values, limits and the order of checks are today's `tokencheck` with the prefix changed.

**U2. The issuer match belongs to the check, not to the edge.** A store whose issuer is not the configured
issuer's, or whose `issuer_bytes` is out of range, is treated as an empty store (`E_NO_KEYS`).

**U3. Keys still expire after 86,400 seconds.** Ruling S4 removed every "when" field from payloads and `host.md`
4.13 left the store's `fetched_utc` at 0; today's check refuses keys with `fetched_utc <= 0` or older than a day,
so an exact copy would refuse every token and dropping the rule would trust a key set for ever when fetches fail.
Ruled: the age rule stays as today. The fold of `signin.keys` sets `store.fetched_utc` to the head time of the
`signin.keys_fetched` record in whole seconds, and to 0 when that time is unknown or not positive; keys of unknown
age are never trusted. This keeps S4 (the time is the record's head time, not a payload field). T559 implements
the fold with the tests `keys_take_the_fetch_records_time` and `keys_of_unknown_time_are_never_trusted`; the phase
2 exit check gains `tokens_are_refused_when_the_keys_are_a_day_old`.

**U4. One accepted difference.** A stored key record with a modulus length above 512 is skipped by the key
lookup, so its token is "uncheckable" where today's code would say "forged" for a record today's store cannot
hold. Both refuse.

The unchecked email claim of log mode is extracted by the edge (`lib/edge/access`, T545), as `caller.c` does today;
the check returns an email only on `OK`.

**T5. The desk's duplicate does not close the first conversation (found by the runtime designer after T4).** The
merged fold of `desk.answer` marks the request answered for every outcome, the duplicate (5) included. With T4, a
repeated ask that arrives before tally's reply then closes the first ask's conversation: the reply is not answered
and `waiting` stays one too high. Ruled as the designer proposes (runtime.md 4.6, task T525b): the fold marks the
request answered for every outcome except 5; a duplicate answers the repeated ask only. T529 depends on T525b.

**T6. The bench revision 3.12b is accepted as additive (T521b).** A wrapper type and new functions beside the
unchanged declarations of 3.12 count as additive: the merged tests compile and pass unchanged. Phase 3 is written
on the kit. The follow-ups T518b (a removed route with undelivered records stops the open with a finding) and
T519c (damaged inbox storage stops the host) are accepted and run after T519b merges, since they touch what it
builds on.

## V. After the host core merged (T519b)

**V1. A driver's answer can be lost; every wait has two ends.** The host redelivers the last step group's outlets
at open, and inputs wait in memory until their step commits. So an answer a driver pushed (the result of an
effect it performed, an "unknown outcome" for a request delivered again, `io.blob_stored`, `http.closed`) is lost
if the process dies before its step commits while a later group is already durable. The runtime cannot close
this: it does not know which outlet is a request or which input answers it. Ruled as the runtime designer
proposes (runtime.md 9.3, 9.5, 12, 4.8 item 9): every module that waits for a driver's answer ends every open wait
at `rt.started` as "outcome unknown", and ends any wait at a deadline counted in `clock.tick`. Three tests under
the names 4.8 gives are required of each such module. An effect whose outcome is unknown is never repeated by the
module on its own; what happens next is the owning subsystem's rule (ask again only where the outside operation
is safe to repeat).

**V2. Blob streams.** The module that asks for a blob to be stored owns the wait for `io.blob_stored` and follows
V1: at `rt.started` and at its deadline the stream is "not stored". Because blobs are named by their content
hash, storing again is safe, so the owner may ask again; it never assumes a blob is stored without the answer.
The host designer writes this into `host.md` (the `io` rows and section 11).

**V3. The independent review of the host core (`review-evhost.md`: no blockers, 1 major at design level, 3
minor).** The major finding is V1's loss with three more cases that need no crash: the start group commits and
then `deliver` returns false or the refusal limit is hit on a start-group outlet; any `evhost_close` before the
first run commits; a restart after a `LOW_SPACE` stop, where the push during redelivery is always `FULL`. Ruled:
V1 stands (the reviewer's two partial fixes close only the open-sequence cases, and a module that follows V1
already treats every open wait as unknown at `rt.started`, which makes the driver's "unknown outcome" push
redundant). The runtime designer adds the three cases to 9.3 and rewords 3.10 ("file unchanged" does not hold for
a torn tail, which `rawfile_open` cuts before `EVHOST_GROUP` or `EVHOST_LINKS` is reported; the cut bytes were
never acknowledged). The test gaps become part of task T519c: the accessors `state`, `selector` and `next_seq`
during redelivery; pushed inputs dropped when the open fails AFTER the start group commits (pinned as the stated
limit); `doubled` as the check where `effects_twice` only counts; the fuzz target checks delivery (an outlet only
after its group is synced, every outlet delivered, none twice without "again"); the README's crash table
corrected (the start group's own outlets are redelivered).

## W. The ninth pass of the host design

**W1.** The new tasks are accepted: T534e (`signin.fetch` acts only on its own go: the field `go_seq` in the
sign-in catalog, so a late answer of an earlier fetch can never install keys) and T541c (cell tag 8 in
`lib/view/rows` for the texts of `postool`, `caltool` and `shifttool`).

**W2.** Queued `outcall` wants are kept across a restart; only calls in flight become `UNKNOWN` at `rt.started`.
Nothing was handed to a driver for a queued want, so nothing can have happened outside. Its asker's own deadline
still runs.

**W3.** Module tasks of phase 2 wait for T521b (the bench kit), as the host design now says.

**W4. `evlink`'s dropped-record result has fields of its own (T518b).** The task's header diff added the result
and the query but no place to keep the route index and offset; the implementer kept them in a cursor cache that
the next peek destroys. Ruled: the handle gains its own fields at its end, cleared by every `evlink_begin`; the
query answers from them until the next begin. The runtime designer copies the merged lines into 3.9.

**W5. The bench kit gains a start step (T521c), and replay's handle a field of its own (T520b).** Both are
accepted as the runtime designer proposes them, additive: `evtest_kit_start` (the `rt.started` step as a host
runs it, which ruling V1 makes every waiting module handle), `evtest_kit_fold_delivery`, `evtest_outputs_caused_by`
and the check fields; a routed input is stepped by listing its kind in `inputs` with `stored` set. T521c runs
before any phase 2 module task; T520b is small and runs when a slot is free.

**W6. The driver loop's design defects (T546b), as the host designer decides them.** Low space: the loop reads
the host's own figures after every run and reports `DRVLOOP_LOW_SPACE` in the turn the disk fills, with nothing
queued too. Ticks: pushed first in every turn, one inlet per tick binding, so a tick due at second N is in its
system's inbox by the start of the second loop turn at or after N, whatever the drivers push. Spinning: a turn
stops running the host after 64 steps and says work is left. Missed seconds: at most one tick per binding per
turn, carrying the count of seconds missed; a module that counts ticks adds one plus the count. An unbound outlet
other than `rt.step_refused` makes the root refuse to start. The changes to `drvloop.h` that are not additive
(the `wall` port dropped, a field renamed, per-binding tick fields) are accepted: only the loop's tests read
them. The runtime gains the accessor the loop needs, `evhost_space_read`, as task T519d (after T519c, same
files); T546b runs after it.

## X. Secrets in outside answers

**X1. A returned plain text may share no run of secret bytes (found by T538d's implementer).** The credential
library refused a plain value that contains a whole secret, and since T538d one that is a piece of a secret. An
answer such as `{"tok":"<40-byte token>","error_message":"bad token <first 30 bytes of the token>"}` still handed
30 secret bytes to the caller, because the text is neither inside the secret nor holds all of it. Ruled: a
returned plain text is `REFUSED` when it shares with a secret of the same answer any common run of bytes at
least the echo minimum of its class long. This one rule replaces both earlier checks. The caps (four plain
fields of at most 256 bytes, secrets of at most 4,096) bound the cost. Task T538e, no header change. What stays
open and is stated: a secret split over several fields in pieces shorter than the minimum.

**X2. The same rule for configured and earlier captured secrets** belongs to the HTTPS driver (T550), which is
the only place that sees them: its echo check refuses an answer field that shares such a run with any secret it
holds for that host, not only one that contains a whole value. The host designer writes it into 4.3 and 4.11
with the function the driver calls.

**X3. Confirmed choices of T538e.** Each shared run is judged by its own class: 12 bytes for decimal digits, 10
for hex digits, 8 for anything else. Equality with a whole secret stays a check of its own, since it also covers
secrets shorter than the minimum. When a value on a secret path is longer than `CRED_VALUE_MAX`, every plain
field of that answer is refused, so the search stays bounded and nothing is compared against a truncated secret.
A text can be refused because it shares a run that is not secret in itself (a date or a prefix that the secret
also contains); that costs a diagnostic text, never a secret, and is accepted.

## Y. Front's catalog (T562a)

**Y1.** `host.md` section 2 lists nine libraries for `systems/demo_front/mcp/catalog` and section 7.1 ten. Ten is
right: Front has an `outcall.queue` instance and an `outcall.request` outlet. The order is 7.1's: `clock`, `io`,
`http`, `call`, `declare`, `endpoints`, `caller`, `mcpserve`, `signin`, `outcall`; kinds from 4096 in that order.
Section 3 gains the table of Front's kind numbers as merged.

## Z. The eleventh pass of the host design

**Z1. A present but empty MCP header is recorded by a presence bit, not by a marker value.** Today's server
treats an empty header as present (an empty version header is "modern" and refused, an absent one is served), and
`http.received` stores only lengths. The designer proposed to store one space for "present and empty". Ruled
against: a value that means something else than its bytes is in-band signalling, and the next reader that trims
or copies it reintroduces the defect. `http_received` has a spare byte (`reserved`, at 47): it becomes `headers`,
with one bit per MCP header that was present (version 1, method 2, name 4), range 0 to 7; the record's size does
not change. The entry's hash changes, so the locks of `lib/mod/http/catalog` and of Front's catalog are produced
again; nothing is in production and no stored file exists, so this is the cheapest moment. Task T531b (catalog,
then the edge writes the bits, then `mcpwrap` and `mcpserve` read them); the designer writes the exact layout.

**Z2. Accepted:** T538g (`cred_text_shares`, the shared-run search for one text against one secret, for the HTTPS
driver's check against configured and earlier captured secrets) and T547b (`secrets_for_host_at`, so the driver
can walk every secret it holds for a host). The driver's check costs up to about 134 million byte comparisons
per answer at the caps; with the two to five secrets a host really has it is a few million. The designer states
the bound per host in 4.3 and what limits the number of secrets per host.

**Z3.** T534f is accepted: `mcpserve.pending` carries the same presence bits (its byte 34) for a parked call, for
the reason of Z1. It runs after T531b, since both produce Front's lock again. A part longer than 0 whose bit is
clear is refused by the reader (`mcpserve.serve` answers the bare 500 and counts it), as the designer states.

## AA. The runtime never destroys a byte it did not write

**AA1. Section 8.4b is accepted (task T514b).** Cutting a torn tail is the one destructive act of the runtime, and
it rests on a judgement that can be wrong (a replaced file header makes every COMMIT look stale; a damaged last
COMMIT looks like a tear). Before `rawfile_open` truncates, the bytes it is about to cut are appended, with a
48-byte head, to `<file>.cut` and synced; only then is the file truncated. If the side file cannot be written the
open fails with `RAWFILE_UNSAVED` / `EVHOST_UNSAVED`: nothing is cut, nothing is poisoned, the lock is released.
A crash at any point leaves every byte in the event file or in a whole side record. The operator reads and
removes the side file; the runtime and replay never read it. With no verifying COMMIT in the whole file and more
than one first group's worth after the header, the open is `CORRUPT` and cuts nothing.

**AA2. Full disk.** Both: `UNSAVED` stays the answer when the side file cannot be written, since other processes
can fill the disk whatever the host reserves; and the floor `F` of section 8.7 is raised by one saved cut (the
largest group plus the COMMIT plus the side record's head), so that after the host's own writes filled the disk
and tore a group, the next open can still save what it cuts. The designer gives the new formula and the demo's
new figures; the tests that pin the old ones change in T514b.

**AA3.** T521d (a system number in the bench's and the kit's configuration) is accepted.

## AB. What of an outside answer may be stored (found by the implementer of T538g)

The HTTPS driver's check as `host.md` 4.3 has it still lets bytes of a secret the driver holds into the stored
log. The owner's rule is that no secret is ever in an event, so each is ruled now, before the driver is built:

**AB1. The rule covers every byte the driver stores, not only declared plain fields.** Most calls have no capture
rules; their answer body is stored whole, and today's design searches it only for whole secret values, so a body
that echoes 30 bytes of a 40-byte token is stored. Ruled: everything of an answer that the driver would put into
an event or a blob (the body, and any header value it stores) is searched for a run of at least the minimum
shared with any secret held for that host. The naive search is too slow for a body; the designer specifies a
search linear in the body (every window of the minimum length of every held secret indexed once per host, each
window of the body looked up and every hit verified, so nothing is missed), with its memory and its bound.

**AB2. Encoded forms count.** What the driver itself sent derived from a secret (the base64 of a Basic
authorization, a percent-encoded value, an HMAC it computed is not a secret form) is searched for as well: the
filled template's secret spans, as sent, are added to what is searched.

**AB3. Escapes and case.** The search runs on the bytes as stored AND on the JSON-unescaped text of string
values (an escaped space or letter must not hide a run); a run of hex digits is compared without regard to case.

**AB4. On a hit** nothing of the answer is stored: the call's outcome is the refusal the designer names, with
only the fact and the lengths in the event, and the operator line names the host and never the bytes.

What stays open and is stated: secrets shorter than the minimum, and a secret returned in pieces each shorter
than the minimum.

## AC. The thirteenth pass of the host design

**AC1.** The index search of `host.md` 4.3 and 4.11 (task T538h) is accepted as the way rulings AB1 to AB3 are
met: every window a qualifying run must contain is an exact 64-bit key, looked up at every position of the
stored text as stored and JSON-unescaped, hex folded to lower case; the forms the driver sent are indexed with
the secrets; the index lives in the driver's memory and is wiped every turn.

**AC2. A refused answer's status and length are stored, its bytes never.** The length of an answer and its HTTP
status say nothing about a secret and are what an operator needs to find the call at the outside service. The
event of a `BAD_ANSWER` for a secret echo carries the status and the body length and no tail.

**AC3.** Accepted: T530c (a known blob store failure is answered at once through an `outcome` field of
`io.blob_stored`), the 120-second end of a stream left open, `blobs_window` with the runtime's function type, a
put naming the asker's `io.blob_stored` kind (task T548b). The runtime gains a limit of two blob windows per
handler call (T517c, for the runtime designer): a third read in one call is refused by the engine, never
answered with bytes of another blob.

**AC4.** The number of tick bindings of the Outside system differs between `host.md` 7.3 and the port design's
D23. The port designer settles it in the port design's next pass, which is due before phase 3 starts and must
also take in rulings T to AC.

**AC5.** T517c is accepted as the runtime designer specifies it: at most two blob windows per handler call
(`EVSTEP_BLOB_WINDOWS`); a third request returns nothing AND the step is refused with the new reason
`EV_REFUSED_BLOB_WINDOWS` (10); a window lasts until its handler call returns; the same check in replay and in
the bench kit. The runtime's lock gains the reason in its range line (`1 10`), which the growth check against the
previous tip will report: that one line is accepted. `host.md` 4.4 follows the runtime's text (the step is
refused, not only the read).

## AD. Folds (found by the implementer of T556)

**AD1. A fold never re-derives a decision that needs anything outside its own state part and the record's
payload.** `host.md` 3.4 had the fold of `declare.row` repeat the handler's decision, which needs the table's own
address (a fold has no view) and three state parts written by three folds in turn. Ruled as the host designer
now has it: the endpoint table is ONE selector with ONE fold, handler and fold run the same function on the same
part and record, and the table's own address is a field of the state filled from the instance's `initial`
object and checked against the plan by the system's wiring test. The sweep of every module (3.10) fixed the same
fault in `declare.rows` and `signin.check`; `outcall.queue` and the others are clean. Task T533d changes the
endpoints catalog header first; T556 resumes after it.

## AE. State follows what a module emitted (found by the implementer of T560)

**AE1. A conversation is opened and closed by folds of the module's own records, never by folds of its inputs.**
When a step is refused (some handler of the cascade broke its contract), its outputs are dropped but its input
is stored and folded. The outgoing call queue as `host.md` 3.8 has it closes a call in the fold of the INPUT
(`outcall.result`) and emits `outcall.done` in the handler: if a later handler of the same step is refused, the
done is lost and the call is closed, so the asker never gets an answer. A refused step is a defect, but after a
defect the system must still complete its conversations. Ruled: a module changes the state of a conversation
only in the fold of a record it emitted itself (the queue folds `outcall.done` to close the call, as the demo
desk folds `desk.answer`); the fold of an input may record only that the input was seen. After a refused step
the conversation is then exactly as before, and the module's deadline ends it. Together with AD1 this is the
whole rule for folds. The runtime designer states the refused-step semantics and the rule in 9.4 and 4.8, with
the test every waiting module must have (`a_refused_step_leaves_the_conversation_open`, on the kit); the host
designer fixes 3.8 (task T560b) and sweeps every module for the same fault, the endpoint table included (a
`declare.row` whose step is refused enters the table while its verdict is lost: decide what the declaring module
does then).

**AE2. Deadlines count seconds from ticks, not differences of wall-clock stamps.** As built, a wall clock set
back delays `LOST` and every hold by the size of the jump, a clock that stays behind a due time never fires it,
and a stamp near the end of the range blocks a service for good. A tick carries the seconds since the last one
(`1 + missed`); a deadline is a number of seconds left, counted down by ticks, so it is monotonic whatever the
wall clock does. The host designer rewrites the deadlines of 6.7 and of every module that has one this way
(times remain in records for people to read), and D18 loses "deadlines are times".

**AE3.** Ruling AC2 is narrowed: a refused answer's status is stored where the record has a field for it; its
length goes to the operator line only. No catalog change for it.

**AE4. The runtime keeps folding the input of a refused step.** The runtime designer's answer is accepted: "state
is the fold of every stored record" stays without exception; an input may carry a fact of its own (a sale, a
bank line), and under AE1 its fold changes no conversation. A routed input's refusal is routed back to the system
it came from.

**AE5. The demo desk follows AE1 and answers a refusal that is routed back (task T525c).** The desk decided a
duplicate from a bit that the fold of its INPUT set, so a retry after a refused step was answered as a duplicate
and no first answer ever came: the bit becomes `forwarded`, set by the fold of the desk's own `desk.waiting`. And
when tally refuses the step of a forwarded request, the refusal comes back to the kiosk: the desk handles the
routed `rt.step_refused` and answers outcome 6 ("other"), so the asker is answered (ruling T3). For the port:
every module that forwards a request to another system handles the routed refusal of that request and completes
the conversation; the test is `a_refusal_routed_back_is_answered`.

## AF. The fifteenth pass of the host design

**AF1. The age of the sign-in keys is counted by ticks too.** Ruling U3 kept today's rule (keys older than 86,400
seconds are not trusted) by comparing the wall clock with the store's fetch time. By AE2 that is a comparison of
wall-clock stamps: a clock set back keeps old keys trusted. Ruled as the host designer proposes: the key store
carries its age in seconds, set to 0 by the fetch and counted up by ticks; keys of an age of 86,400 or more, or of
unknown age, are not trusted. Follow-up for the merged `lib/edge/tokencheck` and the key store (the designer
numbers the task). A token's own `exp` and `nbf` are absolute times by their nature and are still compared with
the wall clock; an unsynced clock refuses, as today.

**AF2.** Confirmed: `call.unwrap` drops a malformed envelope and Front answers the client at its 100-second
deadline. A malformed envelope inside the system is a defect of Front, not a client error.

**AF3.** Accepted: T560b (the queue follows its own records and counts its deadlines in seconds left), T534g (the
sign-in pace and limiter state), and the changed rows of T550, T553, T554, T557, T559 and T566; `declare.rows`
sends a row again when no verdict comes in 60 seconds and the table answers it as accepted, unchanged.

**AE6. A forwarding module remembers its request by folding the request record itself.** To match a refusal that
is routed back with the request it belongs to, the desk folds its OWN emitted `counts.add`: that record's `seq` is
the `origin_seq` the refusal will carry, and its payload names the request. No arithmetic on a neighbouring
record's position. The runtime's strict wiring check refused a fold of a foreign kind that is not routed into the
system (finding 21) and a module handler of `rt.step_refused` (finding 13); task T516c changes both conditions,
and T525c follows it. For the port (runtime.md 4.8 item 12): every module that forwards a request to another
system uses this pattern.

## AG. Found by the implementer of T525c (the desk fix)

**AG1. T525c's paths grow by the seven merged test files the ruled change breaks.** Ruling AE1 moves the desk's
"taken" mark from the fold of its input `desk.ask` to the folds of its own records (`desk.waiting` marks
`forwarded`, `desk.answer` marks `answered`; open is forwarded and not answered). Seven merged test files read the
old field or opened a request through the ask's fold: `systems/demo_kiosk/desk/desk/tests/desk_conversation_test.c`,
`desk_output_test.c`, `desk_stored_test.c`, `desk_test.c`, `desk_edges_test.c`,
`systems/demo_kiosk/system/tests/kiosk_plan_test.c`, `apps/demo/exit/tests/demo_run_test.c` and
`apps/demo/exit/tests/exit_crash.c` (part of `exit_kit`). They join T525c's paths. A changed expectation is accepted
only where it follows from AE1 or from the larger book (`sent[256]`), and each is listed with old value, new value and
the reason; a test that opened a request by folding an ask opens it the way a host does now (the ask's step, or
the fold of the desk's own `desk.waiting`), so that it still proves what its name says. No test is deleted. A
2,120-byte book is not a local in a test (stack limit 512 bytes): tests keep it in static storage. `exit_kit` may
depend on `//systems/demo_kiosk/foreign` for the slot's kind. The row's sentences "its plan tests need no change"
and "two renamed tests" were wrong; the designer corrects 4.6 and the row at the next pass.

**AG2. `lib/io/posix_listen` may be edited by T567**, additively (`plis_wait_some`), as `lib/fmt/hmac` and
`lib/fmt/pct` were by T538c: the existing functions and their tests stay unchanged. D28's exception list gains it.

**AG3. Endpoint removal is deferred.** In this wave an endpoint row can be replaced, not removed; nothing today
removes one.

**AG4. A key store exactly 86,400 seconds old is not trusted.** Today trusts it for that one second; the new
rule fails closed by one second, which no client can notice. Recorded as a difference in `decisions.md`.

## AH. Revision 5 of the port design

**AH1. Data times stay times.** A comparison of a tick's time with data (an event's time, the local day, a pull
window) stays a wall-clock comparison, as AF1 keeps a token's `exp` and `nbf`. Only deadlines, holds, retries,
periods, give-ups and ages are counts of seconds (AE2). A clock set wrong then shows wrong data, as today, and never
stalls or ends a conversation.

**AH2. A parse walk remembers its records as a range of its own `seq` numbers**, accepted: the range comes from the
walk's own records (AE1, AE6), and a false match costs one repeated read of a read-only operation. A walk that
writes may not use it.

**AH3. Idle growth goes to the owner with the phase 3 numbers.** 15 tick bindings store about 78 MB a day on an
idle server (G10, every event is stored). The port design keeps them; the lead lists the figure in `decisions.md`
for the owner, measured in phase 3, with the option of fewer tick bindings (a system that needs ticks only while a
conversation is open could ask for them then).

**AH4.** The requests of `port.md` section 12 to the other designs go to the next runtime and host passes.

## AI. The review of the port design, revision 5 (`review-port-5.md`)

**AI1. Every finding of the review is accepted** unless the port designer shows, with the file and line of merged
code, that it is wrong; revision 6 answers each finding by number. Rounds 1 to 6 of phase 3 wait for revision 6 and
a short second review of the changed sections; T600a and T607a may start before it.

**AI2. The scope file is edited once by the lead before phase 3 starts**, with the lines revision 6 gives exactly:
the club application's systems and packages, `tools/convert`, `tools/bench`, `tools/lake` and `tools/loggen` under
the limits. The rule that only T562b and T563d edit `tools/evscopes.toml` holds for phase 2; in phase 3 the lead
edits it, at merge, with the lines a design gives.

**AI3. Package directory names are unique across an application** (the glue prefix is the directory name):
`people_ask`, `people_view`, `venue_people` and their like. A table is not a module: Front's tool table lives in
`systems/front/system`.

**AI4. Parity compares state, not only answers:** a case passes when the replies are byte-identical AND the state
each side folded is equal on every selector the port maps, after every case.

## AJ. The second review of the port design (`review-port-6.md`)

**AJ1. Phase 3 rounds 1 to 6 may start** on revision 6. The minors go into the briefs: T600b's paths include
`tools/parity/golden/`; T600e's key fixture also signs the odd tokens the identity cases need (an email that is
not an address, a token from a second key, the edge cases of `caller.c`), since its private key is discarded when
the task ends; `host.md` 5.3's path `people/view` reads `people_view`.

**AJ2. Phase 4 merges Front's table, the system declaration and its table rows as one batch** (T616b with T619a,
T650b with T650d, T676b with T676d): the lead merges the three branches together and verifies once, so the wiring
test never sees one without the others. No route is bound before it exists.

**AJ3. T606b's differential test `vendored_layouts_equal_old_headers` is deleted with the old modules it compares**
(T698b), as `lib/fmt/keyset`'s differential test is.

**AJ4.** D50's naming rule also covers names that meet across a module and a catalog entry word (`resv` and
`resv_change`, `d1.parse_next` beside `d1_parse`): the port designer adds them at the next pass; T600f's check
finds them.

## AK. Found by the implementer of T552 (HTTP routing)

**AK1. A refusal reason the module does not know, with a known time, answers a bare 500.** The edge writes only
reasons in the catalog's range, so the case is reachable only by a forged stored record (T1); failing closed with
an internal error tells a stranger nothing. Also accepted as built: an endpoint refusal whose row now matches
answers 404; a framing status the writer refuses answers 500; an unreadable table answers 404; the order of D21
equals today's.

## AL. Found by the implementer of T553 (MCP serving)

**AL1. At most 13 systems have tools.** A handler declares at most 16 emits, and the request handler of
`mcpserve.serve` needs three of its own (`pending`, `ask`, `send`), so it can address 13 systems; a tool of a
system numbered 14 to 16 gets today's internal-failure answer. The application has four systems; the limit is
stated in 3.5 and asserted by the application's wiring test (T564), not lifted.

**AL2. A refusal routed back is only ever delivered to the system it came from** (`evlink_routed` sends it to
the system its `origin_system` names), so a fold that cannot read its own system number need not check it.

**AL3. A resumed call goes out as caller 1 or 2, never 3**, because `mcpserve.pending` does not record log mode.
Log mode is for a first deployment only and production runs enforce; recorded as a difference for the host
designer, who either adds the presence of log mode to the record (an additive catalog change) or states the limit.

**AL4.** `evtest_kit_refold` fails after a preset of a state larger than 64 KiB (the journal readback caps an
entry): a follow-up of the bench for the runtime designer; tests build large state by folding records.

## AM. Found by the implementer of T554 (MCP replies)

**AM1. A module package inside a generic library is a generic module.** `host.md` places `mcpserve.reply` at
`lib/mod/mcpserve/reply` and `signin.fetch` at `lib/mod/signin/fetch`, while the border check (runtime.md 7.4)
gave `lib/mod/<L>/<sub>` no scope. The check now classes `lib/mod/<L>/<M>` (other than `catalog`) as a generic
module, held to every rule of `lib/mod/<L>`, its glue named after its last directory (`src/<M>_glue.c`); a package
one level deeper still has no scope. The last directory names stay unique across the application (D50, T600f).
The runtime designer writes it into 7.4.

**AM2. A module's tests may use the generic modules of `lib/mod`.** `host.md` 4.13 tests `signin.fetch` with
`outcall.queue` of the same subsystem; the border check refused the bench's dependency on `//lib/mod/outcall` and
`//lib/mod/signin`. `test_may_use` gains `lib/mod`: a test composing real modules proves more than a stand-in of
them, and product code is unchanged (a module still may not depend on another module). Edited by the lead.

## AN. Found by the implementer of T567 (the listener wait)

**AN1. An empty wait sleeps its timeout on the real seam.** The libc table's `s_wait` refused `n` 0 with
`EINVAL`, so `plis_wait_some` with nothing to watch failed (`PLIS_NET`) where 4.2 says it sleeps. `poll` with no
descriptors is a sleep; the check now refuses only a NULL list with a count above 0 or a count past the table. One
line of `lib/io/posix_listen/src/sys.c`, inside AG2's exception; test
`wait_some_with_nothing_to_watch_sleeps_the_timeout` on the real seam. Every merged test unchanged.

## AO. The seventeenth pass of the host design (the demo tool group, 5.6)

**AO1. The served sample is a second application** (`demo_served_application`, with its own tally declaration),
beside the merged `demo_application`, so phase 1's exit check runs unchanged on the first. Accepted as the
designer decided in section 12.

**AO2. An outlet nothing drives in a binary may be bound to an explicit drop** (`ROOT_DRIVER_DROP`, task T551b):
the kiosk's `desk.answer` in the served binary. The root still refuses an outlet bound to nothing; a drop binding is
named in the application's root bindings, every dropped record stays stored (every event is stored), and the drop is
counted on the operator line. No product application may bind a drop without a ruling naming the outlet.

**AO3.** T563a's paths grow, as AG1 allows, by the merged tests that pin the counts catalog's size
(`lib/rt/evcat` `evcat_catalog_test.c`, `apps/demo/app/demo_app.h` `DEMO_PLAN_KINDS` 15 to 25, and whatever else the
growth breaks): expectations change only by the counted growth, each listed.

## AP. The runtime design pass after the resume

**AP1. T522e (numbered glue files `src/<m>_glue_<n>.c`, finding `declaration-outside-glue`) and T558b (the fifteen
`call.unwrap` descriptors into checked glue) merge as one batch**, as AJ2: either alone leaves the tree failing the
check or the descriptors unchecked. Option (a) of the T558 note, as the designer chose: a tool change and a file move,
no merged contract reopened.

**AP2.** The symbols become `call_2_module` to `call_16_module`; `port.md` D48 and rows T650b, T676b are updated by
the port designer at the next pass.

**AP3.** AJ4's clash of a module name with a catalog entry word is left to the linker and the catalog tasks; T600f's
check as merged (two modules with one last directory name) is what D50 requires. No T522f.

**AP4.** T521e fixes the bench's large presets (a fix, not a limit). Kiosk's routed refusal start bound is 168 after
T525c, computed by 7.2's rule and pinned by no test: T521e's brief adds the test that pins it in `apps/demo/app`'s
plan tests if that stays within its paths, otherwise the next demo task does.

## AQ. Found by the implementer of T563a (the demo's ask module)

**AQ1. `counter_show` declares `DECLARE_READ_ONLY` alone (1), not 5.** The merged wire check of `lib/view/declare`
accepts 0, 1, 2, 4 and 6: idempotence is stated only for a tool that writes, a read-only tool being idempotent by
nature. Section 5.6's 5 was a defect of the design; the implementer's choice stands, pinned by a test that 5 fails
the check. Also accepted: the three own kinds are internal; a `call.asked` whose own fixed part is out of range is
dropped without an answer, as `call.unwrap` drops one (Front answers at its deadline, AF2).

## AR. Found by the implementer of T561 (the host simulator)

**AR1. `signin.fetch` writes the keys path of its `outcall.request` as a template of one `LITERAL` segment** (4.11
"Where": the path, the authorization value and the body of `outcall.request` are templates; a template of one
`LITERAL` is a plain value). As merged (T566) it writes the plain bytes `/cdn-cgi/access/certs`, so the HTTPS driver's
fill refuses it (`malformed`) and every key fetch ends `NO_SECRET` before any exchange. Task **T566b** fixes it in
`lib/mod/signin/fetch` only: the path part is the 4-byte `cred_segment` header (`CRED_LITERAL`, 0 operands, the text's
length) followed by the text, and `path_bytes` counts both; method and host stay plain. Tests:
`the_path_is_one_literal_template` (the bytes after method and host parse as exactly one `LITERAL` holding the keys
path) and `the_filled_path_is_the_keys_path` (filled by `lib/fmt/cred`'s fill, as the driver fills it, it gives
`/cdn-cgi/access/certs`); every merged test that pins the emitted size or bytes changes by exactly the 4 header bytes,
each listed. The merged tests did not catch it because no test of the module filled its path as the driver does.

**AR2. T561 merges as built; T561b adds what the fault blocked**: the key-fetch tests of host section 8 (a fetch
after every start, `NO_KEYS` until one succeeds, the storm cases, the fetch answered from a blob, a fixture token
signing a caller in) and the J1 test (two systems with a tool subsystem in slot 1), after T566b. T561's choices stand:
the keys fixture is `tools/parity/keys`; hostsim steps the root through its own start, turn and serve functions (a
stepped run writes a byte-identical event file to `root_run`, pinned); the scripted transport matches host and path;
quiet is 2,000 ms of simulated time with no driver work, held input or open client.

## AS. Found by the implementer of T605d (Front's declare table)

**AS1. The club's server row carries `service_email` `invoice-reader@service.invalid`**, today's reserved reader
address (`systems/club/root/app/src/access.c` `k_reader_email`; not a real address). Today's app refuses a person's
sign-in with that email in every phase ("Refused: this sign-in email is reserved for a service."), so the port does
too from phase 3 on; T605d left it NULL as the demo does. T605e sets it in `front_table`'s server row and adds
`the_server_row_reserves_the_reader_email`; T608a's people cases include one sign-in with that address. `service_name`
stays NULL until the port design names one.

## AT. Found by the implementer of T563d (the tally system the server runs)

**AT1. A declare table that a system's `initial` object names exports its row arrays.** `declare_state` holds its
`declare_table` by value and a system declaration is a static initializer, so it cannot copy an `extern const
declare_table` object (not a constant expression) nor name a `static` row array of another file. The rule, for every
such table (the demo's `counts_ask_table`, Front's tables of the demo and the club, every Venue, Money and Outside
table of phases 3 and 4): the table's package declares its row arrays `extern const` in its header with an enum of
their counts (for `counts_ask`: `extern const declare_tool counts_ask_rows[];` and `enum { COUNTS_ASK_TOOLS = 2 };`),
drops `static` from the arrays, and keeps its `declare_table` object, now built from the enum. The system's `initial`
builds its table from the arrays and counts (address constants), and the system's tests add
`the_initial_table_equals_<table>` comparing it field by field with the package's object, so they cannot drift. No
behaviour changes. A task whose system names such a table may make exactly that edit in the table's package (header
and table source, nothing else); T563d's paths grow by `systems/demo_tally/counts/counts_ask`.

## AU. Found by the implementer of T562b (the demo's Front system)

**AU1. Front does not declare `io.blob_stored` as an input** while none of its modules handles or folds it: strict
wiring refuses an input without a subscriber (finding 22). 7.1's input list is corrected so; an application binds
`io.blob_stored` to a system only where a module of that system subscribes. The same holds for the club's Front
(T605e).

**AU2. The demo Front's `step_bytes` is 2,097,152**, not 7.3's 1,048,576: the wiring check measures Front's
`clock.tick` cascade at 1,185,992 bytes against 7.3's prediction of 658,712. 7.3's figure for a Front with more target
systems is used. 7.3's step bounds and the demo's `D` and `P` are recomputed by the host designer at the next pass;
the checkpoint (port.md 4.9 M4) reports the measured bounds of Venue's and Front's steps, not the predicted ones.
T605e takes the club's Front bound from the wiring check the same way, the budget the next power of two above it.

**AU3.** 5.6's `counter_show` annotations `DECLARE_READ_ONLY | DECLARE_IDEMPOTENT` (5) are corrected by AQ1 to 1; the
demo's Front stand-in uses 1.

## AV. Found by the implementer of T561b (the host simulator's key-fetch tests)

**AV1. AU1 is withdrawn: every system that binds `outcall.request` to the HTTPS driver declares `io.blob_stored` as
an input, and `outcall.queue` subscribes to it.** When an answer is stored as a blob (over 65,400 bytes, or when the
request asks), the blob driver pushes `io.blob_stored` (source 1, driver) to the requesting system; a system without
that input refuses the push (`EVHOST_NOT_INPUT`) and the host stops (`EVHOST_NOT_OPEN`) during its start, before
`outcall.answered` arrives (T561b's probe, a 65,450-byte JWKS). The answer itself is complete without it
(`outcall.answered` carries `in_blob` and `blob_hash`), so the subscriber only tracks blobs, as host 3.x allows ("any
fold that tracks blobs"): task **T560c** adds to `lib/mod/outcall` a fold of `io.blob_stored` into a new selector
`outcall.blobs` (counts by outcome of the blobs of source 1 stored for its own system; stored values checked as T1,
counts saturating), with tests and the fuzz folding stored extremes; the demo's Front declares `io.blob_stored`
(`systems/demo_front/system`) and hostsim gains `a_keys_answer_stored_as_a_blob_reaches_the_demo_front`, removing
the known-limit line of its README. Plan sizes that grow by the fold and selector (`apps/demo/app`'s refs, step
bounds) change only by the counted growth, each listed (as AO3). The club's Front (T605e) and Outside declare it
the same way.

## AW. Found by the implementer of T565 (the phase 2 exit)

**AW1. The HTTPS driver writes its operator line through the root's `say`**, as every other operator line does, not
`write(STDERR_FILENO)` (`lib/drv/https/src/https_line.c`): the driver's config takes a line sink (context and
function, the root's `say` shape), the root passes its own, and a NULL sink writes nothing. Task **T550c**
(`lib/drv/https`, `lib/drv/root` where it builds the driver, `lib/sim/hostsim` one test): the line's text is unchanged;
tests `the_operator_line_goes_through_the_sink`, `a_null_sink_writes_nothing`, and in hostsim
`an_answer_refused_by_the_echo_check_is_said_once`.

**AW2. An application's template sizes its memory for the host and for a verification replay**, the larger of
`evhost`'s need and `evreplay_memory_bytes` (a replay holds two groups, the host one). As merged, `hostsim_replay`
returns `EVREPLAY_MEMORY` on `demo_served_host`. Task **T564b** (`apps/demo/app` `demo_served_host.c` and its tests;
`apps/demo/root/tests` may then use `hostsim_replay` instead of the kit's own buffer, and must if it is simpler):
test `the_template_memory_fits_a_replay`. The club's template (T605f) is sized the same way.

**AW3. The signin access line keeps its prefix `clubd:`**: the club's new binary is `clubd` (T605g) and today's
watchers read that prefix; in the demo binary it is cosmetic and accepted.

**AW4. Replay checks every state after every step**, so an hour of idle ticks replays in over 10 s (T565). This is
the checkpoint's replay figure (port.md 4.9, flag below 10,000 records a second): T609a measures it on the phase 3
file and the lead writes it with the other figures; no change before the measurement.

**AW5.** The served demo makes no request with capture rules or Basic authorization, so exit item 9's captured-
secret and Basic-form cases are covered by `lib/drv/https`'s own tests and first run end to end by Outside's
connectors in phase 4 (T677a–c), which the phase 4 exit lists.

## AX. The phase 2 exit review (`review-phase2.md`)

**AX1 (M1). `declare.rows` sends the endpoint rows, then the server row, first**, then tools, families and actions,
so `/mcp` goes out in the `rt.started` batch of every start and the root's endpoint check (7.2 step 6) never fails a
valid table for its pacing. Task **T557b** (`lib/mod/declare`; `lib/drv/root/tests` one test): tests
`endpoint_and_server_rows_go_in_the_first_batch` and, in the root, `a_table_of_sixty_rows_starts_on_a_new_file`.

**AX2 (M2). The socket's deadlines count only time in which it could act (D13), also while an input is held.** A
`READING` slot's request deadline is carried forward by the turn's elapsed time while `sock_reads_now` is false; the
110-second hold on a `WAITING` slot counts only time in which steps can run (not while free space is below `S`, when
no tick runs and `mcpserve`'s 100 seconds do not count either). Task **T549c** (`lib/drv/socket`; `apps/demo/root/tests`
`space_test.c`): `a_slot_mid_read_survives_a_held_input_longer_than_the_request_deadline`,
`a_waiting_slot_survives_low_space_longer_than_its_hold`, and the exit test with a client mid-read at the onset of
low space lasting 15 s, answered.

**AX3 (m1). The socket learns `request_seq` from `http.refused` too:** Front declares `http.refused` as an outlet
bound to the socket, as `http.received` is, so a refused Front step on it gets today's bare 500 (D26). In T549c's
paths: `lib/drv/socket`, both Fronts' outlet lists (`systems/demo_front/system`, `systems/front/system`) and the
demo's bindings (`apps/demo/app`), with the plan sizes that grow, each listed (AO3).

**AX4 (m2). A routed refusal of a `caller.ask` marks only calls still `MCPSERVE_PARKED`** on that ask; a resumed call
is not touched. Task **T553b** (`lib/mod/mcpserve`): `a_late_refusal_of_an_ask_leaves_a_resumed_call_alone`.

**AX5 (m3). A start clears `outcall.queue`'s service holds** (`hold_left_s` 0 at `rt.started`), as today, where the
back-off lives in memory and a restart fetches at once; D25's "a fetch after every start" holds. 3.8 is corrected.
Task **T560d** (`lib/mod/outcall`; `lib/sim/hostsim` tests): `a_start_clears_every_service_hold`, and in hostsim
`a_restart_during_a_retry_after_hold_fetches_at_once` and `a_crash_inside_the_key_fetch_ends_it_unknown_and_fetches_again`
(m8, the V1 case end to end).

**AX6 (m4).** D22 reads: a driver never drops an input, except an answer whose owner's deadline covers it (V1): the
blob driver's seventeenth pending `io.blob_stored` and the HTTPS driver's `AGAIN`/`BUSY` answer while another is held.

**AX7 (m5, m6).** The root prints the drop count on its exit line (`dropped <n>`, when not 0), and a failed push
reports its own `evhost_rc`, kept in the inlet (`drv_inlet.last_rc`), not `NOT_OPEN`. Task **T551c** (`lib/drv/root`,
`lib/drv/loop`): `the_exit_line_counts_dropped_deliveries`, `a_refused_push_reports_its_cause`.

**AX8 (m7). A slow-reading client can stall the host up to the 10-second send deadline per answer**, because the
socket waits for room inside the delivery. Today's server serves one connection at a time and stalls the same way,
so it is accepted for the port and listed for the owner and the host designer (a per-slot overflow or ending the
answer `SEND_FAILED` would remove it).

**AX9 (T549c's findings on AX2 and AX3).** AX2's reason is corrected: `mcpserve`'s 100 seconds DO count through low
space, since the held tick carries the missed seconds when space returns; pausing the socket's hold is what lets
that late answer reach the client. The hold pauses on the loop's low-space flag (set below the push mark `P`, where
every push fails as full and ticks are held too), not only below `S`, and covers `SENDING` slots as well as
`WAITING` ones (they share the hold). AX3's socket side is merged (T549c); the root's `wire_socket` accepting
`http.refused`, both Fronts' outlet and the demo's binding are task **T551d**.

## AY. Found by the implementer of T605b (Venue's system)

**AY1. Venue's `step_bytes` in phase 3 is 1,048,576**, the next power of two above its measured largest bound (a
routed `call.request_1`, 836,296 bytes, plus a refusal), by AU2, not 4.8's 4,194,304. Phase 4 measures again when
Venue's other subsystems and Outside's inputs are declared (T616b) and takes the power of two above that. The marks of
4.8 (`F`, `S`, `D`, `P`) are predictions: T605f computes them from the declared `step_bytes` of every system (Front
2,097,152, AU2; Venue 1,048,576) and pins the computed figures, listing each against 4.8's; T609a reports them at the
checkpoint. Venue's scratch is 266,240 bytes (its largest module's need; `reservations_view` 223,296).

## AZ. Found by the implementer of T605f (the club application)

**AZ1. The phase 3 club application declares placeholder systems `money` (2) and `outside` (3)**, each one idle
subsystem over `clock.tick` with a 4,096-byte step (the pattern of `front_rig.c`'s fillers), so Front is system 4 as
4.8 numbers it and its declaration says. The plan numbers systems by position: without them Front was 2, and the
addresses Front stores (`endpoints.own`, `declare.progress.own`, `outcall.blobs.system`) would name 2 in phase 3 files
and 4 in phase 4, so phase 3 files would not replay after the port. Phase 4 replaces each placeholder with the real
system at the same number (T610 onwards); a placeholder never holds state, so nothing in a phase 3 file depends on it.
The marks and the template memory T605f pins are recomputed with the placeholders. T605f's second finding — strict
wiring does not report a missing route 2 (`caller.ask`), 5 or 6 (`declare.row`), pinned by
`each_removed_route_gives_its_finding` — is listed for the runtime designer in decisions; it does not block phase 3,
since the club application's own test asserts every route is present.

## BA. Found by the implementer of T607b (the new dump)

**BA1. In phase 3 a seed is converted without the old records of systems not yet ported, dropped by an exact list
outside `tools/convert`.** The phase 3 seed (`parity_old seed`, T600b) begins with a notify record (kind `0x0B40`,
"Unmatched money 2025-05", raised by the old month check at import), and the Venue mapping (T606b) rightly stops on a
kind it does not map (`CONVERT_UNMAPPED`); the converter never drops a record. Phase 3 compares only Venue's people
and reservations (6.1, 7.3), and no people or reservations reply reads notify state. So the phase 3 harnesses (T607b's
tests, T600c's seed conversion) drop, before converting, exactly the old records whose kinds are in a fixed list,
today `0x0B40` alone, and refuse any other unmapped kind. Each harness tests that the list drops that record and
that a record of any other unmapped kind still stops the conversion. Phase 4 removes the list when Front's mapping
(T635a, notify) merges; until then no converted file of a seed is kept as data.

## BB. Found by the implementers of T608a and T608b (the parity cases)

**BB1. Coverage of an old tool test by string (6.2) is met in either of two places.** Either the new test of the same
name in the `ask` or view package asserts the string (D24), or a parity case block named after the old test (a
`# <suite>/<old test name>` marker, T608a's form) has the string, with ids written `#` where the signing-in caller
shifts them, in a reply that both runners give equal (the golden reply). The second proves the new code gives the old
text end to end. A name is settled by one of the two, or by a note `unreachable` (the old test calls the tool function
directly or needs a state the new runtime cannot reach, with the reason) in the case block and a line in
`parity.md`. The coverage check reports, per old name, which of the three settles it.

**BB2. The parity cases are Buck tests, so every later merge reruns them.** The old and new sides cannot link into
one program, so each family keeps the old side's output as committed golden bundles (transcripts and dumps per case):
`<family>_old_<group>_test` links the old runner and dump, regenerates each bundle and compares it byte for byte;
`<family>_new_<group>_test` links the new runner and dump, runs the same cases and compares with the bundles through
`casecmp_run` and the family's accepted entries (T608a's form). A shell driver may stay as a convenience; it is not
the proof. `tools/parity/accepted/` gets a `BUCK` that exports each family's file (T608b adds it); a family's new
tests read its own file, so an entry added later reaches them.

## BC. Found by the implementers of T670a and T630a (phase 4 catalogs)

**BC1. `notify.rejected` answers a raise only; a refused mark-done or put-note is Front's own internal
`notify.refused`.** One entry for both would route every refused mark-done to every raising system, stored there as a
RECEIVED copy, and each raiser's fold would have to tell the two apart to keep its raised set right (D13). So
`notify.rejected` (external, routed to the raiser) carries the notification, kind, reason and subject of a refused
raise and no request field; `notify.refused` (internal) carries the notification, request (1 mark-done, 2 put-note)
and reason, and the caller gets its reply through the call as every other family's refusal. The converter (T635a)
maps an old `rejected` by its command: a raise's to `notify.rejected` with its delivery, the others to
`notify.refused`. An already raised pair is answered `notify.opened` again (T631a), so the raiser does not raise it
again every tick.

**BC2. Connector catalog records may carry more than 4.7's field lists where a fold of the module's own record alone
must rebuild the conversation (AE1)**, as T670a's `parse_next` carries the call, operation, argument and done. Each
added field is named in the catalog's README with the module that reads it. T670b–d follow T670a's form.

## BD. Found by the implementer of T611b (calendar_ask)

**BD1. `calendar.answered` gets the outcome `CALENDAR_OUTCOME_FOUND_RANGE` (6)**: `find_events` with `from_date` and
`to_date` answers 6, with `date` answers `FOUND` (2), even when the range is one night, because the old tool printed
"on the nights X to X" for the one and "on the night of X" for the other. The lock's `outcome` range widens from
1..5 to 1..6 (a widening, decision 23); no field is added. T611b makes the change in the calendar catalog (T601a's
package, allowed for this task) with a test that each form gives its outcome; `calendar_view` (T611c) prints by it.

## BE. Found by the implementer of T616a (Venue's foreign catalog, Money and Front entries)

**BE1. Until a system is ported, the club application declares the catalogs other systems list as foreign, as
catalog-only subsystems (no module, no instance, no state), so `evwire`'s `owned_elsewhere` holds.** A foreign
entry must be listed by another system's own catalog (`EVWIRE_FOREIGN`, `lib/rt/evwire/src/evwire_catalogs.c`
`foreign_owned`). Venue's foreign catalog lists Money's `money.sales_night_figures` and `books.fiscal_device_set` and
Front's `notify.raise`, `notify.opened`, `notify.rejected`; port.md's app chain wires Venue (T616c) before Money
(T650c) and Front's notify (T634c), so without this no order of merges passes. So: AZ1's `money` placeholder gains the
subsystems `money` (catalog `money.money`) and `books` (catalog `money.books`); Front's system gains a catalog-only
`notify` subsystem (catalog `front.notify`) until T634b gives it modules and instances; Outside's placeholder gains
catalog-only subsystems the same way when a foreign catalog first lists one of its entries. T616a makes the change
(its paths grow by `apps/club/app` and `systems/front/system` for it), with a test that the plan keeps Front at 4 and
the placeholders hold no state and take no input. If the wiring check refuses a catalog-only subsystem (for example
`EVWIRE_NO_SUBSCRIBER` on its inputs), the implementer stops and reports the finding. T616b/T616c, T634b/T634c and
T650b/T650c replace the catalog-only subsystems with the real ones; Money's and Outside's foreign catalogs (T650a,
T676a) are not in the application until their systems are, so they need nothing.

## BF. Found by the implementer of T615a (feedback requests)

**BF1. A module whose old state held a fixed slot per text keeps the old counts but holds its texts in a bounded
pool**, because the runtime digests every state object around every call (AW4) and a state of megabytes can be
neither fuzzed nor replayed at a usable speed. `requests` keeps 1,024 requests, 4,096 comments and 4,096 changes and
the old text limits, with two 256 KiB pools (bodies and comments; state 1.1 MB, the old 9 MB). A text that does not
fit is refused `FULL`, `COMMENTS_FULL` or, for an edit, `CHANGES_FULL`, where the old module refused only at its
counts. This is an accepted difference of kind "capacity" (T618d lists any case that meets it as an exact entry),
the converter (T617a) stops with the kind and the sizes if a log's texts do not fit, and the owner row gives the
figures. Other modules with per-text slots (shifts notes, ledger texts, invoices texts, books texts) follow this
rule and state their pools and the old capacity in their READMEs.

**BF2. A raw event file replays only on the application that wrote it.** T609a's committed fixture
(`tools/bench/phase3/tests/data/small.raw`) stopped replaying when T616a (BE1) changed the money placeholder's
subsystems; the lead regenerated it (6b283ea). A task that commits a raw file written by `apps/club/app` names the
command that writes it in its README, and a task that changes `apps/club/app` or a system's subsystems regenerates
every committed raw file and its pinned sizes in the same change (`git grep -l` for `.raw` under `tools/` and
`apps/`). This is not a production matter: today's log is converted once by the final application (7.1).

## BG. Found by the implementer of T672a (icash_sync)

**BG1. Listed receipt ids reach `icash_sync` through two own records of `outside.icash`.** The old `icash.listed`
(16 receipt ids per chunk of a COMPLETED or OPEN listing) and `icash.queued` have no record in revision 6's
`outside.icash`, so the detail queue, `icash_needs_fetch`, the RECEIPT pick, the detail budget and the head-attempt
rule had no input. Ruled: `outside.icash` grows (appended after its last entry; nothing moves) by
`icash.listed {listing, ids[16], count}`, emitted by `icash_parse_receipts` (T672d) for each chunk of a listing walk
slice, and `icash.queued {ids[16], count}`, emitted by `icash_sync`'s handler of `icash.listed`, which decides from
its own state and `outside.money` which ids need a fetch; the fold of `icash.queued` fills the queue (AE1: the
queue changes only in the fold of the module's own record). Both are internal. The walk's refusal rules of 4.7
cover a refused `icash.listed` slice (the walk stays at its offset; the slice is emitted again).

**BG2. The POS's refusal text reaches the result fact through `icash.refusal_text`.** `pos.change_refused` and
`pos.category_refused` carry a 64-byte reason (the POS's error message cut to 64 bytes, or "the POS made a new
category instead of changing this one"), which only the module that reads the inline answer sees. Ruled:
`outside.icash` grows by `icash.refusal_text {call, reason[64]}`, emitted by the parse module that reads the answer,
in the same step and before its `outcall.result`. By runtime rule 1 (breadth first: a record emitted earlier is
folded before a later record's handlers run) it is folded before `icash_sync` handles the `outcall.done` of that
call. `icash_sync` folds it into the reason slot of its open call (an input that carries a fact, AE4; it opens and
closes nothing), and its handler of the `outcall.done` puts the reason into the refusal fact; an absent reason is
empty. `icash_sync` keeps emitting the four result facts and answering their routed refusals (D40).

**BG3. Who parses the inline answers.** Section 11 names no task for them. `icash_parse_menu` (T672c) reads the
inline answers of login, `ADD`, `UPDATE`, `GROUP_ADD` and `GROUP_UPDATE` (emitting their `outcall.result` and, for a
refusal, `icash.refusal_text`); `icash_parse_receipts` (T672d) reads `RECEIPT` and the `COMPLETED`, `OPEN` and
`DELETED` listings. T672a adds the three entries of BG1 and BG2 to `systems/outside/icash/catalog/` (H4); T672c and
T672d emit them. The old `icash.counts` and `icash.sync_requested` are replaced by the copies and `sync.run_wanted`.

## BH. Found by the implementer of T672c (icash_parse_menu)

**BH1. A walk's later slices run in the step of an own `<sub>.parse_slice`, not in the tick's.** D25 and 4.7 run the
first slice in the `outcall.answered` step and each later one in a `clock.tick` step. The engine opens a blob
window only for a hash named in the payload of the record being handled (ruling A6, `evstep_blob.c`), and a tick
names none, so every later slice would read `NULL` and end the walk as a failed read. Ruled: each connector catalog
(`outside.icash`, `outside.d1`, `outside.viva`) grows by one internal entry `<sub>.parse_slice {go_seq, hash,
offset, rows, phase}`, appended after its last entry. The parse module's `clock.tick` handler emits it for its open
walk (from the state its `parse_next` fold keeps); the same module handles `<sub>.parse_slice` in the same cascade
(the payload names the hash, so the window opens), reads one window and emits the slice's puts and `parse_next`, or
the walk's `outcall.result`. Nobody handles `parse_next`; the graph is tick → `parse_slice` → {puts, `parse_next`,
`outcall.result`}, no cycle. The first slice stays in the `outcall.answered` step. One slice per tick, so 4.7's
bound and its tests stand; a refused `parse_slice` step leaves the walk at its offset and the next tick emits the
slice again. Where two parse modules share a subsystem (icash), each handles only the slices of its own walk
(`go_seq` of a walk it opened) and ignores the rest. The catalog entry is added by the first parse task of each
connector (H4): T672c for icash, T673c for d1, T674c for viva.

**BH2. A parse module learns its calls from `outcall.go`.** `outcall.answered` carries only `go_seq`. The parse
module folds `outcall.go` of its subsystem into a small table `go_seq → {call, operation, argument}` for the
operations it parses (recording an input, AE1/AE4; it opens no conversation), and claims an `outcall.answered` only
when its `go_seq` is in that table. The login is a call of its own (build table entry 0), so its operation names
it; no field heuristic. Each `go_seq` is claimed by exactly one module: BG3's split for icash; `d1_parse` and
`viva_parse` claim every operation of their connector that returns an answer to parse.

## BI. The owner on time (2026-12-05), after `perf.md` and `perf-ticks.md`

The owner's words: "the wake me after X time should be an event posted and some system module executes the wake
event and only that module touches real clock over an interface that is mocked for simulations and tests. The 10
minute tick is a private case of the above the modules should request the next wake on each tick as to their
internal logic."

**BI1. A wake is an event; one driver executes it.** A module that needs time posts `clock.wake {after_s}`. One
driver, the clock driver, takes the wakes and answers each with a `clock.tick`. Nothing else produces a tick. This
replaces ruling G10 ("a clock event is stored every second in each system that asks for it") and AH3.

**BI2. Only the clock driver reads the real clock,** through a port that simulations and tests replace
(`ports_clock_t`, `ports_wall_t`, `lib/sim/simclock` today). The design names every other reader of a clock port in
the product (the loop's tick part, the host's time stamp on driver inputs, the socket's and the HTTPS driver's
deadlines, the TLS stream) and says for each whether it moves behind the clock driver or why it may stay; the lead
rules on that list before code changes.

**BI3. There is no built-in schedule.** No heartbeat, no first-turn tick and no retry tick is a rule of the driver.
Each is a wake some module posts by its own logic: a module that wants a periodic tick posts its next wake in every
tick step; a module that needs time after a start posts a wake in its `rt.started` step; a module whose tick step
was refused posts a wake in its `rt.step_refused` step. A module that posts no wake gets no tick.

**BI4. What the design must then prove,** since nothing bounds a forgotten wake any more: for every module that
waits on time, that a wait can never be open without a wake pending for it (stated as an invariant over its state
and checked in its tests and fuzz, not only by the dense-against-sparse comparison); and for the application, what
a reader of the log sees on an idle day and which module, if any, posts a periodic wake so the log shows the server
was alive.

## BJ. The lead on the review of the tick design (`review-perf-ticks.md`, R507), under BI

The review rejects `perf-ticks.md` as written: its proof leaned on the heartbeat, the first-turn tick and the retry
tick, which BI3 removes. Revision 2 of the design follows these rulings; where one refines the owner's words it
says so and is listed for him in `decisions.md`.

**BJ1 (review B1). A wake is answered only by a tick whose step was accepted.** When the step of a tick is refused,
the wakes that asked for it are still pending and the clock driver delivers the tick again at the next second. This
is delivery, not a schedule: the driver learns the refusal as the socket learns a refused request (AX3), and it adds
no tick nobody asked for. The same for the start step: the design says how a refused `rt.started` step leaves no
module without its wake (BJ3) or names what stops the server. Refines BI3's third sentence, which no module can
meet (a module handles only refusals routed back to it, `runtime.md` section 9.4).

**BJ2 (review B2). A wait opened from another subsystem or system gets its wake in the receiving module.** The
design proposes how (`sync.run_wanted`, `signin.fetch_now`, `outcall.want`, `pull_again`, routed refusals), with
the exception to D20/D36 stated exactly, and compares it with a wake that names a target subsystem. AE1 is restated
with these cases, and the inventory lists every opening path of every module, not only its tick handler.

**BJ3 (review B3). Every module that can hold a wait across a restart posts its wake in its `rt.started` step,**
computed by the function its start fold applies (host D18). The clock driver ignores a wake delivered again
(`again` true) and holds no wake over a restart.

**BJ4 (review M1, M6). The log shows that every wake was answered.** The tick carries the driver's second and the
wake the second it counts from, or the tick names the wake it answers; the design chooses and compares with a wait
that ends on the tick of its own wake (no count-down, no synchronising tick one second after every request: the
cost of that tick in groups and syncs per call is stated). A check over a log, failing closed in tests, proves
every wake answered at or before its second, or superseded by a later wake of the same binding. A change to the
merged `clock.tick` entry needs the form of rulings Z1 to Z3 (a reserved field given a meaning).

**BJ5 (review M3, m4, m5). Every count or age set outside a tick step has a `fresh` mark;** the wake exception of a
handler rests on the folded pending wake, not on `fresh`; the function that gives a module's next wake takes the
tick's seconds.

**BJ6 (review M4). While the wall clock is unknown a module that waits on a data time posts a wake of 60 s; a
data-time wake is at most 3,600 s.**

**BJ7 (review M5). The invariant is state.** Every module folds its own wakes; "every open wait has a pending wake
at or before its end" is checked after every step by the bench kit and in every module's fuzz. In addition: a fuzz
of the whole application under `hostsim`, dense against wake-driven time, with delivery delay, refused steps,
restarts and an unknown wall clock; and a stored count of socket holds that timed out on a call `mcpserve` still
held, which fails parity, bench and the exit checks when it is not zero.

**BJ8 (review M5 iv, BI4). The periodic wake is a module.** A small generic module posts 600 s in each of its tick
steps; an application instantiates it in every subsystem that binds the clock. It is the liveness record of the log
and a ceiling on a forgotten wake that tests did not find. No test may pass because of it: the invariant of BJ7 is
checked without it.

**BJ9 (review M7). Order.** Modules post wakes while ticks are still dense and the invariant is tested on dense
ticks; then one switch per application; the demo and the club application switch in the same change because they
share the library modules. The design lists every merged test and committed raw file that changes, starting from
the review's list.

**BJ10 (review m1, m2, m3, m6). The driver:** no tick while its clock has not advanced past the binding's last
tick; a held tick counts every elapsed second once; wakes due in one second give one tick per binding;
`clock.wake` carries no range, the driver saturates.

**Open for the owner (BI2):** whether the host's time stamp on driver inputs and the drivers' own I/O deadlines
(socket hold, HTTPS start-by, TLS) may keep reading the same replaceable clock port, with module-visible time
coming only from the clock driver; the design lists every reader either way.

## BK. The lead on revision 2 of the tick design and its second review (`review-perf-ticks-2.md`)

Revision 2 chose mechanism W: a wait ends on the tick that names its own wake. The second review rejects it as
written: answers of a refused tick can be lost for good (N-B1), a client that resets connections can fill the
driver's table and stop the server (N-B2), and seven merged, fuzzed modules and 53 test files would be rewritten
(N-M6).

**BK1. Mechanism K is taken, not W.** Deadlines stay seconds counted by ticks (AE2, D39, host D18 stand); folds
keep their arithmetic. A module posts `clock.wake {after_s, from_s}` and, in every tick step, its next wake from
its own state: the owner's words, "the modules should request the next wake on each tick as to their internal
logic". The tick carries `missed` and the driver's second `at_s` (the reserved field given a meaning, in the form
of Z1 to Z3). The clock driver keeps one due second per binding and nothing else: its state cannot grow, there is
no table to fill, no cancel, no key that names a wait. A wake whose wait has closed costs at most one tick that
finds nothing to do. Reasons: K changes no merged fold; W buys two syncs per isolated call at the price of a new
class of defect (a forgotten cancel) whose failure is a stopped server, and reliability comes first.

**BK2. The synchronising tick is accepted.** A step that opens a wait between ticks posts a wake of 1 (the wait is
`fresh` and starts counting at that tick). Cost, stated in the design: one tick, one wake and one group per second
in which some request opened a wait; under load it is shared by every call of that second. The access-line limiter
keeps today's window (review N-M5); no narrowing.

**BK3. After any step a system stores as refused, the clock driver ticks every binding of that system at the next
second,** and again each second until a tick step of the binding is accepted or the host's refusal limit stops the
server with its line (reviews B1, N-B1, N-M3). The driver needs no knowledge of which step was refused or what it
would have posted; every tick handler posts its wake from state. The start step is not a special case. This
replaces BJ1 and is the one place where a tick comes that no accepted step asked for; it is listed for the owner
as a refinement of BI3.

**BK4. Standing from BJ:** BJ2 (the receiving module posts the wake; the exception for `sync.run_wanted` is
written into evwire finding 10, host D36 and port D42; `signin.fetch_now` needs none, as the design found), BJ3
(`rt.started` duties; start folds clear any stored `at_s` and a wake of a start step has `from_s` 0, review N-m3),
BJ5 (`fresh` on every count or age set outside a tick step), BJ6, BJ8 (`clock.keep`), BJ9, BJ10. `declare` posts
one wake for its least row wait and a wake of 1 while rows are owed.

**BK5. The proofs (replaces BJ4 and BJ7).** (a) Per module, over state: the module folds its own wakes into the
seconds until its pending wake; after every step, "a running count or a continuation implies a pending wake at or
before it", checked by the bench kit and each module's fuzz. (b) Whole application under `hostsim`, after every
host step: for every binding, the clock driver's due second is at or before the least pending wake of its modules;
and the dense-against-wake-driven comparison with delivery delay, refused steps, restarts, a client that resets
and an unknown wall clock. (c) Over a log (`tools/clockcheck`): every wake is followed by a tick of its binding
with `at_s` at or before `from_s + after_s` (the second of delivery when `from_s` is 0, bounded by the next tick),
or by a restart. (d) The stored count of socket holds that timed out on a call `mcpserve` still held.

**BK6. The driver is `lib/drv/clock`,** a driver of its own beside the socket, the blob store and the HTTPS
driver; the loop keeps no tick schedule. Reading of BI2 proposed to the owner (review N-m1): monotonic time reaches
modules only through the clock driver's ticks; wall time only through the host's stamp and the edge's reading at
receipt; the drivers' I/O deadlines keep reading the same replaceable port.

## BL. The lead on revision 3 of the tick design (`perf-ticks.md`, P704f)

Revision 3 follows BK (count-downs stay, one due second per binding, no table) and shows five places where BK as
written is wrong. Each was checked against its sequence.

**BL1. Revision 3 is the design of T2,** subject to its third review and to the owner's answers below. Its rules D1
to D6 (driver) and M1 to M8 (modules) are binding for tasks P720 onward.

**BL2. BK2 corrected (design 12.1): a step after which any `fresh` mark is held posts a wake of 1, tick steps
included.** `outcall`'s fold of `go` marks the slot `fresh` in a tick step; a wake of its count would let the
answering tick clear the mark without counting, and the call would be declared lost 20 s late. No merged fold
changes.

**BL3. BK5 corrected (design 12.2 to 12.4).** (a) The per-module predicate is not checked between a stored refusal
of the system and the binding's next accepted tick step; that gap is covered by D5 and checked in (b). (b) A tick
that is pushed or held and not yet stepped counts as cover for its binding. (c) See BL7 for held ticks. Added by the lead:
where `clockcheck` skips L3 (stamps unusable), a wake with `from_s` 0 must still be followed by a tick of its
binding before the next restart; the skip is never silent and fails the parity runner, the benches and the exit
checks, which control their clocks. A forward step of the wall clock is a stated limit of L3 on production logs
(third review R3-m5).

**BL4. The cost is accepted and stated.** An isolated call stores more than today (2,794 bytes and 12.5 syncs
against 2,154 and 8.5: the synchronising tick and the limiter's window tick, each one group); under load the
addition is shared by every call of the second. An idle day falls from 76.0 MB and 172,800 syncs to 2.19 MB and
14,956. The change saves syncs up to about 39,000 isolated calls a day and bytes up to about 115,000. The
per-call figures are lowered by P703, P705 and the later proposals, measured after P747; `perf.md`'s target of an
idle day at or below 2 MB is met without `clock.keep` (1.54 MB) and missed by 0.19 MB with it.

**BL5. Order.** The tasks that change no module's behaviour (catalog, driver in `dense` mode, loop, root,
`hostsim`, evwire, the kit's hook, `clockcheck`, `clock.keep`) start once the design holds BL6 to BL11. The module
tasks start when the owner has seen the design. The task that produces the 17 locks again merges at a moment when
no porting task with a catalog that lists `clock` is open, or the lead produces that task's lock again at its
merge. Porting tasks in flight get the design's paragraph 13.

Rulings on the third review (`review-perf-ticks-3.md`: accept with changes, no blocker, figures recomputed):

**BL6. D5 takes every refusal stored in the system (R3-M1):** every kind-0 outlet of S whose head has a cause, so
the refused step of a routed input ticks its system too. A refusal delivered with `again` is ignored, as wakes are
(R3-m8). `clockcheck` L6 follows.

**BL7. Held ticks (R3-M4, R3-m1; this withdraws the lead's acceptance of D4).** While a tick of a binding is held,
none is decided for it and its due keeps its value. A held tick absorbs the seconds of its hold when it is pushed,
as W6 does today (`at_s` and `missed` of the second it is pushed), so no wait opened during a hold ends early: a
wait may end late by a hold, never early. So that the log still shows the second a tick was asked for, the tick
carries it beside `at_s` (the design gives the field and its cost); `clockcheck` L4 compares that second with the
wake's due and reports the hold; L6 excuses a hold it can see.

**BL8. Every task leaves the tree green (R3-M2).** A task that makes a module post wakes also changes, in the same
branch, every merged file its change moves: the idle test (wakes counted apart), a raw fixture regenerated by its
tool (BF2), pinned plan counts and state sizes, golden dumps. The wake outlets, `clock.keep` and the applications'
bindings to the clock driver are wired in the dense phase, before the first module posts; nothing waits for the
switch but the removal of `dense`. Tasks that move the same shared files form one chain; the design says which
tasks may run side by side.

**BL9. `need_s` mirrors its handler's gates (R3-M3):** it is the seconds until the handler would next act, a
function of the state, the module's reads and whether the step's time is known. An operation in flight gives its
give-up count; no configuration gives none; unknown time gives 60; a parked call gives 1 only when its person is
known. Every record that lifts a gate is an opening path of the inventory. Every module's fuzz asserts that a tick
answering a need of 1 emits something or changes state.

**BL10. The key age keeps its overcount (R3-m2):** no `fresh` mark on `signin`'s key age, an exception to BJ5; AF1
errs to distrust, at most one second early. `signin.fetch` gains its three marks.

**BL11. Smaller points, all taken:** a non-tick step posts a wake only when its need fell below its pending wake,
and then posts 1; the start step and data-time wakes are the exceptions, and the kit asserts it (R3-m3). The
predicate's exception after a refusal covers only modules whose state has not changed since that refusal (R3-m4).
5.1 names real fields (R3-m6); each task row names the state it adds (R3-m7). The client that resets in the
whole-application fuzz is `hostsim`'s socket fixture.

**Open for the owner.** (1) BK3: after any stored refusal the driver ticks the system's bindings each second until
a tick step is accepted or the refusal limit stops the server; the one tick no accepted step asked for. (2) BK6's
reading of BI2: I/O deadlines of the socket, HTTPS and TLS code keep reading the replaceable clock port. (3)
`clock.keep` in every subsystem: a ceiling on silence that no test may lean on, 0.64 MB and 768 syncs of the idle
day; without it a forgotten wake is a wait that never ends, found only by `clockcheck` and the held-timeout count.

## BM. The lead on revision 4 of the tick design (`perf-ticks.md`, P704g)

Revision 4 holds BL6 to BL11 and is the design the tasks P720 to P751 are written from.

**BM1. A gate lifted by a record of another subsystem is an opening path too (design 12.2).** A module whose
`need_s` depends on a read of another subsystem's selector (the calendar for `shifts`; Venue's and Money's shared
facts for the watchers; `outside_venue` for `d1_sync`'s push) binds a handler to each record kind that changes
that read, and the handler's only emit is its own subsystem's `clock.wake` of 1 (M9's form: nothing when its
pending wake is already 1). This is BK4's exception to evwire finding 10, host D36 and port D42, used wherever it
is needed; the wiring check accepts a handler bound across subsystems exactly when `clock.wake` of its own
subsystem is its only emit, and each module's README lists the kinds. Bounds of an hour on a freeze or a day rule
are not accepted as tolerances. The whole-application check of 5.2 evaluates every module's `need_s` with its
current reads after every host step, so a kind left out fails there.

**BM2. BL10's bound corrected (design 12.1):** the key age may be overcounted by the time an outside call was in
flight, at most its lost count (35 s), not one second. It errs to distrust; the choice stands.

**BM3. Figures with the 16-byte tick (BL7's field `asked_s`):** an isolated call 2,810 bytes and 12.5 syncs; an
idle day 2.52 MB and 16,932 syncs (1.81 MB without `clock.keep`); an hour with one connector down about 6 KB and
40 syncs. BL4's reasoning stands.

**BM4. Start.** P720 to P731 change no module's behaviour and run in the performance lane after P702, one at a
time, P722 and P726 first (they depend on nothing and touch no catalog); P720 merges with the lead producing again
the lock of any catalog a porting task changed meanwhile. P732 and later wait for the owner.

## BN. The lead on the batch "Venue's five subsystems and Front's notify" (T619a, T616b, T634b, T616c, T634c)

**BN1. The `money` placeholder may hold stub instances until T650c.** The strict check wants a route for each of
Money's two facts Venue folds (`EVWIRE_CROSS_WITHOUT_LINK`), and the plan wants every route fed
(`EVPLAN_ROUTE_UNFED`). So each of the placeholder's two subsystems holds one stateless instance, declared in
`apps/club/app/club_placeholders.c`, whose `rt.started` handler declares the routed kind as an emit and emits
nothing. No record can travel on those routes; the placeholder still holds no state and takes no input (pinned).
This refines BE1 ("catalog-only") and AJ2 ("no route before it exists") for this one case; T650b and T650c delete
the stubs with the placeholder. The notifications side needed no stub: T634b and T634c joined the batch, so Front's
real `notify` consumes Venue's raises.

**BN2. Front serves no partial tool list.** `declare.rows` sends 8 rows a step, a step a tick, so for seconds after
a start `tools/list` is incomplete (staff has 17 tools; Front's own table is longer). Until the declarations are
complete, a request to `/mcp` is answered 503 with `Retry-After: 1`, in D21's place for an unknown clock; nothing
is admitted or routed. Completeness is a fact read from state. Task T605g builds it and restores the byte-equality
of two `tools/list` answers in the people identity check, which the batch had to weaken to equal tool names, and
removes the waits the batch added before a `tools/list` comparison. The old server's list was static; this is the
new code's equivalent of never answering a wrong list.

**BN3. A step reserves its system's whole `step_bytes`, so the group cut defeats grouping** (found by the batch's
`perf_drive`). With `group_bytes` the largest `step_bytes` (port 4.8), a group holds exactly one Venue step: syncs
at start rose from 42 to 152 and for one second of ticks from 6 to 78 against the application before the batch.
The application's sizes stay as port 4.8 gives them; `perf_drive`'s comparison of calls together against calls
alone runs at 8 MiB until this is fixed. The fix is the performance lane's, as P714, before the other group
changes: the host reserves the bound of the step's own start kind (the plan has it per kind; a Venue tick is
283,504 bytes, not 4,194,304) instead of the system's `step_bytes`, so that the ticks of a second and the steps of
a call share groups again. Its proof: the bound check that guards a step is unchanged; no step can write past its
reservation; crash points; replay `SAME`; the sync counts above back at or below their old values. The tick
design's idle figures assumed shared groups and are recounted after P714.

**BN4. The dump tool does not compare seven new selectors yet.** `front.people` and six of Venue's are classed
"compared" or "derived" as port 7.3 says, but their printers are T617c's and T635c's; until those merge, dump
comparisons do not cover them.

## BO. The lead on a captured value used at another host (found by T674b)

**BO1. The gap.** Host D24 and 4.4 bind a captured value to the host it was taken from, "and to nothing else"
(`secrets_take(store, name, call->request.host, value)` in `https_capture.c`; `secrets_taken(store, name, host)`
in `https_fill.c`). Viva's token is taken from `accounts.vivapayments.com` and is the bearer of the calls to
`api.vivapayments.com` (4.11: `GROUP(LITERAL "Bearer ", TAKEN access_token)`). As merged, the fill of the search
finds no value, the call ends `NOT_CONFIGURED`, and `viva_sync` switches the account search off. The modules
(`viva_request`, `viva_sync`, `viva_parse`) are right and stay as merged; the defect is in the host design. It would
first show end to end in T677c. iCash's session value is taken from and sent to one host and is not affected.

**BO2. Ruled: only the operator's credentials file may widen where a captured value goes.** D24's guarantee is "no
credential can reach an event or another host"; for a configured secret the file names its hosts. The same holds
for a captured one: a value taken from host H is filled into a request to host G ≠ H only when the credentials file
names that passage, H and G both written out; with no such line the value goes to H alone, as today. No module, no
event, no template and no catalog entry names it, so no compiled or stored input can send a captured value to a
host the operator did not write. Rejected: the request's capture rule naming further hosts (a module would decide
where a secret goes); a rule by domain suffix (a guess); taking the token again per host (Viva issues it at one
host only).

**BO3. Task T547c** (`lib/drv/secrets`, `lib/drv/https` where it looks a captured value up, `lib/fmt/credfile`
only if the line form needs it; host.md 4.4 and D24 amended by the lead from the task's report), Opus, design
first: the contributor establishes from the code the least line form (an existing host line read a second way is
preferred to new grammar; a file without the new lines parses and behaves exactly as today, and for every file the
old parser accepted the copy stays equal to it), reports it and waits for the lead before coding. Tests by
behaviour: `a_taken_value_is_not_sent_to_an_unnamed_host`; `a_taken_value_reaches_a_host_the_file_names`;
`the_passage_is_one_way_from_the_taking_host`; `a_configured_secret_gains_no_host_by_a_passage`;
`a_reload_forgets_the_passages_with_the_values`; `the_echo_search_covers_a_value_filled_at_the_second_host`; the
secrets and credfile fuzz targets extended. The club's file gains the Viva line in the deployment notes (phase 6),
not in the repository. T677c depends on T547c.

**BO4. For the owner (no answer needed to go on; nothing is deployed):** this adds one line to the club's
credentials file at deployment and changes D24's wording from "the host it was taken from" to "that host and the
hosts the file names for it".

## BP. The lead on `apply_certain_matches` and the 64 records of a step (design T648f)

The design is `/data/simple-cache/T648f/design.md` (read at 072322ec, no build); its findings are taken as the
facts below and T648g checks each by test.

**BP1. What was wrong in the notes.** (a) The planner adds its two record kinds into one budget of 64
(`planner_apply.c:35-38`) though each kind has its own `most` of 64: a call stops when rejections plus the next
item's members pass 64, so the livelock of "Notes from T648d" needs 65 minus the next good item's members (33 at
the least), not 64. (b) Only a refusal of `recon` AFTER the planner's own check passed stores a record; check
failures store nothing and are passed 200 attempts a call, as today. The one such refusal that persists with good
items behind it is the subject cap (255 live matches on one line or entry). (c) A predicted link refusal is not a
failure (links are sent after the match is made): that clause of the T648d note is withdrawn. (d) A made match is
at least two member records, so a call makes at most 32 matches: 150 matches are 5 calls, not the "two calls" of
the T648b note.

**BP2. Ruled: the design's D1.** In `planner` only: the room test of an item counts `recon_member_added` alone
(`draft.count + members(plan) <= 64`); a `recon_rejected` is emitted while fewer than 64 were emitted in the step,
and after that a failure is answered in its outcome word and not stored. No state, no record, no catalog, `recon`,
`ask_match` or wiring change; `most` stays 64, so the step bound (AU2) does not move. Failures can no longer stop a
call. Reply texts equal today's in every failure case; the folded state equals today's unless one call meets more
than 64 refusals (the book at its caps, or an unknown time), where `recon`'s rejected count differs by the excess
(an accepted dump entry if a case reaches it). Rejected: A, a walk across ticks that answers once (the only option
equal to today's one-call answer; a stateful call open across steps against D8, a new module and catalog entry, new
failure modes at a restart, at Front's deadline and between slices): kept as the way back if BP4 is answered "one
call"; B (reorders the "Not made" lines); C (differs in state on every refusal); D2 (leaves it).

**BP3. Carried over, not fixed:** today's tool has the same head-of-line defect at 200 attempts (port Appendix B
row 20).

**BP4. Open with the owner: 32 matches a call.** Port 6.4 gains kind 9. A month with 150 certain matches is applied
by 5 calls, each ending with today's words "K more certain suggestion(s); call again for the rest.", where today
one call does it. The lead goes on with BP2 and asks; if the owner wants one call, the ways are A, or a larger
`most` for this one handler (a runtime change: `EV_MAX_MOST` is 64 by runtime.md), decided then.

**BP5. Tasks.** T648g (`systems/money/books/planner/`, after T648b, Opus): `an_apply_passes_64_failing_items` (63
subject-capped fee lines, then 10 good ones: one call makes the 10), `rejections_take_no_room_from_members`,
`a_rejection_past_the_64th_of_a_step_is_answered_not_stored`, `an_incomplete_match_is_held_on_the_next_call`;
`apply_stops_at_sixty_four_records_for_the_next_call` kept; the fuzz model gains the per-kind room. T649b
(`view_match`) follows T648g and has `apply_stopped_by_the_step_says_call_again` (`count` above `item` prints the
old continuation line). T652's books cases: `an_apply_passes_64_failing_items` without the "below 64" condition of
the T648d note, and an apply of 150 fee rows with its kind 9 entries.

## BQ. The owner's answers on the tick design (2026-12-05 evening, asked in the session)

**BQ1. BK3 accepted:** after any step a system stores as refused, the clock driver ticks every binding of that
system each second until a tick step is accepted or the refusal limit stops the server (D5).

**BQ2. BK6's reading of BI2 accepted:** the socket, HTTPS and TLS I/O deadlines keep reading the same replaceable
clock port as the clock driver; only that port reads the real clock.

**BQ3. `clock.keep` is dropped.** No subsystem gets a periodic wake; every wake comes from a module's own need
(M1 to M9). Asked whether a cheaper guard should replace it (a driver-side warning), the owner chose none: the
proofs are the guard (the per-module predicate P with the kit hook, the whole-application check under `hostsim`,
`tools/clockcheck` L1 to L6, `held_timeouts`), and a forgotten wake is a defect they must find in tests. So:
- Tasks P729 (`lib/mod/clock/keep`), P732 and P733 (its instances) are WITHDRAWN. P734 depends on P727, P730 and
  P731 instead of P732 and P733. The demo's idle test (`an_idle_server_appends_only_ticks_wakes_and_hourly_fetches`,
  without the keep) moves to P751, the switch.
- The idle-day target is the design's figure without the keep: 1.81 MB and 16,164 syncs (`perf-ticks.md` 9.2),
  within `perf.md`'s 2 MB; recounted after P714 (BN3).
- `perf-ticks.md` sections 7 and 10.2 are read with this ruling; the lead amends them when the module tasks start.

**BQ4. No module task waits for the owner any more.** P734 to P751 run in the performance lane in the design's
order (at most two tick tasks side by side, BM4), each leaving the tree green.

**BQ5. BP4 accepted:** `apply_certain_matches` makes at most 64 member records (32 two-member matches) a call; the
rest comes with today's words "K more certain suggestion(s); call again for the rest." Port 6.4 kind 9 stands; no
walk across steps.

## BR. The owner on the C gate and Simple's main (2026-12-05 evening)

**BR1. Main may be touched for the gate, and only for this:** the missing direct BUCK dependencies (the gate's
list and script, BUCK files only) and the `gate` submodule pin, moved to the commit the gate session names once its
change notes are in. Each is one commit on `main`, made by the lead, with the whole tree of `main` passing in both
modes before and after with the same counts; the same change is made on `wave5` so the branches do not diverge. No
other change reaches `main` before phase 6.

**BR2. Relayed by the gate session, owner's decisions:** the gate registers Simple's `main` now (the owner signs the
baselines); the direct dependencies are fixed in Simple, not baselined; `lib/rt` is 21 scopes, one per runtime
package, each under the 2,000-line module cap (no single host-core cap).

## BS. The lead on P703 (a lone `http.closed` waits for the next group)

**BS1. Found by P703:** after the tick switch (P751) nothing would bound a waiting close: ticks come only on wakes,
and Front frees the call when the reply's last part is sent. Recovery already treats every open connection as
closed (`mcpserve_calls_on_started`, `sock_restart`), so a close never written loses nothing.

**BS2. Ruled: the bound is the host's, read from the source it already stamps records with** (no new reader of
time; it must be the replaceable port of BI2/BQ2, else the task stops). An input of a kind marked "may wait" makes
its system ready only when another input makes a group anyway, or its push is at least 1,000 ms old by that source,
or the source is unknown or went backwards. Bookkeeping is in host memory, reset at open; inbox order is kept. The
mark is an additive per-system list in `evhost_config`, empty by default; the club application marks Front's
`http.closed`. Rejected: a bound in the socket driver (saves only back-to-back calls) and a wake of 1 after the
reply (a tick group of its own: isolated calls save nothing).

**BO5 (after T547c).** The passage line is `<LABEL>_TAKEN_HOSTS=<taking host>,<to>[,<to>,<to>]` where
`<LABEL>_TAKEN` is not a secret of the file (for Viva: one line naming the accounts host, then the API host). A file
is refused when a host heads two passages or receives from two. host.md D24 and 4.4 amended. Open (follow-up, not
scheduled): an operator line when a taken name is held only for another host with no passage (a new HTTPS operator
line and a query `secrets_taken_elsewhere`); until then such a call ends `NOT_CONFIGURED` as before.

**BR3 (owner, 2026-12-05 evening, asked in the session).** The gate's `buckfiles` check fails on `main` (593
findings in 41 of 105 BUCK files: module-level lists such as `_DEPS = [...]`, names and `+` joins inside argument
values). The owner allows the flattening on `main` too, in the SAME commit as the direct dependencies of BR1 (the
gate's kit writes both, each deps line once; BUCK files only; whole tree equal before and after; the same on
`wave5`). Afterwards wave 5's own BUCK files follow the gate's form: every value a plain list.

**BT1 (lead, 2026-12-05, from T651a).** One `<subsystem>.imported_call` per system (port.md 7.2, runtime.md §12.2):
Money's is `money.imported_call`. The `money.pos` catalog's `pos.imported_call` (entry 35, from T640b) is a defect:
the converter frame refuses a system with two (`CONVERT_CALL_ENTRY`), so no real Money log could convert. It is
removed from `money.pos` together with its type, constant and tests; the entries after it move down one and
`pos.lock` is rewritten. Allowed although the lock check against the previous tip reports it: nothing is deployed,
no committed raw file holds `money.pos` events, and no module emits or reads `pos.imported_call`. Done in T651a's
branch (paths widened to `systems/money/pos/catalog/`).

**BT2 (lead, 2026-12-05, from T649d).** The old app has two invoice-month rules: `monthcheck_invoice_month` (tax day,
else the invoice's date: issued day, else the day it was found) for the figures stored at close, and `closetool`'s
(tax day, else issued day; an invoice with neither falls in no month) for the `get_month_pnl` reply and the supplier
class lists. They differ only for an invoice with no tax day and no issued day. The port carries the difference over
unchanged (Appendix B row 21) and keeps each rule in one place: `monthcheck` exports both from `monthcheck.h`,
`monthcheck_invoice_month` and `monthcheck_invoice_month_issued` (the closetool rule), side by side, with a test
`the_two_month_rules_differ_only_without_tax_and_issued_day`. `view_pnl` calls the second; no view writes either
formula. Making them one rule is for the owner after phase 6.

**BS2 (lead, 2026-12-05, from P703).** Confirmed additions to BS: at most one entry waits per inbox (a second makes
the first ready); a waiting entry takes room in a group only after every ready input; `evhost_close` writes waiting
entries before closing. New: a waiting entry never takes an inbox slot that a ready input needs (P703 measured four
calls together rising from 2.04 to 3.01 syncs a call because the waiting close held one of Front's four slots).
The space reserve comes from one function only.

**BU1 (lead, 2026-12-05, from T646e).** A subsystem may hold a plain **helper library**: code that two or more
modules of the same subsystem need, which is no rule of a subsystem module (formatting, joining lines), and which
would otherwise be copied. Form: `systems/<system>/<subsystem>/<name>/` with `<name>.h`, `src/`, `tests/`, BUCK and
README; no glue file, no `ev_module`, no state (no mutable static data), no handler or fold. Only modules of the
same subsystem (and tests) depend on it; it may depend on `lib/` libraries and on its system's shared modules'
headers, never on a module. `tools/evborders.py` gives it the place kind `helper` (a package under a subsystem
whose `src/` has no `<name>_glue.c` and that defines no `ev_module`) and checks those dependency rules. The first is
`systems/money/invoices/invoices_lines` (T646e: the line helpers `view_list` and `view_files` both print). A rule of
a module (a month, a total, a state) is never a helper: it is the owning module's public function (as BT2, T649b).

**BU2 (lead, 2026-12-06, from T649f).** The reply formatters (date, month, clock, EUR amount, amount with currency,
count with its noun, number) are written privately in about twenty view packages of Venue, Money and Front
(`<view>_put_date`, `_put_euro`, `_put_count` ...), and the copies are not all identical. One rule in one place: task
**T701a** (Opus) inventories every copy, finds the real variants from the old tools' texts (a variant the old app
printed differently stays a separate, named function, e.g. by its format; a difference that is only spelling of the
same output is merged), and moves them into ONE library `lib/view/words` (generic, no system code), switching every
merged view to it with every merged test unchanged (a test whose expected text would change STOPS the task: it shows
two copies that disagreed). Views still in flight keep their copies and are switched by **T701b** after they merge.
Domain-specific helpers (a person's name, an account label, a device label) are not generic: they stay in their
subsystem, as a BU1 helper when two modules need them.

**BU3 (lead, 2026-12-06): task ids.** port.md reserves T695a to T699a for phase 6's deletions (section 9). The gate
fixes merged on 2026-12-05 as "T695a" (feaf51e9, "Notes from T695a") are hereby **T700a**; the formatter tasks of BU2
are **T701a** and **T701b**. Phase 6's T695a to T699a keep their meaning. New lead tasks take ids from T700 up.

## BV. P705 (B1) withdrawn (lead, 2026-12-06)

**BV1. B1 is withdrawn as designed; the saving of storing a reply once goes to B2 (P710).** P705 stopped before code
(no commit): the `http.send` body is not a copy of the received `call.reply` (rows) but the rows rendered and escaped
inside an HTTP head and a JSON-RPC envelope whose id, version, method, family and action come from
`mcpserve.pending`, written groups earlier and cleared when the last send part closes the call. Storing it once
would need either a driver that renders (against "a driver parses nothing and decides nothing" and the borders of
`tools/evscopes.toml`) or a derived output that is not stored (against "every event stored" and full replay of what
was sent). Neither is taken. The figure B1 aimed at is met by B2 (P710, a RECEIVED record by reference: −993 / −11,591
bytes), which goes to the owner with P710 to P713 (file format 2). The fact P705 found is kept: every emitted record
already names its input (`ev_head.cause` is the handled record's `seq`), so `http.send` points at its `call.reply`
without a new field.

**BV2. P707 (B5) no longer depends on P705.** B5 (`mcpserve.pending` folded from Front's `call.request_1`) touches
the same module but not B1's design; it runs next in the performance lane.

**BV3. B5 (P707) is withdrawn.** P707 stopped before code: `mcpserve.pending` holds what `call.request_1` does not
(`due_us`, `family` and `action` of `endpoints.table`, the tool slot, `reader`, header bits, and the JSON-RPC id,
version, method and tool name the reply needs), a fold cannot recover them (the id lies in the JSON body; family and
action need the server view, which folds do not see), and a parked call has no request until it is resumed. A record
carrying the missing fields would be about as large as `pending` (111 bytes), so the saving would be a record header.
Both mcpserve proposals (B1, B5) failed on the code; the remaining proposals of perf.md section 6 are checked
against the code by their task before any code is written (each brief says so), and P710 to P713 go to the owner
with figures as planned.

**BV4. V2 and V4 (P708) are withdrawn.** P708's check against the code before any code (no commit): V2 cannot re-run
a refused step inside evstep (it holds no copy of the 1.47 MB of states and cannot refold; a re-run from changed
states is another step and misses a one-time write), and leaving out the regions folds own loses detection that
exists today (a handler writing a selector a fold of the same step owns; a fold writing another fold's selector: the
merged `a_change_of_any_bit_of_any_state_is_found` would miss 224 handler bits and 168 fold bits). V4 cannot keep
"a write anywhere outside the reservation is found by the same step": the area is one array a handler can reach
through any pointer into its reservation, and only reading `[end, cap)` finds such a write (merged test
`t_byte_past_the_budget_is_refused_naming_no_instance`). The owner's bar (the same reliability for fewer resources)
rules out both. After three proposals failed on the code (BV1, BV3, BV4), the remaining ones (B3, V3, B2, S1, S2, B6)
are checked against the code in one read-only review (P715) before any is built or put to the owner.

## BW. The performance proposals after the review against the code (P715, lead, 2026-12-06)

The review is `plan/wave5/perf-review.md` (read-only, at a8cdc72e; it measured verify at about 504 records a second:
the states grew from 1.47 MB to 4.02 MB, and the word digest of every state around every guarded call is 77.7% of
the time).

**BW1. Withdrawn:** V3 (P709: a write into another system's state found only at the group's end, without naming
the module, and in replay the victim's next step can fail first naming the wrong module; it reverses decision 45),
S2 (P712: P714 did the budget half with a better rule; the socket already reads every waiting connection in one
turn) and B6 (P713: one stamp per group contradicts N1; `seq` implied works only from the file's start; the group
area is written as is).

**BW2. Buildable with changes:** B3 (P706): each ask module takes over `call.unwrap`'s four drop rules through ONE
library function of `lib/mod/call` (never a copy per ask module), and the start check's state is named first. S1
(P711): link cursors read only committed bytes and evstep refuses a payload inside the area; first measure Front's
reservations for `http.received` and a routed `call.reply` to know whether a call fits one group. Both run after the
Money and Outside systems are wired (T650b, T676b's app routes), since B3 touches every subsystem's ask glue.

**BW3. To the owner:** B2 (P710, file format 2), and a variant of V3 (refuse a write into another system's state at
the end of that step, naming the step but not the module).

**BW4. A new task P716 on the cost no proposal addressed: the guard's digests, at equal reliability.** (a) A guard's
before-digest is the previous guard's after-digest whenever only engine code ran between them (handler calls change
no state, so their after-digest is checked equal to the before-digest; a fold changes only its owned region), so
it is not computed twice; (b) the plan and step-byte digests move from CRC-32C to P702's word digest where nothing
stored depends on them; (c) a faster word digest in standard C if one keeps P702's property (any change of one word
changes the result). Every check made today is still made, on the same bytes, at the same point, naming the same
module; `a_change_of_any_bit_of_any_state_is_found` and every guard test unchanged.

## BX. The owner on B2 and V3b (2026-12-06, through the lead's questions)

**BX1. B2 is adopted as the ONLY file format (P710).** A RECEIVED copy whose origin lies in the same file stores a
72-byte reference (origin system, seq, offset) and the payload's CRC instead of the payload. The new code is not
deployed, so there is no format 1 to keep: the converter writes format 2 directly, every reader knows one format,
and the committed raw files are regenerated (BF2). P710 builds it with the review's changes (`perf-review.md` 4:
`lib/rt/evstep` runs handlers on a copy of the payload inside the area; evhost's refold, outlet delivery and
redelivery read payloads from received records), crash points at every write of a referencing record, and replay
`SAME`.

**BX2. V3b is accepted (P709b).** Around every handler call and fold the guard digests the stepping system's states
(the module is named as today for a write into its own system); the other systems' states are digested once before
and once after the step, and a difference refuses the step at its end, naming the step and not the module. The
owner accepts this loss of naming for cross-system writes for the speed (computed 1.3 to 2.2 times faster verify,
before P716). Detection stays in the same step. Built after P716 is merged, on top of it.

## BY. File format 2: the design (P710, lead, 2026-12-06)

**BY1. The design `plan/wave5/format2.md` (P710) is adopted, with its contract texts (its section 4: `rawfile.h`,
runtime.md 3.2, 3.4, 3.8, 3.9, 3.10, 3.11, 8, 10.1, 10.2).** Every RECEIVED is a 72-byte reference (no full form);
the header's version is 2 and any other version is `RAWFILE_CORRUPT`; `rawfile_resolve` treats a missing, short,
wrong-kind or CRC-mismatched origin as damage; the LINK rule (origin in an earlier committed group) is enforced by
the link cursors, `rawfile_commit` and `rawfile_resolve`. The engine copies the origin into the area and runs the
step on the full record image (the review's other option, running from an outside pointer, would lose C8's zeros
past a record and the overrun check: 8.3). One 65,552-byte origin window per host and per replay (+0.75% of the
club's memory). The build is the design's split P710a to P710i, in its order and with its "not beside" rules.

**BY2. `wide_before.raw` is rewritten once by a script that is not committed (8.1 (a)).** Only the version, the two
72-byte RECEIVED records' bytes 64 to 71 and the CRCs change; the procedure is recorded in
`lib/rt/evhost/README.md`, the script is kept outside the repository, and the file's own replay tests prove the
rewrite.

**BY3. The reference's CRC is the origin record's frame CRC (8.2),** over the origin's bytes [4, size): it covers
the payload and the origin's head, which is stronger than BX1's "the payload's CRC" and costs no extra pass.

**BY4. Two stricter behaviours are accepted (8.5):** a resealed reference is refused at host open; a write into a
routed input refuses the step also without `check_states`. The demo's exit damage expectations change with them.

**BY5. Build order corrections (P710a's stop).** The new `rawfile_origin.crc` field is added by P710a together with a
0 in every positional initializer of `rawfile_origin` (ten sites outside `lib/rt/rawfile`, mechanical, no
expectation changes). The commit's LINK check moves to P710h (the switch): merged tests of evlink and evreplay build
a same-group origin through `rawfile_commit` to test detection further down; P710h builds their bad files without
`rawfile_commit` so that detection stays tested. The three parse tests of format2.md 5.1 that need the reference
form (`a_reference_of_another_size_is_invalid`, `a_reference_with_a_nonzero_tail_is_invalid`,
`a_reference_to_an_unaligned_or_header_origin_is_invalid`) are P710h's.

## BZ. The frozen header takes tags (T704a, lead, 2026-12-06)

**BZ1.** `lib/rt/evcontract/evcontract.h` may take struct, union and enum TAGS on its typedefs; nothing else in it
changes (no field, type, name, order or size). T704a tagged `ev_head`, `ev_bytes` and `ev_view_read`; the header's
sha256 moved from 6e22c9ae…ef3e to 64467120…993a (no test pinned its bytes).

## CA. Parked calls (T706a, lead, 2026-12-06)

**CA1. Parked calls stay one per step (D12 stands); T706a is withdrawn.** T706a found that resuming every call parked
on an email in the `caller.known` step needs 3,445,008 bytes in Front for four calls, over Front's 2,097,152-byte step
budget (about 861 KB per call: each envelope runs `notify_ask`'s cascade in the same step), and that a module cannot
post to its own next step (runtime.md decision 1: a step handles all it emits; a self-post is `cascade-cycle`; a route
into its own system is refused). D12's bound is therefore kept: the first parked call resumes in the known's step, the
next ones at the next ticks. Parking happens only for a caller not yet in Front's directory (the first calls of a new
caller), the transcripts are the same, and the old app also served concurrent calls one after another; the
difference is latency only and goes into port.md Appendix B, row 22 ("concurrent first calls of a
new caller: the second and later wait for Front's next tick"). After the tick switch (P751) mcpserve requests its own
wake one second ahead while calls remain parked (added to the tick queue as P754). The second `caller.known` per ask
is correct (the ask's answer and the `people.added` announcement, ruling N7).

**CA2. The bench's `calls_together_take_no_more_syncs_in_a_shared_group` measures group sharing, not parking:** its
case registers its caller first (one call, answered) and then posts the calls together; a new pin by value records the
syncs of four concurrent first calls of a new caller as they are (T650c).

## CB. Tags everywhere (T704a, lead, 2026-12-06)

**CB1. T704a is accepted:** 3,987 typedefs tagged outside `systems/club`; `indirect-untyped-fallback` 140 to 43 (all
in club), `indirect-cycle-possible` 284 to 95. The 2D-array copies done row by row (one in product code,
`venue_money_fold.c`, byte for byte the same), the union of argpick's kit made a struct and `posix_fs.c`'s seam check
by name change no assertion, so every merged test is unchanged. The copy of the header under `tools/tests/fixtures`
stays (it is the tool's own test input); runtime.md 3.1 follows the tagged header once T704a merges.

**CB2. What is left of the cycles (the gate's answer, 2026-12-06):** the gate adds no exception for a wrapper that
calls one fixed port. T704b: each walker visitor (evwire 25, evreach 5, view_report 1, viva_parse 1) takes a
distinct tagged first parameter; each wrapper around a port calls the port directly, or, where it must swap the
port (tests, a second backend), takes it as a tagged parameter type distinct from its own; `tagtypedefs --check`
joins the merge check. The two callbacks handed to libc and the two calls from d1 outside the graded target need
nothing.

## CC. P723 accepted (lead, 2026-12-06)

**CC1.** The blob row's flag is `stored_only` (true for a call binding), not `writes`: a row left at zero counts as a
writing row and still needs part, close and stored, so a forgotten flag cannot loosen the check. The one changed
expectation, `a_call_binding_brings_its_blob_row`, follows the ruling.

**CC2. Code that moves keeps no debt.** A finding's key names its file and function, so code moved into a new file
or package meets the gate-debt check as new: it is fixed in the moving task, never added to the baseline (P723's
split of `lib/drv/root`; duplicate test-kit names that two packages scanned together expose, P710a).

## CD. The synthetic log is a chain of case files (T690a's stop, lead, 2026-12-06)

**CD1.** `tools/loggen` writes a numbered chain of case files (`0001.case`, `0002.case`, …), each within
`CASE_STEPS` (4,096) and `CASE_BYTES` (1 MiB), which do not change (they size the runner's static memory). The chain
runs in order on one old-runner log directory, each file replaying the log so far as its seed. This replaces "one
long case file" in port.md 7.4 and the T690a row. A chain of two files gives the same log as one file holding the same
steps. **CD2.** The chain starts from the phase 3 seed (its 20 events); bookings go against them; the d1 sync is not
scripted in T690a. **CD3.** Receipts and card sales come only from connector syncs, which the old runner never runs:
they, the caps only they fill (`SALES_KEPT_CAP`, `CARDPAY_KEPT_CAP`, `WALLET_TXNS_CAP`, the `ICASH_*` caps) and the
calendar's event cap are out of T690a, listed with their reasons in its README; T690b feeds the connector syncs
through scripted outside answers. **CD4.** `fill_variant_reaches_every_cap` covers every cap one or more write tools
reach, pinned by value; `unreachable_caps_are_listed` pins the exclusions by name and reason. **CD5.**
`same_seed_same_log` compares the whole chain's log; `every_write_tool_appears` covers the 58 write tools of the
golden rows.

## CE. Group size and the debt ratchet (P753, lead, 2026-12-06)

**CE1.** P753 is accepted: the club and demo templates set `group_steps` from 8 to `DRVLOOP_RUN_STEPS` (64), a tuning
no rule rests on (club fresh start 54 to 34 fsyncs, seeded restart 40 to 12; a call unchanged). **CE2.** One sync per
group is refused for now: the two syncs of a group carry runtime.md 8.6 steps 4 and 5, on which the lake's "never
taken back" rests (port.md 8); it is a durability-protocol question for the owner in the performance review.
**CE3.** The debt ratchet (T702b) credits a finding beyond the baseline as old debt when its key without the target
(rule, file, function, detail) is in the baseline for some target, its count in its own target is at most the largest
baseline count for that key and its value at most the largest baseline value; it prints each credit with the target
that holds it. `duplicate-definition` and `indirect-cycle-possible` are never credited (CC2).

## CF. The guard's page cache (P752b, lead, 2026-12-06)

**CF1.** Exact changes to the guard reach about 2.8 s on W1 at best: the step area's two tail checks catch different
writers (the host between steps, a handler past its window), the plan is writable memory, and scratch is written
between calls. **CF2.** A page-copy cache is accepted: the guard keeps a copy of each non-zero state page with its
sum and reuses the sum only when the whole page equals its copy byte for byte; any difference recomputes and refreshes.
The guard's own memory is trusted as its stored digests are; the one gap, a write that changes a page and its copy
identically, is the same class as a stray write into a stored digest and is written down in evstep's README.
**CF3.** The cache is an optional engine-config buffer: none gives today's behaviour exactly, a full buffer sums the
remaining pages as today, the live host does not use it (`check_states` stays off there), evreplay and the test kits
do, and memory marks move by value (BL8). It is one separable commit, which the owner may revisit in the performance
review.

**CD6.** (T690a, 2026-12-07) The 10 s ctest limit stays. Runner-run fill shards stay ctests only where a shard takes
at most 2 s alone in san; caps above that (invoices 8,192: 8,193 submit-file calls at about 0.43 ms each in san) are
pinned at the generator level by count (`fill_chain_reaches_<cap>_by_count`), with the runner-level proof measured
once in release and recorded in the loggen README, and re-run by T691a on the fill chain.

**CE4.** The debt ratchet credits a `duplicate-definition` whose locations are a subset of a baseline key's locations
for the same name. **CE5.** It also credits one when none of its location files nor their packages' BUCK files changed
since DEBTCHECK_BASE: the full baseline missed cross-batch duplicates (debt.sh judges duplicates within batches of 40
targets; 42 names were absent). T710a removes the class (unique external names tree-wide); reported to the gate, whose
#585 measures every definition of a duplicated name.

## CG. Venue's inbox (P723, lead, 2026-12-07)

**CG1.** `VENUE_INBOX_INPUTS` goes from 4 to 5: Venue binds five `clock.tick`s (calendar, people, reservations, staff,
feedback); 4 starved feedback, then rotated staff and feedback to a 2 s cadence. This overrides D37's 4 and W6 for
Venue. Budgets move by value with it: D 27,262,976 to 31,457,280 and P 42,041,688 to 46,235,992, with
`phase3_plan_test` and `PARITY_NEW_PUSH_MARK` moving together (BL8). P751 re-examines the value when dense ticks become
wakes. **CG2.** `hostsim_cadence_test` pins ten ticks W+1 to W+10 per binding, missed 0. **CG3.** Fuzz seeds that kill
mutants are committed so kills do not depend on memory layout; they go in the target's `corpus` list only, never in the
gate's `fuzz-regressions.json`, which holds fixed crashes (the gate's rule).

## CH. The club with Money and Outside (T650c, lead, 2026-12-07)

T650c's paths widen to five targets broken by the club holding Money and Outside. **CH1.** hostsim quiet: root cause
first (which module produces work on every idle tick; record kinds per second over 60 idle seconds); work by design
stops for a ruling, a defect is fixed in its module with a test. **CH2.** The cadence test pins its bindings by value
(15), each with ten ticks W+1 to W+10 and missed 0, on the configured disk; a short binding stops for a ruling, as Venue
did under CG. **CH3.** Converter delivery counts are repinned only after each extra delivery's route is listed and found
in the wiring. **CH4.** `books_invoices_direct_test` must not link the new club app (old and new wallet symbols clash):
the dependency is cut, and the old club's symbols are never renamed. **CH5.** The phase-3 verifying replay (4.5 s in
san) is measured and a change proposed for the lead's ruling. Fresh-start syncs (18 to 44 with Money and Outside) are
explained per system for the performance lane.


## CI (T650c, lead, 2026-12-07)
CI1 MONEY_INBOX_INPUTS 4 -> 5 (5 clock bindings; invoices and books ticks got 5 of 10 with missed 1), as CG1; marks move by value with phase3_plan_test and PARITY_NEW_PUSH_MARK (BL8). New test every_system_inbox_holds_its_clock_ticks: inbox inputs >= clock bindings per system, read from the wiring tables; mutants Money 4 and Venue 4. CI2 idle dense clock: 14 clock.tick/s and 2.2 fsyncs/s on the configured disk, by design until P751; measurement recorded in lib/drv/clock/README.md as P751's before figure. CI3 phase-3 verifying replay: round 1 verifies the whole 1,611-record file, round 2 (same-twice) an in-memory prefix of 472 records; same in both modes; ~3 s in san. Perf note: a verifying replay is 83% memcmp in the guard's page cache (CF2); queue P757 to study page-level change tracking.

## CJ (P756, lead, 2026-12-07)
P756's name-check speedups (evcat_names.c, evwire_names.c: bounded memchr, first-byte/length reject, lookup table) accepted: venue 761 -> 205 s, money 707 -> 182 s, books 548 -> 168 s locally. CJ1 convert_run builds and checks its plan once per run (byte-identical outputs proven). CJ2 evreplay never skips its own wiring check (independent proof). CJ3 smaller group size in money/books harnesses only with a written output bound and a test. CJ4 a mutant the fuzz never kills (books pending_code) is a gap: a corpus seed or harness check kills it; the README states the truth.

## CK (P757, lead, 2026-12-07)
Verifying replay time is 83-85% evstep_zero (zero pages and step area still zero), not page-copy compares (1.1%). CK1 carry the state total across steps (drops 19% of passes; Money -12%, W1 -10%); stricter (a write between steps refused); runtime.md 3.8 and evstep.h amended together; every fold-outside-a-step and reset path clears the carry, each with a test; mutants killed by directed tests and fuzz. CK2 refused: skipping the entry area check (weakens CF1), OR-loop/shifted zero checks (san 5.5x slower / no gain), bigger page cache (-1%), mprotect (slower). CK3 refused for wave 5: userfaultfd write-protect + PAGEMAP_SCAN (kernel bits replace the byte proof, new gap, container seccomp); recorded in evstep README under "Studied, not taken". CK4 benchmarks pin to an idle CCD (a busy CCD doubled one replay: 22 MB working set vs 32 MB L3); methodology in perf.md.

## CL (T652f, lead, 2026-12-07)
A refused monthend.close: the old tool refused before submitting (nothing stored); the new ask_close submits and monthcheck (the state owner) refuses, storing monthend.rejected. Accepted as a listed difference: CL1 no reply or read may show it (checked per read action after a refused close); CL2 an entry in tools/parity/accepted for the dump line only; reopen/export checked for the same pattern.

## CM (T678b, lead, 2026-12-07)
CM1 viva_sync keeps at most 64 raised nights (old notify_raised up to 2,048): accepted as a cap, never silent: the converter stops (named stop) on an old log with more than 64 open adapter-4 "Viva sync failing" notifications; tests at 64 and 65; both READMEs. CM2 outside.venue and outside.money are derived copies (7.3), printed in T678b and compared with their owners' old lines before cutover (they drive the live adapters); the T678b row's "initial" wording is wrong for them.

## CN (T652e, sint for the lead, 2026-12-11)
CN1 the unlink reply of a cancelled payment request names the request ("request 1 was cancelled"), as the old reply does (the old application is the reference, port.md 7): `invoices.answered_list` gains `request` (u32) from its reserved bytes (7 to 3, the record size unchanged), set by `invoices` on a valid unlink of an invoice paid by request. The lock line of kind 15 and the catalog head change in place (`lock-not-extending-base` against the previous wave5 tip): accepted because no log of the new application exists outside tests before the cutover; the converter writes no `answered` kind. The pins follow by value: `invoices_catalog_test` (head), `tests/invoices_before_wake.lock` (kind 15's hash), the invoices model, and `tools/bench/phase3/tests/data/small.raw` written again by `parity_new sim` (BF2; same size, hashes and sums only). CN2 the new Money dump prints an invoice's stored IBAN as the old dump does, valid or not (`stored_iban` in `tools/dump/new/money`); `held_iban` is a plain comparison. CN3 the invoices kit's `held` case (raise stamped T+2 against T) stays held, as the notifications kit's held case: tick scheduling of host and runner, no text changes; un-held with P751.

## CO (T652g, sint for the lead, 2026-12-11)
CO1 ruling CL holds for the month-end kit: `close_refusals` (ledger seed: a close of a month not ready and a second close of a closed month) is the registered group `refused`; one entry in `tools/parity/accepted/monthend.txt` accepts `monthend.counts ... rejected=0` against `rejected=2`; CL1 is checked in the case (status and export after the first refusal; status, export and reopen after the second; the probe). CO2 row g's Money border check is the merge check's `evborders` (no dependency across Money's border but external events) and its labour cases are the labour kit on the whole tree at the merge; neither needs a new target.

## CP (T691a, sint for the lead, 2026-12-11)
CP1 the Money converter follows the old reactor's order for a settling count: the count, then its correction entry (`correction_entry`, kind 5, flag `FROM_COUNT`, no note), then the count's note parts. The entry is kept behind the held count and written right after it, so the parts join the count; any other record between a count and its note still stops (`text_without_record`). Found on a real log (the first real-log run stopped there); tests `a_count_note_after_its_correction_entry_joins`, `an_entry_not_from_the_count_before_its_note_stops`; money fuzz 200,000 runs clean. No user-visible change: the converted file now holds what the old log holds. **CP2** `outside.money`'s item copy never carries NAME_CUT: the copy does not list `pos.item_named` (`systems/outside/shared/outside_money` README), and nothing in Outside reads an item's NAME_CUT. The full-size copy check (CM2) compares item flags with the owner's NAME_CUT masked; every other copy line is held by its owner's line as it is. **CP3** unknown head times (`INT64_MIN`) after a conversion are accepted where the old log has no time either (no stamp, no call, no earlier record in the system: the start of the log); `plan/wave5/convert-report.md` lists them per kind.

## CQ (T678a, lead, 2026-12-11; written by sint)
The conformance script in managed mode against the wave 5 `clubd` (loopback only, never a deployed server). CQ1 `wait_ready` treats 503 as not ready: the wave 5 `clubd` answers 503 while it starts (about 13 s on the first start of a new event file, measured on an empty directory and on a converted real log; 0.25 s on the next start); the old script took any answer as ready, so every early check met a 503. CQ2 `clubd import` is gone in wave 5; the converter (`tools/convert`) replaces it. Its six checks and the helpers that wrote import files are removed; the start-up check of `import` without a file now says the subcommand is gone (usage line, exit 2). The checks of section 14 (shifts, reservations and money on the imported event, 30 checks) skip until the script has calendar data from another source; the family parity kits cover those actions. CQ3 the idle checks read `events.raw` and expect the stored ticks (port.md risk 4): 15 tick bindings, about 1,000 bytes a second (measured 10,000 to 11,184 bytes per 10 s); the check takes 250 to 1,500 bytes a second over 10 s. With no venue keys each connector's first request cannot fill its secret and `lib/drv/https` prints one line on standard error (`clubd: https: <host>: the <part> could not be filled (no secret); last secret asked: <key name>`), one per host in a minute of idling. The old `clubd` printed nothing there: its adapters checked the configuration first and stayed quiet, and the line went nowhere else. The line is diagnostics on standard error only: no secret value, nothing in the event file, and the sync status still says not configured (`[restart] after the restart the point-of-sale adapter still says not configured`). It is accepted, and the idle check accepts lines of that form. CQ4 the torn-write cases are ported to `events.raw`, not dropped. 50 random bytes after the last committed group are cut at start-up (`torn bytes cut 50`), saved in `events.raw.cut`, every committed byte kept (the first bytes of the file equal the committed copy), every event replayed, and a read answers as on the main instance. 30 random bytes and a 104-byte zero record with no commit are an unacknowledged tail in the new file (lib/rt/rawfile), cut the same way (`torn bytes cut 134`); the old log refused that tail as corrupt, and the new file refuses only damage under a committed group. Four bytes overwritten in the middle of a committed group refuse the start (exit 1, `clubd: cannot open the event file: EVHOST_CORRUPT`) and leave the file unchanged. This recovery is a cutover precondition.

## CR (T692a, sint for the lead, 2026-12-11)
CR1 the read sweep (T692a) on the fill chain differs only in the text room that a "nearly full" warning prints (`... and <N> bytes of text`): the new cash ledger and invoice text pools are the smaller pools of ruling BF1 (262,144 and 524,288 bytes; the old 1,048,576 and 1,572,864), and both sides have used the same bytes. This is BF1's accepted capacity difference as it shows in a reply, not a new one: accepted, and the sweep's comparison masks that one figure (`(voids|IBANs) and [0-9]+ bytes of text`). Every other byte of the 13,658 answers is equal. A warning that the old application would not have printed (a pool nearly full only in the new) would be a separate difference; none occurred.

## CS (P738, sint, 2026-12-12)
CS1 `mcpserve.serve` serves systems 1 to 12, not 13: its `http.received` handler must declare the `clock.wake` it
posts when a call opens (P751), and its emit rows were already at `EV_MAX_EMITS` (13 envelopes, `pending`, `ask`,
`send`). The envelope row of system 13 goes from the three handlers; slot 34 stays declared and bound, so no wiring
changes. A tool of system 13 now gets the internal-failure answer of a system past the slots. No application uses a
system number above 4, so nothing a user sees changes; raising `EV_MAX_EMITS` would have changed the runtime contract.

CS2 (sint2, 2026-12-12, M1 amended) The key age of `signin` keeps its count by ticks (AF1, BL10), but the first tick
after a fetch (`age_s` 0) counts the whole seconds from `store.fetched_utc` to its own head time, at least 1 and at
most its own `1 + missed`, when both times are known; otherwise `1 + missed` as before. Under the asked clock the
first tick after a fetch can come up to a day later, and its full count made keys fetched 400 s earlier read as a day
old, so the edge refused every token until the next fetch. The count can only be lowered, and only once per fetch:
a clock set forward ends no trust early, and a clock set back between a fetch and its first tick keeps the keys at
most that one interval longer. The state keeps its size: `store.fetched_utc` was already written (U3). Dense mode
gives the same ages as before (its first tick comes within a second of the fetch).

## CT (P751, lead, 2026-12-12; written by sb1)
CT1 the asked clock's first tick (driver rule D0, `lib/drv/clock/README.md`): in both modes every binding ticks at the
first turn, as dense mode always did, and that tick counts second 0 (`missed = N`, N = 0 unless the tick is held). A
wake or refusal taken before it (the start group's) neither delays it nor outlives it: the first tick serves it and
leaves `due = 0`, so a module posts its next need from the first tick step. Parity with dense at the start is the
point of the switch: every module's first tick step happens in the same turn in both modes, so a start-time count
or age starts from the same second. D3 now reads "after its first tick". The driver tests were rewritten to this
rule (`kit_first_ticks_seen` checks the first ticks `{0, 0, 0}` of every binding before a test's own expectations);
the driver fuzz model ticks every binding first in both modes, and its sum is the last `at_s` plus one in both.

CT2 `hostsim_settle` (the asked-mode settle) lets simulated time move by the loop's wait while the host is not calm:
a driver's timer (a held tick's next second, a retry) is honoured as a real host would, instead of turning in place
until `HOSTSIM_STUCK`. While the host is calm time moves only to a binding due by the next second, as before. A bug
fix: a held tick under low space never went in during a settle.

CT3 M1 amended (`perf-ticks.md`): any time or age test outside a tick handler computes from head time (the step's
`time_us`), never from a tick-counted age, because under the asked clock a counted age stands still between ticks
(a tick's `missed` brings it up to date, so tick handlers may keep counted ages). A module stores the reference time
it needs. First case, `signin.fetch` (found by the switch trial's `new_access` parity case: an unknown key after a
long quiet stretch did not refetch): the pace keeps `start_s` and `ok_s` (wall seconds of the opening and of the good
closing step, in former reserved and pad bytes, so `signin.pace` stays 328 bytes) and the token trigger, the
post-step need and the probe judge the larger of the counted age and the wall seconds since, less the second a mark
would not count; an unknown time leaves the counted age. sint2 surveyed every other module (P751): one more hit, the
`signin` key age read by the edge token check (CS2); outcall, declare, mcpserve, mcpserve.reply, people, resv, shifts,
labourwatch, payreq, monthcheck, monthchange, invoices.watch and the d1, icash and viva modules are clean.

## CU (P751 switch, lead, 2026-12-12; written by sb1)
CU1 Viva parity under the asked clock: the accepted entries of `tools/parity/accepted/viva.txt` take the asked side's
new lines; the runner gets no added latency, since a test-only delay would hide what the new clock does, and the 2 s
call cadence of the asked runner is the real behaviour (sb1's trace of `viva-sales-next`: the dense runner ticked
clock seconds 1 and 2 in one wall second before the scripted answer, so each call took 3 s; the asked settle takes the
answer within the next second, so the first sales pass starts at second 4, not 6, and its 1,800 s period comes due
before the wallets list near 1,804 s). The `DateTo`/`dateTo` shifts are ordinary kind-5 entries. The swap of the
wallets and sales reads in `viva-sales-next` and `viva-token-restart` is kind-5 timing only because both calls are GET
reads with no effect on Viva: one narrow pair per case. A reorder involving a write or a state-changing call is never
timing: `casecmp_read` refuses an entry whose old and new lines are exchanges of different calls unless both are GET
reads (`a_reorder_entry_is_accepted_only_between_two_reads`). Other kits keep their goldens unless they show the same
pattern; a write that would move goes back to the lead. With CU3 the asked runner's calls lose the extra second and the
wallets and sales reads no longer swap, so no reorder entry is kept; the loader's refusal stays.
CU2 Scripted answers are the outside system's state: the answer lines of an outside service that directly follow a
step that calls the server, at the same case time (no `at` line between), are queued before that call runs, in both
clock modes. Production's outside system answers whenever a call arrives, and the write order towards it is unchanged
(the push still follows its change call); under the asked settle a call's push leaves inside the call's own settle,
before the case's next step. Two limits keep dense byte-identical (every case's transcript, exchanges and event file
compared before and after: 428 of 428 equal): answers are queued ahead only for steps that call the server (queued
ahead of `ticks`, a periodic pull takes an answer meant for later: d1 push cases), and only answers at the same case
time (`convert_whole`'s answers after an `at` belong to the next start). Key-fetch answers keep their path.
`push_add_restart` keeps its intent (crash, then the push on the new session) with a runner crash point keyed on the
push leaving: a call step that a `crash` step directly follows at the same case time settles with `hostsim_settle_calm`,
which ends when the host is calm, before the clock reaches the wake that sends the push (dense: the quiescence, as
before); the `icash_crash` add/update windows must cover the same point of the write's
life. No settle stops wake chains: they are the real behaviour.

CU3 The loop does not sleep while a host inbox holds input, in both clock modes: `drvloop_wait_ms` returns 0 when
`evhost_has_input` finds an input in any system's inbox or a ready wait. Before, inputs pushed by earlier drivers in a
turn (the clock's tick, an https answer) were stepped only after the last driver's wait, so a tick step was stamped about
a second late under the dense clock, and under the asked clock a non-tick step's wake of 1 from 0 (M9) was taken from the
late second, about one second lost per step inside `ticks`. An idle loop still waits its whole time (no busy spin): every
second takes about two turns under the dense clock, the tick's turn without a wait and one that waits for the next
second, still one sleep a second (`drvloop_turn_test`: a queued input is handled in its turn without a wait; an idle
loop waits `DRVLOOP_WAIT_MAX_MS` at every turn). No write changes order relative to another write: every moved parity
line is a time (port.md 6.4 kind 5), no line of an exchange or a dump changes place. Each moved dense accepted entry
carries a one-line `# CU3:` reason; the other moved pins have their reasons in the P751 notes, section "CU3
re-baselines (P751, dense)".
CU4 Time never runs backwards for the modules under the asked clock (the parity runner; the dense clock is unchanged
and still sets the wall back after its 2 s rest, recorded in the P751 notes). A fresh start boots 60 s before the first
step and must be at rest before it (else `E_SETTLE`); the clock then moves forward to the step, so the first call still
lands at its case time. After that the runner never sets the wall back itself: a later step moves the clock forward, a
step at or before the wall runs where the rest before it ended; only an explicit backward `at` sets the wall back. The
delay is real: a restarted host takes seconds to come up, and catch-up work after a stall that runs on 1 s wakes takes
those seconds. So the later stamps are accepted as kind 5 under four conditions: (1) no hand-written entries, they are
generated by `tools/parity/settle` from the run, each exact and naming the settle end it came from; (2) the tool's
explained check: every moved stamp equals the end second of the settle before its step, or follows from one that does
(same order, same values apart from the time); anything else is listed for the lead and not accepted; (3) one reason
per kit group and a count of entries per kit in the P751 notes; (4) the runner, its test and the tool are committed
first and every kit area is re-baselined in its own commit (`new_clock_test`
`a_tick_after_a_restart_is_never_earlier_than_the_ticks_before`: no tick earlier than one already seen, across the start,
every rest and a restart).
CU5 A call step costs no simulated second (the parity runner under the asked clock). Every step but `ticks`, a forward
`at` and a start's or restart's rest settles calm (`hostsim_settle_calm`): it never moves the wall to a due second, since
a real host answers in milliseconds and does not wait for the next periodic wake. `ticks n` runs its seconds; a forward
`at` stalls the host to its time and settles calm there; a start's and a restart's rest chases the wakes they ask
(that time is real). A call still unanswered when the host is calm settles on until its answer. Everything else of CU4
stays (boot at T-60, forward only, the never-earlier test, dense untouched). Measured on the trial: none of CU4's 3,103
generated entries is needed any more, so their nine area commits are reverted; the harness plumbing and
`tools/parity/settle` stay.
CU6 Four runner and tool rulings after CU5 (the parity runner under the asked clock). (1) End settle: before the host
stops, the runner settles once more with `hostsim_settle`, bounded like a start's settle, and stops with `E_SETTLE` at
the limit: a real host keeps running, so the state is read after its due work. (2) Boot lead: records written during a
start's rest at T-60 are their own explained class in `tools/parity/settle`, never an exact match: only a stamp written
inside the start rest and moved back by exactly the boot lead qualifies; the lead stays at T-60 and no product code
changes. (3) A forward `at`: if a case tests a refusal while the keys are stale, that case keeps it; otherwise the
landing may chase its overdue wakes once, measured against the calm landing (the measurement is in the P751 notes;
calm landing stays because every chase variant measured lower). (4) Poll phase: a series of exchanges of one service is
accepted only as the same calls in the same order, each shifted by one constant offset; a reorder across services only
between two GET reads (CU1); one extra or missing poll only at the series' edge, explained by that offset. Anything
else stays a leftover for the lead.
CU7 (1) A sign-in check that arrives while a keys fetch is in flight waits for that fetch, bounded by the fetch's own
timeout, and is refused only if the fetch fails or times out: a product finding, P767 (post-cutover, with P766; plan
in `plan/wave5/p767-signin-waits-for-fetch.md`). Until then `new_access` (1) and feedback get and list stay failing,
marked P767, not re-pinned. (2) casecmp accepts a line one side lacks only through an entry that names an explained
class of `tools/parity/settle` (`poll-edge`, `restart-cut`); no generic missing-line acceptance. (3) Restart cut: a
status-0 exchange at the restart, the same exchanges shifted one place after it, explained only when the cut call is
retried after the restart with the same method and path and the case's final state matches the golden. (4) The d1 and
remaining iCash leftovers are gone through case by case: a class only where one fits exactly, else listed for the
lead. The two iCash lists are two series (two clocks), so a poll series is one call.
CU8 (1) d1 want_restart: does the interrupted restart pull resume after its back-off; if never, P769. (2) d1's extra
unanswered poll is a harness artifact; measure a harness that answers a repeated `changed` poll with its no-change
answer, no class that accepts the cascade; the lead rules on the numbers. (3) Extend boot lead to a timer series only if
every value moves by exactly the lead; else list the deviations. (4) A remainder with one named cause per second may be
a `lead` entry (CU8 reference and written cause), at most five in the trial. (5) phase3_replay under load is P768's
cost.
CU9 (1) Head-of-line blocking of D1 streams is a product defect: P769 (post-cutover), a failing stream backs off on its
own; a regression only if the old app did not block (it did). (2) Find where outcall pacing comes from; fix it if it is
the runner, bring it to the lead with the line if it is product code. (3) d1_new waits for point 2; a strict class is
prepared, not applied. (4) The lead entries stay until point 2 is settled.
CU10 (1) Pacing is accepted for the cutover; login_retries is the third lead entry (three of five cases). (2) P770,
post-cutover after P766 to P769: outside calls back to back, a per-service minimum interval of 1 s by default, set by
events; its acceptance check is that the three lead entries become plain matches. (3) unanswered-repeat is approved
for d1_new as written and applied now. (4) P769 stays post-cutover.
CU11 (1) The lead cap counts cases; keep it. (2) unanswered-repeat's neighbour is the nearest same-call poll on either
side that is not the cold pull's empty-cursor poll; nothing else loosened, one per case. (3) Boot lead reads a
formatted minute only when it equals the floor-to-minute of the exactly shifted boot-rest time. (4) want_restart is the
fourth lead entry (CU9 point 1, P769); four of five used, nothing new without the lead. (5) P767 stays failing and
marked, a cutover known issue fixed after the cutover by the driver hold.
CU12 (1) The want_restart widening (one-side none against an exchange, cross-call pairs) is confirmed inside the lead
class only; each lead entry names every line explicitly, and casecmp refuses either form outside a lead entry. (2)
pull_cold and website_missing stay failing; the fifth lead slot stays free. (3) The P751 summary heads
p751-wake-clock.md. (4) P751 is made merge-ready on wave5's tip as sb1/P751-ready; the lead decides the merge with the
cutover order.
CU13 (1) "Outside a lead entry" meant only the new widened forms; earlier classes keep theirs. (2) loggen_smoke_new is
the fourth P767 target; P767's acceptance includes a byte-identical smoke transcript. (3) wave5 fast-forwarded to
6cb037a4, the cutover candidate; readiness note plan/wave5/cutover-readiness.md. (4) phase3_replay's 8.9 to 9.0 s
alone is the first post-cutover item, P768 first; the timeout is not raised.

## CW (P767, sint2, 2026-12-12; the letter may be renumbered at merge)

CW1 The 10 s wait of a request held for the keys is counted in mono time: the loop's away time is not added to it
(unlike the read and hold deadlines), so a held client never waits past 10 s for a fetch it does not control. The
deadline only bounds the wait; the release normally comes when the fetch ends.
CW2 Bytes a client sends after a held request is whole are read and discarded, as in WAITING; an end of stream marks
the peer done and the request is still answered.
CW3 The demo has no `signin.hold` row, so holding stays off there (0, today's behaviour); only the club holds.
CW4 (lead) A marked pace age (`start_fresh`, `ok_fresh`, `failure_fresh`) grows by the next tick's `missed` seconds,
without the tick's own second; before it stayed as it was. With an unknown kid and 61 s since the last start, a key
fetch is the right behaviour, so `new_access` `scripted_answers_reach_the_key_fetch` is re-pinned: the default keys
rule is used once (was 0); the scripted answer is still used once and the transcript lines are unchanged.

## CW5 to CW7 (cutover findings, lead, 2026-12-12; written by sint2; CW1 to CW4 are P767's)

CW5 (Viva echo) Viva's transaction list carries `MerchantId` in every row, and the echo check searched every secret held
for `www.vivapayments.com`, the merchant id included, so the first production sales pull was refused (`answer refused
(203448 bytes)`) and the sales window never advanced. A new template kind `CRED_IDENTITY` (15) names an identifier the
service itself sends back: it is filled exactly as `SECRET` from the host's configured secrets, but the driver leaves
its raw value out of the echo index, and alone it marks no secret form. Everything else stays searched: every other
held secret (the API key, captured tokens, secrets not sent in that exchange) and every marked form, so the base64 of
`merchant:key` in the Basic header still refuses an answer. Only Viva's merchant id at `www` is an identity; the account
client id at `accounts` stays `SECRET`. "Search only the key sent" was rejected: the merchant id is sent in every
classic call. The class travels in the `outcall.request` event the module writes, so no settings kind, plan pin or
credentials-file change. Test: `apps/club/app` `club_viva_echo_test` drives the real Viva templates through the real
driver (fails on 95c1b267; in the app package because a module test may not reach `lib/drv`).
CW6 (iCash vanished receipts) After every restart, old and new alike, `icash_sync` (old `icashsync`) starts with an
empty fetched ring, lists the open receipts, finds receipts that money still holds as `OPEN` but iCash no longer lists
(production: six from 2026-12-01 to 05), and asks `get-operation` for each; iCash answers HTTP 200 `{"status":0,
"error_message":"Wrong value for OperationID"}`, which was `API_ERROR` `REFUSED`, so each took 3 refusals
(`ICASH_SYNC_HEAD_ATTEMPTS_MAX`) with the 60 to 900 s back-off in front of every new receipt: about 3.5 hours of no POS
pull per restart (production 2026-12-12: the new binary's 15:26Z to 15:33Z refusals, and the old binary after the
rollback, "last failure 17:42: refused by the outside system; skipped records 1"). Now `get-operation` answered with
exactly that message is an absent receipt: `OK`, `skipped` 1, no row, settled at once with no back-off; the attempt cap
stays for every other refusal and every other operation; list ordering is unchanged. It goes into the cutover build.
Test: `icash_parse_receipts_receipt_test` `an_unknown_operation_id_is_an_absent_receipt`, from the recorded answer.
Withdrawn first form: "the converter carries the old fetched ring and `icash_sync` keeps it across `rt.started`". The
old binary does not keep it either: `tools/dump/old` requires every old sync slice to be all zero after replay
(`dump_old_sync.c`), and on the real final log of 2026-12-12 `old.dump` has `sync.icash initial=1`; old `icashsync`
folds only its own call records, which are not in `club.dlog`. So port.md D14 ("sync states start empty", "reset on
it, as today") is right as written and is not changed.
CW7 (recorded-answer rehearsal) `rehearse.sh` gains a required step: the new binary, on its own copy of the converted
file, with the real credentials file and no network, is given recorded real answers (Viva transactions, iCash
`get-operation` and the listings) through the scripted transport of `tools/parity/new` (`parity_new recorded`); it
passes only when no answer is refused by the echo check, no scripted answer is left unused, and POS receipts flow
within 2 minutes of the start. The live read-only window is declined (iCash session risk). As built (step 8 of
`deploy/wave5/rehearse.sh` in simple-private, required; `deploy.sh` builds `//tools/parity/new:parity_new` beside the
cutover binary): a set is `answers.list` plus `bodies/`, `{{NAME}}` in a body filled from the credentials file at run
time (filled copies removed after the run, values never printed, a leak count over every output). The default set
`deploy/wave5/recorded` holds the recorded `get-operation` body of 2026-12-12 (row 18168) six times, a Viva transaction
row carrying `{{VIVA_MERCHANT_ID}}`, and invented menu, wallet and receipt bodies; the cutover answers themselves were not
kept (the Viva refusals stored no body, the others went to blobs on the VM), so a set captured from the VM's blobs can
be added under `$W5_WORK/recorded`. The step passes only when `parity_new recorded` exits 0, `sync.status` after 120
case seconds shows POS with a successful pull and `last failure none` (a receipt listed in the first pass is fetched
behind the six vanished ones), and Viva has a successful pull. On 95c1b267 it fails both ways with the real
credentials file: `answer refused (407 bytes)` at `www.vivapayments.com`, POS `refused by the outside system`, 4
answers never asked for.

CW8 (Viva account keys mean feature off) The venue's credentials file, here and on the VM, has no
`VIVA_ACCOUNT_CLIENT_ID` or `VIVA_ACCOUNT_CLIENT_SECRET`. The old binary refused an account call at build without both
keys (`vivawire` `account_on`), so it never reached `accounts.vivapayments.com`. The new binary planned the token call
once a sales pass finished, wrote `outcall.request`, and the driver refused it unfilled ("the authorization could not
be filled (no secret)"), then switched the account off for 6 h and tried again after every start and every 6 h. Cutover
parity (lead, 2026-12-12): a missing optional key means the feature is off, with no failed request, no refusal, no
notification and no sync-status failure. As built: `viva.account_set` (12305, 8 bytes, `keys` 0..1) is appended to the
Viva catalog (one lock line, head of eighteen) and to Outside's inputs (fourteen); `viva_sync` folds it into
`account_keys` (a reserved byte of `viva.sync`, still 552 bytes, kept across `rt.started`), and neither the pick, nor
the need, nor an open account pull goes on without it. The club's venue settings gain row 4 (`ROOT_SETTINGS` and
`CLUB_SETTINGS` 5): `keys` 1 only when both keys are given for `accounts.vivapayments.com`, posted only when that
differs from the fold, so the venue's start posts nothing and its event stream is unchanged. The club plan grows by one
kind and one reference (509, 975). Tests: `parity_new` `without_account_keys_a_whole_pass_asks_no_token` (a whole Viva
pass in recorded mode with a credentials file without the account keys: no `accounts.vivapayments.com` line, every
answer used; fails before the fix), the viva_sync scene and pick tests, and the settings row on four credentials
files. Rehearsal step 8: an answer line starting `[NAME]` is used only when the credentials give NAME, so the real file
expects no account answers and the synthetic file (with invented account keys) still drives the token and account
search.
