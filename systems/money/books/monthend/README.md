# books.monthend

The domain module of the `books` subsystem of the `money` system that keeps what people state about a month: the
confirmations and waivers of the checklist items, the close and reopen of a month with the figures of its last close,
and the expense class of each supplier (`plan/wave5/port.md` sections 4.1 to 4.3, 4.5 (books row) and the T647d row;
D11, D28, D35; rulings T1, AE1, AF2, BF1). It replaces the slice, the fold and the reactor of the old module
`systems/club/books/monthend` (`plan/wave4/close.md` sections 5.1 to 5.3 and 5.6).

| Part | Content |
|---|---|
| module name | `books.monthend`; descriptor `monthend_module` (`src/monthend_glue.c`) |
| selector | `books.months`: `monthend_months`, 182,800 bytes, the old `monthend_slice_t` byte for byte |
| folds | `books.monthend_marked`, `_closed`, `_reopened`, `_class_set`, `_rejected` |
| handles | `books.monthend_confirm`, `books.monthend_set_supplier_class`, `books.monthend_reopen` |
| emits (each at most 1) | confirm: `marked`, `rejected`, `answered_status`; class: `class_set`, `rejected`, `answered_pnl`; reopen: `reopened`, `rejected`, `answered_status` |
| reads | `books.months` (its own selector) |
| public functions | the selectors (`monthend_month_of`, `monthend_month_closed`, `monthend_closed_months`, `monthend_mark_of`, `monthend_class_of`, the stored counts); the checks `monthend_mark_check`, `monthend_close_check`, `monthend_reopen_check`, `monthend_class_check`; `monthend_rejected_of`; the item and class words |

The module is pure: no writable data, no I/O, no allocation, no recursion. Time is the head's (D11):
`head->time_us / 1,000,000`, and an unknown time (`INT64_MIN`) is 0, which every check refuses as `BAD_FIELD`.

## The close is not handled here

`books.monthend_close` carries only the month; the figures of the close and the readiness of the month are
`monthcheck`'s (T647e), which depends on this module. So the close handler belongs there: it calls
`monthend_close_check(months, closed, seconds)` with the fact it built and emits `books.monthend_closed` or
`monthend_rejected_of(BOOKS_REQUEST_MONTHEND_CLOSE, ...)`. The fold here applies the closed fact either way.

## Checks

The order is the old reactor's; the first failure is the reason (`BOOKS_MONTHEND_REJECT_*`), `MONTHEND_SAME` (254)
means nothing to do, `MONTHEND_UNCHECKED` (255) a NULL argument.

| Check | Order |
|---|---|
| mark | `BAD_FIELD` 1 (item 1..9; action 1..3; confirm only items 7..9, waive only 1..6; a subject only on a waive or withdraw of statements 1..16 or fiscal 1..8; a report 1..2 only with a fiscal subject; note 1..48 to waive, 0..48 to confirm, empty to withdraw, printable UTF-8, zero padded; person not 0; time > 0; `reserved2` 0), `BAD_MONTH` 2, `CLOSED` 4 / `NOT_CLOSED` 5 (`package_sent` only on a closed month), `NOT_MARKED` 8, `FULL` 9 (2,048 keys), same action and note: `SAME` |
| close | `BAD_FIELD` (person, time), `BAD_MONTH`, `ALREADY` 6, `TOO_EARLY` 7 (the local day is before the 8th of the next month), `FULL` (240 months) |
| reopen | `BAD_FIELD` (person, time, note 1..56 as above), `BAD_MONTH`, `NOT_CLOSED` |
| class | `BAD_FIELD` (9 or 13 digits with valid check digits, zero padded; class 0..9; person not 0; reserved 0), the same class: `SAME` (an unknown EIK has class 0), `FULL` (512 EIKs) |

`BAD_MONTH`: the day is not the first of a month of 2000-01..2099-12 (days 10,957..47,481), or is after the month of
the local day of the time (`eutime`, base offset 7,200 s, summer time included).

The handlers first check the request's shape: a reserved byte not 0, or a `note_len`, `reason_len` or `eik_len` that
is not the length of its text (and `note_len` above 48), is `BAD_FIELD`. A call outside its ranges (ruling AF2) is
dropped with no output. The person is `call.ticket.person`.

## Answers

Every answer copies the call and carries the request's text in its tail (note, reason or EIK, `text_bytes` its
length). `DONE` follows the fact, `REFUSED` (with `reason`) follows the rejected fact, `UNCHANGED` is alone.

| Request | Fields |
|---|---|
| confirm | `answered_status`: `month_day`, `checklist_item`, `mark`, `mark_subject`, `report`; on a withdraw that is done or unchanged, `what` is the action withdrawn (1 confirm, 2 waive) |
| set_supplier_class | `answered_pnl` (the old class tool sat with the P&L views): `supplier_class` |
| reopen | `answered_status`: `month_day`, `reopens` (the count after the step, 255 at most) |

A field the catalog bounds is 0 when the request's value is outside the bound, and `month_day` is 0 outside
0..47,481, so an answer to a bad request still passes the kit's output check. `refusal` stays 0.

## Fold

As the old fold: the same fact folded again changes nothing (a close with the same person, time and figures; a
reopen with the same person and time; a mark or class replaces its row), and a fact the checks would not have emitted
(bad fields, a second close with other figures, a reopen of a month that is not closed, a withdraw of a key never
marked, no room) only counts `n_rejected` (it stops at `UINT32_MAX`). `closes` and `reopens` stop at 255. Stored
counts past an array are read as the array's size (ruling T1). A month row exists from its first close and stays
after a reopen; a withdrawn mark keeps its row; class 0 of a known EIK keeps the row, of an unknown one adds nothing.

## The closed months, and how fiscal and bankbook read them

`monthend_month_closed(months, day)` answers for the month of any day; `monthend_closed_months(months, days, cap)`
writes the closed month firsts in ascending order (at most 240) for a caller that passes them on, such as recon's
`recon_closed` list (notes from T647b).

Monthend accepts a closed or reopened fact only for a first of a month in 2000-01..2099-12 that is not after the
month of the step's local day, with person not 0 and a known positive time; a reopened fact also needs its note.
`fiscal` (T647c) sets one bit per month for any first of a month in 2000..2099; `bankbook` (T647a) keeps up to 240
closed months for any first of a month that `eutime` knows (also 2000..2099). They differ from monthend only on facts
its handlers never emit: a fact with person 0, an unknown or non-positive time, a month after the step's, or a reopen
without a valid note (fiscal and bankbook apply it, monthend counts it rejected), and a close of a 241st distinct
month (monthend keeps a row for every month ever closed, so it refuses it even when some are reopened; bankbook
counts only the months closed now, fiscal has no limit). A second close of a closed month and a reopen of an open
month change none of the three.

## Differences from the old module

- `decided_utc` left the payloads (D11): the folds and checks take the head's time; the mark row keeps its old
  `decided_utc` field, filled from the head.
- The class request has no `reserved2`, so the old case of a set `reserved2` is a wrong `eik_len` here; the stored
  fact keeps `reserved2` and the fold still refuses it when set.
- The requests carry text lengths, which must equal the texts.
- The reactor became three handlers with answers; the close's decision is `monthend_close_check` for `monthcheck`.

## Old tests

| Old file | New file | Changes |
|---|---|---|
| `monthend_mark_test`, `monthend_close_test`, `monthend_class_test`, `monthend_capacity_test`, `monthend_fold_test`, `monthend_select_test` | same names | every case by name; marks, classes and reopens through the handlers (the kit, or a direct call when the kit refuses a reserved byte), closes through `monthend_close_check` and the fold; `the_close_opens_at_midnight_of_the_eighth_*` keep summer and winter |
| `monthend_replay_test` | same name | `replaying_the_logged_facts_rebuilds_the_slice` is `replaying_the_log_into_a_zero_slice_gives_the_same_bytes`; the scenario logs 24 facts |
| `monthend_layout_test`, `monthend_hub_test` | `monthend_module_test` | layouts are the catalog's (T640e); `the_rows_and_the_selector_are_pinned`, `the_limits_follow_the_catalog`, `the_descriptor_names_what_it_handles_and_reads`, `the_module_folds_five_facts_into_one_selector`, `the_module_wires_into_its_subsystem`, `refold_gives_the_same_state`, `a_short_fact_is_refused_by_the_kit`, `the_kit_refuses_a_request_with_a_reserved_byte` |

New: `monthend_answer_test` (answers, tails, the call copied, dropped calls), `monthend_stored_test` (stored
extremes, counts past the arrays, unknown and older times, saturation), `monthend_direct_test` (direct handler calls:
text lengths that are not their texts, the answer's tail), `the_closed_months_are_listed_in_order_for_the_caller`.

## Fuzz and mutation

`monthend_fuzz` (`tests/monthend_fuzz*.c`, `tests/monthend_model*.c`): a preset chosen by the second byte (months,
marks and classes empty, two short of, one short of or at their arrays, counts at `UINT32_MAX`, closed pool months
with counts at 255), then up to 12 stored facts with extreme fields (months outside 2000..2099 and not firsts, times
unknown, negative, 2100 and far past, persons 0 and `UINT32_MAX`, bad notes and EIKs, reserved bytes) and up to 6
requests (confirm, class, reopen, with bad calls, lengths and reserved bytes) or close checks. Every output is compared
byte for byte with a model in standard C written from the old reactor and fold, which never calls the module, and at
the end the whole state, the closed-month list and `monthend_month_closed`. Most inputs call the folds and handlers
directly; one run in 16 (by a hash of the input) also goes through the kit, which must agree on outputs and state.
The standard run (`-seed=1 -runs=200000`) passes in under two minutes on the farm.

Ten mutants of the key guards each fail a directed test and the fuzz: the marks' and the months' `FULL`, the same
mark, the month's upper bound, `TOO_EARLY`, the saturation at 255, the clamp of stored counts, `NOT_MARKED`, a call
outside its ranges, and class 0 of an unknown EIK.

## Files

| File | Content |
|---|---|
| `monthend.h` | the rows, the selector, limits, descriptor, checks and selectors |
| `src/monthend_glue.h`, `src/monthend_glue.c` | the glue of runtime 5.2: handlers, fold thunks, selector, emits, the descriptor |
| `src/monthend_handle.c`, `src/monthend_answer.c` | the three handlers and their answers |
| `src/monthend_check.c`, `src/monthend_fields.c` | the checks and the field rules |
| `src/monthend_fold.c`, `src/monthend_fold_rows.c` | the folds |
| `src/monthend_table.c`, `src/monthend_names.c` | the selectors, the item and class words |
| `tests/monthend_bench.*`, `tests/monthend_world*` | the kit, direct calls, the old fixture |
| `tests/monthend_model*`, `tests/monthend_fuzz*` | the model and the fuzz target |

## Facts for the views (T649f)

- `monthend_class_held(months, eik)`: the class of an EIK, a stored class above `BOOKS_CLASS_MAX` read as none.
- `monthend_waived(months, key)`: the key's mark is a waiver.
- `monthend_fiscal_waived(months, month_day, device, kind)`: a fiscal report is waived by a waiver of every device, of
  the device's both reports, or of that report.

`tests/monthend_facts_test.c` covers them and `tests/mutate.sh <worktree>` mutates each of their guards.
