# bank.cardpay

The domain module of the `bank` subsystem of the `money` system that mirrors the Viva card sales and compares one night
of them with the card payments of the fiscal receipts (`plan/wave5/port.md` sections 4.1, 4.2, 4.5 (bank row) and the T645a
row of section 11.4; D11, D22, D33, D41, D49, D50; rulings T1, AD1, AE1, AE4; `decisions.md`, "Notes from T642c"). It
replaces the reactor and the two compare functions of the old module `systems/club/bank/cardpay`. The old fold and
selectors are the shared module `money.bank` (T642c), which this module reads.

| Part | Content |
|---|---|
| module name | `bank.cardpay`; descriptor `cardpay_module` (`src/cardpay_glue.c`) |
| handles | `bank.cardpay_put_sale`, `bank.cardpay_put_taken_up_to` (Outside's mirror inputs, D22) |
| emits | `bank.cardpay_sale_set`, `bank.cardpay_taken_up_to`, `bank.cardpay_rejected` (at most one record per input) |
| reads | `money.bank` (`money_bank_bank`, the system-scope selector that folds the three facts) |
| state | none: no selector, no scratch, no tick, no conversation, no forward |
| public functions | `cardpay_match_night`, `cardpay_gap`, over `money.bank` and `money.sales_shared` |

The module is pure: no writable data, no I/O, no allocation, no recursion. Every input is answered in its own step
(shape A): a step refused elsewhere drops the fact, `money.bank` stays as it was, and Outside's own conversation
(D40, its range of `seq`s) pulls the window again. Facts carry the input's head time (D11); the sale's `ins_utc` and the
mark's `up_to_utc` are data from Viva and kept as given. No decision reads the step's time.

## Rules, in the order of the old reactor

A refusal is one `bank.cardpay_rejected`: `sale` the received id (zero for a mark), `night` as received (0 for a mark),
`command` the ordinal of the old command (1 put_sale, 2 put_taken_up_to, as the catalog has it), `reason`.

| Input | Checks in order, the first failure is the reason | Fact |
|---|---|---|
| `put_sale` | `BAD_FIELD` 1: a zero id, a status outside 1..7, a flag but `TILL` and `HAS_PARENT`, the reserved byte; `BAD_NIGHT` 2: a night outside 10,957..47,481, `ins_utc <= 0`, `ins_utc` not in the night (noon to noon, `eutime_night` at UTC+2 with summer time); `BAD_AMOUNT` 3: `abs(amount)` above 10,000,000, a tip below 0 or above `abs(amount)`, a commission outside 0..10,000,000; `TOO_OLD` 5: not kept and its night at or before `frozen_up_to_night`; `FULL` 6: a new night while 2,048 are held | nothing when the kept sale is byte-equal to the input, else `cardpay_sale_set` with the payload as received |
| `put_taken_up_to` | `BAD_TIME` 4: `up_to_utc <= 0` or at or after the start of night 47,482 | nothing when not later than the stored mark, or less than 600 s later within the same night; else `cardpay_taken_up_to` |

The reserved byte of an input is refused by the layout check before the handler runs; the handler still answers
`BAD_FIELD` for it, tested by calling it directly (`tests/cardpay_direct.c`).

## One night compared: `cardpay_match_night(bank, sales, night, match)`

`match` (`cardpay_match`, 20,592 bytes, the old `cardpay_match_t` with the new pointer types) is zeroed, also when the
answer is false (NULL `bank` or `match`, a night out of range). Then, as the old function:

1. `viva_final`: the mark reached the start of night + 1; `fiscal_final`: `money_sales_shared_night_final`;
   `viva_whole`, `fiscal_whole`: the night is after each side's `frozen_up_to_night`.
2. Totals of the two night records (0 without one); `difference_cents` = Viva minus fiscal card money.
3. Only when both sides are whole: `viva[]` the counted till sales of the night in (`ins_utc`, id) order
   (`money_bank_till_sales`), `fiscal[]` the complete sale receipts with `card_cents > 0` in (`complete_utc`, receipt)
   order; at most 1,024 each; `truncated` when the night has more than 1,024 counted till sales or its receipts and
   refunds pass the receipts listed.
4. Round 1: each unpaired sale in order takes the unpaired receipt of equal amount nearest in time within 600 s (a
   tie: the lower index); round 2 the same within 3,600 s. `viva_pair[i]`, `fiscal_pair[j]` hold the partner's index +
   1; `matched_near`, `matched_far` count each round.
5. The unpaired ones and their sums.

A NULL `sales` means no receipts. `cardpay_gap(bank, sales, night, gap)` writes the difference whenever both sides
are final and one side has a record, 0 otherwise, and answers true only above 100 cents.

## Values read from state (ruling T1)

`money.bank` and `money.sales_shared` are folds of stored records, so every value may be anything. The module adds
nothing to a stored value: `difference_cents` and the gap are saturating subtractions of two stored 64-bit sums
(`cardpay_difference`), a time distance is computed in unsigned arithmetic (exact for any two `int64_t`), the stored
mark is compared as `up_to - 600 >= stored` (the input is checked positive and below 2100 first), and the sums of the
unpaired amounts add at most 1,024 values of 32 bits. Counts past their arrays are clamped by `money.bank` and
`money.sales_shared`; a stored `n_nights` past 2,048 reads as full (`FULL`).

## Differences from the old module

- The two commands are inputs from Outside and the facts are the catalog's (T640c); `command` is an ordinal.
- No `corr` or `mono_ms` to copy, no version, no NULL arguments: the runtime gives a fact its cause and time.
- The fold, the slice and the selectors are `money.bank`'s (T642c); `cardpay_match_night` and `cardpay_gap` take
  `money_bank_bank` and `money_sales_shared_sales` in place of the two old slices.
- The difference and the gap saturate where the old code could overflow on a stored sum, and a time distance cannot
  overflow; on the values a fold of valid facts writes, every answer is the old one.

## Old tests

| Old file | New file | Changes |
|---|---|---|
| `cardpay_react_test` | `cardpay_put_sale_test`, `cardpay_put_mark_test` | every case by name, on the kit; the reserved byte of `bad_fields_are_refused_bad_field` and of `checks_run_in_the_contract_order` cannot pass the layout check, so the first is its own direct test (`a_reserved_byte_is_refused_bad_field_when_called_directly`) and the second uses a bad flag; `a_new_sale_..._as_received` checks the head time, not `corr`; `a_wrong_version_a_fact_and_null_arguments_produce_nothing` and `a_full_emit_buffer_is_reported_as_overflow` have no counterpart (the runtime has no version, no NULL argument and its own emit bound) |
| `cardpay_match_test` | `cardpay_match_test`, `cardpay_gap_test` | every case by name, on directly folded `money.bank` and `money.sales_shared` parts |
| `cardpay_hub_test` | `cardpay_module_test` | the hub is the runtime: `both_modules_open_in_the_hub` is `the_module_opens_in_the_bench_beside_money_bank`, `commands_through_the_hub_give_one_fact_each_or_none` is `inputs_through_steps_give_one_fact_each_or_none`, `the_night_compares_across_the_two_slices` is `the_night_compares_across_the_two_selectors`, `replaying_the_logged_facts_rebuilds_both_slices` is `refold_gives_the_same_state` |
| `cardpay_layout_test` | `cardpay_module_test` | the payload layouts are the catalog's tests (T640c), the slice's are `money.bank`'s; `match_layout_is_fixed`, `constants_are_the_contract_values`, `the_module_handles_two_inputs_and_reads_money_bank` |
| `cardpay_capacity_test` | `cardpay_put_sale_test` | the two reactor cases: `a_correction_of_an_evicted_sale_is_too_old_and_counted_refused`, `a_kept_sale_of_a_frozen_night_still_takes_updates_in_its_slot`, and the `FULL` refusal (`a_new_night_while_2048_are_held_is_refused_full`); the fold cases are `money.bank`'s |
| `cardpay_fold_test`, `_select_test`, `_window_test`, `_property_test` | `money.bank` (T642c) | none here |

New tests: `a_refused_step_leaves_the_bank_as_it_was`, `a_step_of_unknown_time_is_handled_as_any_other`,
`a_step_older_than_the_last_is_handled`, `too_old_is_decided_before_full`, the stored extremes of
`cardpay_stored_test` (`put_sale_on_a_stored_count_past_the_limit_is_refused_full`, a stored frozen night at both ends,
a stored kept sale of extreme fields, `difference_on_a_stored_amount_past_the_limit_saturates` and
`gap_on_a_stored_amount_past_the_limit_saturates` with both signs, times at the extremes, receipt counts and unpaired
sums at their limits) and of `cardpay_put_mark_test` (marks at `INT64_MIN` and `INT64_MAX`, stored marks at both ends).

## Fuzz and mutation

`cardpay_fuzz` (`tests/cardpay_fuzz*.c`, `tests/cardpay_model*.c`): one of nine preludes (stored counts past their
arrays, 2,048 nights, a full window of 8,192 kept sales, frozen nights and marks at both ends, night sums at the 64-bit
limits, a till sale and a receipt of one night at the two ends of time), up to 12 stored records with extreme fields
folded into `money.bank` and `money.sales_shared` (sales, marks, rejections, receipts, sales marks), then up to 2
inputs. An input is handled directly or as a kit step with `stored` on or off (1 in 64 by its bytes, at most one kit
step per 64 runs; the kit's `money.bank` preset from the direct one), and its output is compared byte for byte with a
model in standard C written from the old reactor (its own searches, its own checks); the fact is folded and the kit's
state compared with the direct one. One run in four then matches one night and compares the answer with the model's
properties (flags, totals, saturated difference, the lists and their order, every pair of equal amount within 3,600 s
and counted in its round, no unpaired sale left that could pair, the pairs of its own two rounds (nearest, the lower
index on a tie), the unpaired sums, `truncated`) and the gap.

The standard run (`-seed=1 -runs=200000`, run locally) passes in 146 to 170 s. Thirteen mutants of the key guards (`TOO_OLD` at
the frozen night, the `FULL` check, the 600 s mark step, the end of the mark range, the byte-equal sale, the tip limit,
the saturation of the difference, the unsigned time distance, the window of round two, `truncated`, the gap limit, the
night of `ins_utc`, the tie) each fail at least one directed test and the fuzz, which stops in 0 to 134 s.

## Files

| File | Content |
|---|---|
| `cardpay.h` | `cardpay_match`, the limits, the descriptor, `cardpay_match_night`, `cardpay_gap` |
| `src/cardpay_glue.h`, `src/cardpay_glue.c` | the glue of runtime 5.2: thunks, emit tables, handlers, read, descriptor, accessor, three emit functions |
| `src/cardpay_put.c` | the two handlers |
| `src/cardpay_check.c` | the checks of a sale and a mark, the saturating difference |
| `src/cardpay_match.c`, `src/cardpay_pair.c` | the night compare, the gap; the lists and the two pairing rounds |
| `tests/cardpay_bench.*`, `tests/cardpay_direct.*` | the kit (the bank subsystem with this module, a refusing instance and `money.bank`), direct folds of both shared parts and a direct handler call (test kits) |
| `tests/cardpay_*_test.c` | the cases above |
| `tests/cardpay_fuzz*.c`, `tests/cardpay_model*.c` | the fuzz target, its records and preludes, the model |
