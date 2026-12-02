# httproute: the HTTP route rules over an endpoint table

The rules that decide what an HTTP request gets before any module reads its body: is its `Origin` allowed, which
row of the endpoint table serves its path and does that row take its method, and the exact bytes of every answer
that has no body. Pure: no allocation, no I/O, no writable static data, no call into another module but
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
| `httproute_verb_of(method)` | The code of a method token: `POST` 1, `GET` 2, `HEAD` 3, `PUT` 4, `DELETE` 5, `OPTIONS` 6, `PATCH` 7, anything else 8 (`HTTPROUTE_OTHER`). Case-sensitive, as `httpsrv` reads the method: `post` is 8. An empty or unreadable span is 8 |
| `httproute_origin(origins, count, origin)` | True when `origin` is absent (`{NULL, 0}`, what `httpsrv_header` gives) or equals one of `origins[0..count)` byte for byte. An empty value, `null`, a prefix, a port, other case are not allowed. `origins` NULL with `count` > 0 refuses every origin |
| `httproute_match(table, path, verb, row)` | The first row whose path equals `path` byte for byte: `HTTPROUTE_SERVE` when the row's `verbs` has the bit `1 << (verb - 1)`, else `HTTPROUTE_NO_VERB`; no such row is `HTTPROUTE_NO_PATH`. `*row` (when `row` is not NULL) is the row's index, or `UINT16_MAX` on `NO_PATH` |
| `httproute_write_bare(status, allow_verbs, answer)` | Appends a bare answer: status line, `Allow` when `allow_verbs` names a method, `Content-Length: 0`, `Connection: close`, the empty line. False, with `answer` as it was, when the status cannot be written (outside 200 to 599, 204, 304) or the bytes do not fit |

The caller passes `httpsrv`'s `path` (the target up to the first `?`): the query string counts for nothing and is not
stored (J18), as the old module never read it. The method token is the request line up to its first space;
`httpsrv_req_t` keeps only its own coarser method enum, so the edge takes the token from the frame.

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
| 7 | `HTTPROUTE_SERVE` | the row's module answers | the head and body the module writes |

A failure anywhere is today's bare 500 (`HTTP/1.1 500 Internal Server Error\r\n...`), and an MCP answer without a body
is the bare 202 (`HTTP/1.1 202 Accepted\r\n...`); both are `httproute_write_bare(status, 0, answer)`.

`Allow` lists the methods of the matched row's `verbs` in code order, joined by `, `: `POST, GET, HEAD, PUT, DELETE,
OPTIONS, PATCH` at most (43 bytes). The bit of code 8 (`OTHER`) names no method: it is never listed and never matches.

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
- The header gives no cap but the types: at most 65,535 rows (`count` is `uint16_t`, so `UINT16_MAX` is never a row
  index), at most 255 origins, method codes 1 to 7 matched, 8 and every other value never served. `rows` NULL with any
  `count` holds no path; only `rows[0..count)` and `origins[0..count)` are read.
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
- `httproute_fuzz`: origin, match and the writer on any bytes, against a brute-force model, with the edge cases as
  seeds.
- The comparison with the old module is not committed (no library depends on `systems`): it linked both and compared
  163,200 generated requests (17 method tokens, 16 paths, 5 query strings, 15 `Origin` header forms including absent
  and repeated, 4 origin lists, with and without a body) and the 1,009 statuses and parse codes of the writers, with
  zero differences in release and san; a planted row and a planted origin list were each caught (T535 report).

## Layout

- `httproute.h`: the interface. `src/httproute_verb.c`: method names and codes, the span comparison.
  `src/httproute_match.c`: origin and match. `src/httproute_write.c`: the bare answers. `tests/routekit.*`: the test
  kit.

## Departures from the old code

- `route_request` answered 500 when the origin list had a NULL array with a count; `httproute_origin` refuses every
  origin then, so the caller answers 403. No configuration the old code accepted reaches this case.
- `route_parse_error` mapped `NEED_MORE` and `DONE` to 500; here the caller does (`httpsrv_status_of` is 0 for them and
  `httproute_write_bare(0, ...)` is false).
- The old module also called `mcp_handle` and wrote the answer with its body; that is `mcpserve` and `mcpwrap` now.
  The fixed header declares no writer for the head of a body answer, so none is here.
