# demo.app

The declaration of the demo application: two systems and four routes between them, the first application in which one
system's events reach another. Section 4.5 of `plan/wave5/runtime.md` is the contract. `demo_app.c` is that listing
byte for byte; `demo_app.h` declares `DEMO_KIOSK`, `DEMO_TALLY`, the three plan sizes and `demo_application`.

## The application

| System | Number | Subsystem | Instances (module) |
|---|---|---|---|
| `kiosk` | `DEMO_KIOSK` = 0 | `desk` | `desk.desk`, `roll.call` |
| `tally` | `DEMO_TALLY` = 1 | `counts` | `counts.counter`, `roll.call` |

Four instances in all. `kiosk` has the foreign catalog `kiosk.foreign` and takes `desk.ask` as its input; `tally` has no
input and no inbox.

## The routes

| Route | From | Kind | Into | Kind | Entry | Why it exists |
|---|---|---|---|---|---|---|
| 0 | `kiosk` | `kiosk.foreign` `counts.add` | `tally` | `counts.add` | `counts.add` | the desk asks the counter to add an amount |
| 1 | `tally` | `counts.added` | `kiosk` | `kiosk.foreign` `counts.added` | `counts.added` | the desk learns the new total |
| 2 | `tally` | `counts.refused` | `kiosk` | `kiosk.foreign` `counts.refused` | `counts.refused` | the desk learns why an add was refused |
| 3 | `tally` | `roll.present` | `kiosk` | `roll.present` | `roll.present` | the desk's roster learns that `tally` is present |

Routes 0 to 2 cross through the foreign catalog (the desk handles them by slot); route 3 delivers into an own kind of a
subsystem of `kiosk`. Without route 0, 1 or 2 a strict plan fails with `cross-system-without-link`; without route 3 it fails
with `event-without-subscriber` (`roll.present` is consumed, and `tally` emits it).

## The plan

`evplan_need` reports 25 kinds, 19 references and 4 instances: `DEMO_PLAN_KINDS` (kiosk 9: two runtime, four desk, three
foreign; tally 16: two runtime, fourteen counts), `DEMO_PLAN_REFS` (the handler and fold rows of both systems and the four route
targets; 16 since T525c, whose desk has one handler row more, of the routed `rt.step_refused`, and one fold row swapped,
`counts.add` for `desk.ask`; 19 since T563c, whose counter has two handler rows more, `counts.ask_add` and `counts.ask_show`, and one
fold row more, `counts.answered`) and `DEMO_PLAN_INSTANCES`.

A host opening the application declares the three tables, 8-byte aligned, with those sizes
(`static evplan_kind kinds[DEMO_PLAN_KINDS];`, `evplan_ref refs[DEMO_PLAN_REFS];`,
`evplan_instance instances[DEMO_PLAN_INSTANCES];`), builds the plan in strict mode, drives `kiosk` through `desk.ask` and
reads `desk.answer` from its outlet. The systems' state objects are the declarations', so no other state is needed.

## Tests

`tests/demo_bench.c` copies the application so a test can remove or change a route or swap the systems, and builds the plan.

| Test | Checks |
|---|---|
| `demo_wiring_test` | the three sizes, the strict check and strict build, the first route removed (`cross-system-without-link`) |
| `demo_routes_test` | the four routes against the listing, each route removed, a wrong entry, a wrong kind, the systems swapped |
| `demo_plan_test` | kinds, handler rows, fold rows and selectors against the descriptors, the routes and slots in the plan |
| `demo_state_test` | both `roll.label` selectors and every other state after build and reset; step and inbox budgets |

## The served application (`demo_served.c`, `demo_served_check.c`, `demo_served_host.c`)

`demo_served_application` is the second declaration, beside the merged `demo_application`, which does not change: kiosk
(`DEMO_SERVED_KIOSK` 0), `tally_served_system` (`DEMO_SERVED_TALLY` 1) and Front (`DEMO_SERVED_FRONT` 2), so tally is
system number 2 and Front system number 3. Its 11 routes are the four kiosk-tally routes of `demo_application`, then
`call.request_2`, `endpoints.verdict` and `caller.ask` from Front into tally, then `call.reply`, `declare.row`,
`caller.known` and `caller.refused` from tally into Front (host design 5.6; `caller.gone` has no route).

| Name | What |
|---|---|
| `DEMO_SERVED_PLAN_KINDS`, `_REFS`, `_INSTANCES` | 78 (9 kiosk, 19 tally, 50 Front), 128, 18 |
| `demo_served_tables[]` | `counts_ask_table`, `demo_front_table`: the `initial` table of each `declare.rows` instance, in system order |
| `demo_served_check` | `root_config.check`: `declare_tables_check` over the list (a `demo_served_list` as context replaces it in tests); writes `tool <name> is declared twice` or `tool <name> does not run from exactly one action` |
| `demo_served_bindings[]` | socket (Front `http.send`, `http.received`, `http.refused`, `rt.step_refused`), console (`io.line`), HTTPS (`outcall.request` with `outcall.answered`), clock (Front and tally ticks, their `clock.wake` outlets and both systems' `rt.step_refused`; P751), drop (the kiosk's `desk.answer`) |
| `demo_served_host` | the template `evhost_config`: plan tables, memory, the scratch union, group 2,097,152, window 73,728, block 4,096, 64 steps a group (`SERVED_GROUP_STEPS` in `demo_group.h`, `DRVLOOP_RUN_STEPS`, P753) |

The group is 2 MiB, not 7.3's 1 MiB: `evhost` needs every `step_bytes` within the group, and Front's is 2,097,152 (ruling AU2).
Front declares `io.blob_stored` as an input (ruling AV1): the blob driver pushes it to Front, and `outcall.queue` folds it, so no binding is needed.

| Test | Checks |
|---|---|
| `served_plan_test` | strict and bench builds, the pinned sizes, the routes against 5.6 |
| `served_wiring_test` | every outlet bound, each binding through the root's rules (replayed in `tests/served_kit.c`), both wakes and both refusals bound to the clock (`clockbind.h`), no tool system above 13, the template host's sizes |
| `served_tables_test` | the table list against the `declare.rows` initial tables, the check and its texts, the phase 1 application |
| `demo_plan_test` | also `kiosk_routed_refusal_start_bound_is_168` (7.2's rule, ruling AP4) |
| `served_syncs_test` | the loop ticks nothing itself (`tick_count` 0; only the clock slot ticks, 2 bindings; the dead loop tick path stays dead until P724 removes it with dense mode); the group size by value (64); syncs by value: a fresh start 14 and a restart 10 (16 and 10 with 8 steps a group); the restarted file replays `SAME` |
| `served_group_fuzz` | `group_fuzz_one` (`lib/rt/evhost`) with `SERVED_GROUP_STEPS` and a literal bound of 64 |

No demo start has more than 64 steps ready at once, so a group size of 63 or 65 changes no demo file; only the by-value
test and the fuzz see it.
