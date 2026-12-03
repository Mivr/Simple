# front.system: Front's declare table

The family, action, server and endpoint rows that Front, system 3 of the club application, declares
(`plan/wave5/port.md` D45, T605d; `plan/wave5/host.md` 4.7 and 5.5). It is a table, not a module (ruling AI3): no
handlers, no folds, no glue. `front_table.h` declares `extern const declare_table front_table;`. T605e adds the system
declaration to this package and makes the table the `initial` content of Front's `declare.rows`.

## What it holds

| Rows | Content |
|---|---|
| server (row 0) | the old server's `name`, `version` and `instructions` as in `tools/parity/golden/rows/server.txt`; `has_directory` 1; no service email or name |
| families | `people` (order 1) and `reservations` (order 6), the families of the subsystems that exist (D45) |
| actions | the 4 `people` and the 6 `reservations` actions, in the order of the golden files |
| endpoints | row 0: `/mcp`, `POST`, MCP, order 0 (host 5.5) |
| tools | none: the tool rows belong to the subsystems that answer them (D36) |

Later tasks of the Front chain add the families and actions of the other subsystems at their positions.

## Tests

`front_table_golden_test` compares each family, action and the server row with `tools/parity/golden/rows/`.
`front_table_shape_test` checks that only the present families are declared, the `/mcp` endpoint row and its wire bytes,
`declare_table_check`, and `declare_tables_check` against tool tables named by the golden toolsets.
