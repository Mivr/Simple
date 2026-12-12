# books.monthcheck

The domain module of the `books` subsystem of the `money` system that works out the month-end checklist, the figures
of a month and the notifications about them, and answers the close of a month (`plan/wave5/port.md`, the T647e row;
rulings T1, T4; the raise as T613b). It replaces the checklist, the figures, the watch and the close tool of the old
module `systems/club/books/monthcheck` and `closetool_close.c`. The bank book and the months are no longer folded
here: they are read from `books.bankbook` and `books.monthend`, and the close rule is `monthend_close_check`.

| Part | Content |
|---|---|
| module name | `books.monthcheck`; descriptor `monthcheck_module` (`src/monthcheck_glue.c`) |
| selector | `books.monthcheck_raises`: `monthcheck_raises`, 4,944 bytes (a raised bit per kind and subject of the four rules, 32 pending raises, `wake_s`) |
| folds | `notify.raise`, `notify.opened`, `notify.rejected` (slot kinds), `books.raise_refused`; `rt.started`, `books.clock_tick` and own `books.clock_wake` for `wake_s` |
| handles | `books.clock_tick` (at most one `notify.raise`, then the wake), `rt.step_refused` (at most one `books.raise_refused`, then the wake), `books.monthend_close` (`books.monthend_closed` or `books.monthend_rejected`, then `books.answered_status`); `rt.started`, `notify.opened`, `notify.rejected` (the wake); the six `books.answered_*` kinds and 7 kinds of other subsystems that change a read (see "The wake") |
| slots | 0 `notify.raise`, 1 `notify.opened`, 2 `notify.rejected`; 3 to 9 the facts of `money.ledger_shared` and `money.sales_shared`, bound by Money (`MONTHCHECK_BIND_*`) |
| state | `monthcheck_state`, 4,944 bytes; a scratch of one `monthcheck_raises` (the book after the step's own record, for the wake) |
| reads | its raises, `books.book`, `books.months`, `books.matches`, `books.fiscal`, `money.ledger_shared`, `money.invoices`, `money.sales_shared`, `money.venue` |
| public functions | `monthcheck_check`, `monthcheck_figures`, `monthcheck_first_month`, `monthcheck_month_index`, `monthcheck_month_changed`, `monthcheck_subject_month`, `monthcheck_raised`, `monthcheck_waiting` |

The module is pure: no writable data, no I/O, no allocation, no recursion. Time is the head's: `head->time_us / 1,000,000`, and an unknown time is 0.

## The wake (P744, `perf-ticks.md` K)

`monthcheck_need(world, time)` is the need of rules M2 to M9: none without the raises or any read, with a full pending
table, or with a time outside 1 to 4,294,967,295 seconds; 60 seconds for an unknown time; 1 when the watch would raise
now (`monthcheck_next_raise`, the choice the tick makes); else the data time to the next local midnight, at most 3,600
seconds (every rule is due on a local day). The probe is `monthcheck_clock_probe` on `books.monthcheck_raises`,
`wake_s`.

- A tick raises what is owed and posts the need of the book after that raise (the scratch copy).
- `rt.started` posts the need.
- `notify.opened`, `notify.rejected` and the refusal answer post the need of the book after their own fold, only
  below the pending wake (M9); a rejected or refused raise is owed again and posts 1.
- Every `books` fact the need reads comes from a request whose last record is a `books.answered_*` (lines, batch,
  match, status, pnl, devices: the close of this module too); a handler on each posts the need after the step's
  facts are folded. The text facts (`bankbook_text_set`, `recon_text_set`) are emitted by no module and come only
  from stored logs.
- Ruling BM1 for the other subsystems: through slots 3 to 9, bound by Money, `money.ledger_entry_added`,
  `entry_voided`, `count_recorded` and `money.sales_receipt_set`, `night_totals_set`, `night_totals_dropped`,
  `taken_up_to` (the cash and fiscal rules read them) have a handler whose only emit is a wake of 1, and nothing behind
  a pending wake of 1. The invoice facts and the Venue copies enter no rule of this module since the closed-month-changed
  rule moved to `books.monthchange`; they post nothing here. The `*_rejected` kinds only count and are not bound.

`tests/monthcheck_wake_test.c` covers these rules. The kit (`tests/monthcheck_bench.c`) judges every step against
`monthcheck_need`, with the 7 BM1 kinds as cross kinds and a foreign catalog that holds the 7 bound entries
(`tests/monthcheck_foreign.c`); the direct harness (`tests/monthcheck_world_out.c`) keeps wakes apart from outputs.

## The closed-month-changed rule

Lead ruling 2(b) on P744 split the fifth rule (a closed month whose figures differ from those stored at close, raised
as `BOOKS_NOTIFY_CLOSED_CHANGED`) out of this module into `books.monthchange` (`systems/money/books/monthchange`), so
that each module stays under 2,000 code lines. This module keeps the four other rules (statement, fiscal report,
unmatched, month open) and the kinds 4097 to 4100 of the notify facts; `monthcheck_month_changed(inputs, month)` is the
comparison the rule uses, public so that `monthchange` reads the same figures.

## The close

A call that does not hold (tool, caller, ticket reserve, arguments, address) gets no answer. Otherwise the first
failure is the reason:

1. `reserved` set: `BAD_FIELD`;
2. `monthend_close_check` says `BAD_FIELD` (person, time), `BAD_MONTH` or `ALREADY`;
3. the checklist cannot be computed: answered `BROKEN`;
4. every item is before the books: `BAD_MONTH`;
5. an item 1..8 is neither done nor waived: `NOT_MARKED`, with the items in `not_ready` (bit 0 is item 1);
6. `monthend_close_check` says `TOO_EARLY` or `FULL`;
7. the figures cannot be computed: answered `BROKEN`;
8. else `books.monthend_closed` with the person and the figures, answered `DONE`.

A refusal emits `monthend_rejected_of(BOOKS_REQUEST_MONTHEND_CLOSE, month, reason, 0)` and answers `REFUSED`. Once
the checklist is computed, the answer carries the first day the month can be closed in `ready_day`.

## Stored values (T1)

Every count read from another module's state is capped at its array, every sum saturates, and a checked add or
subtract that would overflow makes the item unknown. The fuzz target (`monthcheck_fuzz`) folds bank, fiscal, month,
match and outside-money records with extreme values through the real modules before it delivers ticks, refusals and
closes, and checks the raise book and every answer against a plain-C model in `tests/monthcheck_fuzz_model.c`.

## The two invoice-month rules (ruling BT2)

`monthcheck_invoice_month` is the month of the figures stored at close: the tax day, else the invoice's date (the issued
day, else the day it was found). `monthcheck_invoice_month_issued` is the old `closetool` rule used by the profit and
loss reply and the supplier class lists: the tax day, else the issued day; an invoice with neither is in no month (0,
which no real month equals). They differ only for an invoice with no tax day and no issued day whose found day is in
2000 to 2099 (`the_two_month_rules_differ_only_without_tax_and_issued_day`). The port carries the difference over; making
them one rule is for the owner after phase 6.

`monthcheck_invoice_counted(slice, invoice, month)` is the old `closetool_counted_invoice`: the invoice is read (not new,
unreadable, not an invoice or skipped), its kind is not proforma, and `monthcheck_invoice_month_issued` is the month asked.
The profit and loss view and the export view use it.
