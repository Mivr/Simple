# lib/mod/http: `http.route`

The generic pure module that answers every HTTP request the server refuses or can no longer route. The edge
(`lib/edge/access`) has already judged the request and written it as `http.received` or `http.refused`; `http.route`
decides the status the client gets when the answer is not a tool call's, and emits it as one `http.send` record.
Every answer is a bare one written by `httproute_write_bare` (`lib/fmt/httproute`). It has no state of its own, no
writable data, does no I/O, allocates nothing, never recurses and calls no other module.

Contract: `plan/wave5/host.md` section 2.6 (the `lib/mod/http` row), D21, D31, D32, D33, 1.1, 3.1, 3.4, 3.10, 3.11,
6.3, 6.4 and the T552 row of section 10; `plan/wave5/runtime.md` 4.8 and 5; rulings T1, AD1 and AE1.

## The descriptor

| Item | Value |
|---|---|
| Descriptor | `http_module` (`http.h`), `.name = "http.route"`, glue in `src/http_glue.c` |
| Slots | 0 `http.received`, 1 `http.refused`, 2 `http.send` (named slots, relocated per instance) |
| Handlers | `http.received` and `http.refused`, each with one emit row: `http.send`, `most` 1 |
| Reads | `endpoints.table` (`endpoints_state`, 552,120 bytes), of which only the `rows` part at offset 8 |
| State | none (`state_bytes` 0, no selector, no fold) |
| Scratch | `http_route_scratch {char answer[512];}` (2.7): the answer is written there, then copied into the record |

## The decision tables, in order

The first row that applies wins. "Time unknown" is the step's head time `INT64_MIN` (`ev_time_known`); every other
time, negative and far future included, is known. "The rows" are the `rows` part of `endpoints.table`, built into an
`httproute_table` by `endpoints_route_table` and matched by `httproute_match` with the record's path and `verb`.

### `http.refused`

| # | Condition | Answer |
|---|---|---|
| 1 | `reason` 1 (frame) | the record's `status` as it is; a status the writer refuses (outside 200 to 599, 204, 304) is the bare 500 |
| 2 | the step's time is unknown | 503 |
| 3 | `reason` 2 (unsynced) | 503 |
| 4 | `reason` 3 (forged) or 4 (origin) | 403 |
| 5 | `reason` 5 (`ENDPOINT`), the rows hold no row with the path | 404 |
| 6 | `reason` 5, a row holds the path and lacks the method | 405 with `Allow` from that row's `verbs` |
| 7 | `reason` 5, a row now holds the path and the method | 404 |
| 8 | any other `reason` (0, 6 to 255), time known | the bare 500 |

The `status` field is read only for reason 1; the path and `verb` only for reason 5.

### `http.received`

| # | Condition | Answer |
|---|---|---|
| 1 | the step's time is unknown | 503 |
| 2 | the rows hold no row with the path | 404 |
| 3 | a row holds the path and lacks the method | 405 with `Allow` from that row's `verbs` |
| 4 | a row holds the path and the method | nothing at all: no record, `mcpserve.serve` takes the request |

### The bytes of each answer

Every answer is `HTTP/1.1 <status> <reason>\r\n`, then `Allow: <methods>\r\n` only for a 405 whose row names a method,
then `Content-Length: 0\r\nConnection: close\r\n\r\n`, as today's `route_write` wrote them:

| Status | Bytes |
|---|---|
| 400 | `HTTP/1.1 400 Bad Request\r\nContent-Length: 0\r\nConnection: close\r\n\r\n` |
| 411 | `HTTP/1.1 411 Length Required\r\nContent-Length: 0\r\nConnection: close\r\n\r\n` |
| 413 | `HTTP/1.1 413 Content Too Large\r\nContent-Length: 0\r\nConnection: close\r\n\r\n` |
| 431 | `HTTP/1.1 431 Request Header Fields Too Large\r\nContent-Length: 0\r\nConnection: close\r\n\r\n` |
| 501 | `HTTP/1.1 501 Not Implemented\r\nContent-Length: 0\r\nConnection: close\r\n\r\n` |
| 505 | `HTTP/1.1 505 HTTP Version Not Supported\r\nContent-Length: 0\r\nConnection: close\r\n\r\n` |
| 500 | `HTTP/1.1 500 Internal Server Error\r\nContent-Length: 0\r\nConnection: close\r\n\r\n` |
| 503 | `HTTP/1.1 503 Service Unavailable\r\nContent-Length: 0\r\nConnection: close\r\n\r\n` |
| 403 | `HTTP/1.1 403 Forbidden\r\nContent-Length: 0\r\nConnection: close\r\n\r\n` |
| 404 | `HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n` |
| 405 for `/mcp` | `HTTP/1.1 405 Method Not Allowed\r\nAllow: POST\r\nContent-Length: 0\r\nConnection: close\r\n\r\n` |

`Allow` lists the row's methods in code order joined by `, ` (`POST, GET, HEAD, PUT, DELETE, OPTIONS, PATCH` at
most); the bit of code 8 is never listed, and a row with no method bit gives a 405 without `Allow`.

The answer is one `http.send` record: `conn` the request's `conn`, `offset` 0, `total` and `bytes` the answer's
length, `last` 1, `reserved` zero, the answer as the tail (at most 120 bytes). Never more than one per request.

## Why this order

It is today's order (`app/src/serve.c` `parse`, `answer`, `route_now`, then `route/src/route.c`), D21:

- Framing first: a request that cannot be read has no path, method, token or origin to judge.
- 503 next: without a clock nothing about a token can be decided, and the answer must not depend on a token that
  was never checked.
- A forged token (enforce mode) is 403 before anything about paths: a client with a bad token learns nothing about
  which paths exist or which methods they take, on any path.
- A bad `Origin` is 403 before paths for the same reason: a foreign page learns nothing about the server.
- Only a request that passed all of these learns whether its path exists (404) and which methods it takes (405 and
  `Allow`).

So a client that is not signed in (no token) and sends no foreign `Origin` learns exactly what today's server tells
it: that a path is an endpoint and the methods its row takes; one with a forged token or a bad origin learns nothing
but 403. A 503 says only that the clock is unknown.

## What it reads and what it does not

- From `http.refused`: `conn`, `reason`, `status` (reason 1 only), `verb` and the path part (reason 5 only).
- From `http.received`: `conn`, `verb` and the path part.
- The path is the first part of either tail: `path_bytes` bytes from the tail's start, read only when
  `path_bytes` is at most the tail's length; otherwise the path is empty and matches no row (404). Stored records
  may carry any value (ruling T1): out-of-range `verb` values match no method (405 on a known path, 404 otherwise).
- From the state: `endpoints_state.rows` only, through `endpoints_route_table`, which refuses a count above 8 or a
  used row with `path_bytes` above 64. `httproute_match` is the only code that walks the rows, and only the rows
  `endpoints_route_table` built (at most 8, paths of at most 64 bytes, as its README requires).
- Never read: the caller check block, `kid`, email, claim, the MCP header values and `headers`, the body,
  `head_bytes`, `body_bytes`, `own`, `endpoint_hash`, the menu and the texts.

**A table it cannot read** (a count past 8, a used row longer than 64 bytes, or a view that gives no table) holds
no path: every request that reaches the rows is 404. This is what the edge decides for the same table (a damaged
table is reason 5, `access_decide.c` `served`) and what `httproute_match` gives for a table past its cap
(`lib/fmt/httproute/README.md`, "Caps"), so the edge and `http.route` cannot disagree.

## Conversations and folds

None (3.10, 3.11): no state, no fold, nothing waited for. A refused step drops its `http.send`; the socket driver
answers that step's request with its own bare 500 (D26). Rulings T3, T4 and 6.7 do not apply: it handles no reply
from another system and waits for no driver.

## Differences from today

Today's server (`serve.c`, `access.c`, `route.c`) is the specification for the bytes. In this module's answers:

- Differences 1 and 2 of host.md 1.1 show only through the edge's framing status, which is passed on as it is: a
  body above 61,440 bytes is 413, and MCP header values above 3,328 bytes together are 431. Differences 3 to 5 are
  past this module.
- No other difference for any request today's server can receive. The cases below cannot happen today (one constant
  path, a clock read in the same call), and each choice is stated because the design gives no answer for it:
  - `reason` 5 whose row now serves (the table changed between the edge and the step): 404.
  - `reason` outside 1 to 5 with a known time (only a stored record can carry it): the bare 500, today's answer for
    any failure (D26: no silent connection; the bare 500 of 3.1 for a damaged record). With an unknown time it is
    503 (D21, "whatever the later reason").
  - A frame `status` the writer refuses: the bare 500, as today's `write_reply` falls back.
  - A table it cannot read: 404, as above.

## Tests

| File | What it proves |
|---|---|
| `tests/http_refused_test.c` | each row of the `http.refused` table with its bytes: every framing status, 503, 403 twice, 404, 405, a row that now serves, statuses not read, reasons 0, 6 and 255 |
| `tests/http_received_test.c` | each row of the `http.received` table: no output when served, 404, 405 with `Allow`, 503, the query string, the path read as the first part only |
| `tests/http_order_test.c` | every pair of conditions that hold together and which wins |
| `tests/http_time_test.c` | `INT64_MIN` gives 503 in both handlers; nine known times from `INT64_MIN + 1` to `INT64_MAX` do not |
| `tests/http_table_test.c` | the rows preset at their extremes (ruling T1): counts 9 and 255, path lengths 65 and 255, damaged rows past the count, a path at the cap, an empty table, a table of one, a full table, rows not accepted, bytes past a path, no method bits, code 8, a zeroed `own` with damaged other parts |
| `tests/http_record_test.c` | the `http.send` fields, `conn` passed through, cause and time, a whole step, stored out-of-range verbs and fields, the descriptor |
| `tests/http_direct_test.c` | the handlers called directly: one reserve and one commit, a view without the table, a path past the tail, no scratch, a refused reserve, the reserved kind |
| `tests/http_fuzz.c` | records of both kinds with arbitrary fields and tails, `stored` on and off, delivered and stepped over endpoint tables preset from the input (valid, near-valid, extreme), against `tests/http_model.c`, a standard-C model of D21 with its own row matching and its own answer writer; the output is exactly the model's bytes or nothing, never two; every record runs directly with the tail at the end of a static buffer, so a read past it is a sanitizer failure, and one input in sixteen, chosen by a hash of all its bytes so that mutating an input chosen for the kit rarely keeps it chosen, also presets its table with `evtest_kit_preset` and delivers or steps its records through the kit (each kit delivery checks every state, 552,120 bytes, before and after the call; when a fixed byte chose the kit inputs, the fuzzer bred them until nearly every run went through the kit and the standard run took ten minutes) |

The bench (`tests/http_bench.c`) holds the module and a test-only instance named `endpoints.table` whose constant
selector of `endpoints_state` stands for the real table (a test of `lib/mod/http` may not depend on
`lib/mod/endpoints`); every table is set with `evtest_kit_preset`.

## Layout

- `http.h`: the descriptor and the scratch type.
- `src/http_glue.h`, `src/http_glue.c`: the glue of `runtime.md` 5.2.
- `src/http_on.c`: the two handlers and the refusal table. `src/http_answer.c`: the path, the rows, the answer.
- `src/http_internal.h`: the statuses and the answer type shared by the two sources.
