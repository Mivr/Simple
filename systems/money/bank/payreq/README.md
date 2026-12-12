# bank.payreq

The payment request module of the `bank` subsystem of the `money` system (`plan/wave5/port.md` row T645c). It decides
the three typed payment request calls, predicts what Invoices will do with the invoices a request names, keeps the
reasons changed alone (`bank.payreq_reason_set`, T642c), and raises the bank's two notifications through Front as
shape C (D13, D40, AE5, AE6). It replaces `payreq_react`, the reason part of `payreq_react_reason`, `bank.watch`
(`payreq_watch.c`) and the request side of `banktool`. **Nothing here moves money.**

| Part | Content |
|---|---|
| module name | `bank.payreq`; descriptor `payreq_module` (`src/payreq_glue.c`) |
| handles | `bank.payreq_request`, `bank.payreq_mark_paid`, `bank.payreq_cancel`; `bank.clock_tick`; `rt.step_refused`; `rt.started`; `notify.opened` and `notify.rejected` (slots 1, 2); own `bank.answered_requests`; the kinds that change what the watch reads (see "The wake") |
| emits | `bank.payreq_added`, `payreq_payment_marked`, `payreq_cancel_recorded`, `payreq_rejected`, `answered_requests`, `raise_refused`; `invoices.set_payment` (absolute kind, scope 4); `notify.raise` (slot 0); `bank.clock_wake` (one per posting handler; the clock takes the least) |
| slots | 0 `notify.raise`, 1 `notify.opened`, 2 `notify.rejected` (resolved through `money_foreign`); 3 `money.sales_receipt_set`, 4 `sales_night_totals_set`, 5 `sales_night_totals_dropped`, 6 `sales_taken_up_to`, 7 `sales_rejected` (bound by Money to the `money` subsystem's kinds) |
| selectors | `bank.payreq_raises` (`payreq_raises`, 5,352 bytes): folds `notify.raise`, `notify.opened`, `notify.rejected`, `bank.raise_refused`; `rt.started`, `bank.clock_tick` and own `bank.clock_wake` for `wake_s`; `bank.payreq_reasons` (`payreq_reasons`, 49,160 bytes): folds `bank.payreq_reason_set` |
| reads | `bank.payreq_raises`; the system-scope `money.bank` (T642c), `money.invoices` (T642d), `money.ledger_shared` (T642b), `money.sales_shared` (T642a); the gap through `cardpay_gap` of `bank.cardpay` (T645a) |
| state | `payreq_state`, 54,512 bytes; a scratch of one `payreq_raises` (the book after the step's own records, for the wake) |

The module is pure: no writable data, no I/O, no allocation, no recursion, and no call into another module but the
selector functions of the four shared books. The requests themselves live in `money.bank`, folded from the external
facts this module emits.

## Requests

A request whose `call` is outside its catalog ranges is dropped with no answer (AF2, as `money.ledger` drops one).
Without the `money.bank` view a request is answered `BROKEN` with refusal `NOT_RECORDED`. Every other request ends
with one `bank.answered_requests`, emitted last; a refused one is preceded by `bank.payreq_rejected` (request, command
ordinal, reason) and answered `REFUSED` with `module_reason` set and `refusal` 0: the view names the text.

| Call | Checks, in order (the old `payreq_react` order) | Done |
|---|---|---|
| `request` | `BAD_FIELD`: person 0, `reason_len` outside 1..140 or not the tail, more than 16 invoices, a reserved byte; `BAD_IBAN`: length outside 15..34, a byte after it, the ISO 13616 check (`argcode_iban_valid`); `BAD_AMOUNT`: outside 1..10,000,000; `BAD_DATE`: time unknown or below one second, due day outside 10957..47481 or before the local day of the step; `FULL`: 2,048 requests held, or `money_bank_reason_room` below `reason_len` (BF1) | `payreq_added` (request = count + 1, the reason as its tail), one `invoices.set_payment` per named invoice id inside 1..8192 (paid by request, reference the new request, person, no note), the answer echoing the request with the reason and `link_reasons` |
| `mark_paid` | `BAD_FIELD`: person 0; `UNKNOWN`: no such request; `NOT_REQUESTED`: not open; `BAD_DATE`: time unknown, paid day out of range or after the local day of the step | `payreq_payment_marked` (paid by person, no transaction), the answer with request and paid day |
| `cancel` | `BAD_FIELD`: person 0 or reserved not 0; `UNKNOWN`; `NOT_REQUESTED`; `BAD_DATE`: time unknown | `payreq_cancel_recorded`, the answer |

The local day is `eutime_local_day(seconds, 7200)`. An answer echoes a request above 2,048 as 0 and a day outside
0..47481 as 0, so that the answer stays inside its catalog ranges.

### The link prediction (for T646a)

`link_reasons[i]` is what the Invoices handler of `invoices.set_payment` will decide for `invoices[i]`, read from the
books of this step. T646a must decide the same, or this table changes with it:

| Invoice | Prediction |
|---|---|
| id 0 or above 8192 (no `set_payment` is sent), or no record | `INVOICES_REJECT_UNKNOWN` 4 |
| already paid by this new request | 0 |
| not `READ` (`money_invoices_state_of`), or a credit note | `NOT_PAYABLE` 8 |
| `money_invoices_link_live`: paid by an open or paid request (`money.bank`), by a ledger entry that exists and is not voided (`money.ledger_shared`), or elsewhere | `ALREADY_LINKED` 10 |
| otherwise | 0 |

## The watch and its raises (shape C)

On `bank.clock_tick` with a known time of 1 to 4,294,967,295 seconds and a free pending slot, the module raises at
most one notification, the old watch's choice:

- `PAYMENT_OVERDUE` (0x0C01) for the lowest open request whose due day is before today, title `Payment <r> overdue`,
  the request's amount, night 0, subject the request number (4 bytes little-endian, 12 zero bytes); else
- `CARD_GAP` (0x0C02) for the oldest night of the last fourteen (tonight − 14 to tonight − 1) that is final in both
  `money.bank` and `money.sales_shared`, has a record on one side, and whose Viva amount minus the fiscal card total
  is above 100 cents (`cardpay_gap`, T645a); title `Card gap YYYY-MM-DD`, the gap as the amount, the night, subject
  the night. A difference outside the int64 range saturates (`cardpay_difference`).

A pair (kind, subject) is skipped when it is raised (its bit is set) or pending. `bank.payreq_raises` holds the
raised bits (one per request, one per night of 10957..47481) and 32 pending slots `{seq, subject, kind}`:

| Fold | Effect |
|---|---|
| own `notify.raise` | the pair pending with the record's `seq`; a full table counts `n_pending_full` |
| `notify.opened` | the pair raised and its pending slot freed, whether or not this module raised it (the converter delivers the derived raised set, port 7.2 and 7.3) |
| `notify.rejected` | the pending slot freed: the next tick raises again while the finding holds |
| own `bank.raise_refused` | the pending slot freed |

A routed `rt.step_refused` whose `origin_seq` is a pending raise of this system number is answered by one own
`bank.raise_refused {subject, kind}` and nothing else (D40); any other refusal answers nothing. A subject of another
kind is ignored; a bank kind with a subject outside its range counts `n_ignored`.

## The wake (P743, `perf-ticks.md` K)

`payreq_need(world, time)` is the need of rules M2 to M9: none without `bank.payreq_raises` or `money.bank`, with a
full pending table, or with a time outside 1 to 4,294,967,295 seconds; 60 seconds for an unknown time; 1 when the
watch would raise now (`payreq_next_raise`, the choice the tick makes); else the data time to the next local midnight
(an overdue request) or the next night start at noon (a card gap), at most 3,600 seconds. The probe is
`payreq_clock_probe` on `bank.payreq_raises`, `wake_s`.

- A tick raises what is owed and posts the need of the book after that raise (the scratch copy).
- `rt.started` posts the need.
- `notify.opened`, `notify.rejected` and the refusal answer post the need of the book after their own fold, only
  below the pending wake (M9); a rejected raise is owed again and posts 1.
- Every request ends with one own `bank.answered_requests`; its handler runs after the step's `money.bank` facts
  are folded and posts the need then, so the requests themselves post nothing.
- Every other kind that changes a read the need takes (ruling BM1) has a handler whose only emit is a wake of 1, and
  nothing behind a pending wake of 1: `bank.cardpay_sale_set`, `cardpay_taken_up_to`, `cardpay_rejected` (too old
  marks a night refused); the `money` subsystem's `sales_receipt_set`, `sales_night_totals_set`,
  `sales_night_totals_dropped`, `sales_taken_up_to`, `sales_rejected`. `bank.payreq_rejected` only counts and is not
  bound; the request facts are covered by the answer.

## Reasons changed alone (T642c, BF1)

`bank.payreq_reasons` holds 2,048 slots `{at, len, held}` and a 32,768-byte pool. A `bank.payreq_reason_set` with a
request in 1..2,048, a text of 1..140 bytes equal to its tail and reserved 0 is stored once (the same text again takes
nothing); one that does not fit the pool marks the request's reason missing and counts `n_refused`, as does one with a
bad field. `payreq_reason_of(reasons, bank, request)` gives the held reason, else the reason `money.bank` holds;
`payreq_reason_missing` says whether it is incomplete. A stored slot outside the pool gives no text.

## Values read from state (ruling T1)

Every stored index, count and size is checked before use: subjects against their ranges before they index a bit, a
pending slot's pair before a refusal is answered, a reason slot's `offset` and `len` against the pool, the books'
counts through their own clamping selectors.

## Old cases

| Old test | Here |
|---|---|
| `payreq_request_test` (every case) | `payreq_request_test.c`; `wrong_inputs_produce_nothing` is the catalog's check in the kit and `a_request_whose_call_is_out_of_range_is_dropped` |
| `payreq_capacity_test` (every case) | `payreq_capacity_test.c`; the last request "takes its reason" as the tail of `payreq_added` |
| `payreq_close_test` (every case) | `payreq_close_test.c`; `a_wallet_payment_keeps_its_transaction` is the wallet's (T642c folds it) |
| `payreq_reason_test` (parts and order) | the reason now arrives whole in the request's tail; `payreq_reason_test.c` holds the reason set alone |
| `payreq_watch_test` (every case) | `payreq_watch_test.c`; the raise itself in `payreq_raise_test.c` |
| `payreq_hub_test` | `payreq_hub_test.c` |
| `payreq_fold_test`, `payreq_select_test`, `payreq_replay_test`, `payreq_layout_test` | the shared `money.bank` (T642c) and the catalog; `refold_gives_the_same_state` here |

## Tests

| File | Covers |
|---|---|
| `tests/payreq_bench.c`, `_world.c`, `_books.c`, `_out.c`, `_sales.c` | the kit: a variant of the module without the `invoices.set_payment` row (the kit holds one subsystem), stand-ins for the three books of other subsystems (preset), the real `money.bank`, and a refuser on `notify.raise`; a foreign catalog with the five sales entries for the slots; the kit's need hook judges every step against `payreq_need`, with the BM1 kinds as cross kinds |
| `tests/payreq_direct.c` | the real module in a plan of Money's five subsystems with the four real books; its handlers called with the plan's view and a sink that checks every record against its catalog entry and emit row |
| `tests/payreq_module_test.c` | wiring, slots, reads, emit rows, state layout |
| `tests/payreq_request_test.c`, `_link_test.c`, `_close_test.c`, `_capacity_test.c` | the three calls and the link prediction |
| `tests/payreq_reason_test.c` | the reasons |
| `tests/payreq_watch_test.c`, `_raise_test.c`, `_hub_test.c` | the watch, shape C and the T4 replies, a day of ticks |
| `tests/payreq_stored_test.c` | T1 and `refold_gives_the_same_state` |
| `tests/payreq_wake_test.c` | the need (next rule at most 3,600, noon, midnight, unknown time 60, a raise owed 1), a request, the tick, a rejected raise, a card payment and a sales change (BM1), the probe |
| `tests/payreq_fuzz.c` with `payreq_model*.c`, `payreq_fuzz_input.c`, `payreq_fuzz_world.c` | up to 12 stored records with extreme fields placed in the books, then one call, tick or refusal through the direct path against a plain C model; or up to 12 stored folds and one more through the kit, the state compared with the model's |
