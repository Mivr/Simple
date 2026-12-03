# money.sales

The domain module of the sales part of the `money` subsystem of the `money` system (`plan/wave5/port.md` sections 4.1 to 4.3 and
4.5, D34, the T643a row of 11.4; rulings T1, AD1, AE1, AE4). It decides the two sales requests, `money.sales_put_receipt` and
`money.sales_put_taken_up_to`, over the part `money.sales_shared` (T642a), and publishes `money.sales_night_figures`, the figures
Venue reads. It replaces the reactor of the old `systems/club/money/sales` (`sales_react`); the state and the selectors are
`money.sales_shared`'s. It is built on the merged catalog `systems/money/money/catalog` (T640a), which it does not change.

| Part | Content |
|---|---|
| module name | `money.sales`; descriptor `sales_module` (`src/sales_glue.c`) |
| handles | `money.sales_put_receipt`, `money.sales_put_taken_up_to` |
| emits | receipt: `money.sales_night_totals_dropped`, `money.sales_receipt_set`, `money.sales_rejected` (at most one each), `money.sales_night_figures` (at most 2); mark: `money.sales_taken_up_to`, `money.sales_rejected` (at most one each), `money.sales_night_figures` (at most 64) |
| reads | `money.sales_shared` (`money_sales_shared_sales`, 819,232 bytes) |
| state | none; no fold, no scratch |
| exported | `sales.h`: `sales_figures` (the 8 fixed bytes and the 48 hour records, 392 bytes) and `sales_night_figures_of` |

The module is pure: no writable data, no I/O, no allocation, no recursion. The converter (7.2) includes `sales.h` and calls
`sales_night_figures_of(part, night, &figures)`: a pure function of the part and the night that fills the record a handler
would publish for that night after the part (false and all zero for a NULL part or a night outside 10,957..47,481).

## The figures

`money.sales_night_figures` is the night, `source` (0 none, 1 receipts, 2 totals; a stored source outside 0..2 reads as 0),
`final` (1 for a totals night, or when the mark reaches the start of the next night), `hours` 48, then 48 `money_sales_hour`
records: the 24 door hours, then the 24 bar hours of the night record (`reserved` always 0; all zero without a record).

A handler sees the part before its own facts are folded (runtime 5.1), so it computes the figures after the step from the
part and the change it emits: the withdrawal of the kept record and the addition of the new one touch at most two hour
buckets, mirrored exactly as the shared fold does them (receipts saturate at 65,535 and floor at 0, cents modulo 2^32). Every
test and the fuzz check that a published record equals `sales_night_figures_of` of the part after the fold
(`night_figures_follow_each_changed_night`).

- A record is published only for a night whose figures change: a receipt publishes the kept receipt's old night (when it
  moved) and then its own night; a receipt that changes no figure (an open receipt on a receipts night) publishes nothing
  more than its facts.
- A mark publishes, after `money.sales_taken_up_to`, every held night that it turns final, ascending. The runtime bounds an
  emit kind at 64 per handler (`EV_MAX_MOST`): when more than 64 nights turn final at once only the latest 64 are published
  (the earlier ones are final for any reader of the part, and the converter writes the figures of every night).
- A refused step publishes nothing.

## The requests

The old reactor's rules, in the old order. A receipt: a void receipt has its four amounts set to 0; then `BAD_FIELD` (1),
`BAD_NIGHT` (2), `BAD_AMOUNT` (3) as the shared fold checks them, `TOO_OLD` (5) for a receipt not kept whose night is at or
below `frozen_up_to_night`, `FULL` (7) for a new night with 1,024 held. A refusal emits `money.sales_rejected` (receipt, night,
command 1, reason). A kept receipt equal in every field but `complete_utc` emits nothing. Otherwise a totals night first
emits `money.sales_night_totals_dropped` (bar and door clamped to 0..100,000,000, T1), then `money.sales_receipt_set`, then the
figures. A mark outside 1..start of night 47,482 emits `money.sales_rejected` (command 3, `BAD_TIME` 4); a mark at or below
the stored one, or less than 600 s after it in the same night, emits nothing (computed as `stored > up_to - 600`, safe for
any stored value); otherwise `money.sales_taken_up_to` and the figures.

`BAD_NIGHT`, `BAD_AMOUNT` and `BAD_TIME` have no name in the catalog header: `sales.h` names them.

Stored values (T1): the used night count is the smaller of `n_nights` and 1,024; nights stored out of order are walked once
each (a night not above the previous is skipped); dropped totals are clamped; an hour bucket wraps as the fold does; a kept
record whose night has no record or is outside the range withdraws nothing.

## What differs from the old module

- The totals command is gone (T640a): `money.sales_night_totals_set` is written by the converter only, so its reactor cases
  are folds here or n/a (below).
- Every accepted receipt or mark that changes a night's figures now also emits `money.sales_night_figures` (D34). Ported cases
  that counted facts count them without the figures (`sales_rx_test.c`) or expect the figures after the facts.
- The old overflow mark (`emit_overflow_is_marked_past_the_cap`) is the runtime's: an emit beyond a declared `most` is refused
  by `evstep`.

## Ported old cases (D24)

Every old test of `systems/club/money/sales/tests` that T642a left is below; a kept name is in the file named.

| Old case | New |
|---|---|
| sales_react: 14 | `sales_react_test.c`, same names; `emit_overflow_is_marked_past_the_cap` is `each_emit_is_declared_with_its_most` |
| sales_sources: 13 | `sales_sources_test.c`, 10 same names; `night_totals_set_then_same_totals_emit_nothing`, `night_totals_refusals_in_check_order`, `night_totals_rejection_carries_night_and_no_receipt` n/a (no totals command); `receipt_then_totals_is_refused_has_receipts` and `night_totals_for_new_night_in_full_table_is_refused_full` are folds of `money.sales_night_totals_set` (a refusal is an `n_rejected` count) |
| sales_machine: 13 | `sales_machine_test.c`, same names |
| sales_property: 5 | `sales_property_test.c`, same names, on the direct harness with the old model (`tests/sales_model.*`) |
| sales_window: 1 | `sales_window_test.c`, same name, direct |
| sales_rx: 6 | `sales_rx_test.c`, same names, through the kit and its refold |
| sales_layout: 14 | `sales_layout_test.c`; `module_declares_one_fold_and_one_domain_reactor` is `module_declares_two_handlers_one_read_and_no_fold`, `module_wiring_validates_with_depth_two_and_fanout_two` is `module_wiring_validates_in_its_subsystem` |

## Tests

| File | Content |
|---|---|
| `tests/sales_bench.*` | the bench on the kit (`money` with `sales` and a refusing instance on the figures, `money.sales_shared` shared), steps, stored facts, presets and fixtures |
| `tests/sales_direct.*` | a direct harness: a handler on a view of a part, its outputs checked against the catalog, the shared fold of them |
| `tests/sales_model.*` | the old property model |
| the seven ported files | above |
| `tests/sales_figures_test.c` | the figures: door then bar, publish on change, a moved receipt, a totals night, the pure function, a refused step |
| `tests/sales_marks_test.c` | nights turned final by a mark, the 64 bound, a late receipt |
| `tests/sales_stored_test.c` | ruling T1: counts, marks, hours, totals, sources, frozen nights and kept records at the limits; refold; the head time |
| `tests/sales_fuzz_model.*`, `tests/sales_fuzz.c` | the fuzz model in plain C from the old rules (linear searches, the figures from scratch, the shared fold for the part after) and the fuzz target: a preset part with extreme nights, hours, sources, totals, kept records and marks, up to 12 stored facts, then up to 4 requests compared with the model byte for byte and the part after; 1 in 128 (by a hash of the input) through the kit with a refold at the end |

## Files

| File | Content |
|---|---|
| `sales.h` | the reasons, the bounds, `sales_figures`, `sales_module`, `sales_night_figures_of` |
| `src/sales_glue.h`, `src/sales_glue.c` | the glue of runtime 5.2 |
| `src/sales_night.h` | the internal interface: the checks and the change of one night |
| `src/sales_check.c` | the checks of a receipt and a mark, the kept record |
| `src/sales_change.c` | the figures of one night before and after a change |
| `src/sales_figures.c` | `sales_night_figures_of` and the publication |
| `src/sales_receipt.c`, `src/sales_mark.c` | the two handlers |

## Mutation check

Each key guard of `src/` was broken once, alone; the sanitizer build of the package's tests and the fuzz target (`-seed=1
-runs=200000`, local run of the built binary) were run each time, and `src/` was restored with `git checkout` (`git status`
clean for `src/` after the last one). "Directed" is the number of failing tests of this package.

| Mutation | Directed | Fuzz |
|---|---|---|
| `TOO_OLD` at the frozen night strict (`<=` to `<`) | 4 | found |
| `TOO_OLD` also for a kept receipt | 1 | found |
| `FULL` never | 3 | found (after the large presets were fed from seeded noise: the first run missed it) |
| a kept equal receipt not ignored | 7 | found |
| the match counts `complete_utc` | 3 | found |
| dropped totals not clamped | 1 | found |
| a void receipt not normalised | 3 | found |
| mark step of 600 s inclusive | 1 | found |
| mark at the upper bound accepted | 1 | found |
| a mark publishes every turned night (no bound of 64) | 3 | found |
| nights stored out of order walked again | 1 | found (after the fuzz preset a repeated night) |
| stored night count not clamped | 1 (sanitizer) | found |
| `final` strict (`>=` to `>`) | 8 | found |
| a stored source outside 0..2 published | 1 | found |
| a stored `reserved` published | 2 | found |
| a complete kept record without a time tallied | 1 (`a_stored_complete_record_without_a_time_withdraws_nothing`, added after the first run found no directed failure) | found |
| hour receipts not saturated | 1 | found |
| a kept record withdrawn from another night | 1 | found |
| `differs` ignores the cents | 2 | found |
| the old night of a moved receipt not published | 2 | found |
| tip equal to the payments refused | 16 | found |
| the last night (47,481) refused by the figures | 1 | found |

Two mutants are equivalent and were not counted: a mark equal to the stored one (`<=` to `<`) falls into the "less than 600
s in the same night" rule, and a complete receipt with `complete_utc` 0 (`> 0` to `>= 0`) is refused by the night check
(the night of time 0 is below 10,957).

## Checks run

- `//systems/money/money/sales/...`: 10 result files, 93 tests, all pass in release and under the sanitizers; the slowest
  sanitizer test binary (`sales_marks_test`) runs in under a second.
- Fuzz, the standard run `-seed=1 -runs=200000`: pass on the build farm (5 min 11 s wall) and locally (147 s).
- Whole tree `//...`: 1,849 result files and 15,317 tests per mode, all pass (the baseline 1,839 and 15,224 plus this
  package's 10 and 93).
- `tools/wave5-check.sh origin/main`: 5 of 5 checks passed.
