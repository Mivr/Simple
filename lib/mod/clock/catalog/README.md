# clock library catalog

The `clock` library catalog (`EV_SCOPE_LIBRARY`): the stored clock tick the clock part of `lib/drv/loop` pushes
once a second into every system that declares it. It defines no kind numbers; a subsystem catalog that lists the
entry gives it a kind. The entry is external and consumed. The fixed part is the struct of `clock_catalog.h`.

The one entry of `plan/wave5/host.md` section 3.2 for `clock`.

| Index | Entry | Fixed part | Tail (most) |
|---|---|---|---|
| 0 | `clock.tick` | 8 bytes | none |

## clock.tick

Emitted by the clock part of `lib/drv/loop` (an input of each system that declares it); consumed by
`mcpserve.reply`, `outcall.queue`, `signin.check` (limiter window), `signin.fetch`, `declare.rows` and the port
watchers. Its time is the `time_us` of its head, so the payload has no time field. A tick pushed with the wall
clock unsynced has a step time `INT64_MIN`, and every module ignores it.

| Offset | Field | Type | Role |
|---|---|---|---|
| 0 | `missed` | u32 | ticks the clock coalesced while one was held |
| 4 | `reserved` | u32 | zero |

No tail. No ranges: `missed` is unbounded and `reserved` takes none, so the lock holds no range line.

## Files

`clock.lock` holds the hash; `tests/` has the lock test, the row tests and the payload tests.
