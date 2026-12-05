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
