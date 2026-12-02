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

The system has no shared instances, no foreign catalog, no inputs and no outlets, so `inbox_bytes` and `inbox_inputs`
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
