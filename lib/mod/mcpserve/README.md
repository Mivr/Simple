# mcpserve

`mcpserve.serve` is Front's generic pure module that serves MCP. It reads each request the edge admitted as
`http.received`, answers `initialize`, `tools/list` and every other non-call at once from the endpoint table, turns a
`tools/call` into a call envelope for the subsystem that owns the tool, parks a call whose caller is not yet in the
people list and asks the directory, and keeps each call's seconds left. What a client sees is today's answer, byte for
byte (the comparison is part of the task's proof). `plan/wave5/host.md` sections 3.5, 3.6, 3.11, 4.10, 6.1 to 6.7,
decisions D5, D10, D18, D26 and rulings T1, T3, T4, AE1, AE2, AE5, Z1 are the contract; the records are those of the
merged catalogs `lib/mod/mcpserve/catalog`, `http`, `call`, `caller`, `clock` and `endpoints`.

| Part | Content |
|---|---|
| module name | `mcpserve.serve`; descriptor `mcpserve_module` |
| handles | `http.received`, `caller.known`, `caller.refused`, `clock.tick` (all through slots), a routed `rt.step_refused` |
| emits | `http.send` (at most 5 per request, 4 per known or refusal, 1 per tick), `mcpserve.pending` 1, `caller.ask` 1, `mcpserve.resumed` (4 per known or refusal, 1 per tick), one envelope `call.request_<n>` through the open slot of system `n` (1 to 12; up to 4 per known), at most one `clock.wake` |
| folds | `http.received` (damage count), `http.send` with `last`, `http.closed`, `clock.tick`, `caller.ask`, `mcpserve.pending`, `mcpserve.resumed`, its own `call.request_1` to `_13`, its own `clock.wake`, `rt.step_refused`, `rt.started` into `mcpserve.calls` |
| reads | `endpoints.table`, `caller.emails`, `mcpserve.calls`, `declare.table` (Front's own table, ruling BN2) |
| slots | 0 received, 1 closed, 2 send, 3 tick, 4 ask, 5 known, 6 refused, 7 pending, 8 resumed, 9 to 21 `call.request_1` to `_13` (named, folded), 22 to 34 the envelope of system 1 to 13 (open; the subsystem binds each to its `call.request_<n>`; slot 34 is no longer emitted), 35 `clock.wake` |
| state | `mcpserve_state`: one `mcpserve_calls` of 262,224 bytes (`mcpserve.h`): `wake_s` at 262,216 and `held_timeouts` at 262,220 follow the calls |
| scratch | `mcpserve_scratch`, 1,697,024 bytes: arena 1 MiB, text 32,768, body 262,144, arguments 65,536, answer 262,400 and the server view |

The module is pure: no writable data, no I/O, no allocation, no recursion. Handlers see the state before their own
record is folded.

## A request

1. Nothing when the step's time is unknown, the tail does not cut into the parts the head names, Front's
   declarations are not complete (`endpoints_complete` over `endpoints.table` and `declare.table`, the same function
   `http.route` calls; ruling BN2), or the path and verb do not match an endpoint row that serves MCP: `http.route`
   answers those (D33; the declaring case with 503 and `Retry-After: 1`). Nothing is parked, asked or stored as a
   call before complete.
2. A part with its `headers` bit clear, or bits above the three, is damage (ruling Z1): today's bare 500, counted
   in `damaged` by the fold of the input.
3. `mcp_in_t` is built from the parts: a header whose bit is set is its value, an empty value included; a clear
   bit is an absent header, as today's `httpsrv_header` gives it.
4. The server view (4.10) is rebuilt from `endpoints.table` for the step: tools sorted by system, slot and row,
   one toolset per address; families by `order` then slot, each with its accepted actions in slot order; an action
   whose family or tool is not served, or a tool named by no action or by two, is left out. A span past the texts
   makes the view unsound and the answer a bare 500.
5. `mcpwrap_route` answers everything but a resolved call; a failure is today's bare 500. The body is capped at
   262,144 bytes of buffer (262,143 of content, as today); the answer is sent as up to five `http.send` of 65,480
   bytes, the last one with `last` 1.
6. A call is admitted by `caller_admit` with the table's service email: a forged token is a bare 403; a refusal is
   today's tool error with its text; a reader is caller 2 with the service email, a logged caller 3, a signed-in
   person 1.
7. A caller in `caller.emails` gets the envelope at once: `call.request {ticket {conn, person, tool row, caller},
   starts, address, args}` on the slot of the tool's system, then `mcpserve.pending {state 1}`. A caller not in the
   list is parked: `mcpserve.pending {state 2}` with the email and the arguments, and `caller.ask` unless another
   parked call already waits on that email.
8. A tool of a system above 12 or of a system whose slot is not bound, a busy connection, a full table (4 calls)
   or parts that do not fit the record get today's internal-failure answer.

## Parked calls

`caller.known` resumes every call parked on that email, in arrival order (for each: envelope, then
`mcpserve.resumed {1, person}`; ruling P766: four simultaneous first calls of a new caller are sent in the known's
step, not one a tick); each `clock.tick` resumes the next parked call whose email the people list now holds and whose
count this tick does not end.
`caller.refused` answers every call parked on that email with the refusal text of its reason (a reason it does not
know gets the "could not be added" text, ruling T3) and `mcpserve.resumed {2}`. A known or refused that matches no
waiting parked call is not answered (T4). A resumed call whose tool can no longer be sent gets the internal-failure
answer and `mcpserve.resumed {2}`.

## The table

`mcpserve.calls` changes only in folds of the subsystem's own records (AE1): the fold of `mcpserve.pending` opens a
call with `left_s` 100 and `fresh`, keeping the pending record and its tail (the id, the three header values, the
email and the arguments); the fold of the envelope keeps its `seq` (adopted by the pending fold, which follows it in
the same step); the fold of `caller.ask` keeps the ask's `seq`; `mcpserve.resumed` moves a parked call on or frees
it. A call is closed by the fold of an `http.send` with `last` for its `conn` (from this module, `mcpserve.reply` or
`http.route`), and gone at `http.closed` and `rt.started` (which also sets `starts`). Every `clock.tick` clears
`fresh`, or lowers `left_s` by `1 + missed`, saturating at 0 (D18, AE2): the wall clock is never read. An
`rt.step_refused` with `cause` 0 (routed back) whose `origin_seq` is a call's envelope or ask `seq` marks it
`refused`; a refused ask marks every call parked on that email. `mcpserve.reply` (T554) answers refused calls and
calls whose count ends; it cannot include this header across the border and mirrors the layout, which the static
asserts of `mcpserve.h` fix. Stored values out of range are counted in `ignored` and open nothing (T1).

## The wake (P751, `plan/wave5/perf-ticks.md`)

`wake_s` is the wake the module last asked for: the fold of `clock.tick` sets it to 0, `rt.started` empties the table
and the fold of its own `clock.wake` takes the least nonzero `after_s`. The need of the table (`mcpserve_need`,
`src/mcpserve_wake.c`) is the least over the used calls of: 1 for a call `refused` or `fresh`, 1 for a parked call
whose email `caller.emails` holds and whose count has not ended, else `left_s` (none at 0). It covers
`mcpserve.reply`'s work too: reply answers refused calls and calls whose count ends, at a tick.

| Step | Posts |
|---|---|
| `clock.tick` | the need of the table the step leaves, from the tick's `at_s`: the tick's fold applied, the call it resumed moved on or closed |
| `http.received` that opens a call | 1 under M9 (nothing when `wake_s` is already 1) |
| `caller.known` | 1 under M9 when a parked call it did not resume can now resume (its email is in `caller.emails`) |
| a routed `rt.step_refused` that marks a call | 1 under M9 |
| others | nothing: they only close calls or leave the need as it was |

No scratch copy is needed: each handler knows which call its own records open, move on or close. The fold of
`http.closed` with `HTTP_CLOSED_TIMEOUT` on a call still open counts `held_timeouts` (perf-ticks 5.4 (d)); it
survives `rt.started`, so a check at the end of a run sees every held call.

## Limits and choices

- Twelve systems, not sixteen: the `http.received` handler declares 12 envelope rows besides `pending`, `ask`, `send`
  and `clock.wake`, and a handler may declare at most 16 emits (`EV_MAX_EMITS`). It was 13 before the wake (ruling
  CS1); the highest system number any application uses is 4.
- Four calls at once: a tick or a refusal answers at most four (7.3), and each call holds its 65,464-byte tail.
- A resumed call is sent as caller 1 or 2: `mcpserve.pending` carries no log-mode flag.
- A reader on a server with no people list is sent with person 0; a signed-in person there gets the "no people
  list" refusal.
- The fold of `rt.step_refused` cannot compare `origin_system` with the system (folds see no view); the runtime routes
  a refusal only to the system it names.

## Tests

| File | Proves |
|---|---|
| `tests/mcpserve_answer_test.c` | `initialize`, `tools/list`, notifications, broken bodies and empty headers as today; damage |
| `tests/mcpserve_call_test.c` | the envelope and its arguments as today, the book of its seq, readers, logged callers, refusals, 403, failures |
| `tests/mcpserve_park_test.c` | parking, the ask, resuming (every call parked on the known email, in arrival order, a full table of four on one known), refusals, T3, T4, a restart, an answer after the wait ended |
| `tests/mcpserve_clock_test.c` | the wall clock set back and forward, long stalls, unknown time |
| `tests/mcpserve_wake_test.c` | `a_call_opened_posts_1_unless_wake_s_is_1`, `a_known_that_sends_every_parked_call_posts_no_wake`, `a_routed_refused_call_posts_1`, `a_held_call_closed_by_timeout_is_counted` |
| `tests/mcpserve_refused_test.c` | refused steps leave every conversation open; routed refusals mark the call |
| `tests/mcpserve_table_test.c` | closing, restarts, busy connections, systems past the slots, no people list, broken tables |
| `tests/mcpserve_parts_test.c` | the largest body in five parts, one byte more is a bare 500 |
| `tests/mcpserve_stored_test.c` | stored records with extreme values (T1), saturating counters |
| `tests/mcpserve_declaring_test.c` | ruling BN2: before complete a call and a list are not routed, parked, asked or stored; the same call is routed once complete |
| `tests/mcpserve_pair_test.c` | `http.route` and `mcpserve.serve` in one subsystem: for every state the pair fuzz draws (3 Front tables, 5 endpoint tables, 5 paths, 5 verbs, known and unknown time, stored or not, 3 bodies: 4,500 records) exactly one of them answers, or the catalog refuses the record before either sees it (a verb out of range not stored); each state twice, through the kits and with both handlers called directly on one view |
| `tests/mcpserve_pair_fuzz.c` | the same property for states drawn from the input: every input directly, one in 16 also through the kits (a kit delivery digests every state it checks, the 552,120-byte table among them) |
| `tests/mcpserve_fuzz.c` | stored pending, resumed and known records first, then requests, ticks, answers and refusals; the table always refolds to itself |

`tests/mcpserve_bench.c` is the bench kit: the subsystem with fixtures for `endpoints.table`, `declare.table` (empty
unless a test sets it: an empty table owes nothing) and `caller.directory` and a refuser; the kit judges every step's
`clock.wake` against `mcpserve_need` (single poster); `tests/mcpserve_pair.c`
the pair kit (both modules, one kit for each so their outputs are told apart), and `tests/mcpserve_menu.c` the invented menu with an oracle built on today's `mcp_handle`.
