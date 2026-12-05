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

All state types are plain structs with explicit padding fields and no implicit padding; every size and every field
offset is pinned by `_Static_assert` in the header and by `tests/endpoints_state_test.c`. A zeroed object of any of
them is the empty state: no counts, no accepted slot, no text. The objects are large, so every user keeps them in
static storage and never copies one by value.

| Type | Bytes | Caps | Fields (offset) |
|---|---|---|---|
| `endpoints_endpoint` | 72 | path 64 (`ENDPOINTS_PATH_MAX`) | `path` 0, `path_bytes` 64, `verbs` 65 (a bit per method code, `1 << (code - 1)`), `serve` 66 (1 is MCP), `accepted` 67, `reserved` u32 68 |
| `endpoints_rows` | 584 | 8 rows (`ENDPOINTS_ROWS_MAX`) | `endpoint_count` 0, `reserved` u8 x 7 at 1, `endpoints` 8 |
| `endpoints_text` | 8 | none | `start` u32 0, `bytes` u32 4 |
| `endpoints_tool` | 72 | name 64, title 128, description 8,192, schema 16,384 | spans `name` 0, `title` 8, `description` 16, `schema` 24; `hash` 32; `address` 64; `row` 68; `annotations` 70; `accepted` 71 |
| `endpoints_family` | 64 | name 64, title 128, summary 1,024 | spans 0, 8, 16; `hash` 24; `row` 56; `order` 58; `accepted` 60; `reserved` x 3 at 61 |
| `endpoints_action` | 72 | name 64, summary 1,024 | spans `family` 0, `name` 8, `summary` 16, `tool` 24; `hash` 32; `row` 64; `accepted` 66; `reserved` x 5 at 67 |
| `endpoints_server` | 80 | version 32, instructions 8,192, email 254, service 128 | spans `name` 0, `version` 8, `instructions` 16, `service_email` 24, `service_name` 32; `hash` 40; `has_directory` 72; `accepted` 73; `reserved` x 6 at 74 |
| `endpoints_menu` | 26,976 | 160 tools, 24 families, 192 actions | `generation` 0, `list_bytes` 4, `tool_count` 8, `family_count` 10, `action_count` 12, `ignored` 14, `server` 16, `tools` 96, `families` 11,616, `actions` 13,152 |
| `endpoints_texts` | 524,296 | 524,288 text bytes (`ENDPOINTS_TEXT_MAX`) | `used` u32 0, `reserved` u32 4, `bytes` 8 |

The sums add up: the menu is 16 + 80 + 160 x 72 + 24 x 64 + 192 x 72 = 26,976, the texts 8 + 524,288 = 524,296.
`ENDPOINTS_ROWS_MAX` and `ENDPOINTS_PATH_MAX` equal `HTTPROUTE_ROWS_MAX` and `HTTPROUTE_PATH_MAX`, by
`_Static_assert`. The other caps are `ENDPOINTS_LIST_MAX` 98,304 (the strings `tools/list` is built from) and the
string caps of the table above, named `ENDPOINTS_*_MAX` in the header.

### The state

The endpoint table keeps one state object, `endpoints_state` (`ENDPOINTS_STATE_BYTES`, 552,120 bytes), which is one
selector, `endpoints.table`, folded by one fold of `declare.row` (`plan/wave5/host.md` 3.4). The three part types above
stay as they are; `endpoints_state` composes them:

| Part | Type | Bytes | At | Holds |
|---|---|---|---|---|
| `own` | `call_address` | 4 | 0 | the table's own address (system number, slot), from the instance's `initial` object; no fold writes it |
| `reserved` | u32 | 4 | 4 | zero |
| `rows` | `endpoints_rows` | 584 | 8 | the 8 endpoint rows |
| `endpoint_hash` | u8 x 8 x 32 | 256 | 592 | each endpoint row's `declare_wire_hash` |
| `menu` | `endpoints_menu` | 26,976 | 848 | the server, tool, family and action rows |
| `texts` | `endpoints_texts` | 524,296 | 27,824 | every string of those rows, packed |

Every part is 8-aligned, there is no implicit padding, and 4 + 4 + 584 + 256 + 26,976 + 524,296 = 552,120. The
header pins the size and each offset by `_Static_assert`; `tests/endpoints_state_test.c` pins them again and
`tests/endpoints_state_view_test.c` fills the parts through the `declare` writers and reads them back through
`endpoints_route_table` and `declare_wire_read` at their addresses inside the object. A state type is not an entry,
so no line of `endpoints.lock` changes. A reader that needs one part takes it at its offset: `rows` for the edge,
`http.route` and `mcpserve.serve`, `menu` and `texts` for `mcpserve.serve` and `mcpserve.reply`.

`own` is not set by any fold: the instance's `initial` object holds it (Front's serving subsystem) and `initial` is
copied over the whole state at build and before every refold. A zeroed state has `own` 0 and 0, which is not a valid
address (systems are 1..16, slots 1..5), so a table whose `own` was never set matches no row's address: rule 2 of 3.4
(a family, action, server or endpoint row whose address is not the state's `own` is `NOT_FRONT`) refuses every such
row. The zeroed state is therefore "not yet set" and accepts nothing of those kinds.

### A text reference

An `endpoints_text {start, bytes}` names `bytes` bytes of `endpoints_texts.bytes` from `start`; an absent or empty string
is `{0, 0}`. The spans of one row lie end to end in the order of the row's struct, so a row's strings are one run.
A reader checks every span against `used` and `used` against `ENDPOINTS_TEXT_MAX`.

### A zeroed state

A zeroed `endpoints_state`, or a zeroed `endpoints_rows`, `endpoints_menu` and `endpoints_texts`, is the empty table: no endpoint, no tool, family
or action (`accepted` 0 everywhere), `generation` 0, no server, `used` 0. `accepted` is 1 for a slot that holds an
accepted row. `generation` counts accepted changes and lives in the menu; `ignored` counts out-of-range values a
reader skipped.

## endpoints_route_table

`bool endpoints_route_table(const endpoints_rows *rows, httproute_row *row_space, httproute_table *table)` builds
the `httproute_table` that the edge, `http.route` and `mcpserve.serve` all match with. `row_space` holds
`ENDPOINTS_ROWS_MAX` rows. It returns false, writing nothing, for a NULL argument, an `endpoint_count` above 8 or
any used row whose `path_bytes` is above 64. Otherwise row `index` of the table is row `index` of the state: its path
points into `rows`, with `verbs` and `serve` as stored; a row that is not accepted keeps its index as an empty path
that never matches. The table has `endpoint_count` rows (none for an empty state).

## Files

`endpoints.lock` holds the hash; `tests/` has the lock, row, payload, state (every size and offset, caps and zeroed states), state view (the parts read by the merged readers) and route tests.

## `endpoints_complete` (target `:complete`)

`bool endpoints_complete(const endpoints_state *state, const declare_table *table)` (`endpoints_complete.h`) answers
whether Front's declarations are complete (ruling BN2): `http.route` answers 503 with `Retry-After: 1` and
`mcpserve.serve` stays silent while it is false; both call this one function, so exactly one of them answers each
request. It is a separate target because `lib/view/declare` already depends on this catalog. True when, for `table`
(Front's own, read from `declare.table`) against `state` (read from `endpoints.table`):

| # | Condition |
|---|---|
| 1 | every endpoint row is accepted in the rows with its path, verbs and `serve` |
| 2 | the server row is accepted in the menu with today's name, version, instructions, service email, service name and `has_directory` (none owed when the table has no server) |
| 3 | every own tool row is accepted at its slot (`address` the state's `own`, `row` its index) with today's title, description, schema and annotations; a row with an empty name is retired there |
| 4 | every family row is accepted at its index with today's name, title, summary and order, or retired |
| 5 | every action row is accepted at its index with today's family, name, summary and tool, or retired |
| 6 | every action with a name and a tool has an accepted menu tool of that name whose address and row name a system and slot a call can go to |

False for a NULL argument; spans past `texts.used` or `ENDPOINTS_TEXT_MAX` and counts past the caps are never read
and never complete. It compares content, not hashes, so an upgrade whose row changed is incomplete until the new row
is accepted, and a restart on a full log is complete as soon as the menu is folded back. Nothing a caller sends can
change either read: both are folded only from `declare.row` and `endpoints.verdict` records. A refused row is never
accepted, so the server stays at 503 until a later version fixes it (no operator line yet: `endpoints.table` emits
no `io.line`, and adding one would change Front's step bound).

`tests/endpoints_complete_test.c` folds a Front table and a venue table through `endpoints_decide` and
`endpoints_apply` and pins each condition; removing any one of the six conditions fails at least one of its tests.
