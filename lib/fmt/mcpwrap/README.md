# mcpwrap: MCP served in two passes through the unchanged `mcp_handle`

Today one call of `mcp_handle` parses a request, runs the tool and writes the answer. In the target the tool's work
happens later, in another system, as events. This library splits the call in two without changing `lib/fmt/mcp`:
**route** runs `mcp_handle` with tools that only record the call, **answer** runs it again later with a tool that
returns the text the work produced. Every byte a client receives is written by `mcp_handle`, so a request answered in
two passes gets the bytes one pass gives today, with the one difference section 1.1 lists (an id above 256 bytes).

Pure: no allocation, no I/O, no writable static data, all working memory from the caller. It calls `lib/fmt/mcp`,
`lib/fmt/jdom` and `lib/fmt/jw`.

Contract: `plan/wave5/host.md` section 4.10 (the header, byte for byte), D8, the `lib/fmt/mcpwrap` row of section
2.3, `mcpserve_scratch` in section 2.7, 1.1, 6.1 and 6.3; `plan/wave5/rulings.md` section K. Used by
`mcpserve.serve` (route) and `mcpserve.reply` (answer).

## Interface

| Declaration | What it does |
|---|---|
| `mcpwrap_server` | The `mcp_server_t` view with its own arrays: at most 80 toolsets, 160 tools, 24 families, 192 actions. The caller fills `server` so that `server.toolsets` is `toolsets`, `server.families` is `families`, every toolset's `tools` is a run inside `tools` and every family's `actions` a run inside `actions` |
| `mcpwrap_bind(server)` | Points every one of the 160 tools' `call` and the `admit` hook at the wrapper's functions, and every toolset's `ctx` and `admit_ctx` at `server->work`. Route and answer bind again before they run, so a caller cannot forget it; NULL does nothing |
| `mcpwrap_route(server, request, out)` | The first pass, below. `MCPWRAP_ANSWERED`: `out->body` and `out->status` are the answer. `MCPWRAP_CALL`: a resolved `tools/call`, described in `out`. `MCPWRAP_FAILED`: `out->status` is `{500, false}` and `out->body` empty, which is what `mcp_handle` returning false gives; the caller answers the bare 500 as `route.c` does today |
| `mcpwrap_answer(server, reply, out)` | The second pass, below. True: `out->body` and `out->status` are the answer. False: `{500, false}`, body empty, the bare 500 |
| `mcpwrap_bad_id(out)` | Writes into `out->body` (emptied first) `{"jsonrpc":"2.0","id":null,"error":{"code":-32600,"message":"Invalid Request"}}` with `{400, true}`: byte for byte what `mcp_handle` answers to an invalid request (the test compares it with `mcp_handle`'s answer to `[]`). False, with `{500, false}`, when `out` or its body is NULL, the body has overflowed or is too small |

`out->arena`, `out->text`, `out->body`, `out->args` and `out->id_text` are the caller's. Route needs all five; answer needs
all but `id_text` (it may be NULL). Every buffer must be fresh (initialised by `core_buf_init`, empty, not overflowed), as
`mcp_handle` requires; one that is not, a NULL argument or a view that breaks the rule of the first row makes route
`MCPWRAP_FAILED` and answer false. The arena is rewound to where it was on every return.

## Route, step by step

1. Check the arguments, the buffers and the view; bind; set `server->work` to the route phase and `out->toolset`,
   `tool`, `family`, `action` to `UINT16_MAX`.
2. `mcp_handle(&server->server, request, out->arena, out->text, out->body, &out->status)`. Its admit hook records
   `toolset` and `tool` in `out` and admits; its tool function marks the call as captured, `json_write`s the arguments
   object it is given into `out->args` and returns true with an empty text.
3. `mcp_handle` returned false: `MCPWRAP_FAILED`.
4. No tool ran: the answer `mcp_handle` wrote is the answer: `MCPWRAP_ANSWERED`.
5. A tool ran: the arguments did not fit `out->args`, or the server has no families: `MCPWRAP_FAILED`. Otherwise the
   family and action whose tool is the recorded tool are found (`out->family` the family's index in
   `server.families`, `out->action` the action's index in that family's `actions`, as `out->tool` is the tool's index
   in its toolset).
6. The body is parsed again into the arena and its `id` member written by `json_write` into a 258-byte buffer on the
   stack. Above 256 bytes (`MCPWRAP_ID_MAX`), the answer is `mcpwrap_bad_id`'s, `MCPWRAP_ANSWERED`. Otherwise it is
   copied into `out->id_text` (`MCPWRAP_FAILED` when it does not fit).
7. The body `mcp_handle` wrote is discarded: `out->body` is emptied, `out->status` is `{0, false}`: `MCPWRAP_CALL`.

## What route returns for each kind of request

| Request | Route | Answer in `out` |
|---|---|---|
| `initialize` (any params), `ping`, `tools/list`, `server/discover`, an unknown method | `ANSWERED` | today's |
| a notification (no `id`), `tools/call` included | `ANSWERED` | 202, no body |
| not JSON, a batch, a scalar, bad `jsonrpc`, `method`, `params` or `id` (`-32700`, `-32600`) | `ANSWERED` | today's 400 |
| modern admission failed (`-32020`, `-32022`, `-32602` for `_meta`) | `ANSWERED` | today's 400 |
| `tools/call`: name not a string, unknown name, an old tool name, `arguments` not an object, `action` missing, not a string or not one of the family's | `ANSWERED` | today's error or tool error |
| `tools/call` whose rewrite does not fit the arena, or whose request does not parse in it | `ANSWERED` | today's 500 `-32603` |
| a resolved `tools/call` (family, object arguments, known action, rewrite done) | `CALL` | nothing yet |
| a resolved `tools/call` whose id is above 256 bytes as JSON text | `ANSWERED` | 400 `-32600`, id null |
| anything whose answer does not fit `out->body`, or a resolved call whose arguments or id do not fit | `FAILED` | `{500, false}` |
| a resolved `tools/call` on a view without families | `FAILED` | `{500, false}` |

A long id on any other request (an unknown tool, `ping`) keeps today's answer, as 1.1 row 3 says: only a call that
becomes pending keeps its id text.

## What is handed on for a call

- `out->toolset`, `out->tool`: the indices `mcp_handle` gave the admit hook. `out->family`, `out->action`: above.
- `out->args`: the object today's tool receives (`famcall.c`'s `strip_action`: the arguments without the top-level
  `action`, `{}` when only `action` was given), written by `json_write`: compact, members in source order, numbers
  verbatim, strings re-escaped by the writer. Parsing these bytes gives the value the tool gets: same types, keys,
  order, decoded strings and number texts (tested for every value type, every escape, non-ASCII keys and text, nesting
  to the parser's limit). The bytes are not the client's bytes: whitespace is gone, `\/` is `/`, an escaped
  non-control character is raw UTF-8, a control character is `\u00xx`. None of this changes a value; nothing is
  trimmed, converted, reordered or checked.
- `out->id_text`: the request's `id` as `json_write` writes it, at most 256 bytes. The answer reads it back.

### What `mcp_handle` checks before a tool runs (and so before a call is handed on)

1. The body is one JSON value under jdom's defaults: UTF-8, no repeated key, depth at most 64, strings at most 1 MiB,
   at most 1,048,576 values, at most 8 MiB; it parses in the arena.
2. It is an object with `jsonrpc` `"2.0"`, a string `method`, `params` absent or structured, and an `id` that is a
   string or an integer in `int64` range; an `id` is present (otherwise it is a notification and nothing runs).
3. The era's rules: the method is `tools/call`; in the modern era the headers, `_meta` and versions agree.
4. `params.name` is a string naming a family (an old tool name is a tool error); `arguments` is absent or an object.
5. `arguments.action` is a string naming one of the family's actions.
6. The arguments without `action` are written into the arena (three times the body plus two bytes) and parse again.

Nothing else: no argument's type, presence or value is looked at (ruling K).

## Answer, step by step

1. Check the arguments, the buffers, the view, `reply->family` and `reply->action` against the view.
2. Parse `reply->id_text`; it must be one JSON string or number. Build in `out->args`
   `{"jsonrpc":"2.0","id":<id>,"method":"tools/call","params":{"name":"<family>","arguments":{"action":"<action>"}}}`,
   the id written back through the writer, and, when `reply->headers.protocol_version` is present and is not one of the
   legacy versions `2025-11-25`, `2025-06-18`, `2025-03-26`, the member
   `"_meta":{"io.modelcontextprotocol/protocolVersion":"<that header>","io.modelcontextprotocol/clientCapabilities":{}}`
   in `params`. The arena is rewound.
3. Run `mcp_handle` with `reply->headers`' three header values, that request, an admit hook that admits and a tool
   function that returns false when `reply->failed` (today's 500 `-32603` with the id) and otherwise writes
   `reply->text` into `out->text` with `isError` from `reply->is_error`. A text that does not fit `out->text` or is not
   UTF-8 is today's 500, as for today's tool.
4. True only when `mcp_handle` answered and the tool function ran. When it did not (the stored headers no longer name
   the family, an id that is not a valid JSON-RPC id), false: no answer from the wrong rule reaches a client.

An admission refusal is answered the same way, with the refusal text and `is_error`: `mcp_handle` writes a refusal and
a tool error with the same `mcpi_write_text_result(c, true)`.

`reply->text` must not lie inside `out->text`'s storage, and `reply->id_text` may lie anywhere (it is parsed first).

## Memory

| | Route | Answer |
|---|---|---|
| arena | exactly what `mcp_handle` needs for the request (parse, the rewrite of three times the body, a 1 KiB stack, the second parse); the id parse afterwards needs no more than the first parse did | the id parse, then `mcp_handle` on the built request: 4,240 bytes for a modern answer with a 256-byte id |
| `text` | nothing is written | `reply->text`, at most its capacity minus 1 |
| `body` | today's answer to a non-call; for a call the empty-text result (about 90 bytes and the id) before it is discarded | today's answer: about `6 × text + 6 × id + 120` bytes at worst |
| `args` | the handed-on arguments; `json_write` may write more than the client sent (an escaped control character is 6 bytes) | the built request: 195 bytes plus the id, family, action and version (92 without `_meta`) |
| `id_text` | at most 256 bytes and the NUL | not used |
| stack | under 512 bytes per frame (the gate's limit): a 258-byte id buffer in route, a `json_writer_t` in answer and `mcpwrap_bad_id` | |

Measured at the sizes of section 2.7 (`mcpserve_scratch`: arena 1,048,576, text 32,768, body 262,144, args 65,536,
answer 262,400),
tests in `tests/mcpwrap_sizes_test.c`:

- A request of 61,440 bytes (the largest `http.received` body) holding one long argument is routed and answered; its
  route needs 309,568 bytes of arena.
- A request of 61,440 bytes holding small values does not fit the 1 MiB arena: each value costs about 180 bytes over
  the two parses and the rewrite, so the arena holds a call of at most 5,743 array elements (an 11,619-byte body).
  Larger ones get today's 500 `-32603` with id null in both passes alike. Today's server has the same 1 MiB arena, so
  this is not a difference a client can see.
- The largest printable answer (32,767 bytes of text, a 256-byte id) fits the 262,144-byte body, and so does the
  largest answer of control bytes (32,767 newlines, each written as 6 bytes: about 196,700 bytes), a 200 as today.
- A body of exactly 262,143 bytes (a `tools/list` of one tool with a long description) is answered by route; one
  byte more makes `mcp_handle` return false, so route is `MCPWRAP_FAILED`, as one pass returns false, the bare 500.
  The 262,143-byte body and the head `httproute_write_json` writes fit the 262,400-byte answer buffer (the head is
  under 256 bytes); an answer buffer one byte shorter than that answer is refused.
- Every arena size from 0 to 12,288 bytes (step 8) gives the same answer in one and two passes for a legacy and a
  modern call, and every size to 49,152 (step 64) for `tools/list`.

## Differences from one pass

1. The id above 256 bytes, as section 1.1 row 3 states, asserted exactly (`mcpwrap_twin_test`, `mcpwrap_route_test`,
   the generated test).
2. A resolved call on a view without families is `MCPWRAP_FAILED`: the reply names a family and an action, so a call
   to a bare tool cannot be answered. The view `mcpserve` builds always has families.
3. The arena is per pass: an answer's built request can need slightly more arena than the client's request when the
   id holds control characters written shorter by the client (`\n` against `\u000a`). Only an arena within a few
   hundred bytes of the request's own need can tell; at 1 MiB none can.

Nothing else differs: 15,000 generated requests and every request of the tests compare equal byte for byte, status
and body.

## Proof

- `tests/wrapkit_server.c`: today's shape: three toolsets with their own contexts, eight tools (echo, a tool error, a
  tool that fails or writes invalid UTF-8, a tool writing a text of a chosen size and fill), three families whose
  order differs from the toolsets', and an admission that refuses one tool and floods the text for another. The same
  tables fill an `mcpwrap_server` view as `mcpserve` will.
- `tests/wrapkit.c`: one pass through `mcp_handle` with the oracle server and two passes through route, the work
  elsewhere (the same admission, then the oracle tool on the re-parsed handed-on bytes) and answer, each with its own
  buffers of the same sizes; the verdict compares returned flag, status, `has_body` and body bytes, checks that both
  arenas are rewound, and for a resolved call with an id above 256 bytes requires exactly the bad-id answer.
- `tests/wrapgen.c`: a deterministic generator of requests (headers of every era, every id kind, every method,
  arguments of every JSON type with escapes and nesting, `_meta` forms, truncated and corrupted bodies).
- `mcpwrap_twin_test`: every kind of request, including every malformed form of `lib/fmt/mcp`'s tests.
- `mcpwrap_generated_test`: 15,000 generated requests in five tests of 3,000: 2,039 calls routed and answered,
  12,961 answered by route (399 of them resolved calls with a long id), no failure, zero differences.
- `mcpwrap_route_test`, `mcpwrap_answer_test`, `mcpwrap_args_test`, `mcpwrap_sizes_test`: the behaviours above.
  `mcpwrap_answer_test` checks the built request byte for byte: no `_meta` without the version header or with each
  legacy version, `_meta` with `2026-07-28`, and `_meta` (then a refusal) with a present version that is neither.
- `mcpwrap_fuzz`: arbitrary bytes as the body under headers picked by the second byte, compared in one and two passes
  (a difference aborts); or arbitrary reply fields to `mcpwrap_answer`, which must answer or refuse cleanly with the
  arena rewound.

## Layout

- `mcpwrap.h`: the public header of section 4.10.
- `src/mcpwrap_internal.h`: phases, statuses and the helpers the sources share.
- `src/mcpwrap_bind.c`: `mcpwrap_bind`, the admit hook and tool function, the view check.
- `src/mcpwrap_route.c`: `mcpwrap_route`. `src/mcpwrap_answer.c`: `mcpwrap_answer` and the built request.
- `src/mcpwrap_bad_id.c`: `mcpwrap_bad_id`, a copy of the error writer of `lib/fmt/jsonrpc`.
- `tests/`: the kit (`wrapkit*`, `wrapgen*`), the tests and the fuzz target.
