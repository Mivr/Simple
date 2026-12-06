# bank.view_requests

The view module of Money's four payment request tools (`plan/wave5/port.md` 4.1, 4.5 and the T645f row; rulings D29, D35, D43,
T1, T3, AE1, BU1): it turns the closing record `bank.answered_requests` of `bank_ask` (T645d) into one `call.reply` of rows
(`lib/view/rows`), with every text of `request_payment`, `list_payment_requests`, `mark_payment_paid` and `cancel_payment_request`
of the old module `systems/club/bank/banktool` (read only). The replies of the two card tools are `view_card`'s (T645e).

| Part | Content |
|---|---|
| module name | `bank.view_requests`; descriptor `view_requests_module` (`src/view_requests_glue.c`) |
| handles | `bank.answered_requests` (`BANK_ANSWERED_REQUESTS`, with its tail: the reason, the other IBAN, or an error text) |
| emits | `call.reply` (`BANK_CALL_REPLY`), exactly one per answer, `conn` the answer's `call.ticket.conn` |
| reads | `money.bank`, `money.invoices`, `money.venue`, `bank.wallet`, `bank.payreq_reasons`, in that order |
| state, selector | none; the module is pure |
| scratch | `view_requests_scratch`, 400 bytes: the 50 request pointers of one page |
| uses | the owners' public functions only (`money_bank_request_of`, `money_bank_requests_list`, `payreq_reason_of`, `payreq_reason_missing`, `money_venue_person_name`, `money_invoices_gross_cents`, `money_invoices_of_request`, `wallet_payee_by_iban`, `wallet_payee_friendly`, `wallet_payee_name`) `lib/view/words` (date, time, euro) and the helper library `bank_lines` (budget limit, `<k> more not shown`, saturating sum, instant hold, account id) shared with `view_card` |

Tools (`VIEW_REQUESTS_TOOL_*`, equal to `BANK_ASK_TOOL_*`): 2 request, 3 list, 4 mark paid, 5 cancel. "Today" is the local day of the head
time (base offset 7,200 s with summer time); an unknown head time counts as second 0. A request is overdue when `today > due_day`.

## What each answer prints

| Outcome | Text | `is_error` |
|---|---|---|
| `READ`, tool 3, `request` 0 | `<n> [open\|paid\|cancelled] payment request(s).` (`No ... payment requests.` for none), then one line per request, newest first, from `offset`, at most 50 and as many as fit the budget, then `<k> more not shown; call again with offset <n>.` | 0 |
| `READ`, tool 3, `request` set | `Request <id>: <state>.`, the request line and, for an open one, `Pay it in the Viva app:` with the pay block | 0 |
| `DONE`, tool 2 | `Requested payment <id>; not paid yet. Pay it in the Viva app:`, the pay block, `Due <date>.`, `Invoices: <ids> (together <sum> EUR).` with a `Warning:` when the sum differs, one `Warning: invoice <id> was not linked: <words>.` per refused link, `When it is paid, call mark_payment_paid with request_id <id>.` | 0 |
| `DONE`, tool 4 / 5 | `Marked request <id> paid on <date>.` / `Cancelled request <id>.` and the request line | 0 |
| `REFUSED`, tool 2 | the refusal text (`Refused: ...; nothing changed.`): beneficiary gone, invoice paid, in another request, not payable, no IBAN, another IBAN, list full (2048), not valid with the module's reason | 1 |
| `REFUSED`, tool 4 / 5 | `Refused: request <id> is already paid on <date>; nothing changed.`, `... already cancelled; ...`, or `Refused: the change is not valid (reason <n>); nothing changed.` | 1 |
| `BROKEN` with `NOT_RECORDED`, tool 2, 4, 5 | `Not requested\|Not marked\|Not cancelled: the change could not be recorded.` | 1 |
| `BAD_ARGUMENTS`, `BROKEN` with a tail | the tail and a line feed | 1 |
| anything else | `the bank tools are not available.` and a line feed (the family's broken text) | 1 |

"Anything else" (ruling T3, every call gets a reply): a tool outside 2..5; an outcome outside the five; a text length unlike the tail;
a `READ` of a tool other than 3 or with a tail; a status above 3, a request or an offset above 2,048, an unknown request;
a `DONE` of tool 2 with an amount outside 0.01..100,000.00 EUR, a day outside 2000..2099, an IBAN of 14 or fewer or 35 or more bytes, more
than 16 invoices or a reason not 1..140 bytes; a `DONE` of tool 4/5 with an unknown request, a tail, or (tool 4) a day outside 2000..2099;
a `REFUSED` whose refusal the tool cannot have or whose fields are invalid; a missing selector or scratch.

## Notes

- One rule in one place: the invoices' total is `money_invoices_gross_cents`, the linked invoices of a request are
  `money_invoices_of_request`, the reason is `payreq_reason_of`; nothing is recomputed. Stored values may be anything (T1): days and times
  are clamped before they print, sums saturate, a stored IBAN length is cut to 34, a stored reason that is missing prints
  `(reason incomplete)`, an unknown stored status prints as cancelled.
- User texts (names, reasons, IBANs) are written as stored (`rows_text`, D43).
- The budget (D29): 24,000 bytes, a request line is kept whole, 128 bytes stay for the `more not shown` line.
- Tests: directed tests for each family (`example`, `close`, `refuse`, `done`, `line`, `broken`, `stored`, `reply`, `exact`), a model
  of the full reply text in plain C (`tests/view_requests_model*.c`, text primitives from `view_card:model`) and the fuzz target
  `view_requests_fuzz`. `tests/mutate.sh` lists the guard mutants; each fails a directed test and the fuzz.
- For T650b (the connector side): the view needs the answer's `invoices` and `link_reasons` in the order the request was made, and the
  head time of the answer step as the clock.
