# Review R507, third round: `perf-ticks.md` revision 3 (mechanism K), with BK and draft BL

*2026-12-05 · read-only on `wave5` 93e5337 · checked against the code. The tasks P720–P747 are judged as they would
be written from sections 2, 5 and 10.*

**Verdict: accept with changes.** No blocker remains. K closes N-B1, N-B2 and N-M1 to N-M4 by construction: there is
no table, no cancel and no `ref`, and every tick handler posts from state. Four majors would make specific tasks
wrong or leave the tree red between tasks, and all four can be fixed in the text before P720:
- D5 picks local refusals by the wrong field (R3-M1);
- the task order is not green task by task (R3-M2);
- `need_s` is 1 while a handler cannot act (R3-M3);
- D4 does not say a held tick blocks the next one (R3-M4).

The figures recompute exactly.

## Checked and found sound (no finding)

- **Inbox residency and ordering (attack 1).**
  - The folds lower counts by `missed`, which comes from `last[b]` at decision time. A tick stepped late therefore
    lowers its count relative to its `at_s`, as today.
  - The inbox is FIFO, so with two ticks in flight T1's step runs before T2's. T1's wake `{from_s = s}` reaches
    `due = s + c` even when it is delivered after T2 was decided. T2's step posts c − 1 from the state it sees, which
    gives the same second.
  - A request or routed step between two ticks opens a wait only with `fresh` (BJ5). I checked the merged
    count-setters outside tick steps: `d1_sync_set_count` (`d1_sync_count.c:25`), the `outcall` result and `done`
    folds, `declare.row`, `mcpserve.pending`. Each sets `fresh`, or sets 0 (`run_wanted`, `pull_again`).
  - With the `signin` and `signin.fetch` marks added, no count is lowered for seconds before its wait opened by more
    than today's one second. The exception is R3-m1.
  - A wait with no due and no tick in flight can arise only from a step that drops its wakes. Those are a refused
    step (D5, but see R3-M1), a crash (M7) and a failed emit (caught by P in the kit).
- **M1, level-triggered expiry (attack 3).** Every cited line is level-triggered:
  - `mcpserve_calls.c:26` and `reply_calls.c:23`: `left ≤ 1 + missed`, and `refused` is true by itself;
  - `declare_send.c:45` (`owed`);
  - `outcall_rules.c:100` (`left_after == 0`, so it stays true at 0); `outcall_rules.c:104` and 108 (holds,
    `> 0`);
  - `d1_sync_count.c:40` (`count_over`).

  The other tick handlers I read decide from levels too:
  - `d1_sync_tick.c:28`: give-up by `count_over`; `d1_sync_pick` picks due streams;
  - `signin_fetch_on.c:25` (`signin_pace_due`, ages `≥`);
  - `people_seed.c:41` (`!done`), `resv_on_outcome.c:125` (any incomplete waiting change);
  - `outcall_on.c:27` and 45, and `signin_rules.c:19` (a window at 0 reopens).

  None acts only when a count crosses zero. After a refused tick the refold leaves the counts at 0, and the next
  accepted tick acts.
- **Client-driven stops (attack 2).** D5 creates no refusal. It adds one tick per binding after a refusal.
  `refusal_limit` 8 counts refusals since open. A refused tick step repeats every second under D5, exactly as it
  does under today's dense ticks, so it stops the server in about 8 s either way. A client that can trigger 8
  refused request steps stops the server today as well. It is not easier.
- **Figures (attack 7).** All agree:
  - The isolated call: 2,154 + 2 × 56 (the request step's `mcpserve` and limiter wakes) + 264 (sync tick:
    56 + 3 × 56 + 40) + 264 (window tick) = 2,794 bytes, +2 groups, 12.5 syncs. The +1 tick carries `signin`
    (window 60, the least of its waits), `signin.fetch` and `keep`. `mcpserve` has already closed its call (22 ms).
  - The idle day: ticks 6,172 + 816 + 192 + 1,584 + 10 = 8,774; wakes 19,504 + 2,448 + 624 + 2,304 + 25 = 24,905;
    groups 6,172 + 816 + 192 + 288 + 10 = 7,478; 33,679 × 56 + 7,478 × 40 = 1,886,024 + 299,120 = 2,185,144 bytes,
    14,956 syncs.
  - Phase 3: 1,392 × 56 + 336 × 40 = 91,392 bytes, 672 syncs.

## BLOCKER

None.

## MAJOR

**R3-M1. D5 picks "local" refusals by `origin 0`. That leaves out every refused step of a routed input, and L6
disagrees with it.**
- Rests on: D5 ("kind 0, origin 0"); `runtime.md` "What a refused step stores". The refusal of a routed input is
  stored in the refusing system with the origin's `origin_seq` and `origin_system`, while its input is still folded
  (AE4). AE1 as restated in section 2 opens waits exactly by folds of records routed in.
- Sequence:
  1. Outside `sync` routes `signin.fetch_now` into Front.
  2. Its step in Front is refused (any handler of the cascade).
  3. `fetch_pace_on_fetch_now` (`signin_fetch_fold.c:16`) still sets `asked` = 1. The new handler's wake of 1 is
     cut.
  4. The stored refusal has `origin_system` Outside, so D5 ignores it.
  5. The fetch waits for Front's next tick: the period wake, up to 3,600 s.
  6. Meanwhile L6 ("after a stored refusal ... within two seconds") fails on that log.
- The same holds for a refused routed `rt.step_refused` step: `mcpserve`'s fold sets `refused` and the call is
  answered at its 100 s count. It also holds for every Venue and Outside wait opened by a routed record.
- The discriminator is in the delivery already. A refusal stored in S has `head.cause` = the refused input's `seq`,
  which is ≠ 0. A refusal routed back into S arrives as RECEIVED with `cause` 0 (`runtime.md` 9.4;
  `evhost_delivery` carries `head`, `evhost.h:47`).
- Fix: D5 applies to every kind-0 outlet of S with `head.cause ≠ 0`. Taking every kind-0 outlet is also safe: one
  extra tick. Add the test `a_refused_routed_input_ticks_its_system`, and make L6 match.

**R3-M2. P720 to P747 is not green task by task.** Merged tests break inside P729–P746 that the plan puts at P747:
- `apps/demo/root/tests/idle_test.c` asserts `walk.others == 0` (line 64). The first Front library module that posts
  a wake in a dense tick step (P729 `outcall`, P730 `declare`, P731 `signin`, P732 `signin.fetch`, P733 `mcpserve`)
  adds `clock.wake` records, which are neither ticks nor fetches.
- `tools/bench/phase3/tests/data/small.raw`, regenerated only at P720, no longer replays `SAME` once any phase-3
  module (Front's, `people` P734, `resv` P735) emits wakes in its tick steps. BF2 asks for regeneration in the
  change that alters the application's behaviour.
- Each module task adds a fold row (M5) and `wake_s`. That moves the pinned plan counts (`demo_app.h`
  `DEMO_PLAN_REFS` with `served_wiring_test.c`; `club_wiring_test.c`), the state sizes and marks, and
  `tools/dump/new/golden` for dumped selectors (`people.seed`, the `resv` book, `mcpserve.calls`). P747 is too late
  for all of these.
- P746a–d declare `clock.wake` outlets in the systems, but the application binding tables (`apps/club/app/club_app.c`
  `club_bindings`, the demo's `demo_served.c`) gain the clock rows only at P747. `root_outlets_bound`
  (`root_wiring.c:197`) refuses to start with an unbound outlet, so `club_host_test` and the demo root tests fail
  between P746 and P747.
- Fix:
  - Every module task updates `idle_test` (count wakes apart), regenerates `small.raw` with its tool, and updates the
    pinned counts and the dumps it moves.
  - Merge P746 with P747, or have P746 add the application bindings at once, which dense mode allows.
  - List these files in each task's row.

**R3-M3. `need_s` in 5.1 returns 1 where the handler cannot act, which brings back dense ticks during outages, with
no configuration, or with an unknown clock.**
- `d1_sync` and `icash_sync`: "stream due → 1". With an operation in flight, `d1_sync_on_clock_tick` only checks the
  give-up and returns (`d1_sync_tick.c:31`). A stream due behind it asks for a tick every second until the call ends,
  up to 120 s per attempt, through every retry while D1 or iCash is down.
- With `not_configured` set, or a pick that refuses (venue state, data window), a due stream asks for 1 for ever:
  one tick a second, for good, in that binding.
- `outcall`: "a ready want → 1", but a want goes out only when `ev_time_known` (`outcall_on.c:58`). With the wall
  clock unknown that is 1 every second. M6's 60 covers only data time.
- `mcpserve`: "parked call to continue → 1" must mean "whose person is known" (revision 2 said so). Every parked call
  would otherwise tick every second for up to 100 s.
- `need_s` is not a pure function of state for these modules: `outcall` and the watchers depend on the step's
  time, and `mcpserve` on the caller directory read.
- Fix: define `need_s(state, reads, time_known)` as the second the handler would next act, mirroring its gating:
  - an operation in flight: its give-up count;
  - `not_configured`: none;
  - time unknown: 60;
  - parked: 1 only if the person is known.

  Add a fuzz assertion "a tick answered for `need_s` = 1 emits something or changes state", which catches a 1 that
  buys nothing.

**R3-M4. D4 does not say that a held tick blocks the next. Read literally, the next push stops the server.**
- `drvport_offer` refuses a push while the inlet holds one, as a defect that closes the host (`lib/drv/loop/README.md`
  `drv_inlet_push`, `DRV_STOPPED`).
- Sequence:
  1. Low space. `b`'s tick, decided at s, is held.
  2. A step still running posts a wake, so `due[b]` = s+1.
  3. D3 decides a tick at s+1, because `N > last[b]` holds.
  4. The push meets the held one: the host closes and the server stops.
- Fix:
  - D3 decides nothing for `b` while its tick is held, and `due[b]` keeps its value.
  - The next tick counts from the held tick's `at_s`, which keeps D4's "later seconds go into the next tick".
  - Test `no_second_tick_is_decided_while_one_is_held`, in P721's fuzz under low space.
  - R3-m1 describes the counting consequence.

## MINOR

- **R3-m1. D4's counting differs from W6.** Today the held tick absorbs the seconds of the hold: a wait that becomes
  `fresh` during the hold is cleared by that tick and counts none of them. Under D4 those seconds go into the next
  tick and are counted against waits opened while the tick was held, so they end early by up to the hold. During
  low space only inputs already queued and routed records step, so the cases are rare (calls from queued requests).
  The lead chose this in BL3(c). State it in section 8 as a tolerance ("a wait opened while its binding's tick is
  held may end early by the hold"), and test it.
- **R3-m2. A `fresh` key age (P731) moves AF1's error to the open side.** Today the age is overcounted by at most
  1 s, so keys are distrusted early, which is fail-closed. With `fresh` it is undercounted by at most 1 s: keys are
  trusted up to 86,401 s. M3 of R507 was about the caller-steered trigger gap of `signin.fetch`, not the key age.
  Keep `fresh` in `signin.fetch` (the gap and back-off become more conservative) and leave the key age without it,
  or rule the 1 s. P731's test `a_fetched_key_age_is_fresh_and_posts_1` follows that choice.
- **R3-m3. P is not tight when a non-tick step posts more than 1.** `wake_s` takes a min over wakes with different
  bases (a tick's `at_s`, or a delivery second). P compares it with `need_s`, which is counted from the last tick.
  A non-tick step at s+50 that posts the unchanged count 100 passes P but asks for s+150. Rule: a non-tick step
  posts only 1, except the start step (base 0) and data-time wakes (wall-based). The kit asserts it.
- **R3-m4. The exception in P hides forgotten wakes.** While a refusal is pending, P is skipped for every module of
  every binding of the system. A non-tick step accepted in that window that opens a `fresh` wait and forgets its
  wake is then masked by the D5 tick, and production without a refusal stalls. Narrow it: skip P only for modules
  whose state did not change since the refusal.
- **R3-m5. `clockcheck` L3 and L6.**
  - A forward wall step (NTP) between the ticks that fix `offset` and a wake makes D too large, so L4 passes a late
    tick. Stamps that go back are caught; forward steps are not.
  - L6's "two seconds" fails spuriously when the D5 tick is held under low space. Excuse held ticks (`missed`).
  - Both matter only for production logs, since the tests control their clocks (BL3).
- **R3-m6. 5.1 lists `going` as `declare` state.** `going` is a local of the handler's work (`declare_send.c:77`).
  "Rows owed" is `current == 0` over `rows_of(table)`, a read. Name the real fields.
- **R3-m7. New state beyond `wake_s`, to name in each task:**
  - `signin`: `age_fresh` (if kept, R3-m2);
  - `signin.fetch`: three `fresh` marks (start, ok and failure ages);
  - `mcpserve.calls`: `held_timeouts` u32;
  - no others: `d1_sync`'s "pull_again pending" is `left_s` 0 with `going` NO, already in state.
- **R3-m8. D5 does not say what it does with a refusal delivered with `again`.** Say "ignored, like wakes: the start
  steps re-post" (M7). With `again` ignored, `asked` is lost at a restart (`fetch_pace_on_started` clears it), as
  today.

## Rulings the design leaves open

- **G10 and AH3:** replaced by BI1. The owner reviews `idle_test`'s new form (R3-M2).
- **AF1:** see R3-m2.
- **W6:** the tick guarantee holds for due ticks; the held-tick counting changes (R3-m1).
- **AE2, D18 and D39:** stand.
- **BJ7:** "a client that resets" is in 5.2, but nothing names its source. Use the socket fixture of `hostsim`.

## Questions for the lead

1. R3-M1: D5 on every kind-0 outlet with `cause ≠ 0`, or on every kind-0 outlet?
2. R3-M2: does P746 merge with P747, or do the applications bind wakes during the dense phase?
3. R3-m2: does the key age keep its fail-closed overcount, without `fresh`?
4. R3-M3: does `need_s` take the step's time and the module's reads, mirroring each handler's gating?
