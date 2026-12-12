# club.app

The declaration of the club application (`plan/wave5/port.md` 4.8; T605f, then T616c and T634c, then T650c and T676c): Venue,
Money, Outside and Front, the 129 routes between them, the twelve tool tables and the root bindings, in the form of the served demo
application (`apps/demo/app`, `demo_served*.c`). `club_app.c` holds the systems, the routes and the root bindings; `club_check.c`
the start check over the tool tables; `club_host.c` the template `evhost_config`. `club_app.h` declares them, the plan sizes and
`club_list`.

**State (T650c batch, blocked):** the root refuses the three Outside HTTPS bindings at start (`the binding 2 4107 does not fit the
application`): `lib/drv/root` (`root_wiring.c`, `wire_call` and `add_store`) wants `io.blob_part` and `io.blob_close` in the
calling subsystem's catalog, and `outside.icash`, `outside.d1` and `outside.viva` list only `io.blob_stored` (port D46, R2). Until
one of the two changes, `club_start_test`, `every_binding_fits_the_root` and every test that starts the club fail.

## Systems (ruling AZ1)

| System | Index (`CLUB_*`) | Number | Subsystems |
|---|---|---|---|
| `venue` | `CLUB_VENUE` 0 | 1 | `calendar`, `people`, `reservations`, `staff`, `feedback` (`systems/venue/system`) |
| `money` | `CLUB_MONEY` 1 | 2 | `money`, `pos`, `bank`, `invoices`, `books` (`systems/money/system`, T650b) |
| `outside` | `CLUB_OUTSIDE` 2 | 3 | `icash`, `d1`, `viva`, `sync` (`systems/outside/system`, T676b) |
| `front` | `CLUB_FRONT` 3 | 4 | `mcp`, `notify` (`alerts`, `notify_ask`, `notify_view`), shared `front.people` |

The placeholders of phase 3 (`club_placeholders.c`, ruling BN1) are gone; each system stands at the number its declaration says.

## Routes (129)

The first 25 are phase 3's and T634c's, in their order; then the routes of Money's bench (`systems/money/system/tests/money_routes.c`)
that are not already present, then those of Outside's bench (`outside_routes.c`), in the order of those files, with the bench's system
numbers, which are the club's.

| From → into | Routes | Entries |
|---|---|---|
| Front → Venue | 5 | `call.request_1`, `endpoints.verdict`, `caller.ask`, `notify.opened`, `notify.rejected` |
| Front → Money | 4 | `call.request_2`, `endpoints.verdict`, `notify.opened`, `notify.rejected` |
| Front → Outside | 5 | `call.request_3`, `endpoints.verdict`, `notify.opened`, `notify.rejected`, `signin.fetch_status` |
| Venue → Front | 18 | `call.reply` and `declare.row` of five subsystems, `caller.known`, `gone`, `refused`, four people facts, `notify.raise` |
| Venue → Money | 14 | five calendar, four people and five staff facts |
| Venue → Outside | 13 | calendar and reservations facts |
| Money → Front | 11 | `call.reply` and `declare.row` of five subsystems, `notify.raise` |
| Money → Venue | 2 | `money.sales_night_figures`, `books.fiscal_device_set` |
| Money → Outside | 21 | pos, sales, card and wallet facts |
| Outside → Front | 4 | `call.reply`, `declare.row`, `signin.fetch_now` of `sync`, `notify.raise` |
| Outside → Venue | 13 | the calendar and reservations mirror inputs |
| Outside → Money | 19 | the pos, sales, card and wallet mirror inputs |

`call.request_4` is not routed: Front's `mcpserve` slot 3 is bound to it and `notify_ask` handles it inside Front.
`calendar.drop_event` and `calendar.drop_series` are in `outside_foreign` but nothing emits them, so they have no route (T676b).

`club_routes_test` pins every route in order (`the_routes_are_section_2_3s`), the counts per pair, that Front's slots 0 to 2 reach
systems 1 to 3, that Front's `signin.fetch` folds the routed `signin.fetch_now`, and the strict check's finding for the removal of
each route (`each_removed_route_gives_its_finding`): none for the eleven `declare.row` routes, `caller.ask` and
`signin.fetch_status` (strict wiring does not report a missing route into an owned kind whose emit has another subscriber, the gap
T605f found), `cross-system-without-link` or `event-without-subscriber` for every other.

## The plan

`evplan_need`: 507 kinds, 973 references, 124 instances (`CLUB_PLAN_KINDS`, `_REFS`, `_INSTANCES`). The measured step bounds of the
strict plan: Venue 2,333,016, Money 3,882,496, Outside 697,016, Front 3,182,856 (P766), each below its budget with a refusal and above half
of it (Venue and Money 4,194,304, Outside 1,048,576, Front 4,194,304 since P766; rulings AU2, AY1, CV).

## The bindings and the template

`club_bindings` (43): Front's `http.send`, `http.received`, `http.refused` and `rt.step_refused` to the socket, `io.line` to the
console, `outcall.request` with `outcall.answered` to HTTPS; Outside's three `outcall.request` with their subsystem's
`outcall.answered` to HTTPS; the fifteen `clock.tick` inputs (Front 1, Venue 5, Money 5, Outside 4) to the clock; the fifteen
`clock.wake` outlets of the same subsystems to the clock (P751, wiring of P730); and each system's `rt.step_refused` to the clock
(D5: a refusal with a cause ticks that system's bindings at the next second; Front's also still goes to the socket). Venue's and
Money's only outlets are their wakes. `io.blob_stored` is an input of Front and of Outside's three connectors and is never bound.
Until the switch the clock runs dense, which takes wakes and refusals but adds no tick for them, and no module posts a wake yet.
`club_clock_bindings_test` checks through `lib/drv/root/tests/clockbind.h` that every subsystem with a `clock.tick` input
has its `clock.wake` outlet bound to the clock and every ticking system sends its refusals there, and that leaving one out is found.

`club_host`: group 4,194,304 (the largest `step_bytes`), window 73,728, block 4,096, 64 steps a group (`CLUB_GROUP_STEPS` in
`club_group.h`, `DRVLOOP_RUN_STEPS`: a group may take one loop run's steps; the value is a tuning, no promise rests on it, P753).
Memory is the larger of the host's need (group, commit, five windows, the four inboxes) and a replay's (ruling AW2), 8,757,328
bytes, the replay's; `the_template_memory_fits_a_replay`. Scratch is a union of the largest module scratches of Front,
`VENUE_SCRATCH_BYTES`, `MONEY_SCRATCH_BYTES` and `OUTSIDE_SCRATCH_BYTES`.

## Marks (ruling AY1)

Since P766 (Front's `step_bytes` 4,194,304) the computed marks are those below; before it they were 15,810,864,
20,013,400, 56,623,104 and 76,636,504. Computed from the declared `step_bytes`, block 4,096, slack 8,192, by 4.8's formulas, and pinned in `club_host_test` (run, not
derived by hand). 4.8's figures are predictions with Money at 8,388,608 and Outside at 2,097,152.

| Mark | Computed | 4.8 | Phase 3 (Venue and Front, wave5 at 9e2dcbbb) |
|---|---|---|---|
| `F` | 17,908,016 | 24,199,472 | 10,576,176 |
| `S` | 22,110,552 | 32,596,312 | 14,778,712 |
| `D` | 67,108,864 | 62,914,560 | 31,457,280 |
| `P` | 89,219,416 | 95,510,872 | 46,235,992 |

Against 4.8, `F` is 6,291,456 lower, `S` 10,485,760 lower, `D` 4,194,304 higher and `P` 6,291,456 lower
(`the_marks_differ_from_the_predictions_as_the_readme_lists`; before P766, 8,388,608, 12,582,912 and 18,874,368 lower and
`D` 6,291,456 lower).

`D` is `evhost_drain_bytes(&club_host)`: Front's `http.closed` may wait (P703, ruling BS2), so Front counts one input more than its 4.
`P` passes `hostsim`'s default data area (`HOSTSIM_DATA_BYTES`, 48 MiB), so every test here and in `apps/club/clubd` that starts
the club gives the simulator its own data area from the test kit `:disk` (`tests/club_disk.c`): `hostsim_push_mark` of the
configuration plus 16 MiB for the run (`club_disk_bytes`), in storage of at most 128 MiB; `club_disk_fault` and `club_disk_room`
put the simulator's disk faults on that area (`the_simulated_disk_is_the_push_mark_and_the_run`).

## Tests

| Target | Checks |
|---|---|
| `club_wiring_test` | sizes, the four systems, strict and bench builds, the envelope route removed, the catalogs, the pinned bounds, the budgets |
| `club_routes_test` | every route in order, counts per pair, each removed route's finding, the serve slots, `signin.fetch_now` |
| `club_tables_test` | `every_tool_is_declared_once_and_run_by_one_action` (`declare_tables_check`, D44), the list against every `declare.rows` table in system order, a list without a Money or the sync table, the check's texts, the own system numbers |
| `club_host_test` | `every_outlet_has_a_binding`, each binding through the root's rules, `http.refused`, the blob notices, the HTTPS answers, the clock inputs, `every_system_inbox_holds_its_clock_ticks` (for the club and the served demo: each system's `inbox_inputs` at least its `ROOT_DRIVER_CLOCK` bindings, both read from the tables; Venue 5 of 5, Money 5 of 5 since ruling CI1, Outside 4 of 4, Front 4 of 1), the marks, the template's sizes, `the_template_memory_fits_a_replay` |
| `club_start_test` | the disk from the configuration, the template and bindings start under `hostsim`, stop, and the file replays the same |
| `club_venue_start_test` | the venue settings through a whole start under `hostsim` with synthetic keys (T679a): each configured setting posted once and folded, the log replays the same, the same file twice posts nothing, a changed value posts once, removed keys post the unconfigured value once, no keys post nothing, an invalid value exits 1 and leaves the log |
| `club_syncs_test` | the loop ticks nothing itself (`tick_count` 0; only the clock slot ticks, 15 bindings; the dead loop tick path stays dead until P724 removes it with dense mode); the group size by value (64); syncs pinned by value: a fresh start 40 (158 with 8 steps a group), a restart 30 (60), a restart after 120 people 24 (42) (42 (168), 32 (68) and 22 (44) before CU3 of P751: the loop no longer sleeps with a tick queued, so a start is calm a second sooner and a tick is stepped in its own run, not in the next input's), with Money and Outside and Money's inbox of five inputs (P753 had 18, 14 and 10 for Venue and Front); that restart's groups reach 64 steps, none above, none closed short while a step fitted (`CLUB_SIM_ROOM` 1,864,248, the group less Venue's largest reservation), and with 8 steps they close short |
| `club_crash_start_test` | a crash at every file step of a fresh start and of a restart: the file left is a committed prefix of the clean run's records, every HTTPS exchange that left has its `outcall.request` in it, it reopens to the same states as a fold-only replay, and one recovered file replays `SAME`; 80 crash points in a fresh start and 60 in a restart, pinned (84 and 64 before CU3 of P751, two fewer syncs each), the sweeps cut in slices of 24 points to stay within the 10 s a test may take |
| `club_first_calls_test` | (P766) four `people` adds posted together by a new caller on a fresh club get person ids in arrival order, on the asked clock and on the dense one (dense after a 10 s start, so the declarations are done); the dense case fails on the mcpserve before P766, where the fourth call overtook the parked third |
| `club_crash_call_test` | `a_reply_never_leaves_before_its_commit`: a crash at every file step of a `people` call; whenever the client got an answer, the file left holds Front's `http.send` |
| `club_group_fuzz` | `group_fuzz_one` (`lib/rt/evhost`) with `CLUB_GROUP_STEPS` and a literal bound of 64 |

`tests/club_sim.c` builds the root configuration (optionally with another group size), posts tools, adds people, and
sweeps crash points (`club_sim_until`, `club_sim_clean_points`, `club_sim_crash_left`, which names the first check that
fails); `tests/club_sim_run.c` starts, stops, walks the committed records with `lib/rt/rawfile`'s `walk_kit`, digests
every state live and after a fold-only replay, and compares them. Both are compiled into each test, and `sim_kit` only
exports `tests/club_sim.h`, so no library of this package includes `hostsim.h`.
