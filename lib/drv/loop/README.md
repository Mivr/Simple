# loop: the driver loop

`lib/drv/loop` is the small frame every driver of the new server plugs into (`plan/wave5/host.md` section 4.1 with
its part "T546b", decisions D18, D22, D23, D34, D37). It binds each outlet of the application to a driver, gives the
host its one delivery function, pushes the clock ticks, turns the drivers and runs the host for a bounded number of
steps. It owns no file and no socket and allocates nothing: the loop value (declared `static` by the root), the
tables it copies at init and one 16-byte tick buffer per tick binding are all its memory. `drvport.h` is a
byte-for-byte copy of the first block of section 4.1; `drvloop.h` is the second block as "T546b" revises it (the
enum `DRVLOOP_RUN_STEPS` added after the first enum, `drvloop_config` and `drvloop` replaced by the revised blocks).

| File | Concern |
|---|---|
| `src/drvport.c` | `drv_inlet_push`, `drv_inlet_retry`, `drv_inlet_holding`: a driver's push with hold on `FULL` |
| `src/drvloop.c` | `drvloop_init` and its checks, `drvloop_deliver`, `drvloop_wait_ms` |
| `src/drvloop_run.c` | `drvloop_turn`: the drivers' turns, the bounded run, the space reading |
| `src/drvloop_ticks.c` | the clock part: due seconds, one tick per binding per turn, held ticks |

## The turn

`drvloop_turn(loop)`:

1. A loop never initialised: `DRVLOOP_ARG`. A stopped loop does nothing and answers its stop code again. A host
   that is not open stops the loop (`DRVLOOP_HOST`, `host_rc` `EVHOST_NOT_OPEN`); nothing below runs.
2. **Ticks first.** The clock part finds the seconds due since the last turn and, for each tick binding in order,
   through that binding's own inlet: a held tick takes the new seconds into its `missed` and is offered again; a
   binding that holds nothing pushes one `clock.tick` whose `missed` is the seconds due minus one. A push that is a
   defect stops the loop (`DRVLOOP_DRIVER`; below).
   A tick into a kind of the same size is not detected here; the clock driver binds ticks by entry name (P723, `wire_clock`).
3. Every driver turns once, in array order. Before each turn the loop checks that the host is still open (a driver
   push that failed as a defect closes it; the loop then stops as in step 1). Each turn gets a `drv_turn`:
   - `wait_ms`: 0 for every driver but the last; the last (the socket driver, by the root's order) gets
     `drvloop_wait_ms`, read right before its turn, so 0 while the previous turn left work or an earlier driver of
     this turn queued input;
   - `away_ms`: monotonic milliseconds from the end of this driver's previous turn (`turn_ended_ms[i]`) to the
     start of this one, 0 at its first turn and when the clock reads earlier than that end, at most `UINT32_MAX`;
   - `starts`: `evhost_starts`;
   - `accept`: false while any driver's `busy` is true, asked right before this turn (J8);
   - `low_space`: the loop's `low_space` as the previous turn left it (step 5).
4. **A bounded run.** `evhost_run` with an `evhost_ran`, again while it answers `EVHOST_OK` and the steps of this
   turn are below `DRVLOOP_RUN_STEPS` (64). `work_left` is set when the run stopped at the bound (`host_rc`
   `EVHOST_OK`), and cleared when it stopped at `EVHOST_IDLE` or `EVHOST_LOW_SPACE`. Any other result stops the loop
   with `DRVLOOP_HOST`; `host_rc` keeps the last result.
5. **Low space.** The loop reads the host's figures with `evhost_space_read` (the reading taken at the start of the
   last `evhost_run`, the one every push of the next turn is checked against). `low_space` is true when the run
   said `EVHOST_LOW_SPACE` or `free_bytes < push_mark`; the turn then answers `DRVLOOP_LOW_SPACE`, else `DRVLOOP_OK`.

`drvloop_wait_ms(loop)` is 0 for a stopped or uninitialised loop, while `work_left` is set and while a host inbox holds
input (`evhost_has_input`: an input in any system's inbox or a ready wait, ruling CU3 of P751: a tick or an answer
pushed earlier in the turn is stepped in that turn, not after a sleep; an idle loop still waits); otherwise the least of
every driver's `idle_ms`, the milliseconds until the next tick is due (0 when one is due or the first tick has not
been pushed; not counted without tick bindings) and `DRVLOOP_WAIT_MAX_MS` (1,000).

### The first driver (slot 0)

The driver in slot 0 is the loop's first driver (the clock driver of `plan/wave5/perf-ticks.md` section 6 once it is
wired; the console today). Two rules of the loop, both true whatever the driver does:

- It turns first in every turn: the drivers turn in array order and slot 0 is first, after the tick part of step 2
  (the order is pinned by `the_tick_part_still_runs_before_the_first_driver`: the tick is in its inbox when slot 0
  turns).
- An input it holds is offered again before any `take`. `drv.inlet` (last field, NULL by default) is the driver's
  own `drv_inlet`; only slot 0's is read. `drvloop_deliver` offers, in this order, every held tick (the tick part)
  and then the held input of slot 0's inlet, before it calls any `take` (also slot 0's own). A held input of another
  driver is never offered by the loop: it goes in at that driver's own retry. With `inlet` NULL nothing changes.

Order of one turn today: the tick part (held ticks offered, then the due tick per binding), the drivers' turns in
array order (each retries its own held input first, D22), the bounded run, and inside the run for every delivery the
held ticks, the held input of slot 0, then the `take` of each bound driver. The root puts the console in slot 0
and sets no `inlet`, so the root's behaviour is unchanged (P723 puts the clock driver there). The tick part stays
until P724.

### The tick guarantee

A tick due at second N is in its system's inbox at the latest at the start of the second loop turn that begins at
or after second N, whatever the drivers push, except while free space is below the push mark (proof:
`a_tick_reaches_a_flooded_inbox_by_the_second_turn` in `drvloop_flood_test`, with its variants for an inbox of one
input and for two systems, and the long runs of `drvloop_long_test`). Why it holds: the tick is offered first in
the turn after it is due; if the inbox is full it is held, the run of that turn takes an inbox input of every
system that has one (below), and the room it makes goes to the held tick before anyone else, because
`drvloop_deliver` offers every held tick before it calls any driver's `take`, and the drivers push only after the
ticks of the next turn. The offer inside `drvloop_deliver` is this module's addition to the section's text: without
it a driver whose `take` pushes again refills the room inside the same run, and the section's own flood test
fails (598 of 600 ticks late with two flooded systems).

### The bound

A turn runs at most `DRVLOOP_RUN_STEPS` steps plus the steps of the one `evhost_run` call that crosses it (at most
63 + `group_steps`); then `work_left` makes the next turn start at once, with the clock and the drivers first. The
host takes systems round robin from the one after the last that stepped, and a system with a routed record and an
inbox input alternates them (`runtime.md` 9.1), so within any 32 consecutive steps every system with a waiting input
takes one (`every_waiting_system_takes_a_step_within_32_steps`). An outlet whose delivery pushes an input that emits
the same outlet again costs at most one bounded run a turn (`a_turn_stops_after_64_steps_and_the_next_starts_at_once`,
`two_spinning_systems_both_make_progress`).

### Low space

The host answers `EVHOST_IDLE` when nothing is ready, whatever the free space, and refuses pushes below the push
mark `P` as `FULL`. So the loop asks the host's own figures after every run: in the turn in which the reading falls
below `P` the loop answers `DRVLOOP_LOW_SPACE` and sets `low_space`, with nothing queued too
(`low_space_is_seen_in_one_turn_with_nothing_ready`); the first turn whose reading is at or above `P` clears it,
and the inputs the drivers held go in, in order, at their next retry
(`space_returning_clears_low_space_and_the_held_inputs_go_in_order`). Because a push is checked against the
reading of the last run, `low_space` as a driver sees it at its turn agrees with whether its pushes are refused for
space.

## Bindings

| Table | Row | Meaning |
|---|---|---|
| `drivers` | `drv {self, take, idle_ms, turn, busy, inlet}` | at most `DRVLOOP_DRIVERS` (8); every function present |
| `bindings` | `drv_binding {system, kind, driver}` | an outlet of `system` (index, 0-based, as `evhost_delivery.system`) with `head.kind == kind` goes to `drivers[driver]`; at most `DRVLOOP_BINDINGS` (128); `rt.step_refused` is kind 0; one row given twice is refused; several drivers may share one (system, kind) and take it in row order |
| `ticks` | `drv_tick {system, kind}` | one `clock.tick` per second into this (system, kind); at most `DRVLOOP_TICKS` (16); a pair given twice is refused |

`drvloop_init` copies the three tables and returns false (and leaves the loop zeroed, so every call answers as
uninitialised) for: a NULL loop or config, a NULL host, a monotonic port without its function, a count above
its capacity, a NULL table with a non-zero count, a driver missing a function, a binding to a driver index at or
past `driver_count`, a system at or past `EV_MAX_SYSTEMS`, a binding row or tick pair given twice. The loop is
initialised before `evhost_open`, because the open's redelivery already calls `drvloop_deliver`. The loop reads no
wall clock (`drvloop_config` has none): a tick's time is the host's stamp of its step.

`drvloop_deliver(context, delivery)` is the root's `evhost_outlet.deliver`, with the loop as `context`:

| Case | Result |
|---|---|
| NULL context or delivery, an uninitialised loop, `system` at or past `EV_MAX_SYSTEMS` | false (the host closes, `EVHOST_OUTLET`) |
| `head.seq` not above the last seq this loop delivered for the system | true, no driver called (a duplicate within one run, `again` or not) |
| any other delivery | first every held tick is offered again (room a step just made goes to the clock before a `take` can push), then the rows below |
| no binding for (system, kind) | true: nobody takes it, the host stays open, and the seq counts as delivered. The root refuses to start with an outlet other than `rt.step_refused` that has no binding (`host.md` 7.2 step 4), so in a running server only an unbound `rt.step_refused` comes here |
| every bound `take` true | true; the seq is now the system's last delivered |
| a `take` false | false at once (later bound drivers are not called); the seq is not remembered, so a reopen by the same loop offers it again; the host closes with `EVHOST_OUTLET` and the next `drvloop_turn` stops with `DRVLOOP_HOST` |

The `again` flag reaches every driver exactly as the host set it. "One run" is one `drvloop_init`: after a
process restart the new loop delivers the redelivered group with `again` true; a host reopened in the same process
by the same loop drops what that loop already delivered.

## What a driver implements and may assume

- `take(self, delivery)`: called inside the host's delivery, possibly during `evhost_open`. It may push (through its
  inlet); it may not call `evhost_run`, and `evhost_close` does nothing there. Return false only for a failure the
  host must stop for. A delivery with `again` true is an effect request that may already have been acted on by a
  dead process: **it is never performed** (D23); the HTTPS driver pushes its unknown-outcome answer, the others
  drop it.
- `idle_ms(self)`: how long it can wait before it needs a turn.
- `turn(self, turn)`: call `drv_inlet_retry` first and do nothing new while `drv_inlet_holding` is true (D22); only
  the last driver may block, and at most `turn->wait_ms`, which is 0 while the previous turn left work.
- `busy(self)`: true while it does work that must not overlap a new connection (J8).
- Its inlet: `drv_inlet {host, bytes, capacity}` filled by the driver (`last_rc`, one byte, keeps the `evhost_rc` of the last push or retry, for the root's report of a stop, ruling AX7), `bytes` at least its largest input.

What a driver may assume about the turn:

- The ticks of a turn are offered before any driver turns, and a held tick before any `take` of a delivery, so a
  driver can never keep the clock out of an inbox; the tick guarantee above holds whatever it pushes.
- A turn ends after at most one bounded run (64 steps and the call that crosses them); a driver gets a turn at
  least once per loop turn, and the last driver is told not to wait (`wait_ms` 0) while work is left.
- `low_space` true means its pushes are refused for space (`FULL`) until a turn reports it false: hold, start no new
  work, drop nothing. It is set in the turn in which the reading fell below `P`, also when nothing was queued.
- An inbox of one input that takes `clock.tick` is taken by the tick at every turn that has one due; a held input
  of such a system goes in at a turn with no tick due (`an_inbox_of_one_takes_a_held_input_only_in_a_turn_with_no_tick`).
  A driver that holds an input there should report `idle_ms` 0, or the system should declare at least two inputs.

| `drv_inlet_push` result | When |
|---|---|
| `DRV_PUSHED` | `evhost_push` was `OK` |
| `DRV_HELD` | `FULL`: the input is copied into `bytes` and pushed again by `drv_inlet_retry` |
| `DRV_STOPPED` | any other result, an input larger than `capacity` on `FULL`, a NULL input, or a push while one is held: a defect. The inlet closes the host (outside a delivery), so the loop stops at its next check |

`drv_inlet_retry`: `DRV_PUSHED` when nothing is held or the held input went in, `DRV_HELD` while it is still
`FULL`, `DRV_STOPPED` (the input stays held, the host is closed) for anything else. A NULL inlet or one without a
host is `DRV_STOPPED` with nothing closed.

A driver may assume an outlet it gets is stored and synced. It may **not** assume that an answer it pushes survives:
an answer is in memory until its step's group commits, and it is lost if the process dies after a later group
committed (`runtime.md` 9.3, ruling V1). The module that waits settles every wait at `rt.started` and at a due time
counted in ticks (D37, `host.md` 6.7); no driver pushes an answer twice.

## Ticks

The clock part schedules from the monotonic port: the first turn pushes one tick and fixes the schedule there;
after that every whole second of the monotonic clock is one due second for every tick binding (D18: one
`clock.tick` per second into each system that declares it, never an extra one after a writing request, N5). The
wall clock plays no part: with it unsynced the tick is still pushed and its step's `time_us` is unknown (G10).

Each tick binding `i` has its own inlet `tick_inlets[i]` over its own buffer `tick_space[i]`, so a held tick of one
system never holds another's. At step 2 of every turn, with `k` the seconds due since the last turn (D18, 4.1
"T546b" item 4):

| Binding `i` | What the turn does |
|---|---|
| holds a tick | adds `k` (and `missed[i]`) to the held tick's `missed`, then offers it again; it is not followed by another |
| holds nothing, `k` > 0 | pushes one `clock_tick {missed = k - 1}`; `FULL` holds it |
| holds nothing, `k` = 0 | nothing |

`missed[i]` keeps seconds a binding owes while its inlet holds nothing to add them to; every turn places them in
the tick it pushes or holds, so it is 0 after each turn's step 2. `missed` stops at `UINT32_MAX`: a tick that would
stand for more seconds carries `UINT32_MAX`, and those seconds are not counted (136 years). For every binding the
sum of `1 + missed` over its stored ticks, plus the held tick, equals the seconds due since the first tick, below
that saturation (`every_second_counts_once_over_a_long_run_with_full_and_low_space`).

| Clock steps between turns | Ticks pushed |
|---|---|
| 0, or a fraction that crosses no second | none |
| 400 ms, ten times | one at each crossed second, `missed` 0 |
| 1 s, 2 s | one each, `missed` 0 and 1 |
| 10 s | one, `missed` 9 |
| an hour | one, `missed` 3,599 (`a_stall_of_an_hour_pushes_one_tick_with_missed_3599`) |
| backwards by 3 s | none until the clock passes the next due second again |
| low space for 5 turns of 1 s | the first `FULL` tick is held and carries the seconds that pass until it goes in |

A monotonic reading above `INT64_MAX` counts as `INT64_MAX`. A crash loses what was in memory: a tick in an inbox
or held whose group had not committed, and the seconds while the process was down are ticked by nobody; the new
process's loop starts a new schedule at its first turn, whose tick has `missed` 0
(`the_seconds_while_the_process_was_down_are_not_ticked`). A module sees the gap in the step time and settles its
waits at `rt.started` (D18, D37).

A tick binding into a system that does not declare that kind as an input is a defect: its push is `NOT_INPUT` (or
`INVALID` for a kind of another layout), the inlet closes the host and the loop stops with `DRVLOOP_DRIVER`.

## Result codes

| Code | Meaning | Later turns |
|---|---|---|
| `DRVLOOP_OK` | ticks pushed, drivers turned, the host ran until `EVHOST_IDLE` or the bound (`work_left`), and free space is at or above `P` | normal; at once while `work_left` |
| `DRVLOOP_ARG` | NULL or uninitialised loop | `DRVLOOP_ARG` |
| `DRVLOOP_HOST` | the host was closed, or `evhost_run` returned a stop (`host_rc`: `EVHOST_OUTLET` for a refusing driver, `EVHOST_IO`, `EVHOST_NO_SPACE`, `EVHOST_REFUSALS`, ...) | `DRVLOOP_HOST`, nothing done |
| `DRVLOOP_DRIVER` | a tick push was a defect (`host_rc` `EVHOST_NOT_INPUT`, `EVHOST_INVALID` or `EVHOST_ARG`); the host is closed | `DRVLOOP_DRIVER`, nothing done |
| `DRVLOOP_LOW_SPACE` | `evhost_run` said `EVHOST_LOW_SPACE`, or the host's last reading is below the push mark `P`: an alert, not a failure (D34, 7.2 item 8) | normal; drivers see `low_space` |

A stopped loop is re-initialised with `drvloop_init` before the host is opened again.

## Capacities

| Capacity | Value | At the limit | One past |
|---|---|---|---|
| drivers | 8 | accepted | `drvloop_init` false |
| bindings | 128 | accepted | `drvloop_init` false |
| tick bindings | 16 | accepted | `drvloop_init` false |
| systems | `EV_MAX_SYSTEMS` (16) | system 15 accepted | binding refused at init; delivery refused (false) |
| a tick's `missed` | `UINT32_MAX` | kept | stays `UINT32_MAX` |
| one tick inlet per tick binding | 16 bytes each | a tick is 8 | |
| steps of one turn | 64 (`DRVLOOP_RUN_STEPS`) | the run stops after the call that reaches it | at most `group_steps - 1` more |

Functions: `turn(self, turn)` and the other port functions have at most two parameters; no function of the module
has more than four.

## Tests

`drvloop_init_test` (capacities and refusals), `drvloop_inlet_test` (push, hold, retry, defects),
`drvloop_deliver_test` (bindings, duplicates, refusals), `drvloop_again_test` (the flag after a crash with
`SIMFS_FAULT_DIE` and a reopen, at every crash point of a turn), `drvloop_turn_test` (order, wait, away, accept,
starts, the run until idle, stops, a byte-identical file from the same inputs), `drvloop_space_test` (low space in
one turn, held inputs in order), `drvloop_tick_test`, `drvloop_tick_limits_test` and `drvloop_missed_test` (one tick
per binding per turn, `missed`, backward steps, no wall clock, the catalog checks, saturation),
`drvloop_flood_test`, `drvloop_flood_small_test` and `drvloop_flood_two_test` (the tick guarantee under a driver
that floods an inbox and pushes again in every `take`, for an inbox of 4, of 1, and two systems),
`drvloop_first_test` (slot 0 turns first, its held input offered before any `take`, another driver's not, the tick part
first), `drvloop_bound_test` (64 steps a turn, both spinning systems progress, 32-step fairness), `drvloop_long_test`
(thousands of simulated seconds with `FULL` and low space; a crash and reopen), and the fuzz target
`drvloop_fuzz` (a first driver with an inlet that holds an input is in its model: at no `take` does it hold while its inbox has room; random clock steps forward and back, scripted pushes, a flooding driver, a spinning outlet, low-space
episodes, crashes and reopens, deliveries with extreme fields; after every turn: a declared result, at most
`63 + group_steps` steps, no tick late by the guarantee outside low space, `work_left` and `low_space` as the result
says; at the end: every outlet reached exactly its bound drivers once, and for each of the three tick bindings the
sum of `1 + missed` equals the seconds of the model's clock; each driver's floods and spins share a budget of 128 per
input, which keeps its delivery records within their 512; the fuzz opens its host with `check_states` off, the
host's own per-step digest, which every other test of this module keeps on and which was 85% of an input's time:
200,000 runs take under three minutes). They run on the real host over `lib/sim/simfs` with the fixture application of
`tests/fixture_app.c`: `tock` declares `clock.tick` and has three outlets (one bound to each fake driver, one to
none), `calm` has two outlets and no tick, `echo` has only `clock.tick` and an inbox of two, `lone` has
`clock.tick`, an ask and one outlet with an inbox of one input (the smallest the plan allows). A fake driver can
flood a system in its turn and push again in every `take` of its outlet (a spinning outlet), and
`tests/fixture_watch.c` checks the guarantee at the start of every turn.
