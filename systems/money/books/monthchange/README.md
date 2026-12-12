# books.monthchange

The domain module of the `books` subsystem of the `money` system that raises the closed-month-changed notification: a
month closed with stored figures whose figures, worked out again from today's books, differ. Lead ruling 2(b) on P744
split this rule out of `books.monthcheck` so that each module stays under 2,000 code lines; the rule, its title, its
subject and its window are the ones `monthcheck` had (the fifth rule of the old `systems/club/books/monthcheck` watch).

| Part | Content |
|---|---|
| module name | `books.monthchange`; descriptor `monthchange_module` (`src/monthchange_glue.c`) |
| selector | `books.monthchange_raises`: `monthchange_raises`, 38,544 bytes (a raised bit per month and close, 8 pending raises, `wake_s`) |
| folds | `notify.raise`, `notify.opened`, `notify.rejected` (slot kinds; only `BOOKS_NOTIFY_CLOSED_CHANGED`, 4101), `books.raise_refused`; `rt.started`, `books.clock_tick` and own `books.clock_wake` for `wake_s` |
| handles | `books.clock_tick` (at most one `notify.raise`, then the wake), `rt.step_refused` (at most one `books.raise_refused`, then the wake); `rt.started`, `notify.opened`, `notify.rejected` (the wake); the six `books.answered_*` kinds and 19 kinds of other subsystems that change a read (see "The wake") |
| slots | 0 `notify.raise`, 1 `notify.opened`, 2 `notify.rejected`; 3 to 13 the facts of `money.ledger_shared`, `money.invoices` and `money.sales_shared`, bound by Money (`MONTHCHANGE_BIND_*`) |
| state | `monthchange_state`, 38,544 bytes; a scratch of one `monthchange_raises` (the book after the step's own record, for the wake) |
| reads | its raises, `books.book`, `books.months`, `books.matches`, `books.fiscal`, `money.ledger_shared`, `money.invoices`, `money.sales_shared`, `money.venue` (the same reads as `monthcheck`) |
| public functions | `monthchange_raised`, `monthchange_waiting`, `monthchange_need`, `monthchange_need_view`; the figures come from `monthcheck_month_changed`, the month bytes of a subject from `monthcheck_subject_month` |

The module is pure: no writable data, no I/O, no allocation, no recursion. Time is the head's: `head->time_us / 1,000,000`, and an unknown time is 0.

## The rule

On a tick of known time, the three months before the current local month are looked at, oldest first. A month is owed
when `books.months` holds it closed, it is neither raised nor waiting for the same close, and `monthcheck_month_changed`
says its figures differ from those stored at close. The first owed month is raised with the title `Closed month
YYYY-MM changed`, amount 0, night 0. The subject is the month's first day (4 bytes, little endian) and the number of
closes at byte 4, the rest zero: a month reopened and closed again is a new subject. A full pending table raises
nothing; `notify.opened` marks the subject raised, `notify.rejected` and an answered refusal free it, so it is owed
again. A refused raise of this module (`rt.step_refused` on a step whose raise it emitted) is answered with
`books.raise_refused` naming the kind and subject.

## The wake (P744, `perf-ticks.md` K)

`monthchange_need(world, time)` is the need of rules M2 to M9: none without the raises or any read, with a full pending
table, or with a time outside 1 to 4,294,967,295 seconds; 60 seconds for an unknown time; 1 when a month is owed now
(the choice the tick makes); else the data time to the next local midnight, at most 3,600 seconds. The probe is
`monthchange_clock_probe` on `books.monthchange_raises`, `wake_s`.

- A tick raises what is owed and posts the need of the book after that raise (the scratch copy).
- `rt.started` posts the need.
- `notify.opened`, `notify.rejected` and the refusal answer post the need of the book after their own fold, only
  below the pending wake (M9); a rejected or refused raise is owed again and posts 1.
- Every `books` fact the need reads comes from a request whose last record is a `books.answered_*`; a handler on each
  posts the need after the step's facts are folded (a close by `monthcheck` ends in `books.answered_status`).
- Ruling BM1 for the other subsystems: the 11 bound facts (`money.ledger_entry_added`, `entry_voided`,
  `invoices.file_added`, `reading_set`, `corrected`, `marked`, `payment_set`, `money.sales_receipt_set`,
  `night_totals_set`, `night_totals_dropped`, `taken_up_to`) and the 8 Venue copies that the shift pay reads
  (`calendar.event_set`, `event_removed`, `event_series_set`, `staff.shifts_position_set`, `defaults_set`, `row_set`,
  `row_dropped`, `event_frozen`) change the figures, so they lift the wake to 1 while a month of the window is closed,
  or when the time is unknown, and nothing behind a pending wake of 1. A wake on every Venue copy moved the simulated
  D1 polls of the parity cases. A step with two lifted kinds posts two wakes of 1; the clock takes the least.

## Tests

| Target | Covers |
|---|---|
| `monthchange_raise_test` | a changed closed month raised once with its title and subject, nothing for a clean closed month, a month closed again as a new subject, the window of three months, refusals (other seq, other system, own), a rejected raise owed again, other kinds and bad subjects counted as ignored, a full pending table |
| `monthchange_wake_test` | `the_next_rule_wake_is_at_most_3600`, the day change at midnight, `unknown_time_wakes_in_60`, `a_raise_owed_posts_1`, `started_posts_need`, the raising tick, a rejected raise posting 1, a change with and without a closed month in the window, a books answer posting the need it leaves, the probe |
| `monthchange_fuzz` | folds stored bank, fiscal, month, match and outside-money records through the real modules (the `monthcheck` fuzz folds), closes and reopens the months of September to December 2026 with their own figures, folds raises and answers of any kind and subject, and steps ticks, refusals, `books.answered_status` and `rt.started` at any time; checks the raise book after every step against a plain-C model (`tests/monthchange_fuzz_model.c`), every raise (kind, title, a free subject, a closed month of the window with its number of closes), that a tick raises exactly when the need is 1, and through the kit every posted wake |

The kit (`tests/monthchange_bench.c`) runs the module with the real `bankbook`, `recon`, `fiscal` and `monthend` states
and the shared stand-ins, and judges every step against `monthchange_need`; the 19 lifted kinds are its cross kinds only
while a test says a month of the window is closed (`monthchange_bench_window`). The books, ledger and sales states come
from the `monthcheck` world harness (`//systems/money/books/monthcheck:world`, `monthchange_bench_preset_world`).
