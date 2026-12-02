# endpoints library catalog

The `endpoints` library catalog (`EV_SCOPE_LIBRARY`): the event by which the endpoint table answers one declared
row, the state types of the table's rows, and `endpoints_route_table`. It defines no kind numbers; a subsystem
catalog that lists the entry gives it a kind. The entry is external and consumed. The header includes the `call`
catalog header (`call_address`), the `declare` catalog header (row kinds and `DECLARE_ROW_MAX`) and
`lib/fmt/httproute/httproute.h` (the row and table types). The entries and types are those of `plan/wave5/host.md`
section 3.4.

| Index | Entry | Fixed part | Tail (most) |
|---|---|---|---|
| 0 | `endpoints.verdict` | 48 bytes (`endpoints_verdict`) | none |

## endpoints.verdict

Emitted by `endpoints.table` once for every `declare.row` it decides; consumed by every system with a
`declare.rows` instance, one route each (the system's foreign catalog lists it, D36); `declare.rows` folds those of
its own address. It crosses a subsystem border.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `address.system` | u16, 1..16 | system number of the row |
| 2 | `address.slot` | u16, 1..5 | subsystem slot of the row |
| 4 | `row_kind` | u8, 1..5 | `DECLARE_TOOL` 1 to `DECLARE_ENDPOINT` 5 |
| 5 | `verdict` | u8, 1..6 | `ACCEPTED` 1, `NOT_FRONT` 2, `SECOND_SERVER` 3, `NAME_TAKEN` 4, `FULL` 5, `MALFORMED` 6 |
| 6 | `row` | u16, 0..191 | index of the row in its table |
| 8 | `generation` | u32 | count of accepted changes, no range |
| 12 | `reserved` | u32 | zero |
| 16 | `hash` | u8 x 32 | hash of the row, no range |

No tail. Ranges: `address.system` 1..16, `address.slot` 1..5, `row_kind` 1..5, `verdict` 1..6, `row` 0..191.

## State types

`endpoints_endpoint` (72 bytes, no padding): `path` char x 64 at 0, `path_bytes` u8 at 64, `verbs` u8 at 65 (a bit per
method code, `1 << (code - 1)`), `serve` u8 at 66 (1 is MCP), `accepted` u8 at 67, `reserved` u32 at 68.

`endpoints_rows` (584 bytes): `endpoint_count` u8 at 0, `reserved` u8 x 7 at 1, `endpoints` of 8 `endpoints_endpoint`
at 8. The cap of 8 endpoint rows (D33) is `ENDPOINTS_ROWS_MAX`, the path cap of 64 is `ENDPOINTS_PATH_MAX`. The
section fixes `endpoints_endpoint`, the 8 rows and `endpoint_count`, but not their place in `endpoints_rows` or the
tool, family, action and server arrays; this task holds the endpoint part only, with the layout above chosen here.

## endpoints_route_table

`bool endpoints_route_table(const endpoints_rows *rows, httproute_row *row_space, httproute_table *table)` builds
the `httproute_table` that the edge, `http.route` and `mcpserve.serve` all match with. `row_space` holds
`ENDPOINTS_ROWS_MAX` rows. It returns false, writing nothing, for a NULL argument, an `endpoint_count` above 8 or
any used row whose `path_bytes` is above 64. Otherwise row `index` of the table is row `index` of the state: its path
points into `rows`, with `verbs` and `serve` as stored; a row that is not accepted keeps its index as an empty path
that never matches. The table has `endpoint_count` rows (none for an empty state).

## Files

`endpoints.lock` holds the hash; `tests/` has the lock, row, payload, state and route tests.
