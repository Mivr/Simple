# evstep: the step engine

`evstep` runs one step of one system to completion. Given a built plan (`lib/rt/evplan`), an area of bytes and one
input, it writes the input as a record at the end of the area, calls every handler subscribed to each record's kind
in the plan's fixed order, lets the handlers reserve and commit new records at the end of the area, checks and seals
what each handler call committed when the call returns, and folds each record into every selector that takes its
kind. It implements the module contract's `ev_out` (reserve, commit, scratch) and fills the `ev_view` of each call
(tail, blob window). When a handler breaks a declaration it refuses the step: the area is cut back to the input
record, one `rt.step_refused` record is added and the caller is told to rebuild state. It also folds one stored
record (`evstep_fold`, for recovery) and calls one handler alone (`evstep_call`, for the test bench).

The module does no I/O, allocates nothing, has no writable data and keeps no state between calls: the same input
against the same states gives the same bytes. `evstep.h` is a byte-for-byte copy of section 3.8 of
`plan/wave5/runtime.md`. Depends on `lib/rt/evplan`, `lib/rt/rawfile`, `lib/rt/evcat`, `lib/rt/evdecl` and
`lib/rt/evcontract`.

## Strictly defined C

- A record's head is read only after it is copied into a local `ev_head` (by `rawfile_parse`, or by `memcpy` of the
  32 head bytes, whose stored form is the little-endian image of `ev_head`; a `_Static_assert` refuses other hosts).
- Records are touched only through `rawfile_put_event`, `rawfile_seal`, `rawfile_parse`, `memcpy` and `memset`;
  nothing is read or written through a typed pointer into the area.
- States are touched only by the fold thunks of the plan and by `rawfile_crc32c` for the state check.
- Every index, count and length taken from a record or from the plan is checked in code before use (handler and fold
  rows against their counts and the `evdecl.h` caps, selector offsets against `state_bytes`, `len` against the row's
  `least`, reference indices with 64-bit sums). All size arithmetic that could wrap is 64-bit.

## One step (`evstep_run`)

1. Check the arguments, writing nothing on failure (table below).
2. Write the input record at `area->used`: an EVENT record, or a RECEIVED record when `origin` is set, with
   `seq = input->head.seq`, `cause = 0`, `time_us = input->head.time_us` and the payload copied from `input`; seal it.
3. For each record from the input to the end of the area, oldest first (FIFO = breadth first = `seq` order):
   1. parse it with `rawfile_parse` (structure and CRC) and copy its head into a local `ev_head`; a record that no
      longer parses refuses the step with `EV_REFUSED_SEAL_BROKEN`;
   2. for each handler reference of its kind, in the plan's order (instance order): with `check_states`, take the
      digest of every state object of the system; zero the module's scratch (`scratch_bytes` of the module only);
      set the instance view's `tail` and `tail_bytes` to the record's tail; with `engine->blobs` set, set the view's
      `blob` and `host`; call the row's thunk with the view, a fresh copy of the head, the payload in the area and
      the step's `ev_out`; clear `tail`, `tail_bytes`, `blob` and `host`; run the checks at return (below);
   3. fold the record into every fold reference of its kind, in selector order, each with a fresh copy of the head.
4. When no record is left, and only with `check_states`: parse every record of the step again, the input included;
   one that fails refuses the step with `EV_REFUSED_SEAL_BROKEN`.
5. On a refusal: zero the bytes of the step, write the input record again from `input`, add one sealed
   `rt.step_refused` record after it and return `EVSTEP_REFUSED`. Otherwise set `area->used` to the end of the
   last record and return `EVSTEP_DONE`.

### Argument checks

| Result | When (in this order) |
|---|---|
| `EVSTEP_ARG` | a NULL argument; a NULL or unbuilt plan; a system past the plan's systems; `scratch` not 8-aligned, or NULL with `scratch_bytes > 0`; `scratch_bytes` below the largest `scratch_bytes` of a module of the system; `area->bytes` NULL or not 8-aligned; `area->used` not a multiple of 8 or above `area->cap`; an `origin` whose system is 0 or the input's own system number; `seq` 0 or above `UINT64_MAX - EV_MAX_STEP_BYTES`; `payload` inside `[area->bytes, area->bytes + area->cap)` |
| `EVSTEP_NO_ROOM` | `area->cap - area->used < evplan_step_bytes(system)`, computed in 64 bits |
| `EVSTEP_NOT_INPUT` | a kind with no entry in the system; a driver input (`origin` NULL) whose kind lacks `EVPLAN_INPUT`; a routed input whose kind lacks `EVPLAN_ROUTED_IN` and is not `rt.step_refused` |
| `EVSTEP_INVALID` | the payload fails `evcat_layout`, or `evcat_values` unless `stored` |
| `EVSTEP_NO_ROOM` | the input record plus `EV_STEP_REFUSAL_BYTES` does not fit `step_bytes` (only a bench-mode plan, which does not check budgets, can reach this) |

### The step's `ev_out`

| Call | Effect, or refusal | When |
|---|---|---|
| `reserve` | `EV_REFUSED_OPEN_RESERVATION` | a reservation of this call is still open |
| `reserve` | `EV_REFUSED_UNDECLARED_EMIT` | `kind`, a slot relocated for the instance first, is not in this handler row's emits (after relocation), or has no entry in the system; an inert or past-the-end slot relocates to `EV_NO_KIND` |
| `reserve` | `EV_REFUSED_TOO_MANY_EMITS` | this call already committed `most` records of `kind` |
| `reserve` | `EV_REFUSED_BAD_LENGTH` | `len` outside `[fixed_bytes, fixed_bytes + tail_max_bytes]` of the kind's entry |
| `reserve` | `EV_REFUSED_OVER_BUDGET` | the record would pass `start + step_bytes - EV_STEP_REFUSAL_BYTES` |
| `reserve` | success | writes frame and head (`len`, real `kind`, `reserved` 0, `seq` 0, `cause` = handled record's `seq`, `time_us` = step time), zeroes payload and padding, returns the payload |
| `commit` | `EV_REFUSED_COMMIT_WITHOUT_RESERVE` | no open reservation |
| `commit` | success | closes the reservation; nothing is checked yet |
| `scratch` | — | the module's scratch, already zeroed for this call, and its declared size; `NULL` and 0 when it declares none |

After the first refusal every `reserve` returns NULL and every `commit` does nothing.

### Checks when the handler call returns

| Check, in order | Refused with |
|---|---|
| a reservation is still open | `EV_REFUSED_OPEN_RESERVATION` (`emit_kind` the open record's kind) |
| every committed record, in commit order: head as reserved (`seq` 0, `reserved` 0, `cause`, `time_us`), size inside the call's bytes, frame (`rawfile_parse`: type, system, sizes, zero padding), `evcat_layout`, `evcat_values`, its kind declared and counted against `most` again, and the count of records equal to the commits | `EV_REFUSED_INVALID_EMIT` (`emit_kind` the failing record's kind) |
| with `check_states`: the state digest differs | `EV_REFUSED_STATE_CHANGED` |
| none failed | each committed record gets the next `seq` in commit order and is sealed |

Records are numbered and sealed while they are checked; a later failure discards them with the rest of the step,
so the result is the same as numbering after all checks.

## Refusals: cause and what the area holds afterwards

After every refusal the area holds exactly, from `result.start`: the input record (rewritten from `input`, byte for
byte the record of step 2) and one 80-byte `rt.step_refused` EVENT record, `seq` = input `seq + 1`, `cause` = input
`seq`, `time_us` = the step's time; every other byte the step wrote is zero. `result.records` is 2, `result.next_seq`
is input `seq + 2`, and the states have folded part of the step: the caller must refold the system.

| `ev_refusal` | Caused by | `module` | `kind`, `at_seq` | `emit_kind` |
|---|---|---|---|---|
| `EV_REFUSED_UNDECLARED_EMIT` | reserving a kind the handler row does not emit | the calling instance | the handled record's | the relocated kind asked for |
| `EV_REFUSED_TOO_MANY_EMITS` | reserving a kind already committed `most` times in this call | the calling instance | the handled record's | that kind |
| `EV_REFUSED_BAD_LENGTH` | reserving a length outside the entry's range | the calling instance | the handled record's | that kind |
| `EV_REFUSED_INVALID_EMIT` | a committed record that fails a check at return (layout, values, non-zero reserved bytes or padding, a changed head) | the calling instance | the handled record's | the failing record's kind |
| `EV_REFUSED_OPEN_RESERVATION` | reserving while a reservation is open, or returning with one open | the calling instance | the handled record's | the kind asked for, or the open one |
| `EV_REFUSED_COMMIT_WITHOUT_RESERVE` | committing with no open reservation (twice for one reserve included) | the calling instance | the handled record's | `EV_NO_KIND` |
| `EV_REFUSED_OVER_BUDGET` | reserving past `start + step_bytes - 80` | the calling instance | the handled record's | that kind |
| `EV_REFUSED_STATE_CHANGED` | with `check_states`, any state object of the system changed during a handler call | the calling instance | the handled record's | `EV_NO_KIND` |
| `EV_REFUSED_SEAL_BROKEN` | a record of the step that no longer parses: when it is reached in the loop (any mode), or at step end with `check_states` | `EV_NO_INSTANCE` | the input's kind and `seq` | `EV_NO_KIND` |

`origin_seq` and `origin_system` are the RECEIVED input's origin, 0 for a driver input or `rt.started`. The refusal
payload passes `evcat_layout` and `evcat_values` of `rt.step_refused` (`reason` 1 to 9).

## What the engine guarantees to a handler

- It sees every state as of the record before the one it handles: the records of a step are processed in `seq`
  order, handlers before folds. Two handlers of one record see the same states.
- `head` is its own copy of the record's head; `payload` is the record's payload, `head->len` bytes, at least the
  row's `least`; the view's tail is the record's tail; scratch is zeroed and of its declared size.
- `ev_reserve` returns zeroed, 8-aligned payload bytes inside the area; the record carries the step's `time_us` and
  `cause` = the handled record's `seq`. `ev_view_kind` and `ev_reserve` relocate slots for its own instance.
- `ev_view_blob` returns a window only for a hash whose 32 bytes appear in the handled record's payload, and only
  when the engine has a blob function; otherwise `NULL` and 0.

## What the engine requires of a handler

- It writes only into the payload of its open reservation, before `ev_commit`; it changes no state, no earlier
  record, no head and no padding; it keeps no pointer past the call; after a NULL from `ev_reserve` it returns.
- It reserves only kinds its row emits, at most `most` per kind per call, within the entry's lengths and the step's
  budget, and it closes every reservation with one `ev_commit`.

## The state check (ruling H2, section 7.5)

With `engine->check_states` set, before every handler call the engine takes a digest of every state object of the
system: for each instance in order, `rawfile_crc32c` of its whole state object, chained through `rawfile_crc32c` of
the pair (digest, CRC). After the call it takes the digest again; a difference refuses the step with
`EV_REFUSED_STATE_CHANGED`. At the end of the step the same flag parses every record of the step again, input
included, so a raw write into the handled record or an earlier one is refused with `EV_REFUSED_SEAL_BROKEN` instead
of surfacing as `RAWFILE_DAMAGED` at commit. Every test of this module sets the flag except the ones that show what
happens without it. Production leaves it off: it costs one CRC pass over all state per handler call.

## Termination

A step always ends:

- every reservation needs `end + size <= start + step_bytes - 80`, so the records of a step are bounded by
  `step_bytes / 48`; the loop over records advances by at least 48 bytes per record and stops at the end;
- each record has at most `handler_count + fold_count` references, each called once, and the counts come from the
  plan's tables (at most 65,535 each);
- the checks at return walk only `[first, end)` of the call, advancing by each record's size (at least 48 bytes), and
  the emit table of a row has at most `EV_MAX_EMITS` rows;
- the blob search is at most `len` comparisons of 32 bytes; the state digest is one pass over the states;
- no function recurses, and no loop's bound grows with anything but the plan's tables and the step's bytes.

A handler that never returns is the handler's defect; the engine cannot stop it.

## `evstep_call` and `evstep_fold`

`evstep_call` runs one instance's handler on one event with the same `ev_out`, the same checks at return and the
same numbering: outputs at `area->used`, numbered from `head.seq + 1`, `cause = head.seq`, `time_us = head.time_us`;
no cascade, no folds, no step-end check (nothing runs after the call). The budget is `step_bytes - 80` from
`area->used`. `EVSTEP_ARG` for the run's argument rules and when the instance has no handler reference for
`head.kind`; `EVSTEP_NO_ROOM` as for a step; `EVSTEP_INVALID` when the payload fails `evcat_layout` (the bench checks
values itself). A refusal zeroes the outputs, leaves `area->used` unchanged, writes no `rt.step_refused` and returns
`EVSTEP_REFUSED` with `result` naming the reason, the instance, `head.kind`, the attempted kind and `head.seq`.

`evstep_fold` folds one record into every fold reference of its kind in `system`. It does nothing for a NULL or
unbuilt plan, an unknown system, a kind with no entry, a NULL head, a `len` above `EV_MAX_PAYLOAD_BYTES`, a NULL
payload with `len > 0`, or a fold row whose `least` is above `len`. It does not run `evcat_layout`: the caller does.

## Choices where the contract leaves room

- `EVSTEP_ARG` also covers: `used` not a multiple of 8, `seq` 0 or within `EV_MAX_STEP_BYTES` of `UINT64_MAX` (the
  numbers of the step must not wrap), an origin naming system 0 or the input's own system, a payload inside the
  area, and an engine scratch smaller than the largest `scratch_bytes` of a module of the system.
- An input record that cannot fit `step_bytes` together with the refusal is `EVSTEP_NO_ROOM`, checked after
  `EVSTEP_INVALID`.
- A record of the step that no longer parses when the loop reaches it (a raw write into a later, already sealed
  record) refuses with `EV_REFUSED_SEAL_BROKEN` whatever `check_states` is: the engine cannot process it.
- `EV_REFUSED_SEAL_BROKEN` names no instance (`EV_NO_INSTANCE`) and the input's kind and `seq`, both at step end and
  in the loop.
- A handler or fold reference the engine cannot follow (an instance, row or selector out of range, a NULL thunk, a
  `len` below `least`) is skipped. A built plan never holds one: the wiring check rejects them.
- The state check uses one chained 32-bit digest per call instead of one CRC per instance, so the frame stays under
  512 bytes whatever the instance count.

## Tests

`tests/lab.h` declares the fixture application `lab`: system `lab` with subsystems `probe` (`probe.act`, the
misbehaving module; `probe.watch`, a second handler of `probe.first` that owns the selector `probe.seen`; the generic
`echo.call`) and `mirror` (a second instance of `echo.call`), and system `post` whose `desk.note` is routed into
`lab`. `probe.act` runs one named behaviour per `act` value of `probe.go` (`tests/lab_acts.c`, `tests/lab_more.c`),
including a script interpreter (`tests/lab_script.c`) driven by the event's tail for the fuzz target. `tight` is the
same system with a 224-byte budget, built in bench mode. `tests/kit.c` builds the plan into guarded tables, runs
steps into a guarded area with a guarded scratch, and checks that a refused area holds exactly the input and the
refusal.

| File | Proves |
|---|---|
| `tests/evstep_order_test.c` | the input record byte by byte (driver and routed); a fan-out cascade breadth first; `cause`; a handler sees state before its event, two handlers of one event alike; folds after handlers in `seq` order; `seq` at return in commit order; every record carries the input's time (unknown, earlier than the previous step, routed); slot relocation for two instances of one generic module; same input, same bytes; the result |
| `tests/evstep_args_test.c` | every argument rule, the room check at and past the capacity and without 32-bit wrap, not-input and invalid inputs, `stored` skipping the value check, a routed `rt.step_refused`, nothing written on failure |
| `tests/evstep_emit_test.c` | every refusal at `reserve` and `commit`, each with its behaving twin; the budget edge; reserves after a refusal; a refusal in a later record |
| `tests/evstep_return_test.c` | every check at return with twins (layout, values, reserved bytes, padding, a write after commit, the own head); the refusal record byte by byte; a routed refusal and its origin; the cut-back zeroes |
| `tests/evstep_check_test.c` | `EV_REFUSED_STATE_CHANGED` and `EV_REFUSED_SEAL_BROKEN` from modules that cheat through a cast (the handled record, an earlier record, a pending record), with and without the flag |
| `tests/evstep_view_test.c` | scratch zeroed and sized before every call and only its declared bytes; no scratch for a module without one; the tail during the call only; the blob window for a named hash, NULL for another hash and without a window |
| `tests/evstep_call_test.c` | `evstep_call` (no cascade, no folds, numbering, refusal discards outputs, checks, argument results) and `evstep_fold` |
| `tests/evstep_input_fuzz.c` | generated inputs and scripted handler behaviours: the area is a valid run of sealed records or exactly the input plus a refusal; guards around the area, the scratch and the states hold; two runs from the same state give the same bytes; folds of fuzzed payloads stay in bounds |
