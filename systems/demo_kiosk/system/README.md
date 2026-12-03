# kiosk.system

The system declaration of `kiosk`, the desk system of the demo application: the first system that receives events
from another system. Section 4.4 (last paragraph) of `plan/wave5/runtime.md` is the contract; `kiosk_system.c` has the
same shape as `tally_system.c`.

## What a system declaration owns

- The state objects of the system, the only writable data it has: one per instance (`state-shared` refuses any overlap).
- The `initial` content of an instance, a `const` object of the module's state type that the plan copies into the
  state when it is built or reset (an instance without `initial` starts from zero).
- The instance table, the subsystem table, the foreign catalog, the inputs and outlets, the budgets and the `ev_system`
  itself, which `apps/demo/app` lists.

It is not a module: no handlers, no folds, no glue. `kiosk_system.h` declares only `extern const ev_system kiosk_system;`.

## The instances

| Subsystem | Instance (module) | State object | Initial content |
|---|---|---|---|
| `desk` (`desk_catalog`) | `desk.desk` | `kiosk_desk_state` (`desk_state`, 2,248 bytes) | zero |
| `desk` | `roll.call` (library `roll`) | `kiosk_roll_state` (`roll_state`, 36 bytes) | `kiosk_roll_initial`, label `kiosk desk` (length 10) |

`roll.present` of `roll.call` is the slot the catalog lists as `DESK_ROLL_PRESENT`. The three slots of `desk.desk` relocate
to the kinds of `kiosk.foreign` (`KIOSK_FOREIGN_COUNTS_ADD`, `_ADDED`, `_REFUSED`), since no catalog of kiosk lists them.

The desk also handles the routed refusal (ruling AE5, T525c): when tally refuses the step of a forwarded `counts.add`,
the runtime routes tally's `rt.step_refused` back to kiosk as a RECEIVED record of kind 0, and the desk answers the
asker once with outcome 6. The desk folds its own `counts.add` (the slot relocated to `KIOSK_FOREIGN_COUNTS_ADD`) to
remember the `seq` the refusal names. No input, outlet or route of the system changes: a routed refusal is not an input
of the declaration, and it is routed back by the runtime. The plan tests count handler and fold rows from the module
descriptors, so the extra handler row and the swapped fold row need no change there; the book check of
`kiosk_plan_test` reads `forwarded`, `answered` and `sent` (ruling AG1).

## Input, outlet, foreign catalog

| Part | Value |
|---|---|
| `.foreign` | `&kiosk_foreign` (`systems/demo_kiosk/foreign`, scope 15) |
| `.inputs` | `{DESK_ASK, &desk_ask_entry}`: what the outside world asks of the kiosk |
| `.outlets` | `{DESK_ANSWER, &desk_answer_entry}`: the answer the outside world reads |

## Budgets

| Field | Value | Where it comes from |
|---|---|---|
| `step_bytes` | 1024 | the same as `tally`; raise it only if the plan reports `step-budget-exceeded` |
| `inbox_inputs` | 64 | the most asks waiting in the inbox |
| `inbox_bytes` | 8192 | an inbox entry is 8 + round8(payload); an ask is at most 16 + 32 = 48 bytes, so 56 bytes in the inbox; 64 of them take 3,584 bytes, so the count fills first |

## Tests

`tests/kiosk_bench.c` builds the one-system application of `kiosk_system` (no routes) and its plan in a given mode.

| Test | Checks |
|---|---|
| `kiosk_instances_test` | names, tables, foreign catalog, each instance's `state_bytes` against its module, the initial label, input, outlet, budgets, the inbox against the catalog's entry size |
| `kiosk_wiring_test` | bench mode: no finding and the plan builds; strict mode: `foreign-not-owned` for `KIOSK_FOREIGN_COUNTS_ADD` (no subsystem of another system is in the application to own it), and the strict plan is refused as wiring |
| `kiosk_plan_test` | the kinds (runtime, desk and foreign, one row per entry), handler rows, fold rows and selectors counted from the descriptors, the slots relocated to the foreign kinds and `DESK_ROLL_PRESENT`, `roll.label` reading `kiosk desk` and the book (`forwarded`, `answered`, `waiting`, `sent`) and roster reading zero after the build and after a reset |
