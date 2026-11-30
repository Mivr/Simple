# banktool: the bank tools (card income, the Viva wallet, payment requests)

The tool module of the `bank` subsystem: toolset `bank` with six tools, exposed by the root as the actions of the
`bank` family (`plan/wave3/families.md`; the layer strips `action`, so each parser refuses it like any unknown
argument). The contract is `plan/wave3/bank.md` section 9 on top of `plan/wave3.md` (rulings 1, 2 and 4) and
`plan/wave2.md` section 8. Nothing here moves money: the only commands are `payreq.request`, `payreq.put_reason`,
`payreq.mark_paid`, `payreq.cancel` and `invoices.set_payment`.

| # | tool | flags | does |
|---|---|---|---|
| 0 | `get_card_income` | read-only | one night in detail (`date`) or one line per night (`from_date`/`to_date`, default the last 7 nights) |
| 1 | `get_wallet` | read-only | balances, saved beneficiaries, wallet transactions when they can be read |
| 2 | `request_payment` | 0 | records a request and links its invoices; shows what to enter in the Viva app |
| 3 | `list_payment_requests` | read-only | requests newest first by `status`, or one (`request_id`) with what to enter |
| 4 | `mark_payment_paid` | 0 | records that an open request was paid in the app |
| 5 | `cancel_payment_request` | destructive | cancels an open request |

## Context and slices

`banktool_ctx_t` holds the bound `club_env_t`, `invoice_requests` (its status function wraps `payreq_status`; its
context is the payreq slice, set at each call) and the working memory of one call. The slices are read at call time
with `club_slice`: cardpay, wallet, payreq, payreq texts, sales, people, invoices and ledger. When one is missing every
tool answers `the bank tools are not available.` (`is_error` true) before reading its arguments.

## Arguments

Checked before anything is submitted, one error line each, in this order: `arguments: give a JSON object.`; `unknown
argument: <name>.` (cut to 64 bytes on a character boundary); then each tool's own in schema order with the texts of
bank.md 9.1. A date that does not parse (or lies outside 2000-01-01..2099-12-31) gets the generic date text; a
`due_date` or `paid_date` that parses but lies outside its window gets that argument's own text. `request_payment`
checks the beneficiary choice first (exactly one of `beneficiary_id` and `iban`), then amount, reason, due date and
invoice ids (format, then existence). An IBAN has its spaces removed and its letters upper-cased before
`wallet_iban_ok`.

## `request_payment`: refused before submitting

After the arguments, in this order, nothing submitted on a refusal: the saved beneficiary is `GONE`; then, for every
invoice in the order given, its pay state (`invoices_pay_state`: not payable, already in request `paid_ref`, already
paid); then, for every invoice, its IBAN (none valid, or not the request's IBAN); then a full request list. Only then
it submits the request, the reason in parts (stopping at the first part not answered) and one `invoices.set_payment`
per invoice. A link refused all the same (rejection or failed submit) is a warning and the next one is tried; a
reason not recorded completely is a warning too. A link to a cancelled request or a voided cash entry is dead, so such
an invoice is unpaid and is linked to the new request.

## Text budget

No answer is longer than 24,000 bytes; lines stop at a record boundary with 128 bytes kept for the closing line.

- One night: the Viva payments without a receipt are listed from `offset` as many as fit together with their
  suggested till lines; the rest is announced with `<k> more not shown; call again with offset <n>.`. The receipts
  without a Viva payment fill what is left; when they do not all fit, `<k> more receipts without a Viva payment not
  shown.` closes their list.
- `list_payment_requests`: at most 50 requests per answer (`offset` fetches the next ones).
- `get_wallet`: the transactions (at most 50) are measured first; saved beneficiaries that do not fit end with
  `<k> more saved beneficiaries not shown.`.

## Choices where the contract leaves room

- Counts use the singular for one (`in 1 payment`, `1 open payment request.`, `1 wallet`).
- A night without any record answers `no card payments on either side.`, or `not started.` when it lies after the
  current night; nothing else is printed for it.
- A list without dates covers the current night and the six before it. `from_date` alone runs six nights on, but not
  past the current night when it starts on or before it; `to_date` alone starts six nights earlier.
- `list_payment_requests` with `status` `all` says `<n> payment requests.`; an empty list says `No <status> payment
  requests.`.
- `get_wallet` without dates shows the newest 50 transactions and names the local days from the oldest shown to
  today; a missing name is shown as `-`; no saved beneficiary gives `Saved beneficiaries: none.`.
- The beneficiary shows `(saved as <name>)` only when the name differs from the friendly name, in line R and in the
  block of what to enter alike.
- `mark_payment_paid` and `cancel_payment_request` refuse a request that is not open before submitting; a
  `NOT_REQUESTED` rejection of an open request (possible only from a faulty sink) is reported as an invalid change.

## Layout

`src/banktool.c` the tool table, descriptions, schemas, binding and the call wrapper; `src/banktool_text.c` money,
dates, times, names and ids; `src/banktool_args.c` shared argument parsing; `src/banktool_submit.c` submitting and
reading the answer; `src/banktool_line.c` line R and the block of what to enter; `src/banktool_card.c`,
`src/banktool_night.c`, `src/banktool_unmatched.c` card income; `src/banktool_wallet.c`; `src/banktool_request_args.c`
and `src/banktool_request.c`; `src/banktool_list.c`; `src/banktool_close.c` (mark paid, cancel).

Tests run every module of the bank, invoices, money and people subsystems through the real hub with the fixture
`tests/bkfx.c` (hub, fake sink that counts, fails, forges or silences commands) and `tests/bkfx_world.c` (invented
sales, receipts, beneficiaries, invoices and cash entries). `banktool_fuzz` feeds argument JSON to all six tools.
