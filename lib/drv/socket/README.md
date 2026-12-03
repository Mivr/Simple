# socket: the socket driver

`lib/drv/socket` is the loop driver for the plain HTTP listener behind the tunnel (`plan/wave5/host.md` 4.2, the
section 2 row, D13, D18, D22, D23, D26, D31, D37, 6.7, 4.1, 4.5, 1.1, 7, 9, 10 task T549; `runtime.md` 3.10, 9.3;
rulings V1, W6). It accepts connections on a `plis_t`, reads each request, hands the bytes to the edge
(`edge_access_frame`), pushes the edge's `http.received` or `http.refused` into the configured system, writes the
`http.send` parts that system emits, and pushes `http.closed` when a connection it pushed for ends. It does I/O only
through the `plis_t` and the clock ports it is given, allocates nothing and recurses nowhere.

`socket.h` is the fenced block of 4.2 byte for byte. The merged catalog `lib/mod/http/catalog` is the truth for the
record layouts (section 3.1).

| File | Concern |
|---|---|
| `src/socket_port.c` | `sock_init`, `sock_listen`, the port (`take`, `idle_ms`, `turn`, `busy`), one turn |
| `src/socket_slots.c` | slot state, clock helpers, conn lookup and order, restart |
| `src/socket_accept.c` | accepting, the wait for readiness |
| `src/socket_read.c` | reading a request, the edge, the request push |
| `src/socket_serve.c` | per-state service: deadlines, peer end, sending, drain |
| `src/socket_send.c` | `http.send` parts, the `http.received` outlet, `rt.step_refused` and the 500 |
| `src/socket_close.c` | pushes, the held input, `http.closed` notices, closing |

## Life of a connection

1. **Accept.** On a turn with `accept` true, not `low_space`, no input held and a free slot (no slot waiting to
   push its notice), the driver takes the oldest waiting connection. `plis` gives the lowest free handle 0..3,
   which is the slot index. The slot gets `conn = starts << 32 | counter` (counter from 1 in each start), state
   READING and a read deadline 10 s of socket time later.
2. **Read.** While READING and the turn lets it read (`accept` true, nothing held), the driver reads into the
   slot's 77,824-byte buffer and calls the edge after every read. `NEED_MORE` keeps reading. A full buffer is
   framed as it is (the edge answers 413 or 431). The client's end of stream is framed with `peer_done`.
3. **Silent end.** The read deadline, a read error, or an end of stream before a whole request closes the socket
   and frees the slot. Nothing was pushed, so nothing is pushed now; the client gets no bytes (today's server
   does the same).
4. **Push.** The edge's event (`http.received`, or `http.refused` with reasons 1..5) is pushed. Its bytes are
   zeroed from the read buffer and from the work memory right after the push, whatever its result. `PUSHED`:
   state WAITING. `HELD` (`FULL`): state HELD; the record stays in `held` until `drv_inlet_retry` takes it in.
   `STOPPED`: the socket is closed and the slot freed with no push. The hold deadline (110 s of socket time) is
   set when the record goes in.
5. **Wait.** While WAITING, the driver polls up to four reads per turn: an end of stream marks the peer done (the
   reply still goes out), a reset closes with `PEER_GONE`. The hold deadline closes with `TIMEOUT`.
6. **Reply.** `http.send` parts are appended in offset order to the 65,504-byte send buffer and written as the
   socket takes them. The first part starts a 10 s send deadline; bytes still unwritten at it close with
   `SEND_FAILED`, as does a send error. A part that does not fit the free buffer makes `take` flush and wait for
   the socket, at most until the send deadline.
7. **Close.** When the part with `last` is written, the socket closes with `SENT`; after a framing refusal or
   the 500, and only if the peer has not ended, it first drains (reads and discards) for up to 2 s, like today's
   `APP_REFUSE` path. A `SENDING` slot whose answer never brings `last` closes with `TIMEOUT` at the hold deadline.
8. **Notice.** Closing a connection that was pushed pushes `http.closed {conn, sent, reason}` (`sent` is the
   bytes the socket took). If an input is held, the slot keeps the notice (state NOTICE) and pushes it once the
   held input has gone in; no new connection is accepted meanwhile. The slot is zeroed when freed.

## States

| State | Meaning | Leaves by |
|---|---|---|
| FREE | no connection | accept |
| READING | request bytes coming | push (WAITING, HELD), silent end (FREE) |
| HELD | its record is the held input | the retry pushes it (WAITING) |
| WAITING | pushed, no reply byte yet | first part (SENDING), 500 (SENDING), reset, timeout |
| SENDING | parts being written | last written (close or DRAINING), send failure, timeout |
| DRAINING | reply written, discarding input | 2 s, end of stream or reset (close `SENT`) |
| NOTICE + reason | closed, `http.closed` waiting for the held input to go in | the push (FREE) |

Flags in `phase` above the state: the peer ended (`0x10`), `last` taken (`0x20`), drain after the reply (`0x40`).

## Pushes

Every input goes through one `drv_inlet` whose buffer is `held`. While it holds, the driver pushes nothing else,
accepts nothing and reads no request; it still writes replies and still serves deadlines. Each request is pushed
exactly once in its start: the record is copied into `held` by the inlet and the read buffer is zeroed, so a
retry pushes the held copy and no later turn frames the same bytes again. `http.closed` is pushed once per closed
connection that was pushed, deferred (not dropped) while an input is held.

`http.closed.reason` follows the catalog (`SENT` 1, `SEND_FAILED` 2, `PEER_GONE` 3, `TIMEOUT` 4, `UNKNOWN` 5). The
header's `sock_closed_reason` has another order (`SEND_FAILED` last); the driver maps it with a table.

## Reply rules

A part is taken only when all hold: `head.len == 24 + bytes`, `bytes` at most 65,480, `last` 0 or 1, the reserved
bytes zero, `conn` of this start, `offset + bytes` within `total` when `total` is not 0, and with `last` it ends at
`total` when `total` is not 0. It must also start at the next offset (`sent + send_len`) of a WAITING or SENDING
slot holding `conn` that has not taken `last`. Anything else (a gap, a repeat, a part after `last`, a short last)
writes nothing. A `last` part for a `conn` of this start with no slot pushes `http.closed {UNKNOWN, sent 0}`;
other parts for such a `conn` are dropped.

`rt.step_refused` whose head's `cause` is a WAITING slot's `request_seq` (learned once from the `http.received`
outlet of this start) gets today's bare 500 (`httproute_write_bare(500)`), drained and closed as in step 7. A
refusal with `cause` 0 (routed back), of another step, or after the reply began changes nothing.

## Deliveries marked "again"

A delivery marked `again` (the redelivery after an open, D23) is dropped whatever its kind: its connection belonged
to the process that died. A new start (`turn->starts` changes) closes every open socket, drops the held input and
zeroes every slot and buffer; connections of the old start get no notice (the start resets every fold).

## TLS (HTTPS driver busy)

While another driver is busy the loop turns with `accept` false. The socket driver then accepts nothing, reads no
request and never calls the edge, so the HTTPS driver's work is not interleaved with request parsing; it keeps
writing replies, draining and closing. Connections that wait are then served in arrival order.

## Capacities and memory

Four connections (`SOCK_CONNECTIONS`, `PLIS_MAX_CONN`). Per slot: a 77,824-byte read buffer (today's inbox cap,
section 1.1) and a 65,504-byte send buffer. The driver also holds `held` and `event` (65,504 bytes each; `event` is
the edge's work memory). All of it is in `sock`, which the caller owns (about 700 KB); nothing is allocated. Every
request byte is zeroed when its record is pushed or its connection closes, `event` after every frame, `held` when
the held input goes in, a slot when it is freed. The longest stack frame is under 512 bytes.

Socket time is the time the driver spends in its own turns: the loop's `away_ms` is added to every running
deadline, so a slow host step never times out a client.

## Known limit: waits that return at once

`plis_wait` waits on the listener and every open socket. A socket the driver is not reading from at that moment
but which is readable (a client that half-closed while it waits for its answer, unread bytes while an input is
held or while the HTTPS driver is busy) makes that wait return at once, so the loop turns without sleeping until
the state changes (at most the 110 s hold). Ending it needs a wait on the listener plus chosen sockets in
`lib/io/posix_listen`. The fuzz target's simulated network charges 100 ms to such a wait so that its runs end.

## Tests

`socket_serve`, `socket_read`, `socket_push`, `socket_send`, `socket_again`, `socket_tls`, `socket_memory`,
`socket_init` and `socket_cases` (today's outcomes pinned as data) run on `socket_kit`: a simulated `plis` network
with scheduled chunks, ends, resets and send windows, a real `evhost` on `simfs` with one Front application, a fake
busy driver and the loop. `socket_fuzz` builds that fixture once per process and restores it per input; its
inputs mix arrivals, peer events, direct deliveries (parts, refusals, outlets, `again`), turns, busy, low space,
clock jumps and one restart; after every step it checks slot and network invariants and exactly-once pushes, and
at the end it settles the run and checks that every connection closed, every pushed request got its notice,
`sent` equals the bytes on the wire and a `SENT` answer is byte for byte the one the application emitted.

## Differences from today's server

| Today (`systems/club/server`, `app/src/serve.c`) | This driver |
|---|---|
| one connection at a time | four at once, served in conn order |
| inbox 81,920 bytes | 77,824 bytes; a request between them is refused 413/431 instead of served |
| the reply is computed in the request's call | the request is pushed; the reply comes as `http.send` parts |
| 10 s from accept to the reply | 10 s to read the request, 110 s of socket time to the last part, 10 s to send |
| a crash loses the request | a pushed request is durable; its connection is gone after a restart |
| no notice | `http.closed` with `sent` and the reason |
| request bytes stay in the inbox until reused | zeroed at the push or close |

The pinned cases in `tests/socket_cases_test.c` were checked byte for byte against today's server.
