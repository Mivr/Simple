# sales: income per night from POS receipts or imported night totals

The state module of the `money` subsystem. It turns `sales.*` commands into facts and folds the facts into one
slice that holds every night's income and a window of the most recent receipts. Pure: no allocation, no globals,
no recursion, no I/O, no clock. The contract is `plan/wave2/money.md` section 3 and `plan/wave2.md` sections 3
and 11.

Words: a **night** is `eutime_night(utc, CLUB_UTC_OFFSET_S)`, valid from 10957 (2000-01-01) to 47481
(2099-12-31). Amounts are euro cents including VAT. **Payments** are cash + card + other and include the tip;
**income** is payments minus tip. A refund counts with sign -1.

## Event types

Version 1 and rank 0 for every row. Commands are `EV_EPHEMERAL`, facts `EV_DURABLE`.

| id | name | payload | bytes |
|---|---|---|---|
| 0x0500 | `sales.put_receipt` | `sales_receipt_t` | 40 |
| 0x0501 | `sales.put_night_totals` | `sales_night_totals_t` | 24 |
| 0x0502 | `sales.put_taken_up_to` | `sales_taken_up_to_t` | 8 |
| 0x0540 | `sales.receipt_set` | `sales_receipt_t` | 40 |
| 0x0541 | `sales.night_totals_set` | `sales_night_totals_t` | 24 |
| 0x0542 | `sales.night_totals_dropped` | `sales_night_totals_t` | 24 |
| 0x0543 | `sales.taken_up_to` | `sales_taken_up_to_t` | 8 |
| 0x0544 | `sales.rejected` | `sales_rejected_t` | 16 |

Payload layouts are little-endian without implicit padding and are pinned in `sales.h` and in
`tests/sales_layout_test.c`:

- `sales_receipt_t`: `receipt` u32 at 0 (not 0), `night` i32 at 4, `complete_utc` i64 at 8, `cash_cents`,
  `card_cents`, `other_cents`, `tip_cents` i32 at 16, 20, 24, 28, `reg` at 32 (1 door, 2 bar, 3 other),
  `status` at 33 (1 open, 2 complete, 3 void), `kind` at 34 (1 sale, 2 refund), `reserved[5]` at 35 (zero).
- `sales_night_totals_t`: `night` i32 at 0, `reserved` u32 at 4 (zero), `bar_cents` i64 at 8, `door_cents` i64 at 16.
- `sales_taken_up_to_t`: `up_to_utc` i64 at 0.
- `sales_rejected_t`: `receipt` u32 at 0, `night` i32 at 4, `command` u16 at 8, `reason` u8 at 10, `reserved[5]`.

## Reactor `sales_react`

Every fact copies `corr` and `mono_ms` of its command. A command whose row or version does not match, a fact, and
NULL arguments produce nothing. Checks run in this order; the first failure emits one `sales.rejected` with the
receipt id (0 without one), the night as received (0 for a mark), the command's type id and the reason.

| command | check | reason |
|---|---|---|
| `put_receipt` | void amounts are set to 0 first | - |
| `put_receipt` | receipt 0, `reg`, `status` or `kind` out of range, a reserved byte not zero | `BAD_FIELD` 1 |
| `put_receipt` | night out of range; `complete_utc < 0`; complete with `complete_utc == 0` or in another night | `BAD_NIGHT` 2 |
| `put_receipt` | an amount < 0 or > 10,000,000; tip above payments | `BAD_AMOUNT` 3 |
| `put_receipt` | not kept and night <= `frozen_up_to_night` | `TOO_OLD` 5 |
| `put_receipt` | a new night while 1,024 nights are held | `FULL` 7 |
| `put_night_totals` | reserved not zero / night out of range / bar or door < 0 or > 100,000,000 | 1 / 2 / 3 |
| `put_night_totals` | the night has source receipts | `HAS_RECEIPTS` 6 |
| `put_night_totals` | a new night while 1,024 nights are held | `FULL` 7 |
| `put_taken_up_to` | `up_to_utc <= 0` or `>=` the start of night 47482 | `BAD_TIME` 4 |

Then: a receipt that is kept with the same night, register, status, kind and amounts produces nothing (a change
of `complete_utc` alone is nothing); otherwise a night with source totals first gets `night_totals_dropped`
(carrying the dropped bar and door) and then `receipt_set` with the normalised payload. Totals equal to the stored
totals produce nothing, else `night_totals_set`. A mark produces nothing when it is not later than the stored one
or is less than `SALES_TAKEN_STEP_S` (600 s) later within the same night; else `taken_up_to`. At most 2 facts.

## Fold `sales_fold`

- `receipt_set` withdraws the kept record's contribution from its night, adds the new record's contribution to
  the new night (created in order when missing; a totals night loses its bar and door and gets `totals_dropped`),
  marks the night as source receipts and stores the record with `complete_utc` (0 for open and void). Contributions: complete counts `receipts` or
  `refunds`, adds `sign * income` to its register column and `sign *` each payment and the tip; open counts `open`
  and adds `sign * payments` to `open_cents`; void counts `voided`.
- `night_totals_set` sets source totals with bar and door; `night_totals_dropped` clears a totals night to source
  none with `totals_dropped`; `taken_up_to` keeps the maximum; `rejected` counts `n_rejected`, and a `TOO_OLD` one
  also counts `refused` on its night when that night is held. Counters saturate.
- A fact the reactor cannot emit (a receipt or totals for a new night in a full table, totals on a receipts night,
  a malformed receipt or totals payload) only counts `n_rejected`. Other types, wrong versions and NULL change
  nothing. Every state fact applied twice equals once; a replay of the facts into a zero slice gives the same bytes.

## Split at midnight and hours (wave 4, `plan/wave4/close.md` section 3)

Every night record also folds its complete receipts of register door or bar (`complete_utc > 0`) twice more, with
the same withdraw-and-add as the night totals, so the result covers the whole history, not only the kept window:

- `split[register][part]` (`SALES_SPLIT_DOOR` 0, `SALES_SPLIT_BAR` 1; `SALES_PART_START_DAY` 0,
  `SALES_PART_AFTER_MIDNIGHT` 1 when `eutime_local_day(complete_utc) > night`): `cash_cents`, `card_cents`,
  `other_cents`, `tip_cents` signed as the night's own (a refund subtracts), and `refund_cents`, the refund
  receipts' payments (cash + card + other, tip included) added positive.
- `hours[register][hour]`, hour `(complete_utc - eutime_night_start_utc(night)) / 3600` clamped to 0..23 (hour 0 is
  12:00-13:00 local; the 25-hour night puts its last two hours in 23): `receipts` counts complete sales (not
  refunds), saturating at 65,535 and never below 0; `cents` adds `sign * income`, so for each register the 24
  buckets add up to the night's `door_cents` or `bar_cents`. `cents` is added modulo 2^32, so a withdrawal always
  undoes its addition.

Open, void and other-register receipts and imported totals add nothing here. The reactor is unchanged: a delivery
that changes only `complete_utc` produces no fact, so the stored part and hour stay those of the logged time.

`sales_month_register(s, reg, month_first, out)` adds part 0 of the nights from the month's first day to its last
and part 1 of the nights from the day before the month to the day before its last; `nights` counts the night records
read over the days from the day before the month to its last day. It zeroes `out` and returns false for NULL, a
register other than door or bar, or a day that is not the first of a month from 2000-01 to 2099-12.
`sales_night_hours(s, night, reg, out)` copies the 24 buckets of one register, all zero when the night has no
record; it zeroes `out` and returns false for NULL, a register other than door or bar, or a night out of range.

The fact payloads did not change: replaying a log written before this change fills both for every night it holds
(`tests/sales_replay_test.c` replays such a log byte by byte and checks the old night fields and the new ones).

## Kept window

`SALES_KEPT_CAP` = 4,096 receipts are kept by first sight in a ring. A new receipt takes slot `kept_next`; a
receipt already there is evicted, keeps its last contribution for ever (an open one stays open) and raises
`frozen_up_to_night` to its night; an update of a kept receipt stays in its slot. A delivery for a receipt that
is not kept and whose night is at or before `frozen_up_to_night` could be a correction of an evicted receipt, so
it is refused `TOO_OLD` and counted in that night's `refused`; the totals stay exact for every accepted delivery.

## Slice `SALES_SLICE` (`CLUB_SLICE_MONEY + 0`), 819,232 bytes

| field | offset | |
|---|---|---|
| `nights[1024]` of `sales_night_t` (640 bytes) | 0 | ascending by night, first `n_nights` used |
| `kept[4096]` of `sales_kept_t` (40 bytes) | 655,360 | ring; `receipt == 0` is a free slot |
| `taken_up_to_utc` i64 | 819,200 | 0: never |
| `n_nights`, `n_kept`, `kept_next`, `frozen_up_to_night`, `n_rejected`, `reserved` | 819,208 | |

`sales_night_t`: the totals at 0 to 95 (unchanged), `split[2][2]` of `sales_split_t` (40 bytes: five i64) at 96,
`hours[2][24]` of `sales_hour_t` (8 bytes: `receipts` u16, `reserved` u16, `cents` i32) at 256.

`sales_kept_t` is laid out like `sales_receipt_t`: `receipt` 0, `night` 4, `complete_utc` 8, the four amounts at
16, 20, 24, 28, `reg` 32, `status` 33, `kind` 34, `reserved[5]` 35. The slice is rebuilt by replay; no fact
payload changed when `complete_utc` was added to it.

For source receipts `bar + door + other_reg == cash + card + other_pay - tip` holds on every night. A zero slice is
the empty state. Selectors return pointers into the slice, valid until it is next folded.

`sales_night_receipts` writes at most `cap` kept receipts of one night with status complete (sales and refunds),
ascending by (`complete_utc`, `receipt`), and returns how many; NULL `s` or `out`, `cap` 0 or a night out of range
give 0. The list is the whole night only while `night > sales_frozen_up_to(s)`.

## Cost

A command or fact costs one scan of the 4,096 kept slots and a binary search of the nights; inserting a night
moves at most 1,023 records. A full replay of a year (about 50,000 facts) needs no copies with
`RX_VERSIONS_BY_CALL`.

## Layout

- `sales.h`: the public contract.
- `src/sales_types.c`: the type table and `sales_module`; `src/sales_check.c`: field checks and normalisation;
  `src/sales_find.c`: night and kept lookups; `src/sales_tally.c`: contributions; `src/sales_split.c`: the
  midnight split and hour contributions; `src/sales_fold.c`, `src/sales_react.c`, `src/sales_select.c`,
  `src/sales_month.c` (`sales_month_register`, `sales_night_hours`).
- `tests/`: `salesfx.c` (fixtures) and `salesmodel.c` (an invented-receipt generator and an independent model of
  night totals) are shared. `sales_property_test` delivers long shuffled sequences with repeats and changes and
  compares every night with the totals of each receipt's last state; `sales_window_test` runs past the kept window
  with corrections of evicted receipts; `sales_rx_test` runs `sales_module` through `lib/rt/rx` with
  `RX_VERSIONS_BY_CALL`, including a replay of the log; `sales_receipts_test` covers `complete_utc` in the kept
  record, `sales_night_receipts` and the fold of a receipt fact encoded byte by byte in the logged layout.
  `sales_split_test` covers the split, the hours and both selectors; the model in `salesmodel.c` also predicts the
  split and hours, which `sales_property_test` and `sales_window_test` compare byte for byte.
