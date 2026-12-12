# outside.system

The system declaration of `outside`, system 3 of the club application (`plan/wave5/port.md` 4.8, T676b). It is not a module: no
handlers, no folds, no glue. `outside_system.h` declares `extern const ev_system outside_system;`, the enums `OUTSIDE_SYSTEM_NUMBER` 3,
`OUTSIDE_ICASH_SLOT` 1, `OUTSIDE_D1_SLOT` 2, `OUTSIDE_VIVA_SLOT` 3, `OUTSIDE_SYNC_SLOT` 4, the instance, input and outlet counts, and
the budgets. The BUCK target is `system`. It does not wire Outside into the club application (T676c) and binds nothing of Front (T676d).

## What it declares

| Part | Content |
|---|---|
| subsystems | `icash` (slot 1), `d1` (2), `viva` (3), `sync` (4), each with its own catalog |
| foreign catalog | `outside_foreign` (73 entries: `call.request_3`, `endpoints.verdict`, the copied facts, the mirror inputs, the three `notify.*`) |
| shared (3) | `outside.venue` 520,752 bytes, `outside.money` 248,784, `outside.status` 160, each with its state object |
| `icash` (5) | `icash.sync` 4,536 bytes, `icash.request` 72 (scratch 6,672), `icash.parse_menu` 624 (scratch 7,168), `icash.parse_receipts` 848 (scratch 7,168), `outcall.queue` 1,656 |
| `d1` (4) | `d1.sync` 600 (scratch 640), `d1.request` (stateless, scratch 40,728), `d1.parse` 1,448 (scratch 14,584), `outcall.queue` |
| `viva` (4) | `viva.sync` 552 (scratch 1,024), `viva.request` (stateless, scratch 1,248), `viva.parse` 744 (scratch 26,400), `outcall.queue` |
| `sync` (4) | `sync.ask` (stateless, scratch 262,400), `sync.view` (stateless), `declare.rows` 21,616 (scratch 32,768), `call.unwrap_3` (`call_3_module`, 8) |
| binds | slot 0 of `icash.sync`, `d1.sync` and `viva.sync` to `sync.run_wanted` (a fold-only bind to the kind of the `sync` subsystem); no other bind: the slots of `call.unwrap_3` resolve through `outside_foreign` |
| initial | `declare.rows`: `table.tools` = `sync_rows` (`SYNC_TOOLS` 2), `progress.own` {3, 4}; each `outcall.queue`: `blobs.system` 3 |
| inputs (14) | `clock.tick` of `icash`, `d1`, `viva`, `sync`; `outcall.answered` of `icash`, `d1`, `viva`; `io.blob_stored` of `icash`, `d1`, `viva`; the venue settings `icash.tills_set`, `d1.brands_set`, `viva.config_set` (T679a, posted by the club's start), `viva.account_set` (CW8: whether both Viva account keys are given) |
| outlets (7) | `outcall.request` of `icash`, `d1`, `viva` (no `io.blob_part` or `io.blob_close`, D46), then the `clock.wake` of `icash`, `d1`, `viva`, `sync` (P751, bound to the clock driver; emitted once the modules post wakes); `rt.step_refused` is not listed |
| budgets | `inbox_inputs` 4, `inbox_bytes` 196,608, `step_bytes` 1,048,576 (below) |
| scratch | `OUTSIDE_SCRATCH_BYTES` 262,400, the largest `scratch_bytes` of any module (`sync.ask`) |

Instances follow 4.5's order: domain modules, then `outcall.queue`; `sync`: ask, view, `declare.rows`, `call.unwrap_3`. Every instance
that has state has its own state object sized by `sizeof`.

## Reads (all resolve in the strict build)

`icash.sync` reads `icash.sync`, `outside.money`, `outside.venue`; `icash.request` `icash.session`, `outside.money`; `icash.parse_menu`
`icash.menu`; `icash.parse_receipts` `icash.receipts`, `icash.tills`; `d1.sync` `d1.sync`, `outside.venue`; `d1.request` `outside.venue`;
`d1.parse` `d1.walk`, `d1.brands`; `viva.sync` `viva.sync`, `outside.money`, `outside.venue`; `viva.request` `viva.config`; `viva.parse`
`viva.walk`, `viva.config`; `sync.view` `outside.status`, `outside.venue`, `outside.money`; each `outcall.queue` `outcall.calls`.

## Which inputs and routed kinds reach which module (measured in the plan)

| Kind | Handled or folded by |
|---|---|
| `icash` tick | handled by `icash.sync`, `icash.parse_menu`, `icash.parse_receipts`, `outcall.queue`; folded by `icash.sync`, `outcall.queue` |
| `d1` tick, `viva` tick | handled by their own `sync`, `parse`, `outcall.queue`; folded by the same three (the `parse` walks keep the tick's second for their wake, P751) |
| `sync` tick | `declare.rows` |
| `outcall.answered` | `icash.parse_menu` and `icash.parse_receipts` (icash), `d1.parse` (d1), `viva.parse` (viva) |
| `io.blob_stored` | `outcall.queue` of its subsystem |
| `rt.step_refused` (routed back) | handled by the `sync` and `parse` modules of the three connectors; folded by `declare.rows` |
| `call.request_3`, `endpoints.verdict` | `call.unwrap_3`, `declare.rows` |
| 31 copied facts | `outside.venue` (13), `outside.money` (18); `d1.sync` handles `reservations.requested`, `applied`, `failed`, `change_forgotten` and `set` for its wake only, `viva.sync` the card and calendar facts it reads, `icash.sync` the POS group, change and category facts and `calendar.event_set` |
| `notify.opened`, `notify.rejected` | `viva.sync` |
| `signin.fetch_status` | `outside.status` |
| `sync.run_wanted` (the `sync` subsystem's) | folded by the three sync modules; handled for the wake by all three |

## The routes of 4.8 as the bench builds them (75)

Into Outside (39): `call.request_3` and `endpoints.verdict` from Front's `mcp`; the 31 copied facts (13 from Venue's `calendar` and
`reservations`, 18 from Money's `money`, `pos`, `bank`); `notify.opened` and `notify.rejected` from Front's `notify`; the three
pulled-item facts of Money's `pos`; `signin.fetch_status` from Front's `mcp`. Out of Outside (36): the mirror inputs of the
calendar (8), reservations (5) and Money (19, with the results of the sync modules) catalogs; `notify.raise` to Front's `notify`;
`call.reply`, `declare.row` and `signin.fetch_now` of `sync` to Front's `mcp`. `calendar.drop_event` and `calendar.drop_series`
are in the foreign catalog but no module emits them (the parse emits the gap forms), so they have no route: a route nothing feeds is
`EVPLAN_ROUTE_UNFED`.

`signin.fetch_now` (from `sync_ask`) goes to Front's `mcp`: the `mcp` catalog lists `signin.fetch_now` and `signin.fetch_status`, and
the plan carries both across (`outside_front_test`); that the real `front_system` handles `signin.fetch_now` (its `signin.fetch` instance) is T676c's test, since a system may not depend on another system's package. No change outside this package is needed.

## Measured bounds (`evplan_step_bound`, strict, Outside with generated stand-ins for Venue, Money and Front)

| Start kind | Bound in bytes |
|---|---|
| `clock.tick` of `icash` | 677,392 |
| `clock.tick` of `d1` | 697,016 (the largest) |
| `clock.tick` of `viva` | 573,992 |
| `clock.tick` of `sync` | 262,976 |
| `outcall.answered` of `icash`, `d1`, `viva` | 128,960, 221,656, 101,832 |
| `io.blob_stored` (each) | 104 |
| `rt.started` | 288,648 |
| routed `call.request_3` | 197,744 |
| routed `reservations.set`, `reservations.requested` | 1,648, 1,640 |
| routed `notify.opened`, `notify.rejected` | 184, 144 |
| routed `signin.fetch_status` | 80 |
| every other routed kind | 72 to 216 (pinned one by one in `outside_bounds_test`) |
| routed `rt.step_refused` | 1,400 |

The largest bound plus 80 (a refusal) is 697,096. `step_bytes` is the next power of two above it, 1,048,576 (ruling AU2), not 4.8's
prediction of 2,097,152 (4.8 says each system declaration task reports its exact bound; the bound passes the budget with room, so no
doubling). The inbox holds the largest input record (`evplan_largest_input` is below 196,608).

## Tests

`tests/outside_bench.c` builds the application `bench` of four systems in the order of the club application (Venue 1, Money 2,
Outside 3, Front 4): the real `outside_system` and three stand-ins made from the route table `tests/outside_routes.c`. A stand-in
system has one source module per subsystem (catalog of the real owner), which emits every kind routed out of its subsystem at
`rt.started` and handles every kind routed into it, so that strict wiring finds every route fed and read. It builds the plan in a
given mode.

| Test file | Proves |
|---|---|
| `outside_instances_test` | four subsystems in slot order with their catalogs, each one's instances in order with `state_bytes`, the shared instances, the fourteen inputs, the seven outlets (three requests, four wakes), budgets, `the_scratch_is_the_largest_need_of_any_module` |
| `outside_initial_test` | `the_initial_table_equals_sync_table`, own address {3, 4}, each queue's `blobs.system`, no other initial |
| `outside_wiring_test` | `the_system_builds_strict`, bench mode, Outside alone only in bench mode, each of 74 routes removed fails strict, every foreign kind routed but the two never emitted |
| `outside_plan_test` | `declare_rows_own_address_matches_the_plan_for_sync`, `call.unwrap_3` slots, the `sync.run_wanted` binds, the outlets (the three requests emitted, none routed) |
| `outside_bounds_test` | every bound above, the power of two, the inbox |
| `outside_front_test` | `signin.fetch_now` leaves `sync` with the entry of Front's `mcp` kind, `signin.fetch_status` comes back |

Known gap, as T605f noted: strict wiring does not report a missing `declare.row` route, so the test of removed routes skips that
one and `a_missing_declare_row_route_is_not_reported_by_strict_wiring` pins the gap.

## Left to T676c and the connectors' configuration

The three constants of D49 (`d1.brands`, `viva.config`, `icash.tills`) are the instances' `initial` of their parse modules. They are
the venue's configuration (brand pages, till terminals, register ids), which this public repository cannot hold, so the instances
have no `initial` here and start unconfigured (each connector then reports "not configured"). The composition that fills them and
validates them as the old `icash_map_load` did is T676c's and the deployment's. T676c also adds the 75 routes (as `club_routes`),
replaces `club_outside_placeholder`, pins the marks of 4.8 with Outside's `step_bytes` 1,048,576, and tests the real Venue, Money and
Front instead of the stand-ins, including that Front's `signin.fetch` folds the routed `signin.fetch_now`.
