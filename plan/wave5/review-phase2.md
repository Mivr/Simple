# Review of phase 2 (the host, drivers, generic modules, root and demo), branch wave5 at a02b16f

Scope: the merged code listed in the brief, read along the five paths it names: the request path, the waits for a
driver's answer, secrets, stored values, and the root. I read every source file of `lib/drv/{root,socket,https,blobs,
secrets,loop}`, `lib/mod/{http,mcpserve,mcpserve/reply,caller,signin,signin/fetch,outcall,declare,call}`,
`lib/edge/access`, the endpoint table's fold path, `lib/fmt/cred`'s index, `lib/view/caller`'s admission, the demo
Front's table and bindings, and the phase 2 exit tests in `apps/demo/root/tests`. I read `lib/fmt/{keyset,credfile,
mcpwrap}`, `lib/edge/tokencheck` and `lib/sim/hostsim` only where the paths reached them. I judged the code against
`host.md` (D1 to D50 and sections 1 to 9), `rulings.md` and `decisions.md`. I built nothing and changed nothing.

Choices already recorded as accepted are not reported again. That covers AF2, AK1, AL1 to AL4, AQ1, AU2, AW1 to
AW5, T549's notes, T553, T554, T555, T556, T557, T558, T560b, T566 and T551. T550c (AW1, the HTTPS line through
`say`) is ruled but not merged yet. `https_line.c:55-66` still writes to `STDERR_FILENO`, and I count that as
pending work, not a finding.

## Blockers

None found. On every path I walked, each client conversation ends exactly once, or ends without an answer only
when the process dies or the peer is gone. Those paths are: a refusal at the edge, a refused Front step, a
refused tool step routed back, the 100-second deadline, `rt.started`, an `http.closed`, a full call table, and
the full or low-space inbox for requests already pushed. The design allows both endings. The two majors below are
start-up and low-space defects, not double or wrong answers.

## Major

**M1. A Front table with more than 15 rows before its first endpoint row cannot start on a new event file.**
`lib/drv/root/src/root_settle.c:26-28,49-56` and `lib/mod/declare/src/declare_send.c:82`.

- **What the code does.** `declare.rows` sends rows in the order tools, families, actions, server, endpoints, at
  most 8 per step (`DECLARE_SEND_MAX`): one batch in the `rt.started` step, then one batch per `clock.tick`.
  `root_settle` runs turns only until `settled()`, which is true as soon as `drvloop_wait_ms > 0`. That is the
  first turn after the key fetch, still inside the first second, so only two batches (16 rows) have gone out.
  `check_endpoints` then finds no accepted endpoint row and exits 1 with `the tool table is invalid: no endpoint`.
- **Scenario.** The club's Front table in phase 4, with `people`, `reservations` and the other families plus their
  roughly 99 actions, is well over 15 rows before `/mcp`. The first start on a new `events.raw` exits 1. Accepted
  rows survive a start (T557), so each further attempt advances about 16 rows, and the binary starts only after
  about 14 restarts. Today's table (14 rows, T605d) passes, but only by 2 rows. The demo (5 rows) passes.
- **Why it is wrong.** 7.2 step 6 makes "no accepted endpoint row" a fatal table error. D7's pacing makes a valid
  table look invalid. The operator is told the table is invalid when it is not.
- **Smallest fix.** Either change of these two would do:
  - Scan the endpoint rows, then the server row, first in `scan()` (`declare_send.c`). Then `/mcp` goes out in the
    `rt.started` batch of every start.
  - Have `root_settle` keep turning until the endpoint table holds an accepted endpoint row or Front's
    `declare.progress` has nothing unsent, bounded by a time limit (for example 64 s of ticks).

  The first change is one loop order and also makes requests answerable sooner after any table change.
- **Test.** `root_start_test`: a Front table of 24 families, 30 actions, the server row and the endpoint row
  starts on a new file and serves.

**M2. In low space, a connection that is still being read is dropped without an answer after 10 s.**
`lib/drv/socket/src/socket_serve.c:19-23`, `socket_port.c:69-77,117`.

- **What the code does.** When the push mark is reached, the first framed request is pushed `FULL` and held, so
  `sock_holding` is true. From then on `sock_reads_now` is false, and every other slot in `READING` is frozen. In
  low space, `turn_driver` goes on to `rest()` (line 117 rests when holding *and* `low_space`). The rest is the
  socket's own time, which `charge()` does not add back. The frozen slot's 10-second request deadline therefore
  runs out while the driver is not allowed to read it, and `serve_reading` calls `sock_drop`. The connection is
  closed with no answer and nothing is pushed.
- **Scenario.**
  1. Two clients connect within one turn while free space crosses `P`.
  2. Client A's request is framed and held. Client B was accepted in the same turn, but its bytes are not
     complete yet.
  3. Low space lasts more than 10 s.
  4. B is dropped silently. When space returns, only A is served.
- **The same mechanism on waiting slots.** Below `S` no step runs, while the socket's 110-second hold on `WAITING`
  slots keeps counting in socket time. When low space lasts more than 110 s, every pushed request's connection is
  closed with `TIMEOUT` and no answer. Its step can still run once space returns, so the tool's effect happens
  while the client saw only a dropped connection.
- **Why it is wrong.** D13 says the read, send and drain deadlines "count only time in which it could act". D22
  and D34 say that while an input is held the driver "accepts and reads nothing" and that no input is lost. 9
  item 6 says the server "takes no new request and loses none". The exit test (`space_test.c`) keeps low space for
  only 5 s and has the second client in the backlog, not mid-read, so it cannot see this.
- **Smallest fix.**
  - In `charge()`, or at the top of `serve_reading`, do not count time for `READING` slots while
    `sock_reads_now` is false: carry the deadline forward by the turn's elapsed time, as away time is carried.
  - For the hold, either count it only while steps run, or state in 9 item 6 and 1.2 that low space longer than
    110 s drops connections that were already waiting.
- **Test.** In `lib/drv/socket` on `socket_kit`: `a_slot_mid_read_survives_a_held_input_longer_than_the_request_deadline`.
  In `apps/demo/root/tests/space_test.c`: a client whose request straddles the onset of low space, with low space
  lasting 15 s, is answered.

## Minor

- **m1. A refused Front step whose input is `http.refused` gets no 500**
  (`socket_send.c:131-135`; demo Front outlets).
  - The socket learns `request_seq` only from the `http.received` outlet, and `http.refused` is not an outlet. If a
    step whose input is `http.refused` is refused (any handler of `http.route` or `signin.check` breaking its
    contract), the client waits until the 110-second hold closes the connection with no answer.
  - D26 says "a refused Front step whose input was a request gets today's bare 500". D10 calls `http.refused` a
    request event.
  - Fix: make `http.refused` an outlet of Front and record its `seq` in `sock_take_received`. Alternatively,
    narrow D26 to `http.received`.
- **m2. A late refusal of a `caller.ask` can turn a resumed call into an internal failure**
  (`mcpserve_fold.c:133-136`).
  - `mcpserve_calls_on_step_refused` marks a call `refused` when `ask_seq` matches, whatever the call's state.
    `ask_seq` is kept after `mcpserve.resumed {SENT}`.
  - Scenario:
    1. Call B parks on email `e` and its ask X goes out.
    2. A `caller.known` for `e` arrives from another flow (an add announced by `people`) and resumes B.
    3. The directory system's step for X is refused, and the refusal is routed back.
    4. B is marked refused, and the next tick answers "internal failure" while B's envelope is already executing
       in the tool system. The tool's later `call.reply` is then dropped.
  - Fix: mark only calls whose `pending.state` is `MCPSERVE_PARKED`, or clear `ask_seq` in the fold of
    `mcpserve.resumed`.
  - The opposite case is milder. The asker's call is removed by `http.closed` before its ask's refusal arrives. The
    other calls parked on that email are then not marked, and they get the 100-second unknown-outcome text instead
    of the internal-failure text (6.4 row 6).
- **m3. A Retry-After hold on the key fetch survives a restart.**
  - `outcall_calls_on_started` (`outcall_fold.c:104-107`) keeps `services[].hold_left_s`, as 3.8 says.
  - A key fetch answered `429` with `Retry-After: 3600` therefore holds service 1 for up to an hour across a
    restart. The `signin.issuer` fetch after the start stays queued, and every signed call is `NO_KEYS` for that
    hour.
  - D25, 6.5 and J5 promise "a fetch after every start, tokens `NO_KEYS` until it succeeds". Today a restart
    fetches at once, because `keysync` keeps its back-off in memory.
  - This is a conflict between two parts of the design. The designer should decide: either clear service holds at
    `rt.started`, or state the hour and add it to 1.2.
- **m4. Drivers drop answers, although D22 says "a driver never drops an input".**
  - `blobs_answer` drops an `io.blob_stored` when 16 are pending (`blobs_answer.c:30`). The README documents this,
    with the owner's deadline as the cover.
  - The HTTPS driver's `answer_now` drops the `AGAIN`/`BUSY` answer while another answer is held
    (`https_queue.c:73-76`).
  - Both are covered by the waiting module's deadline (V1). D22 should say so, or the drivers should queue those
    answers.
- **m5. The drop binding is counted but never reported** (`root_internal.h:134`). AO2 says "the drop is counted on
  the operator line". `root_memory.dropped` is read only by tests, and no line ever prints it. Either print it (for
  example once at exit, or on the serving line) or correct AO2 and 4.12.
- **m6. A failed push stops the host, and the root then reports `NOT_OPEN` instead of the cause.**
  - `drvport.c:8-12` closes the host and keeps the `evhost_rc` in a local variable. `turn_drivers` then sees a
    closed host and records `EVHOST_NOT_OPEN` (`drvloop_run.c:72`), so the root prints `the host stopped: NOT_OPEN`.
  - That is what hid `EVHOST_NOT_INPUT` in AV1's case.
  - Fix: store the push result in the inlet (`drv_inlet.last_rc`) and let the loop report it.
- **m7. A slow-reading client can stall the whole host for up to 10 s per answer.**
  - `sock_take_send` calls `make_room`, which blocks in `wait_writable` inside the host's delivery
    (`socket_send.c:64-80,99`) until the slot's 10-second send deadline.
  - During that time no step runs and no tick is pushed. The HTTPS queue's 5-second start-by also expires, and
    queued requests come back `TIMEOUT`.
  - 4.2 accepted the writable wait in `rest()`, not inside a delivery. Fix: on a full send buffer, keep the part
    in a per-slot overflow or end the answer with `SEND_FAILED`, and never block inside `take`.
- **m8. Test gaps.**
  - No root test starts a table whose endpoint row is outside the first two batches (M1).
  - The low-space exit test (9 item 6) holds space for 5 s, with no client mid-read and no `WAITING` call past
    110 s (M2).
  - No test refuses a Front step on `http.refused` (m1).
  - No `mcpserve` test sends a routed refusal of an ask after the parked call was resumed (m2).
  - No `hostsim` test restarts during a key-fetch hold (m3).
  - Crash points cover only the data file's writes: the exit item 3 test crashes at each `simfs` write of the data
    place. No crash falls inside the HTTPS exchange or a blob write while an answer is held in a driver's inlet.
    This is the V1 loss case at the application level. 6.7 says it is settled by `rt.started`, but no end-to-end
    test shows it for the key fetch.
  - `mcpserve.reply`'s bench folds `mcpserve.calls` through a mirror fixture (`reply_fixture.c`), not
    `mcpserve.serve`'s fold. Only the application tests run both together. That is accepted in T554, and listed
    here only because the stash logic (`mcpserve_fold.c:57-64`, an envelope folded before its pending) is
    exercised by the mirror as written, not by the real fold, in the reply's own tests.

## Areas found clean

1. **Request path and exactly-once.**
   - `http.route` and `mcpserve.serve` answer an `http.received` disjointly. Both use one `httproute_match` over one
     table in one step: 503 when time is unknown, 404 or 405 otherwise, and serve only on `HTTPROUTE_SERVE` with an
     MCP row.
   - Every branch of `mcpserve_take_call`, `mcpserve_park` and `mcpserve_send_now` either emits the envelope and
     the pending in one step or answers.
   - A conversation opens only in the fold of `mcpserve.pending` and closes only in the fold of the subsystem's own
     `http.send` with `last`. `http.closed` and `rt.started` only remove it, which matches 3.11.
   - `mcpserve.reply` answers only a call that is `SENT` and not `refused`, once, and the `last` fold closes it.
     A repeated or unasked `call.reply` finds no call.
   - The tick handlers of serve and reply use the same `ends_at`/`due` predicate on the same pre-fold state, so a
     parked call is never both resumed and timed out in one tick.
   - Refusals:
     - A routed refusal of an envelope is matched by `envelope_seq`, including the stash for an envelope folded
       before its pending, and answered once at the next tick.
     - A refused Front step on `http.received` gets the socket's 500, because `request_seq` is learned from the
       outlet that precedes the refusal in file order.
     - Under AE4 a refused tick step leaves `left_s` at 0, and the next tick answers.
   - `most` limits: the largest emits fit their limits (5 parts for a 262,400-byte answer, 4 for a reply, 1 per
     timeout). I found no client-reachable refusal.
2. **Waits for a driver's answer (D37, V1, V2).**
   - `outcall.queue`:
     - At `rt.started`, every awaited call ends `UNKNOWN`; queued calls and calls marked for repeat stay, as W2 and
       3.8 say.
     - `lost_left_s` ends a call `LOST`. A late or second result finds no awaited slot.
     - `done_closes` matches by call, service, operation and attempts.
     - A refused `rt.started` step leaves calls flying until `LOST`.
   - `signin.fetch`:
     - It acts only on its own `go_seq`, which `rt.started` clears, so an `AGAIN` answer after a restart changes
       nothing.
     - An in-flight fetch ends on the queue's `UNKNOWN` done in the `rt.started` step, before the root's
       `signin.issuer` starts the next fetch.
   - The HTTPS driver never performs a request delivered `again`, and `blobs`, `socket` and `console` drop it.
3. **Secrets.**
   - The edge copies kid, email and claim below `EDGE_TAIL_ROOM` before it wipes the work area. It wipes the frame,
     which holds the token, on every return, and the socket zeroes read and event buffers on every push and close.
   - The HTTPS fill indexes the host's configured and captured secrets plus the filled forms. The work area, the
     index and the answer buffer are wiped on every path. An unusable index fails closed (`cred_index_finds`
     returns true).
   - Bodies are echo-checked before both the inline and the blob store, and plain fields before the capture is
     kept. Only host and length reach the refusal line.
   - The root calls `secrets_forget` and wipes `access` and `why` in `finish()` on every exit after the load, and
     `secrets_load` wipes on failure.
   - I found no secret byte reaching an event, a line or an answer.
4. **Stored values (T1).**
   - Every fold I read bounds what it reads from state before it indexes or does arithmetic:
     - `mcpserve.calls` (`pending_sound`, `lengths_fit`);
     - the reply mirror;
     - `outcall` (`outcall_count` clamps, saturating counts);
     - `declare.progress` (`declare_place_of`);
     - `caller.emails` (`caller_held_count`, email caps);
     - `signin.keys` and the limiter (whole records, clamped window);
     - `signin.pace` (issuer bytes);
     - `call.starts`.
   - Handlers re-check stored lengths before they slice tails (`mcpserve_call_parts`, `reply_call_parts`,
     `mcpserve_parts_of`).
5. **The root.**
   - The order is: parse, load, access check, application check, wire, open the data directory, lock, open the
     blob directory, drivers, open, outlet check, issuer, settle, endpoint check, listen. That matches 7.2 except
     M1.
   - The drop binding refuses Front's input kinds and every driven entry (T551b).
   - The push mark and the drain bound follow 7.3's formula.
6. Style and the merged limits were not reviewed.
