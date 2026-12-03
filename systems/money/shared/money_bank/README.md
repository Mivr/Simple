# money.bank

The system-scope selector of Money that folds the external facts of the `bank` subsystem's `cardpay` and `payreq`
modules (`plan/wave5/port.md` sections 2.1, 4.1, 4.2, 4.5, D5, D12, D33, D36, D41, D49, D50 and the T642c row of
section 11.4; rulings T1, AD1, AE4, BF1; `plan/wave5/decisions.md` "Notes from T640c"). It is fold-only: no handler, no
read, no slot, no scratch. It replaces the state and the selectors of the old slices `cardpay` (`CARDPAY_SLICE`, 524,328
bytes) and `payreq` with its text slice (`PAYREQ_SLICE`, `PAYREQ_TEXTS_SLICE`, 499,736 bytes) of `systems/club/bank`.
The modules `cardpay`, `payreq`, `bank_ask`, the views of the bank, `invoices` and `books` read it. The wallet's own state
is `bank.wallet` (T645b), not this module.

| Part | Content |
|---|---|
| module name | `money.bank`; descriptor `money_bank_module`; C prefix `money_bank` (D50) |
| selector | `money.bank` (`money_bank_bank`, 868,408 bytes), the one member of `money_bank_state` |
| folds | `bank.cardpay_sale_set`, `cardpay_taken_up_to`, `cardpay_rejected`, `payreq_added`, `payreq_payment_marked`, `payreq_cancel_recorded`, `payreq_rejected` (catalog `systems/money/bank/catalog`, all external) |
| reads | none |

`bank.payreq_reason_set` is internal in the catalog and a system-scope selector may not fold an internal kind (`evwire`
finding 15), so this module does not fold it. The reason of a request is the tail of `payreq_added`. A reason that
changes alone is for the module of the subsystem that owns that fact (T645c).

## State

| Part | Content |
|---|---|
| `night[2048]` | per night, ascending, the old `cardpay_night_t`: counted till sales and their amount, tip and commission, other-source sales, sales not counted, `refused` |
| `kept[8192]` | the ring of the last sales by first sight (`bank_cardpay_sale`, 48 bytes), a zero id marks a free slot |
| `request[2048]` | per request, id `r` is record `r - 1`: the old `payreq_record_t` plus `reason_at`, `reason_len`, `text_missing` |
| `reasons[131072]` | the pool of the reasons, in request order, appended once |
| counters | `taken_up_to_utc`, `newest_utc`, `frozen_up_to_night`, `n_nights`, `n_kept`, `kept_next`, `n_requests`, `n_rejected` (cardpay facts), `n_request_rejected`, `n_reason_refused`, `reasons_used` |

## Fold rules

| Fact | Effect | Counted and nothing else changed |
|---|---|---|
| `cardpay_sale_set` | withdraws the kept record's contribution from its night, adds the new one to its night (created in order), stores the record in its slot or in the next ring slot (the evicted one raises `frozen_up_to_night` to its night), raises `newest_utc` | `n_rejected`: a zero id, a status outside 1 to 7, a flag but `TILL` and `HAS_PARENT`, a reserved byte, a night outside 10,957 to 47,481, `ins_utc` not positive or not in the night, an amount beyond 10,000,000, a tip outside 0 to the amount, a commission outside 0 to 10,000,000, a new night while 2,048 are held |
| `cardpay_taken_up_to` | keeps the maximum | `n_rejected`: a mark not positive or at or after the start of night 47,482 |
| `cardpay_rejected` | `n_rejected` and, for `TOO_OLD`, `refused` of the held night | never |
| `payreq_added` | record `n_requests + 1`, status requested, `requested_utc` from the head, the reason in the pool | `n_request_rejected`: a request outside 1 to 2,048, `requested_by` 0, an amount outside 1 to 10,000,000, a day outside the range, an IBAN that is not 15 to 34 capitals and digits ending in zeros with the ISO 13616 check, a reserved byte, `reason_len` above 140, a tail that is not the reason, `text_missing` not exactly `reason_len` 0, a number other than `n_requests + 1` |
| `payreq_payment_marked` | status paid, `paid_day`, `paid_by`, `txn`, `closed_by`, `closed_utc` from the head | `n_request_rejected`: `marked_by` 0, a reserved byte, `paid_by` not 1 with a zero `txn` or 2 with one, an unknown or closed request |
| `payreq_cancel_recorded` | status cancelled, `closed_by`, `closed_utc` from the head | `n_request_rejected`: `cancelled_by` 0, an unknown or closed request |
| `payreq_rejected` | `n_request_rejected` | never |

A fact already applied (the same sale, request, payment or cancel) changes nothing. An `added` of a known request with
another reason counts `n_reason_refused` and keeps the record. `time_us` is turned into seconds (an unknown time,
`INT64_MIN`, is 0). The counts saturate at `UINT32_MAX`, the sums of a night saturate at the `int64_t` limits and a
count removed from a night floors at 0. A stored count above its array is read as the array (`n_nights`, `n_requests`,
`reasons_used`), a stored `kept_next` is taken modulo 8,192, and a stored reason outside the pool reads empty (ruling T1).

A copy folds the fact of a refused step like any input (AE4): `a_refused_step_still_copies_the_fact`.

## Pool (ruling BF1)

The old text slice held a slot of 140 bytes for each of 2,048 requests (303,112 bytes). The reasons are now in one pool of
131,072 bytes in request order: it holds 936 reasons of 140 bytes, and about 2,000 of the 64 bytes that a reason has in
practice. The 2,048 requests of the old module stay. A reason that does not fit the pool is not stored: the request is
recorded with `reason_len` 0 and `text_missing` 1 (D12) and `n_reason_refused` rises, so a handler must check
`money_bank_reason_room` first and refuse `FULL`. This is an accepted difference of kind "capacity" (a log whose reasons
do not fit is stopped by the converter).

## Selectors

All take `const money_bank_bank *` and treat NULL as empty. A list is filled through a caller's `money_bank_sale_list` or
`money_bank_request_page`, so no function has more than four parameters.

| Function | Old | Returns |
|---|---|---|
| `money_bank_sale_counted`, `_status_name` | `cardpay_counted`, `cardpay_status_name` | finished and type 5; the status word |
| `money_bank_night_of`, `_nights_between` | `cardpay_night`, `cardpay_nights_between` | the record of a night; the held nights of a span, ascending |
| `money_bank_night_final`, `_nights_full`, `_night_needs_room` | `cardpay_night_final`, `cardpay_nights_full`, the room check of the reactor | the mark reached the start of night + 1; 2,048 nights held; a new night and no room |
| `money_bank_taken_up_to`, `_newest_utc`, `_frozen_up_to` | `cardpay_taken_up_to`, `cardpay_newest_utc`, `cardpay_frozen_up_to` | the stored values |
| `money_bank_sale_of`, `_night_sales`, `_till_sales` | `cardpay_sale`, `cardpay_night_sales`, the `COUNTED_TILL` listing of `cardpay_match_night` | the kept sale; the kept sales of a night by (`ins_utc`, id bytes), the earliest `cap`; the same for the counted till sales, with the number found |
| `money_bank_request_state`, `_request_of`, `_request_count`, `_requests_full` | `payreq_status`, `payreq_get`, `payreq_count`, `payreq_full` | the status and the paid day; the record; `n_requests` up to 2,048; 2,048 held |
| `money_bank_requests_list`, `_next_overdue` | `payreq_list`, `payreq_next_overdue` | the records of a status (0 = all), newest first, after `skip`, with the number matched; the lowest id above `after` that is requested and due before the day |
| `money_bank_reason`, `_reason_complete`, `_reason_room` | `payreq_reason`, `payreq_reason_complete` | the reason (empty when missing); stored and not missing; the bytes left in the pool |

Not here: `cardpay_match_night` and `cardpay_gap` need the sales of `money.sales_shared` (T642a) and belong to `cardpay`
(T645a), which reads the night, the kept sales and the mark from this module. The reactors and checks of the old modules
(`cardpay_react`, `payreq_react`, `payreq_watch`) are handlers of T645a and T645c.

## Where the design was ambiguous

- The old fold of `added` refused a due day before the local day of `requested_utc`; the new fact has no time of its own and
  a fold reads the head (D49) that may be unknown. The fold checks the range of the day and leaves the order of the days
  to the handler, which decides it before it emits the fact. `payment_marked` never checked its day against its time.
- The old text slice also held `reason_set` parts. `reason_set` is internal (see above), so no part is folded here.

## Files

| File | Content |
|---|---|
| `money_bank.h` | state types, constants, selector functions, `money_bank_module` |
| `src/money_bank_glue.h`, `.c` | the seven fold thunks, tables, descriptor |
| `src/money_bank_sale_fold.c` | the three cardpay folds |
| `src/money_bank_request_fold.c`, `money_bank_reason.c` | the four payreq folds; the reason pool |
| `src/money_bank_check.c` | the field checks of a sale, a mark, an added request and a payment |
| `src/money_bank_find.c`, `money_bank_tally.c`, `money_bank_part.h` | nights, kept sales, ordered listing, saturating sums |
| `src/money_bank_select_night.c`, `money_bank_select_request.c` | the selectors |
| `tests/money_bank_bench.c`, `.h` | the bench (a test kit): the bank catalog, a test-only refuser and this module, with a direct fold path for large states |
| `tests/money_bank_module_test.c`, `money_bank_entry_test.c` | the descriptor and the plan; one test per entry |
| `tests/money_bank_refused_test.c` | `a_refused_step_still_copies_the_fact` and what else changes |
| `tests/money_bank_sale_fold_test.c`, `money_bank_sale_select_test.c` | the cases of `cardpay_fold_test` and `cardpay_select_test` |
| `tests/money_bank_capacity_test.c`, `money_bank_window_test.c`, `money_bank_property_test.c` | the cases of `cardpay_capacity_test`, `cardpay_window_test`, `cardpay_property_test` |
| `tests/money_bank_request_fold_test.c`, `money_bank_request_select_test.c`, `money_bank_request_capacity_test.c` | the cases of `payreq_fold_test`, `payreq_select_test`, `payreq_capacity_test`; the reason pool |
| `tests/money_bank_range_test.c` | stored counts past their arrays, sums past the limits, a reason outside the pool |
| `tests/money_bank_fuzz.c`, `money_bank_fuzz_event.*`, `money_bank_model*.c` | up to 24 facts with extreme values after a preset of the state (full arrays, extreme sums and counts) against a model in standard C, direct for most inputs and through the kit for one in 16, then a refold |

Not ported (they test code that is not in this module): `cardpay_layout_test`, `cardpay_react_test`,
`cardpay_match_test`, `cardpay_hub_test`, `payreq_layout_test`, `payreq_request_test`, `payreq_reason_test`,
`payreq_close_test`, `payreq_watch_test`, `payreq_hub_test`. Of `payreq_replay_test` the replay is `money_bank_property_test`
and `money_bank_window_test`'s replay; its scenario goes through the reactor. The cases of the old `cardpay_property_test`
use 150 sales, not 600 (a fold scans the 8,192 kept slots; the sanitizer run is the limit).
