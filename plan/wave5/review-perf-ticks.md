# Review R507: `plan/wave5/perf-ticks.md` (T2, ticks on request), read under ruling BI

*2026-12-05 · read-only on `wave5` b1a612c · checked against the code, rulings A–BI, `port.md`, `host.md`, `runtime.md`.
The design as written has L1 (heartbeat), L4 (first-turn tick) and L5 (retry tick). BI3 removes all three, so
this review judges M1–M4 and section 5.2 with nothing that bounds a forgotten wake.*

**Verdict: reject in this form.** M1–M4 can be kept, but section 5.2's proof leaned on L1, L4 and L5, and BI
removes them. Without them, three paths leave a wait open with no wake for good: a refused tick step, a restart,
and a wait opened from another subsystem or system. The code cannot express any of the three fixes today. A revision
must name every opening path and every `rt.started` duty, and state an invariant that can be checked. It should also
take the base-second fix below.

## BLOCKER

**B1. After BI3 a refused tick step stops the clock of its binding for good, and no module can post the retry.**
- Rests on: design L5 (dropped by BI3); BI3 ("posts a wake in its `rt.step_refused` step"); `runtime.md` 5586 and
  4407 (finding 13 after T516c). A module may handle `rt.step_refused` "only as a refusal routed back to it". A
  refused driver input is stored with its refusal record in the system that refused it. That record is an outlet
  there and is never stepped with handlers (`runtime.md` table after 5229, column "Driver input").
- Sequence: Front ticks at second s for `mcpserve`'s 100 s wait. Some handler of the tick cascade breaks its
  contract (for example `outcall` emitting past `most`). Under AE4 the tick is folded (counts drop, `fresh`
  clears) and every output is dropped, every module's `clock.wake` with it. No module of Front runs in a step of
  that refusal, so Front gets no tick until an unrelated step posts a wake: under M2 the next HTTP request, which
  could come days later. Meanwhile every open call misses its 100 s answer and the socket closes it with `TIMEOUT`
  at 110 s.
- The same for a refused `rt.started` step: it is per system, so one module's defect there drops every module's
  wakes in that system for the life of the process.
- Fix, a ruling on one of: (a) a driver retry for refused tick and start steps, which amends BI3. This is L5
  corrected: `rt.step_refused` is kind 0 per system, so it re-ticks every binding of the system; the design's "the
  tick kind's `rt.step_refused` outlet" does not exist. (b) Step a local refusal record with handlers, a runtime
  change: the step budget (finding 24), replay's `end_step`, the refold, and a rule that stops a refusal of that
  step from looping. Until then no module can satisfy BI3's third sentence.

**B2. Waits are opened from another subsystem or system, and a module there cannot wake this binding.**
- Rests on: `port.md` D20; L3 (a wake maps to the binding of its own subsystem); host D36 (no handler bind across
  subsystems).
- `sync.run_wanted` is emitted by Outside `sync` and folded by `d1_sync` (`d1_sync_fold_marks.c:36`), by
  `icash_sync` and by viva. These modules only fold it ("fold-only bind", D20) and have no handler of it.
- `signin.fetch_now` is folded only by Front's pace (`fetch_glue.c:54`, `signin_fetch_fold.c:17`) and is routed
  from Outside.
- Sequence: an operator calls `sync.run`; the folds zero every d1 stream count and set `asked`. The `sync` module's
  wake can only tick the `sync` binding, so d1 runs at its next own wake (at most 60 s), viva at its next (900 s or
  more), and the key fetch at Front's next tick (under BI the next hourly pace wake or the next request). Today
  each runs in the next second (port D23: "react at the next second").
- 7.2's sentence "Open waits only by folds of your own records (AE1)" contradicts D20, so AE1 is not universal in
  the merged design.
- Fix, either of:
  - `clock.wake` names a target subsystem of its own system (an outlet bound per target), plus a routed form
    for `fetch_now`.
  - Every such record gets a handler in the receiving subsystem that posts the wake. That needs a D36 exception
    for a handler of a foreign kind.

  The inventory must list these openings.

**B3. After a crash only `rt.started` steps rebuild the driver's pending wakes, and 15 of the 18 consumers have
no `rt.started` handler.**
- Rests on: BI3 (no first-turn tick); `lib/drv/loop/README.md` "One run"; D23. Only the last group's outlets are
  redelivered, with `again` true, and a driver never performs an `again` delivery.
- The driver's due table is memory only. A wake committed in any earlier group is gone after a restart.
- Only `declare_on_started`, `outcall_on_started` and `people_on_started` handle `rt.started` among consumers.
- The others need one:
  - `signin.fetch`: its pace ages survive the start.
  - `d1_sync` and `icash_sync`: their start folds zero the stream counts, so each must post a wake of 1.
  - `d1_parse`, `icash_parse_menu` and `icash_parse_receipts`: their open walks survive.
  - `resv`, `shifts`, `labourwatch`, `payreq`, `monthcheck` and `watch`.
- `mcpserve`, `mcpserve.reply` and `signin` need none (their start folds clear every wait).
- Each new handler must compute the wake from the state its start fold will leave. It sees the state before that
  fold (`runtime.md` 5233), so it must apply the same function the fold applies, as host D18 asks.
- Sequence: `signin.fetch` posts a 3,600 s wake and the process restarts. Front has no open call; without the
  first-turn tick and a started handler, Front is never ticked again while idle. Keys pass 86,400 s unfetched and
  `age_s` freezes, because nothing ticks. That fails open against AF1: every token stays trusted on the stale
  store.
- Fix: before the switch, every consumer gets a started handler under rule M5 ("in your `rt.started` step, post
  the least wake of the state after your start fold"). Test it with `evtest_kit_start`. State in the clock driver
  that wakes delivered with `again` true are ignored, and that the started wakes come in during `evhost_open`,
  before the driver's first turn.

## MAJOR

**M1. The base second of a wake is its delivery, not the tick it counts from, so each wake in a chain is about one
second late.**
- Rests on: L3 ("delivered at second N"). In `drvloop_run.c` 39 the last driver (the socket) blocks for
  `drvloop_wait_ms` after the ticks are pushed and before `run_bounded`. With a tick in the inbox that is up to
  the next second (`drvloop_tick_wait`). Outlets go out only after their group's COMMIT.
- Sequence: a tick pushed at s is stepped at about s+0.99 and its wake {60} delivered at s+1.0x, so N = s+1. The
  tick comes at s+61 with `missed` 59; the fold lowers the count by 60, so the period fires at s+61, not s+60. A
  d1 60 s period drifts to 61 s, fewer polls a day than the differential fuzz expects. `mcpserve`'s wait (M2 tick
  at s+1, then 100 s) answers at 102 s, not 101 s. Under load, a tick waiting in an inbox behind 32 steps adds
  more.
- The differential fuzz of section 6 uses a model clock with no delivery delay, so it cannot see this. The claim
  "every deadline keeps its exact second" (0.3, 5.1) is false.
- Fix: the tick carries the driver's second (today's `reserved`, renamed `at_s`); the module folds it (D39 already
  folds every tick) and posts `clock.wake {from_s, after_s}`; the driver schedules at `from_s + after_s`, or N+1
  when that second has passed; a `from_s` older than the process's first tick counts as now.

  This also gives BI4 a log a reader can check (M6).

**M2. The inventory leaves out openings and continuations that exist in the code.** Each one below stalls once the
heartbeat is gone.
- **`declare` continuation.** `declare_send.c`: `DECLARE_SEND_MAX` is 8 (`declare.h:13`), and rows not yet
  `current` are owed on the next tick. A table larger than 8 rows is sent 8 a second today. Without a wake of 1,
  the remaining rows wait for the 60 s re-send wake, 8 rows a minute. Front's `endpoints.table` stays incomplete
  for minutes after a start, so callers get refusals for tools that exist.
- **`declare` refused rows.** `declare_fold.c:43`: the fold of a routed `rt.step_refused` (an input) sets
  `refused`, and the next tick re-sends. No handler exists to post the wake.
- **`mcpserve.reply` internal failure after a routed refusal.** Section 5.1 says "M2 on the refusal's step". No Front
  module handles `rt.step_refused`. Only `mcpserve_fold.c:127` and `declare_fold.c:43` fold it, so the failure
  is answered at the call's own 100 s wake (`reply_calls.c:22`) instead of the next second. The same holds for
  `refuse_parked_like`. Fix: a handler of the routed refusal in `mcpserve.reply` that posts wake 1, which T516c
  allows.
- **`outcall`.** The queue is opened by the fold of `outcall.want`, a record other modules emit (`signin.fetch`
  `start`, `d1_sync`, `icash_sync`). A ready want is sent only in a tick step, and only when `ev_time_known`
  (`outcall_on.c:58`). The emitter's tick handler does not see the want's fold, and `outcall`'s own tick handler
  in that step saw the state before it. The wake must come from `outcall_on_want`, which exists, and the design
  must say so. With the wall clock unsynced, a ready want then asks for a tick every second for as long as the
  clock is unknown.
- **`d1_sync` and `icash_sync` `pull_again`.** `d1_parse_on.c:103` and `icash_parse_menu_refused.c:72` emit
  `pull_again` from a routed-refusal handler. Its fold zeroes the stream count. The parse modules must post the
  wake; the inventory says only "1 while walking".
- **`signin.fetch` starts outside tick steps.** `fetch_on_keys_wanted` and `fetch_on_issuer` start fetches in
  non-tick steps (`signin_fetch_on.c:35`, 46). The step must post a wake of 1 for `outcall`'s go, through
  `outcall_on_want` as above.

**M3. M4 ("folds do not change") is false. Ages reset outside a tick step have no `fresh`, so sparse ticks add the
seconds before the reset.**
- Rests on: host D18 (a count set outside a tick step starts at the next tick, with `fresh`).
  `signin_fetch_fold.c:26` and 36 (`start_age_s`, `ok_age_s` and `failure_age_s` set to 0) and `signin_fold.c:31`
  (`age_s = 0`) have no `fresh`. Today the error is at most one second; under sparse ticks it is the whole gap to
  the binding's previous tick.
- Sequence: Front has been idle for 3,000 s. A request carries a token with an unknown `kid`;
  `fetch_on_keys_wanted` starts fetch 1 and sets `start_age_s` = 0. The next tick (the `outcall` go, one second
  later) has `missed` of about 3,000, so `start_age_s` becomes about 3,000. When fetch 1 ends,
  `signin_pace_may_trigger` (60 s gap) already holds, and a second unknown-`kid` token, which a caller controls,
  starts fetch 2 at once.
- The trigger gap and the back-off are cut by an amount a caller can steer. The key age is overcounted by the same
  gap. That errs on the safe side, but it makes the AF1 line of section 4 ("exact at every tick") wrong.
- Fix: a `fresh` mark on every count or age set outside a tick step (`signin` keys, `signin.fetch` pace). Add a
  column "has `fresh`" to the inventory, and a test `a_reset_between_sparse_ticks_counts_from_the_next_tick` per
  module.

**M4. With the wall clock unknown or jumping, data-time modules stop.**
- Rests on: M3 ("if the time is unknown it emits nothing, and the heartbeat comes"); BI3 (no heartbeat).
- Sequence: the host boots and the wall clock syncs 20 s later. Every watcher (`payreq`, `monthcheck`, `watch`,
  `labourwatch`, `shifts`) handles its start or tick step with `time_us` = `INT64_MIN` and posts nothing, so day
  rules never run for the life of the process.
- A wall step (NTP, daylight saving) moves the next local day by the step; 5.1's "within a second" assumes none.
- Fix: M3 posts a retry wake (for example 60 s) while the time is unknown, and every data-time wake is capped,
  for example at 3,600 s, so that a wall step is seen within the cap. A cap of 600 s still keeps the
  "within a minute" day rules late by up to 10 minutes, so the lead must rule on the bound.

**M5. A forgotten wake is now unbounded, and the proof plan does not check for one.**
- Rests on: section 6 (the differential fuzz is per module and fed only from that module's own wakes); BI4.
- The fuzz does not cover: one module's tick clearing another module's wake in the same binding (L2 "clears
  `due_s`"), so each module must post again in every tick step; openings across subsystems and systems (B2) and
  routed refusals (M2); refused steps (B1) and restarts (B3); delivery delay (M1) and an unknown wall clock (M4);
  emit failures, where handlers return before posting on `NULL` reads or a failed emit (`reply_on.c:39`,
  `outcall_on.c:57`, `declare_send.c` `going`).
- For `mcpserve`, a lost wake turns "outcome unknown" at 100 s into a socket `TIMEOUT` at 110 s, and the call stays
  open in state until some other Front tick.
- Fix, all of these required:
  - (i) Every module folds its own `clock.wake` into a `wake_left_s` that the next tick of the binding clears.
    The invariant is then a property of state: "every open wait has a pending wake at or before its end". Check
    it after every step in every module's fuzz and in the kit. This is BI4 made checkable (more under Q2).
  - (ii) A whole-application fuzz under `hostsim`, dense against wake-driven ticks, with delivery delay, refused
    steps, restarts and an unknown wall clock. It passes on the same replies and the same records other than
    ticks and wakes, with seconds allowed to differ only as M1's fix permits.
  - (iii) Fail closed: the socket's hold `TIMEOUT` on a call that `mcpserve` still holds open is stored and
    counted. Parity, bench and the demo exit fail on any such count.
  - (iv) A periodic wake the owner's words allow: a small `clock.keep` module per system that posts 600 s in every
    tick step. It gives the liveness record BI4 asks for, and a 600 s ceiling on forgotten wakes in places other
    than Front.

**M6. Replay proves nothing about the schedule.**
- Rests on: section 3, row "Replay". Replay re-runs steps from the stored ticks and compares the wakes it
  re-emits. A driver that drops or delays a wake leaves a log that replays `SAME`.
- Fix: with M1's `at_s` and `from_s`, a log check (in replay or `tools/lake`, failing closed in tests) that every
  wake is answered. For every wake, the binding's next tick has `at_s` ≤ `from_s + after_s`, or the module posted
  again in a step in between. A tick that names the wake seq it answers also works.

**M7. Migration steps 1 to 3 cannot be "no behaviour change" under BI, and the list of broken tests is short.**
- Rests on: 7.1 (heartbeat 1 s as the transition), which BI3 forbids as a rule of the driver.
- Order under BI: the modules post wakes while ticks are still dense, with M5's invariant tested on dense ticks;
  then one switch per application removes the dense schedule. Library modules are shared by `apps/demo` and
  `apps/club`, so both switch together or the library stays dual.
- Merged tests that break and are not listed: `apps/demo/root/tests/idle_test.c`
  (`an_idle_server_appends_only_ticks_and_hourly_fetches`: at least 2 ticks a second) and `bytes_test.c`;
  `tools/parity/new/tests/new_clock_test.c` (counts ticks with `missed` 0), `new_run_test.c`, `newkit.c`;
  `lib/sim/hostsim/tests` (`hostsim_life_test.c`, `j1_front.c`, `j1_tools.c`); `apps/demo/exit/tests`
  (`exit_model.c`, `converted_test.c`, `import_test.c`); `apps/demo/app/tests/served_wiring_test.c`;
  `apps/club/app/tests/club_kit.c`; `tools/bench/phase3/tests` (`test_eventfile.py`, `test_cases.py`,
  `phase3_plan_test.c`); `tools/bench/perf/tests` (`perf_drive_test.c`, `test_attribute.py`);
  `tools/convert/venue/tests/venue_fuzz_app.c`; the drvloop tests that pin the first-turn tick and dense
  schedules (`drvloop_tick_test`, `drvloop_flood*`, `drvloop_long_test`).
- To verify: `clock_library` gains an entry at step 1. If the plan digest covers library heads (`evcat` chains a
  library "under its own name"), `small.raw` must be regenerated at step 1 under BF2, not at step 9.

## MINOR

- **m1. L2 with a monotonic clock that steps back.** `missed = N − last_s − 1` with N ≤ `last_s` wraps to about
  4e9, so every count ends and every age saturates. Today `seconds_due` returns 0. Rule: no tick while
  N ≤ `last_s`.
- **m2. A held tick (W6).** Under sparse ticks it must add every elapsed second, not only due ones. "Adds seconds
  as today" is ambiguous. Restate the invariant `every_second_counts_once_over_a_long_run_with_full_and_low_space`
  as "per binding, the sum of `1 + missed` equals the seconds from the first to the last tick". `last_s[i]` is the
  second the held tick covers, not the second it went in.
- **m3. BI1 "answers each wake with a `clock.tick`" must coalesce.** Two wakes due in one second must give one tick
  per binding, because a tick counts at least 1 second. Two ticks in one second double-count every wait of the
  binding.
- **m4. M2's "unless a wait is already `fresh`".** It holds only if `fresh` implies a wake is pending. An input fold
  (`signin` limiter on `http.received`, `signin_fold.c:44`) sets `fresh` in a refused step whose wake was dropped,
  and a later step then posts nothing. Base the exception on the folded `wake_left_s` of M5(i) instead.
- **m5. The signature of `<m>_least_s(state)` (7.2) is wrong for tick steps.** The handler sees the state before
  the tick's fold and before folds of records emitted in the same step. It must take the tick's `missed` and
  apply the `fresh` rule. Waits opened by records of the same step must be woken by a handler of the opening
  record (M2 above).
- **m6. `clock.wake` must not carry a bounded range.** An out-of-range emit refuses the whole step (`EV_REFUSED_INVALID_EMIT`)
  and drops its real outputs. Saturate in the driver, as `wake_after_is_saturated_not_refused` says.
- **m7. Port D23 and host D18 drop "an extra tick after a writing request" (N5).** M2 brings back a tick in the next
  second after every request that opens an `mcpserve` call. It needs a ruling: say why N5's reason does not apply.
- **m8. Section 4 says "at 60 s it would cost 1.27 MB"; section 8 says 1,534,416 bytes.** 1.27 MB is the heartbeat
  alone (880 × 1,440).
- **m9. Section 8 undercounts Outside.** Each poll needs at least three tick steps, not one: the poll tick, the
  next-second tick for `outcall`'s go (a want goes out only on a tick), and the stale 15 s lost-wake tick (L3
  never cancels a wake). On top comes one tick per parse slice (`d1_parse` and the `icash` parsers continue on
  ticks). Phase 3's hourly key fetch adds at least 2 ticks an hour.

## Figures recomputed (from `perf.md`: 56 bytes a record, 40 a COMMIT)

| Row | Recomputed | Design |
|---|---|---|
| today | 1,296,000 × 56 + 86,400 × 40 = 76,032,000 | 76,032,000, agrees |
| (c) 600 s | (3,516 + 15 × 144 = 5,676) × 56 + (1,758 + 144) × 40 = 317,856 + 76,080 = 393,936 | agrees |
| phase 3 under (c) | (432 + 24 + 24 = 480) × 56 + 168 × 40 = 26,880 + 6,720 = 33,600 | agrees |
| (b), with m9's floor | (1,758 + 2 × 1,728) × 2 = 10,428 records, 5,214 groups: 583,968 + 208,560 = 792,528 bytes, 10,428 syncs | 267,216 bytes, 3,516 syncs |

The arithmetic is right; m9's undercount is in the inputs. Under BI the (c) rows do not apply: the idle figure is
(b) plus whatever M5(iv) posts.

## (a) Who can post its own wake at `rt.started` and after a refused tick step

| Consumer | Tick handler | `rt.started` handler | Handler of a local refusal | Needed |
|---|---|---|---|---|
| `mcpserve`, `mcpserve.reply` | yes | no (start fold clears calls) | impossible (`runtime.md` 5586) | refusal: B1; routed refusal: new handler (M2) |
| `declare` | yes | yes | impossible | post 1 at start (continuation) |
| `outcall` | yes | yes | impossible | post 1 if wants are queued (W2) |
| `signin` (keys, limiter) | no: folds only | no (start folds clear) | impossible | tick handler (design), `fresh` (M3) |
| `signin.fetch` | yes | no: fold only | impossible | started handler (B3), `fetch_now` (B2) |
| `people` | yes | yes | impossible | post 1 unless `done` |
| `resv`, `shifts`, `labourwatch`, `payreq`, `monthcheck`, `watch` | yes | no | impossible (their existing refusal handlers take routed ones only) | started handler; M4 retry |
| `d1_sync`, `icash_sync` | yes | no: fold only (zeroes the periods) | impossible | started handler posting 1; `run_wanted` (B2) |
| `d1_parse`, `icash_parse_*` | yes | no | impossible | started handler while walking |

T516c lets a module handle only a refusal routed back to it. AE4 folds the refused tick, so counts move on, but
nothing can then post a wake. That is B1.

## (b) The invariant per module, and where it is hardest

Invariant I(m): after every step of the binding, for every open wait w of m, with its end computed from state
under D18's `fresh` rule, m has posted a wake since the binding's last tick with `from_s + after_s` ≤ end(w). A
continuation counts as a wait ending in 1 s. Folding the module's own wakes (M5(i)) turns I(m) into a check on
state that the kit and the fuzz can run after every step.

Where it is hardest to hold: openings from other modules, subsystems or systems (B2, M2: `outcall.want`,
`pull_again`, `run_wanted`, `fetch_now`, routed refusals), where no single module's fuzz sees both ends; refused
steps (B1) and the start step (B3); emit-failure early returns; an unknown wall clock (M4); table-full paths
(`mcpserve` `full`, the `outcall` queue).

## (c) Readers of a clock port in the product today, and what BI2 means for each

| Reader | Port, use | Under BI2 |
|---|---|---|
| `lib/drv/loop` (`drvloop.c:93`, `drvloop_ticks.c`) | monotonic: the tick schedule | becomes the clock driver |
| `lib/rt/evhost` (`evhost_group.c:13` `evhost_wall_stamp`) | wall: every step's `time_us`, which `outcall` go, the watchers and `signin` fetch time read | must stay ("host stamps time"); share the clock driver's port object, or rule it an exception |
| `lib/drv/socket` (`socket_read.c:8`; `sock_now`) | wall: `now_utc` for the token's `exp` and `nbf` before the push; monotonic: read, 110 s hold and send deadlines | I/O deadlines stay driver-local on the mocked port; the token check needs the wall at receipt |
| `lib/drv/https` (`https_serve.c:16` start-by; `wall_unsynced`) | monotonic deadlines; wall to refuse when unsynced | stays; deadlines are I/O, not module time |
| `lib/io/httpsx` (`httpsx.c:75`, 96; `memo.c:87`), `lib/io/tls_stream` (`bio.c:16`, `tls_stream.c:273`), `lib/io/posix_net` (`net.c:33`, 100) | monotonic I/O deadlines; wall for certificate validity | stays below the drivers; already behind ports |
| `lib/drv/root` (`root_run.c:83`) | monotonic: rate of the low-space message | trivial; may stay |
| `lib/io/posix_clock` | the production ports | the only real reader once BI2 is read as "only through ports" |

Recommended reading of BI2: module-visible time (ticks and step stamps) comes from one clock source, and every
other reader uses the same mockable port. Moving the socket and TLS deadlines into events would store every I/O
timeout for nothing.

## (d) A crash between a stored `clock.wake` and its tick

Nothing rebuilds the pending wakes except `rt.started` handlers. Redelivery covers only the last group, with
`again` true, and D23 says it is not performed. B3 lists the handlers that are missing. Rule L4 would have been
enough; BI3 removes it.

## Questions the lead must rule on

1. B1: a driver retry tick after a refused tick or start step (amends BI3), or stepped local refusals (a runtime
   change)?
2. B2: may `clock.wake` name another subsystem, and may a routed record carry a wake, or does D36 gain an exception?
3. M1: the tick carries `at_s` and the wake `from_s`: accept the catalog change (every lock listing `clock.tick`)?
4. M5(iv): a `clock.keep` module per system with 600 s, as the liveness record of BI4? Which systems?
5. M4: the retry and cap for data-time wakes while the wall clock is unknown or steps.
6. BI2: is the host's wall stamp an exception, and do driver I/O deadlines stay driver-local?
7. M7: does one switch per application, with `apps/demo` and `apps/club` sharing library modules, satisfy H3?
8. m7: does N5 still forbid the M2 tick after a write?
