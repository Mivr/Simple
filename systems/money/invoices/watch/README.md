# invoices.watch

The unpaid-invoice watch of the `invoices` subsystem of the `money` system (`plan/wave5/port.md` section 4.5, the
invoices rows, D13, D38 to D41, and the T646b row of section 11.4). On every `invoices` tick it raises at most one
`INVOICE_UNPAID` notification through Front's `notify`, as the old `invoices_tick` (`systems/club/invoices/invoices/
src/invoices_tick.c`) did, and it keeps its own book of what it raised: a forward with an answer from another system,
shape C of `port.md` 4.1, as `bank.payreq` (T645c) and `staff.labourwatch` (T613b).

| Part | Content |
|---|---|
| module name | `invoices.watch`; descriptor `watch_module` (`src/watch_glue.c`) |
| handles | `invoices.clock_tick` (`INVOICES_CLOCK_TICK`); the routed `rt.step_refused` (kind 0); `rt.started`; `notify.opened` and `notify.rejected` (slots 1, 2); `invoices.answered_files`, `invoices.answered_list`; the kinds that change what the watch reads (see "The wake") |
| emits | `notify.raise` (slot 0, at most one per tick); `invoices.raise_refused` (at most one per refusal); `invoices.clock_wake` (one per handler; the clock takes the least) |
| slots | 0 `notify.raise`, 1 `notify.opened`, 2 `notify.rejected` (resolved through `money.foreign`, T650a); 3 to 7 bound by Money to `bank.payreq_added`, `payreq_payment_marked`, `payreq_cancel_recorded`, `money.ledger_entry_added`, `ledger_entry_voided` |
| selector | `invoices.watch_raises` (`watch_raises`, 1,552 bytes): folds own `notify.raise`, `notify.opened`, `notify.rejected`, own `invoices.raise_refused`; `rt.started`, `invoices.clock_tick` and own `invoices.clock_wake` for `wake_s` |
| reads | `invoices.watch_raises`; the system-scope `money.invoices` (T642d), `money.bank` (T642c), `money.ledger_shared` (T642b) |
| state | `watch_state`, the one selector; a scratch of one `watch_raises` (the book after the step's own records, for the wake) |

The module is pure: no writable data, no I/O, no allocation, no recursion, and no call into another module but the
selector functions of the three shared books. It holds no deadline (D39): it compares the local day of the tick with
the invoice's days (data), as the old tick did.

## The watch

A tick decides only when its time is known and its seconds lie in 1..4,294,967,295 (the old `now_utc` check), all four
reads are there and the pending table has a free slot. With `today` the local day of the tick (offset 7,200 seconds),
the lowest invoice id for which all of these hold is raised, and the scan stops there:

1. `money_invoices_should_notify` with a link the module builds (T642d): effective state `read`, kind invoice or debit
   note, a known due day that `today` is after, not before the invoice's own found day, at most 60 days ago, and the
   pay state `UNPAID`;
2. the pair (`INVOICE_UNPAID`, invoice) is neither raised nor pending in the book.

The link: for an invoice paid by a request, the request's status in `money.bank` (`requested`, `paid`, `cancelled`,
else unknown); for one paid by a ledger entry, whether `money.ledger_shared` holds the entry and it is not voided.

`notify.raise`: kind `INVOICE_UNPAID` (0x0E01), night 0, amount `money_invoices_gross_cents` (the euro gross), subject
the invoice id (4 bytes little-endian, 12 zero bytes), title `Unpaid invoice <number>` or `Unpaid invoice #<id>` when
the invoice has no number, built in a 48-byte buffer, cut to 32 bytes on a UTF-8 character boundary (a malformed byte
counts as one), then ended at its first zero byte when only zero bytes follow it. A title that is then not printable
UTF-8 (a byte below 0x20, 0x7F, a malformed sequence, or a zero byte with something after it) raises nothing in that
tick, and the scan stops there as the old `invoices_tick` returned after its failed `notify_raise_make`.

## The book (shape C, D13, D40)

`watch_raises` holds one raised bit per invoice id (1..8,192), 32 pending raises `{seq, invoice, kind, used}` and two
counts.

| Fold | Effect |
|---|---|
| own `notify.raise` | the invoice pending with the record's `seq` (its slot again if already pending); no free slot counts `n_pending_full` |
| `notify.opened` | the invoice raised, whether or not it was pending (the converter delivers opened notifications for old raises, port 7.2), and its pending slot freed |
| `notify.rejected` | the pending slot freed: the next tick raises again while the invoice is still unpaid |
| own `invoices.raise_refused` | the pending slot freed |

A record of another kind is not this module's and changes nothing; an `INVOICE_UNPAID` record whose subject is not an
id in 1..8,192 with 12 zero bytes counts `n_ignored`. Counts saturate. A routed `rt.step_refused` with `origin_seq` not
0, `origin_system` this system and a pending `INVOICE_UNPAID` raise of that `seq` with an id in range is answered by
one own `invoices.raise_refused {subject, kind}` and nothing else (D40); every other refusal answers nothing. A refused
tick step drops the raise and its fold, so the book is as before and the next tick raises again.

## The wake (P745, `perf-ticks.md` K)

`watch_need(world, time)` is the need of rules M2 to M9: none without one of the four reads, with a full pending
table, or with a time outside 1 to 4,294,967,295 seconds; 60 seconds for an unknown time; 1 when the watch would raise
now (`watch_next_raise`, the choice the tick makes: the lowest unpaid invoice, and only when its title is printable);
else the data time to the next local midnight, at most 3,600 seconds. The probe is `watch_clock_probe` on
`invoices.watch_raises`, `wake_s`.

- A tick raises what is owed and posts the need of the book after that raise (the scratch copy).
- `rt.started` posts the need.
- `notify.opened`, `notify.rejected` and the refusal answer post the need of the book after their own fold, only
  below the pending wake (M9); a rejected raise is owed again and posts 1.
- Every `invoices` request but `set_payment` ends with one `invoices.answered_files` or `invoices.answered_list`; its
  handler runs after the step's `money.invoices` facts are folded and posts the need then.
- Every other kind that changes a read the need takes (ruling BM1) has a handler whose only emit is a wake of 1, and
  nothing behind a pending wake of 1: `invoices.payment_set` (`set_payment` has no answer); the bound `bank.payreq_added`,
  `payreq_payment_marked`, `payreq_cancel_recorded` (the request states the watch reads) and `money.ledger_entry_added`,
  `ledger_entry_voided` (the entries it reads). The card, sales and count facts of those books are not read.

## Values read from state (ruling T1)

A subject, a pending slot's id and a raised bit's id are checked against 1..8,192 before they index the bit set; a
pending slot is taken when `used` is not 0, whatever the value, and answered only when its kind and id are valid; the
invoice count, texts, days and amounts are read through `money.invoices`' clamping selectors, the request and the entry
through those of `money.bank` and `money.ledger_shared`. The only arithmetic on stored values is the two saturating
counts.

## Old cases

| Old test | Here |
|---|---|
| `invoices_tick_test` (all eight cases, names kept) | `tests/watch_tick_test.c`. Where the old fixture put the raise into the notify slice (`invfx_tick_open`), the new test folds Front's `notify.opened` for what was raised (`bench_open_raised`, `bench_tick_open`). The old checks of `h.corr` and `mono_ms` have no counterpart (the head carries the time); "nothing without slices" drops the reads through the direct path; "a non-tick event" cannot reach the handler, which is bound to the tick kind only |
| `invoices_hub_test`: `each_tick_opens_one_notification_and_never_twice`, `a_requested_payment_waits_and_a_cancelled_one_is_raised` | `tests/watch_hub_test.c`, with the request's status preset in `money.bank` (`payreq` is another subsystem) |
| `invoices_notify_test` (the date and pay rules) | T642d's `money_invoices_notify_test`; the rules as the watch applies them again in `tests/watch_time_test.c` |
| the other old invoices tests | `money.invoices` (T642d) and `invoices.invoices` (T646a) |

## Decisions where the contract is silent

- The raised set is a bit per invoice id, as `payreq` keeps one per request: the subject of this kind is the id alone.
- Nothing is raised while the 32 pending slots are full, as `payreq` and `labourwatch`.
- An `opened` record marks the invoice raised even when it was not pending (T645c's rule).
- A title that fails the old title check stops that tick's scan with nothing raised, as the old code did, rather than
  trying the next invoice (parity over a fix; `a_number_not_printable_raises_nothing_in_that_tick`).
- Two required test names over 64 characters are shortened as T645c did (`a_rejected_raise_is_raised_again_later_while_
  the_finding_holds`, `a_reply_it_does_not_know_still_completes_the_conversation`).

## Tests

| File | Covers |
|---|---|
| `tests/watch_bench.c`, `_world.c`, `_out.c` | the kit: the module, a refuser on `notify.raise`, the real `money.invoices` (facts folded as the old fixture made them), stand-ins for `money.bank` and `money.ledger_shared` (preset); the kit judges the posted wake against `watch_need` after every step, with `invoices.payment_set` and the five bound kinds as cross kinds |
| `tests/watch_foreign.c` | Money's foreign catalog with the five bound entries appended, as Money's binds place them |
| `tests/watch_direct.c` | the real module in a plan of Money's five subsystem catalogs with the three real shared modules; its handlers called with the plan's view and a sink that checks every record against its catalog entry and emit row |
| `tests/watch_module_test.c` | wiring, slots, reads, emit rows, state layout |
| `tests/watch_tick_test.c`, `watch_hub_test.c` | the old cases |
| `tests/watch_raise_test.c` | shape C: one per tick, pending, rejected, the routed refusal (answered, forwards nothing, the book's `seq`, a second one, one never forwarded, another system), the refused step, T4's replies, a full pending table |
| `tests/watch_wake_test.c` | the need (next rule at most 3,600, midnight, unknown time 60, a raise owed 1, an unprintable title owes nothing), `rt.started`, the tick, a rejected raise, a payment link, a ledger void and a bank change behind a wake of 1 (BM1), a list answer, the probe |
| `tests/watch_time_test.c` | data times (D11): an older step, an unknown time, the day boundaries, the 60-day window, the found day, kinds, links, a time past the old 32-bit range |
| `tests/watch_stored_test.c`, `watch_limits_test.c` | T1: refold, strays in a full book, saturation, bad pending slots (another kind, `seq` 0), counts past the caps, text slots past the pool, titles that are not printable, days, links and amounts at their limits |
| `tests/watch_fuzz.c` with `watch_model*.c`, `watch_fuzz_input.c` | up to 12 stored records with extreme fields or overdue shapes with random links placed in the books (or a full pending table) or folded straight into the book (checked against the model after each fold), then a tick at an extreme or near time or a routed refusal, through the direct path against a plain C model written from the old tick; one input in 8 folds up to 13 records through the kit, `stored` on and off. The model re-implements the date, pay, title and book rules; it reads the books through `money.bank`'s and `money.ledger_shared`'s selectors and the amount through `money_invoices_gross_cents`, never through this module |
