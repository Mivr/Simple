# lib/edge/access

The edge's access step: raw request bytes in, one `http.refused` or one `http.received` event out. It decides
framing, the clock, the token and the origin in today's order with today's answers, and fails closed. Pure: the clock
and the stores come in through the configuration and the frame, no I/O, no allocation, no recursion, no VLA, no
writable static data. It never writes an answer: the step `http.route` answers from the event.

Contract: `plan/wave5/host.md` section 4.5 (whole), the `lib/edge/access` row of section 2, D11, D25, D28, D37, 3.1,
3.4, 3.7, 1.1 and 8; rulings U1 to U4, T1 and Z1 of `plan/wave5/rulings.md`. `access.h` is the section's block byte for
byte.

Dependencies: `lib/fmt/httpsrv` (framing), `lib/fmt/httproute` (origin, endpoint match, verb), `lib/edge/tokencheck`
(the token), `lib/fmt/claims` (the unchecked claim of log mode), `lib/view/caller` (`caller_admit`, which decides what
a forged token is), and the catalogs `lib/mod/http`, `lib/mod/endpoints`, `lib/mod/signin`.

Parts: `src/access_frame.c` (arguments, work memory, framing), `src/access_decide.c` (clock, token, origin, endpoint,
claim), `src/access_write.c` (the two events and the failure event).

## `edge_access_frame(config, frame, conn, out)`

The first row that holds decides. "Written" is the event left in `out->event[0 .. out->len)`.

| # | Condition | Result | Reason | Status | Written |
|---|---|---|---|---|---|
| 0a | `out` or `out->event` NULL | `EDGE_REFUSED` | | | nothing; the frame is wiped when it can be |
| 0b | `config` NULL; `frame` or `frame->bytes` NULL; `frame->capacity` 0; `frame->len > frame->capacity`; `out->capacity` below 38,959 | `EDGE_REFUSED` | 1 frame | 500 | the failure event (below) |
| 1 | `httpsrv_parse` (body limit 61,440) needs more bytes, `len < capacity` and not `peer_done` | `EDGE_NEED_MORE` | | | nothing (`out->len` 0); the frame is left as it was |
| 2a | `httpsrv_parse` refuses the bytes | `EDGE_REFUSED` | 1 frame | 400, 411, 413, 431, 501, 505 as `httpsrv_status_of` maps it; 500 for any other | `http.refused`, block zero |
| 2b | more bytes needed and `len == capacity` | `EDGE_REFUSED` | 1 frame | 413 | `http.refused`, block zero |
| 2c | more bytes needed and `peer_done` | `EDGE_REFUSED` | 1 frame | 400 | `http.refused`, block zero |
| 2d | whole request, `MCP-Protocol-Version` + `Mcp-Method` + `Mcp-Name` values above 3,328 bytes | `EDGE_REFUSED` | 1 frame | 431 | `http.refused`, block zero |
| 3 | `frame->now_known` false | `EDGE_REFUSED` | 2 unsynced | 503 | `http.refused`, block with `present` and `mode`, not checked |
| 4 | enforce mode, a token checked, `caller_admit` says forged (classes forged and stale) | `EDGE_REFUSED` | 3 forged | 403 | `http.refused` with the block, the path, the kid |
| 5 | `Origin` present and not byte-equal to one of `origins[0 .. origin_count)` (a count above 8 refuses every origin) | `EDGE_REFUSED` | 4 origin | 403 | `http.refused` with the block, the kid |
| 6 | the `endpoints` reader is NULL or returns NULL, a row is damaged, no accepted row holds the path, or the row lacks the verb | `EDGE_REFUSED` | 5 endpoint | 0 (`http.route` answers 404, or 405 with `Allow`) | `http.refused` with the block, the path (256 bytes at most), the kid, the verb |
| 7 | otherwise | `EDGE_RECEIVED` | | | `http.received` with the block, path, kid, email or claim, the three MCP values, body |

The token (`Cf-Access-Jwt-Assertion`) is checked from row 3 on whenever the header is present, in both modes, with
`edgetoken_run(input, scratch, EDGETOKEN_SCRATCH_BYTES, result)`: the keys come from `config->keys`, the issuer and
audience from the configuration, the clock from `frame->now_utc`. A NULL keys reader or NULL records is verdict 1
(today: 9); both are uncheckable and answer the same. Without the header nothing is checked and the block says
`present` 0.

The block (`caller_check`, 24 bytes): `present`, `checked` (1 when the check ran), `verdict`, `verdict_class`, `mode`
(2 when `config->mode` is 2, else 1: any other value is enforce), `identity` (on verdict 0 only: 1 email, 2 the reader
when the token's client id is byte-equal to `config->reader_client_id`, 3 any other service), `times` and `exp_utc`,
`nbf_utc` (each only when its bit is set). A framing refusal (rows 2a to 2d) has a zero block.

Parts: `kid` when the check read a well-formed kid (128 bytes at most); `email` on verdict 0 with identity 1 (254 at
most); `claim` only in log mode on a verdict other than 0: the unchecked `email` member of the payload, as today's log
mode takes it (255 at most, empty when absent). An email and a claim never share an event.

## Which MCP headers were present (ruling Z1)

`http.received.headers` (byte 47) has bit 1 (`HTTP_HEADER_VERSION`) set exactly when an `MCP-Protocol-Version` line
was present, bit 2 (`HTTP_HEADER_METHOD`) an `Mcp-Method` line, bit 4 (`HTTP_HEADER_NAME`) an `Mcp-Name` line, whatever
the value's length: present is what `httpsrv_header` decides (the name in any case, the first of repeated lines, a
value of blanks trimmed to empty), the same view today's `route.c` hands to `mcp_handle`. The value is the part, 0
bytes for an empty one. A clear bit always has a part of 0 bytes; the edge never writes a part without its bit. Other
headers (`Mcp-Session-Id`, `X-Mcp-Name`) set no bit. So an empty `MCP-Protocol-Version` stays a modern request whose
version is not served, and an empty `Mcp-Method` or `Mcp-Name` stays present and differs from the body, as today.

## Layout written

`http.received` (56 bytes) then, in this order, `path`, `kid`, `email`, `claim`, `version`, `method`, `name`, `body`,
each `*_bytes` long, no padding; `headers` as above. `http.refused` (48 bytes) then `path` (reason 5 only) and `kid`. `head_bytes` counts
the bytes up to and including the first empty line (all bytes read when there is none), `body_bytes` the rest of the
request (of all bytes read for a framing refusal). The fixed part is written last, after the tail and the wipe of the
work memory, so a reader never sees a half-written block.

Failure event: when the work memory is too small, an argument is bad, or the event would not fit `out->capacity`, the
edge writes `http.refused` with a zero block, `conn`, reason 1, status 500 (`out->len` 48), or nothing (`out->len` 0)
when `out->capacity` is below 48. A failure never reads as a pass.

## Memory

`out->event` is also the work memory: the edge needs `out->capacity` of at least 38,959 bytes (`EDGE_MEMORY_BYTES`:
768 bytes of tail room, 15 for alignment, 544 for the check's result, 37,376 of token scratch, 256 for the claim). The
largest event is 65,462 bytes (56 + 256 + 128 + 254 + 3,328 + 61,440); an event that does not fit `out->capacity` is
the failure event. The work memory beyond the event is zeroed before return. The stack stays under 512 bytes per frame.

On every return but `EDGE_NEED_MORE` the frame's `bytes[0 .. min(len, capacity))` are zeroed (the token never
outlives the call); on `EDGE_NEED_MORE` the frame is untouched so the driver can read more into it.

## Differences from today's server

Exactly the two of host.md 1.1 that the edge can produce, and no others:

1. A decoded body above 61,440 bytes is 413 (today 65,536).
2. The three MCP header values above 3,328 bytes together are 431; the 8,192-byte head limit still applies. The query
   string is not stored and counts for nothing.

Differences 3 (a `tools/call` id above 256 bytes), 4 (100 s without a reply) and 5 (four requests at once) lie past
the edge. Both 413 and 431 here are framing statuses and so come before 503 and 403, as every framing status does.

The comparison with today's path (a transcription of `serve.c`, `app_check_caller` and `route_request` over the real
`httpsrv_parse`, `tokencheck_run`, `claims_string` and `route_write`) ran 1,744 requests in release and san: equal
everywhere but those two differences (60 requests) and two noted equivalences (97 requests: verdict 1 for 9 above,
and an empty `email` claim in log mode, which today keeps as an empty email the caller step refuses and the edge
stores as no claim). `tests/edgekit_table.c` pins its result as data; `access_table_test` checks every refusal
status and answer byte for byte.

T545b extended it (ruling Z1) by 720 requests: `MCP-Protocol-Version` absent, empty, served modern or served legacy;
`Mcp-Method` and `Mcp-Name` absent, empty or matching the body; five bodies (`ping` with and without `_meta`,
`tools/list`, `tools/call` with and without `_meta`); no token and a passing one; both modes. Today's answer
(`route_request` over `httpsrv_parse`) is compared byte for byte with the answer of `mcpwrap_route` given an MCP input
rebuilt from the edge's `http.received` alone (a header present exactly when its bit is set) and written in today's
response form. 720 equal, 480 of them with an empty line, in release and san. The same input rebuilt from the lengths
alone, as the edge wrote before T545b, differs on 276, every one with an empty line. The harness reads
`systems/club`, which `lib` may not depend on, so it is kept outside the tree.

## What the calling driver guarantees

- It never calls the edge between a TLS connect and its close: `rs256_verify` installs mbedTLS's global allocator
  hook, so the check must not overlap any HTTPS exchange (D13: one thread, the edge runs only in its own turn).
- `frame->bytes` and `out->event` do not overlap; `out->event` is not read by anyone during the call.
- `frame->now_known` is false whenever the wall clock is not synchronised; `now_utc` is whole seconds.
- `frame->capacity` is the read buffer's size (today 81,920): `len == capacity` with an incomplete request is 413.
- The keys and endpoints readers return the current fold of `signin.keys` and the endpoint rows, or NULL.

## Tests

`access_table_test` (pinned outcomes of 1,724 requests, answers byte for byte, and for every received one the
`headers` bits against the lines the request has), `access_order_test`, `access_caller_test`, `access_closed_test`
(memory bounds, bad arguments, no unearned pass), `access_store_test` (damaged rows, keys, origins, modes,
configuration), `access_layout_test` (offsets of every field and part), `access_headers_test` (the eight combinations
of the three MCP lines, each with an empty and a non-empty value; blanks, name case, repeated lines, look-alike
names). Fuzz: `access_request_fuzz` (request bytes against fixed stores, with empty MCP lines put before the fuzzed
bytes on request) and `access_store_fuzz` (arbitrary bytes and extreme counts in the key records and endpoint rows
against fixed requests). Both check the event against the catalog (`evcat`), the frame wipe, no secret in the event,
and that no pass is unearned; the request fuzz also checks that no part is written without its bit and that every
empty line it put is recorded as present and empty.
