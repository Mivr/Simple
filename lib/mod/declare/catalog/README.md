# declare library catalog

The `declare` library catalog (`EV_SCOPE_LIBRARY`): the event by which a subsystem announces one row of the table
of tools and endpoints it offers. It defines no kind numbers; a subsystem catalog that lists the entry gives it a
kind. The entry is external and consumed. The fixed part is the struct of `declare_catalog.h`, which includes the
`call` catalog header for `call_address`. The one entry of `plan/wave5/host.md` section 3.4 for `declare`.

| Index | Entry | Fixed part | Tail (most) |
|---|---|---|---|
| 0 | `declare.row` | 48 bytes (`declare_row`) | text, 32,768 |

## declare.row

Emitted by `declare.rows` (in the `rt.started` step and in each `clock.tick` step, at most 8 rows not yet accepted
and not yet sent); consumed by Front's `declare.row` kind (many to one) and by `endpoints.table`. It crosses a
subsystem border. A row is the triple (address, kind, index); a retired row keeps its index with an empty name. The
verdict comes back as `endpoints.verdict`, not from this catalog.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `address.system` | u16, 1..16 | system number |
| 2 | `address.slot` | u16, 1..5 | subsystem slot |
| 4 | `row_kind` | u8, 1..5 | `TOOL` 1, `FAMILY` 2, `ACTION` 3, `SERVER` 4, `ENDPOINT` 5 |
| 5 | `reserved` | u8 | zero |
| 6 | `row` | u16, 0..191 | index of the row in its table |
| 8 | `wire_bytes` | u32, 0..32,768 | tail part 1 |
| 12 | `reserved_wire` | u32 | zero |
| 16 | `hash` | u8 x 32 | hash of the row, no range |

Tail: one part, `wire_bytes`; at most 32,768 bytes, the row's wire form (plan section 4.7, written by another
task). An empty or malformed wire is not refused by a range: `endpoints.table` answers it `MALFORMED`. Readers check
`wire_bytes` against the tail they were given before they copy.

Kinds of row: `DECLARE_TOOL` 1, `DECLARE_FAMILY` 2, `DECLARE_ACTION` 3, `DECLARE_SERVER` 4, `DECLARE_ENDPOINT` 5.
The constants `DECLARE_ROW_BYTES`, `DECLARE_WIRE_MAX`, `DECLARE_HASH_BYTES` and `DECLARE_ROW_MAX` are in the header.
The `endpoints` catalog (`endpoints.verdict`) is another task.

## Files

`declare.lock` holds the hash; `tests/` has the lock test, the row tests and the payload tests.
