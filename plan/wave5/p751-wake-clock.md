# P751: the wake-based clock (design for the lead, before coding)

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
1. P724 (the loop's tick part goes);
2. P725 (hostsim accessors, K side);
3. P728 (`clockcheck`);
4. P730 and P731 (wake outlets wired);
5. P734 to P750, plus Viva, in revision 4's order;
6. the switch: dense removed, the club and demo apps on `ASKED`, `hostsim_settle`, the runner and the cases,
   `an_idle_server_appends_only_asked_ticks`, `VENUE_INBOX_INPUTS` re-examined (CG1);
7. P754.

Revision 4 estimates about 1,900 changed lines, plus about 150 for Viva. The idle-day target is 1.81 MB and 16,164
syncs for the bare application (9.2). I will measure it and the connector idle days against today's 87 to 113 MB.

**For the lead to rule.**
1. Should one lane do the whole series, or should P734 to P750 be split over two lanes (BM4 allows two tick tasks side
   by side) while I keep the driver, hostsim, `clockcheck`, the switch and parity?
2. Should `DRVCLOCK_DENSE` stay as a config fallback for a week of production after the switch? Revision 4 removes it.
3. Do you accept the settle horizon of 1 s and the start rule (3)? Both change parity timing for every kit.
