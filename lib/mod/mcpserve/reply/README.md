# mcpserve.reply

`mcpserve.reply` is the second generic module of Front's `mcp` subsystem, next to `mcpserve.serve` (`lib/mod/mcpserve`).
It answers every MCP call that `mcpserve.serve` sent or parked and that is still open in `mcpserve.calls`, and it
answers each exactly once, with today's bytes. `plan/wave5/host.md` sections 3.5, 3.6, 3.11, 4.10, 6.3, 6.4 and 6.7 and
rulings T1, T3, T4, V1, AE1, AE2 and AE5 are the contract. It holds no state and folds nothing: it reads
`endpoints.table` and `mcpserve.calls` and emits `http.send`. `mcpserve.calls` is folded by `mcpserve.serve`; the fold of
an `http.send` with `last` closes the call this module just answered.

| Part | Content |
|---|---|
| module name | `mcpserve.reply`; descriptor `reply_module` (`reply.h`) |
| handles | `call.reply` (slot 0), `clock.tick` (slot 1) |
| emits | `http.send` (slot 2): at most 4 per `call.reply` (a reply is at most four parts), at most 4 per `clock.tick` (one part for each of the 4 calls) |
| folds | none (`state_bytes` 0) |
| reads | `endpoints.table` (read 0), `mcpserve.calls` (read 1) |
| scratch | `reply_scratch`, 1,697,024 bytes, the type of `mcpserve.serve` |

The border rules keep this package from including `mcpserve.h`, so `reply.h` mirrors the layout `mcpserve.h` fixes and
`tests/reply_layout_test.c` pins every offset and size to the tables below.

## What it answers

| Input | Answer |
|---|---|
| `call.reply` for a call that is open, sent (`state` 1) and not marked refused | the rows rendered by `rows_render` as the tool result text, `isError` from the record, through `mcpwrap_answer` with `mcp_in_t` built from the stored header parts and `headers` (a set bit is its value, an empty one included; a clear bit is an absent header) |
| `call.reply` with `is_error` or `overflow` it does not know, an overflowing reply, rows that do not render, or a tail whose length is not `bytes` | today's internal-failure answer (T3) |
| `clock.tick` for every open call, sent or parked, that is marked refused (a routed refusal of its envelope or its `caller.ask`) | today's internal-failure answer, at the next tick (AE5) |
| `clock.tick` for every open call whose count that tick brings to 0 (`fresh` clear and `left_s` at most `1 + missed`) | a tool result with `isError` and `The server did not finish this call in time. Whether it took effect is unknown; check before trying again.` (D5, V1, AE2) |
| a call that cannot be answered as a tool result (damaged header bits, a family or action the menu no longer holds, parts over their caps) | today's bare 500 |

A `call.reply` for a connection with no open call, for a parked call, for a refused call, or after the call was
answered or closed changes nothing (T4): the call leaves the table at the fold of the answer's `http.send` with `last`
(or at `http.closed`, or `rt.started`), so a second answer finds nothing to answer. The wall clock is never read:
the count is `mcpserve.calls`'s `left_s`, set by `mcpserve.serve`'s fold of `mcpserve.pending` and counted down by ticks.
A reply that arrives after the deadline answered the call, a peer that is gone with its `http.closed` lost, and a
restart (`rt.started` empties the table) all end without a second answer.

## The layout read (`reply_calls`, as `mcpserve_calls`)

| Field | Offset | Bytes |
|---|---|---|
| `starts` | 0 | 8 |
| `stash_conn` | 8 | 8 |
| `stash_seq` | 16 | 8 |
| `ignored` | 24 | 4 |
| `damaged` | 28 | 4 |
| `full` | 32 | 4 |
| `reserved` | 36 | 4 |
| `calls[4]` | 40 | 4 x 65,544 = 262,176 |
| `wake_s` | 262,216 | 4 |
| `held_timeouts` | 262,220 | 4 |

`reply_calls` is 262,224 bytes.

| `reply_call` field | Offset | Bytes |
|---|---|---|
| `pending` (`mcpserve_pending`) | 0 | 40 |
| `opened_seq` | 40 | 8 |
| `envelope_seq` | 48 | 8 |
| `ask_seq` | 56 | 8 |
| `person` | 64 | 4 |
| `left_s` | 68 | 4 |
| `used` | 72 | 1 |
| `fresh` | 73 | 1 |
| `refused` | 74 | 1 |
| `reserved` | 75 | 5 |
| `tail` | 80 | 65,464 |

`reply_call` is 65,544 bytes. The tail holds the parts of `mcpserve.pending` in the order id, version, method, name,
email, arguments. `reply_scratch` is `arena` 1,048,576, `text` 32,768, `body` 262,144, `args` 65,536, `answer` 262,400 and
the 25,600-byte `mcpwrap_server`.

## Choices

- The server view of 4.10 is built again for each answer from `endpoints.table` (`src/reply_view.c` is a copy of
  `mcpserve.serve`'s: a module calls no other module and may not include its header).
- The reply's text is rendered into the first 32,768 bytes of the `answer` buffer: `mcpwrap_answer` copies it into the
  body before the head and body are written over that buffer, so text and answer never overlap.
- A call marked refused ignores a `call.reply` and is answered at the next tick; replies and refusals cannot both
  arrive for one envelope, so the choice only fixes which of two answers a damaged log would get.
- A stored `call.reply` whose `bytes` differs from its tail, or is above 65,488, is refused by the layout check of the
  runtime before the module sees it; the module checks the same in code (T1) and the test kit cannot deliver it.

## Tests

| File | Proves |
|---|---|
| `tests/reply_wait_test.c` | the deadline at 100 seconds counted by ticks, parked calls, the peer gone with `http.closed` left out, a restart, an answer after the wait ended, four calls at once |
| `tests/reply_call_test.c` | rendered replies as today (error and plain, string id, modern and empty version header, the largest reply in four parts) |
| `tests/reply_flag_test.c` | T3 flags and malformed rows, T4 (repeated reply, never asked, after a stored answer, first reply) |
| `tests/reply_refused_test.c` | refused steps leave the conversation open, routed refusals answered, reasons it does not know |
| `tests/reply_clock_test.c` | the wall clock set back and forward, long stalls, unknown time |
| `tests/reply_stored_test.c` | stored `mcpserve.pending` records with extreme values (T1) |
| `tests/reply_layout_test.c` | the tables above |
| `tests/reply_fuzz.c` | stored pending records and routed refusals folded first, then a tick or a stored reply delivered; every answer is for a call that is due, once |

`tests/reply_bench.c` is the bench kit: the endpoint table fixture, a fixture module that folds `mcpserve.calls` as
`mcpserve.serve` does (`tests/reply_fixture.c`), the module, and a refuser; `tests/reply_menu.c` is the invented menu
with an oracle built on today's `mcp_handle`.
