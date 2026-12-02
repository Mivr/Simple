# httproute: the HTTP route rules over an endpoint table

The rules that decide what an HTTP request gets before any module reads its body: is its `Origin` allowed, which
row of the endpoint table serves its path and does that row take its method, and the exact bytes of every answer:
the bare ones and the one with a JSON body. Pure: no allocation, no I/O, no writable static data, no call into another module but
`lib/fmt/httpsrv`'s response writer.

Contract: `plan/wave5/host.md` section 4.5 (the header, byte for byte), the `lib/fmt/httproute` row of section 2.3,
D28, D33, 1.1 and ruling P (Q6). Used by the edge (`lib/edge/access`, to decide whether a body is stored) and by
`http.route` and `mcpserve.serve` (to answer); all build the table with `endpoints_route_table` and match with
`httproute_match`, so they cannot disagree.

**This is a copy** of the rules of `systems/club/root/route` (D28: the old code is copied, never edited) with the
constant path `/mcp` and the constant method `POST` replaced by table rows. With the one row `{"/mcp", POST}` and
today's origin list it equals the old module byte for byte, decision for decision, and must stay so until the old
module is deleted.

## Interface

| Declaration | What it does |
|---|---|
| `HTTPROUTE_ROWS_MAX` 8, `HTTPROUTE_ORIGINS_MAX` 8, `HTTPROUTE_PATH_MAX` 64 | The caps: D33's 8 endpoint rows, today's 8 `--origin` values, the 64-byte row path of 3.4. Above each the library fails closed (see "Caps") |
| `httproute_verb_of(method)` | The code of a method token: `POST` 1, `GET` 2, `HEAD` 3, `PUT` 4, `DELETE` 5, `OPTIONS` 6, `PATCH` 7, anything else 8 (`HTTPROUTE_OTHER`). Case-sensitive, as `httpsrv` reads the method: `post` is 8. An empty or unreadable span is 8 |
| `httproute_origin(origins, count, origin)` | True when `origin` is absent (`{NULL, 0}`, what `httpsrv_header` gives) or equals one of `origins[0..count)` byte for byte. An empty value, `null`, a prefix, a port, other case are not allowed. `origins` NULL with `count` > 0, or `count` above `HTTPROUTE_ORIGINS_MAX`, refuses every origin, an absent one too |
| `httproute_match(table, path, verb, row)` | The first row whose path equals `path` byte for byte: `HTTPROUTE_SERVE` when the row's `verbs` has the bit `1 << (verb - 1)`, else `HTTPROUTE_NO_VERB`; no such row is `HTTPROUTE_NO_PATH`. `*row` (when `row` is not NULL) is the row's index, or `UINT16_MAX` on `NO_PATH`. A table of more than `HTTPROUTE_ROWS_MAX` rows holds no path; a row whose path is longer than `HTTPROUTE_PATH_MAX` holds none |
| `httproute_write_bare(status, allow_verbs, answer)` | Appends a bare answer: status line, `Allow` when `allow_verbs` names a method, `Content-Length: 0`, `Connection: close`, the empty line. False, with `answer` as it was, when the status cannot be written (outside 200 to 599, 204, 304) or the bytes do not fit |
| `httproute_write_json(status, body, answer)` | Appends an answer with a body: status line, `Content-Type: application/json`, `Content-Length: <body.len>`, `Connection: close`, the empty line, the body byte for byte (an empty body included). False, with `answer` as it was, on the same statuses, when `body` is unreadable (`{NULL, n}` with n > 0) or the bytes do not fit |

The caller passes `httpsrv`'s `path` (the target up to the first `?`): the query string counts for nothing and is not
stored (J18), as the old module never read it. The method token is the request line up to its first space;
`httpsrv_req_t` keeps only its own coarser method enum, so the edge takes the token from the frame once
`httpsrv_parse` returned `HTTPSRV_DONE`: `(core_str_t){frame, req.target.ptr - frame - 1}`, since `httpsrv` reads the
request line from the frame's first byte as a non-empty token, one space, the target. Its code is
`httproute_verb_of` of that span.

Code 8 (`HTTPROUTE_OTHER`) is intended: it is the recorded code of any method outside the seven, so such a method on a
known path is `NO_VERB` (405) and on an unknown path `NO_PATH` (404). Its bit names no method: `httproute_match` never
serves code 8 (nor 0 or any code above 8), and `Allow` never lists it.

## The rules in order

The first rule that applies wins. Rules 1 to 3 are the callers' (`app/src/serve.c` today, the edge and `http.route`
in the target); this library gives their bytes.

| # | Rule | Status | Answer bytes |
|---|---|---|---|
| 1 | `httpsrv_parse` refuses the request | `httpsrv_status_of`: 400, 411, 413, 431, 501, 505 | `HTTP/1.1 400 Bad Request\r\nContent-Length: 0\r\nConnection: close\r\n\r\n` (and so on) |
| 2 | the wall clock cannot be read | 503 | `HTTP/1.1 503 Service Unavailable\r\nContent-Length: 0\r\nConnection: close\r\n\r\n` |
| 3 | a forged token in enforce mode | 403 | `HTTP/1.1 403 Forbidden\r\nContent-Length: 0\r\nConnection: close\r\n\r\n` |
| 4 | `httproute_origin` is false | 403 | as rule 3 |
| 5 | `httproute_match` is `NO_PATH` | 404 | `HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n` |
| 6 | `httproute_match` is `NO_VERB` | 405 | `HTTP/1.1 405 Method Not Allowed\r\nAllow: POST\r\nContent-Length: 0\r\nConnection: close\r\n\r\n` for `/mcp` |
| 7 | `HTTPROUTE_SERVE` | the row's module answers | `httproute_write_json` for an answer with a body, else `httproute_write_bare(status, 0, ...)` |

A failure anywhere is today's bare 500 (`HTTP/1.1 500 Internal Server Error\r\n...`), and an MCP answer without a body
is the bare 202 (`HTTP/1.1 202 Accepted\r\n...`); both are `httproute_write_bare(status, 0, answer)`.

`Allow` lists the methods of the matched row's `verbs` in code order, joined by `, `: `POST, GET, HEAD, PUT, DELETE,
OPTIONS, PATCH` at most (43 bytes). The bit of code 8 (`OTHER`) names no method: it is never listed and never matches.

## The answer with a JSON body

`httproute_write_json` is `httpsrv_write_response(answer, status, &(httpsrv_hdr_t){Content-Type, application/json}, 1,
body, false)`, the call today's `route_write` makes for a reply built by `route.c`'s `with_header` (an `mcp_out_t`
with `has_body`), so the bytes are today's. MCP answers with a body at 200, 400, 404 and 500. In full, for the body
`{"jsonrpc":"2.0","id":7,"result":{}}` (36 bytes), 126 bytes:

```
HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: 36\r\nConnection: close\r\n\r\n{"jsonrpc":"2.0","id":7,"result":{}}
```

An empty body is `...Content-Length: 0\r\nConnection: close\r\n\r\n` and nothing after. The head is at most 123 bytes
for a body of up to 131,072 bytes (6 length digits, the longest reason), so `mcpserve`'s 131,328-byte `answer` holds
its largest body (2.7); today's `tools/list` head is 93 bytes.

All or nothing, as `httpsrv_write_response` is: when the bytes do not fit (a buffer of `cap` bytes holds `cap - 1`),
the content and length of `answer` are as they were and the result is false. `core_buf`'s overflow flag is sticky and
stays set after such a failure, so a caller re-initialises the buffer before it writes the fallback 500, as today's
`serve.c` does.

## Caps

| Cap | At the cap | Above it |
|---|---|---|
| `HTTPROUTE_ROWS_MAX` 8 | rows 0 to 7 are read | `count` above 8: the table holds no path, every request is `NO_PATH` (404) with `*row` `UINT16_MAX`; no row is read |
| `HTTPROUTE_PATH_MAX` 64 | a 64-byte row path is matched | that row holds no path (its bytes are never read); the other rows still match |
| `HTTPROUTE_ORIGINS_MAX` 8 | origins 0 to 7 are read | `count` above 8: every origin is refused (403), an absent one too, as for `origins` NULL with a count; none is read |

The counts come from state; `endpoints.table` and `endpoints_route_table` never build such a table and the edge's
`EDGE_ORIGINS` is the same 8, so only a broken caller reaches these cases. Within the caps nothing changed: the
nineteen twins and the comparison with the old module hold as before.

## The table form, a worked example

```c
static const httproute_row rows[] = {
    {{"/mcp", 4}, 1 << (HTTPROUTE_POST - 1), 1, {0}},
    {{"/status", 7}, 1 << (HTTPROUTE_GET - 1) | 1 << (HTTPROUTE_HEAD - 1), 1, {0}},
};
static const httproute_table table = {rows, 2, {0}};
```

| Request | `httproute_match` | `row` | Answer |
|---|---|---|---|
| `POST /mcp` | `SERVE` | 0 | row 0's module |
| `GET /status?full=1` (path `/status`) | `SERVE` | 1 | row 1's module |
| `DELETE /status` | `NO_VERB` | 1 | `HTTP/1.1 405 Method Not Allowed\r\nAllow: GET, HEAD\r\nContent-Length: 0\r\nConnection: close\r\n\r\n` |
| `GET /mcp` | `NO_VERB` | 0 | 405 with `Allow: POST` |
| `POST /other` | `NO_PATH` | `UINT16_MAX` | 404 |

## Limits and failure cases

- Every comparison is by length and `memcmp` over the given span: no terminator is read, no byte past a span. A span
  with a NULL pointer and a length is unreadable: it matches nothing and is never allowed.
- A row whose path is empty or unreadable holds no path. Two rows holding one path: the first wins (the endpoint
  table refuses the second, `NAME_TAKEN`).
- The caps above bound every read: at most 8 rows, 8 origins and 64 path bytes per row. Method codes 1 to 7 are
  matched, 8 and every other value never served. `rows` NULL with any `count` holds no path; only `rows[0..count)` and
  `origins[0..count)` are read, and only within the caps.
- `Allow` is built in 64 bytes of stack; the answer goes through `httpsrv_write_response` with `keep_alive` false, so
  the header order, the reason texts and the line ends are `httpsrv`'s, the same writer the old module used.

## Proof

- `httproute_twin_test`: the nineteen tests of the old `route_test`, one twin each, answer bytes pinned. The old
  tests that ran `mcp_handle` are twinned as far as this library goes: the request is served by the `/mcp` row and
  left to the module; the body bytes belong to `mcpserve` and `mcpwrap`.
- `httproute_match_test`: rows, paths byte for byte, method codes, the row index, odd tables, the example above.
- `httproute_verb_origin_test`: every method token and origin case above, spans without terminators.
- `httproute_write_test`: the bytes of every status today's code writes, `Allow` in code order, appending,
  all-or-nothing on a short buffer, refused statuses.
- `httproute_json_test`: the JSON answers of 200, 400, 404 and 500 pinned byte for byte, an empty body, every byte
  value, a buffer one byte short, exact and empty, the largest body (131,072) in the largest answer (131,328), today's
  93-byte `tools/list` head, appending, refused statuses, an unreadable body.
- `httproute_cap_test`: each cap at the cap (passes) and one past it (refuses), counts far above (255, 65,535), NULL
  arrays and a row path of `SIZE_MAX` bytes that is never read, and the 404 and 403 they give.
- `httproute_order_test`: the method token read from the frame up to the target, code 8 from the frame, 405 and 404
  for code 8, origin before path before method.
- `httproute_fuzz`: origin, match and both writers on any bytes, against a brute-force model with the caps (up to 10
  rows and origins, counts far past the cap, paths past 64 bytes), the JSON answer checked whole and at one byte short
  and exactly enough, with the edge cases as seeds.
- The comparison with the old module is not committed (no library depends on `systems`): it linked both and compared
  163,200 generated requests (17 method tokens, 16 paths, 5 query strings, 15 `Origin` header forms including absent
  and repeated, 4 origin lists, with and without a body) and the 1,009 statuses and parse codes of the writers, with
  zero differences in release and san; a planted row and a planted origin list were each caught (T535 report). T535b
  linked today's `route_write` the same way and compared 467,589 answers with `httproute_write_json`, zero
  differences in release and san: every body length from 0 to 131,072 at 200, 400, 404 and 500 over bytes of every
  value, with buffers one byte short and exactly large enough; every status from 0 to 65,535 with five bodies; and
  14 answers `route_request` made with `mcp_handle` (200, 400, 404 and 500 with bodies, 202, 404, 405 bare). A
  difference planted at one body length was caught.

## Layout

- `httproute.h`: the interface. `src/httproute_verb.c`: method names and codes, the span comparison.
  `src/httproute_match.c`: origin and match. `src/httproute_write.c`: the bare answers and the JSON answer. `tests/routekit.*`: the test
  kit.

## Departures from the old code

- `route_request` answered 500 when the origin list had a NULL array with a count; `httproute_origin` refuses every
  origin then, so the caller answers 403. No configuration the old code accepted reaches this case.
- `route_parse_error` mapped `NEED_MORE` and `DONE` to 500; here the caller does (`httpsrv_status_of` is 0 for them and
  `httproute_write_bare(0, ...)` is false).
- The old module also called `mcp_handle`; that is `mcpserve` and `mcpwrap` now. The answer with its body is written
  here, by `httproute_write_json`, with today's bytes.
- Above the caps the library refuses where the old module, which had one constant path, could not be asked.
