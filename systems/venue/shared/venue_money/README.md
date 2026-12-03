# venue.money

The system-scope selector of Venue that copies the two facts of Money that Venue reads: the figures of a night and the
fiscal devices (`plan/wave5/port.md` section 2.1, row 2.2.1 and 2.2.2, 4.1, 4.2, D5, D6, D33, D41, D49, D50 and the T614a
row of section 11.2; rulings T1, AD1, AE4). It is fold-only: no handler, no read, no slot, no scratch. It replaces the
reads of the old `contracts` and `labourtool` code from the sales slice (`sales_night`, `sales_night_final`, the door
and bar hours) and from the fiscal slice (`fiscal_device`, `fiscal_active`). The staff modules read it.

| Part | Content |
|---|---|
| module name | `venue.money`; descriptor `venue_money_module`; C prefix `venue_money` (D50) |
| selector | `venue.money` (`venue_money_money`, 402,000 bytes: 1,024 night records of 392 bytes, 8 device records of 72 bytes, `n_nights`, `n_devices`, `n_rejected`), the one member of `venue_money_state` |
| folds | `money.sales_night_figures` and `books.fiscal_device_set`, the entries of `venue.foreign` (kinds `VENUE_FOREIGN_MONEY_SALES_NIGHT_FIGURES`, `VENUE_FOREIGN_BOOKS_FISCAL_DEVICE_SET`) |
| reads | none |

## Fold rules

| Fact | Effect | Counted in `n_rejected` and nothing else changed |
|---|---|---|
| `money.sales_night_figures` | the record of that night is replaced whole: `source`, `final` and the 48 hours (24 door, then 24 bar), or a new record is inserted in order of the night | a night outside 10,957 to 47,481; an hour count other than 48 or a tail of another length; a new night with 1,024 held |
| `books.fiscal_device_set` | record `device` is replaced; `n_devices` rises to `device` | `device` 0, above 8, or more than `n_devices + 1`; a serial, memory or label length above 16 |

The count saturates at `UINT32_MAX`. A stored `n_nights` or `n_devices` above its array never indexes past it. Stored
values (`source`, `final`, receipts, cents, days, kinds) are kept as stored; the reader compares them.

A copy folds the fact of a refused step like any input (AE4): `a_refused_step_still_copies_the_fact`.

## Selectors

All take `const venue_money_money *` and treat NULL as empty.

| Function | Old | Returns |
|---|---|---|
| `venue_money_night_of`, `_night_at`, `_night_count` | `sales_night` | the record of a night, the record at an index, the count up to 1,024 |
| `venue_money_night_final` | `sales_night_final` | true for a held night whose fact said `final` |
| `venue_money_hour_of` | `hours[lane][hour]` | `receipts` and `cents` of lane 0 (door) or 1 (bar), hour 0 to 23; NULL past either |
| `venue_money_device_of`, `_device_count` | `fiscal_device` | the record of device 1 to `n_devices` (at most 8) |
| `venue_money_device_active` | `fiscal_active` | true when the device is in use in the month whose first day is given |
| `venue_money_device_label` | label with `label_len` | the label up to `label_len`, at most 16 |

Where the old code differs: the old `sales_night_final` was also true for a night with no record when the sales
slice had been taken up to past the night; the copy knows only the nights Money published, so it is false there. Every
old reader asked for the record first (`night_fails` in `contracts_watch.c`), so the answer is the same.

## Files

| File | Content |
|---|---|
| `venue_money.h` | types, constants, selector functions, `venue_money_module` |
| `src/venue_money_glue.h`, `.c` | the two fold thunks, tables, descriptor |
| `src/venue_money_fold.c` | the two folds |
| `src/venue_money_find.c`, `venue_money_part.h` | search by night, counts |
| `src/venue_money_select.c` | the selectors |
| `tests/venue_money_bench.c`, `.h` | the bench (a test kit): Venue with `venue.foreign`, the people catalog, a test-only refuser and this module |
| `tests/venue_money_module_test.c` | the descriptor and the plan |
| `tests/venue_money_fold_test.c` | one test per copied entry, `night_figures_replace_the_night` |
| `tests/venue_money_refused_test.c` | `a_refused_step_still_copies_the_fact` |
| `tests/venue_money_select_test.c` | the selectors |
| `tests/venue_money_range_test.c`, `venue_money_capacity_test.c` | stored extremes, 1,024 nights, 8 devices, saturation, refold |
| `tests/venue_money_fuzz.c` | up to 64 stored facts with extreme nights, counts and lengths against a model, then a refold |
