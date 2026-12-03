# lib/view/declare

Declarations as data (plan `host.md` 4.7, 3.4, D7, D19, D33; ruling K4). A subsystem keeps the tools it answers
as constant rows; the application's Front table keeps the families, actions, the server row and the HTTP
endpoints. The generic `declare.rows` module turns each row into the tail of a `declare.row` event with this
library's writer, and `endpoints.table` reads that tail with this library's reader and folds it into
`endpoints.menu`, `endpoints.texts` and `endpoints.rows`. Pure: no I/O, no writable data, no allocation.

## Rows and who declares them

| Kind (`row_kind`) | Type | Strings, in wire order | Fixed fields | Declared by |
|---|---|---|---|---|
| `DECLARE_TOOL` 1 | `declare_tool` | name, title, description, schema | `annotations` | the subsystem that answers the tool |
| `DECLARE_FAMILY` 2 | `declare_family` | name, title, summary | `order` | Front's table |
| `DECLARE_ACTION` 3 | `declare_action` | family, name, summary, tool | none | Front's table |
| `DECLARE_SERVER` 4 | `declare_server` | name, version, instructions, service_email, service_name | `has_directory` | Front's table (row 0 only) |
| `DECLARE_ENDPOINT` 5 | `declare_endpoint` | path | `order`, `verbs`, `serve` | Front's table |

A row's index in its array is its `row`; a tool's index is its `call_ticket.tool`. Tables only grow; a retired
row keeps its index with an empty name. A `NULL` string is written as an empty one. Annotations are
`DECLARE_READ_ONLY` 1, `DECLARE_DESTRUCTIVE` 2, `DECLARE_IDEMPOTENT` 4, the values of `MCP_TOOL_*`.

## Wire form (stored for good in the event file)

A 16-byte header, then the row's strings in the order above, without terminators and without padding. The
tail holds exactly `16 + sum of the lengths` bytes. All numbers are little-endian.

| Offset | Size | Field | Kinds that may set it (0 for the others) |
|---|---|---|---|
| 0 | u16 | length of string 0 | all |
| 2 | u16 | length of string 1 | tool, family, action, server |
| 4 | u16 | length of string 2 | tool, family, action, server |
| 6 | u16 | length of string 3 | tool, action, server |
| 8 | u16 | length of string 4 | server |
| 10 | u16 | `order` | family, endpoint |
| 12 | u8 | `annotations`: 0, 1, 2, 4 or 6 | tool |
| 13 | u8 | `has_directory` (0 or 1) | server |
| 14 | u8 | `verbs` (a bit per method code, `1 << (code - 1)`) | endpoint |
| 15 | u8 | `serve` (1 is MCP) | endpoint |
| 16 | | the strings, back to back | |

Example, the endpoint of section 5.5 (`/mcp`, `POST`, MCP, order 0), 20 bytes:
`04 00 00 00 00 00 00 00 00 00 00 00 00 00 01 01 2f 6d 63 70`.

`declare_wire_hash` is SHA-256 of the tail (mbedTLS). The bytes are a pure function of the row's fields, so
`declare.rows` and `endpoints.table` compare rows by this hash.

## Caps (the `ENDPOINTS_*_MAX` constants of 3.4) and today's largest values

Measured over today's 99 tools and 15 families of `systems/club` (`registry.c`, every toolset, `open.c`).

| String | Cap | Today's largest |
|---|---|---|
| tool, family, action name; action family and tool | 64 (`ENDPOINTS_NAME_MAX`) | 26 (tool), 13 (family), 20 (action) |
| tool and family title | 128 (`ENDPOINTS_TITLE_MAX`) | 46 (tool), 18 (family) |
| tool description | 8,192 (`ENDPOINTS_DESCRIPTION_MAX`) | 1,700 |
| tool input schema | 16,384 (`ENDPOINTS_SCHEMA_MAX`) | 2,929 |
| family and action summary | 1,024 (`ENDPOINTS_SUMMARY_MAX`) | 188 (family), 94 (action) |
| server name | 64 (`ENDPOINTS_NAME_MAX`) | 11 |
| server version, instructions | 32, 8,192 | 5, 441 |
| service email, service name | 254, 128 | invented values |
| endpoint path | 64 (`ENDPOINTS_PATH_MAX`) | 4 |
| a whole row | 32,768 (`DECLARE_WIRE_MAX`) | 4,138 (a tool); 24,784 with every tool string at its cap |

Tables: at most 160 tools, 24 families, 192 actions, 8 endpoints. Today's whole `tools/list` answer is 61,272
bytes and its largest entry (the `books` family, assembled by the server from family, action and tool rows)
8,396 bytes; no row carries that entry, so no row cap applies to it.

## Writing rows

```c
static const declare_tool people_tools[] = {
    {.name = "list_people", .title = "List people", .description = people_list_description,
     .schema = people_list_schema, .annotations = DECLARE_READ_ONLY},
};

static const declare_table people_table = {.tools = people_tools, .tool_count = 1};

uint32_t bytes = declare_wire_bytes(&people_table, (declare_ref){.row_kind = DECLARE_TOOL, .row = 0});
unsigned char *tail = emit_declare_row(out, &row, bytes);
if (tail != NULL && bytes > 0) (void)declare_wire_write(&people_table, ref, tail, bytes);
```

`declare_wire_bytes` measures; `declare_wire_write` writes exactly that many bytes or, when the capacity is
smaller, nothing. Both return 0 for a row that is not there (a kind outside 1 to 5, a row at or past its count,
a server row other than 0, a non-zero `declare_ref.reserved`) or cannot be written: a string above its cap or
not valid UTF-8, a non-zero reserved field, annotations other than 0, 1, 2, 4 or 6 (the values `lib/fmt/mcp` accepts; read-only
combined with another flag is refused there), `has_directory` above 1. With every string
within its cap a row never passes `DECLARE_WIRE_MAX` (asserted at compile time).

`declare_table_check` runs once over a whole table (a test of each subsystem and of Front): `DECLARE_E_COUNT`
for a count above its cap or a count without its array, then per kind and row `DECLARE_E_TEXT` (a string above
its cap or not valid UTF-8) or `DECLARE_E_WIRE` (a reserved field set, annotations other than the five values, `has_directory` above 1), then `DECLARE_E_TWICE` for a
non-empty name held twice: two tools, two families, two actions of one family, two actions naming one tool, two
endpoints with one path. A table that passes writes every row, and the reader accepts every row it writes.

`declare_tables_check(tables, count, clash)` runs once over every table of an application (at most
`DECLARE_TABLES_MAX` 80; 3.4 point (a)). In order, the first that applies is returned and `*clash` names where
(table index and row; the `second_*` fields only for a pair, else equal to `first_*`): `DECLARE_E_COUNT` for a
`NULL` argument, a `count` of 0 or above 80, or more than 160 tools in all; each table's own
`declare_table_check` problem, with `first_table` set; `DECLARE_E_SHARED` for a tool name held by tools of two
tables; `DECLARE_E_UNRUN` for an action whose `tool` names no declared tool, then for a tool named by no action
or by two (the tool, and the second action). Retired rows (an empty name) are skipped; names compare byte for byte.
On `DECLARE_FINE` `*clash` is all zero.

## What the reader refuses

`declare_wire_read` returns false, and leaves the view all zero, for: no wire or no view; fewer than 16 bytes;
a kind outside 1 to 5; a length for a string the kind does not have; a length above its cap; lengths that do not
add up to the tail exactly (summed in 64 bits); a fixed field the kind does not have that is not 0; annotations
other than 0, 1, 2, 4 or 6; `has_directory` above 1; a string with a NUL byte or invalid UTF-8 (the JSON writer would refuse
it). It reads only the given bytes. On success the view's texts point into the wire (an empty string is
`{NULL, 0}`). It does not apply the rules `endpoints.table` owns: J1 names, the endpoint path, `verbs` and
`serve` rules, and the cross-row rules of `famvalid.c`.

## Tests and fuzz targets

`declare_wire_test` pins the bytes of each kind; `declare_caps_test` writes every string at its cap and refuses
one byte past it; `declare_read_test` covers every refusal; `declare_check_test` the table check;
`declare_tables_test` the check across tables; `declare_hash_test` the SHA-256 vectors; `declare_examples_test` the rows of section 5 (the `people` and
`reservations` tool tables with today's texts, pinned by the SHA-256 of their wires, Front's families, actions,
server and the `/mcp` endpoint). `declare_read_fuzz` reads arbitrary bytes and requires that an accepted wire is
rewritten byte for byte; `declare_write_fuzz` writes generated rows between guard bytes and reads them back.
