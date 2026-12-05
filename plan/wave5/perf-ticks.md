# Ticks only while a module waits, plus a heartbeat (T2): design (P704d)

*2026-12-05 · task P704d · design only, nothing built · read on `wave5` 3100359 · figures from `perf.md` (P701)*

## 0. Recommendation

1. Take **(c)**: the host ticks a binding when a module asked with a stored outlet `clock.wake {after_s}`, plus a
   **600 s heartbeat** per binding. `1 + missed` stays the seconds since the binding's last tick: no fold changes.
2. Idle, computed: **0.39 MB and 3,804 syncs a day** for the whole application (76.0 MB and 172,800 today); 0.27 MB
   of it is wake-driven ticks, nearly all starting connector polls. Phase 3: 18.0 MB → **34 KB**, 336 syncs.
3. Every deadline keeps its exact second (section 5): a step that opens a wait asks for the next second, and a
   tick step asks for its least count.
4. Cost: 18 modules gain a wake rule, 17 catalogs one entry, plus the loop's clock part, `lib/drv/root` and two
   applications. The loop merges first with heartbeat 1 s, **which is today's behaviour**; 600 s is the last step.
5. Risk: a module that forgets a wake fires up to 600 s late, which for `mcpserve` is past the socket's 110 s hold.
   Proof: per module, a differential fuzz (dense against sparse ticks: same records, same seconds; section 6).
6. Not T1 (one tick per system): it saves 89 KB a day under T2 and needs D36 changed. Not (d) (a wake read from
   state): the schedule would not be in the log.

## 1. What is built today

| Item | As built | File |
|---|---|---|
| Record | `clock.tick {missed u32, reserved u32}`, external, consumed. Time is the head's `time_us` (`INT64_MIN` when unsynced; every module ignores such a tick) | `lib/mod/clock/catalog/README.md`, `clock_catalog.c` |
| Schedule | every whole second of the monotonic clock is one due second for every binding; the first turn pushes one tick and fixes the schedule | `lib/drv/loop/src/drvloop_ticks.c` (`seconds_due`), `lib/drv/loop/README.md` "Ticks" |
| Missed | one tick per binding per turn; a held tick (full inbox, low space) adds the seconds due to its `missed` | `drvloop_ticks.c` (`tick_binding`, `add_to_held`), ruling W6 |
| Bindings | one per subsystem whose catalog lists `clock` and has an instance that handles it (D42, D36): 15 in the whole application, 3 in phase 3 (`mcp`, `people`, `reservations`) | `apps/club/app/club_app.c` lines 56–58, `port.md` D42 |
| Counting | every deadline, period, give-up and age is seconds in state, lowered (or raised) by `1 + missed` in a fold of the tick; a wait opened since the last tick is `fresh` and the next tick does not count it | `port.md` D39, rulings AE2, AF1; e.g. `lib/mod/outcall/src/outcall_rules.c` (`outcall_left_after`) |
| Cost | 56 bytes a tick record, 40 a COMMIT, one group a second: 880 bytes a second, **76,032,000 bytes and 172,800 syncs an idle day** | `perf.md` section 4 |
| Rulings | G10 (`rulings.md` G item 10: "appends nothing but ticks"), D23 (no extra tick after a write, N5), AH3 (the option of this design, `decisions.md` "stored clock ticks on an idle server") | `rulings.md`, `port.md` D23 |

## 2. Inventory of `clock.tick` consumers

"Fold" counts in state; "handler" acts. `missed` says whether the code reads it. "Needs" is the kind of time:
**deadline** (an exact second: V1, AE2, AF1), **period** (polls, back-offs, watchers), **continuation** (a batch or
walk done one piece a tick), **data time** (the tick's `time_us` compared with a time that is data: a local day,
an event start; D39). Views take time from their own step's head and read no tick. Phase 3 ships the first five
rows' Front modules and the `people` and `reservations` rows.

| Binding | Module | File | Fold, handler | What a tick does | `missed` | Needs | Wake under (c) |
|---|---|---|---|---|---|---|---|
| Front `mcp` | `mcpserve` (calls) | `lib/mod/mcpserve/src/mcpserve_fold.c`, `mcpserve_calls.c` | fold | counts each call's `left_s` (100 s, `MCPSERVE_WAIT_S`), clears `fresh` | yes | deadline | least `left_s` |
| | `mcpserve` (resume) | `lib/mod/mcpserve/src/mcpserve_resume.c` | handler | resumes one parked call whose caller became known | via `mcpserve_call_ends_at` | continuation (polls state) | 1 while a call is parked |
| | `mcpserve.reply` | `lib/mod/mcpserve/reply/src/reply_on.c`, `reply_calls.c` | handler | answers "outcome unknown" at 100 s (J7) or internal failure after a routed refusal (`host.md` D26) | yes | deadline | least `left_s`; 1 after a refusal |
| | `declare` | `lib/mod/declare/src/declare_fold.c`, `declare_send.c` | fold, handler | counts row waits (`DECLARE_WAIT_S` 60), resends | yes | deadline | least `left_s` |
| | `outcall` | `lib/mod/outcall/src/outcall_fold.c`, `outcall_on.c` | fold, handler | counts start-by 5 s, lost 15 s, holds to 3,600 s; ends lost calls; **sends ready wants** | yes | deadline, continuation | least count; 1 while a want is ready |
| | `signin` (keys, limiter) | `lib/mod/signin/src/signin_fold.c`, `signin_rules.c` | folds only | raises the keys' `age_s` (AF1, 86,400); counts the limiter's 60 s window (`SIGNIN_LIMITER_WINDOW_S`) | yes | deadline | needs a handler: `86,400 − age`; window end while lines are counted |
| | `signin.fetch` | `lib/mod/signin/fetch/src/signin_fetch_fold.c`, `signin_fetch_on.c`, `signin_fetch_pace.c` | fold, handler | ages; starts a fetch every 3,600 s, back-off 60–900 s, trigger gap 60 s | yes | period | least due age |
| Venue `people` | `people` (seed) | `systems/venue/people/people/src/people_seed.c` | handler | resends the next seed batch (`PEOPLE_BATCH` 64) until `done` | no | continuation | 1 until `done` |
| | `declare` | as Front | fold, handler | as Front | yes | deadline | as Front |
| Venue `reservations` | `resv` | `systems/venue/reservations/resv/src/resv_on_outcome.c` | handler | fails at most `RESV_TICK_FAILS` (2) waiting changes with incomplete texts | no | continuation | 1 while one is left |
| | `declare` | as Front | | | | | |
| Venue `staff` | `shifts` | `systems/venue/staff/shifts/src/shifts_freeze.c` | handler | freezes events whose start passed (31-day lookback) | no | data time, continuation | 1 while more to freeze, else next event start |
| | `labourwatch` | `systems/venue/staff/labourwatch/src/labourwatch_watch.c` | handler | raises one finding or schedule warning (day 25) per tick | no | data time | 1 after a raise, else next local day |
| Venue `calendar`, `feedback` | `declare` | as Front | | | | deadline | as Front |
| Money `bank` | `payreq` | `systems/money/bank/payreq/src/payreq_watch.c` | handler | one overdue or card-gap raise per tick (14 nights back) | no | data time | 1 after a raise, else next local day |
| Money `books` | `monthcheck` | `systems/money/books/monthcheck/src/monthcheck_watch.c` | handler | month rules due on days 2, 7, 8, 10 | no | data time | as `payreq` |
| Money `invoices` | `watch` | `systems/money/invoices/watch/src/watch_tick.c` | handler | one unpaid-invoice raise per tick | no | data time | as `payreq` |
| Money `money`, `pos`; Outside `sync` | `declare` | as Front | | | | deadline | as Front |
| Outside `d1` | `d1_sync` | `systems/outside/d1/d1_sync/src/d1_sync_tick.c`, `d1_sync_fold_marks.c`, `d1_sync_count.c` | fold, handler | counts 5 stream periods (60, 600, 600, 3,600, 3,600 s), retries (60–900 s), give-up 120 s, holds; plans the next pull | yes | period, deadline | least of `left_s[]` |
| | `d1_parse` | `systems/outside/d1/d1_parse/src/d1_parse_on.c` | handler | emits the next parse slice of an open walk | no | continuation | 1 while walking |
| Outside `icash` | `icash_sync` | `systems/outside/icash/icash_sync/src/icash_sync_tick.c` (periods in `icash_sync.h`) | fold, handler | as `d1_sync`: 600 s catalog, 120 s / 900 s receipts, retries | yes | period, deadline | least count |
| | `icash_parse_menu`, `icash_parse_receipts` | `.../icash_parse_menu/src/icash_parse_menu_tick.c`, `.../icash_parse_receipts/src/icash_parse_receipts_tick.c` | handler | next parse slice | no | continuation | 1 while walking |
| Outside `viva` (not written, `port.md` 11) | vivasync, viva parse | old `systems/club/viva/vivasync/vivasync.h` | | periods 900 s (wallets), 1,800 s (sales, account), 21,600 s (beneficiaries), spacing 2 s | | period | least count |
| Demo | `demo_front` `mcp`, `demo_tally` `counts` | `systems/demo_front/system/front_system.c`, `systems/demo_tally/system/tally_served.c` | Front's library modules; `declare` | | | | as Front |

The old code's tick reactors (`port.md` 4.1: `keysync` now `signin.fetch`, `payreq`, `monthcheck`, `d1sync`,
`icashsync`, `invoices`, `resv`, `contracts` now `labourwatch`, `shifts`, `vivasync`, `root/app`) are all covered
above. The old extra tick after every write is already gone (D23). The runtime (`lib/rt`) reads no tick.

## 3. Mechanisms compared

**(a) Declared period per binding.** The application's binding row carries `period_s`, and the loop ticks each
binding every N seconds. **(b) Stored wake.** A module emits `clock.wake {after_s}`, an outlet of its subsystem
bound to the clock part, and the loop ticks the binding at the earliest asked second. **(c) Both:** (b) plus a
heartbeat from (a). **(d) Wake read from state:** each tick module declares a pure function `least_s(state)`, which
the host evaluates after each commit; nothing is stored.

| Question | (a) period | (b) wake | (c) wake + heartbeat | (d) read from state |
|---|---|---|---|---|
| What is stored | ticks every N s | ticks at asked seconds, and each `clock.wake` (56 bytes) | as (b), plus a tick every 600 s per binding | ticks only |
| Who decides | the application, statically | the module, in a step, as a record | as (b); the application sets the heartbeat | the host, by calling into modules outside a step |
| Exact deadlines | only with N = 1 (Front: 100 s, 15 s, 5 s) | yes (5.2) | yes | yes |
| Replay | sees the stored ticks; never consults a clock | the same; the wakes are re-emitted and compared like every record (BF2) | as (b) | sees ticks; why a tick came is not in the log |
| `rt.started` (V1) | waits end there; ticks every N | the first turn ticks every binding (as today); every handler re-declares its least count, so the loop's memory is rebuilt from steps | as (b) | the host evaluates every function after open |
| Missed stretch (W6) | `missed` adds the held seconds, as today | as today: a held due tick adds seconds | as today | as today |
| Host down an hour | the monotonic schedule restarts; downtime is not counted (as today: `next_tick_ms` < 0 at start) | as (a); a count resumes where it stood | as (a) | as (a) |
| A module forgets | n/a | its waits stall until some other tick of the binding | late by at most the heartbeat | late until the function is fixed |
| New surface | a column in the binding row | one catalog entry, one outlet binding per subsystem, the loop's due table | both | a host-to-module call outside a step, a new `evdecl` field, a guard for it |
| Fits "events everywhere" | yes | yes | yes | no: driver behaviour derived from unstored data |

(a) alone cannot save Front: its 100 s reply and the outcall's 5 s and 15 s need N = 1, so Front keeps 172,800
syncs a day (section 8). (d) stores least and needs no rule about fresh waits, but the tick schedule then depends on
code that replay never runs, and the owner's direction is events everywhere. **(c)** is the recommendation.

### 3.1 The rules of (c)

The loop keeps, for each tick binding `i`: `last_s[i]`, the monotonic second of its last pushed tick; `due_s[i]`,
the earliest asked second (none at start); and `beat_s[i]`, from the binding row (0 means no heartbeat).

| # | Rule | Where |
|---|---|---|
| L1 | Binding `i` is due at second N when N ≥ `due_s[i]`, or N ≥ `last_s[i] + beat_s[i]` rounded up to a multiple of `beat_s[i]` (so heartbeats of all bindings share one group) | `lib/drv/loop/src/drvloop_ticks.c` |
| L2 | A pushed tick carries `missed = N − last_s[i] − 1` (the seconds since that binding's previous tick, minus one), then sets `last_s[i] = N` and clears `due_s[i]`. A held tick adds seconds as today | same |
| L3 | A committed `clock.wake {after_s}` of the subsystem of binding `i`, delivered at second N, sets `due_s[i] = min(due_s[i], N + max(1, after_s))` | the loop's delivery of outlets; `lib/drv/root/src/root_wiring.c` binds it |
| L4 | The first turn ticks every binding once (as today) | same |
| L5 | A tick step refused by the runtime sets `due_s[i] = N + 1`: its folds ran (AE4) but its wakes were dropped. The loop learns of it from the tick kind's `rt.step_refused` outlet, bound to the clock part. This rule is new | `root_wiring.c`, `drvloop_ticks.c` |
| M1 | A tick handler whose module has a count running emits one `clock.wake` with the least count. With a continuation (a batch, a walk, a raise backlog, a ready want) it emits `after_s = 1` | every module of section 2 |
| M2 | A handler that emits the record whose fold opens a wait (AE1) emits `clock.wake {1}` in the same step, unless a wait of the module is already `fresh`, which means a wake was already sent this second | same |
| M3 | A module that compares the tick's time with a data time emits the seconds until that time (the next local day, the next event start), at least 1 and at most 86,400. If the time is unknown it emits nothing, and the heartbeat comes | watchers, `shifts` |
| M4 | Folds do not change: they count `1 + missed` (D39), and `fresh` keeps today's meaning, because M2 brings the next tick within a second as today | none |

## 4. The heartbeat

| Question | Answer |
|---|---|
| Period | 600 s per binding (application's binding row; 0 allowed). At 60 s it would cost 1.27 MB and 2,880 syncs a day (section 8) |
| Carries | a plain `clock.tick`; `missed` counts the seconds since the binding's last tick (L2) |
| Why kept | (1) liveness of the log: a reader sees the server was up within 10 minutes; (2) a bound on any lost wake (M1–M3 bugs, an unknown wall clock, a refused step before L5); (3) day rules see a new local day even with a wall clock set wrong. **Not** for W6: low space is read at every `evhost_run`, idle runs included (`lib/drv/loop/README.md` step 5), and needs no tick. **Not** for AF1: the key age is exact at every tick because `missed` carries the gap; `signin` wakes at `86,400 − age` (M1) |
| T1 (one record per system) | Not worth it under T2: 4 records instead of 15 every 600 s saves 88,704 bytes a day, and it needs one tick delivered to several subsystems, which D42 and host D36 forbid (a kind belongs to one subsystem) |

## 5. Deadline precision

### 5.1 Tolerances

"Today" is the bound on lateness with a tick every second. "Under (c)" holds if M1 to M3 and L1 to L5 hold.
"Bound if a rule fails" is the heartbeat.

| Wait | Where | Today | Under (c) | Bound if a rule fails |
|---|---|---|---|---|
| reply "outcome unknown" at 100 s (J7) | `mcpserve`, `mcpserve.reply` | its second | its second | 600 s; past the socket's 110 s hold (`lib/drv/socket/README.md`), the client would see `TIMEOUT`. **Must hold exactly** |
| internal failure after a routed refusal (`host.md` D26) | `mcpserve.reply` | next second | next second (M2 on the refusal's step) | 600 s; past the 110 s hold |
| outcall start-by 5 s, lost 15 s, wait 35 s, holds | `outcall` | its second | its second | 600 s |
| ready want sent | `outcall` | next second | next second (M1, M2) | 600 s |
| declare row wait 60 s | `declare` | its second | its second | 600 s |
| limiter window 60 s | `signin` | its second | its second | 600 s, stricter only (lines stay counted) |
| key age 86,400 s (AF1) | `signin` | its second | its second | 600 s more trust |
| fetch period 3,600 s, back-off 60–900 s | `signin.fetch` | its second | its second | 600 s |
| connector periods, retries, give-up 120 s (V1 waits for outcall answers) | `d1_sync`, `icash_sync`, viva | its second | its second | 600 s |
| socket request and hold deadlines (AX2) | `lib/drv/socket` | driver time, no tick | unchanged | unchanged |
| continuations: seed batch, 2 failures, freeze batch, parse slice, a raise backlog | `people`, `resv`, `shifts`, parse modules, watchers | one per second | one per second (M1) | one per 600 s |
| day rules (overdue, card gap, month checks, unpaid, labour, schedule) | watchers | within a second of the local day | within a second (M3) | 600 s, "within a minute" is not met only if M3 fails |
| freeze at event start | `shifts` | within a second | within a second (M3) | 600 s |

### 5.2 Why no wait is missed or fires late

1. **The counts stay exact.** By L2, every tick of a binding carries the exact number of seconds since that
   binding's previous tick. The folds subtract `1 + missed` (D39), so after any tick each count equals the count
   under dense ticks, with that tick's second as the reference. The only exception is `fresh`, which skips one
   tick.
2. **`fresh` skips at most one second, as today.** A wait opens by the fold of the module's own record (AE1), in
   a step at second s. By M2 that step carries a wake of 1, so by L3 the binding ticks at s+1 (or earlier if it
   was already due). That tick clears `fresh` and counts nothing, exactly as a dense tick at s+1 does today.
3. **Every running count is asked for.** After any tick step, by M1, the binding is due at most at the least
   running count. A count ends exactly when the tick that brings it to zero arrives (the handler's test, e.g.
   `mcpserve_call_ends_at`, is unchanged).
4. **Nothing else lowers a count.** Between ticks, only the folds of other records change state. A new, shorter
   wait is covered by step 2. A count that is raised again (a re-armed hold) is set by a fold of the module's own
   record, in a step whose handler applies M2.
5. **Restarts.** V1 ends driver waits at `rt.started`. Periods resume their counts, and L4 ticks every binding at
   the first turn, where M1 re-declares.
6. **Failures are bounded.** A refused tick step is retried at the next second (L5). Anything else is bounded by
   the heartbeat (L1). An unsynced wall clock delays only data-time rules (M3), and the heartbeat bounds those too.

## 6. Proof plan

| Part | Tests by behaviour |
|---|---|
| `lib/mod/clock/catalog` | `the_lock_grows_by_the_wake_entry`; `wake_after_is_saturated_not_refused` (a payload of 0 or above 86,400 still ticks: at +1, or capped by the heartbeat); README: `missed` is "seconds since this binding's previous tick, minus one" |
| `lib/drv/loop` (clock part) | `no_tick_while_nothing_is_due`; `a_wake_brings_a_tick_at_its_second`; `a_wake_of_one_ticks_the_next_second`; `the_earliest_wake_of_a_binding_wins`; `a_tick_carries_the_seconds_since_its_bindings_last_tick`; `a_tick_clears_its_bindings_wakes`; `the_heartbeat_ticks_a_binding_with_no_wake`; `heartbeats_of_all_bindings_share_a_second`; `a_heartbeat_of_one_second_is_todays_schedule` (every existing tick test passes with it); `a_refused_tick_step_ticks_again_next_second`; `the_first_turn_ticks_every_binding`; the tick guarantee (`drvloop_flood_test`) restated for due ticks; fuzz `drvloop_fuzz` with a model that wakes at random seconds and jumps the monotonic clock |
| `lib/drv/root` | `every_tick_binding_has_its_wake_outlet_bound_to_the_clock`; `a_wake_outlet_without_a_tick_binding_is_refused_at_start`; `the_heartbeat_comes_from_the_binding_row`; `a_heartbeat_of_zero_is_accepted` |
| every countdown module (`mcpserve`, `mcpserve.reply`, `declare`, `outcall`, `signin`, `signin.fetch`, `d1_sync`, `icash_sync`, viva) | `a_tick_with_a_count_running_wakes_at_the_least_count`; `opening_a_wait_wakes_the_next_second`; `a_second_wait_in_the_same_second_sends_no_second_wake`; `nothing_running_sends_no_wake`; `a_tick_after_a_gap_of_n_seconds_ends_a_wait_of_n` |
| every continuation (`people`, `resv`, `shifts`, `d1_parse`, `icash_parse_*`, watchers' backlog, `outcall` ready wants, `mcpserve` parked calls) | `more_left_wakes_in_one_second`; `the_last_piece_sends_no_wake` |
| every data-time module (watchers, `shifts`) | `wakes_at_the_next_local_day`; `wakes_at_the_next_event_start`; `an_unknown_time_sends_no_wake` |
| **differential fuzz, every module** (new kit helper in the bench kit, T521's line) | the module's fuzz inputs are fed twice. Once with a tick every second; once with ticks only at the seconds L1–L5 give from the module's own wakes, plus the heartbeat. Pass: the same records other than `clock.tick` and `clock.wake`, at the same seconds. This is the "model that jumps time" |
| whole application | `tools/bench/perf` idle step for one simulated idle day under `hostsim`: tick records, wakes, bytes and syncs against section 8; the day's file replays `SAME` with `evreplay_run`; the phase 3 parity cases still pass, with the transcripts unchanged except for tick counts |

Merged tests that change expectation:
- `lib/drv/loop/tests`: `drvloop_tick_test`, `drvloop_missed_test`, `drvloop_long_test`, `drvloop_flood*_test`,
  `drvloop_tick_limits_test`, `drvloop_fuzz`. They pass unchanged with heartbeat 1 s and gain sparse variants.
- `lib/drv/root` wiring tests; `apps/club/app/tests/club_wiring_test.c` and `club_host_test.c` (outlet bindings,
  `every_outlet_has_a_binding`).
- The guard tests of each module: their `emits` lists gain `clock.wake`.
- `tools/bench/phase3` and `tools/bench/perf` idle figures; `hostsim_quiesce` (calm for 2 s) reaches calm sooner.

## 7. Migration

### 7.1 Order (one module per task, H3)

| Step | Paths | Change | Size (lines, estimated) |
|---|---|---|---|
| 1 | `lib/mod/clock/catalog/` | entry `clock.wake {after_s u32, reserved u32}`; README `missed` wording | +25 |
| 2 | `lib/drv/loop/` | L1–L5; heartbeat per binding (default 1 s: no behaviour change) | +90 |
| 3 | `lib/drv/root/` | wake outlet binding, heartbeat column, `rt.step_refused` of tick kinds to the clock | +40 |
| 4 | the 17 catalogs that list `clock` (Front `mcp`; Venue `people`, `reservations`, `calendar`, `staff`, `feedback`; Money `bank`, `books`, `invoices`, `money`, `pos`; Outside `d1`, `icash`, `viva`, `sync`; demo `mcp`, `counts`) | a `<sub>.clock_wake` kind; locks grow | +5 each |
| 5 | library modules: `lib/mod/mcpserve`, `lib/mod/mcpserve/reply`, `lib/mod/declare`, `lib/mod/outcall`, `lib/mod/signin` (gains a tick handler), `lib/mod/signin/fetch` | M1, M2; a `<m>_least_s(state)` | +20 to +40 each |
| 6 | Venue `people`, `resv`, `shifts`, `labourwatch`; Money `payreq`, `monthcheck`, `watch`; Outside `d1_sync`, `d1_parse`, `icash_sync`, `icash_parse_menu`, `icash_parse_receipts` | M1–M3 | +15 to +40 each |
| 7 | systems `front`, `venue`, `money`, `outside`, `demo_front`, `demo_tally` | bind each wake outlet | +2 each |
| 8 | `apps/club/app`, `apps/demo/app` | heartbeat 600 s: the switch | +5 each |
| 9 | `tools/bench/phase3/tests/data/small.raw` | regenerated by its tool, because the plans' catalog locks change (BF2) | — |

Steps 1–3 come first and may merge alone. Steps 4–7 go per subsystem, each catalog with its system's modules
behind it; library modules (step 5) come before the systems that use them. Step 8 comes only after every module of
its application has passed the differential fuzz. In all, **18 modules** change (6 library, 4 Venue, 3 Money,
5 Outside), plus 17 catalogs, 6 systems, 2 drivers and 2 applications. viva's modules are written with the rules
from the start.

### 7.2 Paragraph for the briefs of porting tasks in flight

> Ticks will become sparse (`plan/wave5/perf-ticks.md`, T2, pending the owner's ruling). Write every `clock.tick`
> consumer so it is right when a tick comes after any gap: count `1 + missed` seconds (D39) and never assume one
> tick a second. Keep in state what lets one pure function `<m>_least_s` return the least seconds left over the
> whole module, and mark every continuation (a batch, a walk, a raise backlog, a ready request) so that the
> function can say "1". Open waits only by folds of your own records (AE1), and keep `fresh` as today. Do not poll
> in a tick handler for an input whose own step can act. Do not emit `clock.wake` yet: the T2 tasks add it in one
> place per module.

## 8. Figures (computed from `perf.md`: 56 bytes a tick or wake record, 40 a COMMIT, 2 syncs a group)

Idle-day tick steps under (b): `signin.fetch` 24 (3,600 s); Venue `staff` about 3 (two event starts, one local
day); Money's three watchers 3 (one local day each); `d1` 1,440 (60 s); `icash` 192 (600 s and 900 s periods);
viva 96 (900 s and its multiples); `declare`, `people`, `resv`, `sync` 0 when nothing is open. In total 1,758
ticks, each with one wake. The 1,728 Outside tick steps are the first steps of polls whose groups M3b counts
anyway.

| Mechanism | Tick and wake records a day | Groups a day | Bytes a day | Syncs a day |
|---|---|---|---|---|
| today (15 bindings, 1 s) | 1,296,000 | 86,400 | 76,032,000 | 172,800 |
| (a) Front 1 s, the other 14 at 60 s | 106,560 | 86,400 | 9,423,360 | 172,800 |
| (b) wakes only | 3,516 | 1,758 | 267,216 | 3,516 |
| **(c) wakes + heartbeat 600 s** | 5,676 | 1,902 | **393,936** | **3,804** |
| (c) with heartbeat 60 s | 25,116 | 3,198 | 1,534,416 | 6,396 |
| (c) 600 s with T1 (4 heartbeat records) | 4,092 | 1,902 | 305,232 | 3,804 |
| phase 3 application (3 bindings): today, measured | 259,200 | 86,400 | 18,024,384 | 172,800 |
| phase 3 application under (c) | 480 | 168 | 33,600 | 336 |

Under load nothing grows: a binding still gets at most one tick a second. M2 adds at most one 56-byte wake per
module per second: 2.6% of a `people.update` (`perf.md` 2.1) when calls are slower than one a second, less under
load.

**Connector polls (M3b, about 57 MB a day predicted, `port.md` 4.9).** T2 does not change them: a poll's records
are not ticks, and its periods are the module's own. What would change them:
- Longer idle periods. d1 `EVENTS` and `SERIES` at 600 s are 144 × 110,200 bytes (15.9 MB); at 3,600 s they would
  be 2.6 MB. icash `ITEMS` and `GROUPS` at 600 s are 144 × 212,700 bytes (30.6 MB).
- A digest per record in the parse modules, so that an unchanged pull stores no put. This removes the puts of an
  unchanged pull; whether the body is stored again depends on the blob store (named by hash, V2), which T677a–c
  measure.

## 9. Open points for the ruling

| Point | Proposal |
|---|---|
| G10 / AH3 | Replace "appends nothing but ticks" with "appends nothing but wakes, the ticks they ask for, and one heartbeat per binding every 600 s"; with heartbeat 0 the owner's first rule ("appends nothing") holds for an application without connectors |
| `mcpserve` parked calls | today resumed by polling every tick; resuming on the routed `caller.known` would remove up to 100 ticks a parked call (separate task, not needed for T2) |
| L5 | new: the clock part learns of a refused tick step; without it the bound is the heartbeat, which is too late for `mcpserve` (5.1) |
| `signin` | gains a tick handler (today folds only) to emit its wake |
