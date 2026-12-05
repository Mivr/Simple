# front.system: Front's declare table and system declaration

The family, action, server and endpoint rows that Front, system 4 of the club application, declares
(`plan/wave5/port.md` D45, T605d; `plan/wave5/host.md` 4.7 and 5.5), and Front's system declaration (T605e). The table is
not a module (ruling AI3): no handlers, no folds, no glue. `front_table.h` declares `front_table` and, by ruling AT1,
exports its row arrays (`front_server`, `front_families`, `front_actions`, `front_endpoints`) with the enum `FRONT_FAMILIES`,
`FRONT_ACTIONS`, `FRONT_ENDPOINTS`. `front_system.h` declares `extern const ev_system front_system;` and the enum
`FRONT_SYSTEM_NUMBER` 4, `FRONT_SUBSYSTEM_SLOT` 1, `FRONT_INSTANCES` 9. The BUCK targets are `table` and `system`.

## What it holds

| Rows | Content |
|---|---|
| server (row 0) | the old server's `name`, `version` and `instructions` as in `tools/parity/golden/rows/server.txt`; `has_directory` 1; `service_email` `invoice-reader@service.invalid` (ruling AS1); no service name |
| families | `calendar` (order 0), `people` (1), `feedback` (3), `reservations` (6), `shifts` (7), `labour` (14): the families of Venue's five subsystems (D45, T619a), in registry order; the order field is the golden registry index |
| actions | the 3 `calendar`, 4 `people`, 8 `feedback`, 6 `reservations`, 10 `shifts` and 7 `labour` actions (38), in the order of the golden files |
| endpoints | row 0: `/mcp`, `POST`, MCP, order 0 (host 5.5) |
| tools | none: the tool rows belong to the subsystems that answer them (D36) |

Later tasks of the Front chain add the families and actions of the other subsystems at their positions.

## Tests of the table

`front_table_golden_test` compares each family (`calendar`, `people`, `feedback`, `reservations`, `shifts`, `labour`), its actions and the server row with `tools/parity/golden/rows/` (`<family>_rows_equal_golden`).
`front_table_shape_test` checks that only the present families are declared (`only_families_of_present_subsystems_are_declared`: money, cash, pos, bank, invoices, books, monthend, notifications and sync stay out), the `/mcp` endpoint row and its wire bytes,
`declare_table_check`, and `declare_tables_check` against seven tool tables named by the golden toolsets of the six families (38 tools).

## The system declaration

The form of `systems/demo_front/system` (T562b, with T560c's change): one subsystem `mcp`, catalog `mcp_catalog`
(`systems/front/mcp/catalog`), nine instances in the order of D9: `http.route`, `mcpserve.serve`, `mcpserve.reply`,
`caller.directory`, `endpoints.table`, `declare.rows`, `signin.check`, `signin.fetch`, `outcall.queue`.

| Part | Content |
|---|---|
| `mcpserve.serve` | only slot 0 (`MCPSERVE_ENVELOPE_SLOT_FIRST`) is bound, to `MCP_CALL_REQUEST_1` (Venue, system 1); the slots of Money, Outside and Front's own `notify` stay open until those systems exist (D45) |
| `endpoints.table` | `initial.own` {4, 1} |
| `declare.rows` | `initial.table` built from the exported arrays of `front_table`, `progress.own` {4, 1} |
| `outcall.queue` | `initial.blobs.system` 4 (ruling AV1) |
| inputs | `http.received`, `http.refused`, `http.closed`, `clock.tick`, `outcall.answered`, `signin.issuer`, `io.blob_stored` |
| outlets | `http.send`, `http.received`, `io.line`, `outcall.request`, `http.refused` |
| budgets | `inbox_inputs` 4, `inbox_bytes` 131,072, `step_bytes` 2,097,152 |

`step_bytes` follows ruling AU2: the wiring check measures Front's largest step (`clock.tick`) at 1,185,992 bytes, the
next power of two above it plus the 80 bytes of a refusal is 2,097,152, and `front_plan_test` pins the figure. It is the
same figure as the demo Front's, since the cascade does not depend on the number of bound slots or on the table.

## Tests of the system

`tests/front_rig.c` and `tests/front_standin.c` build a fixture application on `evhost` over `simfs`: a stand-in for Venue
as system 1 (`call.unwrap_1`, a `declare.rows` with the ten tool rows of the table, and a module that answers every
`call.asked`; an argument holding `refuse` makes it emit two replies, which the host refuses), idle fillers as systems 2 and
3, and Front as system 4. The rig sends six ticks after its start so every row has been declared.

| Test file | Proves |
|---|---|
| `front_instances_test` | name, order of instances, state sizes, the one bind, the seven inputs, `front_declares_io_blob_stored`, outlets, budgets |
| `front_initial_test` | `the_initial_table_equals_front_table`, the arrays are the ones exported, `the_server_row_reserves_the_reader_email` |
| `front_own_test` | `endpoints_own_address_matches_the_plan`, `declare_rows_own_address_matches_the_plan` (system 4, slot 1) |
| `front_plan_test` | the strict plan builds, the measured bound 1,185,992 is pinned, `step_bytes` is the power of two above it |
| `front_serve_test` | a `tools/call` is answered with the stand-in's text and the call table is empty; a refusal routed back is answered once |
