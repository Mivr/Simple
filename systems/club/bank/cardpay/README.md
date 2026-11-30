# cardpay: the mirror of Viva card sales, compared night by night with the fiscal receipts

The first state module of the `bank` subsystem. It turns `cardpay.*` commands from the Viva adapter into facts,
folds the facts into one slice that holds every night's card totals and a window of the most recent sales, and
compares one night with the card payments of the fiscal receipts kept by `systems/club/money/sales`. Pure: no
allocation, no globals, no recursion, no I/O, no clock. The contract is `plan/wave3/bank.md` section 4 on top of
`plan/wave3.md` and `plan/wave2.md` sections 3 and 9.

Words: a **night** is `eutime_night(utc, CLUB_UTC_OFFSET_S)`, noon to noon local time, valid from 10957
(2000-01-01) to 47481 (2099-12-31). A **counted** sale has status finished and Viva transaction type 5
(`cardpay_counted`). A **till** sale carries `CARDPAY_FLAG_TILL`. Viva's amount already contains the tip. **Viva
card money** of a night is the sum of its counted till sales; **fiscal card money** is `sales_night()->card_cents`.

## Event types

Version 1, rank 0. Commands `EV_EPHEMERAL`, facts `EV_DURABLE`.

| id | name | payload | bytes |
|---|---|---|---|
| 0x0C00 | `cardpay.put_sale` | `cardpay_sale_t` | 48 |
| 0x0C01 | `cardpay.put_taken_up_to` | `cardpay_taken_up_to_t` | 8 |
| 0x0C40 | `cardpay.sale_set` | `cardpay_sale_t` | 48 |
| 0x0C41 | `cardpay.taken_up_to` | `cardpay_taken_up_to_t` | 8 |
| 0x0C42 | `cardpay.rejected` | `cardpay_rejected_t` | 24 |

Little-endian, no implicit padding, pinned in `cardpay.h` and `tests/cardpay_layout_test.c`:

- `cardpay_sale_t`: `sale_id[16]` at 0 (Viva's `TransactionId`, not all zero), `ins_utc` i64 at 16, `night` i32 at
  24, `amount_cents` 28 (signed), `tip_cents` 32, `commission_cents` 36, `terminal` u32 40, `status` 44 (1..7),
  `type` 45, `flags` 46 (`TILL` 1, `HAS_PARENT` 2), `reserved` 47 (zero).
- `cardpay_taken_up_to_t`: `up_to_utc` i64 at 0.
- `cardpay_rejected_t`: `sale[16]` at 0 (zero for a mark), `night` 16 (as received, 0 for a mark), `command` u16
  20, `reason` 22, `reserved` 23.

## Reactor `cardpay_react` (at most one fact)

Every fact copies `corr` and `mono_ms` of its command. A command whose row or version does not match, a fact, and
NULL arguments produce nothing. The first failing check emits one `cardpay.rejected`.

| command | check, in order | reason |
|---|---|---|
| `put_sale` | id all zero; status outside 1..7; a flag other than `TILL`, `HAS_PARENT`; reserved not 0 | `BAD_FIELD` 1 |
| `put_sale` | night outside 10957..47481; `ins_utc <= 0`; night not `eutime_night(ins_utc)` | `BAD_NIGHT` 2 |
| `put_sale` | `|amount|` above 10,000,000; tip below 0 or above `|amount|`; commission below 0 or above 10,000,000 | `BAD_AMOUNT` 3 |
| `put_sale` | not kept and its night at or before `frozen_up_to_night` | `TOO_OLD` 5 |
| `put_sale` | a new night while 2,048 nights are held | `FULL` 6 |
| `put_taken_up_to` | `up_to_utc <= 0` or at or after the start of night 47482 | `BAD_TIME` 4 |

Then a kept sale byte-equal to the command produces nothing, otherwise `cardpay.sale_set` with the payload as
received. A mark produces nothing when it is not later than the stored one, or less than 600 s later within the
same night; otherwise `cardpay.taken_up_to`.

## Fold `cardpay_fold`

- `sale_set` withdraws the kept record's contribution from its night, adds the new one to its night (created in
  ascending order), stores the record and raises `newest_utc` to `ins_utc`. A counted till sale adds 1 to `sales`
  and its amount, tip and commission; a counted sale without `TILL` adds 1 to `other_sales`, its amount to
  `other_cents` and its commission; any other sale adds 1 to `not_counted` and its amount to `not_counted_cents`.
  Counters saturate.
- `taken_up_to` keeps the maximum. `rejected` counts `n_rejected`; a `TOO_OLD` one also counts `refused` on its
  night when that night is held.
- A fact the reactor cannot emit (a malformed sale or mark, a sale of a new night in a full table) only counts
  `n_rejected`. Other types, wrong versions and NULL change nothing. Every state fact applied twice equals once; a
  replay of the facts into a zero slice gives the same bytes.

## Kept window

`CARDPAY_KEPT_CAP` = 8,192 sales are kept by first sight in a ring; an all-zero id marks a free slot. A new sale
takes slot `kept_next`; a sale already there is evicted, keeps its contribution for ever and raises
`frozen_up_to_night` to its night. An update of a kept sale stays in its slot. A sale that is not kept and whose
night is at or before `frozen_up_to_night` could be a correction of an evicted sale, so it is refused `TOO_OLD`
and counted in that night's `refused`; the totals stay exact for every accepted delivery.

## Slice `CARDPAY_SLICE` (`CLUB_SLICE_BANK + 0`), 524,328 bytes

| field | offset | |
|---|---|---|
| `nights[2048]` of `cardpay_night_t` (64 bytes) | 0 | ascending by night, first `n_nights` used |
| `kept[8192]` of `cardpay_sale_t` (48 bytes) | 131,072 | ring |
| `taken_up_to_utc`, `newest_utc` i64 | 524,288 | |
| `n_nights`, `n_kept`, `kept_next`, `frozen_up_to_night`, `n_rejected`, `reserved` | 524,304 | |

A zero slice is the empty state. Selectors return pointers into the slice, valid until it is next folded.

## Selectors

| function | returns | bad input |
|---|---|---|
| `cardpay_counted(sale)` | finished and type 5 | NULL: false |
| `cardpay_status_name(status)` | `finished`, `error`, `pending`, `refunded`, `cancelled`, `disputed`, `other` | else empty |
| `cardpay_night(cp, night)` | the night's record | NULL or absent: NULL |
| `cardpay_nights_between(cp, from, to, out, cap)` | held nights from..to, ascending | NULL, cap 0, from > to: 0 |
| `cardpay_night_final(cp, night)` | the mark reached the start of night + 1 | NULL, out of range: false |
| `cardpay_nights_full(cp)` | 2,048 nights held | NULL: false |
| `cardpay_taken_up_to`, `cardpay_newest_utc`, `cardpay_frozen_up_to` | the stored values | NULL: 0 |
| `cardpay_sale(cp, id)` | the kept sale | NULL, zero id, not kept: NULL |
| `cardpay_night_sales(cp, night, out, cap)` | kept sales of the night by (`ins_utc`, id bytes), the earliest `cap` | NULL, cap 0: 0 |
| `cardpay_match_night(cp, sales, night, out)` | below | NULL `cp` or `out`, night out of range: false |
| `cardpay_gap(cp, sales, night, gap)` | both sides final, a record on one side, difference above 100 cents | NULL: false |

## One night compared: `cardpay_match_night`

`out` is zeroed (also when the answer is false), then:

1. `viva_final`, `fiscal_final`: `cardpay_night_final`, `sales_night_final`. `viva_whole`, `fiscal_whole`: the night
   is after `cardpay_frozen_up_to`, after `sales_frozen_up_to` (no sale or receipt of it has left its window).
2. Totals from the night records (0 without one): `viva_cents`, `viva_tip_cents`, `viva_other_cents`,
   `not_counted`, `not_counted_cents`; `fiscal_card_cents`, `fiscal_tip_cents`; `difference_cents` = Viva minus fiscal.
3. Only when both sides are whole: `viva[]` holds the counted till sales of the night in `cardpay_night_sales`
   order, `fiscal[]` the complete receipts of kind sale with `card_cents > 0` in `sales_night_receipts` order; at
   most 1,024 each, `viva_sales` and `fiscal_receipts` say how many. `truncated` is 1 when the night has more than
   1,024 counted till sales, or more than 1,024 complete receipts (sales and refunds, because `sales_night_receipts`
   lists those before the filter).
4. Round 1: each unpaired sale in order takes the unpaired receipt with `card_cents == amount_cents` nearest in time
   within 600 s (a tie: the lower index). Round 2: the same within 3,600 s. `viva_pair[i]` and `fiscal_pair[j]` hold
   the partner's index + 1, 0 when unpaired; `matched_near`, `matched_far` count the pairs of each round.
5. `viva_left`, `viva_left_cents`, `fiscal_left`, `fiscal_left_cents`: the unpaired ones and their sums.

NULL `sales` means no receipts: no fiscal totals, no receipts to pair, `fiscal_final` 0. A refund receipt, a cash
receipt and a sale that is not counted or not from a till take no part in pairing; all appear in the totals. A
receipt paid by two card payments leaves both payments and the receipt unpaired.

`cardpay_gap` writes the difference into `*gap` whenever both sides are final and one side has a record, and 0
otherwise; it answers true only when that difference is above `CARDPAY_GAP_MIN_CENTS`.

## Cost

A command or fact costs one scan of the 8,192 kept slots and a binary search of the nights; inserting a night
moves at most 2,047 records. Matching a night costs one scan of the kept slots and of the sales window, and at most
1,024 x 1,024 comparisons per round.

## Layout

- `cardpay.h`: the public contract.
- `src/cardpay_types.c`: the type table and `cardpay_module`; `src/cardpay_check.c`: field checks;
  `src/cardpay_find.c`: night and kept lookups, the ordered listing; `src/cardpay_tally.c`: contributions;
  `src/cardpay_fold.c`, `src/cardpay_react.c`, `src/cardpay_select.c`, `src/cardpay_match.c`.
- `tests/`: `cpfx` (fixtures) and `cpmodel` (an invented-sale generator and an independent model of a night's
  totals) are shared. `cardpay_property_test` delivers shuffled sequences with repeats and changes and compares
  every night with the totals of each sale's last state; `cardpay_window_test` runs past the kept window with
  corrections of evicted sales and replays the facts; `cardpay_match_test` covers ruling 2 and the gap;
  `cardpay_hub_test` runs `cardpay_module` with `sales_module` through `hub` and replays the logged facts.
