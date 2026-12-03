# money.sales_shared

The system-scope selector of Money that folds the sales facts of the `money` subsystem into the night table of the
old `sales` slice (`plan/wave5/port.md` section 2.1, 4.1, 4.5, D5, D36, D41, D49, D50 and the T642a row of section 11.4;
rulings T1, AD1, AE4, BF1; `decisions.md`, "Notes from T640a"). It is fold-only: no handler, no read, no slot, no
scratch. It replaces the state and the selectors of `systems/club/money/sales` (`sales_fold`, `sales_night`,
`sales_night_final`, `sales_nights_between`, `sales_taken_up_to`, `sales_frozen_up_to`, `sales_night_receipts`,
`sales_month_register`, and the helpers `sales_receipt`, `sales_open_receipts`, `sales_nights_full`,
`sales_night_hours`). The modules `sales`, `forecast` and `ledger` of `money`, the bank, the books and the money
views read it; the reactor of the old module (checks, `TOO_OLD`, `FULL`, the facts it emits) is the handler of T643a.

| Part | Content |
|---|---|
| module name | `money.sales_shared`; descriptor `money_sales_shared_module`; C prefix `money_sales_shared` (D50) |
| selector | `money.sales_shared` (`money_sales_shared_sales`, 819,232 bytes: 1,024 night records of 640 bytes, a ring of 4,096 kept receipts of 40 bytes, the mark, five counters), the one member of `money_sales_shared_state` |
| folds | `money.sales_receipt_set`, `money.sales_night_totals_set`, `money.sales_night_totals_dropped`, `money.sales_taken_up_to`, `money.sales_rejected` (catalog `systems/money/money/catalog`, all external) |
| reads | none |

The layout of every record is the old one byte for byte (`sales_night_t` 640, `sales_kept_t` 40, `sales_slice_t`
819,232), so the converter can fill the part from the old facts. The per-text pools of BF1 do not apply: the sales
state holds no text. `money.sales_night_figures` is not folded here: it is an output of `sales` (T643a), computed
from this part.

## Fold rules

| Fact | Effect | Counted in `n_rejected` and nothing else changed |
|---|---|---|
| `money.sales_receipt_set` | a void receipt first has its four amounts set to 0; the contribution of the kept record is withdrawn from its night, the new one is added to its night (created in order when missing), the night becomes source receipts (a totals night first forgets bar and door and gets `totals_dropped`), the record is kept with `complete_utc` (0 unless complete) in its ring slot (the slot of the receipt, else `kept_next`; an evicted record raises `frozen_up_to_night` to its night and keeps its contribution for ever) | `receipt` 0; `reg`, `status` or `kind` outside 1..3, 1..3, 1..2; a reserved byte not 0; a night outside 10,957..47,481; `complete_utc` below 0, or a complete receipt with `complete_utc` 0 or not in its night; an amount outside 0..10,000,000; a tip above the payments; a new night with 1,024 held |
| `money.sales_night_totals_set` | the night (created in order when missing) gets source totals with bar and door | `reserved` not 0; a night outside the range; bar or door outside 0..100,000,000; a night with source receipts; a new night with 1,024 held |
| `money.sales_night_totals_dropped` | a night with source totals gets source none, bar and door 0 and `totals_dropped` | nothing: any other night is left as it is, and this fact is never counted |
| `money.sales_taken_up_to` | the mark keeps the maximum | never |
| `money.sales_rejected` | `n_rejected`, and `refused` of its night when the reason is `TOO_OLD` (5) and the night is held | never (only the count) |

Complete door and bar receipts also fold the midnight split (`split[lane][part]`: the part is 1 when the local day of
`complete_utc` is after the night) and the hour (`hours[lane][hour]`: `(complete_utc - start of night) / 3600`, at most
23). Open, void and other-register receipts add nothing to either. Hour receipts saturate at 65,535 and never go below
0; hour cents are added modulo 2^32, so a withdrawal always undoes an addition.

Every counter saturates at `UINT32_MAX` and floors at 0 (T2). **Every sum of a stored 64-bit column saturates at
`INT64_MAX` or `INT64_MIN` instead of overflowing** (T1): a night record read from a stored or preset state may hold
anything, and the contribution of a receipt (at most 3 x 10,000,000 cents) is added with a checked addition. The
withdrawal of a kept record whose time, night or amounts lie outside the ranges (only a stored or preset state can
hold one) is computed with clamped time functions and a checked subtraction. A stored `n_nights` above 1,024 never
indexes past the array (the used count is the smaller of the two, and the table is "full" at 1,024 or more); a stored
`kept_next` is taken modulo 4,096.

A fact applied twice gives the same bytes as applied once; a replay of the facts into a zero part gives the same bytes
(`refold_gives_the_same_state`). The fold does not check `frozen_up_to_night`: whether a receipt is too old is the
decision of the handler (T643a), which emits `money.sales_rejected` for it.

A copy folds the fact of a refused step like any input (AE4): `a_refused_step_still_copies_the_fact`.

## Selectors

All take `const money_sales_shared_sales *` and treat NULL as an empty part. Pointers point into the part and are valid
until it is next folded.

| Function | Old | Returns |
|---|---|---|
| `money_sales_shared_night_of` | `sales_night` | the record of a night, NULL when none |
| `money_sales_shared_nights_between` | `sales_nights_between` | up to `capacity` records of the nights of a `money_sales_shared_range` (inclusive, ascending); the range is one argument because of the limit of four parameters |
| `money_sales_shared_night_final` | `sales_night_final` | true for a totals night, and for a valid night that the mark has passed (the mark reaches the start of the next night) |
| `money_sales_shared_nights_full` | `sales_nights_full` | true when `n_nights` is 1,024 or more (the old test was `== 1,024`, which the old fold never left) |
| `money_sales_shared_taken_up_to`, `_frozen_up_to` | `sales_taken_up_to`, `sales_frozen_up_to` | the mark, the night frozen by an eviction |
| `money_sales_shared_receipt` | `sales_receipt` | the kept record of a receipt id, NULL for 0 or none |
| `money_sales_shared_open_receipts` | `sales_open_receipts` | the lowest ids of kept open receipts, ascending, up to `capacity` |
| `money_sales_shared_night_receipts` | `sales_night_receipts` | the kept complete receipts of a night, ascending by (`complete_utc`, `receipt`), up to `capacity`; the whole night only while it is above `frozen_up_to` |
| `money_sales_shared_month_register` | `sales_month_register` | part 0 of the nights from the first day of the month, part 1 of the nights from the day before it to the day before its last (sums saturate), `nights` counting the records read; false and zero for NULL, a register other than door or bar, or a day that is not the first of a month of 2000 to 2099 |
| `money_sales_shared_night_hours` | `sales_night_hours` | the 24 buckets of one register of a night, all zero when the night has no record |

## Files

| File | Content |
|---|---|
| `money_sales_shared.h` | state types, constants, selector functions, `money_sales_shared_module` |
| `src/money_sales_shared_glue.h`, `.c` | the glue of runtime 5.2 (five fold thunks, tables, descriptor) |
| `src/money_sales_shared_fold.c` | the five folds |
| `src/money_sales_shared_check.c` | the checks of a receipt and of night totals |
| `src/money_sales_shared_find.c`, `money_sales_shared_part.h` | search by night and by receipt, the registers |
| `src/money_sales_shared_tally.c` | the contribution of a receipt, the split and the hours, checked sums |
| `src/money_sales_shared_select.c`, `money_sales_shared_month.c` | the selectors |
| `tests/money_sales_shared_bench.c`, `.h` | the bench (a test kit): Money's `money` subsystem with the catalog, a test-only refuser and this module |
| `tests/money_sales_shared_module_test.c` | the descriptor, the layout |
| `tests/money_sales_shared_fold_test.c` | the old `sales_fold` cases, one test per entry |
| `tests/money_sales_shared_refused_test.c` | `a_refused_step_still_copies_the_fact` for each of the five facts |
| `tests/money_sales_shared_select_test.c` | the old `sales_select` cases |
| `tests/money_sales_shared_capacity_test.c` | the old `sales_capacity` cases as facts: 1,024 nights, the ring of 4,096, eviction and freezing |
| `tests/money_sales_shared_receipts_test.c` | the old `sales_receipts` cases (the list of a night, the kept time) |
| `tests/money_sales_shared_split_test.c` | the old `sales_split` cases (split, hours, month) |
| `tests/money_sales_shared_replay_test.c` | the old `sales_replay` cases: the logged facts of an old log, byte by byte |
| `tests/money_sales_shared_range_test.c` | every range of a fact, a full state, a stored count past the array |
| `tests/money_sales_shared_stored_test.c` | sums of stored columns past the limit (both signs), counters, stored kept records with extreme values |
| `tests/money_sales_shared_model.c`, `.h` | the model of the fuzz: plain C, written from the old behaviour, which derives each night from scratch from the last state of each receipt (no withdraw and add) |
| `tests/money_sales_shared_fuzz.c` | up to 64 stored facts with extreme values against the model, on a preset part; 15 of 16 inputs call the folds directly, one in 16 goes through the kit and then refolds |

## Old cases not ported here

`sales_react`, `sales_sources`, `sales_machine`, `sales_property`, `sales_rx` and `sales_window` drive the old reactor
(checks in order, `TOO_OLD`, `FULL`, the marks of 600 s, the facts it emits); they belong to `sales` (T643a), as does
`sales_layout` to the catalog's tests. Three cases of ported files drive the reactor too and are not here:
`a_change_of_time_alone_is_nothing` (receipts), `a_delivery_changing_only_the_time_keeps_the_stored_part` (split) and
`other_types_wrong_versions_and_null_change_nothing` (the runtime has no versions and no NULL arguments; the test
`kinds_the_module_does_not_fold_change_nothing` replaces it). The checks of `sales_capacity` that read a refusal
(`FULL`, `TOO_OLD`) assert here what the fold does with the same facts: it counts them in `n_rejected`.

## Checks run

- Tests: 100 in 10 test targets, release and sanitizers. Fuzz `money_sales_shared_fuzz`, `-seed=1 -runs=200000`:
  163 s, clean (run locally from the built binary).
- Mutation check, 21 mutants of the guards (night range, tip against payments, the night of a complete receipt, the
  1,024 limits, totals on a receipts night, the freeze, the ring slot, the withdrawal, the saturation, the counter floor,
  the hour clamp, the part after midnight, the `TOO_OLD` count, the mark, `totals_dropped`, the sign of a refund,
  `night_final`, the month, the binary search, the forgetting of totals): each fails at least one directed test; 16 also
  fail the fuzz. The five the fuzz does not catch are the saturation value of a column (9), the floor of a counter (10),
  the hour clamp (11, which needs the 25-hour night), `night_final` (17) and the month (18, a selector: the fuzz compares
  the state only); the directed tests `a_sale_on_a_stored_column_past_the_limit_is_saturated`,
  `counters_at_their_limits_saturate_and_floor`, `hours_clamp_at_the_last_bucket_on_the_long_night`,
  `night_is_final_from_the_end_of_the_night` and `a_month_takes_the_part_after_midnight_of_the_night_before_it` kill them.
