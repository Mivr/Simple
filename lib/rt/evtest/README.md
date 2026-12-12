# evtest: the test bench and the module kit

`evtest` is the bench every module test is written on. It builds, inside a caller-supplied `evtest` object, an
application with one system holding the instances of ONE subsystem (plus the system-scope instances and the foreign
catalog the test lists), plans it with `evplan_build` in `EVWIRE_BENCH` mode, and then lets a test fold stored events
into state, deliver one event to one module and read what the module emitted, with the checks the host applies
around a handler. The kit, `evtest_kit`, wraps an unchanged `evtest` and adds what a host does around it: a journal
of every fold so state can be refolded, presets, the blob window, the detail of a refusal, a whole step with the
cascade, the `rt.started` step of a restart, folding a delivery's outputs or the whole delivery, and the "spoiled"
guard. `evtest.h` is a byte-for-byte copy of the fenced block of section 3.12 of `plan/wave5/runtime.md` with the
T521c declarations and `evtest_kit` fields that section's "Three gaps, and T521c" adds. The library is a runtime
package (`lib/rt/evtest`); only test targets may use it (`test_may_use` of `tools/evscopes.toml`). It is not a test
kit in the border check's sense, because the public header lives next to the README and not under `tests/`. The
kits it is tested with, `:fixture`, `:chain` and `:rest`, are.

It does no I/O, allocates nothing, has no writable data, never recurses, and every index, count and length is
checked before use, the journal's included. The `evtest` object is 48,320 bytes and `evtest_kit` about 120 bytes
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

The kit adds the cascade (`evtest_kit_step`), the `rt.started` step (`evtest_kit_start`), folds of outputs and of a
whole delivery, the blob window and refolds. Neither has a raw file, links, routes, outlets, an inbox or a clock; a
routed input is stepped as a driver input of its kind (see "A routed input").

## Results

| Result | Returned by | Meaning |
|---|---|---|
| `EVTEST_OK` | all | done; after `evtest_deliver` the outputs are in place |
| `EVTEST_ARG` | all | a NULL bench, config or event (but not a NULL report); a bench that is not open; `system_number` above `EV_MAX_SYSTEMS`; `system_name`, `subsystem` or `module` NULL; no instance of that name in the system; `area` NULL, not 8-aligned or below `EV_STEP_REFUSAL_BYTES`; `scratch` NULL with bytes, not 8-aligned, or smaller than the largest `scratch_bytes` of a module of the system; `shared` NULL with a count; an event with a NULL payload and `len` > 0; a delivery whose payload lies inside the bench area (its outputs are zeroed before the call); a next number within `EV_MAX_STEP_BYTES` of `UINT64_MAX` |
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

## The `need` hook (tick design, mechanism K)

A module that asks the clock driver for its next wake gives the kit a `need` function (`need_s(state, reads,
time_known)` of the design, `plan/wave5/perf-ticks.md` M2, 5.1). It is opt-in: `evtest_kit_config.need` is NULL for every
module that has none, and such a kit is checked and reads its outputs exactly as before.

```c
typedef struct { uint32_t seconds; bool data_time; } evtest_need;
typedef evtest_need (*evtest_need_fn)(const evtest *bench, void *context, bool time_known);
typedef struct {
    evtest_need_fn need; void *context;
    const char *wake_selector; uint32_t wake_offset;
    uint16_t tick_kind; uint16_t wake_kind;
    const uint16_t *cross_kinds; uint16_t cross_count;
    uint16_t posters;
} evtest_need_config;
```

`seconds` 0 means no need; `data_time` marks a need that is a data time (M6), whose wake is that need and not 1.
`wake_selector` and `wake_offset` name the module's u32 `wake_s`; `tick_kind` and `wake_kind` are the kinds of
`clock.tick` and `clock.wake` in the subsystem's catalog. `cross_kinds` lists the inputs the module handles across
subsystems only to wake (ruling BM1): the record changes a read the bench does not fold, so the kit cannot see the
need it lifts. `time_known` is `time_us != INT64_MIN` of the step's input. `posters` is the number of modules in the
bench that post on the same `clock.wake` kind (0 and 1 both mean one). With more, `need` returns the least of their
needs and the kit judges only the least wake a step posts: it must come no later than the wake the table below asks
for. A step may post any number of wakes, since one module can post from several handlers of the step's cascade and
another poster may post 1 under M9 where the table asks for the need. On a tick step a wake from 0 counts as one from
the tick's `at_s` (a handler in the cascade posts from now), and `TICK_IDLE` is not judged.
Open fails with `EVTEST_ARG` for a NULL function, an unknown selector, a `wake_s` outside the state, equal or unknown
kinds, `cross_count` above 0 with no list, or `posters` above 4. The config is copied into the bench (`evtest.need`), the kit grows by 8 bytes.

After every `evtest_kit_step` and `evtest_kit_start` (not after `evtest_kit_deliver`, a handler call) the kit runs
`need` and judges the step; a failure returns `EVTEST_NEED` and `evtest_kit_need_fault` names it:

| Step | Rule | Fault |
|---|---|---|
| refused | not judged; the state it leaves is remembered (hash of the module's state without `wake_s`) and excused | none |
| any, not excused | need exists: `0 < wake_s <= need` (P) | `NO_WAKE_BEHIND`, `WAKE_TOO_LATE` |
| non-tick, not start (M9) | one wake of 1 (of `need` when `data_time`, from 0) exactly when need exists and `wake_s` before the step was 0 or above it; else none | `WAKE_UNWANTED`, `WAKE_MISSING`, `WAKE_TWICE`, `WAKE_AFTER`, `WAKE_FROM` |
| a kind of `cross_kinds` (BM1) | one wake of 1 from 0 exactly when `wake_s` before the step was not 1; else none | the same |
| tick | exactly one wake of `need` with `from_s` = the tick's `at_s` when need exists, else none | the same |
| start (M7) | as a tick with `from_s` 0 | the same |
| tick that answers a need of 1 that is not a data time (BL9) | it emits a record other than `clock.wake` or changes the state (`wake_s` excluded) | `TICK_IDLE` |

The excuse of a refusal (BL3 as narrowed by BL11) lasts while the module's state stays equal to what the refusal left;
the first change, an accepted tick step or a start ends it for good. `evtest_output_count`, `evtest_output`,
`evtest_output_is`, `evtest_only_output` skip `clock.wake` records while the hook is on; `evtest_wake_count` and
`evtest_wake` read them apart; `evtest_outputs_caused_by` and the journal keep every record. The fault stays readable until
the next step. The test module is `tests/need*.c` (`need.module`: a due count, owed work, a `need.set` input, a tick and
a start handler, and a global `need_mode` that breaks one rule at a time).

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
| `evtest_kit_start` | as `evtest_kit_step`: `OK`, `REFUSED`, `MEMORY` when the journal has less room than the step budget (nothing runs, nothing refolded), `ARG` for `starts` 0, a spoiled or closed kit, numbers near the end, or a journal that does not read back (nothing changed) | what a restart does to the kit's system: refold from the journal, then one `rt.started` step, payload `{starts}`, at `time_us` |
| `evtest_kit_fold_delivery` | `OK`; `ARG` when the last numbered kit call was not a successful delivery, after a refused one, for an input that is not the delivered one (kind, length, CRC-32C of the payload), when the input or the first output is already journaled; `MEMORY` without room for the input and every output (nothing folded) | folds and journals the delivered input with the `seq` the delivery gave it, then every output, as a host folds the step |
| `evtest_outputs_caused_by` | true when there is at least one output and every output has that `cause` and `time_us`, numbered `cause + 1` onward | works on any bench; false after a cascade |

Every kit call clears the last refusal first, unless the kit is spoiled. The checks of an event change nothing, as
on the bench: no number is taken, nothing is journaled.

### Journal

The journal is the kit's copy of every fold, so a refold reproduces state as recovery does from a file. Each entry
is 8-aligned: `{u16 kind, u16 selector, u32 len, i64 time_us, u8 stored, u8[7] 0, u64 seq, u64 cause, payload,
zeroes to 8}`, 40 bytes plus the payload rounded up to 8. A fold, an output, a step's input and its records are
entries with their own `seq` and `cause` and selector 0. A preset is an entry with kind `0xFFFF` (`EV_NO_KIND`),
the selector's number in the system, `len` its size, and zero time, flag, `seq` and `cause`.

The reader caps an entry by its kind: an event entry's `len` at `EV_MAX_PAYLOAD_BYTES` (65,488), a preset's at
`EV_MAX_STATE_BYTES`, with the selector's size still required to equal `len`. So a preset of a selector larger than an
event (a table of 131,072 bytes) refolds, starts and survives a refused delivery, and later journal walks (the
"already journaled" checks of `evtest_kit_fold_outputs` and `evtest_kit_fold_delivery`) do not stop at it. A test
that presets a large selector gives the kit a journal that holds it, 40 bytes plus the selector rounded up to 8, in
static storage.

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

### A start

`evtest_kit_start(kit, starts, time_us)` is what a restart does to the kit's system, as `evhost_open` does it (runtime
design 9.5 steps 4 and 10): every state is refolded from the journal, as recovery folds the file, and then one
`rt.started` step runs with payload `{starts}`, stamped `time_us` (pass `INT64_MIN` for a start whose wall clock was
unknown), exactly as `evtest_kit_step` runs a step: every handler of the subsystem in plan order, the cascade, every
record folded and journaled, the outputs at the start of the area, a refusal refolded and its input and refusal
record folded. The input has the next number and cause 0; `stored` is false. Folds made on `&kit->bench` directly
are lost at a start, as anything not in the file is lost at a host restart. The checks come first and change nothing:
`ARG` for `starts` 0, `MEMORY` without room for a whole step, `ARG` for a journal that does not read back. The kit has
one system, so it is the step of that system alone; the host steps every system, in index order.
`tests/evtest_kit_host_test.c` runs a real `evhost` on `lib/sim/simfs` and the kit over the same subsystem and
requires the same records (kind, payload, `seq`, `cause`, time, `stored` for RECEIVED) and the same states.

### A routed input

There is no call for it: list the routed kind (the target's foreign kind) in `inputs` and step it with `stored` true
and the origin's `time_us`. A handler cannot tell that step from the host's step of the RECEIVED record: the head
(`seq`, `cause` 0, `len`, `time_us`), the payload, the view and the folds are the same; only the record's frame in
the file differs. Its system number matches too once the config says which system the module lives in (see "The system
number").

### The system number

`evtest_config.system_number` is the number `ev_view_system` answers in every handler of the bench or the kit: 0 means
1 (the default, as before), 1 to `EV_MAX_SYSTEMS` is that number, and a larger value is `EVTEST_ARG` from `evtest_open`
and `evtest_kit_open`. A host gives a module its system's index plus 1, so a module of the second system of an
application is tested with 2. The bench writes the number into the view of every instance after the plan is built, and
a refold keeps it. Nothing else changes: the bench still holds one system at index 0, record frames in the bench carry
system 1 (no module reads a frame), and the number is independent of `system_name`, which names only the bench's system
for the wiring rules. A module that puts its system number into an event:

```c
evtest_config config = {.system_name = "tower", .subsystem = &subsystem, .module = "rest.taker",
                        .area = area, .area_bytes = sizeof area, .system_number = 2};
```

### Folding a delivery whole

`evtest_kit_fold_delivery(kit, &event)` takes the event given to the last `evtest_kit_deliver` again and folds what a
host step folds after that one handler ran: the input, with the `seq` the delivery gave it and the event's time and
`stored`, then every output, in order, journaled. It equals `evtest_kit_step` of the same event, byte for byte of
journal and state, wherever both apply (one handler and no cascade). The kit keeps the delivered kind, length and
CRC-32C in `delivered_kind`, `delivered_len`, `delivered_crc`; a kit fold, a step, a start or a delivery that reaches
the handler replace or clear them, a delivery that fails its checks keeps them. `evtest_kit_fold_outputs` keeps its
meaning: it never folds the input.

### A waiting module (ruling V1)

A module that waits for a driver's answer ends every open wait at `rt.started` as "outcome unknown", ends a wait at
its due time on a tick, and ignores an answer after the wait ended. The three tests of runtime design 4.8 item 9 are
`tests/evtest_kit_wait_example_test.c`, on the fixture waiter `rest.waiter` of `tests/rest.h` (`rest.ask` emits
`rest.request` and opens a wait due `WAIT_SPAN_US` later; `rest.answer`, `rest.tick` and `rt.started` end it with
`rest.settled`):

```c
static const int64_t ASKED_AT = 1000000;

static evtest_kit kit;
static wait_book before;

static void ask(ctest_t *test, uint64_t ticket) {
    rest_reset();
    CHECK(test, rest_open(&kit, "rest.waiter", REST_WAITER));
    CHECK_EQ_I64(test, evtest_kit_start(&kit, 1, ASKED_AT), EVTEST_OK);
    CHECK_EQ_I64(test, rest_step_note(&kit, WAIT_ASK, ticket, ASKED_AT), EVTEST_OK);
}

static bool settled_as(uint64_t ticket, uint16_t outcome) {
    wait_settled settled = {.ticket = ticket, .value = 0, .outcome = outcome, .reserved = 0, .spare = 0};
    evtest_expect expected = {.kind = WAIT_SETTLED, .len = sizeof settled, .payload = &settled};
    return evtest_only_output(&kit.bench, &expected);
}

static void t_a_wait_open_at_a_restart_is_settled(ctest_t *test) {
    ask(test, 7);
    CHECK_EQ_I64(test, evtest_kit_start(&kit, 2, ASKED_AT + 5), EVTEST_OK);
    CHECK(test, settled_as(7, WAIT_UNKNOWN));
    CHECK_EQ_U64(test, rest_copies[0].wait.open, 0);
}

static void t_a_wait_with_no_answer_ends_at_its_deadline(ctest_t *test) {
    ask(test, 7);
    CHECK_EQ_I64(test, rest_step_note(&kit, WAIT_TICK, 1, ASKED_AT + WAIT_SPAN_US - 1), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&kit.bench), 0);
    CHECK_EQ_I64(test, rest_step_note(&kit, WAIT_TICK, 2, ASKED_AT + WAIT_SPAN_US), EVTEST_OK);
    CHECK(test, settled_as(7, WAIT_NO_ANSWER));
    CHECK_EQ_U64(test, rest_copies[0].wait.open, 0);
}

static void t_an_answer_after_the_wait_ended_changes_nothing(ctest_t *test) {
    ask(test, 7);
    CHECK_EQ_I64(test, evtest_kit_start(&kit, 2, ASKED_AT + 5), EVTEST_OK);
    memcpy(&before, &rest_copies[0].wait, sizeof before);
    CHECK_EQ_I64(test, rest_step_answer(&kit, 7, 99, ASKED_AT + 6), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&kit.bench), 0);
    CHECK_EQ_MEM(test, &rest_copies[0].wait, sizeof before, &before, sizeof before);
}
```

A module author writes the same three with the module's own open helper, its own request, answer and tick (the
system's `clock.tick`) events, its own settled record and its own due time; the kit supplies the restart, the step of
each input as the host runs it and the folds. Every input is stepped, never delivered, so the folds run as in a
host. A wait opened by a stored request (`evtest_kit_fold` of the request record, `stored` true and extreme values
included) is settled the same way: `tests/evtest_kit_start_test.c`, `a_start_after_a_folded_request_settles_it`.

### Blob window

`blobs` and `blob_context` go to the engine on every kit delivery and step: `ev_view_blob` in a handler returns
what `blobs(blob_context, hash, &bytes)` returns, for a hash that appears in the handled record's payload, and NULL
and 0 for any other hash, or when `blobs` is NULL. The plain `evtest_deliver` has no window. The engine gives a handler
call at most two windows and each lasts until that call returns (`EVSTEP_BLOB_WINDOWS`, `lib/rt/evstep/README.md`
"Blobs"): the kit applies the same count in `evtest_kit_deliver` and `evtest_kit_step`, so a module that asks for a
third blob is refused (`EV_REFUSED_BLOB_WINDOWS`, `evtest_kit_refusal`) in its kit test, whatever blob function the test
gives, and not first in production. A module that needs three blobs reads two, emits an internal event naming the
rest and reads them in that event's handler.

### Spoiled

A kit is spoiled when a refusal leaves state the kit cannot restore: a refused delivery with no journal, or a
refusal whose refold finds a journal that does not read back. A handler that wrote state illegally has then left
its bytes in place. Every later kit call that returns a result (`evtest_kit_fold`, `_preset`, `_deliver`, `_step`,
`_fold_outputs`, `_refold`, `_start`, `_fold_delivery`) is `EVTEST_ARG` until `evtest_kit_open`; `evtest_kit_spoiled` stays true and
`evtest_kit_refusal` keeps the refusal that spoiled it. The bench reads still work.

### Capacities

| Capacity | At the limit | One past |
|---|---|---|
| journal, a fold or a preset | an entry of exactly the room left is taken | `MEMORY`, nothing folded, no number taken |
| journal, outputs | room for every output's entry: all folded | `MEMORY`, none folded |
| journal, a step or a start | room left equal to `step_bytes`: the step runs | 8 bytes less: `MEMORY`, nothing runs |
| journal, a whole delivery | room for the input and every output: all folded | 8 bytes less: `MEMORY`, none folded |
| no journal (NULL, 0) | deliveries work; a refusal spoils | every fold, preset, step and fold of outputs is `MEMORY`; a refold `ARG` |
| inputs | 256 (`EV_MAX_INPUTS`) | `WIRING` with `EVWIRE_TOO_MANY` |
| step budget | equal to the area | above the area: `MEMORY` from a delivery and a step |

### Kit tests

| File | Proves |
|---|---|
| `tests/chain*.c`, `chain.h` | the fixture system `chain`: two handlers of `chain.go`, a cascade three deep, a module that misbehaves on request, a blob reader (a `chain.look` with a tail of up to three more hashes is read hash by hash, and with `chain` set passes the rest on in a `chain.more`), a book that records `seq` and `cause` of every fold, and a twin plan over a second set of states that folds a journal independently and runs host steps |
| `tests/evtest_kit_open_test.c` | open, each `ARG` case, inputs without an entry, of another entry, of a runtime kind, missing, at and past the cap, results passed through, a failed open, a spoiled kit opened again |
| `tests/evtest_kit_journal_test.c` | a fold journaled byte for byte, journals at and one past the limit, no journal, refold with numbers and causes, initial content, damaged journals, folds on the bench directly, state equal to an independent fold of the journal |
| `tests/evtest_kit_preset_test.c` | preset, its entry, wrong size, unknown selector, room, counts at their limits, presets and folds in order on refold, a preset after a refusal |
| `tests/evtest_kit_large_preset_test.c`, `tests/large_fixture.c`, `large_fixture.h` | the fixture system `large` (one selector of 131,072 bytes, a fold of `large.bump` into it, a handler of `large.go` that emits it or writes the state): a preset larger than an event refolds, a refused delivery after it refolds and does not spoil, a step and a delivery after it are folded once, a start after it steps, and an entry past the state cap or the payload cap does not read back |
| `tests/evtest_kit_refusal_test.c` | each refusal kind with instance, module, kinds and `at_seq`; an illegal write undone; spoiled without a journal and with a damaged one; refused then more deliveries; deliver results; an area below the budget |
| `tests/evtest_kit_step_test.c` | two handlers and a cascade in breadth-first order, folds, journal, the same records as a host step, the outputs' place, not an input, event checks, a refused step refolded with its input and refusal, journal room for a step |
| `tests/evtest_kit_outputs_test.c` | folds of outputs equal to the host's fold of the same step and to folding by hand where state holds no numbers; numbers kept; once only; after a refusal; room |
| `tests/evtest_kit_window_test.c` | a named blob, a window one byte short, a hash not named, no window, a window without the blob, the window in a step; a third window refused, two windows holding their own bytes and a window not outliving its call, each through `evtest_kit_deliver` and `evtest_kit_step` |
| `tests/evtest_expect_test.c` | `evtest_output_is` and `evtest_only_output` on a match, on kind, length, one byte, count and index past the count |
| `tests/evtest_kit_example_test.c` | the example above |
| `tests/rest*.c`, `rest.h` | the fixture systems `tower` (subsystem `rest`: `rest.greeter` emits at start and three times on a knock, `rest.idle` handles the start and changes nothing, `rest.waiter` waits for an answer, `rest.taker` takes a routed record and reports the head and view it saw) and `far` (`dock.sender`, routed into `tower`); a real `evhost` on `lib/sim/simfs` over them; the comparison of a journal with the host's records |
| `tests/evtest_kit_start_test.c` | a start after a folded request settles it; `starts` 0; a start that refuses; no journal room; the refold; plan order and numbering; the unknown time; refusal cleared; spoiled; a journal that does not read back; a cascade at start; arguments |
| `tests/evtest_kit_host_test.c` | against a real host: a start that emits, one that changes nothing, one that settles a wait, two instances, an unknown time, a refused start, a routed input stepped with `stored` and the origin's time, a delivery folded whole, a module that announces its system number and a routed input in the second system of a two-system application (kit with `system_number` 2): the same records and states |
| `tests/evtest_system_number_test.c` | the default 1 (0 and 1), a bench of system 3, a kit of system 2 before and after refolds with the state the refold rebuilds, the cap and one past it, the number with a `system_name` that is not that system's name |
| `tests/evtest_kit_delivery_test.c` | a delivery folded whole equals a step of the same event (journal and state byte for byte, `stored` both ways); order; the wrong input given back; a second fold; after `fold_outputs`; after a refusal; room; the last numbered call; a failed check keeps the delivery; no outputs; spoiled; `evtest_outputs_caused_by` true with three outputs and false for a wrong cause, a wrong time, no output and a cascade |
| `tests/evtest_kit_wait_example_test.c` | the three tests of a waiting module above |
| `tests/evtest_kit_fuzz.c` | fuzz: sequences of open, preset, fold, deliver, step, fold of outputs, refold, start (with `chain.wake`, which emits into the cascade or refuses at start) and fold of a whole delivery (the delivered event given back, or arbitrary bytes) over the chain modules, with and without a journal and a window, `stored` on and off, arbitrary payloads and times: every result is one the header declares, a spoiled kit stays spoiled and refuses, and otherwise state equals the twin's fold of the journal after every call |
| `tests/need*.c`, `need.h` | the test module of the hook (catalog with the real `clock.tick` and `clock.wake`, state, folds, handlers, a `need.seen` kind listed as crossing, 19 broken modes and `TICK_HOLDS`) and its bench helpers |
| `tests/evtest_need_hook_test.c` | the hook runs after a set, a tick and a start; each broken one is caught; M9 posting 1 only when the need fell; data-time and unknown-time wakes; a tick for 1 that changes state |
| `tests/evtest_need_fault_test.c` | one test per fault of the table, for non-tick, tick and start steps; two posters: two wakes pass, an early wake passes, the least wake is still judged |
| `tests/evtest_need_refusal_test.c` | a refused step is not judged; the excuse of an unchanged module, its end at a change, a tick, a start; a second refusal |
| `tests/evtest_need_cross_test.c` | a kind of `cross_kinds`: its wake of 1 passes, none behind a wake of 1, silent or 2 fails, unlisted it is unwanted, a count without a list does not open |
| `tests/evtest_need_wakes_test.c` | outputs skip `clock.wake` before and after an output; wakes read apart; a kit without need unchanged |
| `tests/evtest_need_open_test.c` | each refused config; reopening without the hook; the kit size bound |
| `tests/evtest_need_fuzz.c` | fuzz: set, tick, start, refused set, preset and mode changes over the test module; the right module never fails the hook; an independent model of P, M9 and the excuse agrees with every accepted step |
