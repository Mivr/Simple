# httpsx: one blocking HTTPS request and its answer

`httpsx_exchange(x, rq, deadline_ms, body, cap, rs)` opens a TLS connection to `rq->host` on port 443, sends one
HTTP/1.1 request with `Connection: close`, reads the whole answer into `body`, closes the connection and returns.
It is the HTTPS port of `plan/wave2/platform.md` section 5.3, for a single-threaded server that does one exchange
at a time and must never wait longer than it was told.

Composed from `lib/io/posix_net` (TCP with deadlines), `lib/io/tls_stream` (TLS 1.2/1.3 client, mbedTLS, memory
from an arena), `lib/io/cabundle` (the vendored Mozilla roots), `lib/fmt/httpresp` (the answer parser) and
`lib/fmt/url` (`http_host_valid`). No allocation, no mutable globals of its own, no comments, no macros.

## Wiring it up (the calls, in order)

```c
static posix_clock_t clock;
static httpsx_t https;
static unsigned char heap[HTTPSX_HEAP_BYTES];
static char out[HTTPSX_OUT_BYTES];
static char in[HTTPSX_IN_BYTES];

posix_clock_init_real(&clock);
httpsx_config_t c = {0};
c.net = &pnet_sys_libc;               c.net_ctx = NULL;
c.clock = posix_clock_port(&clock);   c.wall = posix_wall_port(&clock);
c.ca_pem.ptr = NULL;                  c.ca_pem.len = 0;
c.user_agent = core_str_from_cstr("simple-club/0.2");
c.heap = heap;  c.heap_size = sizeof heap;
c.out = out;    c.out_cap = sizeof out;
c.in = in;      c.in_cap = sizeof in;
if (!httpsx_init(&https, &c)) { ... configuration error ... }

httpsx_request_t rq = {method, host, path, content_type, authorization, body};
httpsx_response_t rs;
httpsx_rc_t rc = httpsx_exchange(&https, &rq, now_ms + budget_ms, body_buf, sizeof body_buf, &rs);
```

`deadline_ms` is absolute on `c.clock`, so the caller must compute it from the same clock instance it hands in
(`clubd`: the `posix_clock_t` behind the app's `mono` port). `clubd`'s shim copies the six slices of
`club_request_t` into `httpsx_request_t` (same order), calls `httpsx_exchange` and maps the result.

## Memory

| Piece | Who holds it | Bytes |
|---|---|---|
| `httpsx_t` (TLS object, TCP state, answer parser, address table) | caller, static | `HTTPSX_STATE_BYTES` = 15,360 |
| TLS arena for the vendored bundle | caller, static | `HTTPSX_HEAP_BYTES` = 786,448 |
| request head buffer | caller, static | `HTTPSX_OUT_BYTES` = 16,384 (recommended) |
| read buffer | caller, static | `HTTPSX_IN_BYTES` = 16,384 (recommended; at least `HTTPSX_IN_MIN` = 512) |
| **total for one `httpsx_t`** | | **834,576 (815 KiB)** |
| answer body | caller, per call | `cap` (the app uses 1 MiB) |

The arena must hold `TLS_STREAM_HEAP_BYTES(ca_pem.len)` (the size `tls_stream` documents for a bundle of that many
bytes, NUL included); `httpsx_init` refuses less. `HTTPSX_HEAP_BYTES` is that size for the largest bundle the
`cabundle` target accepts (229,376 bytes plus the NUL), so the default bundle always fits. A smaller private
bundle needs `TLS_STREAM_HEAP_BYTES(len)` only.

## Configuration (`httpsx_init`)

Refused (false, and every later exchange is `HTTPSX_E_REQUEST`): `x` or `cfg` NULL; `net` NULL or any of its nine
functions NULL; a clock or wall port without its function; `ca_pem` given without a trailing NUL; `user_agent` empty,
longer than `HTTPSX_PRODUCT_MAX` (128) or not a plain field value (below); `heap` NULL or too small for the bundle;
`out` NULL or `out_cap` 0; `in` NULL or `in_cap` below 512.

- `net`: the OS seam of `posix_net` (`&pnet_sys_libc` in production, a scripted table in tests). Its `now_ms` is
  never called: every deadline is read from `clock`.
- `wall`: UTC for certificate validity; unsynced or before 1970 means "unknown", and then every certificate is
  refused (`tls_stream` fails closed).
- `ca_pem`: `{NULL, 0}` trusts the vendored bundle; anything else replaces it entirely.

## The request

Checked before anything touches the network (else `HTTPSX_E_REQUEST`, nothing sent, no lookup):

- `method`: 1 to 16 upper-case letters, and not `HEAD` (its answer announces a body it does not send).
- `host`: a DNS name or IPv4 literal as `http_host_valid` accepts it (no port, at most 253 bytes).
- `path`: starts with `/`, only bytes 0x21 to 0x7E (the caller percent-encodes).
- `content_type`, `authorization`: empty, or bytes 0x20 to 0x7E without a leading or trailing space (so no CR, LF,
  TAB, NUL or byte >= 0x80). The same rule applies to `user_agent`.
- `body`: any bytes. Every slice may be `{NULL, 0}`; `{NULL, n > 0}` is refused.
- `deadline_ms` 0, `rq` or `rs` NULL, `body` NULL with `cap` > 0: refused.

Bytes sent, in this order (optional lines only when the value is not empty):

```
<method> <path> HTTP/1.1\r\n
Host: <host>\r\n
Content-Type: <content_type>\r\n
Authorization: <authorization>\r\n
Content-Length: <body length>\r\n
Accept: application/json\r\n
User-Agent: <user_agent>\r\n
Connection: close\r\n
\r\n
<body>
```

The head is written into `out`; a head that does not fit is `HTTPSX_E_REQUEST`. The body is written to the TLS
stream straight from the caller's memory, never copied.

## The answer

- OK means a status line was read and the message ended as its framing says: any status 200 to 599, 3xx included
  (redirects are not followed), with `rs->status` and `rs->body_len` set.
- Framing as `httpresp` decides it: `Content-Length`, `chunked` (trailers ignored), none for 204 and 304, else the
  body runs until the server's `close_notify`.
- The body never exceeds `cap`: a declared length above `cap` fails at once, a chunked or close-delimited body as
  soon as byte `cap + 1` arrives. A body of exactly `cap` bytes is OK.
- Once the message has ended the connection is closed; nothing after it is read or judged.
- `rs->retry_after_s` is the delta-seconds of a `Retry-After` header of the answer (ruling 27), whatever the
  status: the value, after the parser has trimmed spaces and tabs around it, is 1 or more ASCII digits (leading
  zeros allowed) and at most `HTTPSX_RETRY_AFTER_MAX_S` (86,400). It is 0 when there is no such header, when the
  value is an HTTP date, is anything but a plain non-negative integer (a sign, a fraction, letters, an inner space,
  empty), exceeds 86,400, or when the answer has more than one `Retry-After` line. The name is matched without
  regard to case. A `Retry-After` in the trailers of a chunked body is not the header and is ignored.
- On every result other than `HTTPSX_OK`, `rs` is `{0, 0, 0}` and the content of `body` is unspecified.

## Results

| Result | When |
|---|---|
| `HTTPSX_OK` | an HTTP status and the whole body were read (`status`, `body_len`, `retry_after_s` set) |
| `HTTPSX_E_UNREACHABLE` | the name did not resolve, no address accepted the connection, the server went away during the handshake or while the request was written |
| `HTTPSX_E_TLS` | the certificate is not trusted, not valid now, or not for `host`; a handshake failure; a TLS alert at any time |
| `HTTPSX_E_TIMEOUT` | the deadline passed in any phase (also when it had passed before the call: then nothing is touched) |
| `HTTPSX_E_TOO_LARGE` | the body is longer than `cap` |
| `HTTPSX_E_BAD_ANSWER` | after the request was written: the answer is not HTTP/1.x, is cut short (by `close_notify` or by a transport end without it), or the connection broke |
| `HTTPSX_E_REQUEST` | the call or the request is invalid (above), or the object was never initialised |

The first six are `app_https_rc_t` of section 5.3 in the same order.

`httpsx_connect_began(x)` is true when the last `httpsx_exchange` asked the net seam to connect at least once,
whatever the result (task T704b: the root driver's `exchanged` flag, which a wrapper of the seam's `connect` used to
keep). It is false after a refused call and for an object that was never initialised (`tests/connect_test.c`).

## Deadlines

One absolute deadline covers the whole exchange: connect, handshake, writing the request, reading the answer,
and the `close_notify` at the end. Every wait in `posix_net` and `tls_stream` is bounded by it; when it passes the
call returns `HTTPSX_E_TIMEOUT` at once (the tests pin that the clock stands exactly at the deadline on return).

The one step nothing can bound is a name lookup (`net->resolve`; `getaddrinfo` in production). To keep lookups
rare, each `httpsx_t` remembers, for up to `HTTPSX_HOSTS` = 8 hosts, the address that last gave a verified
connection:

1. If `host` (compared byte for byte) has a remembered address, the connection is made to that address only, with
   no lookup.
2. If that fails before the handshake has completed, the address is forgotten. If the failure was a refused or
   broken connection, or a TLS failure (a stale address now serving another certificate), the exchange looks the
   name up once and tries the addresses it gets, within the same deadline. After a timeout it does not retry; the
   next exchange starts with a lookup.
3. Without a remembered address the name is looked up once and the addresses are tried in the resolver's order.
4. After a handshake that verified the certificate, the address that connected is remembered for `host`. Failures
   after the handshake (a bad or late answer) keep it. A full table drops the host used least recently.

So one exchange makes at most one lookup, and it returns no later than the deadline plus the time of that one
lookup (when the lookup itself overruns the deadline, `posix_net` still makes its one non-blocking connect
attempt, and nothing after that waits). A lookup happens only when the
host has no remembered address, or when its remembered address has just failed. A remembered address is never
refreshed while it keeps working; it changes only when it fails.

## Secrets

The `authorization` value is copied only into `out`; the body is not copied at all. Before every return (any
result), `httpsx_exchange` closes the connection, ends the TLS object (`tls_stream_deinit`) and zeroes `out`, `in`
and the whole TLS arena, which held the TLS record buffers and keys. The tests search the state object and check
the three buffers for zeroes after a success, a bad answer and a write timeout.

## Process-wide state imposed by `tls_stream`

`httpsx` has no mutable globals. `tls_stream` (because mbedTLS's hooks are process-global) keeps one: the slot of
the connected `tls_stream_t`, which also owns mbedTLS's allocator and time hooks and the PSA crypto state while a
connection is open. So at most one exchange can be in flight per process, across all `httpsx_t` objects; a second
`httpsx_t` exchanging at the same time (another thread) would fail with `HTTPSX_E_UNREACHABLE`. Randomness comes
from mbedTLS's own `getrandom(2)` source in the gate's platform file, not from an injected port.

## Tests

The tests run the real stack (`posix_net`, `tls_stream`, mbedTLS) over a scripted `pnet_sys_t` (`tests/kit_net.c`)
whose far end is the gate's in-memory TLS server `gate//third_party/tls_peer`, on a manual clock. No socket is
opened. The kit scripts per address: accept, accept at once, refuse, never complete the connect, accept but never
answer the handshake, or connect slowly; per answer: the bytes, then `close_notify`, a bare end of file, or
silence; and stalled writes (from the start, or after the handshake). It counts lookups, connection attempts per
address and open descriptors, and keeps the plaintext request the server received.

- `framing_test`: each framing, HTTP/1.0, 204, 429 with a body, 302 not followed, a 150 KB body over many records,
  three exchanges in a row.
- `limits_test`: a body of exactly `cap` and one byte over in each framing, a declared length over `cap`, `cap` 0.
- `failure_test`: closes and drops before and inside the answer, garbage, 1xx, an unknown CA, a certificate for
  another host, the vendored bundle against the test CA, refused connects, an unknown name.
- `deadline_test`: the deadline expiring in the connect, the handshake (silent server, and a ClientHello that
  cannot be written), the request write, before the answer, inside the head, inside each kind of body; one budget
  across a slow connect; a deadline already passed.
- `memo_test`: every rule of the "Deadlines" section, eviction included.
- `request_test`: the exact bytes sent, every request rule, the wiping, `rs` on failure.
- `retry_after_test`: every rule of `retry_after_s`, each on a 429 and a 503 with a `Content-Length` and a chunked
  body; a trailer; a failed exchange; the next exchange starting from 0.
- `init_test`: every configuration rule and the arena sizes.

## Deviations from the composition the task named

- `lib/fmt/httpreq` is not used: its writer always sends `Accept: */*` and refuses an `Accept` field, accepts only
  GET, POST and PUT, requires a `Content-Type` for POST and PUT, and limits a field value to 1,024 bytes. Section
  5.3 needs `Accept: application/json`, a free method, an optional `Content-Type` and long bearer values, so the
  head is written here (`src/request.c`).
- `lib/io/posix_rand` is not used: `tls_stream` takes its randomness from mbedTLS's platform source.
- Over the `posix_net` transport, `tls_stream` reports a deadline that passes while a write waits as a transport
  failure (`PORTS_STREAM_E_NET`), because `posix_net` returns `-ETIMEDOUT` from send and the transport contract
  maps every errno but EAGAIN and EINTR to E_NET. `httpsx` therefore treats a transport failure seen at or after the
  deadline as `HTTPSX_E_TIMEOUT`.
