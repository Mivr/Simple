# evtest: the test bench

`evtest` is the bench every module test is written on. It builds, inside a caller-supplied `evtest` object, an
application with one system holding the instances of ONE subsystem (plus the system-scope instances and the foreign
catalog the test lists), plans it with `evplan_build` in `EVWIRE_BENCH` mode, and then lets a test fold stored events
into state, deliver one event to one module and read what the module emitted, with the checks the host applies
around a handler. `evtest.h` is a byte-for-byte copy of the fenced block of section 3.12 of
`plan/wave5/runtime.md`. The library is a runtime package (`lib/rt/evtest`); only test targets may use it
(`test_may_use` of `tools/evscopes.toml`). It is not a test kit in the border check's sense, because the public
header lives next to the README and not under `tests/`. The kit it is tested with, `:fixture`, is one.

It does no I/O, allocates nothing, has no writable data, never recurses, and every index, count and length is
checked before use. The `evtest` object is 48,320 bytes (a test keeps it under 64 KiB): declare it `static` (the sealed frame limit applies to tests).

## How a module test is written

The test lists the instances of its subsystem with a state object each, builds a subsystem, fills a config and opens.
This is `tests/evtest_example_test.c` built on the fixture module `counts.counter` of `tests/fixture_modules.c`
(a counter that confirms an addition with `counts.added` or refuses it with `counts.refused`, and folds
`counts.added` into the selector `counts.totals`):

```c
static evtest bench;

static void t_add_builds_on_folded_total(ctest_t *test) {
    counts_added expected = {.ticket = 7, .counter = 3, .total = 15};
    ev_head head = {0};
    const unsigned char *payload = NULL;
    CHECK(test, fixture_open(&bench, "counts.counter"));
    CHECK_EQ_I64(test, fixture_fold_added(&bench, 3, 40), EVTEST_OK);
    CHECK_EQ_I64(test, fixture_deliver_add(&bench, 3, -25), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&bench), 1);
    CHECK(test, evtest_output(&bench, 0, &head, &payload));
    CHECK_EQ_MEM(test, payload, head.len, &expected, sizeof expected);
}
```

`fixture_open` fills the config and opens (`tests/fixture_system.c`):

```c
evtest_config config = {.system_name = "fixture", .subsystem = &fixture_subsystem,
                        .foreign = &fixture_foreign_catalog, .shared = fixture_shared, .shared_count = 1,
                        .module = "counts.counter", .area = fixture_area, .area_bytes = sizeof fixture_area,
                        .scratch = fixture_scratch, .scratch_bytes = sizeof fixture_scratch};
evwire_report report;
evtest_rc rc = evtest_open(&bench, &config, &report);
```

A delivery is an `evtest_event {kind, len, payload, time_us, stored}`; a fold takes the same record. Both number the
event themselves (`seq` from 1, `cause` 0 for an event you give), so a test never writes a head.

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

## Tests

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
