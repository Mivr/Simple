# money.bank catalog

The subsystem catalog of the `bank` subsystem of the `money` system (scope 3, kinds from 12,288; slot 3 of Money, fixed from
phase 3). Contract: `plan/wave5/port.md` sections 4.1 (the catalog part), 4.5 (bank row and its conversation), 7.2 (bank kinds), D8, D9,
D10, D12, D13, D22, D33, D34, D35, D40, D50, ruling 4.10 (no "when" fields), T1, AT1 and the T640a-e row of section 11.4. The modules
of T645a-f and the shared module `money_bank` (T642c) are built on it.

The old bank subsystem has three event modules (`cardpay`, `wallet`, `payreq`) and one tool family (`bank`, six tools). By D34 the family
of an old fact becomes the first word of its entry (`cardpay.sale_set` is `bank.cardpay_sale_set`).

| Index | Entries | Border | What |
|---|---|---|---|
| 0, 1 | `cardpay_put_sale`, `cardpay_put_taken_up_to` | external | mirror inputs of Outside (D22), no range but the reserved bytes |
| 2 to 4 | `cardpay_sale_set`, `cardpay_taken_up_to`, `cardpay_rejected` | external | the 3 old stored facts |
| 5 to 8 | `wallet_put_balance`, `wallet_put_beneficiary`, `wallet_put_beneficiary_name`, `wallet_put_txn` | external | mirror inputs |
| 9, 12 | `wallet_balance_set`, `wallet_txn_set` | external | facts Outside's copy reads (`wallet_primary`, newest time) |
| 10, 11, 13 | `wallet_beneficiary_set`, `wallet_beneficiary_named`, `wallet_rejected` | internal | the other 3 old wallet facts (D10: set and named stay separate) |
| 14 to 16 | `payreq_request`, `payreq_mark_paid`, `payreq_cancel` | internal | typed requests (D8), each starting with `call_request` |
| 17 to 21 | `payreq_added`, `payreq_reason_set`, `payreq_payment_marked`, `payreq_cancel_recorded`, `payreq_rejected` | `reason_set` internal, the rest external | the 5 old stored facts; `added` carries its reason as its tail |
| 22, 23 | `answered_card`, `answered_requests` | internal | the closing answers, one per view (D35): `view_card` (card income and wallet), `view_requests` |
| 24 | `raise_refused` | internal | `payreq`'s own answer to a routed refusal of its `notify.raise` (D13, D40) |
| 25 to 28 | `clock.tick`, `call.asked`, `call.reply`, `declare.row` | library | listed once, in that library order |

`call.request_2`, `endpoints.verdict` and `notify.*` are in `money.foreign` (T650a), not here.

## Facts

The old payloads of `systems/club/bank/{cardpay,wallet,payreq}/*.h`, field for field, less the "when this happened" fields that 4.10
removes (`payreq` `requested_utc`, `marked_utc`, `cancelled_utc`: the fold reads `head->time_us`). Kept as data: the sale's `ins_utc`,
the transaction's `created_utc`, the balance's `changed_utc`, the `up_to_utc` mark. The old `command` of a rejected fact keeps its
old number as an ordinal of the old module's commands (`cardpay` 1 put_sale, 2 put_taken_up_to; `wallet` 1 balance, 2 beneficiary,
3 beneficiary name, 4 txn; `payreq` 1 request, 2 put_reason, 3 mark_paid, 4 cancel), so `put_reason` is a number here and no entry
(import-only commands have no request entry, as in T640a and T640e). Inline `char` arrays stay arrays (IBAN, names, transaction text).

`payreq_added` carries `reason_len` as the length of its tail (D10, 7.2): a reason that the old data held in parts is joined, a
reason that could not be stored has length 0 and `text_missing` 1 (D12). `payreq_reason_set` is the reason of a request that changes
alone, as the converter writes it for a sequence without its request.

## Requests and answers

- `payreq_request` is what `request_payment` sends after the `ask` module's state checks: the IBAN (a saved beneficiary's `beneficiary_id`
  is already resolved to it), the amount, the due day, the reason as the text tail (1 to 140 bytes) and up to 16 invoice ids inline. The
  person is `call.ticket.person` and the time the head's (D11). One request holds the request and its reason (D9), so the old warning
  "the reason was not recorded completely" cannot occur.
- `payreq_mark_paid` and `payreq_cancel` carry the request id (and the paid day: today when not given, resolved by `ask`).
- `answered_card` closes `get_card_income` and `get_wallet`: the night, the resolved range, `offset`, `include_archived`, which of the
  two wallet dates were given (`dates_given`: without dates the newest 50 transactions are shown) and a text tail of at most 4,096 bytes
  for the argument error text or the internal-failure text. The tool is `call.ticket.tool`.
- `answered_requests` closes `request_payment`, `list_payment_requests`, `mark_payment_paid` and `cancel_payment_request`: the outcome,
  the `refusal` the `ask` decided before submitting (`BANK_REFUSAL_*`: the beneficiary gone, an invoice paid, in a request, not payable,
  without or with another IBAN, the list full) or the handler's rejection (`module_reason`, the `payreq_rejected` reason), the ids the
  texts name (`request`, `invoice`, `other_request`, `account`), the echoes of a new request (amount, due day, IBAN, invoice ids,
  `link_reasons`: one reason code per invoice whose link to the request was refused, 0 when linked), the list's `status` and `offset`
  and a text tail (argument error, or the reason text the reply prints).

## Ranges (D33)

- A mirror input bounds nothing but its reserved bytes: the handler judges every value and answers with a `rejected` fact (as T640a's
  sales inputs), so a bad value is never a refused step of Outside.
- A fact is what the old reactor accepted: nights and days 10,957..47,481 (2000-01-01 to 2099-12-31), amounts of a sale +-10,000,000
  cents, a tip and a commission 0..10,000,000, the sale's status 1..7 and flags 0..3, `up_to_utc` 1..4,102,480,799, wallet amounts
  +-2,000,000,000, currencies 1..999 (0 for a beneficiary without one), IBAN lengths 15..34, a request 1..2,048, an amount 1..10,000,000,
  a reason up to 140 bytes, names up to 52 and a transaction text up to 20, the old reject codes. Ids, persons, times, terminals and
  wallet ids have no range. A fold or handler still checks every value in code (T1): a stored record is checked for layout only.
- Requests bound what the `ask` module lets through (amounts, days, IBAN length, 0..16 invoices, request ids); `invoices` and
  `link_reasons` have no range (a range cannot hold the unused slots).
- `answered_*` bound the call prefix, the text (0..4,096), the enumerations their own ask writes and the echoed counts and days;
  echoed ids have no range.
- `raise_refused.kind` is one of the two bank notification kinds of `payreq` (0x0C01 overdue payment, 0x0C02 card gap).

## Tool rows

`bank_table` (`declare_table`, tool rows only) holds the six tools of the old `bank` toolset in toolset order, byte for byte;
`bank_rows` is exported with `BANK_TOOLS` (ruling AT1) and is the `initial` content of Money's bank `declare.rows` instance (T650b).
`tool_rows_equal_golden_bank` compares them with `tools/parity/golden/rows/bank.txt`.

## `clock.wake`

`clock.wake` (`BANK_CLOCK_WAKE` 12317, index 29) is appended after the last entry, so no kind listed before it moves;
`clock.tick` is now 16 bytes (`at_s`, `asked_s`), so its line and the head of `bank.lock` changed and the lock was
produced again with `tools/evlock.py write`. `tests/bank_wake_test.c` checks both against `tests/bank_before_wake.lock`,
this catalog's lock before the wake (`no_listed_kind_moves`, `every_listing_lock_is_produced_again`). No module emits or
folds the wake yet.

## Files

| File | Content |
|---|---|
| `bank_limits.h` | limits, enumerations, old codes |
| `bank_facts.h`, `bank_calls.h` | the payload structs with their size assertions |
| `bank_catalog.h` | kinds, counts and the declarations |
| `bank_cardpay_entries.c`, `bank_wallet_entries.c`, `bank_payreq_entries.c` | the mirror inputs and facts of the three old modules |
| `bank_request_entries.c`, `bank_answered_entries.c` | the three requests; the two answers and `raise_refused` |
| `bank_catalog.c`, `bank_table.c` | the entry list and catalog; the tool rows |
| `bank.lock` | produced by `python3 -I -B tools/evlock.py write systems/money/bank/catalog` |
| `tests/bank_kit.c` | payload builder and a standard-C model of the layout and value checks |
| `tests/*_test.c` | lock, catalog, shapes, values, one test per entry (facts, calls, raise), tool rows |
| `tests/bank_values_fuzz.c` | fuzz of `evcat_layout` and `evcat_values` on the 25 own entries against the model |
