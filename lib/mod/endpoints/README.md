# lib/mod/endpoints: the endpoint table (`endpoints.table`)

The generic pure module that owns the server's table of endpoints, tools, families, actions and the server row
(`plan/wave5/host.md` 3.4, 3.10, ruling AD1). Subsystems declare rows with `declare.row`; this module decides each
row with one function, `endpoints_decide`, emits `endpoints.verdict` from its handler and applies the same decision
in its one fold. What a client can reach is exactly what this table holds. No writable data, no I/O, no call into
another module, no allocation, no recursion.

## Wiring

| Item | Value |
|---|---|
| Descriptor | `endpoints_module`, named `endpoints.table` |
| Slots | 0 `declare.row` (handled and folded), 1 `endpoints.verdict` (emitted, at most 1 per row) |
| Selector | `endpoints.table`, the whole `endpoints_state` (552,120 bytes), one fold: `declare.row` |
| Read | `endpoints.table`, `ENDPOINTS_STATE_BYTES` |
| Scratch | none |
| Instance | one, in Front's serving subsystem; its `initial` object sets `own` (the subsystem's system number and slot) |

The handler and the fold both call `endpoints_decide(state, input, decision)` on the same state and record (folds run
after the handlers of a record, so both see the same state); the fold then calls `endpoints_apply`. Neither reads
`ev_view_system` or `ev_view_base`: rule 2 compares with `state->own`. A bench whose `system_number` differs from
`own` decides by `own` (`the_own_address_decides_whatever_the_system_number_says`); a zero `own` matches no
address, so every family, action, server and endpoint row is `NOT_FRONT`.

## Verdicts

Rules in order; the first that applies decides.

| # | Number, name | Cause | State | What the declaring subsystem should do |
|---|---|---|---|---|
| 1 | none | `address.system` outside 1..16, `address.slot` outside 1..5, `row_kind` outside 1..5 or `row` above 191 | `ignored` + 1 (saturating) | nothing comes back: such a row cannot be named in a verdict (the verdict's ranges); only a stored or routed record carries one |
| 1 | 6 `MALFORMED` | `wire_bytes` above the tail (`ignored` + 1), or the tail's SHA-256 is not `hash` | unchanged but `ignored` | fix the writer; sending again gives the same answer |
| 2 | 2 `NOT_FRONT` | a family, action, server or endpoint row whose address is not `own` | unchanged | declare it in Front's table, not here |
| 3 | 3 `SECOND_SERVER` | a server row other than row 0 | unchanged | use row 0 |
| 4 | 6 `MALFORMED` | `declare_wire_read` refuses the wire (caps, UTF-8, fields of another kind); an action with a name but no family or no tool; an endpoint path not 1 to 64 printable bytes starting with `/` without `?`, `#`, `%` or space, `verbs` 0 or with bit 7, `serve` not 1 | unchanged | fix the row |
| 5 | 1 `ACCEPTED` | the slot holds this row with this hash (an endpoint: `endpoint_hash[row]`) | unchanged, `generation` unchanged | stop sending it |
| 6 | 4 `NAME_TAKEN` | a tool name held by another tool (any address); a family name by another family; an action name by another action of the same family; an action's tool by another action; an endpoint path by another endpoint | unchanged | rename, or retire the other row first |
| 7 | 5 `FULL` | a new tool with 160 slots taken; a family row of 24 or more; an endpoint row of 8 or more; texts or list bytes past their caps after the old run is removed | unchanged | shorten or retire rows |
| 8 | 1 `ACCEPTED` | otherwise | slot set or replaced, `generation` + 1 (saturating) | stop sending it |

A verdict carries the row's address, kind, index and hash, and `generation` after the decision.

## Layout

```
endpoints_state (552,120 bytes, one selector)
  0       own            call_address {system, slot}     from initial, never folded
  4       reserved       u32
  8       rows           endpoints_rows: count, 8 x {path[64], path_bytes, verbs, serve, accepted}
  592     endpoint_hash  8 x 32 bytes
  848     menu           generation, list_bytes, counts, ignored, server, 160 tools, 24 families, 192 actions
  27,824  texts          used, reserved, bytes[524,288]

texts.bytes:  [ run of row A | run of row C | run of row B' | 0 0 0 ... ]
                ^ spans of A   ^ spans of C   ^ spans of B'  ^ used
a run = the row's strings end to end, in its struct's order; an empty string is {0, 0}
```

Tools take slots in arrival order (`tool_count` slots, never freed); a family or action takes slot = row; the server
slot 0; an endpoint slot = row. `endpoint_count` is the highest accepted endpoint index plus one, so a row index
means the same in the state, in `endpoints_route_table` and in `http.route`. The row order byte of an endpoint is not
stored (it only changes the hash).

## Replacing and retiring

A row is replaced when its slot is accepted and the hash differs. The fold removes the old run (`memmove` of the
bytes after it, every span after it lowered by its length, `used` lowered, the freed bytes zeroed) and appends the
new strings at `used`. So the texts never fragment, `used` is the sum of every accepted string, and the order of runs
is the order of their last change. A row whose name is empty (an action's `name`) is retired: it stays accepted with
every span `{0, 0}` and its index kept. An endpoint cannot be retired (an empty path is `MALFORMED`); it can be
replaced.

## Caps (today's largest beside them)

| Cap | Value | Today |
|---|---|---|
| tool, family, action name; an action's family and tool | 64 | 26 |
| tool and family title | 128 | 46, 18 |
| tool description | 8,192 | 1,700 |
| tool input schema | 16,384 | 2,929 |
| family and action summary | 1,024 | 188, 94 |
| server name, version, instructions, email, service name | 64, 32, 8,192, 254, 128 | 11, 5, 441 |
| endpoint path | 64 | 4 |
| tools, families, actions, endpoints | 160, 24, 192, 8 | 99, 15, 99, 1 |
| texts (`ENDPOINTS_TEXT_MAX`) | 524,288 | about 125,000 |
| list strings (`ENDPOINTS_LIST_MAX`: schemas, family and action strings) | 98,304 | about 64,000 |

## Who reads the table

`endpoints.table` is read whole and each reader takes its part at its offset: the edge (`lib/edge/access`, the root
passes `rows`), `http.route` and `mcpserve.serve` (`rows`, through `endpoints_route_table` and `httproute_match`),
`mcpserve.serve` and `mcpserve.reply` (`menu` and `texts`, building the server view; the cross-row rules of
`famvalid.c` are applied there, so rows may arrive in any order).

## Tests

On the bench `tests/endpoints_bench.c` (the kit, a stand-in subsystem `demo.table` listing `declare` and
`endpoints`), an independent model `tests/endpoints_model.c` that keeps the expected rows and packs the texts its
own way (`endpoints_model_pack.c`, runs ordered by their last change), and `tests/endpoints_twin.c`, which sends one
row to both and compares the verdict and the whole state byte for byte.

| File | Covers |
|---|---|
| `endpoints_verdict_test.c` | every verdict with its row and the state before and after (digests pinned) |
| `endpoints_order_test.c` | the order of rules when a row breaks two; zero `own`; `own` against the system number |
| `endpoints_caps_test.c` | every string cap at its limit and one past; 160 tools, 24 families, 192 actions, 8 endpoints, and one row past each; the texts and list caps |
| `endpoints_texts_test.c` | replaced and retired rows moving the texts (literal bytes); the club-size table; a refold builds the same bytes |
| `endpoints_readers_test.c` | `httproute_match` after every change; the tool list rendered in family order from the state; strings at every span |
| `endpoints_stored_test.c` | ruling T1: stored rows with extreme fields; saturation; a state at every extreme; a row of a refused step |
| `endpoints_agree_test.c` | `the_fold_and_the_handler_agree_on_every_row`, `the_fold_and_the_verdict_agree_on_every_row`, the fold in a bench of another system |
| `endpoints_fuzz.c` | up to 8 stored rows with extreme fields folded first, then up to 12 generated or raw rows, each decided by `endpoints_decide` and folded, against the model; on one input in eight the last row is stepped through the kit as a host steps it (handler, fold, verdict) with every state check on; at the end the whole state equals the model's, the texts are sound and routes are matched inside the state. Only one row in eight inputs is stepped because a checked step digests the whole 552,120-byte state, about 2.5 ms in the fuzz build |
