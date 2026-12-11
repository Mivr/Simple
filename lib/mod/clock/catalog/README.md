# clock library catalog

The `clock` library catalog (`EV_SCOPE_LIBRARY`): the stored clock tick and the wake a module posts to ask for one
(`plan/wave5/perf-ticks.md` revision 4, section 2.1; rulings BI, BK1, BL7). It defines no kind numbers; a subsystem
catalog that lists the library gives its entries kinds. Both entries are external and consumed. The fixed parts are the
structs of `clock_catalog.h`. The library keeps the name `clock` and the wake the name `clock.wake`: the wiring check
(`lib/rt/evwire` finding 10, P726) recognises the wake by that name in the library named `clock`.

| Index | Entry | Fixed part | Record | Tail (most) |
|---|---|---|---|---|
| 0 | `clock.tick` | 16 bytes | 64 bytes | none |
| 1 | `clock.wake` | 8 bytes | 56 bytes | none |

A record is `48 + round8(fixed)` bytes (`lib/rt/rawfile/README.md`): the tick grew from 56 to 64 bytes when it gained
`asked_s` (12 bytes would round to 16 anyway).

## clock.tick

Pushed by the clock part of `lib/drv/loop` (an input of each system that declares it) until the clock driver
(`lib/drv/clock`, P721, P723) takes over; consumed by `mcpserve.reply`, `outcall.queue`, `signin.check` (limiter
window), `signin.fetch`, `declare.rows` and the port watchers. A tick pushed with the wall clock unsynced has a step
time `INT64_MIN`, and every module ignores it.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `missed` | u32 | seconds since the binding's previous tick, minus one |
| 4 | `at_s` | u32 | the second the tick was pushed (was the first reserved word) |
| 8 | `asked_s` | u32 | the due second it answers, `at_s` unless held; 0 when none was asked |
| 12 | `reserved` | u32 | zero |

Until the clock driver exists, the loop writes `{.missed, .reserved = 0}` (`drvloop_ticks.c`), so `at_s` and `asked_s`
are 0 in every tick: a dense tick answers no request. No module reads them yet.

## clock.wake

Posted by a module that needs time (`after_s` seconds from `from_s`; `from_s` 0 means the second of delivery, else the
`at_s` of the tick whose step posts it). Every catalog that lists `clock` appends it after its last entry, so no listed
kind moves (17 catalogs, each with `tests/<name>_wake_test.c`). No module emits or folds it yet, no outlet carries it
(P730, P731) and no driver takes it (P721).

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `after_s` | u32 | seconds to wait; the driver reads 0 as 1 |
| 4 | `from_s` | u32 | the second the wait counts from; 0 for the delivery second |

No ranges on either entry (BJ10: the driver saturates), so the lock holds no range line.

## Files

| File | What |
|---|---|
| `clock.lock` | the two hashes and the head |
| `tests/clock_lock_test.c` | the lock against the catalog, its lines and head |
| `tests/clock_rows_test.c` | rows against the structs, offsets and sizes, the order of the two entries |
| `tests/clock_payload_test.c` | sizes, any value of every plain field, the reserved word |
| `tests/listing_kit.c`, `.h` | test kit of the listing catalogs: `listing_kinds_moved` (every entry line of a lock taken before the wake keeps its kind, name and hash, the tick's hash excepted) and `listing_lock_stale` (the wake's kind names `clock_wake_entry`, the tick and wake lines and the head are in the lock, and `evcat_lock_check` passes) |
| `tests/listing_kit_test.c` | each finding of the kit on fixture catalogs |

## The wake a module posts (`clockwake.h`, target `:wake`, P751)

How a module asks the clock driver for its next tick (`plan/wave5/perf-ticks.md` revision 4, rules M2 to M9;
`plan/wave5/p751-wake-clock.md`, the frozen API). A module keeps one `uint32_t wake_s` in its state: the ask still
pending. Its catalog folds its own `clock.wake` with `clockwake_fold` and sets `wake_s` to 0 in its `clock.tick` fold
and its start fold. Its handlers compute a `clockwake_need` (the seconds until the handler would next act; 0 is none)
and post with one of the three `after_*` calls. `kind` is the subsystem's `<SUB>_CLOCK_WAKE`; every handler that posts
lists `{.kind = <SUB>_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry}`.

| Call | Rule | Posts |
|---|---|---|
| `clockwake_fold(wake_s, wake)` | M5 | the least nonzero of `wake_s` and `max(1, after_s)` |
| `clockwake_data(until_s, time_known)` | M6 | a data-time need: `min(until_s, 3,600)`, at least 1; 60 while the time is unknown |
| `clockwake_least(first, second)` | | the least nonzero need; its `data_time` follows it; on a tie, false wins |
| `clockwake_after_tick(out, kind, need, tick)` | M2 | `{need, from_s = tick->at_s}` when a need exists |
| `clockwake_after_step(out, kind, need, wake_s)` | M9 | when a need exists and `wake_s` is 0 or above it: `{1, 0}`, or `{need, 0}` for a data time |
| `clockwake_after_start(out, kind, need)` | M7 | `{need, 0}` when a need exists |

`clockwake_need_fn` and `clockwake_probe` (state selector, offset of `wake_s`, need through the view and the
step's `time_us`, `INT64_MIN` when unknown) are what each module exports as `<mod>_clock_probe` for `hostsim`'s whole-application check (perf-ticks.md 5.2). `wake_s` given to
`clockwake_after_step` is the value before the step; every need is computed on the state the step leaves.

Each `after_*` posts at most one wake and returns false only when the reserve is refused (nothing is posted then).
The kit's `need` hook (`lib/rt/evtest`, "The `need` hook") checks the same rules after every step of a module's tests.

### Tests

`clockwake_test`: the fold, the data time, the least need, each post rule and a refused reserve.

The wake helpers live in the catalog package because modules may depend on a library catalog
(`tools/evscopes.toml`, `module_may_use`) and a catalog has no glue of its own.
