# evtest: the test bench and the module kit

`evtest` is the bench every module test is written on. It builds, inside a caller-supplied `evtest` object, an
application with one system holding the instances of ONE subsystem (plus the system-scope instances and the foreign
catalog the test lists), plans it with `evplan_build` in `EVWIRE_BENCH` mode, and then lets a test fold stored events
into state, deliver one event to one module and read what the module emitted, with the checks the host applies
around a handler. The kit, `evtest_kit`, wraps an unchanged `evtest` and adds what a host does around it: a journal
of every fold so state can be refolded, presets, the blob window, the detail of a refusal, a whole step with the
cascade, folding a delivery's outputs, and the "spoiled" guard. `evtest.h` is a byte-for-byte copy of the fenced
block of section 3.12b of `plan/wave5/runtime.md` (3.12 plus the added lines). The library is a runtime package
(`lib/rt/evtest`); only test targets may use it (`test_may_use` of `tools/evscopes.toml`). It is not a test kit in
the border check's sense, because the public header lives next to the README and not under `tests/`. The kits it is
tested with, `:fixture` and `:chain`, are.

It does no I/O, allocates nothing, has no writable data, never recurses, and every index, count and length is
checked before use, the journal's included. The `evtest` object is 48,320 bytes and `evtest_kit` about 100 bytes
more (a test keeps both under 64 KiB): declare them `static` (the sealed frame limit applies to tests).

## How a module test is written

Write it on the kit. List the instances of the subsystem with a state object each, give the kit an area, a scratch
and a journal, name the kinds the system takes as driver inputs, and open. Then fold, deliver or step, and compare
outputs with `evtest_expect`. This is `tests/evtest_kit_example_test.c` on the fixture system `chain` of
`tests/chain.h` (`chain.left` answers `chain.go` with a `chain.hop1`, `chain.right` does too, `chain.relay`
cascades `hop1` to `hop2` to `hop3`, `chain.book` folds them into `chain.log` and `chain.tally`):

```c
static evtest_kit kit;
static _Alignas(8) unsigned char area[4096];
static _Alignas(8) unsigned char scratch[64];
static _Alignas(8) unsigned char journal[8192];

static bool open_kit(void) {
    evtest_config config = {.system_name = "chain", .subsystem = chain_subsystem(CHAIN_ALL, 0),
                            .module = "chain.left", .area = area, .area_bytes = sizeof area,
                            .scratch = scratch, .scratch_bytes = sizeof scratch};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = 1024,
                               .inputs = chain_inputs, .input_count = chain_input_count};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

static void t_a_go_is_answered_by_one_hop_and_folded(ctest_t *test) {
    chain_go order = {.act = CHAIN_ACT_HOP, .arg = 2, .reserved = 0};
    chain_hop hop = {.from = 2, .depth = 1};
    evtest_event event = {.kind = CHAIN_GO, .len = sizeof order, .payload = &order, .time_us = 5000};
    evtest_expect expected = {.kind = CHAIN_HOP1, .len = sizeof hop, .payload = &hop};
    CHECK(test, open_kit());
    CHECK_EQ_I64(test, evtest_kit_deliver(&kit, &event), EVTEST_OK);
    CHECK(test, evtest_only_output(&kit.bench, &expected));
    CHECK_EQ_I64(test, evtest_kit_fold_outputs(&kit), EVTEST_OK);
    CHECK_EQ_U64(test, chain_tally_of(&kit.bench)->folds, 1);
}
```

`evtest_kit_deliver` calls the one module named in the config, as `evtest_deliver` does; `evtest_kit_step` runs the
event as a host step instead (every handling instance, the cascade, every fold). Read state with
`evtest_state(&kit.bench, ...)` and outputs with `evtest_output(&kit.bench, ...)`. Set state no fold reaches in a
test's time with `evtest_kit_preset` (a count at `UINT32_MAX`). After a refusal the kit has already refolded, so a
test simply goes on. A module's fuzz target folds stored records (`stored` true) with extreme values before it
delivers or steps (ruling T1), and may compare its states with a fold of the journal after every call, as
`tests/evtest_kit_fuzz.c` does.

The plain bench (`evtest_open`, `evtest_fold`, `evtest_deliver`) is unchanged and still works: a delivery, a fold
and a read take the same arguments as before, and a kit's `bench` member is such a bench.

## What the bench checks that the host checks

| Check | Where |
|---|---|
| the wiring rules of `EVWIRE_BENCH` (findings 1 to 20 except the strict-only finding 8, the state-sharing rule of `evplan`, finding 23 the cascade cycle) | `evtest_open` |
| a system-scope instance is named after `system_name` (finding 3, also in bench mode) | `evtest_open` |
| the kind has an entry in the system (the rt catalog, the subsystem catalog, the foreign catalog) | `evtest_fold`, `evtest_deliver` |
| `evcat_layout` of the event, and `evcat_values` unless `stored` | both |
| the named instance has a handler row for the kind | `evtest_deliver` |
| the handler runs through `evstep_call` with `check_states`: the declared emits, `most`, lengths, open reservations, the layout and values of every emitted record, zero padding, and the memory checks of section 3.8 (a change to any state, to the plan, to the step's bytes before the call, to the scratch past the module's size, a byte past the reservation) | `evtest_deliver` |
| the outputs are parsed again with `rawfile_parse`, `evcat_layout` and `evcat_values`; a failure is `EVTEST_OUTPUT` (a runtime defect, never a module one) | `evtest_deliver` |
| the area is zero past the outputs on entry to the engine: it is zeroed at open and the previous outputs are zeroed before each call | `evtest_open`, `evtest_deliver` |
| scratch is zeroed before every call and has the size the module declares | the engine |
| a handler sees every state as of the last fold; a fold row sees the event as the host's fold does (`seq`, `time_us`) | `evtest_fold` |

## What the bench does not do

No raw file (nothing is written, there is no crash point, no group, no `COMMIT`), no links and no routes (the
application has no routes, so strict-only findings 21, 22, 24, 25 and the three link rules do not apply), no outlets
delivered, no driver, no inbox, no cascade (an output is not delivered to anyone: feed it to the next bench or to
`evtest_fold` yourself), no folds of outputs (`evtest_deliver` folds nothing), no clock (`time_us` is the test's),
no blob window, and no `rt.started` step. Budgets are not checked at open: the step budget is the area.

The kit adds the cascade (`evtest_kit_step`), folds of outputs, the blob window and refolds. Neither has a raw
file, links, routes, outlets, an inbox, a clock, a routed (RECEIVED) input or an `rt.started` step.

## Results

| Result | Returned by | Meaning |
|---|---|---|
| `EVTEST_OK` | all | done; after `evtest_deliver` the outputs are in place |
| `EVTEST_ARG` | all | a NULL bench, config or event (but not a NULL report); a bench that is not open; `system_name`, `subsystem` or `module` NULL; no instance of that name in the system; `area` NULL, not 8-aligned or below `EV_STEP_REFUSAL_BYTES`; `scratch` NULL with bytes, not 8-aligned, or smaller than the largest `scratch_bytes` of a module of the system; `shared` NULL with a count; an event with a NULL payload and `len` > 0; a delivery whose payload lies inside the bench area (its outputs are zeroed before the call); a next number within `EV_MAX_STEP_BYTES` of `UINT64_MAX` |
| `EVTEST_MEMORY` | `evtest_open`, `evtest_deliver` | the subsystem needs more than the bench tables; or the area is smaller than the engine needs |
| `EVTEST_WIRING` | `evtest_open` | `evplan_build` refused the application: any finding of `evwire` or `evreach` that applies in bench mode, the cascade cycle, overlapping state objects, and every declaration larger than `evdecl.h` allows. `report` is `evplan`'s: `finding`, place, `kind`, `other`, `bytes`; for overlapping states `finding` is `EVWIRE_OK` |
| `EVTEST_UNKNOWN_KIND` | fold, deliver | no entry of that kind in the system |
| `EVTEST_NOT_HANDLED` | `evtest_deliver` | the instance named `module` has no handler row for the kind |
| `EVTEST_INVALID` | fold, deliver | the payload fails `evcat_layout`, or `evcat_values` unless `stored`; `len` above `EV_MAX_PAYLOAD_BYTES` |
| `EVTEST_REFUSED` | `evtest_deliver` | the engine refused the call; `evtest_refusal` says why; no outputs |
| `EVTEST_OUTPUT` | `evtest_deliver` | an output failed the second parse; outputs are dropped |

A failed `evtest_open` leaves the bench not open: every later call returns `EVTEST_ARG` or its empty answer. The
checks of an event (`ARG`, `UNKNOWN_KIND`, `INVALID`, `NOT_HANDLED`) change nothing: no number is taken, the
previous outputs stay.

## Capacities

| Constant | Limit | One past |
|---|---|---|
| `EVTEST_MAX_KINDS` 512 | one kind row per entry of `rt` (2), the subsystem catalog and the foreign catalog: a subsystem catalog of 510 entries opens | `EVTEST_MEMORY` |
| `EVTEST_MAX_REFS` 1024 | one reference per handler row and fold row per kind it resolves to, plus routes (none): two instances with 64 handlers and 448 fold rows each open | `EVTEST_MEMORY` |
| `EVTEST_MAX_INSTANCES` 28 | 20 subsystem instances and 8 system-scope instances open | 21 or 9 is a wiring finding (`EVWIRE_TOO_MANY`), not `EVTEST_MEMORY`: the declaration caps of `evdecl.h` are checked first and equal this sum |

The table sizes are checked against `evplan_need` before anything is written, so a subsystem too large for the bench
is a defined result and never an overflow. A catalog of 4,095 entries (the `evdecl.h` maximum) is `EVTEST_MEMORY`.

## Deliver in detail

1. Check the event (as `evtest_fold` does): `UNKNOWN_KIND`, then `INVALID`.
2. Require a handler row of the named instance (`NOT_HANDLED`).
3. Give the event the next `seq`, zero the previous outputs, call the handler once through `evstep_call` with
   `check_states`, the area as the outputs' place (`used` 0) and the config's scratch.
4. Outputs are numbered from `seq + 1`, `cause` is `seq`, `time_us` is the event's, so after a delivery with three
   outputs `evtest_next_seq` is `seq + 4`. A refused delivery takes one number.
5. The outputs keep their commit order; `evtest_output(bench, index, &head, &payload)` copies the head and points
   `payload` into the area (valid until the next deliver); past the count it returns false and sets `head` to zeros
   and `payload` to NULL. A NULL answer pointer is skipped.

A refusal leaves the area zero and the bench with no outputs. The bench never folds, so what a refused handler left in
a state it could not change legally stays as the engine's check found it: the engine refuses a change to any state,
and the state is not restored. `evtest_refusal` keeps the reason of the last delivery that reached the handler (it
is `EV_REFUSED_NONE` after a successful one).

## State by name

`evtest_state(bench, selector, &bytes)` returns the selector's part of its instance's state object, which is the
object the test declared (so it is the object itself, not a copy), and its size. The name is the selector's own
(`counts.totals`, or a system-scope selector such as `fixture.starts`), or `<subsystem>/<selector>` for a selector of
a subsystem instance. An unknown or ambiguous name, a NULL name or a bench that is not open gives NULL and 0 bytes;
`bytes` may be NULL.

## Bench tests

| File | Proves |
|---|---|
| `tests/fixture*.c`, `fixture.h` | the fixture system `fixture`, subsystem `counts` (modules `counts.counter`, the misbehaving `counts.rogue`), one system-scope instance `fixture.clock`, a foreign catalog, a cycle, an overlap of state objects, and the generators for the large catalogs and the crowd of instances of `tests/evtest_capacity_test.c` |
| `tests/evtest_open_test.c` | open; every argument rule; the area zeroed; initial content and empty state; finding 3 with the system name; wiring, cycle and state-sharing failures; the foreign catalog |
| `tests/evtest_fold_test.c` | fold; numbering; layout and values; `stored` skips the value check and nothing else; unknown kind; runtime kinds and system-scope selectors; arguments; the number cap |
| `tests/evtest_deliver_test.c` | deliver; not handled; unknown kind; invalid; `stored`; every refusal and the state, area and numbers after it; arguments; areas at and below the budget |
| `tests/evtest_outputs_test.c` | order, numbering and cause of outputs; replaced and zeroed per deliver; scratch zeroed per call; `evtest_output`; the second parse (a changed byte, a resealed bad value, a wrong count) and `EVTEST_OUTPUT` |
| `tests/evtest_state_test.c` | state by name; accessors of a bench that is not open; the constants and result codes |
| `tests/evtest_capacity_test.c` | every capacity at its limit and one past |
| `tests/evtest_example_test.c` | the example above |
| `tests/evtest_fuzz.c` | fuzz: arbitrary payloads, kinds, times and `stored` flags folded and delivered to two modules; the only results are those of the header's checks (never `ARG`, `MEMORY`, `WIRING` or `OUTPUT`), numbers advance as stated, a delivery leaves outputs that parse and an area zero past them, a refusal leaves none |

## The kit

| Function | Results | What it does |
|---|---|---|
| `evtest_kit_open` | `OK`; `ARG` for a NULL kit or extra, a journal not 8-aligned, `journal_bytes` above 0 with a NULL journal, and every `ARG` of `evtest_open`; `MEMORY` and `WIRING` as `evtest_open` (an input kind without an entry is `WIRING` with `EVWIRE_UNKNOWN_KIND`, an input with another entry `EVWIRE_ENTRY_MISMATCH`, a runtime kind `EVWIRE_RUNTIME_KIND`, a NULL input list with a count `EVWIRE_ARG`, more than 256 inputs `EVWIRE_TOO_MANY`) | `evtest_open` of a system that also declares `inputs` and `step_bytes` (0: the area, at most `EV_MAX_STEP_BYTES`); journal empty, not spoiled, no refusal. A failed open leaves the kit unusable |
| `evtest_kit_fold` | `OK`; `ARG`, `UNKNOWN_KIND`, `INVALID` as `evtest_fold`; `MEMORY` when the journal cannot take the entry (no journal included): nothing folded, no number taken | `evtest_fold`, then the entry is journaled |
| `evtest_kit_preset` | `OK`; `ARG` for a NULL or unknown selector name, a `len` other than the selector's size, NULL bytes; `MEMORY` as for a fold | copies the bytes into the selector's state and journals them |
| `evtest_kit_deliver` | as `evtest_deliver` (`OK`, `ARG`, `MEMORY`, `UNKNOWN_KIND`, `NOT_HANDLED`, `INVALID`, `REFUSED`, `OUTPUT`) | `evtest_deliver` with the blob window; on `REFUSED` fills the refusal and refolds (no journal: spoiled) |
| `evtest_kit_step` | `OK`; `ARG` (event arguments, payload inside the area, numbers near the end); `UNKNOWN_KIND`, `INVALID` as a delivery; `NOT_HANDLED` for a kind not in `inputs`; `MEMORY` when the journal has less room than the step budget, or the area is below the step budget; `REFUSED` | `evstep_run` with the event as a driver input, `check_states` and the window; journals the input and every record |
| `evtest_kit_fold_outputs` | `OK`; `ARG` after a refused delivery or step; `MEMORY` when the journal cannot take every output (nothing folded) | folds and journals the outputs of the last delivery with their own `seq` and `cause`; nothing when there are none or they are already in the journal (after a step, or a second call) |
| `evtest_kit_refold` | `OK`; `ARG` without a journal, or for a journal that does not read back (nothing changed) | resets every state and folds the journal again |
| `evtest_kit_refusal` | the last refusal; `reason` `EV_REFUSED_NONE`, `instance` `EV_NO_INSTANCE`, `kind` and `emit_kind` `EV_NO_KIND`, `at_seq` 0, `module` NULL when the last call was not refused | reason, instance number and module name (NULL for `EV_NO_INSTANCE`), handled kind, attempted kind, `seq` being handled |
| `evtest_kit_spoiled` | true or false | see below |
| `evtest_output_is` | true when output `index` exists with `expected->kind`, `len` and payload bytes; false otherwise, for a NULL expectation and for NULL bytes with `len` above 0 | works on any bench |
| `evtest_only_output` | true when there is exactly one output and it is as expected | works on any bench |

Every kit call clears the last refusal first, unless the kit is spoiled. The checks of an event change nothing, as
on the bench: no number is taken, nothing is journaled.

### Journal

The journal is the kit's copy of every fold, so a refold reproduces state as recovery does from a file. Each entry
is 8-aligned: `{u16 kind, u16 selector, u32 len, i64 time_us, u8 stored, u8[7] 0, u64 seq, u64 cause, payload,
zeroes to 8}`, 40 bytes plus the payload rounded up to 8. A fold, an output, a step's input and its records are
entries with their own `seq` and `cause` and selector 0. A preset is an entry with kind `0xFFFF` (`EV_NO_KIND`),
the selector's number in the system, `len` its size, and zero time, flag, `seq` and `cause`.

A refold clears every state of the system (initial content or zeroes, `evplan_clear_states`) and applies the
entries in order: `evstep_fold` for a record, a copy for a preset. Before it changes anything it reads the whole
journal back: `journal_used` within `journal_bytes`, every entry inside it, reserved bytes zero, `stored` 0 or 1,
a record's kind with an entry in the system and its payload passing `evcat_layout`, a preset's selector existing
with that size; otherwise `ARG` and nothing changes. The next number (`evtest_next_seq`) is not changed by a
refold.

Folds and deliveries made directly on `&kit->bench` with the bench functions work but are not journaled, so a
refold leaves them out; reads (`evtest_output`, `evtest_state`, `evtest_refusal`, `evtest_next_seq`) are always
fine. State then still equals a fold of the journal after every kit call; `tests/evtest_kit_fuzz.c` checks it.

### A step

`evtest_kit_step` drops the previous outputs and runs the step at the start of the area, as a host runs one step of
a group: every handler of each record in instance order, the cascade breadth first, every record folded as it is
reached, the memory checks of `check_states`. Afterwards the input record is removed from the area and the step's
other records are moved to its start, so `evtest_output` indexes them from 0 and the area past them is zero.

On a refusal the area holds the `rt.step_refused` record, which is then the only output. The kit fills its
refusal from that record, refolds from the journal, and then folds and journals the input record and the refusal
record, as recovery folds every stored record (section 10.1). `evtest_kit_fold_outputs` is then `ARG`.

A step needs journal room for its whole budget before it runs (`step_bytes`; every record's journal entry is
smaller than the record): with less it is `MEMORY` and nothing runs, as a host refuses to start a step below its
step mark. Only kinds in `inputs` can be stepped (so not `rt.started`, which no system declares as an input).

### Blob window

`blobs` and `blob_context` go to the engine on every kit delivery and step: `ev_view_blob` in a handler returns
what `blobs(blob_context, hash, &bytes)` returns, for a hash that appears in the handled record's payload, and NULL
and 0 for any other hash, or when `blobs` is NULL. The plain `evtest_deliver` has no window.

### Spoiled

A kit is spoiled when a refusal leaves state the kit cannot restore: a refused delivery with no journal, or a
refusal whose refold finds a journal that does not read back. A handler that wrote state illegally has then left
its bytes in place. Every later kit call that returns a result (`evtest_kit_fold`, `_preset`, `_deliver`, `_step`,
`_fold_outputs`, `_refold`) is `EVTEST_ARG` until `evtest_kit_open`; `evtest_kit_spoiled` stays true and
`evtest_kit_refusal` keeps the refusal that spoiled it. The bench reads still work.

### Capacities

| Capacity | At the limit | One past |
|---|---|---|
| journal, a fold or a preset | an entry of exactly the room left is taken | `MEMORY`, nothing folded, no number taken |
| journal, outputs | room for every output's entry: all folded | `MEMORY`, none folded |
| journal, a step | room left equal to `step_bytes`: the step runs | 8 bytes less: `MEMORY`, nothing runs |
| no journal (NULL, 0) | deliveries work; a refusal spoils | every fold, preset, step and fold of outputs is `MEMORY`; a refold `ARG` |
| inputs | 256 (`EV_MAX_INPUTS`) | `WIRING` with `EVWIRE_TOO_MANY` |
| step budget | equal to the area | above the area: `MEMORY` from a delivery and a step |

### Kit tests

| File | Proves |
|---|---|
| `tests/chain*.c`, `chain.h` | the fixture system `chain`: two handlers of `chain.go`, a cascade three deep, a module that misbehaves on request, a blob reader, a book that records `seq` and `cause` of every fold, and a twin plan over a second set of states that folds a journal independently and runs host steps |
| `tests/evtest_kit_open_test.c` | open, each `ARG` case, inputs without an entry, of another entry, of a runtime kind, missing, at and past the cap, results passed through, a failed open, a spoiled kit opened again |
| `tests/evtest_kit_journal_test.c` | a fold journaled byte for byte, journals at and one past the limit, no journal, refold with numbers and causes, initial content, damaged journals, folds on the bench directly, state equal to an independent fold of the journal |
| `tests/evtest_kit_preset_test.c` | preset, its entry, wrong size, unknown selector, room, counts at their limits, presets and folds in order on refold, a preset after a refusal |
| `tests/evtest_kit_refusal_test.c` | each refusal kind with instance, module, kinds and `at_seq`; an illegal write undone; spoiled without a journal and with a damaged one; refused then more deliveries; deliver results; an area below the budget |
| `tests/evtest_kit_step_test.c` | two handlers and a cascade in breadth-first order, folds, journal, the same records as a host step, the outputs' place, not an input, event checks, a refused step refolded with its input and refusal, journal room for a step |
| `tests/evtest_kit_outputs_test.c` | folds of outputs equal to the host's fold of the same step and to folding by hand where state holds no numbers; numbers kept; once only; after a refusal; room |
| `tests/evtest_kit_window_test.c` | a named blob, a window one byte short, a hash not named, no window, a window without the blob, the window in a step |
| `tests/evtest_expect_test.c` | `evtest_output_is` and `evtest_only_output` on a match, on kind, length, one byte, count and index past the count |
| `tests/evtest_kit_example_test.c` | the example above |
| `tests/evtest_kit_fuzz.c` | fuzz: sequences of open, preset, fold, deliver, step, fold of outputs and refold over the chain modules, with and without a journal and a window, `stored` on and off, arbitrary payloads and times: every result is one the header declares, a spoiled kit stays spoiled and refuses, and otherwise state equals the twin's fold of the journal after every call |
