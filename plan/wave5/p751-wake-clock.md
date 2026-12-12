# P751: the wake-based clock (design for the lead, before coding)

## P751 summary (cutover notes)

P751 switched the parity runner to the asked clock, which answers outside calls inline. Trial: 846/850 targets.
Differences are accepted only by written entries in these classes:
- end settle: a stamp moved forward to the step's settle end;
- boot lead: a stamp, or now a formatted local minute, the new run wrote inside its start rest, moved back by exactly the boot lead;
- forward-at calm landing;
- poll phase: one offset per call series of polls;
- poll-edge: a poll at the case's edge that one side lacks;
- restart cut: a pull cut short by a restart, in cases that have a restart;
- unanswered-repeat: d1 only, one per case; one unanswered status-0 poll whose nearest same-call neighbour (never the cold empty-cursor poll) has the same request.
Lead entries, 4 of 5 cases, each with a ruling and a cause:
- icash receipt_in_the_drift (CU8): 14 s of restart rest plus 3 s of outcall pacing;
- sync now_all (CU8): 3 s of outcall pacing;
- icash login_retries (CU10): two-tick outcall pacing plus retry, each hop the back-off plus 4 s;
- d1 want_restart (CU11): the interrupted pull resumes once changed is answered (CU9 point 1); the harness never answers changed, and the d1 head-of-line rule (P769) keeps the stream waiting.
The pacing itself is product code: sync modules and the outcall queue act only on clock ticks. It is accepted for the cutover.
Still failing:
- d1_new pull_cold and website_missing: an extra first warm poll after the cold pull has no warm neighbour inside the case.
- P767: new_access scripted_answers_reach_the_key_fetch, and feedback_new_get/list. Sign-in does not wait for the keys fetch. This is a known product finding, to be fixed after the cutover by the driver hold.
Post-cutover items:
- P766: known resumes (sint2);
- P767: sign-in waits for the keys fetch;
- P768: the state guard's cost per step (sint);
- P769: a failing d1 stream backs off on its own instead of blocking the others;
- P770: outside calls go back to back, with a per-service minimum interval (1 s by default) set by events. Its acceptance check is that the lead entries become plain matches.

Revision 4 of `perf-ticks.md` (mechanism K, rulings BK, BL, BQ) stands. This page says how P751 finishes it.

**Where the tree is (d47dd36f).** P720 (tick 16 bytes, `clock.wake` in every listing catalog), P721 (`lib/drv/clock`,
both modes), P722, P723 and P726/P727 are merged. P724, P725, P728, P730, P731 and the module tasks P734 to P750 are not.
No module posts a wake yet, so the switch alone would stop every timer. `viva_sync` and `viva_parse` came after
revision 4 and are in no task. P751 is therefore the module series plus the switch.

**What wakes.** Only a module's own need (BQ3: no periodic keep). After every step, each module that handles
`clock.tick` posts `clock.wake {after_s, from_s}` with its `need_s`: the seconds until its handler would next act (M2).
- A tick step posts `from_s = at_s` (M2).
- A step that leaves a `fresh` mark, or a continuation (unsent rows, a walk, a raise owed, a ready want), posts 1 (M3, M4).
- A data-time wait posts `min(seconds until, 3,600)`, or 60 while the time is unknown (M6).
- The `rt.started` step posts its need with `from_s` 0 (M7).
- Any other step posts only when its need fell below the pending ask (M9).

The driver also ticks a system at the next second after a refusal with a cause (D5, BQ1). Two things are unchanged:
`mcpserve` asks one second ahead while calls are parked (CA1, P754), and a waiting `http.closed` stays bounded by
BS2's 1,000 ms rule.

The modules:
- library modules: `outcall`, `declare`, `signin`, `signin.fetch`, `mcpserve`;
- system modules: `people`, `resv`, `shifts`, `labourwatch`, `payreq`, `monthcheck`, `watch`, and the sync and parse
  modules of D1, iCash and Viva.

**How deadlines are stored.**
- Deadlines stay seconds counted from ticks (`missed + 1` a tick). Every fold keeps its arithmetic and every expiry
  test stays level-triggered (M1). So a late, held or refused tick loses no action; it only acts later.
- A module stores one field, `wake_s`: the ask still pending. It is set by folding its own wake and cleared by folding
  a tick (M5).
- The driver's `due` and `last` are host memory and are never stored (D1). After a restart every start step asks
  again.
- The file format does not change. A tick is still 64 bytes; `asked_s` is 0 for dense ticks and is the asked second
  otherwise. A wake is 56 bytes.

**What replay does.**
- Ticks are driver inputs in the log, and wakes are step outlets in the same group. Replay refolds the stored ticks and
  never runs the clock driver.
- It recomputes each step's wakes and compares them like every other output. A file can be dense up to the switch and
  asked after it; it replays the same with no rewrite.
- `tools/clockcheck` (P728) checks a log per process and binding (L1–L6):
  - every tick was asked for, or followed a refusal;
  - every ask is answered before the next restart;
  - holds are reported but do not fail.
  It runs in the parity runner, both benches and the demo's exit checks. Dense stretches (`asked_s` 0) are skipped
  with a line.
- `held_timeouts` must be 0 (5.4).

**How parity stops subtracting 2 s.**

The cause today:
- `hostsim_quiesce` only stops after `HOSTSIM_QUIET_MS` (2,000 ms) of calm, so every settle runs 2 simulated seconds.
- `new_move_clock` then sets the wall back to the case time.
- So the modules count 2 s more per step than the wall shows. The idle cases write `ticks 3376` (3,600 less 2 s for
  each queued answer: 112 in the first hour, 100 in later ones), and notifications and monthend stamp raises 2 s late.

The fix:

1. A new `hostsim_settle` runs turns at the current millisecond until the drivers are calm. It moves the clock only to
   a second that is already asked for and is at most 1 s ahead, which is a continuation. It stops when nothing is due
   within 1 s.
   - A queued answer, or a call that asks nothing, takes 0 s.
   - A chain of continuations takes 1 s a link, as on a real server.
   - Longer waits (retries, give-ups, data time) are the case's to reach with `ticks` or `at`.
2. The runner never sets the wall back. Seconds the settle used are added to the case clock. `new_move_clock` and
   `new_ticks` run the host through the interval second by second (`run_for`), instead of jumping with
   `hostsim_advance`. That way a wake that falls inside the interval ticks at its own second.
3. A start rests until Front's declarations are done, about 9 s today. The runner then moves the old side's clock by
   the same seconds before the first step, so both sides start equal.
4. The case files go back to plain time: `ticks 3600` an hour in the idle days of D1, iCash and Viva. The comments
   about subtraction go.
5. Then I re-run every kit and recheck the entries the drift explains:
   - the kind 5 entries in `accepted/icash.txt`;
   - notifications `held` (rule 9 asks 1, so it is expected to be raised at T+1 as on the old side);
   - the monthend note;
   - `new/README.md`'s two-second clause.

   Each one that becomes equal is removed, and each one that stays is explained.

**Order on `task/P751`.** One commit per step, each leaving the tree green, all under `ASKED` only in tests until the
switch:
1. P724 is deferred (lead, 2026-12-12): see the note below;
2. P725 (hostsim accessors, K side);
3. P728 (`clockcheck`);
4. P730 and P731 (wake outlets wired);
5. P734 to P750, plus Viva, in revision 4's order;
6. the switch: the club and demo apps on `ASKED` (dense kept as a config fallback, ruling 2), `hostsim_settle`, the runner and the cases,
   `an_idle_server_appends_only_asked_ticks`, `VENUE_INBOX_INPUTS` re-examined (CG1);
7. P754.

Revision 4 estimates about 1,900 changed lines, plus about 150 for Viva. The idle-day target is 1.81 MB and 16,164
syncs for the bare application (9.2). I will measure it and the connector idle days against today's 87 to 113 MB.

**Rulings (lead, 2026-12-12).**
1. Split. sb1 keeps the driver, the simulator settle, `clockcheck` (P728), the wiring (P730, P731), the switch, P754,
   parity and Viva's two modules (`viva_sync`, `viva_parse`). sint takes P734 to P750. sb1 integrates on `task/P751`.
2. `DRVCLOCK_DENSE` stays as a config fallback for one week of production after the switch. Its removal is a task of
   its own after that week.
3. The 1 s settle horizon and the start rule are accepted. The kits are re-baselined once, in one commit, with the
   reasons.
4. Client request ids on adds (duplicates after a crash between the COMMIT and the answer) are P763, filed, not now.
5. P724 (the loop's own tick part) folds into the dense-removal task after the one-week fallback, so the loop's tick part
   and dense mode go together, and the flood and long-run tests move once, to the asked clock. No production config
   sets loop ticks since P723 (the root builds the loop in `rootserve_drivers.c` without them). Until removal,
   `club_syncs_test` and `served_syncs_test` (`the_loop_ticks_nothing_itself_only_the_clock_slot_does`) fail if the root,
   `hostsim`, the club or the demo ever set them.
6. Dense quiescence ignores clock dues (lead, 2026-12-12, option (a)). The wakes of 1 that modules post after
   count-based steps (M9) kept hostsim's dense quiescence busy one second more per step, so the viva, icash and sync
   parity timelines, the club sync and crash counts and `small.raw` moved, and P741 had already moved the held
   notifications case. In dense mode `hostsim` now takes the clock as calm unless it holds a tick; a due counts only on
   the asked clock. `hostsim_quiet_test` runs the pending-wake tests on the asked clock with `hostsim_settle` and keeps a
   dense test that proves wakes and refusals leave a dense quiescence unchanged. This rule goes with the dense-removal
   task, together with P724.

Nothing merges into wave5 before the cutover.

## Frozen interface (sb1 and sint, 2026-12-12)

Changes go through the lead. Everything below is the contract between the module branches and `task/P751`.

**Library `//lib/mod/clock/catalog:wake`, header `lib/mod/clock/catalog/clockwake.h`.** sint wrote it (READY 491ac0d9 on `sint/P751-wake`). It lives in the catalog package because evborders and `module_may_use` (`tools/evscopes.toml`) let a module depend on `lib/mod/*/catalog` but not on a generic package. `clockwake_data` converts to u32 without a cast; modules pass an `int64_t until_s`. It is pure: it
allocates nothing and reads no clock.

```c
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
enum { CLOCKWAKE_DATA_MAX_S = 3600, CLOCKWAKE_UNKNOWN_S = 60 };
typedef struct clockwake_need { uint32_t seconds; bool data_time; } clockwake_need;
typedef clockwake_need (*clockwake_need_fn)(const ev_view *view, int64_t time_us);
typedef struct clockwake_probe { const char *selector; uint32_t wake_offset; clockwake_need_fn need; } clockwake_probe;
uint32_t clockwake_fold(uint32_t wake_s, const clock_wake *wake);
clockwake_need clockwake_data(int64_t until_s, bool time_known);
clockwake_need clockwake_least(clockwake_need first, clockwake_need second);
bool clockwake_after_tick(ev_out *out, uint16_t kind, clockwake_need need, const clock_tick *tick);
bool clockwake_after_step(ev_out *out, uint16_t kind, clockwake_need need, uint32_t wake_s);
bool clockwake_after_start(ev_out *out, uint16_t kind, clockwake_need need);
```

| Call | Rule |
|---|---|
| `clockwake_need` | `seconds` 0: no need. `data_time` marks an M6 need, whose wake is that need and not 1. Same shape as `evtest_need` |
| `clockwake_need_fn` | amended 2026-12-12 (sint, sb1): takes the step's `time_us`, not `time_known`, because a data-time need (M6) counts from the current second, which `ev_view` does not carry. `evtest_need_fn` keeps `time_known`; the kit adapter supplies `time_us` from its own context. A handler that only emits its own `clock.wake` after a fold in its own subsystem (for example `shifts` on roster facts) is a plain handler under M9, not BK4's exception |
| `clockwake_fold` | M5: the least nonzero of `wake_s` and `max(1, after_s)` |
| `clockwake_data` | M6: `until_s` at or below 0 gives 1; otherwise `min(until_s, 3,600)`; while the time is unknown, 60. `data_time` is true |
| `clockwake_least` | the least nonzero need; `data_time` follows the winner; on a tie, false wins |
| `clockwake_after_tick` | M2: when a need exists, one wake `{need.seconds, from_s = tick->at_s}` |
| `clockwake_after_step` | M9: `wake_s` is the module's value before the step. When a need exists and `wake_s` is 0 or above `need.seconds`, one wake `{data_time ? need.seconds : 1, 0}` |
| `clockwake_after_start` | M7: when a need exists, one wake `{need.seconds, 0}` |

Each `after_*` call posts at most one wake. It returns false only when `ev_reserve` fails, and the handler treats that
as any failed emit. The need passed in is computed on the state the step leaves (M2), with the functions the fold
applies. `kind` is the subsystem's `<SUB>_CLOCK_WAKE` from P720. Every posting handler lists
`{.kind = <SUB>_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry}` in its emits.

**Per module (P734 to P750 by sint; `viva_sync` and `viva_parse` by sb1).** One commit each, each with its tests, and
each leaving the tree green with the applications still dense.
- A `uint32_t wake_s` goes in the module's state record. It uses reserved or padding bytes where they exist; otherwise
  it is appended and the lock is produced again.
- The module's catalog folds its own `clock.wake` with `clockwake_fold`. Its folds of `clock.tick` and of the start set
  `wake_s` to 0 (M5, M7).
- The public header exports `clockwake_need <mod>_need(const <state> *state, <reads>..., int64_t time_us)` (`INT64_MIN`: time unknown, as `head->time_us`; a data-time need is counted from it), mirroring
  the handler's gates as in `perf-ticks.md` 5.1.
- It also exports `extern const clockwake_probe <mod>_clock_probe;`: the state selector, the offset of `wake_s`, and
  `<mod>_need_view`, which reads the same state and reads through the view. `hostsim` runs 5.2's K side over the
  application's instance table with these.
- Every merged test file of the module turns on the kit's `need` hook (`evtest_need_config`, adapted to `<mod>_need`).
  The named tests of `perf-ticks.md` 10.2 are added.

**Wiring and shared files.**
- sb1's first code commit on `task/P751` is the wiring (P730 and P731): every listing subsystem's `clock.wake` outlet in
  the four club systems and the two served demo systems, bound to the clock driver, with each binding's `wake_kind`
  set. It moves the plan pins it changes.
- Module commits start from that commit. A library module's commit (outcall, declare, signin, signin.fetch, mcpserve)
  moves, in the same commit, the shared files of 10.1 that its step changes: `CLUB_PLAN_REFS`, `DEMO_SERVED_PLAN_REFS`,
  `small.raw`, the bounds of `phase3_plan_test` and the `bytes=` lines of the dumps.

**Branches.**
- sint: `sint/P751-wake`, then `sint/P734` to `sint/P750`, each on the previous one in revision 4's order. Each READY
  goes to sb1 with its sha.
- sb1 merges them into `task/P751` in that order and runs the whole tree after each merge. A conflict in a shared pin
  is settled by sb1 on the merge.
- Nothing reaches wave5 before the cutover.

**`tools/clockcheck` readings (P728, sb1, 2026-12-12).** Recorded here because `perf-ticks.md` 5.3 does not settle
them; each is pinned by a test in `tools/clockcheck/tests/`.
- The offset is one per process, the least `stamp − at_s` over every binding's ticks: all bindings share the
  driver's seconds, so more ticks give a closer offset. A survey pass finds it first, so every rule is checked at once.
- `D` is `max(0, stamp − offset)`. A wake stored before the clock's second 0 (an `after_start` wake in the start
  group) counts from second 0, as the driver does. Without the clamp the first asked hostsim log failed L4.
- L2 asks that `from_s` names the binding's latest tick: the library posts `from_s` only in that tick's step.
- An answer is owed only while the process lives. A wake or refusal still open at a restart or at the end fails when
  the process's last stamp is more than one second past its bound; otherwise it was pending and passes.
- A stamp that goes back makes the whole process unsure. Its stamp-placed obligations are skipped with a line, and
  one still open at a restart fails L3.

**`viva_sync` readings (sb1, 2026-12-12).**
- `wake_s` is appended (544 to 552 bytes): the record had only three reserved bytes. Nothing pins the record outside
  the package and `systems/outside/system`.
- The handlers keep their deciding code. A wrapper takes a scratch copy (`VIVA_SYNC_SCRATCH_BYTES`, 1,024), folds the
  input into it, and each emit site folds its record into the copy right after the emit (the glue stays in its 5.2
  shape). Without a scratch the handler still decides and posts no wake.
- BM1 reads: the need reads the card sale and mark of `outside.money` and the calendar events of `outside.venue`, so
  `bank.cardpay_sale_set`, `cardpay_taken_up_to`, `calendar.event_set` and `event_removed` get wake-only handlers
  (a wake of 1, nothing behind a wake of 1). Wallet rows feed only the choice of an account call, never the need.
- `sync.run_wanted` takes the same wake-only form (BK4). `outside_plan_test` now expects one handler on it; the D1 and
  iCash tasks raise that to three.

**`viva_parse` readings (sb1, 2026-12-12).**
- The need is 1 while a walk is open, else none (no data time: the walk goes on one slice a tick). `wake_s` takes the
  walk's reserved bytes and `tick_at_s` is appended (664 to 672 bytes, state 744, scratch 26,400 of the 40 KiB room).
- The slice handler runs inside the tick's step, after the tick's fold and before the tick's wake would be folded, so the
  tick handler posts only when it emitted no slice, and the slice handler posts the tick's wake from `tick_at_s`: one
  wake per tick step, as the kit's need hook requires.
- Pins: `CLUB_PLAN_REFS` 890 to 892 (the walk's clock folds), Outside bounds re-measured; `small.raw` is byte-identical
  (no walk is open in the small case). The fuzz is as fast as before the wakes (317 against 335 runs a second); its
  200,000 runs take about nine minutes.
- The wakes took `viva_parse` to 2,038 code lines, over evborders' 2,000. Following ruling 2(b) for monthcheck (split,
  no exception), the pure text readers (digits, money, times, cuts, printable copies, UUIDs and account ids) moved to the
  helper `systems/outside/viva/viva_text` (ruling BU1: no state, folds or module rules), with their six named tests; the
  rules that need the bank catalog (sale status letters, IBANs) stayed. The moved code dropped its char arithmetic and
  narrowing casts on the way (digit and hex lookups, `unsigned char` reads), because the debt baseline is keyed on the old
  paths and only shrinks.

**`d1_parse` readings (sint, P747, 2026-12-12).**
- `viva_parse`'s form: the need is 1 while a walk is open, else none. `wake_s` takes four of the walk's reserved bytes
  and `tick_at_s` is appended (664 to 672 bytes, state 1,448). The room is the walker plus a copy of the walk (scratch
  14,584 of the 20 KiB `d1_parse_scratch`). The tick posts only when it emitted no slice, and the slice handler posts the
  tick's wake from `tick_at_s`.
- `started_posts_1_while_walking` does not fit d1: the `ev.started` fold clears the walk (`a_walk_open_at_a_restart_is_dropped`),
  so the need after a start is none and no `ev.started` handler is added. The test that stands for it is
  `a_restart_ends_the_walk_and_posts_nothing`.
- The direct harness used to zero the scratch on every `ev_scratch` call. The runtime zeroes it once per handler call
  (`evcontract` README), so the harness now zeroes it once per call too: the room must survive from the copy to the post. The
  harness judges the wake after every step: at most one wake, and an open walk holds a wake of 1. The fuzz excludes
  wakes from its put sequences.
- Pins: `CLUB_PLAN_REFS` 915 to 917 (the walk's two clock folds). Outside bounds: d1 tick 696,400, still the largest;
  d1 answered 221,600; refused 1,064. `small.raw` is byte-identical (no walk in the small case).
- The wakes would have taken `d1_parse` from 1,958 to about 2,070 code lines, so (ruling 2(b), as `viva_text`) the pure
  readers moved to the helper `systems/outside/d1/d1_text`: ISO times, row keys, arrival times, UUIDs, the notes hash and
  cuts, with their named tests. The digit and hex readers became lookups, so the moved code carries none of the old
  paths' char arithmetic or narrowing casts. `d1_parse` is 1,953 code lines with the wakes, `d1_text` 161; the slug rules stayed.

**`icash_sync` readings (sint, P748, 2026-12-12).**
- `d1_sync`'s form: a scratch room holding a copy of `icash.sync` (4,608 bytes), folded at each emit site (`icash.started`,
  `icash.ended`, `icash.queued`, `icash.unsure`). The `pos.*_done` and `_refused` results touch only the book, which the
  need does not read, so they are not folded into the copy. `wake_s` and a reserved word are appended (4,528 to 4,536).
- The need follows `icash_sync_pick`. Fresh gives 1. An open call gives the give-up count. An unknown time gives 60.
  Otherwise the result is the larger of the gate and the work: retry, plus config while not configured. The work is
  0 for an open listing or a waiting write, else the least of detail, pull, pass, deleted and open. Two waits are data
  times: the detail window once the budget is spent, and the time until the next published event comes within the lead.
  Both are scanned and clamped as `viva_sync` does.
- Ruling BM1 for iCash: wake-only handlers (wake 1) go on the slot `sync.run_wanted` (BK4) and on the six foreign facts
  that can make work due sooner: `pos.group_set`, `pos.change_set`, `pos.category_set`, `pos.category_change_set`,
  `pos.category_applied` and `calendar.event_set`. A category applied gives a waiting add its group. An event set
  can bring the running window closer. The facts that only take work away get no handler, because a pending wake is
  then early, never late.
- Not configured: d1 posts nothing in this state, but iCash posts the config count. The old module retried after
  `config_retry_utc`, and the pick waits on `left_s[CONFIG]` (`not_configured_posts_the_config_count`).
- The bench gains a scratch and the need hook, with the slot and the six facts as cross kinds. The fuzz host gains a
  scratch room, splits wakes from the outputs, checks the tick and step wake rules against `icash_sync_need`, and models
  the wake fold and the tick's reset.
- Pins:
  - `CLUB_PLAN_REFS` goes from 917 to 927.
  - Outside bounds: iCash tick 675,824, iCash answered 128,736, `rt.started` 288,480, routed refusal 1,232,
    `call.request_3` 197,744, and +56 for each handled foreign fact. The d1 tick, 696,400, is still the largest.
  - `small.raw` was written again: 419,032 bytes, 1,827 records (26 wakes), and the 260,000-byte prefix holds 489.
- `icash_sync` is 1,845 code lines, below the 2,000 limit.

**`outcall` readings (sint, P734, 2026-12-12).**
- The reserved word of `outcall.calls` becomes `wake_s` (offset 20, 1,624 bytes unchanged). A scratch of 1,664 bytes holds
  a copy of `outcall.calls`, which takes the input's fold and then the fold of each `outcall.go` and `outcall.done` at
  its emit site. The tick fold and the start fold set `wake_s` to 0. The wake goes on slot 6, which binds to
  `clock.wake` like the tick slot. Every bench and fixture catalog that holds an outcall instance lists `clock_wake_entry`.
- The need is the least wait over the calls and services. A call in flight waits for its lost count. A fresh count, or a
  count below 1, gives 1. A service that is not flying and has a next call waits for the larger of its own hold and the
  repeat hold of that call; a fresh hold gives 1. A wait of 0 means the call is ready to go: 1 at known time, else 60 as a
  data time, because a go needs a tick of known time.
- The outcall bench judges the need with the time-knownness of the last handled step. A stored record is folded but not
  handled, so a step at known time after a 60-second wake must not ask for 1 behind that wake.
- Fuzz: the model posts a wake for each queue step and folds it. A raw prelude fold, and any refused step, fold a wake of
  1 behind it (D5: what was refused is due at once). Without this the kit sees a need with no wake behind it.
- The kit's need config gains `posters`: how many modules of the judged system post on the same `clock.wake` kind.
  The `viva_parse` bench runs its outcall instance under the same kinds, so it now judges the least of the two needs
  with two posters. With more than one poster a step may post up to that many wakes. The one it owes (as computed for
  the least need) must be among them, and early wakes pass. `TICK_IDLE` is judged only for a single poster. The
  `signin_fetch` bench has no need config yet (P737), so its react test now counts the queue's wake as an output.
- `demo` idle: the hourly keys fetch now also appends the queue's `clock.wake`. The idle test counts it with the fetch kinds.
- Pins:
  - `CLUB_PLAN_REFS` goes from 927 to 931 and `DEMO_SERVED_PLAN_REFS` from 115 to 116 (one ref per outcall instance).
  - Outside bounds: iCash tick 677,056, d1 tick 697,016 (still the largest), viva tick 573,992, answered 128,848,
    221,656 and 101,832, `rt.started` 288,648. The Front bound goes from 2,047,104 to 2,047,216.
  - `small.raw` was written again: 419,648 bytes, 1,838 records (11 wakes), and the 260,000-byte prefix holds 494.

**`signin` readings (sint, P736, 2026-12-12).**
- `signin.limiter` grows from 16 to 24 bytes: `wake_s` at 16 and `wake_reserved` at 20. The state must stay the sum of
  its two parts, and the key store is 8-aligned. `signin_state` goes from 2,920 to 2,928 bytes.
- The need is the least of the window (1 while `fresh`, else `window_left_s` at most 60, while lines are held) and the
  key age (86,400 minus `age_s` while known and below). The key age has no mark (BL10). `SIGNIN_KEYS_MAX_AGE_S` goes in the
  signin catalog, and `edgetoken_numbers_test` checks that it equals `EDGETOKEN_KEYS_MAX_AGE_S`.
- No scratch copy is needed: signin folds none of its own outputs. The handlers copy the limiter (and the age) from
  the view, apply the same fold function, and post. A new read of `signin.keys` gives the handlers the age.
- The new `clock.tick` handler posts the need from `at_s`. A checked request posts 1 under M9. There is no start
  handler, because the start folds empty both parts.
- `signin.keys_fetched` is a fold in this module. The bench folds a wake of 1 behind it (the wake `signin.fetch` posts
  in that step after P737). The fuzz model folds a wake of 1 behind every stored record, as in `outcall` (D5).
- Pins:
  - `CLUB_PLAN_REFS` goes from 931 to 933 and `DEMO_SERVED_PLAN_REFS` from 116 to 118.
  - The Front bound goes from 2,047,216 to 2,047,272.
  - Demo stored bytes per request: +2 wakes (+112 bytes), +3 for a new caller's first add.
  - `small.raw` was written again: 420,936 bytes, 1,861 records (23 wakes). The prefix still holds 494.

### declare readings (P735, sb1, on P736)

- `declare.progress.reserved` becomes `wake_s`. The module posts one `clock.wake` after every tick and start, asking for
  the least row need on the state the step leaves (`src/declare_need.c`). A held `fresh` mark counts 1 before `seen`
  (M3), because a verdict answered inside the same step folds after the send. An invalid `own` posts nothing.
- `rt.step_refused` is now handled as well as folded: a routed refusal that names a row sent in this start and not yet
  answered posts 1, so the row goes out at the next asked tick. In Money this adds five handlers to that kind's row
  (`money_plan_test`, 4 to 9).
- Every catalog of a system that hosts `declare` now needs `clock.wake`. The test rigs and stand-ins gained the entry:
  front and demo_front stand-ins, hostsim j1, root fixture.
- Bench: the kit judges every step against `declare_bench_need` (single poster; no outcall instance in the bench).
  Fuzz: the light host routes the wake by kind and runs the refusal handler. After every handled tick, start and routed
  refusal, the fuzz checks the held `wake_s` against an independent need model of the folded state. 200,000 runs take
  about 50 s.
- Cost: the module's own need skips the accepted-row hash when the send scan of that tick or start sent nothing
  (that scan has just checked those hashes). Before it, `d1_crash` timed out in a san tree at load 130 to 230, and took 76 s user
  alone at load 230 (not compared with the base at that load). With it, base and P735 measured the same (45 to 50 s user for the binary's 16 cases, alternating, at load 90 to 160).
- Pins on top of P736:
  - `CLUB_PLAN_REFS` 933 to 957 and `DEMO_SERVED_PLAN_REFS` 118 to 122.
  - Bounds: each tick of a subsystem hosting `declare` +56, and `rt.started` and `rt.step_refused` +56 per instance.
    Venue `rt.started` 1,335,544 and refused 504. Money `rt.started` 1,315,120 and refused 888. Outside sync tick
    263,032, `rt.started` 288,704 and refused 1,288. Front 2,047,328. The largest bounds are unchanged elsewhere.
  - `small.raw`: 423,064 bytes, 1,899 records, and the 260,000-byte prefix holds 517.

### signin.fetch readings (P737, sint, on P735)

- `signin.pace` keeps 328 bytes: `reserved_age` becomes `wake_s` (at 12) and `reserved_time` the three marks
  `start_fresh`, `ok_fresh`, `failure_fresh` and `mark_reserved[5]` (16 to 23).
- The need (`src/signin_fetch_need.c`): none while a fetch is in flight or no issuer is known; 1 when asked or a mark
  is held (M3); without failures 1 when never fetched, else 3,600 minus `ok_age_s`; with failures `wait` minus
  `start_age_s`; each at least 1.
- Scratch copy: `signin_fetch_after` (368 bytes) follows the 8,192-byte parse room. Every handler copies the pace,
  folds the input and each emitted status into the copy (`fetch_send_status`, not in the glue thunks), and posts. Tick
  and start post the need; the others post under M9. New handlers on `signin.fetch_now` and `rt.started` only wake.
- A step that emits `signin.keys_fetched` also asks for 1: `signin.check` folds the keys and its own need (P736) is
  posted on the next tick. Without it the kit sees the key age need with no wake behind it.
- Marks by reason: a start folds a mark only for reasons outside a tick step (`START`, the two token reasons); the end
  folds `ok_fresh` or `failure_fresh`. A start of `SCHEDULE` or `MANUAL` in a tick step carries no mark, else every
  back-off gap would grow by the second of the uncounted tick. With marks, hostsim's storm test sees the first gap
  between spaced token-triggered starts stay 60 seconds and the next four become 90, and the hourly backoff check lands
  at 3,601 seconds.
- The kit (shared mode, `posters` above 1) now judges only the least wake a step posts: it must come no later than
  the owed wake, and on a tick step a wake from 0 counts as one from `at_s`. In the fetch bench outcall posts 1 under
  M9 from the want's handler in the same cascade, and the bench decides the queue's `time_known` only on steps that
  reach the queue (want or result emitted, tick, start), so a raw-time hook call no longer flips it.
- Bench: `posters` 3, need the least of `fetch_need`, `outcall_need` and `signin_need`. Fuzz: a wake of 1 is folded
  behind every raw prelude fold, every `outcall.go` and `outcall.done` delivery (D5). 300 s, 305,468 runs, clean.
- Pins on top of P735:
  - `CLUB_PLAN_REFS` 957 to 960 and `DEMO_SERVED_PLAN_REFS` 122 to 125. The Front bound 2,047,328 to 2,048,784.
  - Demo stored bytes per request: each row gains the fetch's wakes (see `apps/demo/root/README.md`).
  - `small.raw`: 424,296 bytes, 1,921 records (22 wakes), and the 260,000-byte prefix still holds 517.

### mcpserve readings (P738, sint, on P737)

- `mcpserve.calls` grows from 262,216 to 262,224 bytes: `wake_s` and `held_timeouts` follow the calls, and
  `mcpserve.reply`'s mirror `reply_calls` grows the same (layout test and README table).
- The need covers reply's work: 1 for a refused or fresh call, 1 for a parked call whose email `caller.emails` holds,
  else `left_s`. Tick posts it from `at_s` on the table the step leaves (the call it resumed moved on or closed). A
  request that opens a call posts 1, a known that leaves another parked call able to resume posts 1, and a routed
  refusal that marks a call posts 1 (new handler); all under M9. No scratch copy: the handlers know which call their
  own records touch.
- Ruling CS1: the `http.received` handler was at `EV_MAX_EMITS`, so system 13's envelope row goes and the module
  serves systems 1 to 12.
- `held_timeouts` counts `http.closed {TIMEOUT}` on an open call and survives `rt.started`. The checks that read it
  (parity, benches, exit checks) come with the switch.
- In Front a reply answers refused calls at the tick, so a refused call costs one extra tick there (early, never late).
- Bench: single poster, the kit judges every step against `mcpserve_need`; routed refusals in the wake test go through
  `mcpserve_bench_route` (handler, then folds). Fuzz 300 s each, clean: `mcpserve_fuzz` 1,671,190 runs, `mcpserve_pair_fuzz` 3,243,951, `reply_fuzz` 2,622,610.
- Pins on top of P737:
  - `CLUB_PLAN_REFS` 960 to 962 and `DEMO_SERVED_PLAN_REFS` 125 to 127. The Front bound 2,048,784 to 2,048,840.
  - Demo stored bytes: each `tools/call` row gains one wake (56 bytes).
  - `small.raw`: 424,464 bytes, 1,924 records (3 wakes), and the 260,000-byte prefix still holds 517.

### people.seed readings (P739, sb1, on P738)

- `people.seed` grows from 8 to 12 bytes: `wake_s` sits at 8, because three reserved bytes are too few. New folds:
  `clock.tick` clears it and `clock.wake` lowers it. `rt.started` already zeroes the whole seed.
- Need: 1 while the re-send is not done, and none after its `seed_next {done 1}`. After `rt.started`, and after each tick
  that sends a batch, the handler posts that need. A tick with `done` set posts nothing.
- Bench: `people_bench_open` now delivers start 1, as every log starts. Before, steps with no start ran on the initial
  `{0, 0}` seed and showed as owing a re-send with no wake behind it. The tests already used starts 2 and up. The kit
  judges every step.
- Fuzz: 200,000 runs pass (149 s, against 121 s for the base at similar load).
- Pins on top of P738: `CLUB_PLAN_REFS` 962 to 964, venue people tick 283,624 and `rt.started` 1,335,600.
  `small.raw` is byte-identical (the small case's directory fits one batch, so the seed is done at the start).

### reservations.book readings (P740, sb1, on P739)

- `resv_book` keeps 458,784 bytes: its reserved word becomes `wake_s`. New folds: `clock.tick` and `rt.started` clear
  it, `clock.wake` lowers it.
- Need: 1 while a waiting change misses a declared text (the tick's "texts incomplete" work), else none. The tick
  fails at most 2 such changes and posts the need of the rest. A new handler on `rt.started` posts the need.
- Opening path: only the fold of `reservations.requested` (from `resv_change`, or stored) writes change texts. A
  handler runs before the fold of its record and cannot see whether the texts landed, because the pool can be full
  or the tail refused. So a new wake-only handler on `requested` posts 1 whenever the pending wake is not 1 (the
  BM1 form, `cross_kinds` in the bench). A complete change costs one tick that fails nothing and posts nothing.
  Predicting the fold inside the handler would copy its pool checks; a scratch copy of the 458,784-byte book per
  request was rejected for its cost.
- Bench: the kit judges every step. Injected `requested` folds deliver the handler afterwards
  (`bench_wake_after`). `resv_change`'s bench, which runs this module too, skips wake records in its output counts
  and checks that a request carries one wake.
- Fuzz: with the kit's need hook, 200,000 runs passed the 1,200 s limit. The hook hashes the whole book twice per
  judged step: 50,000 runs took 61 s, against 16 s for the base. The fuzz now opens the bench without the hook and
  checks the rules itself: a need means `0 < wake_s <= 1` after every step and stored fold, a tick posts exactly
  its need, and other steps post none. 50,000 runs take 17 s; the 200,000-run actions of `resv`, `resv_change`,
  `reservations_ask` and `reservations_view` pass.
- Pins on top of P739: `CLUB_PLAN_REFS` 964 to 969, Venue bound (routed request) 2,332,792 to 2,333,016 (club wiring,
  phase3 plan, READMEs), venue reservations tick 263,328 and `rt.started` 1,335,656. The venue README's bound table
  was stale and now shows the measured values. `small.raw` is byte-identical: the small case has no incomplete change.

### icash_parse_menu readings (P749, sint2, on P740)

- `d1_parse`'s form. `icash.menu` grows from 624 to 632 bytes: the reserved word after `go_next` becomes `wake_s`, and
  `tick_at_s` is appended with a reserved word. It stays outside the walk, because the folds of `icash.parse_next` and
  the walk's `outcall.result` clear the walk, and the slice handler posts from the tick's second after its own
  `parse_next` has been folded into the room's copy. New folds: `clock.tick` (sets `wake_s` to 0 and keeps `at_s`) and
  `clock.wake`. `rt.started` clears the walk, so the need after a start is none and no `rt.started` handler is added:
  `a_restart_ends_the_walk_and_posts_nothing` stands for `started_posts_1_while_walking`.
- Need: 1 while the walk is open and in its ranges (the tick handler's own `walk_in_ranges` gate, now
  `icash_parse_menu_walk_in_ranges`), else none. The scratch grows from 7,168 to 8,192 bytes: the room is the run
  (7,000) followed by a copy of the menu, so the existing `ev_scratch` casts to the run stay valid. The answer and slice
  handlers fold each emitted `parse_next` and `outcall.result` on the copy (`icash_parse_menu_put_next`, `_put_result`).
  The puts and `pull_again` touch only the ranges, so the refusal handler and the tick handler post from the view. The
  tick posts only when it emitted no slice, and the slice handler posts the tick's wake from `tick_at_s`.
- Bench: the kit judges every step against a need written in the bench (not the module's function), with one poster in
  the plain bench and two (the least with `outcall_need`) in the queued one. `a_refused_step_leaves_the_conversation_open`
  now expects `wake_s` 0 after the refused tick: the kit stores and folds a refused step's input. Wake test: 10 cases.
- Fuzz: the host keeps the wake apart from the outputs and zeroes the scratch once per handler call, as the runtime
  does (it zeroed it on every `ev_scratch` call, which would wipe the room's copy). The model folds `clock.tick` and
  `clock.wake` on its own and computes its own need. A tick step is the tick, its fold and the slice cascade. After
  every handled step the target checks the step's wake against the model's need (a tick or slice step owes `{1, at_s}`
  while walking; another step owes `{1, 0}` only below a pending ask) and then `0 < wake_s <= need`. 300 s clean (see
  the commit).
- The wakes took the package from 1,935 to 2,046 code lines, so (ruling 2(b), as `d1_text`) the pure readers moved to
  the helper `systems/outside/icash/icash_text` (ruling BU1): cents, digits, comma parts, cuts and cut copies, with their
  named tests and two new ones (digits, parts and copies). The digit reader became a lookup, the micro part a 64-bit
  value and the digits overflow check exact, so the moved code carries no char arithmetic or narrowing cast. The message
  classes, the reason and the clamp stay. `icash_parse_menu` is 1,953 code lines, `icash_text` 113.
- Pins on top of P740: `CLUB_PLAN_REFS` 969 to 971 (the menu's two clock folds). Outside bounds: iCash tick 677,056 to
  677,224, iCash answered 128,848 to 128,904, routed refusal 1,288 to 1,344; the d1 tick, 697,016, is still the largest,
  so the system bound, the Front bound (2,048,840) and `DEMO_SERVED_PLAN_REFS` (127) are unchanged. `small.raw` is
  byte-identical (424,464 bytes, 1,924 records, prefix 517: no menu walk in the small case).

### icash_parse_receipts readings (P750, sint2, on P749)

- `icash_parse_menu`'s form. `icash.receipts` grows from 624 to 632 bytes: the reserved word after `go_next` becomes
  `wake_s`, and `tick_at_s` is appended with a reserved word. New folds: `clock.tick` (sets `wake_s` to 0 and keeps
  `at_s`) and `clock.wake`. `rt.started` clears the walk, so no `rt.started` handler is added:
  `a_restart_ends_the_walk_and_posts_nothing` stands for `started_posts_1_while_walking`.
- Need: 1 while the walk is open and in its ranges (`icash_parse_receipts_walk_in_ranges`, the tick's gate), else none.
  The scratch stays 7,168 bytes: the run (4,928) followed by the copy of `icash.receipts` and a head fits. The answer
  and slice handlers fold each emitted `parse_next` and `outcall.result` on the copy. The Money puts, `icash.listed` and
  `pull_again` touch only the ranges, so the refusal handler and the tick handler post from the view.
- M1 (head time outside ticks): the module has no time or age test. `tick_at_s` is read only by the slice handler,
  which runs inside the tick's step.
- Bench: the kit judges every step against a need written in the bench, with one poster in the plain bench and two
  in the queued one. `a_refused_step_leaves_the_conversation_open` expects `wake_s` 0 after the refused tick. Wake test:
  10 cases. A 100-row open page ends at its first tick (64 + 36 rows), so the tick cases use 200 rows (3 ticks).
- Fuzz: same host and target changes as P749. The page path (`run_page`) also checks the wake of its answer and of
  its two routed refusals.
- Code lines: 1,798 to 1,909, under the limit, so no helper.
- Pins on top of P749: `CLUB_PLAN_REFS` 971 to 973 (the two clock folds). Outside bounds: iCash tick 677,224 to
  677,392, iCash answered 128,904 to 128,960, routed refusal 1,344 to 1,400. The d1 tick (697,016) is still the
  largest, so the system bound, the Front bound and `DEMO_SERVED_PLAN_REFS` stay the same. `small.raw` is byte-identical
  (424,464 bytes, 1,924 records, prefix 517: the small case has no receipts walk).

## CU3 re-baselines (P751, dense)

CU3 (rulings.md): `drvloop_wait_ms` is 0 while a host inbox holds input, so a pushed tick or answer is stepped in the
turn that queued it, not after the turn's sleep. Measured on `sb1/P751-cu2` d00d097e (dense) with and without the one
line in `drvloop.c`. Every moved line is a time; no exchange, dump line or write changed place.

- Parity accepted entries (`icash.txt`, `sync.txt`, `viva.txt`): each moved entry has a `# CU3:` line with its move
  against dense. Most are 1 to 10 s earlier: each call before them takes a tick less. The later ones (Viva
  `token_restart` +8/+6, `sales_next`, `token_again`, `limited` and `refused`) move nearer the old app: a later call
  counted in ticks that are now stamped in their own second.
- New accepted files `invoices.txt` and `notifications.txt` (the two kits had none and passed byte-for-byte): a raising
  tick is stamped in its own second, so `raised` is one second before the old app's in `example-story`, `due-texts`,
  `duplicates`, `overdue-raises` and `labour-finding-listed`.
- `invoices_new_held` and `notifications_new_held`: the held raise is now T+1, not T+2. In notifications the first
  record (rule 1, id 2) is stamped T+1 and the second (rule 9, id 3) T, across the runner's wall reset between calls;
  the records keep their order. READMEs say so.
- `icash_convert_new`: the week-back start is `03:00:01`, not `03:00:09`: the conversion's pulls take a tick less each.
- `viva_crash` token sweep ends at +7 (the same change as sb1's 7ae97d1d on the trial): +8 is the start of the account
  search after the token, open defect V1. Before CU3 the unkept window began at +12 (measured: base points 440 to 451
  with the serve at 428, CU3 points 424 on with the serve at 416); four fewer tick records stand between.
- `hostsim_cadence`: the ten ticks are stamped `W` to `W + 9`, not `W + 1` to `W + 10`.
- `hostsim_storm`: the unknown-key frame moves by one second (`storm_turn_to_age(MINUTE - 1)`, spaced calls from 30 s),
  so the fetch still waits 59 s and fetches at 60 s, and the marked gaps stay 60 then 90.
- `hostsim_quiet`: renamed `quiesce_under_a_dense_clock_lands_on_the_pinned_points`; the fixture and J1 keep their
  times, the club's points come a second sooner (9,000, 21,000, 29,000 ms), turns about double (two a second).
- `hostsim_serve` idle: at most 121 turns in 60 s (was 61), two a second for the same reason; `hostsim_idle_waits` 0.
- `club_syncs`: fresh 40 (158 narrow), restart 30 (60), restart after 120 people 24 (42); was 42 (168), 32 (68), 22
  (44). A start is calm a second sooner (two fewer syncs) and a tick is stepped in its own run, not inside the next
  input's (the 120-people restart, two more at 64 steps).
- `club_crash_start`: 80 crash points in a fresh start and 60 in a restart (84 and 64), the two fewer syncs.
- `perf_drive` four first calls: 1,000 ms and 24 fsyncs (2,000 and 26): the waited-for tick is stepped in its second.

## Switch trial re-baselines (P751)

### d1_crash check_first (sint2, on 7ac33cdd)

The check row's sweep starts 12 write points before the check's serving, not 15. Each point assumes the update call
is already committed (the venue holds K9 before the check asks). Under the asked clock the steps between that commit
and the check's sending are only the ones the wake rule asks for: the request's own steps, `d1_sync`'s 1-second
`clock.wake` when the outbound change lands (M9), Outside's one answering tick, and the check's `outcall.go`. Dense
mode also wrote each other binding's tick for every second in between, so the commit lay more than 15 points back.
Measured at 7ac33cdd, served at the check's first sending: points -12 to 0 serve the check once and keep K9. Points -13
to -15 die before the call's request is durable: the client's call gets no answer (`http 0`), nothing is sent and the
venue keeps K7. That is the lost call of `club_crash_call_test`, not a crash during the check, so those points are
left out. The read, update and booking rows keep -15.

### notifications_new_held and invoices_new_held (sint2, on 7ac33cdd, re-measured on 8873c6fb)

Both cases raise a notification from a write made in a non-tick step (a shift reaching `labourwatch`, an unlink
reaching `invoices.watch`). Under the wake rule that step posts a wake of 1 (M9), so the module's next tick, which
raises, comes one second after the write. One tick raises one finding. Measured at 7ac33cdd, with the old app ticking
in the write's own second:
- labour rule 1 (id=2): old T, dense T+2, asked T+1;
- labour rule 9 (id=3): old T+1, dense T+1, asked T+2;
- unpaid invoice: old T, dense T+2, asked T+1.
Dense's T+2 came from the runner resetting the wall to the case time while its settle ran two simulated seconds
(`new_move_clock`), and its id=3 match was a coincidence of that. Asked puts every raise exactly one wake second
after the old app. The held lines are re-baselined to those values, and the tests are renamed "held a second late".
Re-measured on 8873c6fb (CU3 under the switch): the same, asked T+1 and T+2 for labour, T+1 for the invoice. CU3's
dense values (T+1 then T, across the wall reset) were set on fe20f800; the trial takes the asked ones for
notifications. The invoice's T+1 is the same in both, so `invoices_new_held` passes unchanged.

### notifications_new_held and invoices_new_held: the list step (sint2, on 514cdf8e)

Both held cases fail since CU5 (measured failing at 74d78acc and 514cdf8e) with one more difference each, a transcript
line: the list made right after the write. Under the asked clock a call step runs in its own case second (CU5), so the
list runs in the second the old app raises, before the new side's raise, which comes one wake second later (M9, the
cause accepted above). The old side lists the new notification and the new side does not yet:
- invoices step 7: old `7 0 2 notifications` (the unpaid invoice raised at T), new `7 0 1 notification`;
- notifications step 5: old `5 0 3 open notifications` (rule 9 raised at T+1), new `5 0 2 open notifications`.
No other line changes. Re-baselined (lead, 2026-12-12): the held checks take a list of old and new lines, and the
count of differing lines and of step lines must equal the list (invoices 2 lines with 1 step, notifications 3 with 1).

### icash_convert_new without_the_seed_it_starts_a_week_back (sint2, on 7ac33cdd, re-measured on 8873c6fb)

On a store without the converted log, the first receipt listing starts 7 days before the start's receipts pass, which
reads the head time when its request is formed (`icash_request_form.c`, now less 604,800 s). The pass begins after the
start's login, groups and items calls, all run inside the boot settle. Measured from the event logs at 7ac33cdd: on the
dense clock a scripted answer landed on the next 1-second turn (request at s, answered at s+1, next call started at
s+2), 3 s a call. On the asked clock nothing is due between a request and its answer, so the settle handles the answer
in the same second, and the next call starts at the M9 wake one second later, 2 s a call. The pass starts at 03:00:06,
not 03:00:09; the expected week-back start moves with it. It is timing only (kind 5 of port.md 6.4): every other byte
of the request is equal. Re-measured on 8873c6fb: still 03:00:06 (CU3's dense value on fe20f800 was 03:00:01). The
loss of a second at each non-tick step inside `ticks` that this entry first reported was ruled CU3 and is fixed there.

### icash_crash add_first and update_first (sint2, on 8873c6fb)

The add's and the update's sweeps start 12 write points before their serving, not 15, as the d1 check's sweep does
(the same point of the write's life, agreed with sb1 under CU2). Measured on 8873c6fb from -24 to +8: at -13 and
earlier the crash comes before the change call is durable, the call step gets no answer (`http 0`), nothing is served
and the add's Mojito is absent (the update's 4.80 comes from the scripted listing, `items_updated.json`, not from a
push); from -12 to 0 the change is served once and kept, nothing waiting; the update is served twice at +1 to +3 (its
most). Dense mode wrote every binding's tick for each second between the commit and the sending, so the commit lay
more than 15 back. `DURABLE_FIRST` -12 on the two rows; the read and the login keep -15.

### icash_new and sync_new entries (sint2, on 8873c6fb)

Every remaining difference of `icash_new` (ten cases) and of `sync_new` `now_pos`, `status_all` and `arguments` is a
time (kind 5): each entry's `# P751 asked:` line gives its move against the old app. From the event logs (`now_all`,
d1 calls at 0, 2, 4, 6 s after the restart against the old app's one a second): the asked clock runs each outside
call in two seconds, its answer stepped in the next second and the wake of 1 after the ended step (M9) starting the
next call a second later, so the k-th call's exchange is k seconds later (3 to 6, 4 to 8, 5 to 10, 6 to 12); a
`notify.record` raise and a `money.sales_counts` mark set by a pull's end move with it (+3).

`sync_new` `now_all` is not re-baselined. It has one more exchange than the old app: a fourth periodic d1
`query.select.changed` at 234 s of the case's 240, where dense had three (57, 119, 181) and the old app as many. The
60 s stream's phase starts 7 s earlier in case time because the runner puts the wall back to the case time after the
restart's start settle (`new_move_clock`), and the asked start settle runs about 7 s longer than dense's (it chases the
start sessions' wakes). No write changes order; the Viva lines move one place only because the dump groups exchanges
by service. Accepting it would take eleven entries over a structural shift, so it is reported to sb1 and the lead.

### viva_crash (sb1, on 11ef9a50)

Two causes, measured against the same sweep under the dense clock:
- Runner: the crash hook restarted the host and dropped the rest of the `ticks` step it crashed in. Under the dense
  clock the cold pull ran inside the start settle (its wall stood still while the 60 s retry counted down), so every
  sweep point crashed in a start settle and the full `ticks 240` followed. Under the asked clock the start settle ends
  at the first wake two seconds away, so the pull runs inside `ticks 240` and the restarted host had no time left: no
  retry (sales points -15 to -13 and 0 sent nothing; +1 to +3 and token -0 to +3 kept no transactions). Fixed in the
  runner, not re-baselined: a crash inside a `ticks` step runs the step's remaining seconds after the restart (dense
  parity unchanged, 574 of 574).
- Re-baseline: the token's sweep ends 7 points after its serving, not 8. Point +8 is the start of the account search
  that follows the token (call 6, `ACCOUNT_TXNS`, ended with note 8 by the restart); a crash there is open defect V1
  (the account turns off for 6 hours), which the kit's README keeps out of the sweep. Under dense the tick records of
  every binding kept +8 inside the token's life. The sales sweep keeps -15 to +8.

### hostsim_cadence and new_clock (sb1)

- `hostsim_cadence_test` checks the dense cadence (every binding ticks every second); it now runs the club's root with
  `clock_mode = DRVCLOCK_DENSE`, the fallback kept for a week, since the club root is asked.
- `new_clock_test` `ticks_carry_missed_seconds_as_the_case_moves_the_clock`: under dense the tick after the 100 s stall
  carried exactly 100 missed seconds, the binding having ticked the second before. Under the asked clock each binding
  counts from its own last tick (Front 102, `people` 117 at 7ae97d1d), so the check is one Front and one `people` tick
  after the stall carrying at least the 100 seconds; every other Front tick still carries none.

### demo keys_test (sb1, on CU3)

`tokens_are_refused_when_the_keys_are_a_day_old` and `a_wall_clock_set_back_keeps_no_old_key_trusted` turned until the
counted key age was exactly a day less one second. Under the asked clock the keys module ticks when it has something to
do, and with CU3 a turn no longer sleeps on a queued tick, so the counted age jumps over that second (86,398, then
86,400 at the day edge). The check now moves the clock to one second before the day without turning, shows a token
(accepted), and then turns to the day, where it is refused as before; the day boundary is unchanged.

## CU4: the asked runner's clock never runs back (sb1)

Ruling CU4. Under the asked clock the parity runner boots a fresh start 60 s before the first step (the rest must end
before it), then never sets the wall clock back itself; a step at or before the wall runs where the rest before it ended.
The dense runner is unchanged and still sets the wall back after its 2 s rest. Every moved stamp in a kit's compared
output is accepted only through `tools/parity/settle`: generated from the run, exact, each entry naming the settle it came
from (`# settle <case second> to <landed second>`). Reason for every kit group: the settle before this step ran to second
X+n (catch-up after a stall, a rest or a restart). Kit harness reports are 1 MiB (were 64 KiB, which cut the long
reports before their differing lines).

| Kit area | CU4 entries |
|---|---|
| all nine areas (bank 379, books 271, cash 419, feedback 1,455, invoices 492, money 17, monthend 27, notifications 6, reservations 37) | 3,103 generated, all reverted under CU5 (none needed once call steps settle calm) |

### club_syncs, club_crash_start and perf_drive under the asked clock (sb1; causes accepted by the lead)

The dense values on the CU3 loop are in brackets.
- `club_syncs` fresh start 82 (40), with 8 steps a group 236 (158): the asked rest follows Front's declaration wakes
  until all 215 rows are declared; the dense 2 s calm window ended with 145 declared. After 30 s more the dense start
  reaches 120 syncs and the asked one stays at 82, so the asked start costs less in total.
- `club_syncs` restart 26 (30), with 8 steps a group 28 (60): the asked restart writes fewer records (115 against 377);
  the dense calm window stepped four more seconds of every binding's ticks.
- `club_syncs` restart after 120 people with 8 steps a group 54 (42): the asked restart sends the whole people directory
  again before it is calm (121 `caller.known` in Venue and 121 in Front, against 41 when the dense window ended).
- `club_crash_start` 164 crash points in a fresh start and 52 in a restart (80 and 60): the same two causes.
- `perf_drive` four first calls of a new caller 2,000 ms and 26 fsyncs (1,000 and 24; found by sint2): Front's inbox
  holds four inputs. Under dense Front's tick of that second took one slot, so the fourth request was read in the next
  turn, after `caller.known`, and went straight through; under asked no Front tick is queued, all four requests are read
  together, two stay parked and ticks 2 and 3 resume them. The dense pin before CU3 was the same 2,000 and 26. The
  parked-call latency itself is P766 (sint2, after the cutover).
- demo `bytes_test` (found by sint2): `tools/list` 4 records and 1,576 bytes (8, 1,800); `initialize` 4, 920 (8, 1,144);
  a new caller's first `counter add` 21, 2,424 (23, 2,536); `counter add` 15, 1,864 (17, 1,976); `counter show` 15,
  1,752 (17, 1,864); `counter add` with an argument error 14, 1,808 (16, 1,920); `POST /other` 4, 464 (8, 688);
  `GET /mcp` 4, 488 (8, 712); a request without a token 3, 1,400 (7, 1,624). Each missing record is one of Front's
  `clock.wake` (56 bytes). The test leaves `clock.tick` records out but counts what the tick step writes, and every
  dense Front tick step re-posts Front's two pending wakes (59 s and 3,597 s ahead in these runs). Dense ticked Front
  twice in the window of the `tools/list`, `initialize` and refused rows and once in the counter rows. Under asked,
  Front is not ticked while nothing is due. No other record changes in count, kind or size.
- demo `idle_test`: 7 ticks in the 7,230 s idle (dense: at least 2 a second, 14,460). Front's are at seconds 3,601 to
  3,603 and 7,203 to 7,205, the hourly keys fetch and its continuations; Tally's is at its 60 s due second. `others`
  stays 0 and `fetched` 2. The test is renamed `an_idle_server_appends_only_asked_ticks_and_hourly_fetches` (the name
  step 6 of the plan gives) and pins the 7 exactly.

## CU6: end settle, boot lead, landing after a forward at, poll phase (sb1)

Ruling CU6, measured on the switch trial (849 targets of `//apps/... //tools/parity/... //tools/bench/... //lib/sim/...
//lib/drv/...`, linux_release).

| Runner variant | Trial |
|---|---|
| CU5 (calm everywhere but ticks, at and rests) | 825 |
| CU5 + end settle (`hostsim_settle` before stop) | 827 |
| + a forward `at` chases its landing (`hostsim_settle`) | 815 |
| + a forward `at` chases one second past its landing | 816 |
| + a forward `at` stalls to T-2 and runs the last 2 s | 823 |
| CU6 as committed (end settle, calm landing, demo pins from sint2) | 829 (phase3_replay timed out under load, passes alone) |
| + the generated entries below | 840 expected (cash, monthend, reservations pass; viva left with restart_want) |

Landing after a forward `at` (ruling 3). `new_access` has no case that tests a refusal while the keys are stale
(`scripted_answers_reach_the_key_fetch` tests that the served JWKS lets the second key in), so the chase was measured.
Calm landing already fires every overdue binding once at the landing second (its `idle_ms` is 0). The refusals after a
long `at` come from the work those wakes start: the hourly keys fetch starts in the landing tick, but the outcall queue
sends it at its own next tick, one second later, and a binding ticks at most once a second. A chase walks on through
the chains of 1 s wakes and moves every later stamp (815, 816); running the last 2 s before the landing ends the fetch
in time (feedback passes) but raises the overdue invoices and labour notifications 2 to 3 s early (823). Calm landing
stays. Left for the lead: feedback get 18 and list 46 (a call refused while the fetch is in flight, and what follows),
`new_access` `scripted_answers_reach_the_key_fetch` (the second call of the same second is refused while the fetch the
first call started is in flight).

Generated entries (all by `tools/parity/settle`): boot lead, cash 13 and monthend 16 (the "Staffing" notify record
raised in the start rest); restart, reservations 4 (full_restart 2, typical_b 2); poll phase, viva 9.

Leftovers after CU6 (for the lead):
- d1 37: 429 and status-0 exchanges at other places in the series, other calls in other order (not one series).
- icash 15: icash-limited 2 (the normal and deleted lists of one series moved by 5 s and 6 s, so no single offset);
  login-retries 4 steps; receipt-in-the-drift 2 exchanges and 1 notify record; restart-want 6 (a status-0 login cut by
  the restart, the rest shifted one place).
- viva 5: restart-want (a status-0 `api.wallets` cut by the restart, the rest shifted one place).
- sync 7 (sint2 applies the class): now-all 4 exchanges and `money.sales_counts` `taken_up_to` 3 s later, now-pos 2.
- casecmp never accepts a line one side lacks, so an edge poll can be classified but never accepted: the tool prints
  it as `poll edge, a line one side lacks`.

## CU7: classed entries, call series, restart cut; P767; the leftovers case by case (sb1)

Trial 842/849 (one more, `phase3_replay`, failed under load and passes alone, 5 of 5). Tool changes:

- casecmp: an `exchange` dump entry may name a class after its selector, `poll-edge` or `restart-cut`; only a classed
  entry may write `none` for a side (never both). No generic missing-line acceptance.
- `tools/parity/settle`: a poll series is one call, not one service. The two iCash lists take their window starts from
  two clocks (the normal list from the sales cursor less `ICASH_OVERLAP_S`, the deleted list from its own start less
  `ICASH_DELETED_WINDOW_S`), so icash-limited's two offsets are two series, not a finding. Blocks are judged at the
  end of a case; an edge poll is a `poll-edge` entry; the restart cut is a class (one status-0 exchange in the new
  side, in a case with a restart, retried later with the same call, method and path, the rest a poll fit, and no other
  leftover in the case: the final state then matches the golden). The runner writes `restart:<second>` words.
- Entries: icash 11 (limited 2, restart_want 7 with the login cut, receipt_in_the_drift 2), viva 6 (restart_want, the
  wallets cut), sync 8 (now_all 6, now_pos 2). sint2's per-service sync entries (9db7a068) are superseded and not
  taken; its held re-baseline and P765 notes are.

Still failing, kept failing with the reason named:

- P767 (`plan/wave5/p767-signin-waits-for-fetch.md`): `new_access` `scripted_answers_reach_the_key_fetch` (1),
  feedback `get` and `list`. Not re-pinned.
- d1_new (10 cases), one pattern: the new side sends one more unanswered `query.select.changed` poll (status 0, no
  answer queued for it) than the old side at that place: before the staff change's check in the six push cases and
  in website_change, after the last answer in pull_cold and website_missing. The request carries only the cursor, no
  time, so no offset is measured and `poll-edge` does not fit exactly. In the push cases every line after it moves
  one place; their final states match. pull_cold step 6 also shows the website's last success and last failure in
  the other order (02:00 and 02:01 against 02:01 and 02:00): the unanswered poll is the last one on the new side.
- d1 want_restart, a behaviour change: the new side polls `changed` twice unanswered before the restart (each a
  failure and a back-off) and does not send the staff change's check in the 30 s before the restart; the old side
  sends it in the call's step. The 429 then comes after the restart, interrupts the restart's pull (events, series
  and missing are never read again; their answers stay queued), and two fewer trailing polls follow. The change is
  still written once.
- icash login_retries steps 2, 4, 6, 8: the failure back-off chain (60, 120, 240, 480, 900 s) starts at the boot,
  60 s earlier on the new side (CU4), so every failure is about a minute earlier and at step 2 the 02:14 attempt falls
  before the status call (old 02:07, new 02:14). The boot-lead class covers values written in the boot rest only.
- icash receipt_in_the_drift: the exchanges are explained (16 and 17 s); the staffing notice is raised 17 s later,
  14 s of it the restart's rest. No class fits.
- sync now_all: `money.sales_counts` `taken_up_to` 3 s later (the pass that writes it runs later).

## CU8: d1 harness measurement, the back-off chain, lead entries (sb1)

1. d1 want_restart (window lengthened to an hour, scratch only): with the harness as it is, events, series and missing
   are never read again. Seven more `changed` polls go out, all unanswered (status 0), because `changed` is the first
   stream in `d1_next`'s order and stays due while it fails, so the later streams never get their turn. With the
   `changed` poll answered (item 2's harness), the pull resumes after the back-off and reads events, series and
   missing. So the interrupted pull does resume; no P769. One product note for the lead: a stream that keeps failing
   holds back every stream after it in that order.
2. d1 harness, measured and not kept (the patch is in scratch): answering an unscripted `query.select.changed` whose
   request equals the last answered one with `bodies/changed_none.json` passes 0 of 10 cases. The extra poll before
   the check is the first poll after the cold pull, so its cursor (the change less the overlap) never equals the last
   answered cursor (empty), and it stays at status 0. Only later trailing polls are answered, which turns some old-side
   `changed 0` lines into new-side `changed 200` lines. Final state: unchanged in nine cases. In want_restart it
   differs (table K7, "changed on the website"): the restart's first cold poll falls in the restart's rest, before the
   case queues its answers, and repeats the cold pull's empty cursor. It is answered "no change", so the queued website
   row (K7) is taken by the poll after the staff push and folded over it. Leaving out the empty (cold) cursor gives
   the same 46 differences as today and no final-state difference.
3. icash login_retries: the chain is not shifted by exactly the boot lead. New minus old at each attempt is -58, -54,
   -50, -46, -42, -38, -34, -30 s. The first attempt is 2 s after the boot (01:59:32 against 02:00:30). Each hop on the
   new side then takes 4 s more than the back-off: the call reaches the wire 2 s after the attempt starts, the failure
   is recorded 1 s after the exchange, and the next attempt starts 1 s after its retry time. The old side does all of
   this inside the second. A finding; the boot-lead class is not extended.
4. Lead entries (class `lead`, CU8, at most five in the trial): receipt_in_the_drift's notice (17 s: 14 s the
   restart's rest, 3 s outcall pacing, one second more for each of groups, items and the normal list) and sync
   now_all `taken_up_to` (3 s outcall pacing: the first pass's normal list goes out 3 s later). Two of five used.
5. `phase3_replay` failing under load is P768's cost (state-check scans), not a regression; it passes alone.

## CU9: P769, the outcall pacing is product code, the prepared d1 class (sb1)

1. P769 (`plan/wave5/p769-d1-stream-backs-off-alone.md`): a failing D1 stream backs off on its own. The old app has
   the same rule (`d1_next` takes the first due stream and has one `backoff_utc`), so it is not a regression.
2. The outcall pacing comes from product code, not from the runner. In the parity runner the answer is synchronous:
   request, answer, result, done and the asker's `ended` all fall in the second of the go. The two seconds each call
   costs are two waits for a clock tick, and the production clock driver has the same rule (a wake at second N is due
   at N + 1 at the earliest, `lib/drv/clock` D2):
   - The sync modules start a call only in their `clock.tick` handler. `icash_sync_tick_emits`
     (`systems/outside/icash/icash_sync/src/icash_sync_glue.c:187`) is the only emit list holding `ICASH_STARTED` and
     `ICASH_OUTCALL_WANT`; the done handler emits `ended` and a wake. `d1_sync_tick_emits` (`d1_sync_glue.c:142`) and
     `viva_sync_tick_emits` (`viva_sync_glue.c:167`) are the same. So the call after a done waits for the next tick.
   - `outcall.queue` sends a want only at a tick (`lib/mod/outcall/src/outcall_on.c:55`, `outcall_tick_decide`;
     README: "a want is sent at the first tick of known time after it"). A want made in a tick step is folded after
     the queue's handler of that tick, so it goes at the next one; its wake asks for 1 s (`outcall_need.c:51`).
   - Traced on receipt_in_the_drift's second pass: tick 75 starts the groups call (`started`, `want`), tick 76 sends
     it (go, request, answer, result, done, `ended`), tick 77 starts the items call, tick 78 sends it, and so on.
   - In production every outside call therefore costs two driver seconds, and a pass of N calls at least 2N seconds.
     The old app sent one call per second. Brought to the lead; the runner is unchanged and nothing was re-run.
3. d1's strict class, prepared and not applied (`unanswered-repeat`, if the extra poll stays after point 2): in one case
   - exactly one such line, on the new side only, an `exchange` of status 0;
   - its call (service and operation) and its whole request (method, path and body) equal those of the neighbouring
     poll of the same series, the line before or after it on the new side;
   - with that line removed, every other dump line and step of the case matches the old side exactly;
   - the only state difference allowed is the website status fields that poll writes, by name (`website: last
     successful pull`, `website: last failure` in `sync.status` and `get_sync_status`), moved to that poll's second.
4. The two lead entries stay; pacing explains their 3 s, but they turn back into matches only if the pacing changes.

## CU10: pacing accepted for the cutover, P770, unanswered-repeat applied (sb1)

1. Pacing is accepted for the cutover. login_retries is the third lead entry (CU10, four step lines of one case); the
   lead cap counts cases, as the ruling counts them: three of five used (receipt_in_the_drift, sync now_all,
   login_retries). casecmp reads `lead` on step entries too.
2. P770 (`plan/wave5/p770-outside-calls-back-to-back.md`), post-cutover after P766 to P769: the queue sends a want in
   its own step when free, the sync modules start the next call from their done handler, a per-service minimum
   interval (default 1 s) set by events. Acceptance check: the three lead entries turn back into plain matches.
3. unanswered-repeat applied to d1_new: 7 of 10 cases pass (the six push cases and website_change). Left:
   - pull_cold and website_missing: the extra poll is the first warm poll after the cold pull (cursor the change less
     the overlap); its neighbour is the cold pull's poll (empty cursor), a different request, so casecmp refuses it.
     pull_cold's step 6 also differs in the pos, access and viva times (01:59 against 02:00, the boot at T-60 written
     as a minute), which the boot-lead class does not read in formatted text.
   - want_restart: removing one line does not make the rest match (the 429 lands after the restart and the restart's
     pull is cut short), so no entry.
4. P769 stays post-cutover; not a regression.

## CU11: the cold poll is never the neighbour, formatted boot-lead minutes, want_restart a lead entry (sb1)

1. The lead cap counts cases (kept): with point 4, four of five used.
2. unanswered-repeat looks past the cold pull's empty-cursor poll (a request whose `"params":[` holds only empty
   strings) to the next poll of the same call on that side; nothing else changed, still one per case. Measured on
   d1_new: in pull_cold and website_missing the extra warm poll (cursor 09:05:00.500) is the last poll of the call in
   the case; the only other polls of `query.select.changed` are the cold pull's pair (an unanswered empty-cursor poll
   and the answered one), so no neighbour is left and both cases still fail. Their entries are not written. The case
   ends before a following warm poll would come; a longer case would give one (not done: the cases are the old app's).
3. Boot lead reads a formatted minute (`YYYY-MM-DD HH:MM` not followed by seconds) in the venue's local time: the
   runner writes `zone:<seconds east of UTC>` into the settles line (the venue offset at the first boot), and the new
   minute must hold a second of the start rest while the old one is the floor-to-minute of that second moved by
   exactly the lead. Tests: a moved minute is explained; one minute beyond the shift is not; a minute holding no rest
   second (also the same minutes read as UTC, and a line without a zone) is not. pull_cold's step 6 pos, access and viva
   times (01:59 against 02:00) now read as boot lead; the step's website times still need the repeat, so the step
   stays with the case.
4. want_restart is the fourth lead entry (CU11, CU9 point 1, P769): ten `exchange` dump lines of one case. A lead entry
   on an `exchange` line may now write `none` for one side (never both, the other an exchange) and may pair two
   different calls, so the case can be named whole; four of its lines are polls the new side lacks and six pair
   different calls. Tests: `a_lead_entry_may_name_an_exchange_one_side_lacks`; a lead `none` against a non-exchange
   line is refused.
5. P767 (feedback get/list, new_access) stays failing and marked: a known product finding, fixed after the cutover by
   the driver hold; the lead lists it for the owner as a cutover known issue.

## CU12: the lead widening stays in the lead class, P751 made ready (sb1)

1. The lead widening is confirmed inside the lead class only. casecmp now refuses a `none` side in a plain entry at
   read time (before, such an entry was read and never matched), and a lead dump entry must name each line whole: its
   selector is the first word of every line it names. A step is one number, so there is no range. Test
   `the_lead_widening_stays_inside_the_lead_class`: a plain `none` (dump and step), a plain cross-call write, a lead
   `*` selector, a lead line of another selector and a step range are all refused. The earlier rulings' own forms
   stay as ruled: poll-edge and restart-cut `none` (CU7), restart-cut cross-call pairs (CU7), GET-read reorders (CU1)
   and the unanswered-repeat `old none` (CU9, CU10).
2. pull_cold and website_missing stay failing (summary above): the extra warm poll is the case's last, and a longer
   case would mean re-recording the old side. The fifth lead slot stays free.
3. The summary stands at the top of this page.

## CU13: wave5 fast-forwarded, cutover readiness (sb1)

1. "Outside a lead entry" meant only the new widened forms; the earlier classes keep their own (refusals as CU12).
2. `loggen_smoke_new` (`the_new_runner_gives_the_golden_transcript`) is the fourth P767 target, marked here: steps 17
   to 31 are refused while the keys fetch is in flight. sint2 adds it to P767's acceptance list (the smoke transcript
   byte-identical to the old one).
3. wave5 fast-forwarded d47dd36f..6cb037a4 (lease on d47dd36f, no merge commit); readiness in
   `plan/wave5/cutover-readiness.md`.
4. `phase3_replay` alone at 8.9 to 9.0 s against the 10 s timeout is the first post-cutover item, P768 first; the
   timeout stays.

## P765: the four slow san tests under the asked clock (sint2, closed with no change)

Measured on 74d78acc + dcd18054, each test binary alone under nice 19 and the ctest lock, the case's wall time taken
from the fork and exit of its child (perf), host load about 23; dense from the same tree with `clock_mode` flipped,
three runs on a quiet host. Re-checked on 514cdf8e (CU6): the same picture.

| Slowest case | Asked release | Asked san | Dense san |
|---|---|---|---|
| `phase3_replay` `a_verifying_replay_of_a_club_file_is_same` | 1.85 s | 3.29 s | 3.4 s (binary; the file does not depend on the clock) |
| `clubd_people` `serves_people_over_mcp_in_simulation` | 1.09 s | 1.98 s | 2.8 s (binary) |
| `club_start` `the_file_of_a_club_start_replays_the_same` | 0.73 s | 1.34 s | 1.6 s (binary) |
| `icash_new` `login_retries` | 0.07 s | 0.18 s | about 5.3 s (binary 9.2 s) |

- No case is near the 10 s timeout under the asked clock, so no test or timeout changes. `login_retries`' cost was
  its 3,630 dense ticks and goes away with the switch.
- The three others are the verifying replay's state guard, not their setup: `evreplay` runs every step with
  `check_states`, and after every fold and handler `states_hold` re-tallies every module state, testing each 4 KB page
  for zero against a zero page. `club_start`'s replay: 2,914 tallies over 587 steps of about 15 MB of state each (about
  37 non-zero pages), some 54 GB of zero scans; `people_test` 81 GB, `phase3_replay` 137 GB. With the guard off in
  `evreplay` (an experiment, not kept) the three binaries take 0.04 to 0.15 s instead of 0.75 to 1.9 s, every case
  passing. A one-stream OR scan instead of `memcmp` gained nothing in release (the scan is memory-bound) and was 4 to 5
  times slower in san. The fix is P768 (after the cutover).
- Load-only flake (lead, 2026-12-12; not a timeout change): `club_crash_start`
  `a_crash_late_in_a_fresh_start_recovers_a_prefix` timed out at 10 s in two san tree runs at load 97 to 165 and passes
  alone. Alone in san, under perf: 9.4 and 8.5 s on 514cdf8e, 7.9 and 9.0 s on P768, so P768 does not change it; the
  margin to the timeout is thin. Its cost is the recovery of 164 crash points, each re-reading a prefix
  (`rawfile_crc32c` and `rawfile_load32` about 44% of cycles, SHA-256 8%), not the state guard. The timeout stays.
- Root fix (lead, after the flake note): the late fresh-start sweep, points 73 to the end (92 points), is four cases,
  73-95, 96-118, 119-141 and 142 to the end; the same points, so the coverage is the same, and the timeout stays. Alone
  in san, two runs at load 45: every case of the suite 2.1 to 3.1 s (the four 2.1 to 3.1 s). The cost per point is
  the test's own: each point runs the whole start again up to the crash, walks the file twice and restarts. A host's
  real recovery is `rawfile_open` (every record's CRC) and the folds, the `fold` pass of `phase3_new replay`: release,
  0.08 s user for a 1.9 MB club file of 9,735 records (W1) and 0.18 s for 14.5 MB of 13,722 records (W2 three
  quarters), so the prefix re-read costs about 12 ns a byte at a venue, not a start-time concern.
