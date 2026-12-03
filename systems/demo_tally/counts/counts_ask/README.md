# counts.ask

The argument module of the sample's tool group (ruling K, `plan/wave5/host.md` sections 5.1 and 5.6): it checks the
arguments of a tool call in today's order with today's texts and turns them into the subsystem's own typed request.
Every ported tool group copies this shape.

| Part | Content |
|---|---|
| module name | `counts.ask`; descriptor `counts_ask_module` (`src/counts_ask_glue.c`) |
| handles | `call.asked` (`COUNTS_CALL_ASKED`, with its tail: the arguments) |
| emits | `counts.ask_add` (at most 1), `counts.ask_show` (at most 1), `counts.answered` (at most 1, tail at most 4,096) |
| state, selector, reads | none; scratch `counts_ask_scratch` (arena 262,144 and text 4,096 bytes, 266,240) |
| table | `counts_ask_table`: the two tool rows `counter_add` (row 0) and `counter_show` (row 1), byte for byte |

Order of checks: no scratch, a `ticket.tool` of 2 or more, a tail not as long as `args_bytes`, or arguments that are
not a JSON object: `counts.answered {BROKEN}` with no text. Then, for `counter_add`: `args_known` (`counter`, `amount`),
`counter` by `args_u64` (1..64), `amount` by `args_i64` (-1,000..1,000); for `counter_show`: `args_known` (`counter`) and
`counter`. A failing reader: `counts.answered {BAD_ARGUMENTS}` with the reader's text as its tail. Otherwise
`counts.ask_add {call, counter, amount}` or `counts.ask_show {call, counter}`; `call` is the `call.asked` fixed part
copied whole. The module reads no state: `show` is a typed request too.

Additional to the design text, a `call.asked` whose own fixed part is outside the ranges the catalog gives
`counts.answered` (`call.ticket.tool` above 159, a caller outside 1..3, a non-zero reserved byte, a system outside 1..16,
a slot outside 1..5, `args_bytes` above 65,472) is dropped without an answer, as `call.unwrap` drops such an envelope
(ruling AF2): the answer would be a record the engine refuses, and Front's deadline ends the call. A real `call.asked`
never has such a part; only a stored record could.

`counter_show` carries `DECLARE_READ_ONLY` alone: `DECLARE_READ_ONLY | DECLARE_IDEMPOTENT` (5), as 5.6's table has it,
is refused by `declare_table_check` as `DECLARE_E_WIRE` (annotations are 0, 1, 2, 4 or 6), and `endpoints.table` would
refuse the row. A test pins both facts.

## Files

| File | Content |
|---|---|
| `counts_ask.h` | `COUNTS_TOOL_ADD`, `COUNTS_TOOL_SHOW`, `COUNTS_TOOL_COUNT`, `counts_ask_scratch`, the descriptor and the table |
| `src/counts_ask_on.c` | the handler: envelope, scratch, tool and tail checks, the reader, the broken and refused answers |
| `src/counts_ask_tools.c` | the two readers with their keys and fields |
| `src/counts_ask_table.c` | `counts_ask_table` |
| `src/counts_ask_glue.h`, `src/counts_ask_glue.c` | the glue of `runtime.md` 5.2: thunk, emit rows, handler row, descriptor, emit functions |
| `tests/counts_ask_bench.c`, `.h`, `tests/counts_ask_direct.c` | the bench (a stand-in subsystem listing the catalog, on the kit) and a direct harness for what the kit cannot deliver (a tail unlike `args_bytes`, no scratch) |
| `tests/counts_ask_args_test.c` | every argument row of 5.6's table answers its text |
| `tests/counts_ask_emit_test.c` | good `add` and `show`, the call prefix copied whole |
| `tests/counts_ask_broken_test.c` | tool index, tail, scratch, non-objects, non-JSON, dropped envelopes |
| `tests/counts_ask_table_test.c` | `declare_table_check`, the rows' bytes |
| `tests/counts_ask_fuzz.c` | arbitrary `call.asked` fixed parts and tails, and structured arguments with extreme values against a model |
