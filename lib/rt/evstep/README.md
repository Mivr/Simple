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
- States are touched only by the fold thunks of the plan and, for the state check, read by `evstep_word_sum`
  through `memcpy` into a `uint64_t` (any address, any size).
- Every index, count and length taken from a record or from the plan is checked in code before use (handler and fold
  rows against their counts and the `evdecl.h` caps, selector offsets against `state_bytes`, `len` against the row's
  `least`, reference indices with 64-bit sums). All size arithmetic that could wrap is 64-bit.

## One step (`evstep_run`)

1. Check the arguments, writing nothing on failure (table below).
2. Write the input record at `area->used`: an EVENT record, or a RECEIVED record when `origin` is set, with
   `seq = input->head.seq`, `cause = 0`, `time_us = input->head.time_us` and the payload copied from `input`; seal it.
   A RECEIVED record is the input's running form ("The running form and the reference", below).
3. For each record from the input to the end of the area, oldest first (FIFO = breadth first = `seq` order):
   1. parse it with `rawfile_parse` (structure and CRC) and copy its head into a local `ev_head`; a record that no
      longer parses refuses the step with `EV_REFUSED_SEAL_BROKEN`; the first record of a routed step is checked by
      its running form instead (its CRC over `[4, running size)`, which covers its size field), and its head copied by `memcpy`;
   2. for each handler reference of its kind, in the plan's order (instance order): with `check_states`, take the
      digests of "Memory a handler may not write" (below: every state object of the application, the step's bytes
      before the call) and zero the whole engine scratch; without it, zero the module's scratch only
      (`scratch_bytes` of the module); set the instance view's `tail` and `tail_bytes` to the record's tail; with
      `engine->blobs` set, set the view's `blob` and `host`; with `check_states`, take the digest of the plan; call
      the row's thunk with the view, a fresh copy of the head, the payload in the area and the step's `ev_out`; with
      `check_states`, take the plan's digest again; clear `tail`, `tail_bytes`, `blob` and `host`; run the checks
      at return (below);
   3. fold the record into every fold reference of its kind, in selector order, each with a fresh copy of the head;
      with `check_states`, each fold call is checked (below, "What a fold may write").
4. When no record is left, and only with `check_states`: parse every record of the step again, the input included;
   one that fails refuses the step with `EV_REFUSED_SEAL_BROKEN`; then check that the whole area past the step's last
   record, `[end, cap)`, is zero, else `EV_REFUSED_INVALID_EMIT` naming no instance.
5. For a routed input, in every mode: check the running form's seal again; a write into it refuses the step with
   `EV_REFUSED_SEAL_BROKEN` naming no instance (P710f, ruling BY4).
6. On a refusal: zero the bytes of the step (with `check_states`, every byte from the step's start to `area->cap`,
   so a stray byte past the step goes too), write the input record again from `input`, add one sealed
   `rt.step_refused` record after it and return `EVSTEP_REFUSED`. Otherwise set `area->used` to the end of the
   last record and return `EVSTEP_DONE`.

### Argument checks

| Result | When (in this order) |
|---|---|
| `EVSTEP_ARG` | a NULL argument; a NULL or unbuilt plan; a system past the plan's systems; `scratch` not 8-aligned, or NULL with `scratch_bytes > 0`; `scratch_bytes` below the largest `scratch_bytes` of a module of the system; `area->bytes` NULL or not 8-aligned; `area->used` not a multiple of 8 or above `area->cap`; an `origin` whose system is 0 or the input's own system number; `seq` 0 or above `UINT64_MAX - EV_MAX_STEP_BYTES`; `payload` inside `[area->bytes, area->bytes + area->cap)` |
| `EVSTEP_NO_ROOM` | `area->cap - area->used` is below the step's reservation ("The reservation of a step", below), computed in 64 bits |
| `EVSTEP_NOT_INPUT` | a kind with no entry in the system; a driver input (`origin` NULL) whose kind lacks `EVPLAN_INPUT`; a routed input whose kind lacks `EVPLAN_ROUTED_IN` and is not `rt.step_refused` |
| `EVSTEP_INVALID` | the payload fails `evcat_layout`, or `evcat_values` unless `stored` |
| `EVSTEP_NO_ROOM` | the input record plus `EV_STEP_REFUSAL_BYTES` does not fit the reservation (only a bench-mode plan, which does not check budgets, can reach this) |
| `EVSTEP_ARG` | with `check_states`: a non-zero byte in `[area->used, area->cap)`. Checked last, because it is the one check that reads the whole free area, so the cheaper results above win when both apply |

### The reservation of a step (P714, ruling BN3)

`uint32_t evstep_reservation(const evplan *plan, uint16_t system, uint16_t kind, bool routed)` is the one place
the rule lives: `evstep_run` checks room, input size and the reserve limit with it, and the host
(`evhost_group_fits`) closes a group with it, so both always use the same number. It returns, with
`bound = evplan_step_bound(plan, system, kind, routed)`:

| Case | Reservation |
|---|---|
| strict plan and bounded: `bound > 0` and `bound + EV_STEP_REFUSAL_BYTES <= step_bytes` | `bound + EV_STEP_REFUSAL_BYTES` |
| a plan not built strict (`EVWIRE_BENCH`) | `step_bytes` |
| bound unknown (0: no such system, unbuilt plan, or a kind that is not a start in that form) or too near `step_bytes` (`bound + 80 > step_bytes`) | `step_bytes` (0 for an unknown system or a NULL plan) |

A step reserves, checks and limits itself by the bound of its own start kind, not by its system's `step_bytes`:
`reservation = evplan_step_bound(plan, system, kind, routed) + EV_STEP_REFUSAL_BYTES`, `routed` when the input has
an `origin`. The bound is the plan's static worst case of the step (section 3.6): the input record at its largest
(`48 + round8(fixed + tail max)`, 16 more as a RECEIVED record) plus, for every handler of every record of the
cascade, `most` records of each declared emit at their largest; a routed `rt.step_refused` is at least its 96-byte
RECEIVED record. Seals live inside the record overhead. The one term the bound leaves out is the refusal record a
refused step adds after its input (80 bytes), so the reservation adds it and the limit of every `reserve` is
`start + bound`. Where the plan was built in bench mode (`evtest`, the bench plans of the tests: budgets are not
checked there and `evtest` defines the step budget as its area), the bound is 0 (a kind that is not a start: the
step is `EVSTEP_NOT_INPUT`) or the bound plus 80 exceeds `step_bytes`, the reservation is `step_bytes`, so those
results and their order are what they were. The host and the replay always build strict plans. In a strict plan finding 24 guarantees
`bound + 80 <= step_bytes`, so no step reserves more than before.

Why a correct module never reaches the limit and a defective one is refused as before: `reserve` refuses an
undeclared kind, a count past `most` (per call and emit row) and a length outside the entry before it looks at the
limit, and the checks at return parse each committed record within the call's bytes; so every record a step can
commit is at most its entry's largest record, at most `most` of them per handler call, from exactly the handlers the
plan's bound sums. A step that passes those checks writes at most its bound. `EV_REFUSED_OVER_BUDGET` is reachable
only through a plan whose rows changed after its build (`a_step_writing_past_its_bound_is_refused_over_budget`).
The bound is two table lookups (`evplan_step_bound`), so nothing is kept ready and no memory is added.
`evstep_call` keeps `step_bytes - 80`: it stores no input, its plans are bench plans, and its budget is defined as
an upper bound, not as a step's room.

### The step's `ev_out`

| Call | Effect, or refusal | When |
|---|---|---|
| `reserve` | `EV_REFUSED_OPEN_RESERVATION` | a reservation of this call is still open |
| `reserve` | `EV_REFUSED_UNDECLARED_EMIT` | `kind`, a slot relocated for the instance first, is not in this handler row's emits (after relocation), or has no entry in the system; an inert or past-the-end slot relocates to `EV_NO_KIND` |
| `reserve` | `EV_REFUSED_TOO_MANY_EMITS` | this call already committed `most` records of `kind` |
| `reserve` | `EV_REFUSED_BAD_LENGTH` | `len` outside `[fixed_bytes, fixed_bytes + tail_max_bytes]` of the kind's entry |
| `reserve` | `EV_REFUSED_OVER_BUDGET` | the record would pass `start + reservation - EV_STEP_REFUSAL_BYTES` |
| `reserve` | success | writes frame and head (`len`, real `kind`, `reserved` 0, `seq` 0, `cause` = handled record's `seq`, `time_us` = step time), zeroes payload and padding, returns the payload |
| `commit` | `EV_REFUSED_COMMIT_WITHOUT_RESERVE` | no open reservation |
| `commit` | success | closes the reservation; nothing is checked yet |
| `scratch` | — | the module's scratch, already zeroed for this call, and its declared size; `NULL` and 0 when it declares none |

After the first refusal every `reserve` returns NULL and every `commit` does nothing.

### Checks when the handler call returns

| Check, in order | Refused with |
|---|---|
| with `check_states`: the plan's digest changed during the call (compared right after the call, before the engine clears the view and reads the plan again) | `EV_REFUSED_STATE_CHANGED` (`emit_kind` `EV_NO_KIND`) |
| a reservation is still open | `EV_REFUSED_OPEN_RESERVATION` (`emit_kind` the open record's kind) |
| every committed record, in commit order: head as reserved (`seq` 0, `reserved` 0, `cause`, `time_us`), size inside the call's bytes, frame (`rawfile_parse`: type, system, sizes, zero padding), `evcat_layout`, `evcat_values`, its kind declared and counted against `most` again, and the count of records equal to the commits | `EV_REFUSED_INVALID_EMIT` (`emit_kind` the failing record's kind) |
| with `check_states`: the digest of the step's bytes before the call differs | `EV_REFUSED_SEAL_BROKEN` (`emit_kind` `EV_NO_KIND`) |
| with `check_states`: a non-zero byte in the guard window `[end, end + EVSTEP_GUARD_BYTES)` (4,096 bytes, cut at `area->cap`) past what the call committed | `EV_REFUSED_INVALID_EMIT` (`emit_kind` `EV_NO_KIND`); naming no instance when the byte lies in a part of the window that no check had seen zero before the call |
| with `check_states`: a non-zero byte in the engine scratch past the module's `scratch_bytes` | `EV_REFUSED_STATE_CHANGED` |
| with `check_states`: the digest of every state object of the application differs | `EV_REFUSED_STATE_CHANGED` |
| none failed | each committed record gets the next `seq` in commit order and is sealed |

Records are numbered and sealed while they are checked; a later failure discards them with the rest of the step,
so the result is the same as numbering after all checks.

## Refusals: cause and what the area holds afterwards

After every refusal the area holds exactly, from `result.start`: the input record (rewritten from `input`, byte for
byte the record of step 2) and one 80-byte `rt.step_refused` EVENT record, `seq` = input `seq + 1`, `cause` = input
`seq`, `time_us` = the step's time; every other byte the step wrote is zero, and with `check_states` every byte up to
`area->cap`. `result.records` is 2, `result.next_seq`
is input `seq + 2`, and the states have folded part of the step: the caller must refold the system.

| `ev_refusal` | Caused by | `module` | `kind`, `at_seq` | `emit_kind` |
|---|---|---|---|---|
| `EV_REFUSED_UNDECLARED_EMIT` | reserving a kind the handler row does not emit | the calling instance | the handled record's | the relocated kind asked for |
| `EV_REFUSED_TOO_MANY_EMITS` | reserving a kind already committed `most` times in this call | the calling instance | the handled record's | that kind |
| `EV_REFUSED_BAD_LENGTH` | reserving a length outside the entry's range | the calling instance | the handled record's | that kind |
| `EV_REFUSED_INVALID_EMIT` | a committed record that fails a check at return (layout, values, non-zero reserved bytes or padding, a changed head); with `check_states`, a non-zero byte past what the call committed | the calling instance | the handled record's | the failing record's kind; `EV_NO_KIND` for a byte past the records |
| `EV_REFUSED_OPEN_RESERVATION` | reserving while a reservation is open, or returning with one open | the calling instance | the handled record's | the kind asked for, or the open one |
| `EV_REFUSED_COMMIT_WITHOUT_RESERVE` | committing with no open reservation (twice for one reserve included) | the calling instance | the handled record's | `EV_NO_KIND` |
| `EV_REFUSED_OVER_BUDGET` | reserving past `start + reservation - 80` | the calling instance | the handled record's | that kind |
| `EV_REFUSED_STATE_CHANGED` | with `check_states`, during a handler call: any state object of any system changed, a byte of the engine scratch past the module's size, or the plan (its object, kind rows, references or instances, views included) | the calling instance | the handled record's | `EV_NO_KIND` |
| `EV_REFUSED_SEAL_BROKEN` | with `check_states`, the step's bytes before the call changed during it (the input, the handled record or any earlier record of the step, resealed or not) | the calling instance | the handled record's | `EV_NO_KIND` |
| `EV_REFUSED_BLOB_WINDOWS` | a handler call asked for a third blob window: a third request that reaches the blob function (a named hash; found or missing) in one call | the calling instance | the handled record's | `EV_NO_KIND` |
| `EV_REFUSED_SEAL_BROKEN` | a record of the step that no longer parses: when it is reached in the loop (any mode), or at step end with `check_states`; a routed input's running form whose seal no longer holds at the step's end (any mode) | `EV_NO_INSTANCE` | the input's kind and `seq` | `EV_NO_KIND` |

`origin_seq` and `origin_system` are the RECEIVED input's origin, 0 for a driver input or `rt.started`. The refusal
payload passes `evcat_layout` and `evcat_values` of `rt.step_refused` (`reason` 1 to 10).

## What the engine guarantees to a handler

- It sees every state as of the record before the one it handles: the records of a step are processed in `seq`
  order, handlers before folds. Two handlers of one record see the same states.
- `head` is its own copy of the record's head; `payload` is the record's payload, `head->len` bytes, at least the
  row's `least`; the view's tail is the record's tail; scratch is zeroed and of its declared size.
- `ev_reserve` returns zeroed, 8-aligned payload bytes inside the area; the record carries the step's `time_us` and
  `cause` = the handled record's `seq`. `ev_view_kind` and `ev_reserve` relocate slots for its own instance.
- `ev_view_blob` returns a window only for a hash whose 32 bytes appear in the handled record's payload, and only
  when the engine has a blob function; otherwise `NULL` and 0.
- At most `EVSTEP_BLOB_WINDOWS` (2) windows per handler call, each valid only until that call returns (below,
  "Blobs").

## Blobs

The engine counts, in each handler call, the requests it passes to the blob function (`evstep_blob_call.windows`; the
count starts at 0 for every handler call, so each call of a cascade has two windows of its own; folds take no view and
read no blob). A request it does not pass, a hash not named in the handled record, no blob function or a NULL argument,
answers `NULL` and 0 and is not counted; a passed request is counted whether the blob is found or not, since the blob
driver takes its next buffer before it reads. The blob driver keeps `BLOBS_WINDOWS` (2) buffers valid at once and
reuses them in turn, so a third request would hand the first window's buffer out again and the handler's first pointer
would show the third blob's bytes, with no error.

So a third passed request is never passed: `ev_view_blob` returns `NULL` and 0 and the engine refuses the step with
`EV_REFUSED_BLOB_WINDOWS` (`module` the calling instance, `kind` and `at_seq` the handled record's, `emit_kind`
`EV_NO_KIND`), exactly as `reserve` refuses: from then on every `reserve` returns NULL and every `commit` does nothing,
and when the handler returns the step is cut back (a record committed before the third read goes with the rest) and
the `rt.step_refused` record written (`evstep_call`: `EVSTEP_REFUSED` with the reason). The count is always on, with
and without `check_states`. When a handler call returns the engine clears the view's `blob` and `host`, so
`ev_view_blob` through a view kept past its call answers `NULL` and 0 without reaching the blob function. A handler
that needs a third blob reads two, emits an internal event naming the others and reads them in that event's handler,
a later call of the same cascade (scratch is zeroed before every call, so the bytes cannot be carried).

The number is a promise between the engine and the blob function a host, replay or test installs: every blob function
given to `evhost_set_blobs`, `evreplay_config.blobs` or the kit keeps `EVSTEP_BLOB_WINDOWS` windows valid at once
(`BLOBS_WINDOWS` is 2). The host's own window and spare window belong to the event file and are not blob windows.

## What the engine requires of a handler

- It writes only into the payload of its open reservation, before `ev_commit`; it changes no state, no earlier
  record, no head and no padding; it keeps no pointer past the call; after a NULL from `ev_reserve` it returns.
- It asks for at most two blob windows per call and never keeps a window pointer in a global, in scratch or in a
  record; a third request refuses the step.
- It reserves only kinds its row emits, at most `most` per kind per call, within the entry's lengths and the step's
  budget, and it closes every reservation with one `ev_commit`.

## Memory a handler may write, and the checks of the rest (section 3.8, section 7.5)

A handler may write only the payload bytes of its open reservation (`len` bytes, before `ev_commit`) and its
module's scratch (`scratch_bytes` of its module). `ev_reserve` zeroes the record's whole span, frame, head,
payload and padding, before it returns, in every mode (through `rawfile_put_event`, which zeroes the span by its
contract in section 3.4; the merged engine already did so), so no record can hold a byte left in the area by
anything earlier.

With `engine->check_states` set (every test; production leaves it off), the engine checks around every handler call
of `evstep_run` and `evstep_call` every other region of runtime memory. `start` is the step's first byte, `first`
the offset where the call's records begin, `end` the end of what it committed.

| Region the handler may not write | Check | Refused with |
|---|---|---|
| the step's bytes before the call, `[start, first)`: the input, the handled record, every earlier record, resealed or not; for `evstep_call`, `[0, used)` plus the `head.len` bytes of `call->payload` | a chain of word digests (`evstep_word_digest` of each 1,024-byte block, linked by `evstep_word_chain`; P716): before the call, the previous call's digest extended over the bytes sealed since; after it, one full pass | `EV_REFUSED_SEAL_BROKEN`, the calling instance |
| the guard window past what the call committed, `[end, end + EVSTEP_GUARD_BYTES)`, cut at `cap` (the lead's ruling 1 on the T517b report, which bounds section 3.8's per-call `[end, cap)`) | must be zero, 8 bytes at a time through a `uint64_t` | `EV_REFUSED_INVALID_EMIT`, `emit_kind` `EV_NO_KIND`, the calling instance (see attribution below) |
| the rest of the area past the step's last record, `[end, cap)` | must be zero, one pass when the step ends (and when an `evstep_call` ends) | `EV_REFUSED_INVALID_EMIT`, naming no instance |
| the engine scratch past the module's size | the whole engine scratch is zeroed before the call; the part past the module's `scratch_bytes` must be zero after it | `EV_REFUSED_STATE_CHANGED` |
| the plan: the `evplan` object, kind rows, references and instances (views and `reads` included) up to the counts in use, which the engine computes once per step from the systems' layouts and the kind rows | a chain of word digests of the four regions (P716), taken after the four per-call view fields are set and compared right after the call, before they are cleared; around a fold, the before value is the previous fold's after value when only folds ran since ("Reuse", below); since P752b every before value comes from the last full digest moved by the engine's view writes ("The plan digest from sums", below), and every after value is a full digest | `EV_REFUSED_STATE_CHANGED` |
| every state object of every system | one 64-bit word sum over the states of every instance (below, "The state digest"), before and after the call; the before value is the previous guard's after value ("Reuse", below) | `EV_REFUSED_STATE_CHANGED` |

**A stray byte past the reservation** is caught at once and attributed when it lies in the call's guard window; one
farther away is caught when the step ends and names no instance (`module` `EV_NO_INSTANCE`, `emit_kind`
`EV_NO_KIND`, `kind` and `at_seq` those of the step's input, as for the step-end seal check); none survives a step.
Attribution is exact: the engine remembers how far past `end` the area was last seen zero (all of it after the entry
check, `end + EVSTEP_GUARD_BYTES` after each check). A non-zero byte in the part of a window seen zero before the
call can only be the call's write and names it; one in the part beyond can be an earlier call's far stray that a
later window reached, so it refuses as at step end, naming no instance. A far stray that a later `reserve` of the
same step covers is zeroed by that `reserve` and never reaches a record.

**What a fold may write.** A fold thunk may write its own selector's part of its instance's state and nothing else.
With the flag, around every fold call of a step the engine checks, in this order: the plan (digest, before and
after, `EV_REFUSED_STATE_CHANGED`); the step's records `[start, end)` (the streamed digest, `EV_REFUSED_SEAL_BROKEN`);
the guard window after the step's last record (`EV_REFUSED_INVALID_EMIT`); every state of the application except
the fold's own selector bytes (one digest before and one after, the owned bytes read as zero,
`EV_REFUSED_STATE_CHANGED`). The refusal names the instance whose fold ran, the kind folded and its `seq`.
`evstep_fold` (recovery) does not check.

On entry, `[used, cap)` must be zero (`EVSTEP_ARG`, nothing written; with `watching`, only the part the previous step's
end did not prove, below), checked last among the argument checks, so a non-zero byte after a call is that call's write;
a refusal zeroes `[start, cap)`, so the area then holds exactly the input and the refusal. When the step ends the flag
also re-parses every record of the step (`EV_REFUSED_SEAL_BROKEN`, no instance). Every digest of the guard is 64 bits
and made of word digests (since P716 also those of the step's bytes and of the plan, which were CRC-32C): none misses a
change inside one 8-byte word of its region (of a 1,024-byte block for the step's bytes), whatever its width; a change
across words is missed only by a 64-bit collision, where CRC-32C missed one with probability 2^-32 but also guaranteed
every burst of up to 32 bits across a word boundary and every change of up to 3 bits in a block. Enough against defects,
no defence against a forged collision.

**Without the flag** the only guarantee beyond the merged engine's is the zeroing at `reserve`. Detected then: a
record of the step that no longer parses when the loop reaches it (a later record changed by an earlier handler,
`EV_REFUSED_SEAL_BROKEN`); every check at return on the call's own records. Not detected: a change to the input, the
handled record or an earlier record that the loop has passed, by a handler or a fold (the step completes; unresealed,
the seal is broken and the host's commit refuses the group, `RAWFILE_DAMAGED`; resealed, the change is committed), a
byte past the reservation (it never enters a record: the next `reserve` over it zeroes it, and one past every later
record stays in the free area, which the host zeroes only up to `used`), a byte past the declared scratch, a write
into the plan (the per-call view fields are reset by the engine; anything else stays), a write into any state. Such
a defect shows as a difference in verification replay or after a refold.

**With the flag, still undetected:** a write into memory outside the runtime's model (the engine's own frame, the
caller's `input->payload` during `evstep_run`, globals of a module, the area before `start` of the current step,
which is the host's check); a wrong value a fold writes into its own selector (a fold defect, not a memory fault);
a stray byte past the reservation that the same step then covers with a later `reserve` (zeroed, it never reaches a
record); a digest collision (64 bits, never inside one word).

**Watching once per step (P768).** An engine with `check_states` and `engine->watching` set (caller memory, like
`pages`; `evreplay` gives it) checks every state of the application once per step instead of around every call:

- When `evstep_run` opens, the lifted sum of every state is taken, unless `watching->known` says the previous step
  ended clean on the same states; the step's expected total starts there. `known` is set when a step completes and
  cleared by any refusal; a caller that changes states between steps (a fold outside `evstep_run`,
  `evplan_clear_states`, a test's reset) clears it, and if it forgets, the next step refuses (it never passes).
- Before the first fold of each record, every fold target of that record is watched: the lifted sum of its whole
  words (the slice and the bytes sharing its first and last word), up to `EVSTEP_WATCHES` (128) targets per step.
- Around each fold: the bytes of its edge words outside its selector must be unchanged, and every watched target that
  does not overlap it must keep its sum; either refuses with `EV_REFUSED_STATE_CHANGED` naming the fold's instance,
  the kind folded and its `seq`. The fold's own change is added to the expected total, and targets overlapping it are
  summed again.
- After each handler call, every watched target must keep its sum (naming the handler). The plan, the step's bytes,
  the guard window and the scratch are checked around every call as before.
- When the step's last record is done, the lifted sum of every state must equal the expected total; otherwise
  `EV_REFUSED_STATE_CHANGED` naming no instance, with the input's kind and `seq` (the step).

So a fold writing a target of its own record, or of an earlier record of the step, is refused at that fold; any other
write into a state (a handler's, or a fold's into a state no fold of the step has reached yet) is refused at the step.
A write that the same step undoes before it ends (a change written and written back by two handlers) is not seen.

The free area with `watching` (P768b): a step that completes clean marks `[end, cap)` of its area proven zero (its
step-end pass just read it). The next step's entry pass then reads only `[used, mark)` when the area (its bytes and
`cap`) is the same and `used` is at or below the mark (the same place, or moved back after the caller zeroed its
bytes, as `evreplay` does at a new group); otherwise, and after any refusal, it reads the whole `[used, cap)` as
before. The step-end pass always reads the whole `[end, cap)`, so every byte of the free area is still read at least
once per step and a stray written into it during a step is refused at that step. A byte the caller writes into the
free area between two steps, past the mark, is no longer `EVSTEP_ARG`: the next step's end pass refuses it naming no
instance, or, when it lies in the guard window of one of that step's calls, names that call (the window counts the
whole area as seen zero from the step's start, as it did after a full entry pass).

Without `watching` the engine checks around every call as described above. Measured on a 14.5 MB club file of 13,722
records (W2's first three quarters, `phase3_new replay verify`), release: 5.7 to 6.6 s per call, 2.5 s per step; a
1.9 MB file of 9,735 records (W1): 3.0 to 3.4 s, 1.2 to 1.3 s (`plan/wave5/p768-guard-per-step.md`).

### Cost, measured

A step of the lab system with 13 records, 7 handler calls and 13 fold calls (`GO_FAN` 3), release build, mean of
2,000 steps (8 KiB area) or 100 steps (8 MiB area) on the shared build machine:

| Area | Flag off | Flag on, merged engine (state digest of one system) | Flag on, window per call, every call `[end, cap)` (first T517b) | Flag on, this engine (window, step-end pass, folds checked) |
|---|---|---|---|---|
| 8 KiB | 9.4 us | 20.3 us | 218 us | 591 us |
| 8 MiB | 9.3 us | 20.1 us | 4,573 us | 1,718 us |

A checked handler call or fold call costs about 30 us with this plan: a step with one handler call and one fold
(`GO_QUIET`) takes 1.7 us off and 51.8 us on; one more record and its fold (`GO_DECLARED`) adds 0.6 us off and
31.6 us on, so a fold call costs about 31 us. Most of it is the two passes of the plan digest (the lab's plan is
about 5 KB: a 1,864-byte `evplan`, 480 bytes per instance, 48 per kind row) through the byte-wise `rawfile_crc32c`
(measured before P716, which moved the plan to the word digest and reuses a fold's plan digest from the fold before);
the other states are digested once before and once after each fold, not once per state. The guard window is a
fixed 4 KiB per call, so the area size now costs two passes per step (the entry check and the step-end pass), about
0.85 ms each over 8 MiB, instead of one per call.

## Termination

A step always ends:

- every reservation needs `end + size <= start + reservation - 80`, and the reservation is at most `step_bytes`, so
  the records of a step are bounded by `step_bytes / 48`; the loop over records advances by at least 48 bytes per record and stops at the end;
- each record has at most `handler_count + fold_count` references, each called once, and the counts come from the
  plan's tables (at most 65,535 each);
- the checks at return walk only `[first, end)` of the call, advancing by each record's size (at least 48 bytes), and
  the emit table of a row has at most `EV_MAX_EMITS` rows;
- the blob search is at most `len` comparisons of 32 bytes; with `check_states` every memory check of a call is a
  fixed number of passes over a bounded region (the states, `[start, first)` or `[start, end)`, the guard window,
  the scratch, the plan tables up to the counts in use, which the engine takes once per step), and the step ends with
  one pass over `[end, cap)`;
- no function recurses, and no loop's bound grows with anything but the plan's tables and the step's bytes.

A handler that never returns is the handler's defect; the engine cannot stop it.

## `evstep_call` and `evstep_fold`

`evstep_call` runs one instance's handler on one event with the same `ev_out`, the same checks at return and the
same numbering: outputs at `area->used`, numbered from `head.seq + 1`, `cause = head.seq`, `time_us = head.time_us`;
no cascade, no folds, no step-end check (nothing runs after the call). The budget is `step_bytes - 80` from
`area->used`. `EVSTEP_ARG` for the run's argument rules and when the instance has no handler reference for
`head.kind`; `EVSTEP_NO_ROOM` as for a step; `EVSTEP_INVALID` when the payload fails `evcat_layout` (the bench checks
values itself); with `check_states`, `EVSTEP_ARG` for a non-zero byte past `used`, checked last. A refusal zeroes the
outputs (with `check_states` everything from `area->used` to `area->cap`), leaves `area->used` unchanged, writes no
`rt.step_refused` and returns `EVSTEP_REFUSED` with `result` naming the reason, the instance, `head.kind`, the
attempted kind and `head.seq`. With `check_states` the same memory checks run around the call; the "step's bytes
before the call" are `[0, area->used)` of the area plus the `head.len` bytes of `call->payload`. `head.seq` 0 is
accepted: the contract's rule against `seq` 0 is about a step's input.

`evstep_fold` folds one record into every fold reference of its kind in `system`. It does nothing for a NULL or
unbuilt plan, an unknown system, a kind with no entry, a NULL head, a `len` above `EV_MAX_PAYLOAD_BYTES`, a NULL
payload with `len > 0`, or a fold row whose `least` is above `len`. It does not run `evcat_layout`: the caller does.

## Choices of the merged engine, now the contract (section 3.8)

Section 3.8 adopted the merged engine's choices; each is implemented as stated there:

- `EVSTEP_ARG` also covers: `used` not a multiple of 8, `seq` 0 or within `EV_MAX_STEP_BYTES` of `UINT64_MAX` (the
  numbers of the step must not wrap), an origin naming system 0 or the input's own system, a payload inside the
  area, and an engine scratch smaller than the largest `scratch_bytes` of a module of the system (already so).
- An input record that cannot fit the step's reservation together with the refusal is `EVSTEP_NO_ROOM`, checked
  after `EVSTEP_INVALID` (already so; the reservation replaced `step_bytes` in P714).
- A record of the step that no longer parses when the loop reaches it refuses with `EV_REFUSED_SEAL_BROKEN` whatever
  `check_states` is (already so); it and the step-end check name no instance (`EV_NO_INSTANCE`) and the input's kind
  and `seq`. A change caught around a call names the calling instance and the handled record (new).
- A handler or fold reference the engine cannot follow (an instance, row or selector out of range, a NULL thunk, a
  `len` below `least`) is skipped (already so); with the flag, a write into the plan is refused before any later
  reference is read.
- The state check is one digest per call (already so), now over the states of every system; since P702 it is
  64 bits wide and made of word digests, not CRC-32C; since P716 one sum over every state, its before value reused
  ("The state digest" and "Reuse", below).
- `evstep_call`'s budget is `step_bytes - EV_STEP_REFUSAL_BYTES` from `area->used` (already so).

## Tests

`tests/lab.h` declares the fixture application `lab`: system `lab` with subsystems `probe` (`probe.act`, the
misbehaving module; `probe.watch`, a second handler of `probe.first` that owns the selector `probe.seen`; the generic
`echo.call`) and `mirror` (a second instance of `echo.call`), and system `post` whose `desk.note` is routed into
`lab`. `probe.act` runs one named behaviour per `act` value of `probe.go` (`tests/lab_acts.c`, `tests/lab_more.c`, and the
cheats of the memory checks in `tests/lab_cheats.c`, where `arg` picks the behaving twin, the cheat or the cheat with
a reseal), including a script interpreter (`tests/lab_script.c`) driven by the event's tail for the fuzz target. `tight` is the
same system with a 224-byte budget, built in bench mode; `wide` is the lab application with a 6,144-byte budget for
`lab`. A `probe.go` act can arm the `probe.seen` fold to cheat once on the next record it folds. `tests/kit.c` builds the plan into guarded tables, runs
steps into a guarded area with a guarded scratch, keeps a copy of the built plan and its tables to compare and
restore, and checks that a refused area holds exactly the input and the refusal.

| File | Proves |
|---|---|
| `tests/evstep_order_test.c` | the input record byte by byte (driver and routed); a fan-out cascade breadth first; `cause`; a handler sees state before its event, two handlers of one event alike; folds after handlers in `seq` order; `seq` at return in commit order; every record carries the input's time (unknown, earlier than the previous step, routed); slot relocation for two instances of one generic module; same input, same bytes; the result |
| `tests/evstep_args_test.c` | every argument rule, the room check at and past the capacity and without 32-bit wrap, not-input and invalid inputs, `stored` skipping the value check, a routed `rt.step_refused`, nothing written on failure |
| `tests/evstep_emit_test.c` | every refusal at `reserve` and `commit`, each with its behaving twin; the budget edge; reserves after a refusal; a refusal in a later record |
| `tests/evstep_return_test.c` | every check at return with twins (layout, values, reserved bytes, padding, a write after commit, the own head); the refusal record byte by byte; a routed refusal and its origin; the cut-back zeroes |
| `tests/evstep_check_test.c` | `EV_REFUSED_STATE_CHANGED` and `EV_REFUSED_SEAL_BROKEN` from modules that cheat through a cast (the handled record, an earlier record, a pending record), with and without the flag |
| `tests/evstep_memory_test.c` | the step's bytes before the call: a change to the handled record, the input and an earlier record, each also resealed with `rawfile_seal`, refused naming the calling instance, with read-only twins, and what each leaves without the flag |
| `tests/evstep_window_test.c` | on the `wide` system (a 6,144-byte budget, so a byte beyond the 4,096-byte window can still lie inside the budget): a byte just past the reservation and at the window's last byte refused naming the instance; at the window's first byte beyond, far past inside the budget and past the budget refused naming no instance; the twin inside the reservation; without the flag the next `reserve` clearing a near byte and far bytes staying outside every record |
| `tests/evstep_fold_guard_test.c` | a fixture fold (`probe.seen`, armed by a `probe.go` act) that writes another state, a record, the plan or the guard window, each refused naming the fold's instance and the folded kind, each with a reading twin, and what each leaves without the flag |
| `tests/evstep_guard_test.c` | one byte past the declared scratch; a write into the own view's `tail_bytes`, another instance's `reads`, the last kind row and the last reference in use; a write into a state of another system; each with its twin and without the flag; handlers that fill their whole reservation never refused (smallest and largest record, the area nearly full, a `cap` that is not a multiple of 8); a non-zero byte past `used` on entry (`EVSTEP_ARG` with the flag, accepted without, a byte before `used` accepted) |
| `tests/evstep_call_guard_test.c` | the same checks for `evstep_call`: its payload, the area before `used` (also resealed), a byte past the reservation in the window (named) and beyond it (not named, caught when the call ends), scratch, plan and another system's state, a non-zero byte past `used` on entry, and the cheats without the flag |
| `tests/evstep_view_test.c` | scratch zeroed and sized before every call and only its declared bytes; no scratch for a module without one; the tail during the call only; the blob window for a named hash, NULL for another hash and without a window |
| `tests/evstep_blob_test.c` | on a fixture system of its own with a blob function of two buffers used in turn, as the driver's: a third read overwrites nothing and is refused; a third window in one call refused naming the reader, with and without the flag, with a blob function of three buffers so no bytes could be wrong, and through `evstep_call`; an unnamed hash not counted and a missing blob counted; two windows holding their own bytes (checksums emitted after the second read); a window not outliving its call (a kept view answers NULL, the cascade's next handler has two of its own) |
| `tests/evstep_call_test.c` | `evstep_call` (no cascade, no folds, numbering, refusal discards outputs, checks, argument results) and `evstep_fold` |
| `tests/evstep_digest_test.c` | on the fixture `tests/flip.c` (two systems, three states of 21, 21 and 13 bytes at odd addresses, a fold owning bytes 3 to 9 of the first): every bit of every state changed by a handler and by a fold refused through the real guard; every value of sampled bytes (first, last, tail, around the owned bytes); swapped and moved words; changes that cancel in a sum or an XOR; a change of the length alone; a change keeping the low 32 bits of the states digest; the fold's own bytes and an unchanged state accepted (section "The state digest") |
| `tests/evstep_digest_fuzz.c` | the word digest, whole and as two chained regions, against CRC-32C on random multi-word changes, swaps, moves, compensated sums, top- and low-byte changes, any length to 512 bytes at any of 8 alignments: no change the CRC finds is missed, and no change inside one word; the same for the digest without a fuzzed owned span (compared with the CRC of the bytes with the span zeroed; a change inside the span alone never found), the word sum against its terms one by one at a fuzzed first position, and the composition `S_kept + T(O) = S_full` with `T(O)` read alone |
| `tests/evstep_sum_test.c` | the word sum equals the sum of its terms (every length to 200, 8 alignments, first positions up to 2^64 - 4) and the word digest P702's definition; the state digest is one sum over every state; the digest without owned bytes equals a reference written from its definition (seven spans: the fold's, a whole state, across words, the last byte, past the end, empty, the first byte); the owned terms read alone equal the whole pass's and complete it to the full sum |
| `tests/evstep_reuse_test.c` | through the guard functions: a write between two guards (into another state, into bytes the previous fold owned, into bytes the next fold owns, into a state the next fold does not own) refused by the next guard, with twins that write nothing; a write into the plan between two folds refused by the second (reused plan digest); every bit of a 2,104-byte step region and of a 37-byte `evstep_call` payload, and every bit of the plan in use (but the three table pointers), changed during a guard and refused, and accepted once restored |
| `tests/evstep_lift_test.c` | (P752) the lifted sum equals the word sum less the word sum of zeros at the same positions (six patterns: zero, dense, dense page heads, lone bytes, block and page edges, a dense tail; eight alignments; thirteen lengths around 8, 32 and 4,096 bytes; five first positions up to 2^64 - 701); each length summed again from a heap copy of exactly that many bytes gives the same sum (under ASan a read past the count fails it); the lifted term likewise, 0 for a zero word; a lifted tally's kept and owned terms equal the old ones less those of zeros, for five owned spans; `evstep_zero` true exactly when every byte is zero |
| `tests/evstep_bulk_test.c` | (P752) on `tests/bulk.c` (system `heap`: a handler, a fold owning 13 bytes across a page edge of a 12,293-byte state, a second instance of 8,195 bytes; system `pile`: one state of 4,103 bytes; mostly zero, a dense head and one byte in every fifth page): a stray write by a handler and by a fold into another system's state and into another instance of the same system at eight places (first byte, end of the dense head, both sides of a page edge, a zero page, the tail word), by the fold just before and just past its owned bytes and in the state's tail word, by a handler into the fold's owned bytes, each refused `EV_REFUSED_STATE_CHANGED` naming the writer with the area cut back; every byte of the 4,103-byte state written by the handler and every seventh byte of the others by the fold, all refused; the fold's own bytes accepted; a write that the next call undoes refused at the first call (what a group digest would miss); on the 21 MB layout writes deep in each state refused and a clean step done. Every test passes unchanged on the code before P752 |
| `tests/evstep_bulk_steps_test.c` | (P752) 60 steps on the 21 MB layout with the flag, every one done and folded: the scaling figure of "Lifted terms and zero pages" |
| `tests/evstep_lift_fuzz.c` | (P752) the differential fuzz: on the small `bulk` layout with fuzzed bytes scattered over the states, sequences of up to 24 guards through the real guard functions (a handler guard, or a fold guard owning 1 to 40 bytes or to the end of a state; a write between guards, during one, or during one and undone during the next, into any byte of any state, the last byte included), each compared with the old guard (the merged `states_before` and `states_hold` over the old sum, written out in the target): the same refusal or none after every guard; (P752b) with no buffer, 3 pages or 8 in the kit and a stored sum, seal or copy byte spoiled during a guard (a spoiled copy byte that the guard's pass did not refresh is put back), the checks of "Page copies of the state pass"; the plan digest and the moved one equal the reference chain of the four table digests, also with no instances in use; and after every guard each state's lifted sum, and its lifted tally's kept and owned terms with the guard's owned span, equal the old ones less those of zeros |
| `tests/evstep_plan_test.c` | (P752b) the plan digest equals the chain of its four table digests written from P716's definition; a view moved by the engine (tail, tail bytes, slot count), for every instance of the system, leaves the moved digest equal to the full one; a write next to a view leaves the moved digest as it was and the full digest differs; without instances the digest chains a zero and is never moved |
| `tests/evstep_cache_test.c` | (P752b, ruling CF) the cached sum equals the lifted sum at seven first positions (on and off the grid, near 2^64) and six lengths, twice, on dense and zero memory; pages sit on the grid of their position; a page one past a full cache is summed as without it and a write there is found, a write into a stored page after that too; a write into a stored sum or seal, a copy byte or a tag gives the right sum and refreshes the entry; tags moved onto an equal page at another position are recomputed; through the guard on the bulk layout: the same refusals with and without the buffer (NULL pages too), a write into a stored sum or copy during a call changes no outcome, and the named gap (a state byte and its copy written alike) passes where the state write alone is refused |
| `tests/evstep_input_fuzz.c` | generated inputs and scripted handler behaviours, the cheats of the memory checks included (a change of the handled record with and without a reseal, a byte past the reservation, past the budget or beyond the guard window, a byte past the declared scratch, a write into the plan, a state of another system, and a fold armed to write another state, a record, the plan or the window): the area is a valid run of sealed records or exactly the input plus a refusal; with the flag on no step in which a cheat wrote completes, and (P716) no scripted step in which no cheat wrote is refused `EV_REFUSED_STATE_CHANGED` or `EV_REFUSED_SEAL_BROKEN`; the plan and its tables are unchanged after every step without a cheat; guards around the area, the scratch and the states hold; two runs from the same state give the same bytes; folds of fuzzed payloads stay in bounds; and (P716) sequences of up to 24 guards driven through the guard functions on the lab's states, over a fuzzed step region of up to 3,192 bytes and an `evstep_call` payload of up to 64 (a handler guard, or a fold guard owning a fuzzed span of 1 to 40 bytes or to the end of a state; one write between guards or during one, into a state, the last byte of a plan region, the step's bytes or the payload): a state write during a guard outside its span, or between two guards once one has passed, is refused `EV_REFUSED_STATE_CHANGED`, a plan write during a fold guard `EV_REFUSED_STATE_CHANGED`, a write into the step's bytes or the payload during a guard `EV_REFUSED_SEAL_BROKEN`, and nothing else is refused; (P710f, `tests/routed_model.c`) three routed inputs on the `relay` fixture (an empty kind, or an order with a fuzzed tail of 0 to 200 bytes, 0 to 5 outputs of 0 to 17 words, a write into its copy, a write and a reseal, a read past it, with and without the flag) run once by `evstep_run` and once by reference, over stale bytes where the running form's padding falls: the results are the same, each stored step is the 72-byte reference written from its definition followed byte for byte by the format 1 step's bytes after its input record, a write into the copy is refused `EV_REFUSED_SEAL_BROKEN` naming the instance with the flag and no instance without, and the area past `used` and the guards hold; a driver input's step is the same bytes in both forms; an empty input on a system whose bench step is 148 bytes is `EVSTEP_NO_ROOM` by reference, the area untouched |
| `tests/evstep_routed_test.c` | (P710f) on `tests/relay.c` (system `relay`, into which `source` routes an empty kind and an order with a text tail of up to 200 bytes; one module that emits up to four `hold.out` records of up to 16 words, writes into its input, reseals it, or copies the bytes past its payload into an output): handlers and folds get `start + 64` in the area; every stored step by reference is the reference and the format 1 step's outputs, the freed bytes zero (tails 0, 1, 7, 8, 9, 100, 200; 0, 2, 4 outputs; both flags); a write into the copy refused as a broken seal with and without the flag, a resealed one with the flag (and not seen live without it); a read past the copy sees its padding, then the first output as reserved; a refused routed step is the reference and the refusal; an empty input's outputs 8 bytes higher, inside its reservation, its padding zero over stale bytes; the reservations 1,128 and 536 and a step at exactly them in both forms; the origin's CRC in the reference, refused or not; an empty input on a bench step of 148 bytes is `EVSTEP_NO_ROOM` by reference (its 72-byte running form and a refusal do not fit) and `EV_REFUSED_OVER_BUDGET` in format 1 |

## The state digest (P702)

The guard's state check (the last row of the table above, and the fold guard) digests every state with
`evstep_word_digest` (`src/evstep_digest.c`) instead of the bytewise CRC-32C, which was 94.5% to 98.3% of a verifying
replay (`plan/wave5/perf.md` section 5.2). Since P716 the plan's and the step bytes' digests are word digests too; the
records' own seals stay CRC-32C (they are stored). Nothing stores a guard digest: it lives in `evstep_work` for the
length of one step (`evstep_run`) or one call (`evstep_call`) and is compared within it; no file, record, catalog, lock
or other module sees it, and no other package includes `src/evstep_internal.h`.

**Definition.** For `n` bytes at any address: the words `w_0 .. w_{m-1}`, `m = n / 8`, each copied with `memcpy` into a
`uint64_t` (no alignment, no type punning); when `n % 8 > 0` one more word `w_m` holding the last `n % 8` bytes in its
first bytes and zeros after them. With `k_i = (i + 1) G` (`G = 0x9e3779b97f4a7c15`, odd) and `f` the finalizer of
SplitMix64 (`x ^= x >> 30; x *= 0xbf58476d1ce4e5b9; x ^= x >> 27; x *= 0x94d049bb133111eb; x ^= x >> 31`):

    S = sum of f(w_i + k_i) mod 2^64,     word_digest = f(S + f(n + L))     (L a fixed odd constant)

**The state digest is one sum (P716).** The states of every instance with a state, in plan order (systems, then
instances), are taken as one run of words: the words of each state numbered on from the last word of the state before
(`evstep_state_tally`, `src/evstep_states.c`; a state's tail word is padded with zeros as above). With `N` the sum of
the states' sizes, the state digest is `f(S + f(N + L))` with `S` the sum of `f(w_i + k_i)` over that whole run: with
one state it is that state's `evstep_word_digest`. For a fold, the words that hold only bytes of its own selector are
left out, and in the (at most two) words the selector shares with other bytes its bytes are read as zero (`S_kept`
below): a change confined to the selector changes nothing, and a change of any other byte changes one term of the run,
so a change inside one word outside the selector is always found (the proof below applies term by term). P702 chained
one digest per state instead (`h = f(f(h) + d)`), which cannot be split by region.

**Composition.** For the owned bytes `O`, `S_full = S_kept + T(O)` mod 2^64, exact, with `T(O)` the sum of
`f(w + k)` over the words wholly inside `O` plus `f(w + k) - f(mask_O(w) + k)` over the shared words.
`evstep_state_tally` yields `S_kept` and `T(O)` in one pass, or `T(O)` alone reading only the words `O` touches
(`whole` false). Checked for any data by `tests/evstep_sum_test.c` (the digest without the owned bytes against a
reference written from this definition, for seven spans; `T(O)` alone equals the whole pass's;
`S_kept + T(O) = S_full`) and fuzzed in `tests/evstep_digest_fuzz.c`.

**Reuse (P716).** A guard's before-digest is not computed again when the previous guard of the same step already read
the same bytes and only engine code ran since. The guards of a step run in the engine's loop (`src/evstep_loop.c`):
between one guard's last read (the states, last in `evstep_guard_after` and `evstep_guard_fold_after`) and the next
guard's first read, the engine calls no handler, fold or blob function (a blob function is reached only through a
view during a handler call, and `close_view` clears it) and writes only its own frame (`evstep_work`, locals); the
records it numbers and seals and the scratch it zeroes are written inside a guarded interval, and the plan's view
fields by `open_view` / `close_view`. So:

| Digest | Before value | Read anew |
|---|---|---|
| states, handler call | `f(S_full + f(N + L))`, `S_full` from the previous guard's after pass | none; the first guard of a step reads every state |
| states, fold | `f(S_full - T(O) + f(N + L))` | only the words `O` touches |
| states, after every call or fold | one pass over every state, compared; it yields `S_kept` and `T(O)`, so `S_full` for the next guard | every state |
| plan, fold | the previous fold's after value, when no handler call came between (a handler call writes the view fields) | none; otherwise the whole plan |
| plan, handler call; step bytes; window; scratch | as before | as before |

Every check is still made at the same point, on the same bytes and with the same refusal: a write between two guards
(which only a defect of the engine could make) is found by the next guard's after pass, whose comparison then fails
as it would for a write during that call; `tests/evstep_reuse_test.c` drives the guard functions with such writes,
into another state, into bytes the previous fold owned and into bytes the next fold owns, and a write into the plan
between two folds. Every byte of every state is still read after every handler call and every fold.

**Why a change inside one 8-byte word is always found.** `f` is a bijection of 64-bit words (each `x ^= x >> s` is
invertible and each multiplier is odd), and so is `w -> w + k_i`. Fix every word but `w_j`: the term `f(w_j + k_j)`
takes a different value for every value of `w_j`, so `S` changes by a non-zero amount mod 2^64, and `f(S + c)` is a
bijection of `S`. The chain step is a bijection of either argument when the other is fixed, so a changed region digest
changes the running value, and every later link keeps it different. Hence every change confined to one word (the tail
word included) of one state, so every single-bit and single-byte change, changes the digest, for any data: a proof,
not a probability, as CRC-32C's for a burst of up to 32 bits.

**Position and length.** `k_i` enters every term, so swapping two different words or moving a word changes the
digest except by collision; a plain sum or XOR of the words would miss both, and `f` being non-linear, two changes
that cancel in a sum (`+d` and `-d`, or bit 63 of two words) are found too. `n` enters the last step, so the same
bytes with one more zero byte give another digest. Changes spread over several words are missed only when the changes
of the terms add up to zero mod 2^64: a 64-bit collision, against CRC-32C's 32 bits. `perf_digest_words` (FNV over
words), which P701 timed, was not taken: its multiply carries a difference only upwards, so two changes confined to
the top byte of two words cancel with probability 2^-8, a structural weakness the fuzz target is built to find.

**Proof in tests** (`tests/evstep_digest_test.c` on the fixture `tests/flip.c`: two systems, three states of 21, 21 and
13 bytes at addresses 1, 5 and 3 past an 8-byte boundary, a fold owning bytes 3 to 9 of the first):
`a_change_of_any_bit_of_any_state_is_found` flips every bit of every state through the real guard, once from a handler
and once from a fold (outside the fold's own bytes), each refused `EV_REFUSED_STATE_CHANGED` naming the writer;
`a_change_of_any_value_of_a_sampled_byte_is_found` sets every other value of the first, last and tail bytes of both
odd sizes and of the bytes around the owned ones; `swapped_words_are_found`, `a_moved_word_is_found`,
`two_changes_that_cancel_in_a_sum_are_found`, `a_change_of_only_the_length_is_found`;
`a_change_that_keeps_the_low_half_of_the_digest_is_found` searches (birthday, about 2^16 tries) two values of a word
whose state digests agree in their low 32 bits and differ in the high ones, and has the guard refuse that change
(a comparison of 32 of the 64 bits accepts it). `tests/evstep_digest_fuzz.c` compares the word digest, whole and split
in two chained regions, with CRC-32C on random changes of up to 16 operations (bytes, words xored, swapped, moved,
compensated sums, top-byte and low-byte changes, any length up to 512 bytes, any of 8 alignments): any change the CRC
finds and the word digest misses, or any change inside one word the word digest misses, stops it.

**Measured** (`plan/wave5/perf.md` section 0, step P replay: `python3 -I -B tools/bench/perf/perf.py --work <work>
--core 15 --bin <bin> --only replay`, `<bin>` the release builds of section 0 at `wave5` 93e5337 and at this change,
the seed from `parity_old seed <work>/seed`; one core by `taskset`, best of five, the 1-minute load beside each run in
`<work>/perf/perf-load.txt`). The W1 file is byte for byte the same in both runs and replays `SAME` (`phase3_new replay
w1.raw verify 1`: result 0).

| Replay of the W1 file (7,267 records) | Seconds | Records a second | Load (1 minute) during the five runs |
|---|---|---|---|
| verify, before (CRC-32C) | 60.88 | 119 | 11.8 to 188.3 |
| verify, after (word digest) | 5.61 | 1,294 (10.8 times) | 77.2 to 89.0 |
| `fold_only`, before / after | 0.0709 / 0.0711 | 102,502 / 102,265 | 58.6 to 62.7 / 74.9 to 212.6 |

Where the verify time goes after the change (`perf record -F 2000`): `evstep_word_digest` 63.6% (with
`evstep_states_digest` 0.2%: the state digest), `rawfile_crc32c` 14.3% (the records' and the plan's digests),
`evstep_area_clear` 6.8%, `evstep_guard_after` 5.9%, `evstep_check_rest` 3.8%, `memset` 3.0%; before it,
`rawfile_crc32c` was 98.1%. The fuzz target ran `-seed=1 -runs=200000` clean, its run well under a minute.

**Mutations** (each alone, release build of `evstep_digest_test`, then restored): dropping the tail bytes, dropping
the position key, digesting the bytes before a fold's selector twice instead of before and after, skipping the last
state of each system, comparing 32 of the 64 bits (handler guard; fold guard), starting at word 1, a chain that
forgets the running value and a digest without the length each fail at least one directed test of
`tests/evstep_digest_test.c`.

## Measured: reuse and word digests (P716)

Step P replay on one core: `taskset -c 11 phase3_new replay w1.raw verify 1`, the release builds of `wave5` e23ce93f
and of this change, three runs each, alternating. P714's W1 file
no longer replays at e23ce93f with either build (`EVREPLAY_CATALOG` at record 2,320: catalogs changed since P714), so
the W1 file was made again from the same case and seed (`parity_new sim w1.case <P714 seed>/club.dlog`; the before and
the after build write it byte for byte the same): 1,453,160 bytes, 9,024 records, `SAME` (result 0) with both builds.
`tools/bench/phase3/tests/data/small.raw` replays `SAME` with both; `lib/rt/evhost/tests/data/wide_before.raw` is
replayed by `evhost_replay_test`, which passes.

| Replay of the W1 file (9,024 records) | Runs (seconds) | Records a second (best) | Load (1 minute) |
|---|---|---|---|
| verify, before | 18.64, 18.66, 18.79 | 484 | 7.8 to 10.4 |
| verify, after | 11.11, 11.03, 11.94 | 818 (1.69 times) | 7.8 to 10.4 |

Where the verify time goes (`perf record -F 1000`, flat). Before: `evstep_word_digest` 74.7%, `rawfile_crc32c` 12.7%
(mostly the plan and step-byte digests), `evstep_check_rest` 4.5%, `evstep_guard_after` 3.6%, `evstep_area_clear`
2.6%. After: `evstep_word_sum` 78.0% (one pass over every state per guarded call, plus the owned words of a fold),
`evstep_area_clear` 8.5%, `evstep_check_rest` 4.9%, `evstep_guard_after` 3.8%, `memset` 1.5%, `evstep_word_digest`
1.0% (the plan and the step's bytes); `rawfile_crc32c` is below 0.3%. The scans (`evstep_area_clear`,
`evstep_check_rest`, the window and scratch in `evstep_guard_after`) are not digests and are unchanged.

**A faster word digest (c): none taken.** The release build already vectorizes `evstep_word_sum` (SSE2, two words a
register, each 64-bit multiply made of three `pmuludq`). The same sum written as four lanes added at the end (the
same function: addition is associative) was vectorized the same way and replayed W1 in 10.54 s against 10.51 s for
the one-lane loop, so it was not kept. A cheaper mixer (one multiply) would keep the one-word guarantee, which needs
only a bijection, but weakens the spread of changes across words that the fuzz target compares with CRC-32C, so it
was not tried.

**Mutations** (each alone, applied to the source by a script outside the tree, then restored): the directed tests of the package
(release) and both fuzz targets, `setarch -R <binary> -seed=1 -runs=200000 -reload=0 -rss_limit_mb=2048`, per mutant.
Every mutant fails at least one directed test and the input fuzz target (six also the digest fuzz target); the model of
the input fuzz target was extended until each did (the guard sequences below):

| Mutant | Test files failing | One directed test that fails | Fuzz targets that fail |
|---|---|---|---|
| a fold's before value is `S_full`, owned terms not taken off | 13 | `a_fold_writing_its_own_selector_is_not_refused` | input |
| the first guard of a step reuses an unknown value | 15 | `a_fold_writing_its_own_selector_is_not_refused` | input |
| every before value read fresh (no reuse) | 1 | `a_reused_digest_still_finds_a_write_between_guards` | input |
| the after pass keeps `S_kept` as `S_full` | 12 | `a_fold_writing_its_own_selector_is_not_refused` | input |
| the after pass does not update `S_full` | 13 | `a_fold_writing_its_own_selector_is_not_refused` | input |
| a shared word that starts at the selector counted as wholly owned | 2 | `a_change_of_any_bit_of_any_state_is_found` | digest, input |
| one middle owned word left out of `T(O)` | 3 | `a_fold_writing_its_own_selector_is_not_refused` | digest, input |
| the second shared word dropped | 14 | `a_fold_writing_its_own_selector_is_not_refused` | digest, input |
| a one-word part after the selector dropped | 3 | `a_fold_writing_its_own_selector_is_not_refused` | digest, input |
| the plan digest always reused around folds | 9 | `a_reused_digest_still_finds_a_write_between_guards` | input |
| the plan digest still reused after a handler call | 4 | `longest_length_twin_runs` (emit) | input |
| each plan region digested one byte short | 1 | `a_change_of_any_bit_of_the_plan_is_found` | input |
| the step bytes' last partial block one byte short | 1 | `a_change_of_any_bit_of_the_step_bytes_is_found` | input |
| the step bytes' block chain forgets earlier blocks | 1 | `a_change_of_any_bit_of_the_step_bytes_is_found` | input |
| the word term's position key shifted by one | 14 | `a_fold_writing_its_own_selector_is_not_refused` | digest, input |
| `evstep_call`'s payload left out of the step bytes | 2 | `a_change_of_any_bit_of_the_step_bytes_is_found` | input |

One more mutant was found equivalent and its code removed: a fold's before step also stored `S_full`, which the after
pass always overwrote before any use.

## Lifted terms and zero pages (P752)

**The cost.** With the flag every handler call and every fold ends with one pass over every state of the application
(the table above), and nothing can remove a pass without changing an outcome (below). P716 made a pass a word sum;
with the club's Money system the states grow to about 20 MB, mostly zeros (fixed-capacity tables), and the pass was
94% of a replay (T650c). P752 makes the pass cost what the non-zero words cost, and keeps every comparison's answer.

**Definition.** The guard sums lifted terms `g(w, i) = f(w + k_i) - f(k_i)` instead of `f(w + k_i)`
(`evstep_lifted_term`, `evstep_lifted_sum` in `src/evstep_digest.c`; the tally's `lifted` flag, set by the guard
only). A zero word adds exactly 0, so the sum skips, without computing a term: a 4,096-byte page that `memcmp`
finds equal to a constant zero page, a 32-byte block whose words OR to zero, and a zero word. Every other word costs
two terms (`f(w + k_i)` and `f(k_i)`) where it cost one. `evstep_zero` (the entry check, the window, the scratch and
the step-end pass) compares with the same zero page by `memcmp`, 4,096 bytes at a time: the same answer, faster.

**Why every outcome is the same, for any memory.** For a run of words at positions `P`, the lifted sum is the old sum
less `Z(P)`, the old sum of zeros at those positions (`tests/evstep_lift_test.c` checks this identity for six
patterns, eight alignments, thirteen lengths around the block and page sizes and five first positions, and the
fuzz target on every state after every guard). `Z(P)` depends only on positions. Every comparison the guard makes
compares two values taken over the same positions with the same owned span: a handler's before value (`S_full`, all
words) with its after pass (all words); a fold's before value (`S_full - T(O)`, every word but those `O` covers, the
shared words masked) with its after pass over the same span. Both sides lose the same `Z`, so
`lifted(a) = lifted(b)` exactly when `old(a) = old(b)`, and `f(S + f(N + L))` is a bijection of `S` for a fixed `N`.
So every check gives the answer it gave before, at the same point, on the same bytes: the same refusal, the same
refused step and instance, the same area and states afterwards, the same `rt.step_refused` record. This is an
identity, not a probability; the old sum's guarantees (a change inside one word always found; a 64-bit collision
for the rest) carry over unchanged because the compared answers do. The old sum stays (`lifted` false) for
`evstep_states_digest`, the merged tests of the sum and the reference of the fuzz target.

**Designs judged and not taken** (step 0 of the brief):

- *(a) one digest per group, the steps re-run on a mismatch.* Not the same detection: a write that a later call of
  the group undoes (`a_write_undone_by_a_later_call_is_refused_at_the_first`: a handler flips a byte of another
  instance's state, the next fold flips it back) leaves the group's end digest equal, so the group passes where
  today the first call is refused; no digest of contents at two points can see a change that was undone between
  them. The re-run is not sound either: replay and the host fold the steps' records into the states as they go, the
  engine keeps no copy of the states (20 MB), and a write that depends on memory outside the model need not happen
  again (ruling BV4, `perf-review.md` 3.1).
- *(b) per-instance digests kept up to date.* A stored digest proves nothing about memory a stray pointer may have
  written since; the only proof that an instance did not change is reading it, which is the pass itself.
- *(c) `mprotect` of the states during a call.* States are the application's globals, not page-aligned, sharing pages
  with other globals (the kit's area and scratch, module data), so a fault would also come from legitimate writes;
  a fault in a call must become today's outcome, which is a refusal after the call returns with every other check in
  its order, so the handler would have to unprotect, record and resume (a `mprotect` from a signal handler, not
  async-signal-safe by POSIX); ASan and libFuzzer install their own SIGSEGV handlers; and two `mprotect` calls per
  guarded call and per fold over hundreds of state pages are syscalls the pure engine does not make today.
- *Fewer passes:* none can go. Each pass sits between two calls, and a write in one call that the next call undoes is
  visible only to a pass between them; dropping a fold's pass would also move a refusal to the next call.
- *Lifted terms (taken):* the same passes and comparisons, cheaper per pass. Its cost is honest: a page with any
  non-zero byte is scanned by blocks and words, and each non-zero word costs two terms instead of one, so a fully
  dense state is about twice as slow per pass as before (no merged state is: W1's are 90.6% zero blocks).

**Measured** (release builds of `wave5` aae6b143 and of this change, `taskset -c 11`, alternating; load figures as
measured):

| Run | Before (s) | After (s) | Faster |
|---|---|---|---|
| W1 verify replay (`phase3_new replay w1.raw verify 1`, P716's file, 9,024 records, `SAME`; Venue and Front, 4 MB of states, 90.6% of 64-byte blocks zero), load 5 | 10.82, 10.82, 10.75 | 2.84, 2.90, 2.85 | 3.8 times |
| `tests/evstep_bulk_steps_test.c`: 60 steps on 21 MB of states (the `bulk_large` layout: a dense 1/64 prefix and one word in every fifth page; three guarded passes a step) | 0.528, 0.526, 0.526 | 0.100, 0.089, 0.097 | 5.5 times: 8.8 ms to 1.6 ms a step |
| demo replays: `crash_points_1`, `crash_points_2`, `replay_of_clean_run_is_same` (tiny states) | 0.187, 0.259, 0.012 | 0.125, 0.170, 0.008 | 1.5 times |
| `//tools/parity/new:new_program_test` alone (the club run twice on a real directory, the second replaying with the flag) | 1.04, 0.99, 0.99 | 1.01, 1.00, 1.03 | none: 0.13 s of CPU, the rest is syncs |

Where the time goes (`perf record`). W1 before: `evstep_word_sum` 78% (P716's profile). After: the scan of non-zero pages and
their terms (`lifted_blocks`) 42%, `memcmp` 39% (zero pages of the states, and the area checks `evstep_area_clear`,
`evstep_check_rest` and the window, which were 1.5% to 8.5% before and are not digests), `memset` 5%, the step bytes'
and plan's word digests 5%. The 20 MB plan before: `evstep_word_sum` 99.4%; after: `memcmp` 53%, `lifted_blocks` 44%:
the zero pages now cost what reading them costs.

W1 after, by caller (`perf record` for time, 2.89 to 2.96 s at load 58; callgrind's call tree to split `memcmp`, `memset`
and the word digest between their callers): the work of `check_states` is about 93% of the replay. State sums about 69%
(`lifted_blocks` 42%, the zero pages' `memcmp` 26%): one full pass after each of 10,225 handler calls
(`evstep_guard_after`, 45% of the sums' instructions) and each of 8,186 folds (`evstep_guard_fold_after`, 36%), the
before passes reusing most of the last digest (17% and 3%). The zero checks of the step area about 16%:
`evstep_area_clear` at a step's start and `evstep_check_rest` at its end each read the unused rest of the area (5.6%
each, 4,244 steps), the window and scratch checks of `evstep_guard_after` 4.4%. The plan digest (`evstep_word_digest`)
4.5%; clearing the scratch before each call (`memset`) 4%. Everything outside the guard about 7% (`resv_blob_text`
1.5%, SHA-256 1.5%, `declare_prepare` 0.7%, CRC-32C 0.6%). The club with Money (T650c, about 20 MB, 5,738 microseconds a record)
is not merged at aae6b143 and was not measured; the 20 MB plan stands in for it, and its gain depends on how many
pages of Money's states hold a non-zero byte.

**Mutations** (each alone, by a script outside the tree, then restored; directed tests of the package in release and
`setarch -R <binary> -seed=1 -runs=200000 -reload=0 -rss_limit_mb=2048 -artifact_prefix=/data/simple-cache/P752/` of
`evstep_lift_fuzz`):

| Mutant | Directed tests failing (of the nine guard and sum test files) | Fuzz (`evstep_lift_fuzz`) |
|---|---|---|
| a zero page test inverted (non-zero pages skipped) | 9 | fails |
| a zero block test inverted | 18 | fails |
| a zero word test inverted | 31 | fails |
| a block's zero test reading its last word only | 16 | fails |
| the term not lifted (`f(w + k)` alone: a word changed from 0 to `-k` would add 0) | 27 | fails |
| a block's first position not advanced | 5 | fails |
| a page's first position counted in bytes | 4 | fails |
| a short tail (under 8 bytes) dropped | 14 | fails |
| the tally's sum mode swapped (`part_sum`) | 32 | fails (the tally check; the guard's answers alone stay equal, since any per-position constant leaves them) |
| the tally's term mode swapped (`part_term`) | 31 | fails (likewise) |
| the guard's before tally not lifted | 46 | fails |
| the guard's after tally not lifted | 46 | fails |
| `evstep_zero` checking only its first 4,096 bytes | 4 (`call_byte_past_the_reservation_is_refused` first) | passes (it drives no area check); `evstep_input_fuzz` fails |
| no zero page skip | 0 | passes: equivalent, a zero page adds 0 either way (speed only) |
| no zero block skip | 0 | passes: equivalent (with the skip removed outright the unused `zero_block` does not compile) |
| no zero word skip | 0 | passes: equivalent |

**Named constants at ±1** (each alone in `src/evstep_internal.h`, then restored; every test of `lib/rt/evstep` and
`lib/rt/evhost` in san, 46 result files with 373 tests, and 200,000 runs of each of `evstep_lift_fuzz`,
`evstep_input_fuzz` and `evstep_digest_fuzz` with the same flags). Every value changes outcomes: a block or page that is
not a whole number of words starts the next one at a byte that is not a word's first, so its words get other positions
than the old sum gives them, a tally's parts no longer add up to the state's sum, and clean folds are refused.

| Mutant | Tests failing (san) | Out of bounds | Fuzz targets that fail |
|---|---|---|---|
| `EVSTEP_ZERO_BLOCK = 31` | 88 (81 of `evhost`: clean runs refused; 7 of `evstep`, `evstep_bulk` and `evstep_lift` among them) | `zero_block` reads 32 bytes of a 31-byte block: one byte past the last block of a state; `a_lifted_sum_reads_no_byte_past_its_count` fails on ASan's heap-buffer-overflow in `zero_block` | lift, input |
| `EVSTEP_ZERO_BLOCK = 33` | 13 (`evhost_crash_die` first) | `zero_block` reads 40 bytes of a 33-byte block: up to 7 bytes past a state; the same test fails on the same ASan report | lift, input |
| `EVSTEP_ZERO_PAGE = 4095` | 5 (`evstep_bulk/a_fold_writing_its_own_bytes_is_not_refused` first) | none: `zero_page`, the `memcmp` and the page's blocks follow the constant | lift |
| `EVSTEP_ZERO_PAGE = 4097` | 5 (the same) | none | lift |

Before `a_lifted_sum_reads_no_byte_past_its_count` (each length summed again from a heap copy of exactly that many
bytes) the two block values were already killed by their changed outcomes, but no test reported the read past the
block: the other tests sum inside larger static arrays, where the extra bytes are in bounds.

The unmutated build passes the same tests and 200,000 runs of the fuzz target. The new directed tests
(`evstep_bulk_test`, `evhost_stray_state_test`) were also run on the engine of aae6b143, built from the same test
sources: all pass there too, so each stray write they make is refused before and after P752 with the same result.

## The plan digest from sums (P752b, lead (d))

Between the full plan digest taken after a handler or a fold and the digest taken before the next call, only the
engine runs, and the only plan memory it writes is the view of the turn's instance (`open_view` before a handler,
`close_view` after it; the per-call view fields of the table above). The plan digest is
`chain(chain(chain(chain(0, d_plan), d_kinds), d_refs), d_instances)` with `d = close(word_sum(bytes, 0), bytes)`, so
the guard keeps two values from each full digest (`evstep_plan_digest`, `src/evstep_plan.c`): the head of the chain over
the `evplan` object, the kind rows and the references, and the word sum of the instance table. Around `open_view`
and `close_view` it moves that sum by the view's word terms (`evstep_view_terms` before, `evstep_view_moved` after:
the terms of the view's words at their positions in the table, row `first_instance + number`), and the digest before
a call (`evstep_plan_now`) is the head chained to the closed sum, with no table read. The digest after every call
stays a full pass, compared with the value before, so every write a handler or a fold makes into the plan is
compared exactly as before.

**Why the outcomes are the same.** A word sum is a sum of independent terms, one per word and position, so the sum
of a table whose view words changed is the old sum less the old view words' terms plus the new ones'; the moved
value equals the full digest of the same bytes, as an identity (`a_view_the_engine_moves_keeps_the_plan_digest_whole`,
every instance of the fixture's system, against the reference digest written from P716's definition). Plan memory
that changes between the full digest and the next call by anything other than the engine's view writes is the same
class as a stray write into the guard's stored digest: it was outside the guard's model before (the before digest of
a fold already reused the previous fold's after value, "Reuse") and it stays so; the after digest of the next call
still reads all of it (`a_write_beside_the_view_needs_the_full_digest`: a write next to the view leaves the moved
value as it was and the full digest differs, equal to the reference). An instance table past one table part
(`EVSTEP_TABLE_PART`) or without rows keeps the full digest before every call too.

**Measured** (W1, `phase3_new replay w1.raw verify 1`, `taskset -c 11`, three interleaved runs; medians):


| Build | Runs (s) | Median (s) |
|---|---|---|
| P752 (eee2bac0) | 2.854, 2.898, 2.922 | 2.898 |
| with (d) | 2.790, 2.842, 2.905 | 2.842 (2%) |

A further run, at another load, gave 3.103 and 2.996. The digest of the plan was 4.5% of W1 after P752; (d) removes the
pass before each call and keeps the one after it, so about half of it goes.

**Mutations** (each alone, then restored; every test of `lib/rt/evstep`, `lib/rt/evhost` and `lib/rt/evreplay` in release
and 200,000 runs of `evstep_input_fuzz` and `evstep_lift_fuzz`, flags as below):

| Mutant | Directed tests failing | Fuzz targets that fail |
|---|---|---|
| the view not moved after `open_view` | 7 (`evstep_blob/a_window_does_not_outlive_its_call` first) | input |
| the view not moved after `close_view` | 41 | input |
| the view's word offset in its row dropped | 42 | input |
| the instance's number in its system dropped from the row | 8 | input |
| every row summed at position 0 | 13 | input |
| the move's sign swapped | 42 | input |
| sums kept without instances | 1 (`without_instances_the_plan_digest_chains_a_zero`) | lift (the plan check with no instances) |
| sums kept past one table part | 0 | none: needs an instance table over 1 GB, which no test can build |
| the digest before a call always full | 1 (`a_write_beside_the_view_needs_the_full_digest`) | none: equivalent, speed only |
| the digest before a call always from sums | 241 | input, lift |
| `INSTANCE_WORDS` - 1, + 1 | 3 each (`evstep_plan`) | lift |
| `VIEW_WORD` - 1, + 1 | 42 each | input |

`INSTANCE_WORDS` and `VIEW_WORD` are computed from `sizeof` and `offsetof` (with `_Static_assert`s that a row and a view
are whole words). `INSTANCE_WORDS` at ± 1 gives the rows other positions in the full and the moved digest alike, so
the two still agree and only a comparison with the reference definition finds it; `VIEW_WORD` at ± 1 moves the
wrong words, so clean calls are refused.

## Page copies of the state pass (P752b, ruling CF)

**What it is.** An optional buffer of the engine config, `evstep_engine.pages` and `page_count` (`evstep_page`, in
`evstep.h`: a source pointer, the page's first word position, its lifted sum, a seal and a 4,096-byte copy). With a
buffer, the lifted state pass (`part_sum` in `src/evstep_states.c`, the guard's tallies only) sums each state through
`evstep_cached_sum` (`src/evstep_cache.c`): the words before the first 512-word boundary of the global word positions
and after the last one are summed as before (`evstep_lifted_blocks`); each whole grid page between is skipped when
zero (`evstep_zero`), as before; a non-zero page is looked up in up to `EVSTEP_PAGE_PROBES` (4) slots from slot
`first_word / 512 % page_count`, by its source address and first word position. A slot that holds the page and
whose seal matches its sum gives its sum only when the whole page equals the copy byte for byte (`memcmp`); any
difference recomputes the page's lifted sum from the state and refreshes the copy, the sum and the seal. A page
that finds neither its slot nor an empty one in the probes is summed as without the buffer and never stored: no
slot is evicted and no page is skipped. A NULL buffer or a `page_count` of 0 is the code before the cache exactly
(`part_sum` calls `evstep_lifted_sum`).

Every returned value is the lifted sum of the page's bytes as they are at that moment: either it was just computed
from them, or the bytes equal, byte for byte, the bytes it was computed from, under the same position. So every
comparison of the guard gets the same values as without the buffer, and every outcome is the same ("Lifted terms",
above, for why the values decide the outcomes). The seal (`evstep_page_seal`: a word chain of a salt, the position
and the sum, a bijection of the sum for a fixed position) makes a write into a stored sum a recompute, never a wrong
sum: the changed sum no longer matches its seal.

**Who has one.** `lib/rt/evreplay` (`EVREPLAY_PAGES`, 256 pages in `evreplay`: 1,056,768 bytes; `sizeof(evreplay)` from
27,768 to 1,084,536 bytes; `evreplay_memory_bytes` unchanged) and the test kits of this package (`KIT_PAGES`, 8, in
`lab_kit`). The live host (`lib/rt/evhost`, `apps/club/app`) has none and keeps `check_states` off. W1's states hold
about 110 non-zero grid pages a pass (460 KB of the 4.1 MB, P752's profile); 128, 256, 512 and 1,024 pages measured
within noise of each other (medians 2.237, 2.189, 2.148 and 2.244 s in one interleaved set at load 22), and 256 leaves
the probes room (a load under one half). Static memory: writable static
data of `phase3_new` from 66,264,780 to 67,321,548 bytes; no RAM budget lists a binary that links `evreplay`
(`gate/products/business-apps/ram-budget.toml` lists the lockers binaries only), so no pin moves.

### Limits of the guard with the cache (ruling CF1)

The guard's own memory is trusted, as its digests are without the cache: a stray write into the stored before value
of a guard (`evstep_work`) between the before and the after pass can already make a changed state compare equal,
and nothing checks the guard against itself. The cache is the same class of trust, and strictly stronger than a
stored hash for every page it holds: a sum is reused only when the whole page equals its copy byte for byte, so no
collision of any digest lets a change through, and a write into the copy, the sum, the seal or a tag is a recompute
(`tests/evstep_cache_test.c`). The one gap is a state page that comes to equal a copy the stored sum was not computed
from, which needs a write into the copy: a write that changes a state page and its copy identically between two
passes (`a_page_and_its_copy_written_alike_is_the_named_gap` shows it, and the same write into the state alone is
refused), or a write into a copy while its page is not summed (inside a fold's owned bytes, or zero) that a later
write into the state matches before the page is summed again. The stale sum is then used and that change passes.
It is the same class as a stray write into the guard's stored digest today: it needs a write into the guard's own
memory that matches the state's change, and a stray write into the stored digest that matches the state's change
passes today in the same way. The differential fuzz found the second form: it spoiled a copy byte during a fold
that owned the page and flipped the same state byte with `0xFF` two guards later. The fuzz now puts back a spoiled
copy byte that the guard's pass did not refresh, so it no longer makes the coordinated write; the engine is
unchanged. The cache lives in the replay's memory beside the plan, next to
nothing a module is given a pointer to.

**Measured** (W1, `phase3_new replay w1.raw verify 1`, `taskset -c 11`, three interleaved runs; medians):


| Build | Runs (s) | Median (s) |
|---|---|---|
| P752 (eee2bac0) | 2.854, 2.898, 2.922 | 2.898 |
| with (d) | 2.790, 2.842, 2.905 | 2.842 |
| with (d) and the cache (256 pages) | 1.807, 1.835, 1.899 | 1.835 (35% under (d), 37% under P752) |

Every run ends `SAME` (result 0) over the 9,024 records. 1.835 s is under the 2.16 s goal of P752b.

**Mutations and constants** (each alone, then restored; every test of `lib/rt/evstep`, `lib/rt/evhost` and
`lib/rt/evreplay` in release and 200,000 runs of `evstep_input_fuzz` and `evstep_lift_fuzz`, `setarch -R <binary>
-seed=1 -runs=200000 -reload=0 -rss_limit_mb=2048`). The differential fuzz (`evstep_lift_fuzz`) picks, per input, no
buffer (NULL, or 8 pages with a `page_count` of 0), 3 pages or 8, and spoils a stored sum, seal or copy byte during
a guard; the guard's answers must equal the old guard's after every guard, and each state's cached sum (a separate
3-page buffer) its lifted sum.

| Mutant | Directed tests failing | Fuzz targets that fail |
|---|---|---|
| the seal not checked | 2 (`evstep_cache`) | lift |
| the copy not compared (`memcmp` taken as equal) | 12 (`evstep_bulk_steps` first) | lift |
| a slot matched by its source alone | 1 (`a_page_is_cached_on_the_grid_of_its_position`) | lift |
| an empty slot never claimed | 7 | lift |
| every page's home slot 0 | 2 | lift |
| a page past a full cache counted as 0 | 6 | lift |
| the copy not refreshed | 2 | lift |
| the seal not refreshed | 2 | lift |
| the grid ignored (pages from the state's first byte) | 1 | lift |
| a head of a whole page when the state starts on the grid | 1 | lift |
| zero pages cached | 1 | lift |
| the seal without the position | 1 (`tags_moved_onto_an_equal_page_are_recomputed`) | lift |
| a `page_count` of 0 not taken as no cache | 2 | lift (a division by zero) |
| NULL pages not taken as no cache | 1 | lift |
| the guard's before tallies without the cache | 3 | lift |
| the guard's after tallies without the cache | 1 | lift |
| `evreplay` without the cache | 0 | none: speed only (no replay test has a whole non-zero page; the W1 timing is its measure) |
| `EVSTEP_PAGE_BYTES` 4,095 and 4,097 | 11 each (`evstep_bulk_steps` first) | lift |
| `EVSTEP_PAGE_PROBES` 3 and 5 | 0 | none: equivalent (which pages are cached, never a value) |
| the seal's salt - 1 and + 1 | 0 | none: equivalent (any salt keeps the seal a bijection of the sum) |
| `EVREPLAY_PAGES` 255 and 257 | 0 | none: equivalent (capacity only) |

The fuzz checks beyond the old guard's answers: after a whole pass of a handler guard every stored page whose state
page is not zero equals its copy; on a buffer of three equal pages at a fuzzed grid offset, the pages sit in their
home slots on the grid, zero pages are never stored, a page summed at another position takes the next slot, and
tags moved onto an equal page at another position are recomputed; every stored entry is on the grid, not zero, and
its sum and seal are those of its copy.

## The running form and the reference (P710f, format2.md 2.1, rulings BX1 and BY)

A routed input (`origin` set) runs on a copy of its payload inside the area, its **running form**: the 64-byte
prefix of a RECEIVED record (frame, origin, head), the payload, zero padding; `max(64 + round8(len), 72)` bytes,
sealed over that size (the frame's size field holds it). Handlers and folds get the head and `start + 64`, so a read
past the payload sees its padding, then the step's outputs, live and in replay alike (C8), and a write into it is
found as before. The first record of a routed step is checked by its running form (its CRC, which covers the size field), not by
`rawfile_parse`, which in format 2 refuses a type 2 record that is not 72 bytes.

**At the step's end**, when no refusal came, the running form's seal is checked again: a write into it refuses the
step `EV_REFUSED_SEAL_BROKEN` naming no instance, also without `check_states` (ruling BY4: before, such a step was
found only at `rawfile_commit`, `RAWFILE_DAMAGED`). With `check_states` the guard has already refused the writing
call, naming it, so the end check never decides there. A write that also reseals the copy is not seen live without
`check_states` (the check is the seal the design specifies, not a compare with the origin); the stored form drops the
copy, and replay, which runs with `check_states`, refuses that step where the live run did not.

**Format 1 is still the stored form (the transitional branch P710h removes).** `evstep_run` stores the running form
as it is, which in format 1 is the RECEIVED record of today byte for byte: for `len` 0 it stays 64 bytes, because a
format 1 parse refuses a 72-byte RECEIVED of length 0. `evstep_run_by_reference` (in `src/evstep_internal.h`, not in
the public header, which stays the copy of runtime.md 3.8) is the format 2 step: its running form is 72 bytes for
`len` 0 to 8, and a step that is not refused is compacted:

1. the 72-byte reference is written at `start` (`rawfile_put_event` for the prefix, the size field 72, the origin's
   frame CRC `origin->crc` at byte 64, bytes 68 to 71 zero, sealed over 72);
2. the outputs `[start + running, end)` move with `memmove` to `start + 72`, down by `round8(len) - 8` (nothing moves
   for `len` 0 to 8: the running form is already 72 bytes, so an empty input's outputs sit 8 bytes higher than in
   format 1 from the step's start, inside the same reservation, P710b);
3. the freed bytes are zeroed and `end` set; `result.bytes` is the stored size.

A refused step by reference is the reference and the refusal record (the step is zeroed as before; no copy is
written). The room check of an input uses its running form, which P710b's reservation always holds.
P710h makes `evstep_run` the step by reference and deletes the branch (`by_reference`, `evstep_put_stored`'s format 1
arm, and the 64-byte running form of an empty input).

**The guard is unchanged and decides as before.** Its region digest from `base` covers whatever lies before the
call's first output, so it covers the running form as it covered the full input; in format 1 that is the same bytes,
so every digest, refusal and refused call is what it was. By reference, the only difference is an empty input's
running form: 8 more zero bytes, inside the region. The end check and the compaction run after `evstep_process`,
after every guard, and a refusal keeps its first fault, so no stray write the guard refused is refused differently:
the guard code is untouched, every merged guard test (`check`, `memory`, `window`, `fold_guard`, `guard`,
`call_guard`, `digest`, `reuse`, `bulk`, `cache`, `plan`, and the order test's pinned routed record) passes
unchanged, and `evstep_lift_fuzz` (200,000 runs, seed 1) is green.

**Cost.** The CRC passes over a routed payload are as many as before (a seal, the check in the loop, the end check,
and the check in `evstep_verify_seals` with the flag, against a seal, the parse in the loop, `evstep_verify_seals`
and the parse in `rawfile_commit`); by reference the commit parses 72 bytes and compaction adds one `memmove` of the
outputs. W1 replay (`replay w1.raw verify 1`, 9,024 records, `taskset -c 11`, six interleaved runs each, the machine
at load 25 to 30): before 1.95 to 2.06 s (median 2.00), after 1.95 to 2.03 s (median 2.01): no change measurable.

### Mutants of the running form and compaction (P710f)

Each mutant of `src/` was built and run against the package's 217 tests and `evstep_input_fuzz` (seed 1, 200,000
runs); every one fails both (`/data/simple-cache/P710f/b/mutants.py`, `mutants2.py`).

| Mutant | Directed tests failing | `evstep_input_fuzz` |
|---|---|---|
| the move's source at `start + 72`, its length 8 short | 5 each | fails |
| the move's destination 8 higher | 6 | fails |
| the freed bytes not zeroed, or 8 of them left | 5 each | fails |
| `end` 8 past the outputs | 6 | fails |
| the end seal check off | 1 (`a_write_into_the_input_copy_is_refused_as_a_broken_seal`) | fails |
| the running check 8 bytes short | 17 | fails |
| the running form `64 + round8(len)` for every length | 2 | fails |
| the running form 80 for an empty input | 3 | fails |
| the 72-byte running form also in format 1 | 3 | fails |
| the padding not zeroed | 1 | fails |
| the origin's CRC 4 bytes later, or not copied | 8 each | fails |
| the reference's size field the full record's | 8 | fails |
| the stored form always the running form | 3 | fails |
| compaction only past 72 bytes | 2 | fails |
| the handled payload 8 bytes late | 9 | fails |
| a running form for a driver input | 127 | fails |
| the first record parsed as a record | 3 | fails |
| the size field read at byte 5 | 17 | fails |
| the room check by the format 1 size | 1 (`a_routed_input_past_a_bench_step_is_no_room`) | fails |

A first round left five alive, which the tests then added (stale bytes under the padding, a driver input in both
forms, a bench step that only the format 1 size fits, empty outputs at their largest) now kill; a sixth, the running
check without its compare of the size field, was equivalent (the CRC covers the size field), so the compare was
removed.
