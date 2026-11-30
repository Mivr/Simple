# invoices: one record per supplier invoice file, what was read from it, and how it was paid

The state module of the `invoices` subsystem. It keeps one record per distinct file content (the Drive md5): where
the file was found, what the reader read from it, what a person corrected, and how it was paid. A reactor on
`CLUB_TICK` raises `NOTIFY_KIND_INVOICE_UNPAID`. Pure: no allocation, no recursion, no I/O, no clock. The contract is
`plan/wave3/invoices.md` section 4 on top of `plan/wave3.md` (sections 3 and 8, rulings 3, 4 and 9) and
`plan/wave2.md` sections 3 and 9.

Ids are counters born here, from 1, dense: invoice `i` is record `i - 1`. A **day** is days since 1970-01-01; valid
days are 10957..47481, 0 is "not known". The **found day** of a record is the local day of its own `seen_utc`.

## Two layers and the effective state

The reader layer is what `put_reading` stored; the person layer is a correction (`verdict` `INVOICE`, `corrected`
bits) or a mark (`verdict` `NOT_INVOICE`). A person's value always wins: the effective state (`invoices_state`) is
`not_an_invoice` after a mark, `read` after a correction, otherwise the reader state.

## Event types

Version 1. Commands `EV_EPHEMERAL` (0x0E00..0x0E05), facts `EV_DURABLE` (0x0E40..0x0E46); every command gives at most
one fact with its `corr` and `mono_ms`. Payloads are pinned in `invoices.h` and `tests/invoices_layout_test.c`.

| command | fact | payload |
|---|---|---|
| `invoices.add_file` | `invoices.file_added` | `invoices_file_t` (72) |
| `invoices.put_reading` | `invoices.reading_set` | `invoices_reading_t` (72) |
| `invoices.correct` | `invoices.corrected` | `invoices_reading_t` (72) |
| `invoices.put_text` | `invoices.text_set` | `textparts_part_t` (72) |
| `invoices.mark` | `invoices.marked` | `invoices_mark_t` (24) |
| `invoices.set_payment` | `invoices.payment_set` | `invoices_payment_t` (24) |
| any refused command | `invoices.rejected` | `invoices_rejected_t` (16) |

Texts travel as parts after the fact that declares their length: `file_added` declares `path` and
`drive_file_id`; `reading_set` declares `supplier_name`, `invoice_number`, `supplier_vat_number`, `reader_note`;
`corrected` declares the text fields it names; `marked` and a `payment_set` "paid elsewhere" declare `note`. The
code fields (EIK, IBAN, BIC) travel as one part each and are stored in the record; an IBAN is interned in the
slice's IBAN table.

## Checks (`invoices_react`, first failure wins)

| command | order |
|---|---|
| `add_file` | `BAD_FIELD`; a known checksum gives nothing; `FULL`; `TEXTS_FULL` |
| `put_reading` | `BAD_FIELD`; `BAD_DATE`; `BAD_AMOUNT`; `UNKNOWN`; `PERSON_DECIDED`; the same values again give nothing; `ALREADY_READ`; `TEXTS_FULL` |
| `correct` | `BAD_FIELD`; `BAD_DATE`; `BAD_AMOUNT`; `UNKNOWN`; `REQUEST_ACTIVE` (a payment field while the request is requested or paid); equal numbers on a corrected record with no review bit give nothing; `TEXTS_FULL` |
| `put_text` | `BAD_FIELD` (part, field, owner, one-part codes and their format, control bytes, Drive id set); `UNKNOWN`; codes: `IBANS_FULL` while pending, nothing when equal and not pending, else `TEXT_ORDER`; texts: `TEXT_ORDER` (not declared, out of order, too long, a short last part), a complete text: nothing when the same part, else `TEXT_DONE` |
| `mark` | `BAD_FIELD`; `UNKNOWN`; `ALREADY_MARKED`; `LINKED`; `TEXTS_FULL` |
| `set_payment` | `BAD_FIELD`; `UNKNOWN` (invoice, cash entry, request); unlink: `NOT_LINKED`, `REQUEST_ACTIVE`; the same request or cash link gives nothing; `NOT_PAYABLE`; `UNUSABLE`; `ALREADY_LINKED`; `TEXTS_FULL` |

A link is **live** when it is a request that is requested or paid, a cash entry not voided, or "paid elsewhere". A
dead link (cancelled request, voided entry) is ignored by the pay state and the notification and is replaced by the
next link.

## Folds

- `invoices_fold` on `INVOICES_SLICE`: appends `file_added` in id order (an id already held changes nothing, a gap
  counts `n_rejected`); `reading_set` replaces the reader values and expects the codes it names; `corrected` copies
  the number fields it names (`paid_on_document` sets only its flag, `CLAUDE` is kept), clears the code fields it
  names and expects those in `codes`, clears their review bits, sets the verdict and who decided, and makes a kind
  of 0 an `invoice`; a pending code part is stored once; `marked` and `payment_set` set the verdict or the link;
  `rejected` counts `n_rejected` (saturating). A fact for a missing record counts `n_rejected`.
- `invoices_texts_fold` on `INVOICES_TEXTS_SLICE`: a declaration takes fresh pool bytes (length 0 clears; the same
  length with nothing received stays; a full pool counts `n_refused` and clears the text); a part is applied with
  `textparts_apply` unless the text is complete or the part was already applied.

Every fact except `rejected` applied twice in a row equals once; replaying the facts into zero slices gives the same
bytes.

## Slices and capacity

| slice | bytes | holds | full |
|---|---|---|---|
| `INVOICES_SLICE` (52) | 1,150,992 | 8,192 records of 136 bytes, 1,024 distinct IBANs | `FULL`, `IBANS_FULL` |
| `INVOICES_TEXTS_SLICE` (53) | 2,031,632 | 7 text references per record, a 1,572,864-byte pool | `TEXTS_FULL` |

## Selectors

`invoices_record`, `invoices_exists`, `invoices_by_checksum`, `invoices_state`, `invoices_gross_cents` (the euro
amount of a read record; BGN at 1.95583, other currencies 0; a credit note is negative), `invoices_iban` (a read
record's IBAN only when it passes its check), `invoices_code`, `invoices_date`, `invoices_due_day` (printed, else
issue day + 14), `invoices_found_day`, `invoices_pay_state`, `invoices_twin` (the lowest other read record with the
same EIK and number, one scan), `invoices_check_fields`, `invoices_problems`, `invoices_should_notify`,
`invoices_waiting`, `invoices_list` (date, pay state or problems, EIK or part of the supplier name), the invoices of
a request or cash entry (also after the request was cancelled), `invoices_cash_candidates` (cash out, expense, same
euro amount, issue day - 2 to due day (else issue day) + 7, not linked, nearest first), the texts and the free space.
NULL slices and unknown ids give 0, false, NULL or empty. The request status comes through `invoices_requests_t`, so
the selectors do not depend on `payreq`; a NULL one counts every request as unknown.

## The unpaid notification (`invoices_tick`, reactor `invoices.unpaid`)

On `CLUB_TICK` (reads the invoices, texts, ledger, notify and payreq slices), with `today` the local day of
`now_utc`, the first record for which all of these hold is raised, at most one per tick:

1. effective state `read`, kind `invoice` or `debit_note`;
2. the due day is known and `today` is after it;
3. the due day is not before the record's own found day (history is never notified);
4. `today` is at most 60 days after the due day;
5. `notify_raised(INVOICE_UNPAID, invoice)` is false;
6. the pay state is `UNPAID` (a requested payment is not raised here).

`NOTIFY_RAISE`: kind 0x0E01, subsystem 0x0E, night 0, `raised_utc` the tick's time, subject the invoice id, amount
the euro gross, title `Unpaid invoice <number>` (or `#<id>`) cut to 32 bytes on a character boundary.

## Layout

`src/invoices_types.c` types and wiring (pins the request status values to `payreq_status_t`);
`src/invoices_names.c` and `src/invoices_codes.c` words, MIME types, currencies, EIK and IBAN checks, euro amounts;
`src/invoices_check.c` field checks; `src/invoices_react*.c` the reactor; `src/invoices_fold.c` and
`src/invoices_texts_fold.c` the folds; `src/invoices_select.c`, `src/invoices_review.c`, `src/invoices_lists.c` and
`src/invoices_cash.c` the selectors; `src/invoices_tick.c` the notification; `src/invoices_common.c` shared helpers.
Tests in `tests/` use the fixture `invfx` (invented suppliers, EIKs, IBANs, numbers and Drive ids);
`invoices_hub_test` runs `sales`, `cardpay`, `alerts`, `payreq`, `ledger` and `invoices` through the real hub.
