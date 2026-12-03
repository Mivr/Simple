# venue.system

The system declaration of `venue`, system 1 of the club application (`plan/wave5/port.md` 4.8, T605b). It is not a module:
no handlers, no folds, no glue. `venue_system.h` declares `extern const ev_system venue_system;` and the enums
`VENUE_SYSTEM_NUMBER` 1, `VENUE_CALENDAR_SLOT` 1, `VENUE_PEOPLE_SLOT` 2, `VENUE_RESERVATIONS_SLOT` 3, the instance counts
and the budgets. The BUCK target is `system`.

## What it declares (phase 3)

| Part | Content |
|---|---|
| subsystems | `calendar` (slot 1, catalog `calendar_catalog`, no instance), `people` (2), `reservations` (3) |
| foreign catalog | `venue_foreign` (`call.request_1`, `endpoints.verdict`) |
| shared | `venue.calendar`, `venue.people`, each with its state object |
| `people` instances | `people.people`, `people.ask`, `people.view`, `declare.rows`, `call.unwrap_1` (`call_module`) |
| `reservations` instances | `reservations.resv`, `reservations.change`, `reservations.ask`, `reservations.view`, `declare.rows`, `call.unwrap_1` |
| `declare.rows` initial | `table.tools` = `people_rows` / `reservations_tool_rows` with `PEOPLE_TOOLS` / `RESERVATIONS_TOOLS` (AT1), `progress.own` {1, 2} and {1, 3} |
| inputs | `clock.tick` of `people` and of `reservations` (D42); calendar's tick waits for its module |
| outlets | none (`rt.step_refused` is not listed) |
| budgets | `inbox_inputs` 4, `inbox_bytes` 4,096, `step_bytes` 4,194,304 (4.8) |
| scratch | `VENUE_SCRATCH_BYTES` 266,240, the largest `scratch_bytes` of any module (`people.ask`, `reservations.ask`); `reservations.view` needs 223,296 |

The order of instances follows the tables of 4.3 and 4.4: domain modules, ask, view, then the generic `declare.rows` and
`call.unwrap_1`. Every instance has its own state object, sized by `sizeof`.

## Measured bounds (`evplan_step_bound`, bench mode, Venue with a Front stand-in)

| Start kind | Bound in bytes |
|---|---|
| routed `call.request_1` | 836,296 (the largest) |
| `rt.started` | 546,416 |
| `clock.tick` of `people` | 283,504 |
| `clock.tick` of `reservations` | 263,208 |
| routed `endpoints.verdict` | 112 |
| routed `rt.step_refused` | 96 |

The largest bound plus 80 (a refusal) is 836,376, below `step_bytes`. AU2's rule (the next power of two above the bound)
would give 1,048,576; the 4,194,304 of 4.8 is kept because the marks of 4.8 are computed from it and the other
subsystems of Venue (staff, feedback, calendar) add to the envelope's cascade. `venue_plan_test` pins every figure.

## Tests

`tests/venue_bench.c` builds Venue alone and with a Front stand-in (system 2, catalog `front.mcp`, the two routes of the
foreign catalog) and the plan in a given mode.

| Test file | Proves |
|---|---|
| `venue_instances_test` | subsystems in slot order, the calendar without instance, the instances' order and `state_bytes`, shared instances, the two inputs, budgets, `the_scratch_is_the_largest_need_of_any_module` |
| `venue_initial_test` | `the_initial_table_equals_people_table`, `the_initial_table_equals_reservations_tool_table`, own addresses |
| `venue_wiring_test` | a one-system build passes in bench mode, so does the pair; strict wiring first asks for routes (`event-without-subscriber`), it does not refuse the zero-instance calendar |
| `venue_plan_test` | `declare_rows_own_address_matches_the_plan` for people and reservations, `call.unwrap_1` slots, the pinned bounds, below `step_bytes` |
