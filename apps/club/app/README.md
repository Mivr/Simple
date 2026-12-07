# club.app

The declaration of the club application for phase 3 of the port (`plan/wave5/port.md` 4.8, T605f): Venue, two
placeholders and Front, and the 25 routes between them, in the form of the served demo application (`apps/demo/app`, `demo_served*.c`).
`club_app.c` holds the systems, the routes and the root bindings; `club_check.c` the start check over the tool tables;
`club_host.c` the template `evhost_config`. `club_app.h` declares them, the plan sizes and `club_list`.

## Systems (ruling AZ1)

| System | Index (`CLUB_*`) | Number | Subsystems |
|---|---|---|---|
| `venue` | `CLUB_VENUE` 0 | 1 | `calendar`, `people`, `reservations`, `staff`, `feedback` (`systems/venue/system`) |
| `money` | `CLUB_MONEY` 1 | 2 | placeholder: catalog-only subsystems `money` (`money.money`) and `books` (`money.books`), `step_bytes` 4,096; they own the entries Venue's foreign catalog lists (ruling BE1). Each holds one stateless instance (`money.source`, `books.source`) that only declares the emit of the kind a route leaves from (`money.sales_night_figures`, `books.fiscal_device_set`), because the strict plan refuses a route whose source emits nothing (`EVPLAN_ROUTE_UNFED`); it has no state, no input, no outlet and no handler body |
| `outside` | `CLUB_OUTSIDE` 2 | 3 | placeholder: one idle subsystem over `clock.tick`, `step_bytes` 4,096 |
| `front` | `CLUB_FRONT` 3 | 4 | `mcp`, `notify` (`alerts`, `notify_ask`, `notify_view`), shared `front.people` (T634b) |

The plan numbers systems by position, so the placeholders (`club_placeholders.c`, the filler pattern of `front_rig.c`) make Front
system 4 as its declaration says (`endpoints.own`, `declare.progress.own`, `outcall.blobs.system`; pinned by
`fronts_three_addresses_name_system_4`). The Money placeholder holds no state and takes no input; the Outside placeholder has no instance. Phase 4 replaces each with the real
system at the same number.

## Routes (25)

| Route | From | Into | Entry |
|---|---|---|---|
| 0 | Front `call.request_1` | Venue foreign `call.request_1` | `call.request_1` |
| 1 | Front `endpoints.verdict` | Venue foreign `endpoints.verdict` | `endpoints.verdict` |
| 2 | Front `caller.ask` | `people.caller_ask` | `caller.ask` |
| 3, 4 | `people`, `reservations` `call.reply` | Front `call.reply` | `call.reply` |
| 5, 6 | `people`, `reservations` `declare.row` | Front `declare.row` | `declare.row` |
| 7, 8, 9 | `people` `caller.known`, `caller.gone`, `caller.refused` | Front `caller.*` | the same |
| 10, 11, 12 | `calendar`, `staff`, `feedback` `call.reply` | Front `call.reply` | `call.reply` |
| 13, 14, 15 | `calendar`, `staff`, `feedback` `declare.row` | Front `declare.row` | `declare.row` |
| 16, 17 | Money `money.sales_night_figures`, `books.fiscal_device_set` | Venue foreign kinds | the same |
| 18, 19 | Front `notify.opened`, `notify.rejected` | Venue foreign kinds | the same |
| 20 | Venue foreign `notify.raise` | Front `notify.raise` | `notify.raise` |
| 21 to 24 | `people` `added`, `named`, `email_set`, `removed` | Front foreign `people.*` (`front.people` folds them) | the same |

`call.request_4` is not routed: Front's `mcpserve` slot 3 is bound to it and `notify_ask` handles it inside Front.

The tests pin every route (`every_route_the_club_needs_is_present`). `each_removed_route_gives_its_finding` pins the strict check's finding for the removal of each route (`cross-system-without-link`, `event-without-subscriber` or none), so a change of the check shows.

## The plan

`evplan_need`: 255 kinds, 266 references, 50 instances (`CLUB_PLAN_KINDS`, `_REFS`, `_INSTANCES`). The measured step bounds of
the strict plan are Venue 2,329,936 and Front 1,915,992, both below their budgets
with a refusal (Venue 4,194,304, Front 2,097,152; rulings AU2, AY1).

## The bindings and the template

`club_bindings`: Front's `http.send`, `http.received`, `http.refused` (ruling AX3) and `rt.step_refused` to the socket,
`io.line` to the console, `outcall.request` with `outcall.answered` to HTTPS, and the six `clock.tick` inputs (Front and the five Venue subsystems) to the clock. Venue has no outlet. Front declares `io.blob_stored` as an input (ruling AV1), so no binding.

`club_host`: group 4,194,304 (Venue's `step_bytes`), window 73,728, block 4,096, 64 steps a group (`CLUB_GROUP_STEPS` in `club_group.h`, `DRVLOOP_RUN_STEPS`: a group may take one loop
run's steps; the value is a tuning, no promise rests on it, P753). Memory is the larger of the
host's need (group, commit, five windows, both inboxes) and a replay's (ruling AW2), 8,757,328 bytes here, the replay's;
`the_template_memory_fits_a_replay`. Scratch is a union of the largest module scratches of Front and `VENUE_SCRATCH_BYTES`.

## Marks (ruling AY1)

Computed from the declared `step_bytes` (Venue 4,194,304, Front 2,097,152, two placeholders of 4,096), block 4,096, slack 8,192, by 4.8's formulas, and
pinned in `club_host_test` (run, not derived by hand). 4.8's figures are predictions from budgets of 4,194,304 (Venue) and 1,048,576 (Front).

| Mark | Computed | 4.8 |
|---|---|---|
| `F` | 10,576,176 | 9,502,944 |
| `S` | 14,778,712 | 13,705,480 |
| `D` | 31,457,280 | 20,971,520 |
| `P` | 46,235,992 | 34,677,000 |

`D` is `evhost_drain_bytes(&club_host)`: Front's `http.closed` may wait (P703, ruling BS2), so Front counts one input
more than its 4 (25,165,824 before P703, `P` 39,944,536).

## Tests

| Target | Checks |
|---|---|
| `club_wiring_test` | sizes, strict and bench builds, a removed route and each route's finding, the routes against 2.3, the pinned bounds, the budgets |
| `club_tables_test` | `every_tool_is_declared_once_and_run_by_one_action` (`declare_tables_check`, D44), the list against every `declare.rows` table, the check's texts, the own system numbers |
| `club_host_test` | `every_outlet_has_a_binding`, each binding through the root's rules, `http.refused` and `io.blob_stored`, the marks, the template's sizes, `the_template_memory_fits_a_replay` |
| `club_start_test` | the template and bindings start under `hostsim`, stop, and the file replays the same |
| `club_syncs_test` | the group size by value (64); syncs pinned by value: a fresh start 18 (38 with 8 steps a group), a restart 14 (16), a restart after 120 people 10 (32); that restart's groups reach 64 steps, none above, none closed short while a step fitted (`CLUB_SIM_ROOM` 1,864,248, the group less Venue's largest reservation), and with 8 steps they close short |
| `club_crash_start_test` | a crash at every file step of a fresh start and of a restart: the file left is a committed prefix of the clean run's records, every HTTPS exchange that left has its `outcall.request` in it, it reopens to the same states as a fold-only replay, and one recovered file replays `SAME` |
| `club_crash_call_test` | `a_reply_never_leaves_before_its_commit`: a crash at every file step of a `people` call; whenever the client got an answer, the file left holds Front's `http.send` |
| `club_group_fuzz` | `group_fuzz_one` (`lib/rt/evhost`) with `CLUB_GROUP_STEPS` and a literal bound of 64 |

`tests/club_sim.c` builds the root configuration (optionally with another group size), posts tools, adds people, and
sweeps crash points (`club_sim_until`, `club_sim_clean_points`, `club_sim_crash_left`, which names the first check that
fails); `tests/club_sim_run.c` starts, stops, walks the committed records with `lib/rt/rawfile`'s `walk_kit`, digests
every state live and after a fold-only replay, and compares them. Both are compiled into each test, and `sim_kit` only
exports `tests/club_sim.h`, so no library of this package includes `hostsim.h`.
