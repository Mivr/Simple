# demo_front.system

The system declaration of `demo_front`, system 3 of the served sample application (`plan/wave5/host.md` 5.6, 7.1, 7.3;
task T562b). It is a declaration, not a module: state objects, instance table, binds, inputs, outlets, budgets and
Front's declare table. `front_system.h` declares `extern const ev_system front_system;`.

## The `mcp` subsystem

Catalog `mcp_catalog`; nine instances in the order of D9.

| Instance | State object | Initial |
|---|---|---|
| `http.route` | none | none |
| `mcpserve.serve` | `mcpserve_state` | zero; bind `MCPSERVE_ENVELOPE_SLOT_FIRST + 1` to `MCP_CALL_REQUEST_2` (system 2) |
| `mcpserve.reply` | none | none |
| `caller.directory` | `caller_state` | zero |
| `endpoints.table` | `endpoints_state` | `own` {3, 1} |
| `declare.rows` | `declare_state` | the table `demo_front_table` built from its arrays, `progress.own` {3, 1} |
| `signin.check` | `signin_state` | zero |
| `signin.fetch` | `fetch_state` | zero |
| `outcall.queue` | `outcall_state` | zero |

## Table (`demo_front_table.h`, `.c`)

Row arrays are exported (ruling AT1) so the system's `initial` object can name them: server `demo` `0.1.0` with the
directory flag and no service email or name, family `counter`, actions `counter add` and `counter show`, endpoint
`/mcp` POST. No tool rows (D36).

## Deviations from the T562b row

The input `io.blob_stored` is declared (ruling AV1, T560c): `outcall.queue` folds it into `outcall.blobs`, so the wiring check
finds a subscriber, and its instance starts with `initial` holding Front's system number as the system whose blobs it counts.

| Row | As built | Why |
|---|---|---|
| `step_bytes` 1,048,576 | 2,097,152 | the wiring check measures 1,185,992 bytes for Front's `clock.tick` cascade (finding 24); 7.3 gives 2,097,152 for such a Front |

## Tests

`tests/front_rig.c` and `tests/front_standin.c` build a fixture application: an idle filler as system 1, a stand-in as
system 2 (`call.unwrap_2`, a `declare.rows` with two tool rows, and a module that answers every `call.asked` with one
`call.reply` and emits one `caller.known` at start; an argument holding `refuse` makes it emit two replies, which the
host refuses) and Front as system 3, run on `evhost` over `simfs`.

| Test file | Proves |
|---|---|
| `front_instances_test` | name, order of instances, state sizes, the one bind, the seven inputs, `front_declares_io_blob_stored`, outlets, budgets |
| `front_table_test` | `declare_table_check`, the bytes of 5.6, rows write and read back, the initial table equals the object, both tables together |
| `front_own_test` | `own` of `endpoints.table` and `declare.rows` equal the plan's system number and subsystem scope |
| `front_serve_test` | a `tools/call` is answered with the stand-in's text and the call table is empty; a refusal routed back is answered once |
