# httpsrv: HTTP/1.1 server-side codec

Parses one request from an accumulating byte buffer and writes one response. Pure: no allocation, no globals, no
I/O, no state between calls. Generic: it knows nothing about MCP, routing, origins or sockets. Depends only on
`//lib/base/core` (the existing `httpdef`, `httphdr` and `httpchunk` are a streaming response parser with its own
line buffer and are not used).

## Use

The caller owns the connection. It appends every byte it receives to one buffer and calls `httpsrv_parse` on the
whole buffer after every read. On `HTTPSRV_DONE` it answers with `httpsrv_write_response`, drops the first
`consumed` bytes (pipelined bytes after them belong to the next request) and parses again.

Every `core_str_t` in a parsed request (target, path, header names and values, body) is a view into `buf`, valid
while those bytes are neither changed nor moved. Header names are as sent; values are trimmed of SP and HTAB.
`httpsrv_header` finds the first header with a name equal ASCII case-insensitively. `httpsrv_req_t` is about 1.6
KiB: keep it out of small stack frames.

## Grammar (RFC 9112, strictly)

- Request line: `method SP request-target SP HTTP/d.d CRLF`, single spaces. The method is a token
  (case-sensitive: `GET`, `POST`, `DELETE`, `OPTIONS`, `HEAD`, anything else is `HTTPSRV_OTHER`). The target is
  one or more bytes of `A-Z a-z 0-9 - . _ ~ : / ? [ ] @ ! $ & ' ( ) * + , ; = %` (no `#`, no byte >= 0x80).
  `path` is the target up to the first `?`. Empty lines before the request line are rejected.
- Every line ends in CRLF. A bare LF, a CR elsewhere, NUL or any control byte other than HTAB is 400.
- Header line: `token ":" OWS value OWS`. A line starting with SP or HTAB (obsolete folding) and whitespace
  before the colon are 400. Values may hold bytes >= 0x80.
- `Host`: exactly one for HTTP/1.1, at most one for HTTP/1.0, value bytes from the URI host and port alphabet.
- `Content-Length`: digits only, up to 2^64-1. Repeats must hold the same number (`3` and `003` agree).
- `Transfer-Encoding`: a comma list over all its lines; the only coding is `chunked`, exactly once.
- Chunked body: `hex-size [BWS ";" text] CRLF data CRLF`, ending with size 0, trailer lines (checked as header
  lines, then skipped) and an empty line. Leading zeros are allowed; a size above 2^64-1 is 400.
- A body is allowed on any method. Without framing the body is empty.

## Limits

| What | Limit | Over the limit |
|---|---|---|
| head: request line through the blank line's CRLF | `HTTPSRV_MAX_HEAD` (8192) bytes | 431 |
| header lines | `HTTPSRV_MAX_HEADERS` (48) | 431 |
| decoded body | `max_body` bytes | 413 |
| chunk framing: size lines, extensions, CRLFs after data, last chunk, trailers | `HTTPSRV_MAX_HEAD` bytes | 413 |

## Results

| Result | Status | When |
|---|---|---|
| `HTTPSRV_NEED_MORE` | - | the bytes so far are a valid prefix of a request |
| `HTTPSRV_DONE` | - | a whole request; `*req` is filled and `*consumed` bytes belong to it |
| `HTTPSRV_BAD_REQUEST` | 400 | the grammar above is broken; both `Content-Length` and `Transfer-Encoding`; `Transfer-Encoding` in HTTP/1.0; NULL `req` or `consumed`, or NULL `buf` with `len > 0` |
| `HTTPSRV_LENGTH_REQUIRED` | 411 | a `POST` with neither `Content-Length` nor `Transfer-Encoding` |
| `HTTPSRV_BODY_TOO_LARGE` | 413 | `Content-Length` or the chunks so far exceed `max_body`; chunk framing over its limit |
| `HTTPSRV_HEAD_TOO_LARGE` | 431 | the head cannot end within `HTTPSRV_MAX_HEAD` bytes; a 49th header line |
| `HTTPSRV_NOT_IMPLEMENTED` | 501 | a transfer coding other than `chunked` |
| `HTTPSRV_VERSION` | 505 | a well-formed version other than HTTP/1.0 and HTTP/1.1 |

`httpsrv_status_of` maps each error to its status and returns 0 for `NEED_MORE` and `DONE`.

Order and precedence. Lines are checked in order and the first broken line decides (within a line, its syntax
before the header count). Errors are reported as soon as the bytes present prove them, so a prefix of a request
returns `NEED_MORE` or the same result as the whole, and an error never turns into another result with more bytes.
After the blank line, in this order: missing `Host` (400), both length headers or a coding in HTTP/1.0 (400), an
unknown coding (501), `chunked` not exactly once (400), 411, `Content-Length` over `max_body` (413).

Outputs. `*consumed` is 0 on every result but `DONE`. `*req` is cleared on entry; on a result other than `DONE` it
holds a partial parse and must not be used. Only `DONE` writes into `buf`: a chunked body is decoded in place at
the start of the body region, so after `DONE` the bytes inside `[0, consumed)` past the head may differ from what
was received; parsing those same bytes again is not meaningful. `keep_alive` is false when `Connection` lists
`close`; otherwise true for HTTP/1.1, and for HTTP/1.0 only when `Connection` lists `keep-alive` (options are
matched case-insensitively over every `Connection` line).

Cost. One call reads each byte of `buf[0, consumed)` a bounded number of times: O(len). A caller that parses after
every read therefore pays O(len^2) for a request delivered one byte at a time; the head and framing limits and
`max_body` bound `len`.

## Response writer

`httpsrv_write_response` appends `HTTP/1.1 <status> <reason>`, the given headers in order as `Name: value`,
`Content-Length: <body.len>`, `Connection: keep-alive` or `Connection: close`, an empty line and the body, every
line ending in CRLF. Reasons are the RFC 9110 phrases of the common codes (`413 Content Too Large`); any other code
gets an empty reason (`HTTP/1.1 299 `).

Refused (false, `out` untouched): NULL `out`; a status outside 200..599, or 204 or 304 (they cannot carry the
`Content-Length` this writer always sends); NULL `hdrs` with `n_hdrs > 0`; a NULL pointer with a length; an empty
or non-token header name; a value with a control byte other than HTAB or with leading or trailing SP/HTAB; a header
named `Content-Length`, `Connection` or `Transfer-Encoding` (the writer owns them). When the response does not fit,
it returns false with the overflow flag set and the content cut back to its length before the call; an already
overflowed `out` is also false. A response to `HEAD` (no body but the body's length) cannot be expressed.

## Layout

- `httpsrv.h`: the public interface.
- `src/lex.c`: byte classes, lines, views, list elements. `src/head.c`: request line and header lines.
  `src/body.c`: framing checks, `Content-Length` and chunked bodies. `src/httpsrv.c`: the entry points.
  `src/write.c`: the response writer. `src/internal.h`: the shared parse state.
- `tests/`: `request_test` (valid requests, views, lookup), `errors_test` (every result, smuggling cases),
  `limits_test` (every limit at its boundary), `stream_test` (byte-by-byte feeding, pipelining), `write_test`
  (byte-exact output, overflow, refusals), `parse_fuzz` (libFuzzer: no crash, `consumed <= len`, every view inside
  the buffer, body within `max_body`, the buffer untouched unless `DONE`).
