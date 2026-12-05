# books.monthcheck

The domain module of the `books` subsystem of the `money` system that works out the month-end checklist, the figures
of a month and the notifications about them, and answers the close of a month (`plan/wave5/port.md`, the T647e row;
rulings T1, T4; the raise as T613b). It replaces the checklist, the figures, the watch and the close tool of the old
module `systems/club/books/monthcheck` and `closetool_close.c`. The bank book and the months are no longer folded
here: they are read from `books.bankbook` and `books.monthend`, and the close rule is `monthend_close_check`.

| Part | Content |
|---|---|
| module name | `books.monthcheck`; descriptor `monthcheck_module` (`src/monthcheck_glue.c`) |
| selector | `books.monthcheck_raises`: `monthcheck_raises`, 43,336 bytes (a raised bit per kind and subject, 32 pending raises) |
| folds | `notify.raise`, `notify.opened`, `notify.rejected` (slot kinds), `books.raise_refused` |
| handles | `books.clock_tick` (at most one `notify.raise`), `rt.step_refused` (at most one `books.raise_refused`), `books.monthend_close` (`books.monthend_closed` or `books.monthend_rejected`, then `books.answered_status`) |
| reads | its raises, `books.book`, `books.months`, `books.matches`, `books.fiscal`, `money.ledger_shared`, `money.invoices`, `money.sales_shared`, `money.venue` |
| public functions | `monthcheck_check`, `monthcheck_figures`, `monthcheck_first_month`, `monthcheck_month_index`, `monthcheck_raised`, `monthcheck_waiting` |

The module is pure: no writable data, no I/O, no allocation, no recursion. Time is the head's: `head->time_us / 1,000,000`, and an unknown time is 0.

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
