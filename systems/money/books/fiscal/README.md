# books.fiscal

The domain module of the `books` subsystem of the `money` system that keeps the fiscal devices and their monthly
reports (`plan/wave5/port.md` sections 4.1 to 4.3, 4.5 (books row) and the T647c row; D8, D35, D41, D49, D50; rulings
T1, AD1, AE1, AF2). It replaces the reactor, the fold and the selectors of the old module `systems/club/books/fiscal`;
the old checks (`fiscal_vat_ok`, `fiscal_expected`, `fiscal_device_check`, `fiscal_compare`, `fiscal_register_month`)
are public functions over the module's book and `money.sales_shared`.

| Part | Content |
|---|---|
| module name | `books.fiscal`; descriptor `fiscal_module` (`src/fiscal_glue.c`) |
| handles | `books.monthend_set_device`, `books.monthend_submit_fiscal_report` (typed requests, D8) |
| emits | `books.fiscal_device_set` or `books.fiscal_report_set` or `books.fiscal_rejected`, then `books.answered_devices` |
| selector | `books.fiscal` (`fiscal_book`, 74,472 bytes): folds the three facts and `books.monthend_closed`, `books.monthend_reopened` |
| reads | `books.fiscal` |
| state | the book only: no scratch, no tick, no conversation, no forward (shape A) |
| public functions | `fiscal_device`, `fiscal_devices`, `fiscal_device_by_serial`, `fiscal_active`, `fiscal_report`, `fiscal_month_closed`, `fiscal_vat_ok`, `fiscal_expected_of`, `fiscal_device_check_of`, `fiscal_compare_of`, `fiscal_register_month_of`, `fiscal_register_groups_vat` |

The module is pure: no writable data, no I/O, no allocation, no recursion. A request whose `call` does not hold (the
ledger's form: tool, caller, reserved byte, argument bytes, system, slot) is dropped with no answer (AF2). Every other
request ends with one `books.answered_devices`, emitted last; a missing book answers `BROKEN` (6).

## Rules, in the order of the old reactor

A refusal is one `books.fiscal_rejected` (`request` 9 for a device, 10 for a report; `month_day`, `device`, `kind`,
`source` as sent, zero where the request has none) and the answer `REFUSED` (4) with the same reason.

| Request | Checks in order, the first failure is the reason | Fact |
|---|---|---|
| `set_device` | `BAD_FIELD` 1: a reserved byte or `given` above 15; the device the old way (kinds 1..3, a till needs a POS register on door or bar, a journal none, serial 1 to 16 of `A-Z0-9`, memory 0 to 16 of them, label 1 to 16 of `a-z0-9-` starting with a letter, zero tails and reserved bytes); `BAD_DATE` 2: from outside 2000..2099, to not zero and before from or past 2099; `UNKNOWN` 4: an id not held; `FIXED` 7: vendor, register, mirror, serial or memory differ from the held device; `BAD_FIELD` 1: the serial in use by another device on an overlapping span; `FULL` 9: a new device while 8 are held | `UNCHANGED` (3) when the result equals the held device, else `fiscal_device_set` and `DONE` (2); a new device takes id = count + 1 |
| `submit_fiscal_report` | `BAD_FIELD` 1: a reserved byte, device 0, kind or source outside 1..2, currency outside 1..999, flags past 3, review past 31, a file on a Z sum, rates that do not fit the kind; `UNKNOWN` 4: a device not held; `BAD_FIELD` 1: a Z sum of a till; `BAD_DATE` 2: not the first day of a month in 2000..2099, Z numbers that do not hold the count; `BAD_AMOUNT` 3: an amount past 10^10 cents in size; `NOT_ACTIVE` 5: the device not in use that month; `CLOSED` 6: the month closed; `PERSON_DECIDED` 8: a checked report replaced by an unchecked one; `FULL` 9: a new key while 1,024 reports are held | `UNCHANGED` when byte-equal to the held report, else `fiscal_report_set` and `DONE` |

Reports are kept sorted by (month, device, kind, currency, source). The folds check each fact as the old fold did and
count an unsound one in `n_rejected`; a fact past the last device id or past 1,024 reports is counted, not kept.

## The answer

`books.answered_devices` (`books_answered`, kind 37) carries the call, `outcome`, `reason`, `added` (1 for a request
with device 0), `device` (the new id on an added device), `report` (the kind), `report_source` and `month_day`; a value
outside its catalog range is written as 0 (the rejected record keeps it as sent). `refusal` stays 0 and
`figures_given` is not read: the request carries all figures.

## Closed months

The old reactor read `monthend`'s slice. Here the module folds `books.monthend_closed` and `books.monthend_reopened`
(D49: a fold reads its own part and the record) into a bit per month, 2000-01 to 2099-12 (`closed`, 19 words); a
record of any other day is ignored. Nothing else of `monthend` is checked: whether the closing was allowed is
`monthend`'s rule (T647d), the record is the decision.

## Groups VAT of a register

`fiscal_register_groups_vat(book, month)` is the old `mirrored_groups_vat` of `closetool`: for one register and one month, the sum of the group VAT
(`fiscal_group_vat`, private to this module) of the printed EUR VAT report of each active POS-mirrored device of the register. It is 0 for
no report, a register or month out of range, or a missing book. Figures past their limits are clamped before the rounding, the sum saturates.
`fiscal_groups_test` holds the cases, among them `register_groups_vat_agrees_with_vat_ok`.

## Values read from state (ruling T1)

The book is a fold of stored records, so every count and amount may be anything. Counts past their arrays are clamped
(`fiscal_devices_used`, `fiscal_reports_used`): a stored device count past 8 is full for a new device, a report count
past 1,024 is full for a new key; `n_rejected` saturates. The checks sum and subtract stored amounts with
`fiscal_sum` and `fiscal_difference`, which saturate at `INT64_MIN` and `INT64_MAX`; `fiscal_vat_ok` reads an amount
past 10^10 in size as too large. A Z gap is computed in 64 bits. The tests `*_on_a_stored_*_past_the_limit_*` and
`stored_fold_outside_the_array_changes_nothing_in_a_full_state` pin each, both signs, under the sanitizers.

## Differences from the old module

- The two commands are typed requests with a call and an answer (D8, D35); the old `fiscal_device_t` input becomes
  `set_device`, whose `given` bits say which of label, POS register, from and to a change sets, and whose zero fixed
  fields keep the held values; with `given` 15 and the fixed fields sent, the result is the old one.
- `fiscal_report` takes a `fiscal_key` and the checks take a `fiscal_month` (register and month) in place of six and
  five parameters; the `_of` names avoid the old struct names.
- `ok` is `in_order` (a two-letter field is not allowed).
- Sums and differences saturate where the old code could overflow on a stored value; on the values a fold of valid
  facts writes, every answer is the old one.

## Tests

| Old file | New file | Changes |
|---|---|---|
| `fiscal_device_test` | `fiscal_device_test` | every case by name; values outside the request's catalog ranges (`kinds_outside`, `serial_and_memory`, `days_outside`, `an_id_not_held`) run on the handler directly |
| `fiscal_report_test` | `fiscal_report_test` | every case by name; values outside the ranges run directly; `request` replaces the old command |
| `fiscal_vat_test` | `fiscal_vat_test` | every case by name; receipts folded through `money.sales_shared` |
| `fiscal_check_test`, `fiscal_compare_test` | same | every case by name, on the kit |
| `fiscal_capacity_test`, `fiscal_fold_test` | same | every case by name; facts folded directly where the catalog refuses them; fold adds the closed-month cases |
| `fiscal_replay_test` | `fiscal_replay_test` | the logged facts and the closing refold byte for byte, also through the kit's journal |
| `fiscal_layout_test`, `fiscal_hub_test` | `fiscal_module_test` | the descriptor in place of the type table; the hub is the kit; `replaying_the_logged_facts_rebuilds_the_slices` is a refold |
| none | `fiscal_answer_test`, `fiscal_stored_test` | the answer, a dropped call, a missing book; ruling T1 |

`fiscal_fuzz` folds up to 12 stored records (devices, reports, rejections, closings, with extreme and unsound
fields, after a prelude that may set a count past its limit), then sends up to 3 requests, and compares every output
and the book byte for byte with a model of the old behaviour (`tests/fiscal_model*.c`, which never calls the module);
one input in 8 that the catalog accepts goes through the kit. It ends by running the checks on extreme sales.

## Facts for the views (T649f)

- `fiscal_device_label(book, device)`: the device's label bytes, the stored length held to `BOOKS_DEVICE_LABEL_MAX`;
  an empty string with a NULL pointer when there is no such device or its label is empty.
- `fiscal_reports_held(book, key, held, cap)`: the reports held for the key's month, device and kind, in the order the
  old texts list them (printed before Z sum, euro before lev), at most `cap`.

`tests/fiscal_held_test.c` covers both and `tests/mutate.sh <worktree>` mutates each of their guards.
