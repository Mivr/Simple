# tally.system

The system declaration of `tally`, the counting system of the demo application. Section 4.4 of
`plan/wave5/runtime.md` is the contract; `tally_system.c` is the listing as given.

## What a system declaration owns

- The state objects of the system, the only writable data it has: modules never own state, they are handed the
  object of their instance. Each instance has its own object (`state-shared` refuses any overlap, `initial` included).
- The `initial` content of an instance, a `const` object of the module's state type that the plan copies into the
  state when it is built or reset (an instance without `initial` starts from zero).
- The instance tables, the subsystem table and the `ev_system` itself, which `apps/demo/app` lists.

It is not a module: it has no handlers, no folds and no glue, and nothing depends on it but an application and its
own tests. `tally_system.h` declares only `extern const ev_system tally_system;`.

## The instances

| Subsystem | Instance (module) | State object | Initial content | Budget |
|---|---|---|---|---|
| `counts` (`counts_catalog`) | `counts.counter` | `tally_counter_state` (`counter_state`, 520 bytes) | zero | `step_bytes` 1024 for the system |
| `counts` | `roll.call` (library `roll`) | `tally_roll_state` (`roll_state`, 36 bytes) | `tally_roll_initial`, label `tally` (length 5) | same |

The system has no shared instances, no foreign catalog, no inputs other than its tick and no outlet other than its `clock.wake` (P751), so `inbox_bytes` and `inbox_inputs`
are 0. Its events reach the other systems through the routes of the application. `roll.present` of `roll.call` is
the slot the catalog lists as `COUNTS_ROLL_PRESENT`.

## Adding an instance

1. Declare a state object next to the others: `static <module>_state tally_<name>_state;`, and a `const` initial object
   when the module needs content other than zero.
2. Add a row to the instance table of its subsystem with `.module`, `.state`, `.state_bytes = sizeof` the state
   object (it must equal the module's `state_bytes`), and `.initial` when there is one. The subsystem's
   `instance_count` follows from the table.
3. Make sure the subsystem's catalog lists every entry the module handles, emits or folds (a library entry through its
   slot), and that module and selector names start with the subsystem's name or the library's.
4. Raise `step_bytes` only if the plan reports `step-budget-exceeded`; re-run the tests of this package, which check the
   state sizes, the initial content and the wiring in bench mode.

## Tests

`tests/tally_bench.c` builds the one-system application of `tally_system` (no routes) and its plan in a given mode.

| Test | Checks |
|---|---|
| `tally_instances_test` | names, tables, budgets, each instance's `state_bytes` against its module, the initial label |
| `tally_wiring_test` | bench mode: no finding (`evwire_check`, and `evplan_build` which runs `evreach_check` after it); strict mode: the first finding is `event-without-subscriber` for `counts.refused`, since the routes that carry it away belong to the application |
| `tally_plan_test` | the kinds, handler rows, fold rows and selectors counted from the descriptors, the slot of `roll.present` at `COUNTS_ROLL_PRESENT`, `roll.label` reading `tally` and the totals reading zero after the build and after a reset |

## The served system (`tally_served.c`, T563d)

`tally_served_system` is the declaration of host design 5.6 "Tally's system": name `tally`, beside `tally_system`, which
does not change. It has its own state objects, subsystem `counts` and the foreign catalog `tally_foreign`.

| Order | Instance (module) | Initial content |
|---|---|---|
| 0 | `counts.counter` | zero |
| 1 | `roll.call` | label `tally` |
| 2 | `call.unwrap_2` (`call_2_module`, `call_state`) | zero |
| 3 | `declare.rows` (`declare_state`) | the table `{counts_ask_rows, COUNTS_ASK_TOOLS}` (ruling AT1) and `own` {2, 1} |
| 4 | `counts.ask` | no state |
| 5 | `counts.view` | no state |
| 6 | `counts.members` | zero |

Input `clock.tick` (`COUNTS_CLOCK_TICK`), outlet `clock.wake` (`COUNTS_CLOCK_WAKE`, P751), `step_bytes` 524,288, `inbox_bytes` 4,096, `inbox_inputs` 2.
The `initial` table is built from the address constants `counts_ask_rows` and `COUNTS_ASK_TOOLS` that `counts_ask`
exports, since a static initializer cannot copy `counts_ask_table`.

| Test | Checks |
|---|---|
| `tally_served_test` | bench-mode build, the order and sizes of the instances, the declared budgets and input, the initial table against `counts_ask_table`, the merged `tally_system` unchanged |
| `tally_served_plan_test` | on a fixture of Front (system 1) and tally (system 2) with the two routes: `declare.rows`'s own address is {2, 1}, `call.unwrap_2`'s slots are the foreign request and `call.asked`, and the step bounds of the routed envelope and of `clock.tick` are below `step_bytes` |
