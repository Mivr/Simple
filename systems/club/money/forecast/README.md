# forecast: expected income per night

The `money` subsystem's forecast state: one record per night with the expected income and, optionally, a low and a
high end and the expected bar and door parts. Records come from `clubd import` and from the `set_night_forecast`
tool. Pure: no allocation, no globals, no recursion, no I/O. The reactor fills `rx_emit_t` itself, as `rx_emit`
would, so the module depends on `lib/rt/ev`, `lib/rt/rxwire` and `systems/club/base/kit` only.

## Limits

- `forecast_slice_t` is slice `FORECAST_SLICE` (`CLUB_SLICE_MONEY + 1` = 17), 57,352 bytes: `FORECAST_NIGHTS_CAP`
  = 1,024 records ascending by night, then `n_nights` and `n_rejected`. A zeroed slice is the empty table; slots past
  `n_nights` stay zero, so the slice is a pure function of the facts folded into it.
- Nights are days since 1970-01-01 from `FORECAST_NIGHT_MIN` (10957, 2000-01-01) to `FORECAST_NIGHT_MAX` (47481,
  2099-12-31). Amounts are euro cents from 0 to `FORECAST_MAX_CENTS` (100,000,000).
- Lookup is a binary search; a set or clear moves at most the whole table once.

## Event types

Version 1 and rank 0 for every row. Commands are `EV_EPHEMERAL`, facts `EV_DURABLE`.

| id     | name                | payload               | bytes |
|--------|---------------------|-----------------------|-------|
| 0x0510 | `forecast.put`      | `forecast_t`          | 56    |
| 0x0511 | `forecast.drop`     | `forecast_night_id_t` | 8     |
| 0x0550 | `forecast.set`      | `forecast_t`          | 56    |
| 0x0551 | `forecast.cleared`  | `forecast_night_id_t` | 8     |
| 0x0552 | `forecast.rejected` | `forecast_rejected_t` | 8     |

## Payload layouts (little-endian, no implicit padding)

| `forecast_t` (56) | offset | | `forecast_night_id_t` (8) | offset | | `forecast_rejected_t` (8) | offset |
|---|---|---|---|---|---|---|---|
| `night` i32 | 0 | | `night` i32 | 0 | | `night` i32 | 0 |
| `has` u8 (1 low, 2 high, 4 bar, 8 door) | 4 | | `reserved` u32 (zero) | 4 | | `command` u16 (refused type id) | 4 |
| `source` u8 (1 import, 2 hand) | 5 | | | | | `reason` u8 | 6 |
| `reserved[2]` (zero) | 6 | | | | | `reserved` u8 (zero) | 7 |
| `made_utc` i64 | 8 | | | | | | |
| `low_cents` i64 | 16 | | | | | | |
| `expected_cents` i64 | 24 | | | | | | |
| `high_cents` i64 | 32 | | | | | | |
| `bar_cents` i64 | 40 | | | | | | |
| `door_cents` i64 | 48 | | | | | | |

## Reactor rules

Each command yields at most one fact, copying `corr` and `mono_ms` from the command. A command whose type row or
version does not match, a fact, any other type and NULL arguments yield nothing. With no room in the emit buffer the
reactor sets the overflow mark (`n = cap + 1`).

`forecast.put` checks, in this order; the first failure emits `forecast.rejected` with the command's night:

| reason | rule |
|---|---|
| `BAD_FIELD` (1) | `has` only bits 1, 2, 4, 8; `source` 1 or 2; `reserved` zero; `made_utc > 0` |
| `BAD_NIGHT` (2) | night in 10957..47481 |
| `BAD_AMOUNT` (3) | every amount in 0..100,000,000; a non-zero part has its `has` bit; low <= expected when low is given; high >= expected when high is given; bar + door <= expected |
| `OLDER` (4) | the stored record of the night has a later `made_utc` |
| `FULL` (5) | a new night while 1,024 nights are stored |

Then a put equal to the stored record in every field but `made_utc` (night, `has`, `source`, reserved bytes and
every amount) yields nothing, and the stored record keeps its `made_utc`; otherwise `forecast.set`. The same figures
from the other source are a change. An equal `made_utc` with other
values replaces (a corrected re-import). A hand edit carries the call time, so an old import cannot undo it.

`forecast.drop`: `BAD_FIELD` when `reserved` is not zero, then `BAD_NIGHT`; a night without forecast yields nothing;
otherwise `forecast.cleared`.

## Fold rules

- `set` replaces the record of its night or inserts it in night order. With no room the fact is counted in
  `n_rejected` and not stored; the reactor's `FULL` check makes this unreachable in normal operation.
- `cleared` removes the night, shifts the later nights down and zeroes the freed slot; an unknown night changes
  nothing.
- `rejected` increments `n_rejected`, saturating.
- `set` and `cleared` are idempotent; `n_rejected` counts each fact it is given.

## Selectors

- `forecast_night(s, night)`: the stored record or NULL (also for a NULL slice). The pointer is valid until the
  slice is next folded.
- `forecast_full(s)`: 1,024 nights are stored; false for NULL.

## Wiring

`forecast_module`: fold `forecast_fold` on `FORECAST_SLICE` consuming the three facts; reactor `forecast_react`,
rank `CLUB_RANK_DOMAIN`, consuming the two commands, reading `FORECAST_SLICE`, emitting the three facts, `max_emit`
1.
