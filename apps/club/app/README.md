# club.app

The declaration of the club application for phase 3 of the port (`plan/wave5/port.md` 4.8, T605f): two systems, Venue and
Front, and the ten routes between them, in the form of the served demo application (`apps/demo/app`, `demo_served*.c`).
`club_app.c` holds the systems, the routes and the root bindings; `club_check.c` the start check over the tool tables;
`club_host.c` the template `evhost_config`. `club_app.h` declares them, the plan sizes and `club_list`.

## Systems (ruling AZ1)

| System | Index (`CLUB_*`) | Number | Subsystems |
|---|---|---|---|
| `venue` | `CLUB_VENUE` 0 | 1 | `calendar` (no instance), `people`, `reservations` |
| `money` | `CLUB_MONEY` 1 | 2 | placeholder: catalog-only subsystems `money` (`money.money`) and `books` (`money.books`), `step_bytes` 4,096; they own the entries Venue's foreign catalog lists (ruling BE1) |
| `outside` | `CLUB_OUTSIDE` 2 | 3 | placeholder: one idle subsystem over `clock.tick`, `step_bytes` 4,096 |
| `front` | `CLUB_FRONT` 3 | 4 | `mcp` |

The plan numbers systems by position, so the placeholders (`club_placeholders.c`, the filler pattern of `front_rig.c`) make Front
system 4 as its declaration says (`endpoints.own`, `declare.progress.own`, `outcall.blobs.system`; pinned by
`fronts_three_addresses_name_system_4`). Front also declares a catalog-only `notify` subsystem (`front.notify`) until T634b. A placeholder has no instance, input, outlet or state. Phase 4 replaces each with the real
system at the same number.

## Routes (10)

| Route | From | Into | Entry |
|---|---|---|---|
| 0 | Front `call.request_1` | Venue foreign `call.request_1` | `call.request_1` |
| 1 | Front `endpoints.verdict` | Venue foreign `endpoints.verdict` | `endpoints.verdict` |
| 2 | Front `caller.ask` | `people.caller_ask` | `caller.ask` |
| 3, 4 | `people`, `reservations` `call.reply` | Front `call.reply` | `call.reply` |
| 5, 6 | `people`, `reservations` `declare.row` | Front `declare.row` | `declare.row` |
| 7, 8, 9 | `people` `caller.known`, `caller.gone`, `caller.refused` | Front `caller.*` | the same |

The tests pin every route (`every_route_the_club_needs_is_present`). The strict wiring check names a missing route 0 and 1 (`cross-system-without-link`) and 3, 4, 7, 8, 9 (`event-without-subscriber`).
It is silent when route 2, 5 or 6 is missing (the check does not look for a producer of a handled kind, nor a consumer of
`declare.row`); `each_removed_route_gives_its_finding` pins the result of every removal, so a change of the check shows.

## The plan

`evplan_need`: 208 kinds (125 before ruling BE1 added the catalogs `money.money`, `money.books` and `front.notify`), 152 references, 22 instances (`CLUB_PLAN_KINDS`, `_REFS`, `_INSTANCES`). The measured step bounds of
the strict plan are Venue 836,296 (a routed `call.request_1`) and Front 1,185,992 (`clock.tick`; unchanged by the placeholders), both below their budgets
with a refusal (Venue 1,048,576, Front 2,097,152; rulings AU2, AY1).

## The bindings and the template

`club_bindings`: Front's `http.send`, `http.received`, `http.refused` (ruling AX3) and `rt.step_refused` to the socket,
`io.line` to the console, `outcall.request` with `outcall.answered` to HTTPS, and the three `clock.tick` inputs (Front, `people`,
`reservations`) to the clock. Venue has no outlet. Front declares `io.blob_stored` as an input (ruling AV1), so no binding.

`club_host`: group 2,097,152 (Front's `step_bytes`), window 73,728, block 4,096, 8 steps a group. Memory is the larger of the
host's need (group, commit, five windows, both inboxes) and a replay's (ruling AW2), 4,563,024 bytes here, the replay's;
`the_template_memory_fits_a_replay`. Scratch is a union of the largest module scratches of Front and `VENUE_SCRATCH_BYTES`.

## Marks (ruling AY1)

Computed from the declared `step_bytes` (Venue 1,048,576, Front 2,097,152, two placeholders of 4,096), block 4,096, slack 8,192, by 4.8's formulas, and
pinned in `club_host_test`. 4.8's figures are predictions from budgets of 4,194,304 (Venue) and 1,048,576 (Front).

| Mark | Computed | 4.8 |
|---|---|---|
| `F` | 5,333,296 | 9,502,944 |
| `S` | 7,438,680 | 13,705,480 |
| `D` | 12,582,912 | 20,971,520 |
| `P` | 20,021,592 | 34,677,000 |

## Tests

| Target | Checks |
|---|---|
| `club_wiring_test` | sizes, strict and bench builds, a removed route and each route's finding, the routes against 2.3, the pinned bounds, the budgets |
| `club_tables_test` | `every_tool_is_declared_once_and_run_by_one_action` (`declare_tables_check`, D44), the list against every `declare.rows` table, the check's texts, the own system numbers |
| `club_host_test` | `every_outlet_has_a_binding`, each binding through the root's rules, `http.refused` and `io.blob_stored`, the marks, the template's sizes, `the_template_memory_fits_a_replay` |
| `club_start_test` | the template and bindings start under `hostsim`, stop, and the file replays the same |
