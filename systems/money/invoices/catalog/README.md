# money.invoices catalog

The subsystem catalog of the `invoices` subsystem of the `money` system (scope 4, kinds from 16,384; slot 4 of Money, fixed
from phase 3). Contract: `plan/wave5/port.md` sections 4.1 (the catalog part), 4.5 (invoices row and its conversation), 7.2
(invoices kinds), D5, D8, D9, D10, D12, D13, D33, D34, D35, D40, D50, ruling 4.10 (no "when" fields), T1, AT1 and the T640a-e row
of section 11.4. The modules of T646a-e, the shared module `money_invoices` (T642d) and the converter of T651b are built on it.

The old invoices subsystem has one event module (`invoices`) and one tool family (`invoices`, nine tools). By D34 the entries of
the family keep their old names (`invoices.file_added`).

| Index | Entries | Border | What |
|---|---|---|---|
| 0 to 6 | `file_added`, `reading_set`, `corrected`, `text_set`, `marked`, `payment_set`, `rejected` | external | the 7 old stored facts, the texts joined into tails (7.2) |
| 7 to 12 | `submit_file`, `submit_reading`, `correct`, `link_payment`, `unlink_payment`, `mark_not_invoice` | internal | typed requests (D8, D9), each starting with `call_request` |
| 13 | `set_payment` | external | the request of the other subsystems: `payreq` and the match of `books` (below) |
| 14, 15 | `answered_files`, `answered_list` | internal | the closing answers, one per view (D35): `view_files`, `view_list` |
| 16 | `raise_refused` | internal | `watch`'s own answer to a routed refusal of its `notify.raise` (D13, D40) |
| 17 to 20 | `clock.tick`, `call.asked`, `call.reply`, `declare.row` | library | listed once, in that library order |

`call.request_2`, `endpoints.verdict` and `notify.*` are in `money.foreign` (T650a), not here. The three read tools
(`list_invoice_files_to_read`, `list_invoices`, `get_invoice`) have no request: the `ask` module answers them at once.

## Facts

The old payloads of `systems/club/invoices/invoices/invoices.h`, field for field, less the "when this happened" fields that 4.10
removes (the file's `seen_utc`, and `decided_utc` of the reading, the correction, the mark and the payment: the fold reads
`head->time_us`). The file's `modified_utc` is data from Drive and stays. The old `command` of a rejected fact keeps its old
number as an ordinal of the old commands (1 add_file, 2 put_reading, 3 correct, 4 put_text, 5 mark, 6 set_payment); `put_text` has
no request entry and is a number only (the texts travel with their record, D10).

Texts that the old code sent as `textparts` follow their record as its tail, in the order the old tool sent them:

- `file_added`: `path_len`, `drive_id_len` (path first).
- `reading_set`: `supplier_len`, `number_len`, `vat_no_len`, `note_len` (the reader's note or reason), as `invtool_values_send`.
- `corrected`: `supplier_len`, `number_len`, `vat_no_len`; a correction has no note.
- `marked`: `note_len`, the reason of the person. `payment_set`: `note_len`, the "paid elsewhere" note of the person.
- `text_set`: one text of one invoice that changes alone: `field` is the old field number (1 supplier, 3 VAT number, 6 invoice
  number, 17 path, 18 Drive file id, 19 reader note, 20 person note). The handler emits it to complete a path or Drive file id
  that a known file still lacked, and the converter writes it for a text sequence without its record.

The three codes (EIK, BIC, IBAN) are inline `char` arrays with their lengths, not tail parts: the old record stored them in its
own fields and the IBAN in a table. A length of 0 is an empty code. A text or an IBAN that could not be stored has length 0 and
its bit in `text_missing` (D12): reading `INVOICES_MISSING_SUPPLIER` 1, `_NUMBER` 2, `_VAT_NO` 4, `_NOTE` 8, `_IBAN` 16 (the
IBAN table is full, which the old tool answered with its warning); file 1 path, 2 Drive file id; mark and payment 1. The view
prints the old words. `corrected.fields` is the old field mask of the correction (bit `field - 1`), 1..65,535.

Departures from the old payloads, all in the facts: `marked` has no `verdict` (a mark is always "not an invoice", the only value
the old reactor took); a reading has no `fields`, `codes` or `person` (they were 0 in a reading, and the codes are inline) and
a correction has no `outcome`, `review`, `confidence` or `note_len` (all 0 in a correction); a correction keeps its person, and
a reading has none. `id`-like fields keep their old names.

## Requests and answers

- A request carries what the `ask` module read, after the state checks the old tool made before submitting: the MIME word of a
  file is its number (`mime` 1..5), a cash entry id is checked against the ledger by `ask`. One request holds the old command and
  its texts (D9), so the old warnings "the path was not recorded completely" and "the note was not recorded completely" come
  from the handler's `text_missing` and `answered_*` flags only where a text could not be stored.
- The person is `call.ticket.person`, the time the head's (D11). Facts of a request carry the person (`corrected`, `marked`,
  `payment_set`), not the time.
- `answered_files` closes `submit_invoice_file`, `list_invoice_files_to_read` and `submit_invoice_reading`: the outcome
  (`INVOICES_OUTCOME_*`: read, done, refused, bad arguments, broken), `result` (nothing, done, unchanged: "Already known", "Already
  recorded"), the `refusal` (the `invoices.rejected` reason the handler decided), the invoice, the list's `offset` and
  `include_unreadable`, the reading state the reply words, flags (text incomplete, text topped up, IBAN table full) and a text
  tail: the argument error or internal-failure text (at most 4,096 bytes), then the path and the Drive file id of the copy
  offered (the reply says when a known file's copy is not recorded).
- `answered_list` closes `list_invoices`, `get_invoice`, `correct_invoice`, `link_invoice_payment`, `unlink_invoice_payment` and
  `mark_not_an_invoice`: outcome, result, refusal, the invoice, the list's `status`, days, `offset` and supplier filter (the
  second part of the tail), `by_md5` and the checksum asked for (the reply echoes it when no invoice has it), the `given` field
  mask of a correction, the cash entry of a link, `pay_before` (what an unlinked invoice was, which the reply names after the
  fact removed it) and flags (the invoice was marked before a correction, a note not recorded completely, IBAN table full).
  Everything else a reply prints it reads from the shared invoices state.
- The split of the nine tools over the two views is this catalog's choice (the plan names `view_list` and `view_files` and no
  tool): the three tools of the reader go to `view_files`, the six that read or change an invoice to `view_list`.

## How `payreq` reaches the invoice link (T645c)

Today `request_payment` sets the payment link of each of its invoices with `invoices.set_payment`, after the request is added.
`invoices.set_payment` is the external request of this catalog for that: `invoice`, `reference` (the payment request number),
`person`, `paid_by` and an optional note, no `call_request`. `payreq` emits one per invoice of its `bank.payreq_request`, with
`paid_by` `INVOICES_PAID_BY_REQUEST` (1), `reference` the request, in the same step after its own `bank.payreq_added` (the
wiring check refuses an internal kind of another subsystem, `internal-event-crosses-subsystem`, not an external one, and only the
invoices handler handles it); `payreq` lists `invoices.set_payment` among its emits and `invoices` its
handler. A refusal is the fact `invoices.rejected` (command 6, `reference` the request, the old reason), which nobody answers.
`payreq` has no call to answer for it: the `link_reasons` of its `bank.answered_requests` are decided by the same check as the
invoices handler over the shared `money.invoices` selectors (a state change in the same step cannot reach `payreq` in time, D27),
so the two agree and the reply words a refused link as today. `books`' match and unmatch (T647/T649) use the same request with
`paid_by` 2 (a cash entry) or 3 (elsewhere, with a note); `invoices.link_payment` and `unlink_payment` are the tool's own
requests and are answered. A cancelled request needs no event: a link to a cancelled request is dead and the next link replaces
it, as today.

## Ranges (D33)

- Facts bound what the old reactor accepted: invoice ids 1..8,192, amounts +-100,000,000 cents, currencies 0..999, confidences
  0..100, kinds 0..4, methods 0..4, flags, text lengths, the outcomes a reader gives (2..5), the field numbers and the old reject
  codes. Days carry no range (0 means unknown and a valid day is 10,957..47,481, which a range cannot state) and neither do
  `review`, references, persons of a rejection or the checksum: a fold or handler checks every value in code (T1), since a
  stored record is checked for layout only.
- Requests bound what the `ask` module lets through (a path 1..255, a Drive file id 1..64, a size 1..4,294,967,295, a time
  0..4,102,444,799, a reason 1..160). The cross-field rules of the old reactor (the values of a non-read outcome are all zero, a
  correction's unset fields are zero, a reference for a request or ledger link, a note only for "paid elsewhere", a VAT number of
  4 to 14 letters) are the handler's: the lock holds ranges only.
- `answered_*` bound the call prefix, the text, the enumerations their own ask writes and the echoed counts and days.
- `raise_refused.kind` is the one invoices notification kind of `watch`: 0x0E01, an unpaid invoice (the old value).

## Tool rows

`invoices_table` (`declare_table`, tool rows only) holds the nine tools of the old `invoices` toolset in toolset order, byte for
byte; `invoices_rows` is exported with `INVOICES_TOOLS` (ruling AT1) and is the `initial` content of Money's invoices
`declare.rows` instance (T650b). `tool_rows_equal_golden_invoices` compares them with `tools/parity/golden/rows/invoices.txt`.

## `clock.wake`

`clock.wake` (`INVOICES_CLOCK_WAKE` 16405, index 21) is appended after the last entry, so no kind listed before it
moves; `clock.tick` is now 16 bytes (`at_s`, `asked_s`), so its line and the head of `invoices.lock` changed and the
lock was produced again with `tools/evlock.py write`. `tests/invoices_wake_test.c` checks both against
`tests/invoices_before_wake.lock`, this catalog's lock before the wake (`no_listed_kind_moves`,
`every_listing_lock_is_produced_again`). No module emits or folds the wake yet.

## Files

| File | Content |
|---|---|
| `invoices_limits.h` | limits, enumerations, old codes |
| `invoices_facts.h`, `invoices_calls.h` | the payload structs with their size assertions |
| `invoices_catalog.h` | kinds, counts and the declarations |
| `invoices_file_entries.c`, `invoices_reading_entries.c` | the facts: file, text, mark, payment, rejection; reading and correction |
| `invoices_request_entries.c`, `invoices_link_entries.c` | the requests: file, reading, correction; link, unlink, mark, `set_payment` |
| `invoices_answered_entries.c` | the two answers and `raise_refused` |
| `invoices_catalog.c`, `invoices_table.c` | the entry list and catalog; the tool rows |
| `invoices.lock` | produced by `python3 -I -B tools/evlock.py write systems/money/invoices/catalog` |
| `tests/invoices_kit.c` | payload builder and a standard-C model of the layout and value checks |
| `tests/*_test.c` | lock, catalog, shapes, values, one test per entry (facts, calls, raise), tool rows |
| `tests/invoices_values_fuzz.c` | fuzz of `evcat_layout` and `evcat_values` on the 17 own entries against the model |
