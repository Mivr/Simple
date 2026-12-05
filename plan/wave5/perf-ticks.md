# Time on request: wakes and one clock driver (T2), revision 2 (P704e)

*2026-12-05 · task P704e · design only · read on `wave5` bc1beff · under the owner's ruling BI and the lead's BJ1–BJ10,
answering review R507 (`review-perf-ticks.md`) · figures from `perf.md` (56 bytes a bare record, 40 a COMMIT)*

## 0. Decision

| | |
|---|---|
| Mechanism | **W: a wait ends on the tick that answers its own wake.** A module posts `clock.wake {after_s, from_s, ref, cancels}`. The clock driver (`lib/drv/clock`, the only module-visible reader of the clock) answers each wake once, with one `clock.tick` per binding and second whose tail names every wake it answers and that wake's due second. Waits hold the `seq` of their wake; no count-down, no `fresh`, no synchronising tick |
| Why not K | A count-down kept exact by `at_s`/`from_s` needs one synchronising tick after every request that opens a wait: +1 group and +2 syncs per isolated call (section 3). W needs none, keeps N5, names every answer in the log (BJ4), and removes M3 (ages) by construction |
| Per call | `people.update`: +144 bytes (one wake when `mcpserve` opens the call, one cancel when it closes it), +0 groups, +0 syncs: 2,298 bytes, 4.25 groups, 8.5 syncs a W1 call |
| Idle day | whole application **1.78 MB, 11,144 syncs** (today 76.0 MB, 172,800); 1.28 MB and 5,664 with O1 (outcall sends a ready want in its own step); phase 3 **80 KB, 384 syncs** (today 18.0 MB, 172,800). `clock.keep` (BJ8) is 317 KB and 288 syncs of the whole-application figure |
| Change | 19 modules (6 library modules changed, 1 new: `clock.keep`; 12 system modules), 18 catalogs (`clock` and the 17 that list it), 1 new driver, `lib/drv/loop`, `lib/drv/root`, `lib/rt/evwire` (one narrow exception), `lib/rt/evtest` (an invariant hook), 1 new log tool, 2 applications switched together; about 160 merged test files touch ticks (12.4) |

## 1. What BI and BJ fix, and where this revision answers

| Ruling | Rule here |
|---|---|
| BI1 a wake is an event, one driver answers | C1–C9 (2.2); `lib/drv/clock` (7) |
| BI2 only the clock driver reads the real clock | 7.3: every reader, both readings, their cost |
| BI3 no built-in schedule | C9: the driver ticks only for a pending wake; heartbeat, first-turn and dense ticks are gone; `clock.keep` is a module (8) |
| BI4 / BJ7 invariant over state | 6: one predicate per module, checked after every step |
| BJ1 refused tick step | C6: the driver re-delivers the answers of a binding when its system stores a local refusal; refused start: C7 |
| BJ2 openings from elsewhere | 5: the receiving module posts the wake; one exception to evwire finding 10 |
| BJ3 restart | M5, C8: every module posts in its `rt.started` step from its post-start state; `again` deliveries ignored |
| BJ4 log shows every answer | the tick's tail `{wake seq, due_s}`; `tools/clockcheck` (10) |
| BJ5 `fresh` | W has no counts; the "already pending" exception (M3) reads the folded pending wake |
| BJ6 data time | M4: 60 s while the wall clock is unknown, at most 3,600 s |
| BJ8 periodic module | `clock.keep` (8) |
| BJ9 order | 12 |
| BJ10 driver details | C2, C4, C5; no range on the wake |

## 2. Mechanism W

### 2.1 Records (the merged `clock.tick` changes in the form of rulings Z1–Z3)

| Entry | Fixed part | Tail | Notes |
|---|---|---|---|
| `clock.tick` (changed) | `missed u32` (as today: seconds since this binding's previous tick, minus one), `at_s u32` (was `reserved`: the driver's second, counted from the process's first second) | `answered[]`: `{seq u64, due_s u32, reserved u32}`, 16 bytes each, at most 64 | external, consumed; hash changes, so the `clock` lock and the 17 listing catalogs are produced again (Z1's reason: nothing in production) |
| `clock.wake` (new) | `after_s u32`, `from_s u32` (0: the second of delivery; else an `at_s` the module saw), `ref u32` (module-private: which wait), `reserved u32`, `cancels u64` (0, or the `seq` of an own earlier wake to drop) | none | an outlet of every subsystem that lists `clock`, bound to the clock driver; **no range** (BJ10, review m6): the driver saturates |

A bare tick with one answer is 72 bytes, a wake or a cancel 72 bytes.

### 2.2 The clock driver's rules

| # | Rule |
|---|---|
| C1 | A delivered `clock.wake` of the subsystem of binding `b` at second N with `cancels` 0 adds `{seq, due}` to `b`'s table, `due = base + max(1, after_s)`, `base = from_s` when the binding has ticked at `from_s` in this process, else N; saturating |
| C2 | Binding `b` gets a tick at second N > `last_s[b]` when an entry is due at or before N: one tick for all of them (review m3), its tail the due entries in due order (64 at most; the rest at N+1) |
| C3 | A wake with `cancels` ≠ 0 removes that entry of the same binding if it is still there; nothing else |
| C4 | No tick while the clock has not passed `last_s[b]` (review m1); a clock read backwards is held at `last_s[b]` |
| C5 | A held tick (full inbox, low space, W6) is offered again with every elapsed second in `missed` and `at_s` the second it covers; entries due meanwhile join its tail (review m2: per binding the sum of `1 + missed` is the seconds from the first to the last tick) |
| C6 | An entry leaves the table when its tick is pushed, but the driver keeps that tick's answers as `last_answered[b]`. When a local `rt.step_refused` of the binding's system is delivered (kind 0, origin 0; outlets are bound per system) before `b`'s next tick, the driver delivers a tick with `last_answered[b]` again at the next second (BJ1). The driver cannot tell which step was refused, since a push returns no `seq` (G1, unlike the socket under AX3), so a refused request step of that system also repeats the answers. Modules ignore an answer whose `seq` no wait holds |
| C7 | A refused `rt.started` step: its wakes were cut (`runtime.md`, "What a refused step stores"). The driver sees the local refusal; because the binding has no tick yet, C6 has nothing to repeat, and the driver gives each binding of that system one tick with an empty tail at the next second. Every tick handler re-posts orphans (M6). This is the one tick nobody asked for. It amends BI3 for the start alone and is listed for the owner; the alternative is that the root stops the server (exit code) on a refused start step |
| C8 | Outlets delivered with `again` true (the last group of the previous process) are ignored. The table is memory only and starts empty; the `rt.started` steps' wakes arrive with the open's deliveries, before the driver's first turn (BJ3) |
| C9 | Nothing else makes a tick: no heartbeat, no first-turn tick, no dense schedule after the switch (BI3). A table full at `wakes_per_binding` (application constant) stops the server with an operator line, as a broken host invariant would; each module's fuzz proves its pending wakes stay at or below its stated most (6) |

### 2.3 Module rules

| # | Rule |
|---|---|
| M1 | A wait (deadline, period, give-up, hold, age, continuation, data time) is a record in state: `{open, wake_seq, ref}`. It ends in the step whose tick's tail lists `wake_seq`; the handler acts and closes it by an own record (AE1), or posts a new wake for it |
| M2 | The step that opens a wait posts its wake (`from_s` 0, or the tick's `at_s` when the step is a tick step: chains do not drift, review M1). The fold of the module's own `clock.wake` (by `ref`) sets `wake_seq = head.seq`. A continuation posts `after_s` 1 |
| M3 | A step that closes a wait before its tick posts a cancel (`cancels = wake_seq`). A step may post nothing for a wait when the folded state already holds a pending wake of the same wait due no later than needed (BJ5: the exception rests on the folded wake, review m4) |
| M4 | Data time (a local day, an event start, a pull window): wake at the seconds until that time, at most 3,600; while the step's time is unknown, wake 60 (BJ6) |
| M5 | Every module whose waits survive a start posts, in its `rt.started` step, a wake for each, computed from the state its start fold leaves (the handler sees the state before that fold, `runtime.md` "a handler sees ..."; it applies the same function, host D18). The start fold sets every `wake_seq` to 0 |
| M6 | A tick handler re-posts every open wait whose `wake_seq` is 0 (orphans after C7, or after an emit failed in an earlier accepted step) |
| M7 | The fold of a tick marks `answered_by = tick seq` on the waits it lists; the fold of a local `rt.step_refused` whose `cause` is that tick clears the marks (AE4 folds a refused tick's input too, so the marks must be undone) |

**AE1 restated (BJ2).** A wait is opened only by a fold of a record its module emitted, or by a fold of a record that
another module emitted to it (a driver input, a record of its subsystem, a routed record, a fold-only bind), and then
only if the module also handles that record and posts the wake in that step. Section 5 lists every such path.

## 3. BJ4: the two choices

| | K: count-down kept exact (`at_s` on the tick, `from_s` on the wake) | **W: the wait ends on the tick of its own wake** |
|---|---|---|
| A wait opened in a non-tick step | needs the binding's next second as its base: a synchronising tick at N+1 (D18's `fresh`), or the base is unknown and the wait ends early by the gap | its wake's base is its delivery second (≤1 s after the step, D18's tolerance today); no extra tick |
| Isolated `people.update` | +72 (wake 1) +72 (sync tick) +40 (COMMIT) = **+184 bytes, +1 group, +2 syncs**: 10.5 syncs a call (+24%) | +72 (wake) +72 (cancel) = **+144 bytes, +0 groups, +0 syncs** |
| Under load (k calls a second) | one sync tick a second per binding: 2/k syncs a call, +72 bytes a call | +144 bytes a call, no tick unless a call reaches 100 s |
| A wait closed before its time | its wake stays; at the next tick every module re-posts its least count, so a stale due is dropped | cancel (M3); without it a stale tick per call at +100 s (+1 group, +2 syncs) and an unbounded table |
| Ages (AF1, fetch pace) | need `fresh` marks added (review M3) | are waits; nothing is counted |
| Log check | `at_s ≤ from_s + after_s` per chain; from-0 wakes not checkable | each wake `seq` is in exactly one tail, or cancelled; `due_s` vs `from_s + after_s` exact for anchored wakes |
| Driver state | one due per binding, cleared at each tick | a table of pending wakes per binding (C1–C3, C9) |
| Module change | small (keep D39 folds, add `fresh` and wakes) | larger: counts become waits in `mcpserve`, `declare`, `outcall`, `signin`, `signin.fetch`, `d1_sync`, `icash_sync` |
| Idle day, whole application (section 11) | 1,489,216 bytes, 16,624 syncs (m9: three tick steps a poll) | 1,781,248 bytes, 11,144 syncs |

W is chosen: no tick per request (N5 kept, review m7), fewer syncs idle and under load. It costs 40 more bytes per
call than K's wake alone, and a larger one-time edit of the counting modules.

## 4. Inventory: every wait, its opening paths, its duties

"Opened by" lists every path, not only the tick handler. "`fresh` today" means the code has a `fresh` mark on that
count. "Start" is the `rt.started` duty: H means a handler exists today, F a fold only, — neither. "Routed refusal"
is the duty when a record of the module is refused in another system and routed back (T516c).

| Module (binding) | Wait | Opened by (file) | `fresh` today | Start | Routed refusal |
|---|---|---|---|---|---|
| `mcpserve` (Front `mcp`) | call 100 s (J7) | fold of own `mcpserve.pending`/`call.request_n` after `mcpserve_on_received` (`mcpserve_fold.c` 49–105) | yes | F (clears calls): none | its envelope refused: `mcpserve_fold.c:127` folds it; **new handler** posts wake 1 so `mcpserve.reply` answers next second (review M2; the wake belongs here, since `mcpserve.reply` has no selector, `reply_glue.c`) |
| | parked call to resume | `mcpserve_on_known` resumes one call (`mcpserve_resume.c:73`); the rest continue on ticks (`:104`) | — | none | as above, `refuse_parked_like` |
| | held-timeout count (BJ7) | new: fold of `http.closed` reason `TIMEOUT` (`http_catalog.h:55`) on a call still held | — | kept | — |
| `mcpserve.reply` | none of its own | reads `mcpserve.calls` (`reply_calls.c:22`) | (reads) | none | none |
| `declare` (every binding) | row wait 60 s | fold of own `declare.row` (`declare_fold.c:7`) | yes | H (`declare_on_started` resends): continuation | rows refused: fold `declare_fold.c:43`; **new handler** posts wake 1 |
| | rows unsent (8 a step, `declare.h:13`) | `declare_send.c` `going` | — | H: wake 1 while unsent | — |
| `outcall` (Front, `d1`, `icash`, viva) | queued want | fold of `outcall.want` emitted by `signin.fetch`, `d1_sync`, `icash_sync` in the same subsystem (`outcall_fold.c:20`); handler `outcall_on_want` exists (`outcall_on.c:7`) and posts the wake | yes (slot) | H (`outcall_on_started` ends flying calls): wake 1 if wants queued | — |
| | lost 15 s, start-by 5 s, wait 35 s | fold of own `outcall.go` (tick step) | yes | started ends them | — |
| | service or call hold to 3,600 s | fold of `outcall.result` with `retry_after_s` | yes | survives: wake | — |
| `signin` (Front) | key age 86,400 s (AF1) | fold of `signin.fetched` (`signin_fold.c:31`) | **no** (review M3) | F (clears store): none | — |
| | limiter window 60 s | fold of `http.received` (`signin_fold.c:44`); handler `SIGNIN_RECEIVED` exists | yes | F (clears) | — |
| `signin.fetch` (Front) | period 3,600 s, back-off 60–900 s, trigger gap 60 s | folds of own `signin.fetch_status` (`signin_fetch_fold.c:26`, 36) | **no** (review M3) | F only: **new handler** (review B3) | — |
| | fetch asked | fold of `signin.fetch_now` routed from Outside `sync` into `mcp`'s own kind (`mcp_catalog.h:45`, `fetch_glue.c:54`); `fetch_on_keys_wanted`, `fetch_on_issuer` start fetches outside ticks (`signin_fetch_on.c:35`, 46) | — | — | — |
| `people` (Venue) | seed continuation | fold of own `people.seed_next` | — | H: wake 1 unless `done` | — |
| `resv` (Venue) | incomplete waiting change (2 a tick) | fold of own `reservations.requested` | — | **new** | none (its forwards are handled by Outside) |
| `shifts` (Venue `staff`) | freeze at event start (31 days back) | data time | — | **new** | — |
| `labourwatch`, `payreq`, `monthcheck`, `watch` | day rules; a raise backlog | data time; own `notify.raise` | — | **new** | handlers exist (`labourwatch_glue.c`, ...): post wake 1 with `raise_refused` |
| `d1_sync`, `icash_sync` (viva alike) | 5 stream periods, retry, hold, push, call give-up 120 s | folds of own `started`/`ended`; **`sync.run_wanted`** (fold-only bind across subsystems, `d1_sync_fold_marks.c:32`); **`pull_again`** from the parse module of the same subsystem | yes | F only (zeroes periods): **new handler**, wake 1 | handlers exist: post the wake the unknown-outcome plan needs |
| `d1_parse`, `icash_parse_menu`, `icash_parse_receipts` | open walk (one slice a step) | own `parse_slice`; walk opened on `outcall.answered` | — | **new**: wake 1 while walking | handlers exist (`d1_parse_on.c:103`, `icash_parse_menu_refused.c:72`) emit `pull_again`; the sync module posts |
| `clock.keep` (new, every binding) | 600 s | its own wakes | — | **H**: wake 600 | — |

The demo: `demo_front` uses Front's library modules; `demo_tally` binds the clock for `declare` only
(`tally_served.c`). The runtime (`lib/rt`) reads no tick. viva's modules are written to these rules from the start.

## 5. BJ2: waits opened from another module, subsystem or system

| Path | Where | Mechanism | Exception |
|---|---|---|---|
| `outcall.want` → `outcall` | same subsystem | `outcall_on_want` posts wake 1 (60 while time unknown) | none |
| `pull_again` (parse) → `d1_sync`, `icash_sync` | same subsystem | a new handler of `pull_again` in the sync module posts wake 1 | none |
| `signin.fetch_now`, routed from Outside `sync` → `signin.fetch` | other system, but the kind is Front `mcp`'s own (`mcp_catalog.h:45`) | a new handler in `signin.fetch` posts wake 1 | **none**: the review's "D36 exception" is not needed here |
| `sync.run_wanted` → `d1_sync`, `icash_sync`, viva | other subsystem of Outside (fold-only bind, port D20) | a handler bound across subsystems, whose only emit row is the instance's own `clock.wake` | **one**: evwire finding 10 (`slot-unresolved`: "a bind to a kind of another subsystem on a slot that a handler row ... uses", `runtime.md` 4.4) allows it for a kind the instance already folds, when that handler's only emit is its own subsystem's `clock.wake`. The rule is finding 10, not host D36 (fan-out routing), which the review cites |
| routed `rt.step_refused` → `mcpserve`, `declare`, watchers, sync modules | back from another system (T516c) | a handler of the routed refusal posts the wake (new in `mcpserve` and `declare`) | none (T516c allows it) |
| `caller.known`/`caller.refused` → `mcpserve`; `http.received` → `signin` | routed, or a driver input | existing handlers post | none |

**Against a wake that names a target binding** (review B2, first fix): within Outside it would work, because the
fold-only bind folds `run_wanted` in the same step. But the wait would then be open in `d1_sync`'s state while its
wake sat in `sync`'s, so no single module's invariant (6) could see both. Across systems it races: the routed
`fetch_now` reaches Front in a later group, after the tick the target wake asked for. Rejected.

## 6. BJ7: the invariant, per module, as a predicate over state

For every module m: **I(m) = ∀ w ∈ open(m): w.wake_seq ≠ 0 ∧ w.answered_by = 0 ∧ due(w) ≤ end(w)**, with `due(w)`
the module's record of its wake (`from_s`, `after_s`, folded from the wake) and `pending(m) ≤ most(m)`. The bench
kit checks I(m) after every step (`evtest_kit` hook, new). Every module's fuzz checks it with steps refused, starts,
emits that fail, and an unknown wall clock. Below, `open(m)`:

| Module | open(m) | end(w) | most(m) |
|---|---|---|---|
| `mcpserve` | used calls not `refused` (100 s); `refused` calls (1 s); parked calls whose person is known (1 s) | open + 100 / 1 | `MCPSERVE_CALLS_MAX` + 1 |
| `declare` | rows `current` and not `seen` (60 s); unsent or `refused` rows (1 s, one wait) | 60 / 1 | `DECLARE_PLACES` + 1 |
| `outcall` | queued wants with a free service (1 s); flying slots (15 s, 5 s, 35 s); held slots and services | as set | slots + services |
| `signin` | `age_known` (86,400 − age); limiter at its limit (60 s, see 11.1) | as set | 2 |
| `signin.fetch` | issuer known and nothing in flight: the least of period, back-off, gap; `asked` (1 s) | as set | 1 |
| `people` | `done` = 0 (1 s) | 1 | 1 |
| `resv` | any waiting change with incomplete texts (1 s) | 1 | 1 |
| `shifts` | always one: 1 s with more to freeze, else the next start, ≤3,600 (M4) | as set | 1 |
| watchers (4) | always one: 1 s after a raise or a refused raise, else the next local day, ≤3,600; 60 while time unknown | as set | 1 |
| `d1_sync`, `icash_sync` | every count of `left_s[]` above 0, and every stream due (1 s) | as set | `D1_SYNC_COUNTS` (9), `ICASH_SYNC_COUNTS` |
| parse modules | walking (1 s) | 1 | 1 |
| `clock.keep` | always (600 s) | 600 | 1 |

Hardest paths (review (b)): openings from elsewhere (5), refused steps (C6, C7, M7), the start step (M5),
emit-failure early returns (`reply_on.c:39`, `outcall_on.c:57`, `declare_send.c` `going`: M6 re-posts at the next
tick only if one comes, so each early return must leave I(m) true or the kit fails), and full tables (`mcpserve`
`full`, the `outcall` queue: a want refused for room opens no wait).

## 7. The clock driver `lib/drv/clock`

### 7.1 What moves

| From | To | |
|---|---|---|
| `lib/drv/loop/src/drvloop_ticks.c` (schedule, inlets, held ticks, `missed`), the `ticks`/`tick_count`/`tick_space`/`missed`/`next_tick_ms` fields of `drvloop.h`, `drvloop_tick_wait`, `drvloop_offer_held` | `lib/drv/clock` (`drvclock.h`, `src/`): a `drv` with `take` (wakes, cancels, local refusals), `idle_ms` (to the next due), `turn` (push due ticks), `busy` | about 90 lines move, about 150 are new (the table, C1–C9) |
| the tick guarantee of W6 ("ticks first in every turn, held ticks offered before any `take`", `lib/drv/loop/README.md` "The tick guarantee") | a loop rule: the clock driver is slot 0; its turn runs first, its held inputs are offered before any other driver's `take` | `drvloop_flood*_test` keep their meaning for due ticks |
| `lib/drv/root/src/root_wiring.c:101` (tick pairs) | wake outlet bindings to `ROOT_DRIVER_CLOCK` (`root.h:14`, already an id), local refusal outlets of systems with tick bindings, `wakes_per_binding` | |

The port is `ports_clock_t` (monotonic) only. `at_s` is seconds since the driver's first reading. The host stamps
`time_us` as today (7.3). `hostsim` passes its `simclock` port, as it does to the loop today. Unit tests use a fake
`ports_clock_t` that can jump forwards and backwards.

### 7.2 Rules carried from BJ10

No tick while the clock has not passed `last_s` (C4). A held tick counts every elapsed second once (C5). Wakes
due in one second give one tick per binding (C2). `clock.wake` has no range; the driver saturates (C1).

### 7.3 Readers of a clock port in the product (BI2; review (c), lines checked)

| Reader | Port and use | Reading A (narrow): module-visible time only from the clock driver | Reading B (strict): one port object, owned by the clock driver and lent to every reader |
|---|---|---|---|
| `lib/drv/loop` `drvloop.c:94`, `drvloop_run.c` (turn times, wait) | mono | stays | lent |
| `lib/drv/loop` `drvloop_ticks.c` | mono: tick schedule | **moves** to `lib/drv/clock` | moves |
| `lib/rt/evhost` `evhost_group.c:14` `evhost_wall_stamp` | wall: `time_us` of every step (data time, `outcall.go` time) | stays (host stamps time; owner rule) | the host calls the clock driver's stamp function |
| `lib/drv/socket` `socket_slots.c:20`, `socket_read.c:9` | mono: read, 110 s hold, send deadlines; wall: token `exp`/`nbf` at receipt | stays | lent |
| `lib/drv/https` `https_serve.c:9`, 18, `https_queue.c:85`, `https_exchange.c:9` | mono deadlines, start-by; wall unsynced check | stays | lent |
| `lib/io/httpsx` `httpsx.c:74`, 96, `memo.c:87`; `lib/io/tls_stream` `bio.c:16`, `tls_stream.c:34` (mbedTLS time); `lib/io/posix_net` `net.c:33`, 100 | mono I/O deadlines; wall for certificates | stays below the drivers | lent through the drivers' configs |
| `lib/drv/root` `root_run.c:83`, `root_transport.c:59` | mono: low-space message rate; hands ports down | stays | creates the one port and gives it to the clock driver first |
| `lib/io/posix_clock` | the production implementation | the only real reader under both | the same |

Cost: reading A changes nothing outside the tick part. Reading B is plumbing in `lib/drv/root`, `lib/sim/hostsim`
and the configs of `evhost`, socket and HTTPS (one port object passed down), and stores nothing. Turning the
I/O deadlines into wakes (a reading C nobody asked for) would store about two records per request for timeouts that
almost never fire; not proposed. Recommended: A, with B's single-object plumbing if the owner wants it on the record.

## 8. BJ8: `clock.keep`

A generic module `clock.keep` in `lib/mod/clock/keep/`, using the `clock` library catalog (`clock.tick`,
`clock.wake`). Its state is `{wake_seq, answered_by}` (16 bytes). It posts 600 s in its `rt.started` step and in
every tick step that answers its wake. Applications instantiate it in every subsystem that binds the clock: 15 in
the club, 2 in the demo. It is the log's liveness record (BI4: on an idle day a reader sees every subsystem's tick
every 10 minutes, and nothing else unless a module waits), and a ceiling on a forgotten wake in its subsystem. The
invariant I(m) of every other module is checked without it (kit and fuzz build applications without `clock.keep`).

## 9. Precision

Tolerance is from the second a wait should end. "Base": a wake from a non-tick step counts from its delivery,
which is at most about one second after its step (`drvloop_run.c` waits up to a second before running the
host); that is D18's tolerance today.

| Wait | Tolerance | Note |
|---|---|---|
| `mcpserve` 100 s; refused call 1 s | ≤1 s | 10 s margin to the socket's 110 s hold; a breach is counted (10) |
| `outcall` 5/15/35 s, holds | ≤1 s | anchored to the go's tick (exact) |
| `declare` 60 s; continuations | ≤1 s | |
| key age 86,400 s; fetch period, back-off, gap | ≤1 s | M3's caller-steered cut is gone: nothing counts across the gap |
| connector periods, retries, give-up | exact in a chain (`from_s`), ≤1 s after a non-tick opening | review M1's drift (61 s for 60 s) is gone |
| day rules, freeze | ≤1 s with a correct clock; a wall step is seen within 3,600 s; unknown time retried every 60 s | BJ6 |
| a tick held by a full inbox or low space | as today (W6) | C5 |
| a refused tick step | +1 s (C6) | |

## 10. Proof plan

| Part | Tests by behaviour |
|---|---|
| `lib/mod/clock/catalog` | `the_tick_carries_at_s_where_reserved_was`; `the_answered_tail_holds_seq_and_due`; `a_wake_has_no_range`; lock produced again |
| `lib/drv/clock` | `no_tick_without_a_pending_wake`; `a_wake_is_answered_at_its_second`; `a_wake_from_a_tick_counts_from_that_tick`; `wakes_due_in_one_second_give_one_tick`; `a_cancel_drops_its_wake_only`; `a_cancelled_wake_of_another_binding_stays`; `no_tick_while_the_clock_has_not_passed_the_last`; `a_clock_read_backwards_ticks_nothing`; `a_held_tick_counts_every_second_once_and_gathers_later_answers`; `a_local_refusal_repeats_the_last_answers_next_second`; `a_refused_start_gives_one_empty_tick_per_binding`; `again_deliveries_are_ignored`; `a_full_table_stops_with_a_line`; fuzz with a model clock that jumps forwards and backwards, refusals and restarts, checking the review m2 sum |
| `lib/drv/loop` | `the_clock_driver_turns_first`; `its_held_tick_is_offered_before_any_take`; the flood tests for due ticks |
| `lib/drv/root` | `every_subsystem_listing_clock_has_its_wake_bound`; `local_refusals_of_ticking_systems_reach_the_clock`; `a_wake_outlet_without_its_binding_is_refused` |
| `lib/rt/evwire` | `a_cross_subsystem_handler_emitting_only_its_wake_is_accepted`; `one_emitting_anything_else_is_slot_unresolved` |
| `lib/rt/evtest` | `the_kit_runs_the_invariant_after_every_step`; `a_broken_invariant_fails_the_step` |
| each module (section 4) | `opening_<wait>_posts_its_wake` for each opening path; `closing_before_the_tick_cancels`; `the_answering_tick_ends_the_wait`; `an_answer_for_an_unknown_seq_is_ignored`; `started_posts_the_surviving_waits` (`evtest_kit_start`); `a_refused_tick_is_answered_again`; `an_orphan_is_reposted_at_the_next_tick`; watchers and `shifts`: `unknown_time_wakes_in_60`, `a_data_wake_is_at_most_3600`; I(m) in the module's fuzz |
| whole application | a `hostsim` fuzz, dense against wake-driven time, with delivery delay, refused steps, restarts and an unknown wall clock: the same replies and records other than `clock.*`, seconds differing at most as section 9 allows (BJ7) |
| log | `tools/clockcheck` (new): every wake `seq` appears in exactly one tick tail, or a cancel names it before; for an anchored wake `due_s = from_s + after_s`; `at_s ≥ due_s`, and `at_s = due_s` unless the tick was held (`missed`) or repeated (C6). It fails closed in the parity runner, both benches and the demo's exit tests |
| fail closed | `mcpserve`'s count of held calls closed by the socket's `TIMEOUT` (4) is zero in parity, bench and the exit checks |

## 11. Figures

### 11.1 Per call

| | Bytes | Groups | Syncs |
|---|---|---|---|
| `people.update` today (`perf.md`; W1 4.25 groups) | 2,154 | 4.25 | 8.5 |
| under W | 2,298 (+144: `mcpserve`'s wake and cancel) | 4.25 | 8.5 |
| under K, isolated call | 2,338 (+184) | 5.25 | 10.5 |
| the access-line limiter under W, if its window opens at the first line as today | +184 and +1 group, +2 syncs per isolated call (a window tick at +60 s) | | |
| the limiter narrowed: its wake posted when the count reaches its limit (10 lines), the window then lasting 60 s | +0 | +0 | +0 |

The limiter narrowing changes when operator lines are suppressed (after 10 in a burst, for 60 s), not any reply. It
is proposed for the lead's ruling.

### 11.2 An idle day, whole application

Inputs per day: polls 2,716 (`port.md` 4.9 M3b: d1 1,776, icash 720, viva 220) in 1,728 poll seconds; parse
continuation slices about 816 (M3b's puts divided by 64 records a slice, the first slice in the answer's own step:
d1 events 144, d1 `RESV_ALL` 96, icash items 576); key fetches 24; 5 data-time modules at the 3,600 s cap, 120;
`clock.keep` 15 × 144 = 2,160 ticks in 144 shared seconds. Records 72 bytes under W, 56 under K.

| Mechanism | Ticks | Wakes and cancels | Groups | Bytes | Syncs |
|---|---|---|---|---|---|
| today (15 bindings, every second) | 1,296,000 | 0 | 86,400 | 76,032,000 | 172,800 |
| **W**: per poll a poll tick and a go tick (review m9's third, stale tick is cancelled) | 7,588 | 14,056 | 5,572 | **1,781,248** | **11,144** |
| W with O1 (`outcall_on_want` sends the go in the want's own step when time is known; no go tick) | 4,848 | 11,316 | 2,832 | 1,277,088 | 5,664 |
| W without `clock.keep` | 5,428 | 11,896 | 5,428 | 1,464,448 | 10,856 |
| K, review m9 (three tick steps a poll, one wake per tick step) | 10,328 | 10,328 | 8,312 | 1,489,216 | 16,624 |

The arithmetic for W: ticks 1,728 + 2,740 (go: 2,716 polls + 24 fetches) + 816 + 24 + 120 + 2,160. Wakes: 4 per
poll or fetch (period, want, lost, cancel) = 10,960, plus 816 + 120 + 2,160. Groups: every tick step, with
`clock.keep`'s 2,160 ticks in 144 groups. Bytes: (7,588 + 14,056) × 72 + 5,572 × 40.

**Phase 3 application** (`mcp`, `people`, `reservations`): W 480 ticks, 528 wakes, 192 groups = **80,256 bytes, 384
syncs** a day (without `clock.keep`: 12,288 bytes, 96 syncs); today 18,024,384 bytes and 172,800 syncs (measured).

**Connector polls** (M3b, about 57 MB a day) are not ticks and T2 does not change them. Longer idle periods
would: d1 `EVENTS` and `SERIES` at 3,600 s instead of 600 s go from 15.9 MB to 2.6 MB. So would a digest per
record in the parse modules, so that an unchanged pull stores no put (T677a–c measure what remains).

## 12. Migration (BJ9)

### 12.1 Order: modules post wakes while ticks are still dense, then one switch

| Step | Paths (one module per task) | Notes |
|---|---|---|
| 1 | `lib/mod/clock/catalog/` | `at_s`, the tail, `clock.wake`; the `clock` lock and the 17 listing catalogs' locks produced again in the same change; `tools/bench/phase3/tests/data/small.raw` regenerated by its tool **now** (its OPEN records hold catalog heads; `lib/rt/evreplay` `CATALOG`) |
| 2 | `lib/drv/clock/` (new), then `lib/drv/loop/`, `lib/drv/root/`, `lib/sim/hostsim/` | until the switch the application config has `dense` true: one tick a second per binding, whose tail also carries due answers. That mode exists only until step 6 |
| 3 | `lib/rt/evwire/` (the finding-10 exception), `lib/rt/evtest/` (the invariant hook), `tools/clockcheck/` (new) | |
| 4 | library modules: `lib/mod/clock/keep/` (new), `lib/mod/outcall`, `lib/mod/declare`, `lib/mod/signin`, `lib/mod/signin/fetch`, `lib/mod/mcpserve` (wakes, the routed-refusal handler, the held-timeout count), then `lib/mod/mcpserve/reply` (reads waits ended by tail) | each converts its counts to waits and passes I(m) on dense ticks |
| 5 | system modules: Venue `people`, `resv`, `shifts`, `labourwatch`; Money `payreq`, `monthcheck`, `watch`; Outside `d1_sync`, `d1_parse`, `icash_sync`, `icash_parse_menu`, `icash_parse_receipts` | each after the libraries it uses; `d1_sync` and `icash_sync` after step 3 |
| 6 | **the switch**: `apps/club/app`, `apps/club/clubd`, `apps/demo/app`, `apps/demo/root` together (they share the library modules); `clock.keep` instances; `dense` removed from `lib/drv/clock` | the whole-application fuzz and `tools/clockcheck` pass first |

### 12.2 Merged tests that change (review M7's list, checked: every file exists)

- `lib/drv/loop/tests`: `drvloop_tick_test.c`, `drvloop_tick_limits_test.c`, `drvloop_missed_test.c`,
  `drvloop_long_test.c`, `drvloop_flood_test.c`, `drvloop_flood_small_test.c`, `drvloop_flood_two_test.c`,
  `drvloop_fuzz.c`, fixtures. They move to `lib/drv/clock/tests` or are rewritten for due ticks.
- `lib/drv/root` wiring tests; `lib/mod/clock/catalog/tests` (3 files); the lock tests of the 17 catalogs.
- Module tests that pin counts or `missed`: `lib/mod` `mcpserve` (3), `mcpserve/reply` (5), `declare` (7),
  `outcall` (6), `signin` (5), `signin/fetch` (4); `systems` `people` (4), `resv` (4), `shifts` (6),
  `labourwatch` (5), `payreq` (6), `monthcheck` (3), `watch` (6), `d1_sync` (11), `icash_sync` (12), `d1_parse`
  (2), `icash_parse_menu` (2), `icash_parse_receipts` (2).
- Systems: `systems/front/system` (4), `systems/venue/system` (2), `systems/demo_front/system` (3),
  `systems/demo_tally/system` (2).
- Applications and tools: `apps/demo/root/tests/idle_test.c` (`an_idle_server_appends_only_ticks_and_hourly_fetches`),
  `bytes_test.c`; `apps/demo/app/tests/served_wiring_test.c`; `apps/demo/exit/tests/exit_model.c`,
  `converted_test.c`, `import_test.c`; `apps/club/app/tests/club_kit.c`, `club_wiring_test.c`, `club_host_test.c`;
  `lib/sim/hostsim/tests` (4 files: `hostsim_life_test.c`, `j1_front.c`, `j1_tools.c`, `fixture_app.c`); `tools/parity/new/tests/new_clock_test.c`,
  `new_run_test.c`, `newkit.c`; `tools/parity/cases/people`, `tools/parity/cases/reservations` (one file each);
  `tools/bench/phase3/tests/test_eventfile.py`, `test_cases.py`, `phase3_plan_test.c`;
  `tools/bench/perf/tests/perf_drive_test.c`, `test_attribute.py`; `tools/convert/venue/tests/venue_fuzz_app.c`.
- In all, about 160 test files reference `clock.tick` or `missed` (152 by `grep` today, plus the new ones above).
- Committed raw files: `tools/bench/phase3/tests/data/small.raw` (step 1). `tools/dump/new/golden/*.dump` change
  only if a dumped selector (`people.seed`, the `resv` book) gains wake fields; step 5 regenerates them with
  `tools/dump/new`.

## 13. Answers to the review

| Finding | Answer | Review checked against the code |
|---|---|---|
| B1 refused tick step | C6 (BJ1); module side M7 | right (`runtime.md` table "What a refused step stores"; finding 13). "The tick kind's `rt.step_refused` outlet" did not exist: C6 uses the per-system kind 0 |
| B2 openings from elsewhere | section 5; one evwire exception | right for `run_wanted` (`d1_sync_fold_marks.c:32`, fold-only, `d1_sync_glue.c:122`). **Wrong for `fetch_now`**: it is Front `mcp`'s own kind, so a handler needs no exception. **Wrong rule cited**: the bar is evwire finding 10, not host D36 |
| B3 restart | M5, C8; started handlers listed in 4 | right: only `declare`, `outcall`, `people` handle `rt.started` among consumers (checked in every glue file) |
| M1 base second | W: `from_s` anchors chains; a non-tick opening ≤1 s (D18) | right for chains (`drvloop_run.c` `turn_drivers` waits before `run_bounded`) |
| M2 missing openings | section 4 | right on `declare` (8 a step), refused rows, `outcall.want`, `pull_again`, fetch starts. The refused-call wake belongs to `mcpserve`, not `mcpserve.reply`, which has no selector |
| M3 ages without `fresh` | gone under W (no counts) | right (`signin_fetch_fold.c:26`, 36; `signin_fold.c:31`) |
| M4 unknown/jumping wall | M4 (BJ6) | right |
| M5 forgotten wake | I(m) in 6; kit hook; whole-application fuzz; `clockcheck`; held-timeout count; `clock.keep` | right |
| M6 replay proves no schedule | `clockcheck` over the tick tails | right |
| M7 migration | section 12 | right; every listed test exists. To verify: done; a library entry changes the heads of every catalog that lists it, so step 1 regenerates `small.raw` |
| m1–m3 | C4, C5, C2 | right |
| m4 | M3 | right (`signin_fold.c:44`) |
| m5 | W needs no `least_s`; a tick handler works from the tail | right for K |
| m6 | no range (C1) | right |
| m7 | no request tick under W: N5 holds | right for K |
| m8 | was the heartbeat alone; rev. 1's figures are replaced | right |
| m9 | W: two tick steps a poll (the lost wake is cancelled), one with O1; one per extra parse slice | right for K; per poll, not per poll second |
| (c) line numbers | `drvloop.c:94`, `evhost_group.c:14`, `socket_read.c:9` | off by one |
| Q1–Q8 | C6/C7; 5; 2.1 (BJ4 form); 8; M4; 7.3; 12; N5 holds | |

## 14. Paragraph for briefs of porting tasks in flight

> Time will come only on request (`plan/wave5/perf-ticks.md` revision 2, pending the rulings). Keep every wait of
> your module as a record in state (`open`, `wake_seq`, `ref`), not as a count lowered by ticks; write no new
> `1 + missed` arithmetic. List every path that opens a wait, including records other modules emit to you, and
> handle each such record yourself. Give every wait that survives a start a duty in your `rt.started` handler, and
> every record of yours that another system may refuse a handler of the routed refusal. Keep data-time checks
> (local day, event start) in one function that can also return the seconds until that time. Do not emit
> `clock.wake` yet: the T2 tasks add it in one place per module, with the invariant test.

## Changes in revision 2

1. Mechanism (c) with a driver heartbeat, first-turn tick and retry tick replaced by W under BI: a wait ends on the
   tick that names its wake; no count-down, no `fresh`, no request tick (3).
2. `clock.tick` gains `at_s` (was `reserved`) and a tail of answers; `clock.wake` gains `from_s`, `ref`,
   `cancels` and no range (2.1).
3. Driver rules C1–C9 including refused ticks and starts, `again`, clock going back and held ticks (2.2).
4. Module rules M1–M7 and AE1 restated for openings from elsewhere, with one evwire finding-10 exception (2.3, 5).
5. Inventory redone with every opening path, `fresh`, start and routed-refusal duties (4).
6. Invariant I(m) per module, kit hook, fuzz, whole-application fuzz, `tools/clockcheck`, held-timeout count (6, 10).
7. `lib/drv/clock` as its own driver, what moves from `lib/drv/loop`, and every clock-port reader under two
   readings of BI2 (7).
8. `clock.keep` (8); the limiter narrowing (11.1); O1 (11.2).
9. Figures recomputed per call and per idle day with m9's counts (11); rev. 1's 0.39 MB was too low.
10. Migration under BJ9 with the full test and raw-file list (12); answers to every finding (13); the brief paragraph
    rewritten for waits instead of counts (14).
