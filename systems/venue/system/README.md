# venue.system

The system declaration of `venue`, system 1 of the club application (`plan/wave5/port.md` 4.8, T605b, completed by T616b
with all five subsystems). It is not a module: no handlers, no folds, no glue. `venue_system.h` declares
`extern const ev_system venue_system;` and the enums `VENUE_SYSTEM_NUMBER` 1, `VENUE_CALENDAR_SLOT` 1, `VENUE_PEOPLE_SLOT` 2,
`VENUE_RESERVATIONS_SLOT` 3, `VENUE_STAFF_SLOT` 4, `VENUE_FEEDBACK_SLOT` 5, the instance counts and the budgets. The BUCK
target is `system`.

## What it declares

| Part | Content |
|---|---|
| subsystems | `calendar` (slot 1, catalog `calendar_catalog`), `people` (2), `reservations` (3), `staff` (4, `staff_catalog`), `feedback` (5, `feedback_catalog`) |
| foreign catalog | `venue_foreign` (`call.request_1`, `endpoints.verdict`, `money.sales_night_figures`, `books.fiscal_device_set`, `notify.raise`, `notify.opened`, `notify.rejected`) |
| shared | `venue.calendar`, `venue.people`, `venue.money`, each with its state object |
| `calendar` instances (5) | `calendar.cal` (stateless), `calendar.ask`, `calendar.view`, `declare.rows`, `call.unwrap_1` (`call_module`) |
| `people` instances (5) | `people.people`, `people.ask`, `people.view`, `declare.rows`, `call.unwrap_1` |
| `reservations` instances (6) | `reservations.resv`, `reservations.change`, `reservations.ask`, `reservations.view`, `declare.rows`, `call.unwrap_1` |
| `staff` instances (11) | `staff.shifts`, `staff.assign`, `staff.contracts`, `staff.labourwatch`, `staff.ask_shifts`, `staff.ask_labour`, `staff.view_shifts`, `staff.view_report`, `staff.view_records`, `declare.rows`, `call.unwrap_1` |
| `feedback` instances (5) | `feedback.requests`, `feedback.ask`, `feedback.view`, `declare.rows`, `call.unwrap_1` |
| `declare.rows` initial | `table.tools` = `calendar_rows` / `people_rows` / `reservations_tool_rows` / `staff_tool_rows` / `feedback_rows` with `CALENDAR_TOOLS` 3 / `PEOPLE_TOOLS` 4 / `RESERVATIONS_TOOLS` 6 / `STAFF_TOOLS` 17 / `FEEDBACK_TOOLS` 8 (AT1), `progress.own` {1, 1} to {1, 5} |
| inputs | `clock.tick` of all five subsystems (D42, 4.8): each has a `declare.rows`, which handles its own subsystem's tick (it declares the unanswered rows). Besides it the tick is handled by `people.people` (the directory), `reservations.resv`, `staff.shifts` (the freeze) and `staff.labourwatch` (the watch); `calendar` and `feedback` have no domain tick handler, so their tick runs `declare.rows` only |
| outlets | the five `clock.wake` (calendar, people, reservations, staff, feedback; P751), bound to the clock driver (`rt.step_refused` is not listed) |
| budgets | `inbox_inputs` 5, `inbox_bytes` 4,096, `step_bytes` 4,194,304 (AU2) |
| scratch | `VENUE_SCRATCH_BYTES` 266,240, the largest `scratch_bytes` of any module (`people.ask`, `reservations.ask`, `calendar.ask`, `staff.ask_shifts`, `staff.ask_labour`, `feedback.ask`); `reservations.view` needs 223,296, `staff.view_report` about 148 KB |

The order of instances follows the tables of 4.3, 4.4 and 4.5: domain modules, ask, view, then the generic `declare.rows` and
`call.unwrap_1`. Every instance that has a state has its own state object, sized by `sizeof`. No instance has a bind: the
slots of `staff.labourwatch` (`notify.raise`, `notify.opened`, `notify.rejected`) resolve through `venue_foreign`. No route is
bound here: Money and Front do not send Venue their facts yet in the club application (T616c).

Five tick inputs and `inbox_inputs` 5: all five ticks of a second fit in the inbox, so every subsystem ticks at every
whole second (`lib/sim/hostsim` `hostsim_cadence_test`). With 4 (D42, ruling W6) the fifth tick was held each second and,
offered first at the next turn, took the place of another, so two subsystems ticked every other second (P723).

## Measured bounds (`evplan_step_bound`, bench mode, Venue with a Front and a Money stand-in)

| Start kind | Bound in bytes |
|---|---|
| routed `call.request_1` | 2,332,792 (the largest) |
| `rt.started` | 1,335,264 |
| `clock.tick` of `calendar` | 262,968 |
| `clock.tick` of `people` | 283,504 |
| `clock.tick` of `reservations` | 263,208 |
| `clock.tick` of `staff` | 263,504 |
| `clock.tick` of `feedback` | 262,968 |
| routed `money.sales_night_figures` | 512 |
| routed `books.fiscal_device_set` | 192 |
| routed `notify.opened` | 184 |
| routed `notify.rejected` | 144 |
| routed `endpoints.verdict` | 112 |
| routed `rt.step_refused` | 224 (96 without the handler of `staff.labourwatch`, which emits `staff.raise_refused`) |

The largest bound plus 80 (a refusal) is 2,332,872; `step_bytes` is the next power of two above it, 4,194,304 (AU2), which is
4.8's figure. The inputs of Outside (the ten mirror inputs of `calendar`, `reservations.put`, `apply` and `fail`) are not in the
measurement: Venue's foreign catalog does not list them and no route exists until Outside is ported. `venue_plan_test` pins every
figure.

## Tests

`tests/venue_bench.c` builds Venue alone and with a Front stand-in (system 2, catalogs `front.mcp` and `front.notify`) and a Money
stand-in (system 3, catalogs `money.money` and `money.books`) with seven routes: `call.request_1` and `endpoints.verdict` from
Front, the night figures and the fiscal device fact from Money, `notify.opened` and `notify.rejected` from Front, and
`notify.raise` out to Front. It builds the plan in a given mode.

| Test file | Proves |
|---|---|
| `venue_instances_test` | five subsystems in slot order, each one's instances in order with `state_bytes`, the three shared instances, the five tick inputs, budgets, `the_scratch_is_the_largest_need_of_any_module` |
| `venue_initial_test` | `the_initial_table_equals_<table>` for `calendar_table`, `people_table`, `reservations_tool_table`, `staff_tool_table`, `feedback_table` (AT1), tools only, own addresses |
| `venue_wiring_test` | a one-system build passes in bench mode, so does the pair; strict wiring first asks for routes (`event-without-subscriber`), the pair builds with 35 instances |
| `venue_plan_test` | `declare_rows_own_address_matches_the_plan` for the five subsystems, `call.unwrap_1` slots, the pinned bounds, the refusal bound with labourwatch's handler, below `step_bytes`, the power of two |
