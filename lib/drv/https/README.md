# https: the driver through which every outside call leaves the host

`lib/drv/https` performs `outcall.request`: it fills the request's path, authorization and body templates with the
secrets held for the request's own host, makes one exchange through its transport, drops every secret from the
answer before anything is stored, and pushes `outcall.answered` into the subsystem that asked. It parses nothing and
decides nothing about the service. Two duties come first: no byte of a secret reaches the event file or a blob, and
`exchanged` is 0 only when no byte of the request left the host (any doubt is 1), because `outcall.queue` repeats
only a call with nothing sent.

Contract: `plan/wave5/host.md` 4.3 (the header and its rules), 4.4 (secrets and blobs, the three duties of the
HTTPS driver), 4.11 (`lib/fmt/cred`: fills, capture, the index), 3.8 (`outcall.request`, `outcall.answered`), 6.6,
6.7; rulings J2, J3, J4, J13, X2, AB1 to AB4, AC1, AE2, AE3. `https.h` is the block of 4.3 byte for byte.

## Files

| File | Concern |
|---|---|
| `src/https_queue.c` | `https_init` and its checks, `https_driver`, `take`, `busy`, `idle_ms`, `turn` |
| `src/https_request.c` | reading a queued request's fixed part and its seven tail parts; the budget and the answer room |
| `src/https_serve.c` | one request: the start-by, the wall clock, the fills, the index's end |
| `src/https_fill.c` | the lookup bound to the request's host, the three fills into `work`, the index of held values and forms |
| `src/https_exchange.c` | the exchange, what its outcome and `exchanged` become, zeroing `work` and `answer` |
| `src/https_answer.c`, `src/https_capture.c` | the echo check of what would be stored, inline bodies, blobs, capture |
| `src/https_line.c` | operator lines through the config sink and the wipe (`memset` called through a volatile pointer) |

## Memory

Everything is in the driver's object, which the root declares `static` (3,002,360 bytes): `held` (one answer the
host refused as full, 65,504), `queue` (8 requests of up to 65,504 bytes), `work` (the three fills), `answer` (1 MiB)
and `index` (`cred_index`, 1,310,736). Nothing is allocated; the stack holds views, never a secret's bytes (a
decimal literal of a plain number is written on the stack and wiped).

`work` has one region per output, each twice its limit, since `cred_fill_forms` uses the free part of its buffer as
its work area: the path `CRED_PATH_MAX` (2,048) in 4,096 bytes from 0, the authorization `CRED_AUTHORIZATION_MAX`
(8,192) in 16,384 from 4,096, the body `CRED_BODY_MAX` (16,384) in 32,768 from 20,480; 53,248 in all.

## The driver port

| Call | What it does |
|---|---|
| `take` | A payload shorter than `outcall_request` or longer than `HTTPS_REQUEST_MAX`, or one whose (system, kind) no row names, is dropped with an operator line (no answer can be addressed). Delivered `again`: never sent; `outcall.answered {AGAIN, exchanged 1}` is pushed at once. Queue full (8): `{BUSY, exchanged 0}` at once. Else the payload is copied into the queue. Always true for an initialised driver |
| `busy` | true while a request is queued or an answer is held (the socket driver then accepts nothing, J8) |
| `idle_ms` | 0 while a request is queued or an answer is held, else `UINT32_MAX` |
| `turn` | Retry the held answer; while it is still held, nothing else happens (J4). Then the oldest request, one per turn, and its slot is zeroed |

A push inside `take` is made only when nothing is held; an answer due while another is held is dropped with the
line `https: a request of system <s> kind <k> was dropped: its answer found another answer held`. It costs nothing
that is owed: an `AGAIN` answer is redundant (the queue settled the call `UNKNOWN` at `rt.started`), and a `BUSY` call
ends `LOST` at the queue's deadline.

## One request

1. The request is read: `method_bytes` 1 to 16, `host_bytes` 1 to 253 and the seven parts adding up to the tail. A
   request that fails is answered `NO_SECRET`, `exchanged` 0, with `https: a request of system <s> is malformed;
   answered as no secret`. `budget_ms` 0 is 10,000 ms, above 15,000 is 15,000; `answer_max` above 1 MiB is 1 MiB.
2. **Start-by (AE2).** A request that waited 5,000 ms or more of the driver's monotonic clock since its `take`, or a
   wall clock that is not synced: `TIMEOUT`, `exchanged` 0, no exchange. `start_by_us` and `deadline_us` decide nothing.
3. **Fills.** The path, the authorization and the body are filled in that order with `cred_fill_forms`; the lookup gives
   `secrets_for_host` or `secrets_taken_for_host` for the request's host and nothing else, so a template that names a
   secret bound to another host, a local `ACCESS_*` value or a missing name fails. A captured value reaches a host other
   than the one it was taken from only through a passage of the credentials file (`lib/drv/secrets`, "Passages"; ruling
   BO, T547c); the walk then lists it for that host too, so the echo check searches for it there. After each fill the spans it marked as
   secret forms are added to the index. Any fill failure is `NO_SECRET`, `exchanged` 0, no exchange, `work` and the
   index zeroed, and the line `https: <host>: the <path|authorization|body> could not be filled (<code>); last
   secret asked: <NAME>` (or `; no secret was asked`): the code and a name, never a value or a length.
   After the three fills the index takes every value `secrets_for_host_at` gives for the request's host, except a value
   an `IDENTITY` leaf of this request filled (up to 4; ruling CW5): an identifier the service returns, such as Viva's
   merchant id, is not searched raw, while every other held value and every marked form (its base64 inside a Basic
   header) still is.
4. **Exchange.** The index is sealed. One call of the transport with the request's method, host and content type
   as given, the three filled outputs, `deadline_ms` = now + budget on the monotonic clock, the answer area and its
   room: 1 MiB with `to_blob` or `answer_max` of 1 MiB or more, else the larger of `answer_max` and 65,400. Then
   `work` is zeroed, whatever the outcome.
5. **Outcome and `exchanged`.** `exchanged` is 0 only when the transport says 0 for `UNREACHABLE`, `TLS` or
   `TIMEOUT` (a connect, a handshake or a wait that sent nothing); for every other outcome and every other value it is
   1. Transport faults: an outcome outside `ANSWERED` to `BAD_ANSWER` (the driver's own outcomes `NO_SECRET` to
   `AGAIN`, or no outcome at all) and an answer with a status above 599 become `BAD_ANSWER`; a body longer than the
   room becomes `TOO_LARGE`; both with `exchanged` 1. A failed exchange carries status 0 and no body.

   **The rule for a transport** (the production one is T551's): it reports `exchanged` 0 only when it knows that no
   byte of the request left the host, which is a connect or a handshake that failed before any write. A transport
   that cannot tell a failed connect from a failed write (a socket API that reports both alike) must report 1 for
   every failure after the connect call began. The driver trusts a 0 only with `UNREACHABLE`, `TLS` or `TIMEOUT`, so
   a transport that breaks the rule makes a sent request look unsent, and `outcall.queue` may repeat it.
6. **Answer**, below. Then `answer` is zeroed over the room and the index is wiped whole, as `cred_index_wipe` does, with the driver's own wipe.

## Echo check and answers

What would be stored is searched with `cred_index_finds` (rulings AB1 to AB3, `host.md` 4.3): without capture rules
the whole body, before it is pushed inline or put in a blob; with capture rules, after `cred_capture` and before any
`secrets_take`, every `GIVEN` or `CUT` plain text as returned and the decimal literal of every `GIVEN` number. A host
with no secret and no form gives a sealed empty index, which finds nothing without reading.

| Case | Pushed |
|---|---|
| a hit (AB4) | `BAD_ANSWER`, `exchanged` 1, the status, `retry_after_s` 0, every length and count 0, no tail; no blob, no `io.blob_stored`, nothing taken; one line `https: <host>: answer refused (<n> bytes): it shares a run with a secret held for the host` (AE3: the length only there) |
| capture rules met | `ANSWERED`, each secret field kept with `secrets_take` under the request's host, `captured` their number, the plain fields (`plain_count`, `plain_state`, `plain_number`, the texts as tail parts); the body is dropped |
| capture rules not met | the same with `captured` 0 and the line `https: <host>: the capture rules were not met (<code>); nothing captured`; a body that is not one JSON object has every plain field absent |
| a take refused (8 slots full) | `captured` 0 and the line `https: <host>: a captured value could not be kept (<code>); captured is 0` |
| no capture rules, not `to_blob`, body up to 65,400 | `ANSWERED` with the body inline |
| `to_blob`, or a body up to `answer_max` | `blobs_put` with the row's `stored_kind`, `IO_SOURCE_DRIVER` and the stream `go_seq` (the blob driver pushes `io.blob_stored` first), then `ANSWERED` with `in_blob` 1 and `blob_hash` |
| a put refused | `NO_ROOM` with the status |

## Kinds rows

`https_config.kinds` (1 to `HTTPS_SYSTEMS` rows, kept by pointer, so the table must outlive the driver) names, per
asking subsystem, its system and the kinds of its `outcall.answered` and `io.blob_stored`. A request belongs to the row
of its system whose `answered_kind` lies in the request kind's scope (`kind / EV_SCOPE_KINDS`): a subsystem lists the
`outcall` library once, so its request and answer share a scope. Refused at init: a system at or past
`EV_MAX_SYSTEMS`, `answered_kind` equal to `stored_kind` or in another scope, a non-zero `reserved`, two rows of one
system and scope.

## Choices where the contract is silent

- `https_slot` has no field for the take time or the row: `used` holds the low 32 bits of the monotonic
  millisecond of the `take` (the wait is their unsigned difference, exact below 49 days), and `reserved[0]` holds the
  index of the request's kinds row. Both are the driver's own memory, never stored.
- `starts` keeps the host's start count of the last turn.
- Operator lines go through `https_config.sink` (ruling AW1): `context` and `say(context, error, line)`, the shape of
  the root's `say`. Every line is said with `error` true, its text as before but without the closing line feed (the
  sink ends the line). A NULL `say` writes nothing; the driver never writes to standard error itself. Bytes of a host
  outside 0x21 to 0x7E print as `?`.

## Tests

`https_turn_test` (inline answers, the wire, start-by at 4,999 and 5,000 ms, a wall clock set back or unsynced, the
deadline per budget, one exchange per request), `https_exchanged_test` (`a_failed_connect_is_not_exchanged`,
`a_failed_handshake_is_not_exchanged`, `a_write_failing_after_one_byte_is_exchanged`, any doubt, transport faults,
`again`, `BUSY`, holding), `https_fill_test` (each output at its limit and one byte over, host binding, local and taken
values, identical records for every fill failure, the fill line, `another_host_cannot_obtain_a_secret`),
`https_echo_test`, `https_hit_test` and `https_short_test` (each class at its minimum and one below, escapes, hex case,
captured values, Basic and percent forms, MACs stored, blob-bound bodies, plain fields, the hit line,
`short_secret_is_not_searched_its_encoded_form_is`, `an_answer_from_a_host_without_secrets_is_not_searched`,
`the_index_is_zero_after_every_turn`), `https_capture_test` (`a_view_is_not_used_after_a_take`), `https_passage_test` (T547c: a token captured from one host
is the bearer at the host a passage names, at no other host and not the other way; the echo check at the second host
searches for it, filled or not), `https_blob_test`,
`https_init_test`, `https_sink_test` (`the_operator_line_goes_through_the_sink`, `a_null_sink_writes_nothing`), `https_wipe_test` (`no_secret_byte_outside_the_store_after_a_turn` with a stack probe and its
control), and the fuzz target `https_fuzz`. The tests run a real host over `lib/sim/simfs` with the blob driver and the
secrets holder, and a scripted transport; nothing opens a socket.

`https_fuzz` (with `tests/fuzz_model.c` and `tests/fuzz_net.c`, target `https_fuzz_kit`) holds its own model and
checks the driver against it after every operation. Each input binds the five fixture secrets to random sets of three
hosts (a secret with no host is local) and then runs up to 16 operations: a generated request, raw bytes, a burst of
up to 12 plain requests, a turn with a scripted or a plain exchange, a clock step, a step to one millisecond before, at
or after the oldest request's start-by, and a host run. The simulated transport counts the request bytes that leave:
a failed connect or handshake sends none, a write fails at offset 0, 1, the middle, the last byte or any other, a read
fails after all of them, and an answer may come with a wrong `exchanged` or an outcome the driver must not trust. The
model says, per request: `AGAIN`, or `BUSY` from the ninth queued; served in order; `NO_SECRET` without an exchange
for a malformed request or a template naming a secret not bound to the host; `TIMEOUT` without an exchange when the
monotonic clock has passed the start-by, to the millisecond; otherwise one exchange, its outcome, and `exchanged`
equal to "a request byte left". Every answer must arrive once (answers dropped while the inlet holds are predicted
from the inlet), and no answer may share a run (the rule of `lib/fmt/cred`, computed by the model) with a secret bound
to its host: in the inline body, in each plain text, in each plain number, and in a body put in a blob. At the end the
index, `work` and `answer` are zero and no secret that no answer carried is anywhere in the stored files.
