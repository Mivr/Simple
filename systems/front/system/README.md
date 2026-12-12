# front.system: Front's declare table and system declaration

The family, action, server and endpoint rows that Front, system 4 of the club application, declares
(`plan/wave5/port.md` D45, T605d, T650d, T676d; `plan/wave5/host.md` 4.7 and 5.5), and Front's system declaration (T605e). The table is
not a module (ruling AI3): no handlers, no folds, no glue. `front_table.h` declares `front_table` and, by ruling AT1,
exports its row arrays (`front_server`, `front_families`, `front_actions`, `front_endpoints`) with the enum `FRONT_FAMILIES`,
`FRONT_ACTIONS`, `FRONT_ENDPOINTS`, `FRONT_TOOLS` and the tool rows `front_tools`. `front_system.h` declares `extern const ev_system front_system;` and the enum
`FRONT_SYSTEM_NUMBER` 4, `FRONT_SUBSYSTEM_SLOT` 1, `FRONT_INSTANCES` 9, `FRONT_NOTIFY_INSTANCES` 3, `FRONT_SHARED_INSTANCES` 1. The BUCK targets are `table` and `system`.

## What it holds

| Rows | Content |
|---|---|
| server (row 0) | the old server's `name`, `version` and `instructions` as in `tools/parity/golden/rows/server.txt`; `has_directory` 1; `service_email` `invoice-reader@service.invalid` (ruling AS1); no service name |
| families | all 15, in registry order, the order field being the golden registry index: `calendar` (0), `people` (1), `sync` (2), `feedback` (3), `money` (4), `pos` (5), `reservations` (6), `shifts` (7), `cash` (8), `notifications` (9), `bank` (10), `invoices` (11), `books` (12), `monthend` (13), `labour` (14): Venue's (D45, T619a), Front's own `notifications` (T634b), Money's seven (T650d) and Outside's `sync` (T676d) |
| actions | 99, in the order of the golden files: 3 `calendar`, 4 `people`, 2 `sync`, 8 `feedback`, 3 `money`, 10 `pos`, 6 `reservations`, 10 `shifts`, 8 `cash`, 2 `notifications`, 6 `bank`, 9 `invoices`, 10 `books`, 11 `monthend`, 7 `labour` |
| endpoints | row 0: `/mcp`, `POST`, MCP, order 0 (host 5.5) |
| tools | the two rows of the `notifications` toolset (`list_notifications`, `mark_notification_done`), equal to `tools/parity/golden/rows/notifications.txt`; the other tool rows belong to the Venue subsystems that answer them (D36) |

The tool rows of Money's and Outside's subsystems belong to those subsystems (D36); the table holds only the two `notifications` rows.

## Tests of the table

`front_table_golden_test` compares each of the 15 families, its actions and the server row with `tools/parity/golden/rows/` (`<family>_rows_equal_golden`) and the two tool rows with the notifications toolset (`the_notification_tool_rows_equal_golden`).
`front_table_shape_test` checks that only the present families are declared (`all_fifteen_families_are_declared`; `only_families_of_present_subsystems_are_declared`: every declared family is one of the 15 golden families, its order field its index; the count 15 and 99 actions are pinned here and in `every_declared_row_is_in_the_golden_files`), the `/mcp` endpoint row and its wire bytes,
`declare_table_check`, and `declare_tables_check` against Front's own table (two tools) and fourteen tool tables named by the golden toolsets of the other fourteen families (97 tools).

## The system declaration

The form of `systems/demo_front/system` (T562b, with T560c's change): subsystem `mcp`, catalog `mcp_catalog`
(`systems/front/mcp/catalog`), nine instances in the order of D9: `http.route`, `mcpserve.serve`, `mcpserve.reply`,
`caller.directory`, `endpoints.table`, `declare.rows`, `signin.check`, `signin.fetch`, `outcall.queue`.

| Part | Content |
|---|---|
| `mcpserve.serve` | slot 0 (`MCPSERVE_ENVELOPE_SLOT_FIRST`) is bound to `MCP_CALL_REQUEST_1` (Venue, system 1), slot 1 to `MCP_CALL_REQUEST_2` (Money, system 2, T650d), slot 2 to `MCP_CALL_REQUEST_3` (Outside, system 3, T676d) and slot 3 to `MCP_CALL_REQUEST_4` (Front's own `notify`, handled by `notify_ask`, no route); an application that binds them must route `call.request_2` and `call.request_3` to systems 2 and 3 (an emitted kind with no route is `event-without-subscriber`, finding 22) |
| `endpoints.table` | `initial.own` {4, 1} |
| `declare.rows` | `initial.table` built from the exported arrays of `front_table`, `progress.own` {4, 1} |
| `outcall.queue` | `initial.blobs.system` 4 (ruling AV1) |
| subsystem `notify` | catalog `notify_catalog`; three instances: `notify.alerts` (state `alerts_state`), `notify.ask` and `notify.view` (no state); no generic instance, no tick, no `declare.rows`, no `call.unwrap` (D36, D7) |
| shared | `front.people` (state `front_people_state`), which `notify_view` reads for names; `.foreign` is `front_foreign` (Venue's four people facts) |
| inputs | `http.received`, `http.refused`, `http.closed`, `clock.tick`, `outcall.answered`, `signin.issuer`, `io.blob_stored` |
| outlets | `http.send`, `http.received`, `io.line`, `outcall.request`, `http.refused`, `clock.wake` (P751, bound to the clock driver) |
| budgets | `inbox_inputs` 4, `inbox_bytes` 131,072, `step_bytes` 4,194,304 |

`step_bytes` follows ruling AU2: the wiring check measures Front's largest step at 3,182,856 bytes, the routed `caller.known`
since P766 (ruling CV: a known resumes up to four parked calls, one emit group of four envelopes, and the envelope to
Front's own tools cascades 730,000 bytes inside Front, so four of them bound the step; before P766 the largest was
`clock.tick` at 2,048,840, 2,048,784 before the mcpserve wakes, 2,047,328 before the fetch wakes, 2,047,272 before the declare wakes, 2,047,216 before the signin wakes, 2,047,104 before the outcall wakes, 1,915,992 before the two binds, 1,185,992 before `notify`), the
next power of two above it plus the 80 bytes of a refusal is 4,194,304 (1,011,368 bytes of room; 2,097,152 before P766), and `front_plan_test` pins the figure.

## Tests of the system

`tests/front_rig.c` and `tests/front_standin.c` build a fixture application on `evhost` over `simfs`: a stand-in for Venue
as system 1 (`call.unwrap_1`, a `declare.rows` with a tool row for every tool Front's actions name but Front does not own, 97 rows, and its own
`clock.tick` input, and a module that answers every
`call.asked`; an argument holding `refuse` makes it emit two replies, which the host refuses), a filler as system 2 that also stands for a Venue `people` subsystem and a raiser of `notify.raise` (routes for the four people facts and the raise into Front, the opened and rejected answers back) and that takes `call.request_2` in a sink handler, a filler as system 3 that takes `call.request_3` the same way, and Front as system 4. After its start the rig rests tick by tick (a tick to Front and one to the
stand-in, then to rest) until Front's declarations are complete (`endpoints_complete` over Front's `endpoints.table` and
`declare.table`, ruling BN2), at most 30 ticks; today that is 14 ticks, Front's 118 rows at 8 a step. The simulated data area is 32 MiB (the push mark of a plan with two more 512 KiB steps no longer fits 16 MiB).

| Test file | Proves |
|---|---|
| `front_instances_test` | name, order of instances, state sizes, the four binds (`the_serve_slots_of_systems_1_to_4_are_bound`), the notify instances and the shared one, the seven inputs, `front_declares_io_blob_stored`, outlets, budgets |
| `front_initial_test` | `the_initial_table_equals_front_table`, the arrays are the ones exported, `the_server_row_reserves_the_reader_email` |
| `front_own_test` | `endpoints_own_address_matches_the_plan`, `declare_rows_own_address_matches_the_plan` (system 4, slot 1) |
| `front_plan_test` | the strict plan builds, the measured bound 3,182,856 is pinned and is `caller.known`'s, above `clock.tick`'s, `mcpserve_slots_bind_the_present_systems` (four binds; the plan builds with routes to systems 2 and 3) and `a_bound_slot_without_its_system_does_not_plan` (without the route for `call.request_2`, `call.request_3` or both, or `call.request_1`, the strict plan is refused), `step_bytes` is the power of two above it |
| `front_declaring_test` | ruling BN2 end to end: on a new log a call is answered 503 with `Retry-After: 1` and opens no call until the rows are in; a restart on a full log is complete with no tick (`a_restart_on_a_full_log_is_complete_when_the_rows_are_back`); an upgrade whose 99 action rows changed is 503 again until they are accepted (a change of at most 8 rows is accepted inside the start's own cascade, so no request sees it); a refused row (an endpoint with `serve` 2, `MALFORMED`) keeps 503 past 30 ticks (no operator line: see `lib/mod/endpoints/catalog/README.md`) |
| `front_serve_test` | a `tools/call` is answered with the stand-in's text and the call table is empty; a refusal routed back is answered once; a `notifications` list and a mark-done go through `mcpserve` to `notify_ask` and `alerts` and are answered |
