# Time on request: count-downs, wakes and one clock driver (T2), revision 4 (P704g)

*2026-12-05 · task P704g · design only · read on `wave5` 93e5337 · under BI, BJ (as kept), BK and the lead's BL1–BL11,
answering the third review (`review-perf-ticks-3.md`) · an EVENT record is `48 + round8(fixed + tail)` bytes
(`lib/rt/rawfile/README.md`), a COMMIT 40, 2 syncs a group (`perf.md`)*

## 0. Decision

| | |
|---|---|
| Mechanism | **K (BK1, BL1).** Deadlines stay seconds counted by ticks (AE2, D39, host D18); every fold keeps its arithmetic. `clock.tick {missed, at_s, asked_s, reserved}` (16 bytes fixed, **64 a record**, was 56), `clock.wake {after_s, from_s}` (56). `lib/drv/clock` holds per binding one due second, the second of its last tick and at most one held tick (as W6 today); no table, no cancel, no key. Every tick handler posts `need_s` (5.1); a step after which a `fresh` mark is held posts 1, tick steps included (BL2); a non-tick step posts only 1 and only when its need fell below its pending wake (BL11) |
| Refusals | BL6: every kind-0 outlet of a system whose head has a cause (a refusal stored in that system, routed inputs included; `again` ignored) makes the driver tick all its bindings at the next second; a refused tick step stores another, so this repeats until a tick step is accepted or `refusal_limit` 8 (`root_internal.h:32`) stops the server |
| Held ticks | BL7: none decided while one is held; the held tick absorbs the hold when pushed (`at_s`, `missed` of the push second, as W6) and carries `asked_s`, the second it was decided for. A wait may end late by a hold, never early |
| Per call | `people.update`, isolated: **2,810 bytes, 6.25 groups, 12.5 syncs** (today 2,154, 4.25, 8.5). Under load +384/k bytes, at most +1/k groups and +2/k syncs a call |
| Idle day | whole application **2.52 MB, 16,932 syncs** (up to 3.27 MB, 22,412 if every outside call takes more than a second; without `clock.keep` 1.81 MB, 16,164; today 76.0 MB, 172,800); phase 3 **94 KB, 672 syncs** (today 18.0 MB). An outage hour of one connector: about 6 KB and 40 syncs (9.2) |
| Change | 17 modules changed (5 library, 12 system), `mcpserve.reply`'s mirror header, 1 new (`clock.keep`); 18 catalogs (`clock` and the 17 that list it, each appending `clock.wake`); 1 new driver, `lib/drv/loop`, `lib/drv/root`, `lib/sim/hostsim`, `lib/rt/evwire`, `lib/rt/evtest`, 1 new log tool, 4 system wirings, 2 applications. About 1,900 changed code lines. Tasks P720–P751 (10): P720–P731 can merge before the owner has seen the design; P732 is the first that cannot |

## 1. Rulings and where they are met

| Ruling | Here |
|---|---|
| BK1, BL1 K; D1–D6 and M1–M9 binding | 2 |
| BK2, BL2 synchronising tick, tick steps included; limiter keeps its window | M3, 9.1 |
| BK3, BL6 refusals; R3-m8 `again` | D5, L6 |
| BK4 (BJ2, BJ3, BJ5, BJ6, BJ8–BJ10) | M1–M9, 3, 4, 7 |
| BK5, BL3 proofs (a)–(d), the narrowed exception (BL11) | 5 |
| BK6 driver; BI2 reading | 6 |
| BL4 cost stated | 0, 9 |
| BL5 order, BL8 green task by task | 10 |
| BL7 held ticks | D3, D4, L1–L6, 8 |
| BL9 `need_s` mirrors the gates; BL10 key age; BL11 | 3, 5.1, M2, M3, M9 |

## 2. Mechanism K

### 2.1 Records (the merged `clock.tick` changes in the form of Z1–Z3)

| Entry | Fixed part | Notes |
|---|---|---|
| `clock.tick` (changed) | `missed u32` (seconds since the binding's previous tick in this process, minus one; the first counts from second 0), `at_s u32` (was `reserved`: the second it was pushed), `asked_s u32` (new: the second it was decided for; `= at_s` unless held), `reserved u32` (new, 0) | 16 bytes: 12 would round to 16 anyway (`48 + round8(len)`), so a tick is **64 bytes**, +8. Tests that write `.reserved = 0` still compile. The `clock` lock and the 17 listing locks are produced again (nothing in production, Z1) |
| `clock.wake` (new) | `after_s u32`, `from_s u32` (0: the second of delivery; else the `at_s` of the tick whose step posts it) | 56 bytes; an outlet of every subsystem that lists `clock`, bound to the clock driver; no range (BJ10) |

Kinds are positions in each catalog's own `entries[]` list (`PEOPLE_CLOCK_TICK = … + 11`, `people_catalog.h:24`), so each
of the 17 catalogs appends `&clock_wake_entry` last and gains `<SUB>_CLOCK_WAKE`: no merged kind number moves.

### 2.2 The clock driver's rules

| # | Rule |
|---|---|
| D1 | State per binding `b`: `due[b]` (0 = none), `last[b]` (the `at_s` of its last pushed tick, 0 at start), and at most one held tick (W6). Second 0 is the driver's first turn; deliveries before it (the open's start group) count as second 0. Nothing survives a restart |
| D2 | A wake of `b`'s subsystem delivered at second N: `t = (from_s ≠ 0 ? from_s : N) + max(1, after_s)`, saturating; `due[b] = due[b] = 0 ? t : min(due[b], t)`. A `from_s` above N counts as 0. Deliveries with `again` true are ignored (BJ3) |
| D3 | At a turn at second N, for each `b` **with no held tick**, `due[b] ≠ 0`, `due[b] ≤ N` and `N > last[b]`: decide a tick for N and push `{missed = N − last[b] − 1, at_s = N, asked_s = N}`; `last[b] = N`; `due[b] = 0`. Bindings due in one second give one tick each (BJ10) |
| D4 | A tick that cannot be pushed (inbox full, low space) is held: nothing else is decided for `b`, `due[b]` keeps its value and still takes wakes by `min`. It is offered before any other driver's `take` at every later turn; pushed at second M it carries `missed = M − last[b] − 1`, `at_s = M` (it absorbs the hold, as W6) and `asked_s` = its decided second; then `last[b] = M`, `due[b] = 0`. `due[b]` is then at or before M (the held tick's own due persists by `min`), and any later need is posted again by that tick's handlers |
| D5 | A kind-0 outlet of system S delivered at second N whose head has `cause ≠ 0` (a refusal stored in S: of a driver input, a routed input or a tick), not `again`: `due[b] = min(due[b], N + 1)` for every binding of S (BL6). A refusal routed back into S arrives as RECEIVED with `cause` 0 (`runtime.md` 9.4) and is not taken; if its step is refused, that refusal has a cause. No other input makes a tick (BI3) |
| D6 | The clock reads only `ports_clock_t` (monotonic); a reading that goes backwards is held at the last |

A tick step posts `from_s` = the tick's `at_s` (the push second), never `asked_s`. Chains of tick steps therefore drift
only by holds. The driver cannot grow, fill or leak: a stale due costs at most one tick, after which every handler posts.

### 2.3 Module rules

| # | Rule |
|---|---|
| M1 | Counts and ages stay as merged. Every expiry test is level-triggered (`mcpserve_calls.c:26`, `reply_calls.c:23`, `declare_send.c:45`, `outcall_rules.c:100`, `d1_sync_count.c:40`; third review: all tick handlers), so a refused tick loses no action. Amended (ruling CT3, P751): any time or age test outside a tick handler computes from head time, never from a tick-counted age; the module stores the reference time it needs |
| M2 | `need_s(state, reads, time_known)` (BL9): the seconds until the module's handler would next act, mirroring its gates (5.1). A tick handler posts `{need after this step, from_s = at_s}`, computed with the functions the fold applies (host D18) and what the step emits |
| M3 | BL2: a step after which any `fresh` mark is held posts 1, tick steps included (`outcall_fold.c:48` marks a `go` emitted only in tick steps). BJ5: every count or age set outside a tick step has a mark, **except `signin`'s key age** (BL10: it keeps its fail-closed overcount, 8) |
| M4 | Continuations (unsent rows, a walk, a raise owed, a refused record to answer, a ready want) give 1 |
| M5 | Every module folds its own `clock.wake` into `wake_s` (`min` of nonzero, `max(1, after_s)`); its fold of `clock.tick` sets `wake_s` 0 |
| M6 | Data time (BJ6): `min(seconds until, 3,600)`; while the step's time is unknown, 60 |
| M7 | Start (BJ3): start folds set `wake_s` 0 (no module stores an `at_s`); the `rt.started` step posts `need_s` with `from_s` 0 |
| M8 | Openings from elsewhere (BJ2): the module that folds the record handles it and posts (3, 4) |
| M9 | BL11: a non-tick step posts a wake only when `need_s` after it is below `wake_s` (or `wake_s` is 0 and a need exists), and then posts 1. Exceptions: the start step (M7) and data-time wakes (M6). The kit asserts it |

**AE1 restated.** A wait is opened, or a gate lifted, only by a fold of a record the module emitted or of one emitted
to it, and then only if the module also handles that record and posts in that step (the cascade is breadth first,
`runtime.md` rule 1). Gates lifted by records of another subsystem: 12.2.

## 3. Inventory: opening paths, including every record that lifts a gate (BL9)

| Module (binding) | Records whose fold opens a wait or lifts a gate (who posts) | `fresh` | Start | Routed refusal |
|---|---|---|---|---|
| `mcpserve` (Front `mcp`) | `http.received` → own `mcpserve.pending` opens a call (`mcpserve_fold.c` 49–105, `mcpserve_on_received`); `caller.known` makes a parked call's person known in the `caller.emails` read (`mcpserve_on_known`, `mcpserve_resume.c:73`, posts 1 if another parked call can resume); routed `rt.step_refused` sets `refused` (`:127`, new handler); `http.closed` only closes (`mcpserve_fold.c:26`) and counts `held_timeouts` | call | F clears: none | new handler: 1 |
| `mcpserve.reply` | none; its mirror `reply_calls` (`reply.h:49`, read `reply_glue.c:40`) grows with `mcpserve.calls` | — | — | — |
| `declare` (every binding) | own `declare.row` (`declare_fold.c:7`); routed refused row (`:43`, new handler); the table read is fixed for a build | yes | H `declare_on_started`: need | new handler: 1 |
| `outcall` (Front, `d1`, `icash`, viva) | `outcall.want` from `signin.fetch`, `d1_sync`, `icash_sync` (`outcall_on_want`, `outcall_on.c:7`); own `outcall.go` (tick step only, `fresh`); `outcall.result` with a hold (`outcall_on_result`, `outcall_fold.c:63`, 73) | yes | H `outcall_on_started`: need | — |
| `signin` (Front) | `http.received`, `http.refused` open the access-line window (`signin_rules.c:18`; handlers `signin_thunk_received`, `signin_thunk_refused`: 1); `signin.fetched` resets the key age (`signin_fold.c:30`; need rises, no post) | window; key age none (BL10) | F clears: none | — |
| `signin.fetch` (Front) | `signin.issuer` and `signin.keys_wanted` start a fetch at once (`signin_fetch_on.c:35`, 46); `signin.fetch_now` routed from Outside into `mcp`'s own kind (`mcp_catalog.h:45`) sets `asked` (new handler: 1, no exception); `outcall.answered`, `outcall.done` end `in_flight` and set ages (`fetch_thunk_answered`, `fetch_thunk_done`: 1, three new marks) | add 3 (BL10) | F: new handler, need | — |
| `people` (Venue) | own `people.seed_next` | — | H: need | — |
| `resv` (Venue) | a routed request that leaves a waiting change with incomplete texts (its handler: 1) | — | new: need | none |
| `shifts` (Venue `staff`) | own roster requests (`staff.shifts.*`, handled; as merged in P741, one handler on `staff.answered_shifts` posts the need after the roster fold, and `put_position`/`put_defaults` post only when the call does not hold); `venue.calendar` records of the calendar subsystem (read only: 12.2; P741 binds BM1 wake-only slots on `calendar.event_set` and `calendar.event_series_set`, not on removals, which can only lower the need) | — | new: need | — |
| `labourwatch`, `payreq`, `monthcheck`, `watch` | own raise records and requests (handled); reads of other subsystems: `venue.calendar`, `venue.money` (labourwatch), `money.invoices`, `money.ledger_shared`, `money.sales_shared` (payreq, monthcheck), `money.bank`, `money.ledger_shared` (watch) (12.2) | — | new: need | exist: 1 |
| `d1_sync`, `icash_sync` (viva alike) | own `started`/`ended`/`unsure` (the emitting step posts); `outcall.done` (`d1_sync_on_outcall_done`); `sync.run_wanted` (cross-subsystem fold-only bind, `d1_sync_glue.c:122`, BK4 exception: 1); `pull_again` (new handler: 1); the `outside_venue` read's outbound change (push gate, 12.2) | yes (`d1_sync_count.c:29`) | F: new handler, need | exist: 1 |
| `d1_parse`, `icash_parse_menu`, `icash_parse_receipts` | `outcall.answered` opens the walk (its handler emits the first slice: 1) | — | new: 1 while walking | exist, emit `pull_again` |
| `clock.keep` (new, every binding) | — (600 in every tick step, BJ8) | — | H: 600 | — |

viva, `sync`, calendar, feedback and `pos` have catalogs but no ticking module yet; their tasks follow these rules.

## 4. Waits opened from another module, subsystem or system (BJ2, BK4)

| Path | Where | Who posts | Exception |
|---|---|---|---|
| `outcall.want` → `outcall` | same subsystem | `outcall_on_want`: 1 | none |
| `pull_again` → `d1_sync`, `icash_sync` | same subsystem | new handler: 1 | none |
| `signin.fetch_now` → `signin.fetch` | routed from Outside, kind `mcp`'s own | new handler: 1 | none |
| `sync.run_wanted` → `d1_sync`, `icash_sync`, viva | another subsystem, fold-only bind (port D20) | a handler whose only emit is its own subsystem's `clock.wake` | evwire finding 10, host D36, port D42 (BK4) |
| routed `rt.step_refused` → `mcpserve`, `declare`, watchers, sync modules | back from another system (T516c) | that handler: 1 | none |
| reads of another subsystem's selectors | 12.2 | — | needs a ruling |

## 5. The proofs (BK5, BL3, BL9, BL11)

### 5.1 (a) Per module, over state

`P(m)`: `need_s(m) = none` or `0 < wake_s(m) ≤ need_s(m)`. The kit (`evtest_kit_step`, a `need` hook) checks P after
every step, except for a module whose state has not changed since a refusal of its system that the kit stored, until
the binding's next accepted tick step (BL3, narrowed by BL11). The hook also asserts M9 for every non-tick step, and
(BL9) that a tick step answering a `need_s` of 1 emits a record or changes the module's state. Every module's fuzz runs
it with refused steps, starts, failed emits and an unknown time.

| Module | `need_s(state, reads, time_known)`, mirroring the handler (file) |
|---|---|
| `mcpserve` | `mcpserve_on_tick` (`mcpserve_resume.c:104`) and `reply_on_tick` (`reply_on.c:35`): least over `calls[i]` with `used`: `refused` → 1; `fresh` → 1; else `left_s`; and 1 when a call with `pending.state == MCPSERVE_PARKED` has its person in the `caller.emails` read (`mcpserve_person_of`) and does not end this second |
| `declare` | `declare_on_tick` (`declare_send.c` `owed` :41, `consider`): over the rows of the table read (`rows_of`), place `p`: accepted with a different wire hash → 1; `progress.rows[p].current == 0` → 1; `seen` → none; `refused` → 1; `fresh` → 1; else `left_s` |
| `outcall` | `outcall_on_tick` (`outcall_on.c:55`): flying slots: `fresh` → 1, else `lost_left_s`; `repeat` slots: `fresh` → 1, else `hold_s`; a service not flying with a want next to go (`outcall_next_to_go`): held (`services[s].hold_left_s`) → `fresh` → 1, else that; ready → 1 if time is known, else 60 (`outcall_on.c:58`) |
| `signin` | no handler acts on ticks; the folds (`signin_fold.c:34`, 58) change what the edge reads (`edgetoken_header.c:51`) and the limiter: `keys.age_known` and `age_s < EDGETOKEN_KEYS_MAX_AGE_S` → that limit minus `age_s`; `limiter.lines > 0` and `window_left_s > 0`: `fresh` → 1, else `window_left_s`. A new tick handler posts it |
| `signin.fetch` | `fetch_on_tick` (`signin_fetch_on.c:25`): `in_flight` or issuer unknown → none; a mark on `start_age_s`, `ok_age_s` or `failure_age_s` → 1; `asked` → 1; `failures == 0`: `fetches == 0` → 1, else `SIGNIN_PACE_PERIOD_S − ok_age_s`; else `signin_pace_wait_s − start_age_s` (`signin_fetch_pace.c:33`) |
| `people` | `people_on_clock_tick`: `seed.done == 0` → 1 |
| `resv` | `resv_on_clock_tick` (`resv_on_outcome.c:125`): a book entry with incomplete texts → 1 |
| `shifts` | `shifts_on_clock_tick` (`shifts_freeze.c`): roster or calendar read missing → none; time unknown → 60; an unfrozen event started within `SHIFTS_FREEZE_LOOKBACK_S` and a free roster entry → 1; else `min(seconds to the next event start in the calendar read, 3,600)` |
| `labourwatch`, `payreq`, `monthcheck`, `watch` | `labourwatch_watch.c`, `payreq_watch.c`, `monthcheck_watch.c`, `watch_tick.c`: time unknown → 60; a raise owed or refused in the `*_raises` read → 1; else `min(seconds to the next rule time: local midnight, an invoice's due second, a month's first day, 3,600)` |
| `d1_sync` | `d1_sync_on_clock_tick` (`d1_sync_tick.c:28`), `may_call` and `d1_sync_pick` (`d1_sync_pick.c`): a `fresh` bit → 1; time unknown → 60; `operation` set → `left_s[D1_SYNC_COUNT_CALL]`; `not_configured` → none; gate `g = max(left_s[RETRY], left_s[HOLD] − HOLD_LIMIT_S)`; work = least of: a push (`configured` and `outside_venue_next_outbound` in the read: the same change → `left_s[PUSH]`, else 0), a stream with `going ≠ D1_SYNC_GOING_NO` → 0, a due stream `left_s[DUE + i]` (`RESV_MISSING` only if the read has ids); need `max(g, work, 1)`, none without work |
| `icash_sync` | alike (`icash_sync_tick.c`, `may_start` `icash_sync_pick.c:7`): `operation` → `left_s[CALL]`; `not_configured` → `left_s[CONFIG]`; gate `left_s[RETRY]`; work: running pass, the due counts (`PAUSE` to `OPEN`) and the detail window's data time (`window_over`) |
| parse modules | `walk.open` and `walk_in_ranges` → 1 (`icash_parse_menu_tick.c`, `icash_parse_receipts_tick.c`, `d1_parse_on.c`) |
| `clock.keep` | 600 |

### 5.2 (b) Whole application under `hostsim`, after every host run and its delivery

For every binding `b`: covered when a tick of `b` is pushed or held and not yet stepped (BL3), or `due[b] ≠ 0` and
`due[b] ≤ min over modules m of b with wake_s(m) ≠ 0 of base(m) + wake_s(m)` (`base` = `last[b]` for a tick-step
wake, the delivery second otherwise; the fuzz records both), or a refusal with a cause was delivered for `b`'s system
since `b`'s last tick. Read through `drvclock_due`/`drvclock_last` and each module's exported `need_s` over the
application's instance table. Plus the dense-against-K comparison: delivery delay, refused steps (routed ones
included), restarts, held ticks under low space, a client that resets (`hostsim_client_reset`, `hostsim.h:189`) and an
unknown wall clock: the same replies and records other than `clock.*`, seconds within section 8.

### 5.3 (c) Over a log: `tools/clockcheck`

Reads a raw file through `lib/rt/evreplay`; per process (split at `rt.started`) and binding:

| # | Rule (fails closed) |
|---|---|
| L1 | `at_s` strictly increases; `missed = at_s − previous at_s − 1` (previous 0); `previous at_s < asked_s ≤ at_s`; the hold `at_s − asked_s` is reported |
| L2 | A wake with `from_s ≠ 0` names the `at_s` of a tick of its binding in this process; due `from_s + max(1, after_s)` |
| L3 | A wake with `from_s = 0`: its delivery second `D = stamp(group) − offset`, `offset` the least `stamp − at_s` over the binding's ticks; due `D + max(1, after_s)`. Where stamps go back or time is unknown, L3 is skipped with a line, and the wake must still be followed by a tick of its binding before the next restart; a skip fails the parity runner, the benches and the exit checks (BL3). A forward wall step is a stated limit on production logs (R3-m5) |
| L4 | Every wake is followed, before any restart, by a tick of its binding with `asked_s ≤ max(due, D + 1)` (BL7: the second asked for, holds reported, not failed) |
| L5 | Every tick is asked for: a wake of its binding since its previous tick with due ≤ `asked_s` + 1, or a kind-0 record with a cause, not `again`, stored in its system since that tick (D5) |
| L6 | After such a refusal at stamp second R, each binding of its system has a tick with `asked_s ≤ R − offset + 2`; a hold is excused because `asked_s` is checked (BL7) |

It runs in the parity runner, both benches and the demo's exit checks.

### 5.4 (d) Held timeouts

`mcpserve`'s fold of `http.closed` with `HTTP_CLOSED_TIMEOUT` (`http_catalog.h:55`) on a call still `used` counts
`held_timeouts` (u32, appended to `mcpserve.calls`, read through `evhost_state`, `evhost.h:157`). Parity, both
benches and the exit checks fail when it is not zero.

## 6. `lib/drv/clock` and the readers of the clock port (BK6)

| From | To |
|---|---|
| `lib/drv/loop/src/drvloop_ticks.c` (71 lines), the `ticks`, `tick_count`, `tick_space`, `missed`, `next_tick_ms` fields, `drvloop_tick_wait`, `drvloop_offer_held` | `lib/drv/clock` (`drvclock.h`, `src/`): a `drv` with `take` (wakes, kind-0 outlets), `idle_ms`, `turn` (D3, D4), `busy`; `dense` mode until P751 |
| W6's tick guarantee | a loop rule: the clock driver is slot 0, turns first, its held tick is offered before any other driver's `take` |
| `root_wiring.c:100` `wire_clock` (tick inputs into `DRVLOOP_TICKS`) | tick inputs, `clock.wake` outlets and the kind-0 outlet of each ticking system, delivered to the socket as today and to the clock driver |

BK6's reading of BI2: monotonic time reaches modules only through ticks; wall time only through the host's stamp and
the edge's reading at receipt; drivers' I/O deadlines keep reading the same replaceable port.

| Reader | Use | Under BK6 |
|---|---|---|
| `drvloop.c:94`, `drvloop_run.c` | turn times, wait | stays |
| `drvloop_ticks.c` | tick schedule | moves to `lib/drv/clock` |
| `evhost_group.c:14` | `time_us` of every step | stays: the host's stamp |
| `socket_slots.c:20`, `socket_read.c:9` | hold, read, send deadlines; token `exp`/`nbf` at receipt | stays |
| `https_serve.c:9`, 18, `https_queue.c:85`, `https_exchange.c:9` | start-by, deadlines | stays |
| `httpsx.c:74`, 96, `memo.c:87`, `bio.c:16`, `tls_stream.c:34`, `net.c:33`, 100 | I/O deadlines, certificate time | stays |
| `root_run.c:83`, `root_transport.c:59` | low-space line rate; hands ports down | stays; gives the clock driver its port |

## 7. `clock.keep` (BJ8) — DROPPED by the owner (ruling BQ3; P729, P732, P733 withdrawn)

`lib/mod/clock/keep/`, state `{wake_s}` in a selector `clock.keep`; posts 600 in its `rt.started` step and every tick
step. One instance per clock subsystem. It ticks only in a binding silent for 600 s but adds a wake to every tick
step: 0.71 MB and 768 syncs of the idle day (9.2). The kit, the module fuzzes and 5.2 run without it (open for the
owner, BL).

## 8. Precision

| Wait | Tolerance |
|---|---|
| a count set in a tick step, not `fresh` | exact from that tick's `at_s`; a chain drifts only by holds |
| a `fresh` count (non-tick opening, `outcall.go`) | starts at the next tick, ≤1 s after its step (D18) |
| re-arms outside tick steps (the `d1` period after `outcall.done`) | each adds ≤1 s, as today |
| a wait opened while its binding's tick is held | late by up to the hold, never early (BL7) |
| refused tick step | +1 s per refusal (D5) |
| `signin`'s key age (no mark, BL10) | overcounted by the seconds between the binding's last tick and the keys' answer: under 1 s for an answer within a second of its `go`, at most the lost count (≤35 s) otherwise; keys distrusted early, never late (12.1) |
| day rules, freeze, data-time gates | ≤1 s with a correct clock; unknown time retried every 60 s; a gate lifted by another subsystem's record: up to the module's next tick (12.2) |

## 9. Figures (a tick 64 bytes, a wake 56)

### 9.1 Per call (`people.update`, W1)

Front's tick steps carry one wake each from `signin` (window or key age), `signin.fetch` (period) and `clock.keep`,
plus `mcpserve` while a call is open.

| | Bytes | Groups | Syncs |
|---|---|---|---|
| today (`perf.md`) | 2,154 | 4.25 | 8.5 |
| K, isolated: request step +2 wakes (`mcpserve` call, `signin` window, both `fresh`, M9); sync tick at +1 (64 + 3 × 56 + 40 = 272); window tick at +60 (272) | **2,810** (+656) | 6.25 | 12.5 |
| K, window already open | 2,482 (+328) | 5.25 | 10.5 |
| K under load, k calls a second: one tick (64 + 4 × 56 + 40) and about one `mcpserve` wake a second | +384/k | ≤ +1/k | ≤ +2/k |
| at 45.2 calls a second (`perf.md`) | +8.5 | ≤ +0.02 | ≤ +0.04 |

BL4's break-even moves: syncs up to about 39,000 isolated calls a day (155,868 / 4), bytes up to about 112,000
(73,509,272 / 656).

### 9.2 An idle day, whole application (15 bindings)

Inputs as revision 3: polls 2,716 in 1,728 poll seconds (`port.md` 4.9 M3b), parse slices 816, key fetches 24, data
time about 10 ticks.

**Poll seconds, recounted with the gates (BL9).** A sync module runs one operation at a time (`d1_sync_tick.c:31`,
`icash_sync_tick.c`) and picks only in a tick step, so n polls in a second cost: a pick tick (wakes: sync module 1
for its `fresh` call count, `outcall` 1 for the want in the cascade, keep 1), a go tick (sync module's call count,
`outcall` 1 for the `fresh` go, keep), and, after each answer (one wake: the sync module's need fell to 1, M9), the
next pick tick, which also clears the go's mark; one final tick (sync, keep). Ticks 2n + 1, wakes 7n + 2. If an answer
takes more than a second, its go mark gets a tick of its own (+1 tick, 3 wakes). Revision 3's n + 2 assumed all n
picks in one tick, which `may_call` forbids.

**Front, per hour:** period tick (`outcall` want, `signin`, keep: 3), go tick (3), answer step (`signin.fetch` 1; the
key age is not marked, BL10), sync tick (3), 5 keep ticks (3 each): 8 ticks, 25 wakes.

| Row | Ticks | Wakes | Groups |
|---|---|---|---|
| poll seconds: 2 × 2,716 + 1,728; 7 × 2,716 + 2 × 1,728 | 7,160 | 22,468 | 7,160 |
| parse slices (sync, parse, keep) | 816 | 2,448 | 816 |
| Front: 24 × 8 ticks, 24 × 25 wakes | 192 | 600 | 192 |
| 11 quiet bindings: keep 11 × 144, two phases; 16 wakes a round | 1,584 | 2,304 | 288 |
| data time | 10 | 25 | 10 |
| **total** | **9,762** | **27,845** | **8,466** |

| Mechanism | Bytes | Syncs |
|---|---|---|
| today | 76,032,000 | 172,800 |
| **K**: 9,762 × 64 + 27,845 × 56 + 8,466 × 40 | **2,522,728** | **16,932** |
| K, every outside call slower than a second: +2,740 ticks of 272 | 3,268,008 | 22,412 |
| K without `clock.keep` (8,154 ticks, 17,248 wakes, 8,082 groups) | 1,811,024 | 16,164 |

`perf.md`'s target of at most 2 MB is met without `clock.keep` and missed by 0.52 MB with it.

**An outage hour of one connector** (not in the idle day): `d1_sync` retries at 60 s doubling to 900 s
(`D1_SYNC_RETRY_FIRST_S`, `D1_SYNC_RETRY_MAX_S`), 7 attempts in the first hour, 4 an hour after. While a call is in
flight `need_s` is the give-up count, not 1 (BL9). An attempt is a pick, go, go-mark and failure tick and, if the call
hangs to its lost count, one more: about 5 × 272 + 56 = 1,416 bytes and 10 syncs; an hour about 5.7 KB and 40 syncs
(the first 9.9 KB, 70). Without the gate it would be up to 120 ticks an attempt.

### 9.3 Phase 3 (`mcp`, `people`, `reservations`)

Front 192 ticks, 600 wakes, 192 groups; `people` and `reservations` keep ticks only (288, 288, 144 shared groups):
480 × 64 + 888 × 56 + 336 × 40 = **93,888 bytes, 672 syncs** a day (without `clock.keep`: 16,896 bytes, 144 syncs);
today 18,024,384 bytes, 172,800 syncs.

## 10. Migration (BJ9, BL5, BL8)

### 10.1 Order

- **Modes.** `dense` (the driver ticks every binding every second; the applications until P751) and K. Each task
  leaves every merged test green with the applications dense, and its own K tests (driver, kit, fuzz) green. The
  applications run K first in P751, the task that also enables 5.2's K side.
- **Shared files.** A Front or Venue library module is instantiated in both applications, so its task moves
  `CLUB_PLAN_REFS` (`club_app.h:14`, `club_wiring_test.c:58`), `DEMO_SERVED_PLAN_REFS` (`demo_app.h:20`, used by
  `served_kit.c:12` and `demo_served_host.c:38`), `small.raw` (its runner, BF2: replay compares outputs, and wakes are
  outputs), the step bounds and marks of `phase3_plan_test.c` (lines 40–47: a tick step gains emit rows) and the
  `bytes=` lines of `tools/dump/new/golden/seed.dump` and `rich.dump` for the selector it grows. Those tasks are one
  chain. `DEMO_PLAN_REFS` (19) does not move: the unserved tally binds no clock.
- **Checks.** No merged check refuses an outlet that nothing emits (evwire findings 1–16, evreach 20–22): outlets and
  bindings can precede every emitter. `root_outlets_bound` (`root_wiring.c:197`) refuses an unbound outlet, so a
  system's `clock.wake` outlet and its application binding land in one task. evreach 22 needs a subscriber for an
  emitted kind: every posting module folds its own wake (M5) and the outlet exists before.
- **Idle test.** `idle_test.c` (line 43, 64) counts wakes apart from P733; P751 gives it its new form (only asked ticks).
- **Side by side:** at most two tasks. Chains: P720 → P721 → P723 → P724; P730 → P732; P731 → P733; P734 → … → P740.
  P722 runs beside P721, P725 beside P724, P726–P729 beside any, P741–P750 beside the P734 chain (they touch only
  their own directories: Money, Outside and Venue `staff` are placeholders or absent in both applications).
- **Owner.** P720–P731 change no module's behaviour (records differ only in a tick's `at_s` and `asked_s`) and can
  merge once this revision holds BL6–BL11; P720 merges when no porting task with a catalog listing `clock` is open
  (BL5). **P732 is the first that cannot**: it makes the applications store `clock.keep`'s wakes.

### 10.2 Tasks (`port.md` section 11 form; state added named in Paths)

| Id | Paths | Depends on | Tests by behaviour | Model |
|---|---|---|---|---|
| P720 | `lib/mod/clock/catalog/` (tick 16 bytes, `clock.wake`); the 17 listing catalogs (`&clock_wake_entry` appended, `<SUB>_CLOCK_WAKE`, lock); `tools/bench/phase3/tests/data/small.raw` (OPEN heads); `phase3_plan_test.c` lines 40–47 | — | `the_tick_is_16_bytes_with_at_s_and_asked_s`; `a_wake_has_after_s_and_from_s_and_no_range`; `no_listed_kind_moves`; `every_listing_lock_is_produced_again` | Opus |
| P721 | `lib/drv/clock/` (new; `dense` mode; `drvclock_due`, `drvclock_last`) | P720 | `no_tick_without_a_due`; `a_wake_from_a_tick_counts_from_that_tick`; `the_least_due_wins_and_a_tick_clears_it`; `no_tick_while_the_clock_has_not_passed_the_last`; `a_clock_read_backwards_ticks_nothing`; `no_second_tick_is_decided_while_one_is_held`; `a_held_tick_absorbs_its_hold_and_keeps_asked_s`; `a_refusal_with_a_cause_ticks_its_system_next_second`; `a_refused_routed_input_ticks_its_system`; `a_refusal_routed_back_without_a_cause_ticks_nothing`; `again_wakes_and_refusals_are_ignored`; `a_start_wake_counts_from_second_0`; `dense_mode_ticks_every_second`; fuzz under low space, jumps, refusals, restarts (the m2 sum) | Sonnet |
| P722 | `lib/drv/loop/` (slot 0 turns first, its held input offered before any `take`; tick part kept) | — | `the_first_driver_turns_first`; `its_held_input_is_offered_before_any_take` | Sonnet |
| P723 | `lib/drv/root/` (FIRST split the root under the gate's driver cap of 1,000 lines, see "Gate dry run on wave5" in decisions.md; then clock driver in slot 0, dense; `wire_clock` for ticks, wakes, kind-0 outlets; a kind-0 outlet to the socket and the clock); root memory marks pinned in `apps/club/app/tests/club_host_test.c` and `apps/demo/root/tests` if they move | P721, P722 | `dense_ticks_match_today_but_at_s_and_asked_s`; `a_refusal_of_front_reaches_the_socket_and_the_clock`; `a_wake_outlet_binds_to_the_clock`; `an_unbound_wake_outlet_stops_the_start`; `a_tick_binding_to_a_kind_not_named_clock_tick_stops_the_start` (P720: the loop could tell a misbound tick only by its size) | Sonnet |
| P724 | **Deferred (lead, 2026-12-12): folded into the dense-removal task after P751's one-week fallback; guarded meanwhile by `the_loop_ticks_nothing_itself_only_the_clock_slot_does` in both applications.** `lib/drv/loop/` (tick part removed; `drvloop_tick_test.c`, `drvloop_tick_limits_test.c`, `drvloop_missed_test.c`, `drvloop_long_test.c`, `drvloop_flood*_test.c`, `drvloop_fuzz.c` moved to P721's or rewritten) | P723 | the flood tests for the clock slot | Sonnet |
| P725 | `lib/sim/hostsim/` (accessors; 5.2's harness, K side off until P751) | P723 | `the_sim_clock_drives_the_clock_driver`; `a_client_reset_is_a_fuzz_step` | Sonnet |
| P726 | `lib/rt/evwire/` (finding 10's exception) | — | `a_cross_subsystem_handler_emitting_only_its_wake_is_accepted`; `one_emitting_anything_else_is_slot_unresolved` | Opus |
| P727 | `lib/rt/evtest/` (the `need` hook, P's narrowed exception, M9 and BL9 assertions, outputs skip `clock.wake`, wakes read apart) | P720 | `the_need_hook_runs_after_every_step`; `an_unchanged_module_is_excused_after_a_refusal`; `a_changed_one_is_not`; `a_non_tick_step_posting_more_than_1_fails`; `a_tick_for_1_that_does_nothing_fails` | Sonnet |
| P728 | `tools/clockcheck/` (new) | P720 | L1–L6 each on a passing and a failing log; `a_hold_is_reported_not_failed`; `a_skipped_l3_fails_under_a_controlled_clock` | Opus |
| P729 | `lib/mod/clock/keep/` (new, selector `clock.keep`) | P727 | `it_posts_600_at_start_and_every_tick` | Sonnet |
| P730 | `systems/front/system/`, `systems/venue/system/` (`clock.wake` outlets of `mcp`, `people`, `reservations`); `apps/club/app/club_app.c`, `club_app.h` (`CLUB_BINDINGS` 9 → 14: 3 wakes, Venue's refusals, Front's refusals to the clock), `club_wiring_test.c:61` | P720, P723 | `every_clock_subsystem_has_its_wake_bound`; `every_ticking_system_sends_refusals_to_the_clock` | Sonnet |
| P731 | `systems/demo_front/system/`, `systems/demo_tally/system/` (outlets); `apps/demo/app/demo_served.c`, `demo_app.h` (`DEMO_SERVED_BINDINGS`), `served_wiring_test.c` | P720, P723 | as P730 | Sonnet |
| P732 | `systems/front/system/`, `systems/venue/system/` (3 `clock.keep` instances); `club_app.h` (`CLUB_PLAN_INSTANCES` 22 → 25, `CLUB_PLAN_REFS` +4 each), `club_wiring_test.c:58–59`; `small.raw`; `phase3_plan_test.c`; `tools/dump/new/` (a `clock.keep` row, both goldens); `tools/parity/new/tests` where they count records | P729, P730 | `every_clock_subsystem_has_a_keep`; `an_idle_club_ticks_every_binding_at_least_every_600_s_in_k` (fuzz) | Sonnet |
| P733 | `systems/demo_front/system/`, `systems/demo_tally/system/tally_served.c` (2 instances); `demo_app.h` (`DEMO_SERVED_PLAN_INSTANCES`, `DEMO_SERVED_PLAN_REFS`); `apps/demo/root/tests/idle_test.c` (wakes apart); `apps/demo/exit/tests` where they count records | P729, P731 | `an_idle_server_appends_only_ticks_wakes_and_hourly_fetches` | Sonnet |
| P734 | `lib/mod/outcall/` (`wake_s` in `outcall.calls`) + the shared files of 10.1 | P727, P732, P733 | `a_want_posts_1`; `a_go_posts_1_then_its_lost_count`; `a_want_with_unknown_time_posts_60`; `a_hold_posts_its_seconds`; `started_posts_need`; P in fuzz | Sonnet |
| P735 | `lib/mod/declare/` (`wake_s` in `declare.progress`, 8 instances) + shared | P734 | `unsent_rows_post_1`; `one_wake_for_the_least_row_wait`; `a_routed_refused_row_posts_1`; `started_posts_need` | Sonnet |
| P736 | `lib/mod/signin/` (`wake_s` in `signin.limiter`; new tick handler) + shared | P735 | `a_new_window_posts_1_then_60`; `the_key_age_posts_its_rest_without_a_mark`; `the_key_expires_at_86400_counted_by_ticks` (AF1) | Opus |
| P737 | `lib/mod/signin/fetch/`, `lib/mod/signin/catalog/signin_catalog.h` (three marks and `wake_s` in `signin_pace`'s reserved fields: `signin.pace` keeps its size) + shared | P736 | `an_answer_marks_its_ages_and_posts_1`; `fetch_now_posts_1`; `in_flight_posts_nothing`; `started_posts_need` | Opus |
| P738 | `lib/mod/mcpserve/` (`wake_s`, `held_timeouts` appended to `mcpserve.calls`), `lib/mod/mcpserve/reply/reply.h` (mirror) + shared | P737 | `a_call_opened_posts_1_unless_wake_s_is_1`; `a_parked_call_posts_1_only_when_its_person_is_known`; `a_routed_refused_call_posts_1`; `a_held_call_closed_by_timeout_is_counted` | Sonnet |
| P739 | `systems/venue/people/people/` (`wake_s` in `people.seed`) + shared | P738 | `seeding_posts_1_until_done`; `started_posts_need` | Sonnet |
| P740 | `systems/venue/reservations/resv/` (`wake_s` in `reservations.book`) + shared | P739 | `an_incomplete_change_posts_1`; `started_posts_need` | Sonnet |
| P741 | `systems/venue/staff/shifts/` (`wake_s`) | P727 | `the_next_start_wake_is_at_most_3600`; `unknown_time_wakes_in_60`; `an_unfrozen_started_event_posts_1` | Sonnet |
| P742 | `systems/venue/staff/labourwatch/` (`wake_s`) | P727 | `the_next_rule_wake_is_at_most_3600`; `unknown_time_wakes_in_60`; `a_raise_owed_posts_1` | Sonnet |
| P743–P745 | `systems/money/bank/payreq/`, `systems/money/books/monthcheck/`, `systems/money/invoices/watch/` (one each, `wake_s`) | P727 | as P742 | Opus |
| P746 | `systems/outside/d1/d1_sync/` (`wake_s`) | P726, P727 | `in_flight_posts_the_give_up_count`; `not_configured_posts_nothing`; `a_retry_gate_posts_its_rest`; `run_wanted_posts_1`; `pull_again_posts_1`; `an_empty_missing_stream_posts_no_1` | Sonnet |
| P747 | `systems/outside/d1/d1_parse/` (`wake_s`) | P746 | `walking_posts_1`; `started_posts_1_while_walking` | Sonnet |
| P748 | `systems/outside/icash/icash_sync/` (`wake_s`) | P726, P727 | as P746, `not_configured_posts_the_config_count` | Sonnet |
| P749, P750 | `systems/outside/icash/icash_parse_menu/`, `icash_parse_receipts/` (one each) | P748 | as P747 | Sonnet |
| P751 | **the switch**: the applications on the asked clock; `dense` stays a config fallback for one week of production (lead, 2026-12-12), then goes with P724 in the dense-removal task (`lib/drv/clock/`, `lib/drv/root/`, `lib/drv/loop/`); `apps/club/app/`, `apps/club/clubd/`, `apps/demo/app/`, `apps/demo/root/` (`idle_test.c` new form), `apps/demo/exit/`; `small.raw`; `tools/parity/`, `tools/bench/phase3/`, `tools/bench/perf/`, `tools/convert/venue/` tests; `lib/sim/hostsim/` (K side on) | P724, P725, P728, P740 | 5.2 for both applications; `an_idle_server_appends_only_asked_ticks`; `clockcheck_passes_on_every_parity_and_bench_file`; `held_timeouts_are_zero`; 9.2 and 9.3 on a simulated idle day; re-examine `VENUE_INBOX_INPUTS` (5 under CG1) once dense ticks are wakes | Opus |
| P754 | `systems/front/mcpserve/` (`wake_s`) | P751 | while calls stay parked, mcpserve requests its own wake one second ahead (ruling CA1); `parked_calls_wake_in_1`; `no_parked_call_requests_no_wake` | Sonnet |
| P766 | **after the cutover, not in wave5's cutover scope** (lead, 2026-12-12, ruling CV): `lib/rt/evdecl`, `evplan`, `evstep`, `evwire`, `tools/evborders.py` (shared emit groups: `group`, `group_most` on `ev_emit`); `lib/mod/mcpserve/` (`caller.known` resumes every call parked on that email, in arrival order; the known handler's twelve envelope rows are one group of 4, with 4 `mcpserve.resumed` and 4 `http.send`; the moved call becomes a mask of the step's resumed calls); `systems/front/system` (`step_bytes` 4,194,304); `tools/parity/new` (blob store 113,311,744); `tools/bench/perf/tests/perf_drive_test.c` (the four first calls' pin, measured in both modes); `apps/club/app/tests/club_first_calls_test.c`; notes `plan/wave5/p766-known-resumes.md` | P751 | the rt group tests; `known_sends_every_call_parked_on_its_email`; `four_parked_on_one_email_resume_on_one_known_in_order`; `a_known_that_sends_every_parked_call_posts_no_wake`; `four_first_calls_are_all_answered_in_the_known_second`; `club_first_calls` (asked and dense); writes reorder only as listed in the notes | Opus |

### 10.3 Size

About 340 net new lines of infrastructure, 300 for `tools/clockcheck`, 1,260 in modules and wiring (5 library
modules ≈ 60, 12 system modules ≈ 55, keep 80, 4 wirings 20, applications 60): **≈ 1,900**. Tests: about 70 merged
files change (the kit's `outputs_skip_clock_wake` spares the 52 module tests that read a tick step's outputs), about
30 new.

## 11. Answers to the reviews

| Finding | Under K |
|---|---|
| N-B1, N-B2, N-M1, N-M4, N-m2 | fall away with W (no table, cancel, `ref` or tail) |
| N-M2 | 5.1 and 5.2; N-M3: D5; N-M5: the window kept (9.1); N-M6: 10.3; N-m1: 6; N-m3: M7, D1, D2; N-m4: 8; N-m5: `declare` one wake; N-m6: one count per flying slot (`outcall_rules.c:136`) |
| R3-M1 D5 by origin | D5 by `cause ≠ 0` (BL6); `a_refused_routed_input_ticks_its_system`; L5, L6 |
| R3-M2 not green task by task | 10.1 and the rows: wiring and bindings first (P730, P731), keep next (P732, P733), each module task carries the shared files it moves |
| R3-M3 `need_s` of 1 that buys nothing | 5.1 mirrors each handler's gates; outage hour 9.2; BL9 assertion in the kit |
| R3-M4 a held tick blocks the next | D3, D4 (BL7); `no_second_tick_is_decided_while_one_is_held` |
| R3-m1 counting under holds | BL7: W6's absorption kept; late by a hold, never early (8) |
| R3-m2 key age | no mark (BL10); 8 and 12.1 |
| R3-m3 P not tight | M9; kit assertion |
| R3-m4 exception too wide | 5.1: only modules whose state is unchanged since the refusal |
| R3-m5 L3 and L6 | L3's skip never silent (BL3); L6 checks `asked_s` |
| R3-m6 real fields | 5.1 (`declare`: `progress.rows[p]` and the `rows_of` read, `going` is a local) |
| R3-m7 state per task | the rows of 10.2 |
| R3-m8 `again` refusals | D5: ignored |

## 12. Settled, and where BL needs a change

Settled by BL: BK2 covers tick steps (BL2); P's exception and in-flight cover (BL3); held ticks (BL7, replacing
revision 3's D4, whose early-ending case R3-m1 showed).

1. **BL10's "at most one second early" holds only for a quick answer.** Sequence: `go` at tick s; the go-mark tick
   at s+1 (`outcall` then posts its lost count); the keys' answer at s+30.5 (non-tick; age 0, no mark); the next tick
   at s+31 (`signin.fetch`'s marks) adds `1 + missed` = 30: the keys are distrusted 29.5 s early. The bound is the lost
   count, ≤35 s; still fail-closed, so the ruling's choice stands, with this bound.
2. **BL9's "every record that lifts a gate is an opening path" cannot be met for gates lifted by another
   subsystem's records**, which a module may read but not handle (host D36, port D42, evwire finding 10; BK4 excepts
   `sync.run_wanted` only). Sequence: at 09:50 `shifts` posts `min(next start 13:00, 3,600)`, due 10:50; at 10:00 the
   calendar subsystem stores an event starting 10:20; `shifts` cannot handle it; the event is frozen at 10:50, 30
   minutes after its start (dense: 10:20). The same holds for the watchers' money and venue reads (up to 3,600 s) and
   for `d1_sync`'s push of an outbound change (up to the 60 s `D1_SYNC_RESV_PERIOD_S`). Proposed for the lead: extend
   BK4's exception to a handler of each such kind whose only emit is the instance's own `clock.wake` of 1 (cost: one
   wake and a synchronising tick per change); otherwise state these bounds as tolerances.
3. **BL4's figures move with BL7's field**: 2.52 MB and 16,932 syncs a day (`perf.md`'s 2 MB is met without
   `clock.keep`, 1.81 MB), break-even about 39,000 calls for syncs and 112,000 for bytes.

## 13. Paragraph for briefs of porting tasks in flight

> Time stays a count of seconds lowered by ticks, but ticks will come only when asked for (`plan/wave5/perf-ticks.md`
> revision 4, mechanism K, rulings BK and BL). Write every `clock.tick` consumer so it is right after any gap: lower
> counts by `1 + missed` (D39), never assume one tick a second, and make every expiry test level-triggered
> (`left ≤ 1 + missed`, also true at 0). Mark `fresh` every count or age set outside a tick step (BJ5). Keep in state
> what lets one pure function `need_s(state, reads, time_known)` return the seconds until your tick handler would next
> act, mirroring its gates: 1 for a `fresh` mark or a continuation, the give-up count while an operation is in flight,
> none without configuration, 60 while the time is unknown, at most 3,600 for a data time. List every record that
> opens a wait or lifts a gate, handle each one of your subsystem yourself, and name those of other subsystems in your
> README. Give every wait that survives a start a duty in your `rt.started` handler. Do not emit `clock.wake` yet:
> tasks P720 onward add it in one place per module, with the predicate test.

## Changes in revision 4

1. `clock.tick` gains `asked_s` (16 bytes fixed, 64 a record); D3 and D4 rewritten for BL7 (none decided while one is
   held; the held tick absorbs its hold); `from_s` of a tick step is the pushed `at_s` (2).
2. D5 takes every kind-0 outlet with a cause, `again` ignored (BL6); L1–L6 and the precision table rewritten (5.3, 8).
3. `need_s(state, reads, time_known)` per module with the handlers' gates and real fields; every gate-lifting record in
   the inventory; the BL9 and M9 kit assertions; the narrowed exception of P (3, 5.1, M9).
4. No mark on the key age, three in `signin.fetch` (BL10).
5. Figures recomputed: 64-byte ticks, poll seconds 2n + 1 (one operation at a time), Front's answer step one wake;
   an outage hour (9).
6. Tasks P720–P751 green one by one: wiring and bindings before keep, keep before modules, shared pinned files in each
   module's row, chains and the two-at-a-time lanes, the owner's line at P732 (10).
7. Third review's findings answered (11); 12 rewritten with three points on BL; the brief paragraph follows BL9 (13).
