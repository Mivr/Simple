# socket: the socket driver

`lib/drv/socket` is the loop driver for the plain HTTP listener behind the tunnel (`plan/wave5/host.md` 4.2, the
section 2 row, D13, D18, D22, D23, D26, D31, D37, 6.7, 4.1, 4.5, 1.1, 7, 9, 10 task T549; `runtime.md` 3.10, 9.3;
rulings V1, W6; 4.2 "T549b", rulings AG2 and AN1, task T549b; rulings AX2 and AX3, task T549c). It accepts connections on a `plis_t`, reads each request, hands the bytes to the edge
(`edge_access_frame`), pushes the edge's `http.received` or `http.refused` into the configured system, writes the
`http.send` parts that system emits, and pushes `http.closed` when a connection it pushed for ends. It does I/O only
through the `plis_t` and the clock ports it is given, allocates nothing and recurses nowhere.

`socket.h` is the fenced block of 4.2 byte for byte. The merged catalog `lib/mod/http/catalog` is the truth for the
record layouts (section 3.1).

| File | Concern |
|---|---|
| `src/socket_port.c` | `sock_init`, `sock_listen`, the port (`take`, `idle_ms`, `turn`, `busy`), one turn |
| `src/socket_slots.c` | slot state, clock helpers, conn lookup and order, restart |
| `src/socket_accept.c` | accepting, the wait for readiness (`plis_wait_some` over what the turn reads) |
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
8. **Keys (P767).** See "A request that waits for the keys" below: a request whose sign-in check could not be made
   because a keys fetch is in flight may wait in state KEYS instead of being pushed at step 4.
9. **Notice.** Closing a connection that was pushed pushes `http.closed {conn, sent, reason}` (`sent` is the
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
| KEYS | framed, waiting for the keys fetch in flight (P767) | fetch over or 10 s (framed again: WAITING, HELD), reset (FREE) |
| NOTICE + reason | closed, `http.closed` waiting for the held input to go in | the push (FREE) |

Flags in `phase` above the state: the peer ended (`0x10`), `last` taken (`0x20`), drain after the reply (`0x40`).

## Pushes

Every input goes through one `drv_inlet` whose buffer is `held`. While it holds, the driver pushes nothing else,
accepts nothing and reads no request; it still writes replies and still serves deadlines. Each request is pushed
exactly once in its start: the record is copied into `held` by the inlet and the read buffer is zeroed, so a
retry pushes the held copy and no later turn frames the same bytes again. `http.closed` is pushed once per closed
connection that was pushed, deferred (not dropped) while an input is held. A request gets at most one `http.closed`:
nothing else pushes one.

`http.closed.reason` follows the catalog (`SENT` 1, `SEND_FAILED` 2, `PEER_GONE` 3, `TIMEOUT` 4, `UNKNOWN` 5). The
header's `sock_closed_reason` has another order (`SEND_FAILED` last); the driver maps it with a table. `UNKNOWN` stays
in the enum and the catalog's range (they only grow) and is never written.

## A request that waits for the keys (P767)

`sock_config.pace` (with `pace_context`) reads `signin.pace` between steps; the root passes its `pace_selector`
(`signin.pace` in clubd and demo), NULL turns the wait off. Before the edge frames a request, the driver copies the
read buffer into `keep` (77,824 bytes, one for the driver) when a fetch is in flight (`in_flight` not 0) and fewer
slots than `hold_slots` are in KEYS. If the edge then gives `http.received` whose check is present, checked, in enforce
mode (1) and has the verdict `no_keys` (5) or `kid_unknown` (7), the request is not pushed: the copy goes back into the
slot's read buffer, the event is zeroed and the slot waits in KEYS with a deadline of 10 s (`SOCK_KEYS_MS`) of mono
time; the loop's away time is not added. A request also waits when nothing is in flight but `signin.pace` says a
refresh is due (never fetched, or the last good fetch at least `SOCK_KEYS_PERIOD_S` 3,600 s ago by its counted age or
by the wall clock), because the tick of that second should start the fetch; if no fetch is seen in flight within 2 s
(`SOCK_KEYS_TICK_MS`) it is released with today's refusal. Those two verdicts come only after the token's shape and algorithm passed, so
a malformed token is never held (the edge refuses it at once with 403). Any other outcome is pushed as before and
`keep` is zeroed after every frame.

Each turn a KEYS slot polls up to four reads: a reset or error drops the connection with no event and no log line (it
was never pushed), an end of stream marks the peer done, other bytes are discarded. When the turn may read and the
fetch is over (`in_flight` 0, whether it brought keys or failed) or the deadline passed, the request is framed again
against the key store of that moment and pushed with no second wait: admitted when keys landed, refused with today's
message when they did not. Only that final `http.received` reaches the event file, so a replay is unchanged. The club
sets `hold_slots` to 1 (`signin.hold`, a root setting); 0, the start value and the demo's, turns the wait off. While
it waits the request, token included, stays in the slot's read buffer; it is zeroed when it is framed again or the
slot is freed.

## A close that waits (P703, ruling BS)

The driver pushes `http.closed` as before; it keeps nothing for it. Whether the close takes a group of its own is
the host's policy: an application that lists `{system, closed_kind}` in `evhost_config.wait_kinds` (the club does)
lets the close wait in the host's slot for Front (outside the inbox, so it takes no request's place) for the next
group written anyway (the next request, a routed record, the next tick) or, with nothing after it, for the first
run a second after its push by the host's wall port. The driver
needs no state for it: a crash loses only the close, and a new start closes every socket of the old one without a
notice (`sock_restart`), as Front's start step treats every open connection as closed. `socket_wait_test` runs the
kit with the mark set (`kit_closes_wait`): `a_close_waits_for_the_next_group`,
`a_waiting_close_is_written_within_a_second`, `an_unsynced_wall_writes_the_close_at_once`,
`a_waiting_close_never_refuses_a_ready_request` (four requests right after a close: none held, one group),
`a_crash_before_the_close_recovers_the_connection_as_closed`. Every other test runs without the mark.

## Reply rules

A part is taken only when all hold: `head.len == 24 + bytes`, `bytes` at most 65,480, `last` 0 or 1, the reserved
bytes zero, `conn` of this start, `offset + bytes` within `total` when `total` is not 0, and with `last` it ends at
`total` when `total` is not 0. It must also start at the next offset (`sent + send_len`) of a WAITING or SENDING
slot holding `conn` that has not taken `last`. Anything else (a gap, a repeat, a part after `last`, a short last)
writes nothing. A part for a `conn` of this start with no slot is late (every `conn` a module can name was pushed in
this start, and its connection pushed its one notice when it closed): it is dropped, pushes nothing and is counted in
`sock.dropped` (saturating at `UINT32_MAX`; read by tests, never an event; kept across starts). A part with a bad
layout, of another start, or marked `again` is not counted.

`rt.step_refused` whose head's `cause` is a WAITING slot's `request_seq` (learned once from the `http.received` or
`http.refused` outlet of this start, ruling AX3) gets today's bare 500 (`httproute_write_bare(500)`), drained and closed as in step 7. A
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
the edge's work memory) and `keep` (77,824 bytes, the copy of a request that may wait for the keys). All of it is in
`sock`, which the caller owns (about 780 KB); nothing is allocated. Every
request byte is zeroed when its record is pushed or its connection closes, `event` after every frame, `held` when
the held input goes in, a slot when it is freed. The longest stack frame is under 512 bytes.

Socket time is the time the driver spends in its own turns: the loop's `away_ms` is added to every running
deadline, so a slow host step never times out a client.

Deadlines count only time in which the driver could act (D13, ruling AX2), also inside its own turns. When a turn
rests, the time from the turn's start to the end of its wait is carried forward, before the deadlines are served
again:

- the request deadline of every `READING` slot, when the turn may not read (`sock_reads_now` false: an input is
  held or another driver is busy);
- the hold of every `WAITING` and `SENDING` slot, when the turn is low on space (`turn->low_space`: free space below
  the push mark, which covers below `S`). Below the push mark every push is `FULL`, the loop's ticks are held too, so
  no step can count `mcpserve`'s 100 seconds and no answer can be decided; the hold waits for them. When space
  returns the hold counts again from where it stopped.

## Waits

When a turn's pass changed nothing, the driver waits up to the turn's `wait_ms` (and never past its nearest deadline).
A `SENDING` slot with bytes left makes it wait for that socket to take bytes (`plis_wait_conn`, writable). Otherwise
it waits through `plis_wait_some` on exactly what it would act on: the listener only when it may accept (a free slot,
`accept`, no input held, not low on space), and each socket only in a state it reads in this turn: `READING` when it
may read (`accept` and no input held), `WAITING` and `KEYS` until the peer's end, `DRAINING`. A socket it will not read (a
client that half-closed while it waits for its answer, unread bytes while an input is held or while the HTTPS driver
is busy, a `HELD` or `SENDING` slot) and a client queued while it may not accept leave the wait out, so they cannot
make it return at once. With nothing to watch the call sleeps the timeout (`wait_readable` with `n` 0, ruling AN1).

## Tests

`socket_serve`, `socket_read`, `socket_push`, `socket_send`, `socket_again`, `socket_tls`, `socket_memory`,
`socket_init`, `socket_spin`, `socket_hold`, `socket_wait`, `socket_keys` (P767, with the edge kit's tokens and key
store) and `socket_cases` (today's outcomes pinned as data) run on `socket_kit`: a simulated
`plis` network with scheduled chunks, ends, resets and send windows, a real `evhost` on `simfs` with one Front
application (its outlets `http.send`, `http.received` and `http.refused` bound to the driver; a refused request to
`/broken` makes its step break its contract), a fake busy driver and the loop. The network's waits watch only the descriptors they are given (a wait
with none sleeps its timeout) and count in `net_idle_waits` each wait that returns before its timeout although,
since the previous wait, the driver moved nothing on the network (no accept, read, write or close) and no arrival,
chunk, end or reset came due: a wait that returns at once with nothing to do. `socket_fuzz` builds that fixture once per process and restores it per input; its
inputs mix arrivals, peer events, direct deliveries (parts, refusals, outlets, `again`; parts for closed and never
issued conns), turns, busy, low space, clock jumps and one restart; after every step it checks slot and network
invariants, exactly-once pushes, at most one notice per pushed request and none for any other conn, never
`UNKNOWN`, and that the idle waits are at most the changes of state (operations and settling parts) so far; the
network still charges 100 ms to a wait that returns ready, only as a guard that a run ends. At the end it settles the
run and checks that every connection closed, every pushed request got exactly one notice, `sent` equals the bytes
on the wire and a `SENT` answer is byte for byte the one the application emitted; then it sends a late part and a
late last part for every conn of the start and checks that both are counted in `dropped` and push nothing.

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
