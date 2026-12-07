# dump/new/money: Money's lines of the new dump (T651d)

`dump_money_print` prints, from the new states, the lines that `tools/dump/old` prints with `DUMP_OLD_MONEY` (keys, order and
escapes: `tools/dump/old/README.md`, "The Money families"), then the derived lines of Money's raisers and of its copy of the
venue. The runner calls it after the notify lines when the families hold `DUMP_NEW_MONEY`; the caller sets it as
`dump_new_config.money` (a hook, so `dump_new` does not depend on Money's modules and stays under the module size).

| Lines | Selector | File |
|---|---|---|
| `money.sales_night`, `_split`, `_hour`, `_receipt`, `_counts`; `money.forecast`, `_counts` | `money.sales_shared`, `money.forecast` | `src/dump_money_sales.c` |
| `cash.entry`, `cash.void`, `cash.count`, `cash.counts` | `money.ledger_shared` | `src/dump_money_cash.c` |
| `pos.item`, `pos.group`, `pos.category`, `pos.change`, `pos.counts` | `pos.menu` | `src/dump_money_pos.c` |
| `bank.card_night`, `bank.card_sale`, `bank.card_counts`; `bank.wallet`, `bank.payee`, `bank.txn`, `bank.wallet_counts` | `money.bank`, `bank.wallet` | `src/dump_money_bank.c` |
| `bank.request`, `bank.request_counts` | `money.bank`, `bank.payreq_reasons` | `src/dump_money_requests.c` |
| `invoices.record`, `invoices.counts` | `money.invoices` | `src/dump_money_invoices.c` |
| `books.account`, `books.statement`, `books.line`, `books.bank_counts` | `books.book` | `src/dump_money_bankbook.c` |
| `books.match`, `books.member`, `books.month`, `books.recon_counts` | `books.matches` | `src/dump_money_recon.c` |
| `books.device`, `books.report`, `books.fiscal_counts` | `books.fiscal` | `src/dump_money_fiscal.c` |
| `monthend.month`, `monthend.mark`, `monthend.class`, `monthend.counts` | `books.months` | `src/dump_money_monthend.c` |
| `payreq.raised`, `payreq.counts`, `watch.raised`, `watch.counts` | `bank.payreq_raises`, `invoices.watch_raises` | `src/dump_money_raises.c` |
| `monthcheck.raised`, `monthcheck.counts` | `books.monthcheck_raises` | `src/dump_money_monthcheck.c` |
| `money_venue.event`, `money_venue.person`, `money_venue.counts` | `money.venue` | `src/dump_money_copy.c` |

Records are walked in the old order (by id, night, month or key) by `src/dump_money_walk.c`.

## Old fields from new states

- `invoices.record pending` is the old code mask: the old fold keeps a pending bit only for a code text (EIK, BIC, IBAN) that is
  announced and not yet whole, and the converter stops on an EIK or BIC that never arrives, so only the IBAN bit can be set
  (`1 << (INVOICES_FIELD_IBAN - 1)`, from `MONEY_INVOICES_MISSING_IBAN`). A missing supplier, VAT number or invoice number is
  not pending in the old state.
- `bank.request reason` is `payreq_reason_of`; `bank.request_counts rejected` is the bank's `n_request_rejected` and `refused` the
  sum of the bank's and the reasons' refused texts.
- A raised set is listed through the module's own predicate (`payreq_raised`, `watch_raised`, `monthcheck_raised`) over every
  subject the kind can name: requests 1 to 2,048 and nights 10957 to 47481 (payreq), invoices 1 to 8,192 (watch), 1,200 months
  from 2000-01 with accounts 1 to 16, devices 1 to 8 and closes 0 to 255 (monthcheck). Lines are sorted by kind, then subject.

## Not printed

The roster rows of `money.venue` are counted (`roster_events`, `roster_series`, `roster_unapplied`) but not printed line by line.
