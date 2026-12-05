# front.system: Front's declare table and system declaration

The family, action, server and endpoint rows that Front, system 4 of the club application, declares
(`plan/wave5/port.md` D45, T605d; `plan/wave5/host.md` 4.7 and 5.5), and Front's system declaration (T605e). The table is
not a module (ruling AI3): no handlers, no folds, no glue. `front_table.h` declares `front_table` and, by ruling AT1,
exports its row arrays (`front_server`, `front_families`, `front_actions`, `front_endpoints`) with the enum `FRONT_FAMILIES`,
`FRONT_ACTIONS`, `FRONT_ENDPOINTS`, `FRONT_TOOLS` and the tool rows `front_tools`. `front_system.h` declares `extern const ev_system front_system;` and the enum
`FRONT_SYSTEM_NUMBER` 4, `FRONT_SUBSYSTEM_SLOT` 1, `FRONT_INSTANCES` 9, `FRONT_NOTIFY_INSTANCES` 3, `FRONT_SHARED_INSTANCES` 1. The BUCK targets are `table` and `system`.

## What it holds

| Rows | Content |
|---|---|
| server (row 0) | the old server's `name`, `version` and `instructions` as in `tools/parity/golden/rows/server.txt`; `has_directory` 1; `service_email` `invoice-reader@service.invalid` (ruling AS1); no service name |
| families | `calendar` (order 0), `people` (1), `feedback` (3), `reservations` (6), `shifts` (7), `notifications` (9), `labour` (14): the families of Venue's five subsystems (D45, T619a) and the `notifications` family of Front's own `notify` (T634b), in registry order; the order field is the golden registry index |
| actions | the 3 `calendar`, 4 `people`, 8 `feedback`, 6 `reservations`, 10 `shifts`, 2 `notifications` and 7 `labour` actions (40), in the order of the golden files |
| endpoints | row 0: `/mcp`, `POST`, MCP, order 0 (host 5.5) |
| tools | the two rows of the `notifications` toolset (`list_notifications`, `mark_notification_done`), equal to `tools/parity/golden/rows/notifications.txt`; the other tool rows belong to the Venue subsystems that answer them (D36) |

Later tasks add the families and actions of the other systems at their positions.

## Tests of the table

`front_table_golden_test` compares each family (`calendar`, `people`, `feedback`, `reservations`, `shifts`, `notifications`, `labour`), its actions and the server row with `tools/parity/golden/rows/` (`<family>_rows_equal_golden`) and the two tool rows with the notifications toolset (`the_notification_tool_rows_equal_golden`).
`front_table_shape_test` checks that only the present families are declared (`only_families_of_present_subsystems_are_declared`: money, cash, pos, bank, invoices, books, monthend and sync stay out), the `/mcp` endpoint row and its wire bytes,
`declare_table_check`, and `declare_tables_check` against Front's own table (two tools) and six tool tables named by the golden toolsets of the other six families (38 tools).

## The system declaration

The form of `systems/demo_front/system` (T562b, with T560c's change): subsystem `mcp`, catalog `mcp_catalog`
(`systems/front/mcp/catalog`), nine instances in the order of D9: `http.route`, `mcpserve.serve`, `mcpserve.reply`,
`caller.directory`, `endpoints.table`, `declare.rows`, `signin.check`, `signin.fetch`, `outcall.queue`.

| Part | Content |
|---|---|
| `mcpserve.serve` | slot 0 (`MCPSERVE_ENVELOPE_SLOT_FIRST`) is bound to `MCP_CALL_REQUEST_1` (Venue, system 1) and slot 3 to `MCP_CALL_REQUEST_4` (Front's own `notify`, handled by `notify_ask`, no route); the slots of Money and Outside stay open until those systems exist (D45) |
| `endpoints.table` | `initial.own` {4, 1} |
| `declare.rows` | `initial.table` built from the exported arrays of `front_table`, `progress.own` {4, 1} |
| `outcall.queue` | `initial.blobs.system` 4 (ruling AV1) |
| subsystem `notify` | catalog `notify_catalog`; three instances: `notify.alerts` (state `alerts_state`), `notify.ask` and `notify.view` (no state); no generic instance, no tick, no `declare.rows`, no `call.unwrap` (D36, D7) |
| shared | `front.people` (state `front_people_state`), which `notify_view` reads for names; `.foreign` is `front_foreign` (Venue's four people facts) |
| inputs | `http.received`, `http.refused`, `http.closed`, `clock.tick`, `outcall.answered`, `signin.issuer`, `io.blob_stored` |
| outlets | `http.send`, `http.received`, `io.line`, `outcall.request`, `http.refused` |
| budgets | `inbox_inputs` 4, `inbox_bytes` 131,072, `step_bytes` 2,097,152 |

`step_bytes` follows ruling AU2: the wiring check measures Front's largest step at 1,915,992 bytes (it was 1,185,992 before `notify`), the
next power of two above it plus the 80 bytes of a refusal is 2,097,152, and `front_plan_test` pins the figure. It is unchanged from the figure before `notify`.

## Tests of the system

`tests/front_rig.c` and `tests/front_standin.c` build a fixture application on `evhost` over `simfs`: a stand-in for Venue
as system 1 (`call.unwrap_1`, a `declare.rows` with a tool row for every tool Front's actions name but Front does not own, 38 rows, and its own
`clock.tick` input, and a module that answers every
`call.asked`; an argument holding `refuse` makes it emit two replies, which the host refuses), a filler as system 2 that also stands for a Venue `people` subsystem and a raiser of `notify.raise` (routes for the four people facts and the raise into Front, the opened and rejected answers back), an idle filler as system 3, and Front as system 4. After its start the rig rests tick by tick (a tick to Front and one to the
stand-in, then to rest) until Front's declarations are complete (`endpoints_complete` over Front's `endpoints.table` and
`declare.table`, ruling BN2), at most 30 ticks; today that is 6 ticks, Front's 51 rows at 8 a step.

| Test file | Proves |
|---|---|
| `front_instances_test` | name, order of instances, state sizes, the two binds, the notify instances and the shared one, the seven inputs, `front_declares_io_blob_stored`, outlets, budgets |
| `front_initial_test` | `the_initial_table_equals_front_table`, the arrays are the ones exported, `the_server_row_reserves_the_reader_email` |
| `front_own_test` | `endpoints_own_address_matches_the_plan`, `declare_rows_own_address_matches_the_plan` (system 4, slot 1) |
| `front_plan_test` | the strict plan builds, the measured bound 1,915,992 is pinned, `step_bytes` is the power of two above it |
| `front_declaring_test` | ruling BN2 end to end: on a new log a call is answered 503 with `Retry-After: 1` and opens no call until the rows are in; a restart on a full log is complete with no tick (`a_restart_on_a_full_log_is_complete_when_the_rows_are_back`); an upgrade whose 40 action rows changed is 503 again until they are accepted (5 steps; a change of at most 8 rows is accepted inside the start's own cascade, so no request sees it); a refused row (an endpoint with `serve` 2, `MALFORMED`) keeps 503 past 30 ticks (no operator line: see `lib/mod/endpoints/catalog/README.md`) |
| `front_serve_test` | a `tools/call` is answered with the stand-in's text and the call table is empty; a refusal routed back is answered once; a `notifications` list and a mark-done go through `mcpserve` to `notify_ask` and `alerts` and are answered |
