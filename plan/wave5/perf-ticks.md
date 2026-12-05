# Time on request: count-downs, wakes and one clock driver (T2), revision 3 (P704f)

*2026-12-05 · task P704f · design only · read on `wave5` 5768b70 · under the owner's ruling BI, the lead's BJ (as kept)
and BK1–BK6, answering the second review (`review-perf-ticks-2.md`) · 56 bytes a bare record, 40 a COMMIT, 2 syncs a
group (`perf.md`)*

## 0. Decision

| | |
|---|---|
| Mechanism | **K (BK1).** Deadlines stay seconds counted by ticks (AE2, D39, host D18); every fold keeps its arithmetic. `clock.tick {missed, at_s}`, `clock.wake {after_s, from_s}`. The clock driver `lib/drv/clock` holds one due second per binding (and, as today, the second of its last tick); no table, no cancel, no key. Every tick handler posts its next wake from state; a step after which a `fresh` mark is held posts a wake of 1 |
| Refusals | BK3: a stored refusal of a system makes the driver tick every binding of that system at the next second; a refused tick step produces another refusal, so this repeats each second until a tick step is accepted or `refusal_limit` (8, `root_internal.h:32`) stops the server |
| Per call | `people.update`, isolated: 2,794 bytes, 6.25 groups, 12.5 syncs (today 2,154, 4.25, 8.5): the synchronising tick and the access-line window tick, each carrying Front's 3 wakes. Under load: +376/k bytes, at most +1/k groups and +2/k syncs a call at k calls a second |
| Idle day | whole application **2.19 MB, 14,956 syncs** (up to 2.91 MB and 20,436 if every outside call takes more than a second; today 76.0 MB, 172,800); phase 3 **91 KB, 672 syncs** (today 18.0 MB, 172,800). `clock.keep` is 0.64 MB and 768 syncs of the whole figure |
| Change | 17 modules changed (5 library, 12 system) and 1 new (`clock.keep`); `mcpserve.reply` unchanged. 18 catalogs (`clock` and the 17 that list it). 1 new driver, `lib/drv/loop`, `lib/drv/root`, `lib/sim/hostsim`, `lib/rt/evwire` (finding 10), `lib/rt/evtest` (predicate hook), 1 new log tool, 4 system wirings, 2 applications switched together. About 1,850 changed code lines; about 70 merged test files change, about 30 are new (10.3) |

## 1. Rulings and where they are met

| Ruling | Here |
|---|---|
| BK1 K, one due second, tick handlers post from state | 2 |
| BK2 synchronising tick; limiter keeps its window | M3, 9.1 |
| BK3 refusals | D5 |
| BK4: BJ2 receiving module (finding 10, D36, D42 for `run_wanted`; none for `fetch_now`), BJ3 start (`at_s` cleared, `from_s` 0), BJ5 `fresh`, BJ6, BJ8, BJ9, BJ10; `declare` one wake | M1–M8, 3, 4, 7, 10 |
| BK5 (a)–(d) | 5 |
| BK6 driver of its own; BI2 reading | 6 |

## 2. Mechanism K

### 2.1 Records (the merged `clock.tick` changes in the form of Z1–Z3)

| Entry | Fixed part | Notes |
|---|---|---|
| `clock.tick` (changed) | `missed u32` (seconds since the binding's previous tick in this process, minus one; the first tick counts from second 0), `at_s u32` (was `reserved`: the driver's second at which it decided this tick) | external, consumed; hash changes: the `clock` lock and the 17 listing catalogs' locks are produced again (nothing in production, Z1) |
| `clock.wake` (new) | `after_s u32`, `from_s u32` (0: the second of delivery; else the `at_s` of the tick whose step posts it) | an outlet of every subsystem that lists `clock`, bound to the clock driver; no range, the driver saturates (BJ10) |

A tick or a wake is 56 bytes.

### 2.2 The clock driver's rules

| # | Rule |
|---|---|
| D1 | State per binding `b`: `due[b]` (0 = none) and `last[b]` (the `at_s` of its last tick, 0 at start). Second 0 is the driver's first turn; deliveries before it (the open's start group) count as second 0. Nothing else is kept, nothing survives a restart |
| D2 | A wake of `b`'s subsystem delivered at second N: `t = (from_s ≠ 0 ? from_s : N) + max(1, after_s)`, saturating; `due[b] = due[b] = 0 ? t : min(due[b], t)`. A `from_s` above N (not a second of this process) counts as 0. Deliveries with `again` true are ignored (BJ3) |
| D3 | At a turn at second N, for each `b` with `due[b] ≠ 0`, `due[b] ≤ N` and `N > last[b]` (BJ10: no tick until the clock has passed the last): a tick `{missed = N − last[b] − 1, at_s = N}`; `last[b] = N`; `due[b] = 0`. Bindings due in one second give one tick each (BJ10) |
| D4 | A tick that cannot be pushed (inbox full, low space: W6) is held and pushed first at a later turn **with the `at_s` and `missed` it was decided with**; the later seconds go into the binding's next tick. Each second is counted once (BJ10, review m2) and `at_s` stays the second the wake asked for (5.3) |
| D5 | A local `rt.step_refused` of system S (kind 0, origin 0) delivered at second N: `due[b] = min(due[b], N + 1)` for every binding of S (BK3). No other input makes a tick (BI3) |
| D6 | The clock reads only `ports_clock_t` (monotonic); a reading that goes backwards is held at the last |

The driver cannot grow, fill or leak: a stale due costs at most one tick, after which every handler posts from state.

### 2.3 Module rules

| # | Rule |
|---|---|
| M1 | Counts and ages stay as merged (`1 + missed` per tick, saturating). Every expiry test is level-triggered (`left ≤ 1 + missed`, true at 0: `mcpserve_calls.c:26`, `reply_calls.c:23`, `declare_send.c:45`, `outcall_rules.c:100`, `d1_sync_count.c:40`), so a tick whose step was refused loses no action: the next accepted tick acts |
| M2 | Every module with a wait has `need_s(state)`: the least seconds until it must act (5.1). Its tick handler posts `{after_s = need after this step, from_s = at_s}`; computed with the same functions the fold applies (host D18), plus what the step itself emits |
| M3 | BJ5: every count or age set outside a tick step has a `fresh` mark. **A step after which any `fresh` mark is held posts a wake of 1, tick steps included** (`outcall.go` is emitted only in tick steps and its fold marks `fresh`, `outcall_fold.c:48`; 12.1). The wake may be omitted when the module's folded pending wake (`wake_s`, M5) is already 1 |
| M4 | Continuations (unsent rows, a walk, a raise backlog, a refused record to answer, a ready want) post 1 |
| M5 | Every module folds its own `clock.wake` into `wake_s` (`min` of nonzero, `max(1, after_s)`); its fold of `clock.tick` sets `wake_s` 0 (the driver keeps nothing after a tick). Added: `wake_s u32` to each state |
| M6 | Data time (BJ6): a wake of `min(seconds until, 3,600)`; while the step's time is unknown, 60 |
| M7 | Start (BJ3, BK4): start folds set `wake_s` 0 and clear any stored `at_s` (no module stores one under this design); the `rt.started` step posts `need_s` with `from_s` 0. Surviving counts are exact: the wake is delivered at second 0 and the first tick's `missed` counts from 0 |
| M8 | Openings from elsewhere (BJ2): the module that folds the opening record handles it and posts (4) |

**AE1 restated.** A wait is opened only by a fold of a record the module emitted, or of a record another module
emitted to it, and then only if the module also handles that record and posts its wake in that step (the cascade is
breadth first in one step, `runtime.md` rule 1, so a handler of a child sees the tick folded).

## 3. Inventory: every wait, its opening paths, its duties

"Start": H handler today, F fold only, — neither. "Routed refusal": a record refused in another system and routed
back (T516c).

| Module (binding) | Wait (`need_s`) | Opened by (file) | `fresh` | Start duty | Routed refusal |
|---|---|---|---|---|---|
| `mcpserve` (Front `mcp`) | call 100 s (J7) | fold of own `mcpserve.pending`/`call.request_n` after `mcpserve_on_received` (`mcpserve_fold.c` 49–105) | yes | F clears calls: post nothing | its envelope refused, folded `mcpserve_fold.c:127`: **new handler** posts 1 so `mcpserve.reply` answers next second (the wake belongs here: `reply_glue.c` has no selector) |
| | parked call to continue (1) | `mcpserve_on_known` resumes one (`mcpserve_resume.c:73`), the rest continue on ticks (`:104`) | — | — | as above |
| | held-timeout count (5.4) | new: fold of `http.closed` reason `HTTP_CLOSED_TIMEOUT` (`http_catalog.h:55`) on a used call (`mcpserve_fold.c:26`) | — | kept | — |
| `mcpserve.reply` | none (reads `mcpserve.calls`, `reply_calls.c:22`) | — | — | — | — |
| `declare` (every binding) | row wait 60 s; unsent or refused rows (1) | fold of own `declare.row` (`declare_fold.c:7`); 8 rows a step (`declare.h:13`) | yes | H (`declare_on_started` resends): post 1 | rows refused, folded `:43`: **new handler** posts 1 |
| `outcall` (Front, `d1`, `icash`, viva) | queued want, free service (1) | fold of `outcall.want` from `signin.fetch`, `d1_sync`, `icash_sync` (`outcall_fold.c:20`); `outcall_on_want` (`outcall_on.c:7`) posts | slot | H (`outcall_on_started`): post `need_s` | — |
| | one count per flying slot: start-by 5 + budget + lost 15, at most 35 (`outcall_rules.c:136`) | fold of own `outcall.go` (tick step only, `outcall_on.c:51`) | yes (M3) | ended by start | — |
| | slot or service hold to 3,600 s | fold of `outcall.result` (`outcall_fold.c:63`, 73) | yes | survives | — |
| `signin` (Front) | key age 86,400 s (AF1) | fold of `signin.fetched` (`signin_fold.c:31`) | **add** | F clears store | — |
| | access-line window 60 s (kept, BK2) | `signin_limiter_take` on `http.received` (`signin_rules.c:18`) | yes | F clears | — |
| `signin.fetch` (Front) | period 3,600 s or back-off 60–900 s (`signin_fetch_pace.c:33`) | folds of own `signin.fetch_status` (`signin_fetch_fold.c:26`, 36); starts in `fetch_on_keys_wanted`, `fetch_on_issuer` (`signin_fetch_on.c:35`, 46) | **add** (three ages) | F: **new handler** | — |
| | fetch asked (1) | `signin.fetch_now` routed from Outside `sync` into `mcp`'s own kind (`mcp_catalog.h:45`, `fetch_glue.c:54`): **new handler**, no exception | — | — | — |
| `people` (Venue) | seed continuation (1) | fold of own `people.seed_next` | — | H: post 1 unless `done` | — |
| `resv` (Venue) | incomplete waiting change (1; 2 failed a tick, `RESV_TICK_FAILS`) | fold of own `reservations.requested` | — | **new** | none |
| `shifts` (Venue `staff`) | freeze at event start (data time) | data time | — | **new** | — |
| `labourwatch`, `payreq`, `monthcheck`, `watch` | day rules (data time); raise backlog (1) | data time; own `notify.raise` | — | **new** | handlers exist: also post 1 |
| `d1_sync`, `icash_sync` (viva alike) | 9 counts each: stream periods, retry, hold, push, call give-up 120 s; a stream due (1) | folds of own `started`/`ended`; `sync.run_wanted` (fold-only across subsystems, `d1_sync_glue.c:122`); `pull_again` from the parse module | yes (`d1_sync_count.c:29`) | F zeroes periods: **new handler** posts `need_s` | handlers exist: post 1 |
| `d1_parse`, `icash_parse_menu`, `icash_parse_receipts` | walk (1) | own `parse_slice`; opened on `outcall.answered` | — | **new** | handlers exist, emit `pull_again` (the sync module posts) |
| `clock.keep` (new, every binding) | 600 s | posts 600 in every tick step (BJ8) | — | H: 600 | — |

The demo: `demo_front` uses Front's library modules; `demo_tally` binds the clock for `declare` only. viva, `sync`,
calendar, feedback and `pos` are not ported yet; their tasks are written to these rules from the start.

## 4. Waits opened from another module, subsystem or system (BJ2, BK4)

| Path | Where | Who posts | Exception |
|---|---|---|---|
| `outcall.want` → `outcall` | same subsystem | `outcall_on_want`: 1 (60 while time unknown) | none |
| `pull_again` → `d1_sync`, `icash_sync` | same subsystem | new handler in the sync module: 1 | none |
| `signin.fetch_now` → `signin.fetch` | routed from Outside, kind `mcp`'s own | new handler: 1 | none |
| `sync.run_wanted` → `d1_sync`, `icash_sync`, viva | another subsystem of Outside, fold-only bind (port D20) | a handler bound across subsystems whose only emit is its own subsystem's `clock.wake` | evwire finding 10, host D36, port D42 (as BK4 writes them) |
| routed `rt.step_refused` → `mcpserve`, `declare`, watchers, sync modules | back from another system (T516c) | that handler: 1 | none |
| `caller.known` → `mcpserve`; `http.received` → `signin`, `mcpserve` | routed, driver input | existing handlers | none |

## 5. The proofs (BK5)

### 5.1 (a) Per module, over state

`P(m)`: `need_s(m) = none` or `0 < wake_s(m) ≤ need_s(m)`. The bench kit (`evtest_kit_step`, a new `need` hook in the
kit's options) checks P after every step, **except while the kit has stored a refusal of the system since the
binding's last accepted tick step** (that wait is covered by D5, checked in (b); 12.2). Every module's fuzz runs the
same hook with refused steps, starts (`evtest_kit_start`), failed emits and an unknown wall clock.

| Module | `need_s(state)` | Waits in state (fields) |
|---|---|---|
| `mcpserve` | least over used calls: `refused` → 1; `fresh` → 1; else `left_s`; parked call to continue → 1 | `calls[]` (`mcpserve_calls.c:22`) |
| `declare` | unsent or refused row → 1; least over current, unseen waits: `fresh` → 1, else `left_s` | `waits[]`, `going` |
| `outcall` | queued want with a free, unheld service → 1; flying: `fresh` → 1 else `lost_left_s`; repeat: `fresh` → 1 else `hold_s`; held service: `fresh` → 1 else `hold_left_s` | `slots[]`, `services[]` |
| `signin` | key held: `age_fresh` → 1 else `86,400 − age_s`; window open (`lines > 0`, `window_left_s > 0`): `fresh` → 1 else `window_left_s` | key store, `limiter` |
| `signin.fetch` | issuer known, nothing in flight: a `fresh` age → 1; no fetch yet → 1; no failures: `PERIOD − ok_age_s`; else `wait_s − start_age_s`; fetch asked → 1 | `pace` |
| `people` | `done = 0` → 1 | seed |
| `resv` | a waiting change with incomplete texts → 1 | changes |
| `shifts` | more to freeze → 1; else 3,600 (the data-time cap; 60 tested by behaviour) | freeze cursor |
| `labourwatch`, `payreq`, `monthcheck`, `watch` | raise backlog or refused raise → 1; else 3,600 | raise state |
| `d1_sync`, `icash_sync` | stream due or `pull_again` pending → 1; least over counts with `left_s[i] > 0`: fresh bit → 1, else `left_s[i]` | `left_s[]`, `fresh` |
| parse modules | walking → 1 | walk |
| `clock.keep` | 600 | — |

### 5.2 (b) Whole application under `hostsim`, after every host run and its delivery

For every binding `b`: `covered(b)` = a tick of `b` is in the inbox or held (pushed or decided, not yet stepped), or
`due[b] ≠ 0` and `due[b] ≤ min over modules m of b with wake_s(m) ≠ 0 of base(m) + wake_s(m)`, where `base(m)` is
`last[b]` for a wake posted in a tick step and the delivery second otherwise (the fuzz records both), or a refusal
of `b`'s system was delivered after `b`'s last tick (D5 set `due`). With P(m) this gives "no module waits past its
need". The driver exposes `drvclock_due`/`drvclock_last` for tests; module states are read through the
application's instance table and each module's exported `need_s`. Plus BK5's comparison: the same `hostsim` scripts
with the driver in `dense` mode and in K, with delivery delay, refused steps, restarts, a client that resets, and an
unknown wall clock: the same replies and records other than `clock.*`, seconds differing as section 8 allows.

### 5.3 (c) Over a log: `tools/clockcheck`

Reads a raw file through `lib/rt/evreplay`; per process (split at `rt.started`) and per binding:

| # | Rule (fails closed) |
|---|---|
| L1 | `at_s` strictly increases; `missed = at_s − previous at_s − 1` (previous 0) |
| L2 | A wake with `from_s ≠ 0` names the `at_s` of a tick of its binding already in this process; its due is `from_s + max(1, after_s)` |
| L3 | A wake with `from_s = 0`: its delivery second D is taken from the stamps: `D = stamp(wake's group) − offset`, `offset` = the least `stamp − at_s` over the binding's ticks of the process (wall and monotonic move together in every test clock); due `D + max(1, after_s)` |
| L4 | Every wake is followed, before any restart, by a tick of its binding with `at_s ≤ max(due, D + 1)` (a wake delivered after its due is answered at the next second, D3) |
| L5 | Every tick is asked for: some wake of its binding since its previous tick has due ≤ its `at_s` + 1, or a refusal of its system was stored since that tick (D5) |
| L6 | After a stored refusal of a system, each of its bindings ticks within the next two seconds by stamp |

L3 and L6 are skipped, with a line, where the stamps go backwards or the time is unknown; the tests never do that.
It runs in the parity runner, both benches and the demo's exit checks.

### 5.4 (d) Held timeouts

`mcpserve`'s fold of `http.closed` with `HTTP_CLOSED_TIMEOUT` on a call still `used` counts `held_timeouts` (u32, in
`mcpserve.calls`, read through `evhost_state`, `evhost.h:157`, and shown by `tools/dump/new`). Parity, both benches and
the demo's exit checks fail when it is not zero.

## 6. `lib/drv/clock` and the readers of the clock port (BK6)

| From | To |
|---|---|
| `lib/drv/loop/src/drvloop_ticks.c` (71 lines), the `ticks`, `tick_count`, `tick_space`, `missed`, `next_tick_ms` fields, `drvloop_tick_wait`, `drvloop_offer_held` | `lib/drv/clock` (`drvclock.h`, `src/`): a `drv` with `take` (wakes, local refusals), `idle_ms` (to the least due), `turn` (D3, D4), `busy`; `dense` mode until P747 |
| W6's tick guarantee ("ticks first, held ticks offered before any `take`") | a loop rule: the clock driver is slot 0, turns first, its held ticks are offered before any other driver's `take` |
| `lib/drv/root/src/root_wiring.c:101` (tick pairs) | wake outlets to `ROOT_DRIVER_CLOCK` (`root.h:14`); local refusal outlets of ticking systems |

BK6's reading of BI2: monotonic time reaches modules only through ticks; wall time only through the host's stamp and
the edge's reading at receipt; drivers' I/O deadlines keep reading the same replaceable port.

| Reader | Use | Under BK6 |
|---|---|---|
| `drvloop.c:94`, `drvloop_run.c` | turn times, wait | stays (port) |
| `drvloop_ticks.c` | tick schedule | moves to `lib/drv/clock` |
| `evhost_group.c:14` `evhost_wall_stamp` | `time_us` of every step | stays: the host's stamp |
| `socket_slots.c:20`, `socket_read.c:9` | hold, read, send deadlines; token `exp`/`nbf` at receipt | stays: I/O deadlines and the edge's reading |
| `https_serve.c:9`, 18, `https_queue.c:85`, `https_exchange.c:9` | start-by, deadlines | stays |
| `httpsx.c:74`, 96, `memo.c:87`, `bio.c:16`, `tls_stream.c:34`, `net.c:33`, 100 | I/O deadlines, certificate time | stays below the drivers |
| `root_run.c:83`, `root_transport.c:59` | low-space line rate; hands ports down | stays; gives the clock driver its port |

## 7. `clock.keep` (BJ8)

`lib/mod/clock/keep/`: no wait of its own beyond `wake_s`; posts 600 in its `rt.started` step and every tick step.
One instance per clock subsystem (15 in the club, 2 in the demo). Under K it is a ceiling on silence: it ticks only
in a binding with no other tick for 600 s, but it adds one wake to **every** tick step (11.2: 0.64 MB a day). The kit,
the module fuzzes and 5.2 run without it.

## 8. Precision

| Wait | Tolerance |
|---|---|
| any count set in a tick step and not `fresh` | exact from `at_s` |
| a `fresh` count (non-tick opening, `outcall.go`) | starts at the next tick, ≤1 s after its step, as today (D18) |
| re-arms outside tick steps (the `d1` period after `outcall.done`, review N-m4) | each adds ≤1 s, as today; chains of tick steps do not drift |
| tick held (D4) | the hold, ≤1 loop turn (W6) |
| refused tick step | +1 s per refusal (D5) |
| day rules, freeze | ≤1 s with a correct clock; a wall step seen within 3,600 s; unknown time retried every 60 s |

## 9. Figures

### 9.1 Per call (`people.update`, W1)

Front's tick steps carry one wake each from `signin` (key age), `signin.fetch` (period) and `clock.keep`, plus
`mcpserve` while a call is open: 3 or 4, not BK2's one.

| | Bytes | Groups | Syncs |
|---|---|---|---|
| today (`perf.md`) | 2,154 | 4.25 | 8.5 |
| K, isolated: request step +2 wakes (`mcpserve` call, `signin` window, both `fresh`); sync tick at +1 (tick, 3 wakes, COMMIT: 264); window tick at +60 (264) | **2,794** (+640) | 6.25 | 12.5 |
| K, window already open | 2,474 (+320) | 5.25 | 10.5 |
| K under load, k calls a second: one tick a second (tick, 4 wakes, COMMIT: 320) and about one `mcpserve` wake a second (later calls in that second find `wake_s` 1, M3) | +376/k | ≤ +1/k | ≤ +2/k |
| at 45.2 calls a second (`perf.md` real file) | +8 | ≤ +0.02 | ≤ +0.04 |

An isolated call also moves Front's next `clock.keep` tick, so its net cost over an idle hour is a little under two ticks.

### 9.2 An idle day, whole application (15 bindings)

Inputs: polls 2,716 in 1,728 poll seconds (`port.md` 4.9 M3b: d1 1,776, icash 720, viva 220); parse slices after the
first 816; key fetches 24; 5 data-time modules (day rules, freezes) about 10 ticks.

**Poll seconds (review m9, recounted for K).** With n polls in a second (one service, calls in turn): the poll tick;
a go tick per call (`outcall_on_want` posts 1); one final tick. Each go's `fresh` lost count (M3) and each answer's
`fresh` re-arm share the next go tick when the answer comes within a second, so a poll second costs n + 2 ticks; the
stale lost tick of m9 never comes, because the answer's tick replaces the driver's due. If every answer takes more
than a second, each call adds one tick (2n + 2). Wakes: 2 on the poll tick (sync module, keep), 1 in the want step, 3
per go tick (sync, outcall, keep), 2 on the final tick, 1 per answer (sync re-arm): 4n + 5.

| Row | Ticks | Wakes | Groups |
|---|---|---|---|
| poll seconds: 2,716 + 2 × 1,728; 4 × 2,716 + 5 × 1,728 | 6,172 | 19,504 | 6,172 |
| parse slices (sync, parse, keep) | 816 | 2,448 | 816 |
| Front: per hour fetch, go, sync tick and 5 keep ticks; 26 wakes | 192 | 624 | 192 |
| 11 quiet bindings (Venue 5, Money 5, `sync`): keep ticks 11 × 144, in two phases; wakes 16 a round (staff 3, bank, books, invoices 2, others 1) | 1,584 | 2,304 | 288 |
| data time | 10 | 25 | 10 |
| **total** | **8,774** | **24,905** | **7,478** |

| Mechanism | Bytes | Syncs |
|---|---|---|
| today (15 ticks every second) | 76,032,000 | 172,800 |
| **K**: 33,679 × 56 + 7,478 × 40 | **2,185,144** | **14,956** |
| K, every outside call slower than a second: +2,740 ticks of 264 bytes | 2,908,504 | 20,436 |
| K without `clock.keep` (7,166 ticks, 15,296 wakes, 7,094 groups) | 1,541,632 | 14,188 |
| W (revision 2, 72-byte records, for comparison) | 1,781,248 | 11,144 |

Revision 2's K row (1,489,216 bytes) counted one wake per tick step; K needs one per module with a running wait.

### 9.3 Phase 3 (`mcp`, `people`, `reservations`)

Front as above (192 ticks, 624 wakes, 192 groups); `people` and `reservations` keep ticks only (288 ticks, 288 wakes,
144 shared groups): (480 + 912) × 56 + 336 × 40 = **91,392 bytes, 672 syncs** a day (without `clock.keep`: 17,664
bytes, 144 syncs); today 18,024,384 bytes and 172,800 syncs (measured). Connector polls (about 57 MB a day) are not
ticks; T2 does not change them.

## 10. Migration (BJ9)

### 10.1 Tasks (in the form of `port.md` section 11)

Every module task: on dense ticks, with the driver in `dense` mode; its whole `tests/` directory; the kit hook
(P726) runs P after every step. P720–P745 can merge while ticks are dense; P746a–d wire instances; P747 switches
both applications. `wave5` is not deployed between P728 and P747: in dense mode every tick step stores its wakes.

| Id | Paths | Depends on | Tests by behaviour | Model |
|---|---|---|---|---|
| P720 | `lib/mod/clock/catalog/`; the `clock` lock and the locks of the 17 catalogs that list it; `tools/bench/phase3/tests/data/small.raw` (regenerated by its tool: OPEN records hold catalog heads) | — | `the_tick_carries_at_s_where_reserved_was`; `a_wake_has_after_s_and_from_s_and_no_range`; `every_listing_lock_is_produced_again` | Opus |
| P721 | `lib/drv/clock/` (new) | P720 | `no_tick_without_a_due`; `a_wake_is_answered_at_its_second`; `a_wake_from_a_tick_counts_from_that_tick`; `the_least_due_wins_and_a_tick_clears_it`; `wakes_due_in_one_second_give_one_tick`; `no_tick_while_the_clock_has_not_passed_the_last`; `a_clock_read_backwards_ticks_nothing`; `a_held_tick_keeps_its_at_s_and_the_next_counts_the_rest`; `a_refusal_ticks_every_binding_of_its_system_next_second`; `a_refusal_of_another_system_ticks_nothing`; `again_deliveries_are_ignored`; `a_start_wake_counts_from_second_0`; `dense_mode_ticks_every_second`; fuzz with a clock that jumps, refusals and restarts (the m2 sum) | Sonnet |
| P722 | `lib/drv/loop/` | P721 | `the_clock_driver_turns_first`; `its_held_tick_is_offered_before_any_take`; the flood tests for due ticks; tick tests moved to P721 | Sonnet |
| P723 | `lib/drv/root/` | P722 | `every_subsystem_listing_clock_has_its_wake_bound`; `local_refusals_of_ticking_systems_reach_the_clock`; `the_clock_starts_dense` | Sonnet |
| P724 | `lib/sim/hostsim/` | P723 | `the_sim_clock_drives_the_clock_driver`; `due_and_last_are_readable`; life tests on dense ticks | Sonnet |
| P725 | `lib/rt/evwire/` | — | `a_cross_subsystem_handler_emitting_only_its_wake_is_accepted`; `one_emitting_anything_else_is_slot_unresolved` | Opus |
| P726 | `lib/rt/evtest/` | P720 | `the_need_hook_runs_after_every_step`; `a_broken_need_fails_the_step`; `the_hook_waits_after_a_refusal_until_an_accepted_tick`; `outputs_skip_clock_wake`; `wakes_are_read_apart` | Sonnet |
| P727 | `tools/clockcheck/` (new) | P720 | L1–L6 each on a passing and a failing fixture log; `a_restart_discharges_wakes`; `stamps_going_back_skip_with_a_line` | Opus |
| P728 | `lib/mod/clock/keep/` (new) | P726 | `it_posts_600_at_start_and_every_tick` | Sonnet |
| P729 | `lib/mod/outcall/` | P726 | `a_want_posts_1`; `a_go_posts_1_then_its_lost_count`; `a_hold_posts_its_seconds`; `started_posts_need`; `a_refused_tick_is_acted_on_at_the_next`; P in fuzz | Sonnet |
| P730 | `lib/mod/declare/` | P726 | `unsent_rows_post_1`; `one_wake_for_the_least_row_wait`; `a_routed_refused_row_posts_1`; `started_posts_1`; P in fuzz | Sonnet |
| P731 | `lib/mod/signin/` | P726 | `a_fetched_key_age_is_fresh_and_posts_1`; `the_key_expires_at_86400_counted_by_ticks` (AF1); `a_new_window_posts_1_then_60`; P in fuzz | Opus |
| P732 | `lib/mod/signin/fetch/` | P726 | `a_status_age_is_fresh`; `fetch_now_posts_1`; `started_posts_the_period_left`; `back_off_wakes_at_its_second`; P in fuzz | Opus |
| P733 | `lib/mod/mcpserve/` | P726 | `a_call_opened_posts_1_unless_wake_s_is_1`; `a_tick_posts_the_least_call_left`; `a_routed_refused_call_posts_1`; `a_parked_call_continues_on_1`; `a_held_call_closed_by_timeout_is_counted`; P in fuzz | Sonnet |
| P734 | `systems/venue/people/people/` | P726 | `seeding_posts_1_until_done`; `started_posts_1_unless_done` | Sonnet |
| P735 | `systems/venue/reservations/resv/` | P726 | `an_incomplete_change_posts_1`; `started_posts_1_with_incomplete_changes` | Sonnet |
| P736 | `systems/venue/staff/shifts/` | P726 | `the_next_start_wake_is_at_most_3600`; `unknown_time_wakes_in_60`; `more_to_freeze_posts_1`; `started_posts_need` | Sonnet |
| P737 | `systems/venue/staff/labourwatch/` | P726 | `the_next_day_wake_is_at_most_3600`; `unknown_time_wakes_in_60`; `a_raise_backlog_posts_1`; `a_refused_raise_posts_1` | Sonnet |
| P738 | `systems/money/bank/payreq/` | P726 | as P737 | Opus |
| P739 | `systems/money/books/monthcheck/` | P726 | as P737 | Opus |
| P740 | `systems/money/invoices/watch/` | P726 | as P737 | Opus |
| P741 | `systems/outside/d1/d1_sync/` | P725, P726, P729 | `run_wanted_posts_1`; `pull_again_posts_1`; `an_answer_re_arm_is_fresh_and_posts_1`; `a_tick_posts_the_least_count`; `started_posts_need`; P in fuzz | Sonnet |
| P742 | `systems/outside/d1/d1_parse/` | P741 | `walking_posts_1`; `started_posts_1_while_walking` | Sonnet |
| P743 | `systems/outside/icash/icash_sync/` | P725, P726, P729 | as P741 | Sonnet |
| P744 | `systems/outside/icash/icash_parse_menu/` | P743 | as P742 | Sonnet |
| P745 | `systems/outside/icash/icash_parse_receipts/` | P743 | as P742 | Sonnet |
| P746a–d | `systems/front/system/`, `systems/venue/system/`, `systems/demo_front/system/`, `systems/demo_tally/system/` (one each, chained) | P728–P745 as used | `every_clock_subsystem_has_keep`; `every_clock_subsystem_has_its_wake_outlet` | Sonnet |
| P747 | **the switch**: `apps/club/app/`, `apps/club/clubd/`, `apps/demo/app/`, `apps/demo/root/`, `apps/demo/exit/`; `dense` removed from `lib/drv/clock/`, `lib/drv/root/`; `tools/parity/`, `tools/bench/phase3/`, `tools/bench/perf/`, `tools/convert/venue/` tests; `tools/dump/new/golden/` (people, resv layouts) | P721–P746d, P727 | 5.2's whole-application fuzz (club and demo, dense against K); `an_idle_server_appends_only_requested_ticks`; `clockcheck_passes_on_every_parity_and_bench_file`; `held_timeouts_are_zero`; the 9.2 and 9.3 counts on a simulated idle day | Opus |

### 10.2 Merged tests and files that change

| Where | Files |
|---|---|
| `lib/drv/loop/tests` | `drvloop_tick_test.c`, `drvloop_tick_limits_test.c`, `drvloop_missed_test.c`, `drvloop_long_test.c`, `drvloop_flood_test.c`, `drvloop_flood_small_test.c`, `drvloop_flood_two_test.c`, `drvloop_fuzz.c`, fixtures (moved to P721 or rewritten for due ticks) |
| `lib/drv/root`, `lib/mod/clock/catalog/tests` (3), the 17 locks | wiring; at, wake; produced again |
| module tests | none that pin counts (K keeps them); the module fuzzes gain the hook (17); `signin` and `signin.fetch` tests that set an age outside a tick and count one tick (the age is now `fresh`) |
| systems | `front` (4), `venue` (2), `demo_front` (3), `demo_tally` (2) |
| applications and tools | `apps/demo/root/tests/idle_test.c` (`an_idle_server_appends_only_ticks_and_hourly_fetches`), `bytes_test.c`; `apps/demo/app/tests/served_wiring_test.c`; `apps/demo/exit/tests/exit_model.c`, `converted_test.c`, `import_test.c`; `apps/club/app/tests/club_kit.c`, `club_wiring_test.c`, `club_host_test.c`; `lib/sim/hostsim/tests/hostsim_life_test.c`, `j1_front.c`, `j1_tools.c`, `fixture_app.c`; `tools/parity/new/tests/new_clock_test.c`, `new_run_test.c`, `newkit.c`; `tools/parity/cases/people`, `reservations`; `tools/bench/phase3/tests/test_eventfile.py`, `test_cases.py`, `phase3_plan_test.c`; `tools/bench/perf/tests/perf_drive_test.c`, `test_attribute.py`; `tools/convert/venue/tests/venue_fuzz_app.c` |
| raw and golden files | `tools/bench/phase3/tests/data/small.raw` (P720); `tools/dump/new/golden/*.dump` for selectors that gain `wake_s` (P747) |

### 10.3 Size

| Part | Lines |
|---|---|
| `lib/drv/clock` (90 moved, 120 new), loop (−90, +20), root 40, hostsim 30, catalog 20, evwire 30, evtest 80 | ≈ 340 net new |
| `tools/clockcheck` | ≈ 300 |
| `clock.keep` 80; 5 library modules ≈ 60 each; 12 system modules ≈ 50 each; 4 wirings ≈ 20 each; applications 60 | ≈ 1,200 |
| **code** | **≈ 1,850** |
| tests | about 70 changed files (128 test files reference ticks today; the kit's `outputs_skip_clock_wake` spares the 52 module tests that read a tick step's outputs), about 30 new, ≈ 2,000 lines |

## 11. Answers to the second review

| Finding | Under K |
|---|---|
| N-B1 lost answers of a refused tick | **falls away with W**: no answers to keep; handlers act from state (M1 level-triggered) and D5 ticks again |
| N-B2 table overflow | **falls away**: no table; a stale due costs one tick |
| N-M1 `ref` | **falls away**: no `ref` |
| N-M2 I(m) blind to the driver | replaced by 5.1 (P over `wake_s`, folded from own wakes) and 5.2 (the driver's due against every module) |
| N-M3 refused start tick refused again | D5 (BK3): every stored refusal re-arms the next second, until accepted or `refusal_limit` 8 stops the server with its line |
| N-M4 cancel of `mcpserve.reply` | **falls away**: no cancels; `mcpserve` posts for its calls |
| N-M5 limiter | today's window kept (BK2); cost 9.1: +264 bytes, +1 group, +2 syncs for a call more than 60 s after the last line, at most 1,440 ticks a day |
| N-M6 size | K keeps the arithmetic; 10.3 gives the estimate. AE2, AF1, D39, host D18 and 6.7 stand unchanged |
| N-m1 reading A | BK6's reading (6) |
| N-m2 one tail | **falls away**: no tails; L1–L6 |
| N-m3 `at_s` per process | M7, D1, D2 (`from_s` above N counts as 0), L2 per process |
| N-m4 drift of non-tick re-arms | 8: each re-arm outside a tick step adds ≤1 s (its `fresh` mark), as today |
| N-m5 `declare` wakes | one wake for its least row wait and 1 while rows are owed (BK4); a declaration of 385 rows costs about 49 continuation ticks and 2 more per binding |
| N-m6 `outcall` wakes | one count per flying slot (`outcall_rules.c:136`); start-by is a stamp for the HTTPS driver (`:183`), not a count; one wake per module, its least |
| Revision 2 kept | the opening-path inventory (3), `fetch_now` needs no exception (4), the refused-call wake in `mcpserve` (3), m9 recounted (9.2), the test list (10.2) |

## 12. Where BK needs a change, with the sequence

1. **BK2's "a step that opens a wait between ticks" must include tick steps.** Sequence: tick at s; `outcall` emits
   `go` (budget gives 20 s); the fold marks the slot `fresh` (`outcall_fold.c:48`). If the handler posts its count
   (20, as for any tick step), the tick at s+20 clears the mark without counting; the count is still 20; the lost
   call is declared at s+41, not s+21. Rule M3 posts 1 whenever a `fresh` mark is held. The alternative, no `fresh`
   in the `go` fold, changes a merged fold (BK1 avoids that) and saves at most one tick per slow call.
2. **BK5 (a) "after every step" fails after a refused tick step.** Sequence: tick at s refused (its wakes cut, its
   input folded, `wake_s` 0); a request step at s is accepted; `signin`'s key age runs with `wake_s` 0, so P fails
   although D5 will tick at s+1. The exception of 5.1 is needed.
3. **BK5 (b) "after every host step" fails while a pushed tick waits.** Sequence: the driver pushes `b`'s tick at s
   (`due` 0); the host runs a group of socket inputs first; `due[b]` is 0 while counts run. 5.2 counts a tick in the
   inbox or held.
4. **BK5 (c) "at or before" fails for a held tick unless `at_s` is the decided second.** Sequence: the five Venue
   keep ticks fall in one second every 600 s; with `inbox_inputs` 4 the fifth waits a loop turn (D42); if that turn
   is in s+1, a tick stamped s+1 answers a wake due s. D4 keeps `at_s` s.
5. **BK2's cost "one tick, one wake"** is 3 or 4 wakes in Front (9.1); BJ8's keep adds a wake to every tick step (7).

## 13. Paragraph for briefs of porting tasks in flight

> Time stays a count of seconds lowered by ticks, but ticks will come only when asked for (`plan/wave5/perf-ticks.md`
> revision 3, mechanism K, ruling BK). Write every `clock.tick` consumer so it is right after any gap: lower counts by
> `1 + missed` (D39), never assume one tick a second, and make every expiry test level-triggered (`left ≤ 1 + missed`,
> also true at 0), so a refused tick loses nothing. Mark `fresh` every count or age set outside a tick step (BJ5).
> Keep in state what lets one pure function `need_s` return the least seconds until your module must act: 1 for a
> `fresh` mark, a continuation (a batch, a walk, a raise backlog, a refused record to answer), otherwise the least
> count; at most 3,600 for a data time, 60 while the time is unknown. List every path that opens a wait, including
> records other modules emit to you, and handle each such record yourself; give every wait that survives a start a
> duty in your `rt.started` handler. Do not emit `clock.wake` yet: tasks P720 onward add it in one place per module,
> with the predicate test.

## Changes in revision 3

1. Mechanism W replaced by K (BK1): count-downs stay; `clock.tick {missed, at_s}`, `clock.wake {after_s, from_s}`;
   no table, cancel, `ref` or tail; driver rules D1–D6 with held ticks keeping their decided `at_s` (2).
2. Module rules M1–M8: level-triggered expiry, `need_s`, `wake_s`, the wake of 1 after any `fresh` mark, tick steps
   included (2.3, 12.1).
3. BK3 refusals as D5, with no knowledge of which step was refused.
4. Inventory recast for K, with `fresh` to add in `signin` and `signin.fetch` and `need_s` per module (3, 5.1).
5. Proofs (a)–(d) written to be implemented: the kit hook and its refusal exception, the whole-application check
   with in-flight ticks, `clockcheck` rules L1–L6 with stamps for `from_s` 0, the held-timeout count (5).
6. Clock-port readers under BK6 (6); `clock.keep` costed under K (7).
7. Figures recomputed with one wake per waiting module per tick step: 2.19 MB and 14,956 syncs a day, phase 3 91 KB
   and 672; 2,794 bytes and 12.5 syncs an isolated call (9).
8. Migration as tasks P720–P747 (10.1), test list kept, the kit skipping wakes in output counts, size (10.3).
9. Answers to every N-finding, those that fall away with W named (11); five points where BK needs a change (12); the
   brief paragraph returned to revision 1's form (13).
