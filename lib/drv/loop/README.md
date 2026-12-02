# loop: the driver loop

`lib/drv/loop` is the small frame every driver of the new server plugs into (`plan/wave5/host.md` section 4.1,
decisions D18, D22, D23, D34, D37). It binds each outlet of the application to a driver, gives the host its one
delivery function, turns the drivers, pushes the clock ticks and runs the host until it is idle. It owns no file
and no socket and allocates nothing: the loop value (declared `static` by the root), the tables it copies at init
and the tick buffer are all its memory. `drvport.h` and `drvloop.h` are byte-for-byte copies of the two blocks of
section 4.1.

| File | Concern |
|---|---|
| `src/drvport.c` | `drv_inlet_push`, `drv_inlet_retry`, `drv_inlet_holding`: a driver's push with hold on `FULL` |
| `src/drvloop.c` | `drvloop_init` and its checks, `drvloop_deliver`, `drvloop_wait_ms` |
| `src/drvloop_run.c` | `drvloop_turn`: the drivers' turns and the run until idle |
| `src/drvloop_ticks.c` | the clock part: due seconds, tick pushes, coalescing |

## The turn

`drvloop_turn(loop)`:

1. A loop never initialised: `DRVLOOP_ARG`. A stopped loop: it does nothing and answers its stop code again.
2. The host is not open: the loop stops (`DRVLOOP_HOST`, `host_rc` `EVHOST_NOT_OPEN`); no driver turns.
3. Every driver turns once, in array order. Before each turn the loop checks that the host is still open (a driver
   push that failed as a defect closes it; the loop then stops as in step 2). Each turn gets a `drv_turn`:
   - `wait_ms`: 0 for every driver but the last; the last (the socket driver, by the root's order) gets
     `drvloop_wait_ms`, read right before its turn;
   - `away_ms`: monotonic milliseconds from the end of this driver's previous turn to the start of this one, 0 at
     its first turn and when the clock reads earlier than that end, at most `UINT32_MAX`;
   - `starts`: `evhost_starts`;
   - `accept`: false while any driver's `busy` is true, asked right before this turn (J8);
   - `low_space`: true while the last `evhost_run` of the loop said `EVHOST_LOW_SPACE`.
4. The clock part pushes the due ticks (below).
5. `evhost_run` until it is not `EVHOST_OK`: `EVHOST_IDLE` is `DRVLOOP_OK`; `EVHOST_LOW_SPACE` is
   `DRVLOOP_LOW_SPACE` (no step ran, the host is open, the next turn tries again); anything else stops the loop
   with `DRVLOOP_HOST`. `host_rc` keeps the last result.

`drvloop_wait_ms(loop)` is the least of every driver's `idle_ms`, the milliseconds until the next tick is due
(0 when one is due or the first tick has not been pushed; not counted without tick bindings) and
`DRVLOOP_WAIT_MAX_MS` (1,000). It is 0 for a stopped or uninitialised loop.

## Bindings

| Table | Row | Meaning |
|---|---|---|
| `drivers` | `drv {self, take, idle_ms, turn, busy}` | at most `DRVLOOP_DRIVERS` (8); every function present |
| `bindings` | `drv_binding {system, kind, driver}` | an outlet of `system` (index, 0-based, as `evhost_delivery.system`) with `head.kind == kind` goes to `drivers[driver]`; at most `DRVLOOP_BINDINGS` (128); `rt.step_refused` is kind 0; one row given twice is refused; several drivers may share one (system, kind) and take it in row order |
| `ticks` | `drv_tick {system, kind}` | one `clock.tick` per second into this (system, kind); at most `DRVLOOP_TICKS` (16); a pair given twice is refused |

`drvloop_init` copies the three tables and returns false (and leaves the loop zeroed, so every call answers as
uninitialised) for: a NULL loop or config, a NULL host, a monotonic or wall port without its function, a count above
its capacity, a NULL table with a non-zero count, a driver missing a function, a binding to a driver index at or
past `driver_count`, a system at or past `EV_MAX_SYSTEMS`, a binding row or tick pair given twice. The loop is
initialised before `evhost_open`, because the open's redelivery already calls `drvloop_deliver`.

`drvloop_deliver(context, delivery)` is the root's `evhost_outlet.deliver`, with the loop as `context`:

| Case | Result |
|---|---|
| NULL context or delivery, an uninitialised loop, `system` at or past `EV_MAX_SYSTEMS` | false (the host closes, `EVHOST_OUTLET`) |
| `head.seq` not above the last seq this loop delivered for the system | true, no driver called (a duplicate within one run, `again` or not) |
| no binding for (system, kind) | true: nobody takes it, the host stays open, and the seq counts as delivered |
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
  the last driver may block, and at most `turn->wait_ms`.
- `busy(self)`: true while it does work that must not overlap a new connection (J8).
- Its inlet: `drv_inlet {host, bytes, capacity}` filled by the driver, `bytes` at least its largest input.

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

The clock part schedules from the monotonic port: the first turn that reaches the tick step pushes one tick and
fixes the schedule there; after that every whole second of the monotonic clock is one due second for every tick
binding (D18: one `clock.tick` per second into each system that declares it, never an extra one after a writing
request, N5). The wall clock plays no part: with it unsynced the tick is still pushed and its step's `time_us` is
unknown (G10).

At each turn the loop first retries a held tick, then, for each binding in order, owes it its due seconds plus the
seconds it kept from earlier turns, and pushes one `clock_tick {missed 0}` per owed second while pushes succeed.
The first `FULL` holds that tick in the loop's inlet; the seconds still owed are added to the held tick's `missed`,
and while it is held every later due second of that binding is added there too ("a held tick is not followed by
another"). Every other binding then pushes nothing new and keeps its owed seconds in `missed[i]`, to push once the
inlet is free. So for every binding: the sum of `1 + missed` over its stored ticks, plus what is held or kept,
equals the seconds due since the first tick, until `missed` saturates at `UINT32_MAX` (136 years held).

| Clock steps between turns (inbox of 4, empty) | Ticks pushed |
|---|---|
| 0, or a fraction that crosses no second | none |
| 400 ms, ten times | one at each crossed second |
| 1 s, 2 s | 1, 2 |
| 4 s | 4 |
| 5 s | 4, and a fifth held with `missed` 0, pushed at the next turn |
| 10 s | 4, and a fifth held with `missed` 5 |
| backwards by 3 s | none until the clock passes the next due second again |
| low space for 5 s | the first `FULL` tick is held; it carries the seconds that pass until it goes in |

A monotonic reading above `INT64_MAX` counts as `INT64_MAX`.

A tick binding into a system that does not declare that kind as an input is a defect: its push is `NOT_INPUT` (or
`INVALID` for a kind of another layout), the inlet closes the host and the loop stops with `DRVLOOP_DRIVER`.

## Result codes

| Code | Meaning | Later turns |
|---|---|---|
| `DRVLOOP_OK` | drivers turned, ticks pushed, the host ran until `EVHOST_IDLE` | normal |
| `DRVLOOP_ARG` | NULL or uninitialised loop | `DRVLOOP_ARG` |
| `DRVLOOP_HOST` | the host was closed, or `evhost_run` returned a stop (`host_rc`: `EVHOST_OUTLET` for a refusing driver, `EVHOST_IO`, `EVHOST_NO_SPACE`, `EVHOST_REFUSALS`, ...) | `DRVLOOP_HOST`, nothing done |
| `DRVLOOP_DRIVER` | a tick push was a defect (`host_rc` `EVHOST_NOT_INPUT`, `EVHOST_INVALID` or `EVHOST_ARG`); the host is closed | `DRVLOOP_DRIVER`, nothing done |
| `DRVLOOP_LOW_SPACE` | `evhost_run` said `EVHOST_LOW_SPACE`: an alert, not a failure (D34) | normal; drivers see `low_space` |

A stopped loop is re-initialised with `drvloop_init` before the host is opened again.

## Capacities

| Capacity | Value | At the limit | One past |
|---|---|---|---|
| drivers | 8 | accepted | `drvloop_init` false |
| bindings | 128 | accepted | `drvloop_init` false |
| tick bindings | 16 | accepted | `drvloop_init` false |
| systems | `EV_MAX_SYSTEMS` (16) | system 15 accepted | binding refused at init; delivery refused (false) |
| a held tick's `missed` | `UINT32_MAX` | kept | stays `UINT32_MAX` |
| the tick inlet | 16 bytes | a tick is 8 | |

Functions: `turn(self, turn)` and the other port functions have at most two parameters; no function of the module
has more than four.

## Tests

`drvloop_init_test` (capacities and refusals), `drvloop_inlet_test` (push, hold, retry, defects),
`drvloop_deliver_test` (bindings, duplicates, refusals), `drvloop_again_test` (the flag after a crash with
`SIMFS_FAULT_DIE` and a reopen, at every crash point of a turn), `drvloop_turn_test` (order, wait, away, accept,
starts, the run until idle, stops, a byte-identical file from the same inputs), `drvloop_space_test`,
`drvloop_tick_test` and `drvloop_tick_limits_test` (the tick rule, backward steps, an unsynced wall clock, the
catalog check, saturation), and the fuzz target `drvloop_fuzz`. They run on the real host over `lib/sim/simfs`
with the fixture application of `tests/fixture_app.c`: `tock` declares `clock.tick` and has three outlets (one bound
to each fake driver, one to none), `calm` has two outlets and no tick, `echo` has only `clock.tick` and a smaller
inbox, to show one held tick blocking another binding.
