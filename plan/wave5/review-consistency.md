# Wave 5 design: consistency review

*2026-12-02 · independent review of `plan/wave5/runtime.md`, `host.md` and `port.md` against `plan/wave5.md`,
`docs/architecture.md` and `plan/gate-events.md`*

## Verdict

**Phase 1 cannot start as designed.** T510 freezes the contract header at merge (frame §3), and host.md and port.md
need things the header, the declaration types and the wiring check do not have: scratch memory, a blob window,
per-instance kind numbering for generic modules, a start event, system-scope selectors and a driver inlet that
returns a sequence number (findings 1 to 5). runtime.md must change first. Then the lead records the rulings in
`decisions.md`, and host.md and port.md are brought in line (findings 6 and 7). T513 (`rawfile`) uses only
`ev_head` and can start now. No other task should start yet.

Findings: 7 blockers, 16 major, 7 minor.

## Findings

### 1. blocker: the frozen contract header lacks what host.md needs

- runtime.md §3.1 (lines 153–185) defines `ev_out` as `{reserve, commit, host}` and `ev_view` as
  `{states, state_bytes, count, reserved}`. It is frozen once T510 merges, in round 1.
- host.md §0.2 assumes things the header does not have:
  - A2 / Q1 (lines 37, 1847): `ev_scratch(out, &bytes)`. The HTTP, MCP and argument modules depend on it (D15,
    line 64).
  - A9 / Q6 (lines 44, 1852): a blob window in the view.
  - A1 (line 36) names the header `lib/rt/contract/contract.h` with the entry point of architecture §4.1. runtime.md
    has `lib/rt/evcontract/evcontract.h` and a descriptor export (decision 16).
- runtime.md never mentions scratch or blob reads; §7.6 (line 2218) leaves blobs undesigned.
- Generic modules also need their own instance's kind base (finding 2), and only the header can carry it.
- **Resolution (runtime.md, before T510):**
  - add `scratch` to `ev_out` (a function pointer behind an inline `ev_scratch`), sized by a new `scratch_bytes`
    in `ev_module` and zeroed after each call;
  - add a blob-window function pointer to `ev_view`, or rule blobs out of phase 1 to 4 and say so in host.md;
  - use `ev_view.reserved` for the instance's scope base (finding 2);
  - host.md: change A1 to the runtime path and the descriptor shape.

### 2. blocker: generic per-subsystem modules and library-defined entries do not fit the kind and catalog model

- In runtime.md, kinds are `scope × 4096 + index` (decision 4). They are written into each module's handler table
  as compile-time constants (§4.2, lines 1565–1573).
- An entry must be named `<last part of its catalog name>.<word>` and a module `<subsystem>.<word>` (line 411).
  These are checked by `EVCAT_ENTRY_NAME` and `EVWIRE_NAME`.
- Shared instances are not built (decision 31), and runtime.md defers them to "phase 2" (line 2378).
- host.md builds exactly those things:
  - `lib/mod/timer`, `declare`, `unwrap` and `outcall` run "one instance per subsystem" (D5, D11, D14, D18; §2.4).
  - Entries defined once in a library header (`sock.*`, `timer.*`, `clock.*`, `blob.*`, `console.*`,
    `outcall.*`, `https.*`, `call.request`, `reply.rows`, `declare.*`, `caller.*`, `keys.*`, `setting.values`)
    are listed "in the catalog of every subsystem that uses them" (A7 / Q2, line 42).
  - `mcpserve` and `endpoints` must consume `reply.rows` and `declare.row` coming from every subsystem of every
    system. Each arrives under a different foreign index, so a fixed handler table cannot name them.
- Neither host.md nor port.md mentions foreign catalogs or routes at all (grep finds none).
- So nobody designed how a generic module learns its kinds. Nobody designed how one instance's `timer.after`
  avoids reaching every other instance in the same system queue (architecture §3.2: "reaches the instance on that
  bus"). And no name rule admits `timer.after` in the catalog `venue.calendar`.
- **Resolution (runtime.md):** add instancing. The generic module would:
  - declare kinds relative to its own scope (for example `EV_SELF(index)`);
  - have `evplan` relocate them per subsystem;
  - get the base through `ev_view` (finding 1).

  Also add:
  - library catalogs whose entries keep their library name and hash in every catalog that lists them, exempt from
    the prefix rule;
  - a "many-to-one" route form, so Front can fold one entry from N subsystems as one kind;
  - a statement in host.md listing, per generic module, which routes and foreign entries an application declares.

### 3. blocker: no start event, and runtime forbids handling runtime kinds

- host.md A5 (line 40) needs `host.started` in every system after replay. It is used by `declare`, `timer`,
  `outcall` and `mcpserve` (§2.4) and by the start sequence (§7.1 step 5).
- port.md R5 (line 809) and D13 (line 48) need it to reset the sync states.
- runtime.md:
  - writes only an OPEN *record* (decision 25), not an event;
  - its runtime catalog has only `rt.step_refused` (lines 616–626);
  - wiring rule 9 `runtime-kind-emitted` (line 2035) refuses any module that handles a scope-0 kind.
- **Resolution (runtime.md):**
  - append `rt.started` to `rt` (`runtime.lock` grows);
  - have `evhost_open` run it as one input step per system after the OPEN group;
  - let rule 9 allow handling of entries marked consumable;
  - add the recovery and replay rules for it.

### 4. blocker: the driver↔core interface is not the same on both sides

| host.md | runtime.md | Conflict |
|---|---|---|
| `drv_inlet_t.push(core, input, &seq)` returns the input's `seq` (A3, Q5, lines 38, 404); `conn` = that `seq` (D2, line 51; §6.1 step 3) | `evhost_push` returns an `evhost_rc` only (line 1102); the input is numbered "when the step starts" (decision 7, line 46), which is after the push | The number does not exist at push time. Numbering at push would break "file order equals sequence order" and the recovery rule `EVHOST_SEQUENCE` |
| `drv_input_t {uint32_t scope; uint16_t kind; …}`, bindings by `(scope, kind)` (lines 391–419) | `evhost_input {uint16_t system; uint16_t kind; …}`; a kind is already scoped inside its system | "scope" is undefined against the runtime's system index |
| `bool drvloop_outlet(void *loop, uint32_t scope, head, payload)` (line 458) | `void deliver(void *context, uint16_t system, head, payload)` (line 1054) | Different signatures. Delivery covers declared outlets only (decision 11), and host.md never says that every bound kind must be listed in `ev_system.outlets` |
| `DRV_FULL` exists | `EVHOST_FULL` when the inbox is full | No driver says what it does on FULL (retry, drop, close). A push from inside `deliver` (the HTTPS `BUSY` answer in `take`, line 700) is not addressed by runtime.md |

- **Resolution:**
  - runtime.md keeps decision 7 and adds `evhost_starts(host)` (the count of OPEN records).
  - host.md makes `conn` a driver value (start number, counter), stored in `sock.received`, and adopts the
    runtime's `(system, kind)` and outlet signatures.
  - host.md lists the outlets each system must declare and states the FULL behaviour per driver.

### 5. blocker: reads across subsystems (port.md needs what runtime.md forbids)

- runtime.md decision 2 (line 41) and wiring rule 13 `read-outside-subsystem` (line 2039): a module reads only
  selectors of its own subsystem.
- port.md is built on the opposite:
  - D5 (line 40) and R2 (line 806) call for "system-scope selectors … readable by every subsystem". Examples:
    `people/state` "system scope, because shifts, contracts … read it" (line 215), and the §2.1 rows (`recon` reads
    five states, `monthcheck` seven invoice selectors).
  - The copies live in `systems/<Y>/copies/<name>` (D1, line 36).
- In runtime terms `copies` is a sixth subsystem. Venue (calendar, people, reservations, staff, feedback) and Money
  (money, pos, bank, invoices, books) already have five, and `EV_MAX_SUBSYSTEMS` is 5 (line 234; architecture §3.1).
- **Resolution (lead, then runtime.md):** rule on gate-events §8 question 2 before T514. Either:
  - (a) adopt port.md D5. runtime.md then adds a selector visibility `system` (folds external kinds only, readable
    by any subsystem, not counted as a subsystem) and changes rule 13. port.md moves the copies into that form.
  - (b) keep runtime decision 2. port.md must then redesign §2.1, with one copy per reading subsystem, and must
    still fit the copies under five subsystems.

  Recommended: (a).

### 6. blocker: argument checking, the request path and who declares families (host.md vs port.md)

- **Argument checks:**
  - host.md D6 (line 55) and §4.9: `mcpcall` applies the field table (trim, ranges, checks) and emits argument
    errors itself (line 1549), before any request reaches the subsystem.
  - port.md H2 (line 816), D7 (line 42) and the `people` catalog (lines 222–240): the MCP module passes "raw values
    with a status per field, strings untrimmed". The subsystem checks in the old order and answers
    `people.answered` with outcome "bad arguments".
- **Request kinds:**
  - host.md D11 (line 60): Front emits only the envelope `call.request`, and `unwrap` re-emits the typed kind
    inside the subsystem.
  - port.md's catalog: request kinds go "Front → Venue" (lines 229–233), as Venue-owned external entries emitted
    by Front.
- **Entry names and shapes:**
  - host.md §5: `people.list_asked`, `remove_asked`, `remove_answered`, `refused`, with `call_prefix_t` first.
  - port.md §4.2: `people.list`, `remove`, `rejected`, `answered`, carrying "caller" and status bytes.
- **Families and actions:**
  - host.md D19 (line 68): declared by Front's application table.
  - port.md (lines 217, 273, 815): each subsystem's `endpoints` module declares its family and action rows.
- **Resolution (lead):** pick one model before T532 and T553 (host) and T551-people-catalog (port).
  - Recommended: host.md's argument tables (generic, one place), extended with the per-field old texts and order
    that port.md risk 1 asks for. Plus host.md's envelope, and port.md's closing `answered` (D7).
  - port.md rewrites the people catalog and handler rules to match.
  - Families: keep host.md D19 (Front declares). port.md's `endpoints` tasks then declare tool rows only.

### 7. blocker: the caller conversation is designed twice, incompatibly

- host.md D12 (line 61), §3.2 and §6.1: `lib/mod/mcpcall` folds a caller directory from `caller.known` and
  `caller.gone`, parks the call with `mcp.parked`, sends `caller.ask`, and resumes on `caller.known` or
  `caller.refused`. These are library entries emitted by `people`. host.md's phase 2 exit test
  `sample_unknown_caller_is_added_then_served` uses this.
- port.md D21 (line 56) and §4.3:
  - `systems/front/copies/people` folds `people.added`, `named`, `email_set` and `removed`;
  - `systems/front/access/callers` sends `people.add_caller` and waits for `people.answered` or `people.rejected`
    (T553-front-peoplecopy, T554-front-callers).
- The two need different Venue entries, different Front modules and different texts paths.
- **Resolution (lead):** keep one.
  - Recommended: host.md's protocol, owned by generic code.
  - port.md drops `front/copies/people`, `front/access/callers` and `people.add_caller`. Its people handler
    answers `caller.ask` with `caller.known` or `caller.refused` and emits `caller.known` and `caller.gone` on
    every email change.

### 8. major: task ids clash between host.md and port.md

- host.md uses T530–T557 (line 1809 onward). port.md reserves T550–T559 for phase 3 (line 585) and uses
  T550–T557 (lines 598–614).
- port.md's phase-4 catalogs depend on "T557 (go)" (for example line 625). That id is host.md's phase 2 exit task
  as well as port.md's people measurement.
- port.md line 422 says `parity.md` is "created by T556-people-parity". host.md's T556 is `lib/sim/hostsim`.
- **Resolution:** renumber port.md's phase 3 tasks to T558–T559 plus a new block, or renumber host.md to
  T530–T549. Give the lead one id table for the wave.

### 9. major: drivers that parse and decide, against frame §3

- The frame (§3, lines 58–59) and architecture §12.1 (line 701) say: "A driver … parses nothing and decides
  nothing. Framing … is the most it does."
- host.md does more than that:
  - D1 (line 50) and §6.1 step 2: the socket driver calls `lib/edge/access`. That code parses HTTP (chunked
    decoding), checks the token against key state read "through the core" from Front's `access` selector, strips
    headers and writes a canonical request.
  - D7 (line 56) and §4.4: the HTTPS driver runs capture rules (`cred_take`, JSON pull parsing) on answer bodies
    and masks them.
- Architecture §9.6 proposes the edge check, so this is a real tension between the frame and the design, not an
  oversight. Still, no file records it as an exception.
- **Resolution (lead):** record in `decisions.md` that edge libraries (`lib/edge/**`) and capture rules are the
  only parsing allowed in a driver's call path. They must be pure, fuzzed and gated as libraries (host Q7).
  host.md states that the edge's reads of Front state happen only between steps.

### 10. major: the hand-written glue breaks the rule table

- runtime.md §5.2 (lines 1978, 1980) fixes the dispatcher and the fold dispatcher as one `switch` with
  `case K: if (head->len >= …) f(…); return;` per kind.
- The gate counts cyclomatic complexity as `1 + if + case + …` (`gate/docs/structure.md` line 53), so each kind
  adds 2.
- A module that handles 5 kinds is at 11, above the frame's limit of 10. At 3 lines per case it also passes the
  20-line body above about 6 kinds.
- Most port.md handlers take 6 to 21 kinds (for example `shifts-handler` 10 requests, books 21, `pos/tools` 10),
  and `mcpserve` subscribes to 6 or more.
- `tools/evborders.py` `glue-shape` (line 2103) would then reject any split.
- **Resolution (runtime.md):** either declare the glue files generated code, exempt from the function limits as
  gate-events G4 output will be, or fix a split shape (one dispatcher per group of at most 4 kinds, chained by
  kind range) and teach `evborders` the shape. Decide before T521 and T525.

### 11. major: module tests cannot reach the state they read

- runtime.md's border check `test-reaches-component` (line 2094) says a module's test may not depend on another
  module.
- `evtest` plans a whole `ev_subsystem` (line 1300), so the selector a handler reads must come from a module
  linked into the test.
- port.md splits every subsystem into separate `state`, `handler`, `watch` and `view` modules (§4.1, lines
  181–186). So every handler, watch and view test must link the state module, which is a finding on every port
  task.
- host.md's `viewfx` (line 1591) assumes a "recording `ev_out`". `evtest` does not offer one.
- **Resolution:**
  - runtime.md allows a test to depend on modules of its own subsystem (not of others), or adds to `evtest` a way
    to register a bare selector state by name.
  - host.md uses `evtest_deliver` instead of a recording `ev_out`.

### 12. major: host.md payloads cannot be written as catalog entries

- runtime.md's `ev_field` (lines 290–299) and the `evlock.py lint` rules (line 2061) accept scalar and scalar-array
  members only: `uint8_t` to `int64_t`, with the row name equal to the member name.
- host.md embeds structs and `char` arrays in entries:
  - `call_prefix_t call` first in every request (lines 965–970, 1278–1288);
  - `caller_block_t` inside `mcp.received` and `mcp.call` (lines 220, 228), whose `char kid[128]` and
    `char email[256]` (lines 1236–1237) are not `uint8_t`.
- **Resolution:** runtime.md either allows a nested fixed struct (flattened by the scanner with dotted names,
  hashed the same way in C and Python) or forbids it explicitly. host.md then writes its payloads with `uint8_t`
  arrays and flattened prefixes.

### 13. major: the border check's paths and allowlists exclude host.md's code

- runtime.md `tools/evscopes.toml` (lines 2072–2081) lets modules use `lib/rt/evcontract`, `lib/rt/evdecl`,
  `lib/base/core`, `lib/fmt` and `lib/ds`, and scopes only `systems/<S>/<B>/<M>` (line 2083).
- Every view and every subsystem that declares tools depends on `lib/view/rows` and `lib/view/declare` (host.md
  D20, line 69; §9 `sample_has_no_tool_code`). That is a `module-reaches-host` finding.
- The generic modules under `lib/mod/` sit outside `systems/`, so `evborders` never checks them.
- port.md's `systems/<Y>/copies/<owner>` parses as subsystem `copies` (finding 5).
- `tools/evscopes.toml` must list the four new systems and the application, but no task in any file owns those
  edits. It is T525's path.
- **Resolution:**
  - runtime.md adds `lib/view` to `module_may_use` and a scope kind for `lib/mod/**` (module rules) and
    `lib/edge/**` (driver-only library), and fixes the copies path once finding 5 is ruled;
  - port.md assigns the `evscopes.toml` edits to a named task per system.

### 14. major: nobody designs the first application's composition

- host.md §7.1 (line 1675) says the new binary is `systems/club/root/simple`, "(phase 3, port.md)", and that it
  opens "the four systems with their subsystems, modules, constant declaration tables and catalogs".
- port.md:
  - D1 (line 36) says `systems/club` is not edited;
  - T598-remove-base (line 783) deletes `systems/club` entirely, which would delete that binary;
  - has no task that writes the club's root, the four `systems/<S>/system` declarations, the application's
    routes, the four foreign catalogs with their locks, Front's `http` and `mcp` subsystems (instances of host.md's
    generic modules) or the bindings table.
- T554-parity-new depends on "HOST: composition root in simulation", but host.md delivers only the sample's root
  (T557).
- **Resolution (port.md):** add phase 3 tasks for:
  - `systems/front/{http,mcp,access}` wiring;
  - `systems/<S>/system` and `systems/<S>/foreign` per system;
  - an application root outside `systems/club` (for example `systems/simple/root`), with its wiring test and
    binary.

  host.md then corrects the path in §7.1.

### 15. major: needs that fall between the files

| Need | Who asks | What the others provide |
|---|---|---|
| A stored per-second clock event to every subscribing system, plus one after each writing request (D23) | port.md R10 (line 814) | runtime.md: nothing. host.md: one-shot wakes through `timer` (D18) only |
| A view that sees the request behind a closing `answered` (to print, for example, which fields an update gave) | port.md H4 (line 818) | runtime.md has no read by `cause`. host.md's views use only the answer event |
| Front's key fetch: the codec that consumes `keys.wanted`, and the key-fetch status as external events for `outside/sync` plus a `sync.requested` input | port.md H10 (line 824), T581-outside-copy-front | host.md calls it "Front's key fetch (port.md, phase 4)" (line 373). port.md has no task for it and deletes `access/` in T597 |
| Outlets lost by a crash after the sync | runtime.md §7.6 (line 2213): "`plan/wave5/host.md` designs it" | host.md handles timers and `outcall` by `host.started` but says nothing general |
| A fixed delivery order across systems, and "copies updated before the next clock event" | port.md R3 and Q5 (lines 808, 796) | runtime.md alternates inbox and link cursor per system and takes systems round-robin (line 1153). A driver tick can overtake routed events |

- **Resolution:** the lead assigns each row to one file.
  - The tick and the delivery order go to runtime.md (or a decision that ticks are driver inputs pushed by a
    periodic clock binding).
  - The key fetch goes to port.md as a Front task, with host.md defining the status kinds.
  - The request-to-view link goes to port.md (copy the needed request fields into `answered`).
  - Outlet recovery goes to host.md.

### 16. major: the static step bound cannot hold a parse of an outside answer

- runtime.md caps `most` per emitted kind per handler call at 64 (`EV_MAX_MOST`, line 238; rule 2) and bounds
  every step statically (§6.1).
- port.md R9 (line 813) needs one parse to issue one command per record of an answer of up to 1 MiB
  (`APP_NET_BODY_BYTES`, `root/app/app.h` line 45). Its parse tasks (T582–T584) are sized on that.
- Reading such an answer also needs the blob window (finding 1).
- **Resolution:** port.md designs parsing as a walk of bounded steps (a parse cursor in state, re-armed by its own
  continuation event), or runtime.md raises the cap for declared worker modules. That choice must be made before
  the Outside catalogs are locked.

### 17. major: converted files do not pass the runtime's own replay

- port.md §7.2 (lines 463–467) gives converted facts `cause` = the `imported_call` seq, or 0.
- runtime.md §8.2 (lines 2265–2271): `evreplay` treats a cause-0 EVENT as an input and re-runs it. Such a record
  must be a declared input (`EVSTEP_NOT_INPUT`, line 979). A record with `cause` ≠ 0 that is not produced by the
  re-run step is `EVREPLAY_ORPHAN` or `EVREPLAY_DIFFERENT`.
- port.md also writes deliveries "right after" the origin event (line 451), but runtime.md requires a later group
  (decision 12, test `cross_system_events_arrive_in_a_later_group`).
- `<system>.imported_call` (D18) breaks the entry-name rule (finding 2).
- Recovery (`evhost_open`) would still pass, but no verification replay of a production file could ever pass over
  its converted prefix.
- **Resolution:**
  - runtime.md defines an imported range: an OPEN-like `IMPORT` record or a flag, before which `evreplay` folds
    and does not re-run.
  - port.md writes deliveries in the following group and puts `imported_call` in a named subsystem catalog.

### 18. major: the lake writer would read uncommitted records

- port.md §8 (line 529) says the lake writer "reads only whole records whose checksum is good and stops at the
  last one".
- In runtime.md a record is part of the truth only once its group's COMMIT is synced (§7.3). A torn group's
  records can have good CRCs and are cut at the next open, after which their sequence numbers are reused.
- **Resolution (port.md):** the lake writer reads through `rawfile_open` with `read_only`, which visits committed
  groups only. Its cursor is the last committed record.

### 19. major: constant selectors do not exist

- host.md A8 and Q4 (lines 43, 1850) and T548 (line 1829) need a selector with initial content and no fold, for
  the declaration tables (D5).
- runtime.md: a zeroed state is the empty state (line 419), and a NULL `fold` is `EVWIRE_ARG` (line 2027).
- **Resolution (runtime.md):** add `const void *initial` to `ev_selector`, allow a NULL fold with zero kinds, and
  copy `initial` at plan build and at every refold.

### 20. major: books exceeds the module cap once host.md's per-subsystem modules are added

- port.md §4.5 (line 335) plans 19 modules for books: "(19 modules, cap 20)".
- host.md adds `declare` and `unwrap` to every subsystem that declares tools, plus `timer` where a watch runs (D5,
  D11, D18). books would then hold 21 or 22, above `EV_MAX_MODULES` = 20 (runtime.md line 235; architecture §3.1).
- **Resolution:** port.md counts the generic instances in every subsystem's module total and re-splits books
  (for example, `monthend` as its own subsystem, which in turn needs finding 5 resolved).

### 21. major: the sample application is in two places

- runtime.md places the sample at `systems/demo_kiosk`, `systems/demo_tally` and `systems/demo_root` (lines
  91–103) and recommends keeping it (Q3).
- host.md §9 (line 1787) and T557 (line 1838) use `systems/sample/front` and `systems/sample/root/sampled`, which
  are not in `evscopes.toml` (`target-without-scope`).
- host.md also gives the counter subsystem two tools, a view and declarations, which edits runtime.md's T520 and
  T521 paths and grows the `tally.counts` lock. It also adds a "minimal directory" system. None of these paths are
  in T557's list.
- T557 is also several modules in one task.
- **Resolution (host.md):** use `systems/demo_front/<subsystem>/…` and `systems/demo_root`, and split T557 into
  one task per module: counter declarations, counter view, directory, Front wiring, root and exit tests.

### 22. major: host.md edits the old code that port.md keeps as an untouched oracle

- port.md D1, D2 and Q8 (lines 36–37, 799) say old code is frozen and changes only for production fixes.
- host.md:
  - T535 (line 1816) moves `systems/club/access/tokencheck` and `keywire` and edits the BUCK files of their old
    dependents;
  - T539 (line 1820) edits `systems/club/root/app/src/credentials.c`;
  - its batch order runs T535 and T539 together (line 1841), and both touch `systems/club/root/app`.
- **Resolution (host.md):** copy `tokencheck`, `keywire` and `credentials.c` logic into the new libraries and leave
  `systems/club` untouched until phase 6. Or the lead records the exception and orders T535 before T539.

### 23. major: "one task, one module" (frame §2) is broken in all three files

The tasks that span more than one module:

| File | Tasks |
|---|---|
| runtime.md | T520 (three catalogs) and T523 (three directories) |
| host.md | T533 (`lib/view/declare` and `lib/fmt/hmac`), T535 (three modules and old BUCK files), T539 (a library and the old app) and T557 |
| port.md | T552-dump-frame and every `dump` and `convert` task (two directories each) |

- **Resolution:** split each, or the lead records a standing exception for catalog-only and tool-only tasks.

### 24. minor: names in host.md do not match runtime.md

- host.md's typed view handlers take 3 parameters and no `head`: `on_people_list_asked(view, asked, out)`, line
  1514.
- runtime.md fixes `<module>_on_<event>(view, head, event, out)` (decision 18).
- **Resolution (host.md):** use the runtime shape and names (`<module>_read_<selector>`, `<module>_emit_<entry>`).

### 25. minor: false or unverified facts in port.md

- Line 20 says "`gate-events.md` says 338". gate-events.md §2 says 240 event types, the same as port.md, and 338
  appears nowhere in it.
- Line 16 counts 49 modules and lists items that sum to 50, missing the 4 connector modules. `inventory.md` §0
  measures 52 directories: event 24, tool 15, connector 4, wire 4, other 9.
- **Resolution (port.md):** take these counts from `inventory.md`.

### 26. minor: port.md's library removal list conflicts with host.md

- port.md T599 (line 561) "expects" to remove `lib/fmt/mcp`, `lib/fmt/httpsrv` and `lib/fmt/claims`.
- host.md keeps them: `mcpserve` renders through `lib/fmt/mcp`, the edge and `http` use `httpsrv`, and
  `lib/edge/tokencheck` uses `claims`.
- The removal is decided by a dependency query, so nothing breaks, but the list misleads.
- **Resolution:** port.md drops these three from its expected list.

### 27. minor: the clock driver's rule contradicts itself

- host.md §4.5 (line 747): "One wake per (scope, token); a new `clock.wake` for the same scope replaces the
  earlier one."
- **Resolution (host.md):** say one wake per instance, keyed by scope.

### 28. minor: the 24,000-byte text budget is not carried

- port.md H4 (line 818) asks that "the 24,000-byte budget [stay] unchanged". `*_TEXT_BUDGET = 24000` exists in
  seven tool modules (for example `invtool.h` line 15).
- host.md's rows allow 65,488 bytes and never mention the cut.
- **Resolution (host.md):** state that views keep each tool's budget and its "more" text, and that `reply_emit`
  does not replace them.

### 29. minor: operator-visible changes nobody lists

- The serving line `events replayed N, torn bytes cut T` (host.md §7.1 step 7; today `clubd/src/main.c` line 213)
  would now count every stored event, not durable facts.
- The conformance idle check reads `$DATA/club.dlog` (`tools/mcp-conformance.sh` line 2319). No file names the new
  raw event file.
- `clubd import` is dropped (port.md Q2).
- **Resolution (host.md §1.1):** list these, with the file name chosen.

### 30. minor: model choice

- host.md T551 (`lib/mod/http`, a parser that decides 403, 404, 405 and 503, with a fuzz target) is marked Sonnet.
  Its peers `mcpserve` and `edge/access` are Opus.
- **Resolution:** Opus.

## Client-visible differences

- **Listed by the designs:**
  - host.md §1.1: the 61,440-byte body limit and 431 at 3,584 bytes; 400 for a call `id` above 256 bytes; 500
    after 10 s; four requests at once.
  - port.md §6.4: "could not be recorded" and "not available" texts become unreachable; notification numbering
    order (Q5).
- **Not listed anywhere:**
  - which error texts change if finding 6 is resolved either way. Under host.md the old per-tool check order holds
    only where a field table can express it; port.md's risk 1 says some cannot;
  - the extra delay of cross-system calls under load: a call now needs three groups with three fsyncs where today
    it needs one append;
  - per-second ticks stored (port.md D23) change nothing for clients but break the idle conformance check (Q1).

## Open questions put to the lead

| Source | Question | Recommended ruling | Reason |
|---|---|---|---|
| runtime Q1 | Export a `const ev_module` descriptor instead of `handle_event` | Accept; record it and tell the gate builders | One function name per module cannot link into one binary |
| runtime Q2 | Lock growth, row lint and border check as Python run by `wave5-check.sh` | Accept, as a required merge step | A `c_test` cannot read git history or `BUCK` files |
| runtime Q3 | Keep the sample at `systems/demo_*` after phase 6 | Accept; host.md must use the same paths (finding 21) | One reference application, not two |
| host Q1 | Scratch memory per handler | Yes, but in `evcontract` before T510 merges (finding 1) | The header freezes at merge; the parsers need an arena |
| host Q2 | Library-defined entries in many catalogs | Yes, with runtime-defined instancing and name rules (finding 2) | Without them generic modules cannot be written |
| host Q3 | `call.request` on every Front-to-system link | No: one envelope entry per target system, routed only there | Broadcast stores every call in every system and runs every `unwrap` |
| host Q4 | Constant selectors | Yes (finding 19) | The fallback is per-subsystem hand-written code |
| host Q5 | `push` returns `seq`; unsynced input is time 0 | No to the first (finding 4); yes to the second (runtime decision 8 already does) | Numbering at push breaks file order = sequence order |
| host Q6 | Blob reads through the view | Yes, decided before T510 (finding 1) | `ev_view` is frozen at merge |
| host Q7 | A G2 scope row for `lib/edge/**` | Yes, plus the decision of finding 9 | It is the only parsing in a driver's path |
| host Q8 | Accept the §1.1 differences | Yes | None is reached by today's clients |
| port Q1 | Per-second ticks vs timers; change the idle check | Keep ticks only if runtime.md or host.md designs their source (finding 15); the check change is the owner's | Ticks keep six watchers unchanged |
| port Q2 | Drop `clubd import` | Accept, with the owner's agreement | Seeding is done by the converter |
| port Q3 | Lake writer in C | Yes, reading committed groups only (finding 18) | One reader of the raw file |
| port Q4 | Keep `text_missing` | Yes | The old views show those records as incomplete |
| port Q5 | Accept notification order change | Accept; runtime.md must state the cross-system order (finding 15) | Round-robin is deterministic but not the order port.md assumes |
| port Q6 | Reads of other subsystems' selectors | System-scope selectors that fold external events, as a runtime feature (finding 5, option a) | Money needs them; copies as a sixth subsystem break the cap |
| port Q7 | Owner runs the real-log conversion | Yes | Production is outside every task |
| port Q8 | Old modules change only for production fixes | Yes, and it binds host.md T535 and T539 too (finding 22) | The old code is the oracle |
| decisions.md | House style as a gate judge | Owner's call; no design depends on it | Only where the check lives changes |

## Not checked

- I compiled nothing.
- I did not count the 1,141 old tool tests, the conformance script line ranges port.md cites, or most of
  inventory.md's per-module tables.
- I did check runtime.md's hash vectors, lock heads and CRC claims, and they are correct.
