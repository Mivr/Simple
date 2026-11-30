# Wave 3 contract: `invoices` (`invoices`, `invtool`)

*2026-11-30 · T300-invoices · contract designer · binds the implementers of `systems/club/invoices/invoices/**`,
`systems/club/invoices/invtool/**`, T302-registry, and the reader ([reader.md](reader.md)) where it calls
these tools*

[wave3.md](../wave3.md) and [wave2.md](../wave2.md) bind this file; where they disagree with it, they win.

## 1. Purpose and scope

The club receives supplier invoices as files in a Drive folder, many of them scans. `invoices` keeps one record per
distinct file content (checksum): where the file was found, what the reader read from it, what a person corrected,
and how it was paid. `invtool` gives the reader its three tools and gives people the tools to see what is unpaid,
fix readings and link payments. A reactor on `CLUB_TICK` raises `NOTIFY_KIND_INVOICE_UNPAID` (wave3 ruling 3).

Out of scope: `clubd` never reads a file, runs OCR or a model, or talks to Drive (the reader does, [reader.md](reader.md));
payment requests and bank transactions (bank, T300-bank; this module only stores the link and reads
`payreq_status`); line items of an invoice; sales invoices; accounting export; storing more than one location of a
duplicated file; deleting a record (a file that is not an invoice is marked so, never removed); roles (everyone
signed in may call every tool).

Words used below:

- **day**: a calendar date as days since 1970-01-01 (`eutime_day_from_text`). Valid days are 10957 (2000-01-01) to
  47481 (2099-12-31); 0 means "not known". **Today** is `eutime_local_day(now, CLUB_UTC_OFFSET_S)`.
- **record** / **invoice id**: one file content, id = index + 1, a counter born in `clubd` (wave3 section 8). Every
  file gets an id, also one that turns out not to be an invoice.
- **reader layer**: the state and fields the reader submitted. **Person layer**: corrections and the "not an
  invoice" verdict given by people. A person's value always wins over the reader's.
- **effective state** (`invoices_state`): `not_an_invoice` when a person marked it so; `read` when a person corrected
  any field (the person read it); otherwise the reader state.
- **euro amount**: an amount in EUR as is, in BGN converted at the fixed rate 1.95583 (section 3.2); other
  currencies have none.

## 2. What the sources show, and what follows from it

The private notes were read for structure only; every value below and in the examples is invented.

| source fact | decision |
|---|---|
| The folder holds about 950 files over 14 months in an inbox, year and month folders, a purchases subfolder per month, and payroll, HR and accident folders | the reader submits files only from the inbox, the month folders and the purchases folders; the skip list is the reader's private configuration ([reader.md](reader.md) 3.1); `clubd` never sees a path of a skipped folder |
| The same document sits in two folders (same bytes, other file id); some are rescanned | one record per md5 (Drive's `md5Checksum`); a second file with a known md5 is answered "already known" and not stored (4.1); a rescan has another md5 and becomes a second record that is flagged as a possible duplicate by supplier EIK and number (4.6 `invoices_twin`) |
| Files are PDF (most), JPEG, a few spreadsheets and documents | mime kinds pdf, image, sheet, document, other; the reader skips what it cannot read with outcome `skipped` |
| An invoice gives supplier name, EIK (9 digits, 13 for a branch), VAT number (`BG` + EIK), IBAN (22 characters in Bulgaria, mod-97 checked), BIC, a number (10 digits, some shorter, foreign ones with letters), issue date, tax event date, sometimes a due date, net, VAT, gross, currency, payment method (bank transfer, card at a terminal, cash), sometimes a "paid" mark or an attached till receipt | the 16 reading fields of 3.2; EIK is the supplier key; the IBAN is what the bank needs; a document that says it was paid is `paid_on_document` |
| 2026 invoices print EUR, older ones BGN, some both | the currency printed as primary; `invoices_gross_cents` converts BGN at the fixed rate |
| Document kinds: invoice, credit note, debit note, proforma, delivery note, statements, exports | kinds invoice, credit_note, debit_note, proforma; anything else is `not_an_invoice` |
| Scans OCR badly; digits survive better than letters. The reader runs two local extractors and accepts a field when they agree and its checks pass (EIK checksum, net + VAT = gross, date window, value present in the OCR text); a document with a field below its threshold or a disagreement goes to Claude as a third extractor, and what stays unresolved needs a person ([reader.md](reader.md)) | the reader submits a confidence (0..100) and a needs-review flag per field, and whether Claude was one of the extractors; `clubd` shows flagged fields to people as "check"; a person's correction of a field clears its flag |
| About 150 invoice files a month at full use | 8,192 records (section 4.4) |
| Paid invoices carry no mark in Drive; payment is known only from the bank or the cash book | the paid status is derived: a payment request's status (`payreq_status`), a cash ledger entry (ruling 4), a person's "paid elsewhere", or the document's own paid mark |

## 3. Event types

Type base `CLUB_BASE_INVOICES` (0x0E00): commands 0x0E00..0x0E05, facts 0x0E40..0x0E46, no signals of its own
(13 of the 24 types budgeted). The tick reactor emits notify's `NOTIFY_RAISE` (0x0B80). Version 1 for every row.
Commands `EV_EPHEMERAL`, facts `EV_DURABLE`. Little-endian, no implicit padding, pinned in `invoices.h`. The facts
of one command keep its `corr` and `mono_ms`.

| id | name | kind | payload (bytes) | emitted by | consumed by |
|---|---|---|---|---|---|
| base+0x00 | `invoices.add_file` | command | `invoices_file_t` (72) | `submit_invoice_file` | `invoices_react` |
| base+0x01 | `invoices.put_reading` | command | `invoices_reading_t` (72) | `submit_invoice_reading` | `invoices_react` |
| base+0x02 | `invoices.correct` | command | `invoices_reading_t` (72) | `correct_invoice` | `invoices_react` |
| base+0x03 | `invoices.put_text` | command | `textparts_part_t` (72) | the four tools above, `mark_not_an_invoice`, `link_invoice_payment` | `invoices_react` |
| base+0x04 | `invoices.mark` | command | `invoices_mark_t` (24) | `mark_not_an_invoice` | `invoices_react` |
| base+0x05 | `invoices.set_payment` | command | `invoices_payment_t` (24) | `link_invoice_payment`, `unlink_invoice_payment`, banktool `request_payment` | `invoices_react` |
| base+0x40 | `invoices.file_added` | fact | `invoices_file_t` | `invoices_react` | `invoices_fold`, `invoices_texts_fold` |
| base+0x41 | `invoices.reading_set` | fact | `invoices_reading_t` | `invoices_react` | both folds |
| base+0x42 | `invoices.corrected` | fact | `invoices_reading_t` | `invoices_react` | both folds |
| base+0x43 | `invoices.text_set` | fact | `textparts_part_t` | `invoices_react` | both folds |
| base+0x44 | `invoices.marked` | fact | `invoices_mark_t` | `invoices_react` | both folds |
| base+0x45 | `invoices.payment_set` | fact | `invoices_payment_t` | `invoices_react` | both folds |
| base+0x46 | `invoices.rejected` | fact | `invoices_rejected_t` (16) | `invoices_react` | `invoices_fold` |
| 0x0B80 | `NOTIFY_RAISE` (notify's) | signal | notify's 72-byte payload (wave3 3) | `invoices_tick` | notify's reactor |

Every command produces at most one fact (`INVOICES_MAX_EMIT` 1). Rejections are durable, as in `ledger`; the core
fold counts them.

### 3.1 Payloads

`invoices_file_t` (72): `invoice` u32 at 0 (0 in the command; the new id in the fact), `size` u32 at 4 (bytes,
> 0), `seen_utc` i64 at 8 (wall time of the call), `modified_utc` i64 at 16 (the file's modified time in Drive, 0
when not known), `checksum` u8[16] at 24 (the md5, raw), `mime` u8 at 40, `path_len` u8 at 41 (1..255),
`drive_id_len` u8 at 42 (1..64), `reserved` u8[29] at 43 (zero).

`invoices_reading_t` (72), shared by a reading and a correction: `invoice` u32 at 0, `issued_day` i32 at 4,
`tax_day` i32 at 8, `due_day` i32 at 12, `net_cents` i32 at 16, `vat_cents` i32 at 20, `gross_cents` i32 at 24
(cents of the currency, as printed, a credit note may be negative), `currency` u16 at 28 (ISO 4217 numeric, 0 not
known), `outcome` u8 at 30 (a reading: the reader state 2..5; a correction: 0), `kind` u8 at 31, `method` u8 at 32,
`flags` u8 at 33 (`INVOICES_FLAG_PRINTED_PAID` 1; `INVOICES_FLAG_CLAUDE` 2, in a reading only: Claude was one of
the extractors), `fields` u16 at 34 (a correction: the fields it sets, bit
`1 << (field - 1)`; a reading: 0), `codes` u16 at 36 (the code fields EIK, IBAN, BIC whose text follows as one
part each; a subset of `INVOICES_MASK_CODES`), `supplier_len` u8 at 38, `number_len` u8 at 39, `vat_no_len` u8 at
40, `note_len` u8 at 41 (bytes of the text that follows as parts; 0 none), `review` u16 at 42 (a reading: the fields
the reader flags as needing a person's check, bits as `fields`; a correction: 0), `person` u32 at
44 (a correction: the person; a reading: 0), `confidence` u8[16] at 48 (a reading: per field, index field - 1,
0..100; a correction: zero), `decided_utc` i64 at 64 (a correction: the call time; a reading: 0).

`invoices_mark_t` (24): `invoice` u32 at 0, `person` u32 at 4, `decided_utc` i64 at 8, `verdict` u8 at 16
(`INVOICES_VERDICT_NOT_INVOICE` 2 only), `note_len` u8 at 17 (the reason, 1..160, follows as parts), `reserved`
u8[6] at 18.

`invoices_payment_t` (24): `invoice` u32 at 0, `reference` u32 at 4 (the payment request id or the cash ledger
entry id; 0 otherwise), `person` u32 at 8, `paid_by` u8 at 12 (`INVOICES_PAID_BY_NONE` 0 = unlink,
`INVOICES_PAID_BY_REQUEST` 1, `INVOICES_PAID_BY_LEDGER` 2, `INVOICES_PAID_ELSEWHERE` 3), `note_len` u8 at 13 (only
for paid elsewhere: how it was paid, 1..160, follows as parts), `reserved` u8[2] at 14, `decided_utc` i64 at 16.

`invoices_rejected_t` (16): `invoice` u32 at 0 (as received; for a text part the decoded owner, else 0),
`reference` u32 at 4 (of a `set_payment`, else 0), `command` u16 at 8, `reason` u8 at 10, `field` u8 at 11 (the
field of a `put_text`, else 0), `reserved` u32 at 12.

`textparts_part_t`: `owner` = `club_id_from_u32(invoice)`, `field` = an `invoices_field_t` that has text (3.2).

### 3.2 Fields, enums and masks

`invoices_field_t`. Fields 1..16 are the reading fields (a bit in `fields` and `corrected`, a slot in
`confidence`); 17..20 are texts only. The name is the argument name the tools use (`invoices_field_name`).

| id | name | stored | text limit | format checked by the reactor |
|---|---|---|---|---|
| 1 | `supplier_name` | text slice | 120 bytes | no control byte |
| 2 | `supplier_eik` | record `eik[13]` | one part | 9 or 13 ASCII digits |
| 3 | `supplier_vat_number` | text slice | 4..14 bytes, one part | `A-Z` twice, then `A-Z0-9` |
| 4 | `iban` | record `iban` → `ibans[]` | 15..34 bytes, one part | `A-Z` twice, two digits, then `A-Z0-9` |
| 5 | `bic` | record `bic[11]` | 8 or 11 bytes, one part | `A-Z` four times, then `A-Z0-9` |
| 6 | `invoice_number` | text slice | 32 bytes | no control byte |
| 7 | `issue_date` | `issued_day` | | day or 0 |
| 8 | `tax_event_date` | `tax_day` | | day or 0 |
| 9 | `due_date` | `due_day` | | day or 0 (none printed) |
| 10 | `net` | `net_cents` | | \|x\| <= 100,000,000 |
| 11 | `vat` | `vat_cents` | | as net |
| 12 | `gross` | `gross_cents` | | as net; 0 = not read |
| 13 | `currency` | `currency` | | 0..999 |
| 14 | `payment_method` | `method` | | 0..4 |
| 15 | `document_kind` | `kind` | | 1..4 |
| 16 | `paid_on_document` | flag `PRINTED_PAID` | | |
| - | `extractors` (reading only) | flag `CLAUDE` | | `local` or `local_and_claude` |
| 17 | `path` | text slice | 255 bytes | no control byte |
| 18 | `drive_file_id` | text slice | 64 bytes, one or two parts | `A-Za-z0-9_-` only |
| 19 | `reader_note` | text slice | 160 bytes | no control byte |
| 20 | `note` (person note) | text slice | 160 bytes | no control byte |

"No control byte" means no byte below 0x20 and no 0x7F; texts are UTF-8 (`textparts_part_ok`).

Masks (`fields` bits): `INVOICES_MASK_TEXTS` 0x0025 (supplier_name, supplier_vat_number, invoice_number),
`INVOICES_MASK_CODES` 0x001A (supplier_eik, iban, bic), `INVOICES_MASK_NUMBERS` 0xFFC0 (fields 7..16),
`INVOICES_MASK_KEY` 0x1863 (supplier_name, supplier_eik, invoice_number, issue_date, gross, currency: the fields a
payable invoice needs), `INVOICES_MASK_PAYMENT` 0x580A (supplier_eik, iban, gross, currency, document_kind: what a
payment request depends on).

Enums (names are the tool words):

| enum | values |
|---|---|
| `invoices_state_t` | `INVOICES_NEW` 1 `new`, `INVOICES_READ` 2 `read`, `INVOICES_UNREADABLE` 3 `unreadable`, `INVOICES_NOT_INVOICE` 4 `not_an_invoice`, `INVOICES_SKIPPED` 5 `skipped` |
| `invoices_verdict_t` | `NONE` 0, `INVOICE` 1 (a person corrected it), `NOT_INVOICE` 2 (a person marked it) |
| `invoices_kind_t` | 1 `invoice`, 2 `credit_note`, 3 `debit_note`, 4 `proforma` |
| `invoices_method_t` | 0 not printed, 1 `bank_transfer`, 2 `card`, 3 `cash`, 4 `other` |
| `invoices_mime_t` | 1 `pdf`, 2 `image`, 3 `sheet`, 4 `document`, 5 `other` |
| `invoices_paid_by_t` | 0 none, 1 request, 2 ledger, 3 elsewhere |
| `invoices_request_status_t` | the values of `payreq_status_t` (wave3 8): 0 unknown, 1 requested, 2 paid, 3 cancelled |
| `invoices_pay_t` | 0 `NOT_PAYABLE`, 1 `UNPAID`, 2 `REQUESTED`, 3 `PAID` |
| `invoices_list_status_t` | 1 `unpaid`, 2 `paid`, 3 `all`, 4 `problems` |

`invoices_mime_from_type(mime_type)`: `application/pdf` → pdf; `image/*` → image;
`application/vnd.ms-excel`, `application/vnd.openxmlformats-officedocument.spreadsheetml.sheet`,
`application/vnd.oasis.opendocument.spreadsheet`, `text/csv` → sheet; `application/msword`,
`application/vnd.openxmlformats-officedocument.wordprocessingml.document`,
`application/vnd.oasis.opendocument.text`, `text/plain` → document; anything else (also empty) → other. ASCII
case-insensitive, parameters after `;` ignored.

Currencies (`invoices_currency_code` / `_from_code`, exact upper-case code): EUR 978, BGN 975, USD 840, GBP 826,
CHF 756, RON 946, PLN 985, CZK 203, HUF 348, SEK 752, DKK 208, NOK 578, TRY 949. Another numeric value prints as
its three digits.

`invoices_to_euro(cents, currency, &euro)`: EUR: `euro = cents`, true. BGN: `euro = sign(cents) *
((|cents| * 100000 + 97791) / 195583)` in 64 bits (the nearest cent; a tie cannot occur), true. Anything else:
false and `euro = 0`. Example: 855.43 BGN → 437.37 EUR.

`invoices_eik_valid(text)`: 9 digits: s = Σ d[i]·(i+1) for i = 0..7, mod 11; if 10, s = Σ d[i]·(i+3) mod 11, and
10 becomes 0; valid when s = d[8]. 13 digits: the first 9 valid as above and t = 2·d[8] + 7·d[9] + 3·d[10] +
5·d[11] mod 11; if 10, t = 4·d[8] + 9·d[9] + 5·d[10] + 7·d[11] mod 11, and 10 becomes 0; valid when t = d[12].
Anything else: false. (Invented valid examples: `204123454`, `175032867`, `301186429`.)

`invoices_iban_valid(text)`: 15..34 bytes of the format of field 4, 22 bytes when it starts `BG`, and the ISO 13616
remainder (the first four characters moved to the end, letters as 10..35, mod 97) is 1. (Invented valid examples:
`BG31XMPL96611012345678`, `BG70XMPL96611087654321`, `BG42ZZBK40021000000555`.)

### 3.3 Rejection reasons (`invoices_reject_t`)

| code | name | meaning |
|---|---|---|
| 1 | `BAD_FIELD` | a field out of its set or limit, a non-zero reserved, fact-only or foreign-layer field, a person or time missing or present where it may not be, a text part that is not `textparts_part_ok`, a field without text, an owner that does not decode, a code part that is not one whole part or fails its format (3.2) |
| 2 | `BAD_DATE` | a non-zero day outside 10957..47481 |
| 3 | `BAD_AMOUNT` | \|net\|, \|vat\| or \|gross\| above 100,000,000 cents |
| 4 | `UNKNOWN` | no such invoice, cash ledger entry or payment request |
| 5 | `PERSON_DECIDED` | a reading for a record a person already corrected or marked |
| 6 | `ALREADY_READ` | a reading for a record the reader already read or found not to be an invoice, with other values |
| 7 | `ALREADY_MARKED` | a mark for a record already marked not an invoice |
| 8 | `NOT_PAYABLE` | a payment link for a record whose effective state is not `read`, or a credit note |
| 9 | `UNUSABLE` | a cash ledger entry that is voided or not cash taken out; a payment request that is cancelled |
| 10 | `ALREADY_LINKED` | a payment link while a live link exists (4.6 "live") |
| 11 | `NOT_LINKED` | an unlink of a record without a link |
| 12 | `REQUEST_ACTIVE` | an unlink, or a correction of a field in `INVOICES_MASK_PAYMENT`, while the record's payment request is requested or paid |
| 13 | `LINKED` | a mark of a record that has a payment link |
| 14 | `FULL` | 8,192 records |
| 15 | `IBANS_FULL` | an IBAN part with a new IBAN while the IBAN table holds 1,024 |
| 16 | `TEXTS_FULL` | the text pool has fewer free bytes than the texts the command declares |
| 17 | `TEXT_ORDER` | a part for a text not declared (length 0), out of sequence, beyond its declared length, a last part that leaves it shorter, or a code part not expected |
| 18 | `TEXT_DONE` | a part for a complete text that differs from that text's part of the same number |

## 4. `invoices`

### 4.1 Commands, checks and facts

A command whose type row or version does not match, a non-command and NULL arguments produce nothing. Checks run
in the order given; the first failure emits `invoices.rejected` with that reason. "Nothing" means no fact.

**`invoices.add_file`**:

1. `BAD_FIELD`: `invoice` != 0; `size` 0; `seen_utc` <= 0; `modified_utc` < 0; `mime` not 1..5; `path_len` 0;
   `drive_id_len` 0 or > 64; reserved bytes not zero; checksum all zero.
2. A record with this checksum exists: nothing (whatever the other fields say).
3. `FULL`: 8,192 records.
4. `TEXTS_FULL`: free pool bytes < `path_len + drive_id_len`.
5. `invoices.file_added` with `invoice` = records + 1, the rest unchanged.

**`invoices.put_reading`**:

1. `BAD_FIELD`: `invoice` 0; `outcome` not 2..5; `fields`, `person`, `decided_utc` or reserved not 0; with outcome
   `read`: `kind` not 1..4, `method` > 4, flags other than `PRINTED_PAID` and `CLAUDE`, `currency` > 999, a
   confidence > 100, `supplier_len` > 120, `number_len` > 32, `vat_no_len` 1..3 or > 14, `note_len` > 160, `codes`
   outside `INVOICES_MASK_CODES` (`review` may name any of the 16 fields); with another outcome: any day, amount,
   currency, kind, method, codes, review, confidence, `supplier_len`, `number_len` or `vat_no_len` not 0, flags
   other than `CLAUDE`, or `note_len` 0 or > 160 (the reason is required).
2. `BAD_DATE`, 3. `BAD_AMOUNT` (3.3).
4. `UNKNOWN`.
5. `PERSON_DECIDED`: the record's verdict is not none or `corrected` is not 0.
6. The record's reader state is not `new` and the command's outcome, days, amounts, currency, kind, method, flags,
   review and confidence equal the record's: nothing (a retry; the tool then sends the parts again). Otherwise, when the
   reader state is `read` or `not_an_invoice`: `ALREADY_READ`. (A record that is `unreadable` or `skipped` may be
   read again.)
7. `TEXTS_FULL`: free pool bytes < `supplier_len + number_len + vat_no_len + note_len`.
8. `invoices.reading_set`, the command unchanged.

**`invoices.correct`**:

1. `BAD_FIELD`: `invoice` 0; `outcome`, `review` or a confidence not 0; `fields` 0; `person` 0; `decided_utc` <= 0; reserved
   not 0; a value, length or `codes` bit of a field not in `fields` not 0; `codes` outside `fields &
   INVOICES_MASK_CODES`; for fields in `fields`: `kind` not 1..4, `method` > 4, flags other than `PRINTED_PAID`,
   `currency` > 999, a length above its limit, `vat_no_len` 1..3. (A text field in `fields` with length 0, a code
   field in `fields` without its `codes` bit, and a number field with 0 clear that field.)
2. `BAD_DATE`, 3. `BAD_AMOUNT` for the fields in `fields`.
4. `UNKNOWN`.
5. `REQUEST_ACTIVE`: `fields & INVOICES_MASK_PAYMENT` and the record is linked to a request whose status is
   requested or paid.
6. Nothing: the verdict is already `INVOICE`, `fields` has no text or code field, every field in `fields` already
   has the given value and none of them has its `review` bit set (confirming a flagged value clears the flag).
7. `TEXTS_FULL`: free pool bytes < the lengths of the text fields in `fields`.
8. `invoices.corrected`, the command unchanged.

**`invoices.put_text`** (one part):

1. `BAD_FIELD`: not `textparts_part_ok`; `field` not one of 1..6 and 17..20 with text (3.2); `owner` does not decode
   with `club_id_to_u32` or decodes to 0; a field of the "one part" kind (2, 3, 4, 5) whose part is not part 0 of 1,
   or whose text fails its format; `drive_file_id` text with a byte outside its set; a control byte.
2. `UNKNOWN`: the invoice does not exist.
3. Code fields (2, 4, 5): when the record's `pending` has the field's bit: `IBANS_FULL` when the field is `iban`,
   the IBAN is not in the table and the table is full; else `invoices.text_set`. When the bit is not set: nothing if
   the stored value equals the part's text, else `TEXT_ORDER`.
4. Text-slice fields (1, 3, 6, 17..20): `TEXT_ORDER` when the declared length is 0; when the text is complete:
   nothing if the part equals part `part` of the stored text made by `textparts_make` (owner and field as in the
   command), else `TEXT_DONE`; otherwise `TEXT_ORDER` when `textparts_apply` on a copy of the stored state with
   `cap` = the declared length refuses, or when the part is the last and the text would be shorter than declared;
   else `invoices.text_set`. Part 0 of an incomplete text restarts it (wave2 ruling 34).

**`invoices.mark`**: `BAD_FIELD` (`verdict` != 2, `person` 0, `decided_utc` <= 0, `note_len` 0 or > 160, reserved);
`UNKNOWN`; `ALREADY_MARKED` (verdict already `NOT_INVOICE`); `LINKED` (`paid_by` != none); `TEXTS_FULL` (pool <
`note_len`); otherwise `invoices.marked`.

**`invoices.set_payment`**:

1. `BAD_FIELD`: `paid_by` > 3; `person` 0; `decided_utc` <= 0; reserved not 0; `reference` 0 for request or ledger,
   not 0 for none or elsewhere; `note_len` not 0 except for elsewhere, where it must be 1..160.
2. `UNKNOWN`: the invoice; for ledger the entry (`ledger_entry` NULL); for request `payreq_status` unknown.
3. `paid_by` none (unlink): `NOT_LINKED` when the record has no link; `REQUEST_ACTIVE` when it is linked to a
   request whose status is requested or paid; otherwise `invoices.payment_set`.
4. Request or ledger with the same `paid_by` and `reference` as stored: nothing.
5. `NOT_PAYABLE`: effective state not `read`, or kind `credit_note`.
6. `UNUSABLE`: ledger: the entry has `LEDGER_FLAG_VOIDED` or direction is not `LEDGER_OUT`; request: status
   cancelled.
7. `ALREADY_LINKED`: the stored link is live (4.6).
8. `TEXTS_FULL` (elsewhere): pool < `note_len`.
9. `invoices.payment_set`, the command unchanged.

One cash ledger entry may pay several invoices (a supplier paid twice in one go); one invoice has one link (ruling
4). **Payment requests** (review blocker 4; `plan/wave3/bank.md` 9.4 says the same): banktool's `request_payment`
refuses **before submitting anything** unless every invoice it names exists (`invoices_exists`), is unpaid
(`invoices_pay_state` = `INVOICES_PAY_UNPAID`, by the rules of 4.6: a link to a cancelled request or a voided cash
entry is dead and ignored) and has an `invoices_iban` equal to the request's beneficiary IBAN (so not empty). Only
then does it submit the request and, once `payreq.added` gives the id, one `set_payment` with `paid_by` request per
invoice. Those links pass every check above (the invoice is `read`, not a credit note, has no live link, and the
request is requested), and a dead link is replaced. To read the pay state, banktool reads `INVOICES_SLICE`,
`LEDGER_SLICE` and the payreq slice (bank.md 9.1).

### 4.2 Texts

A text is declared by a fact with its length and then filled by `text_set` parts in order:

| declared by | fields |
|---|---|
| `file_added` | `path` (`path_len`), `drive_file_id` (`drive_id_len`) |
| `reading_set` | `supplier_name`, `invoice_number`, `supplier_vat_number`, `reader_note` (their lengths; 0 clears); codes by `codes` |
| `corrected` | the text fields in `fields` (0 clears); the code fields in `fields`: expected when in `codes`, cleared otherwise |
| `marked` | `note` (`note_len`) |
| `payment_set` with elsewhere | `note` (`note_len`) |

The tools send the parts right after the declaring fact, in the order of the table, in the same call (wave2 ruling
8). Code fields (EIK, IBAN, BIC) always fit one part (at most 34 bytes) and live in the core slice, because
`invoices_iban` (wave3 8) and the grouping by EIK read only `invoices_slice_t`.

### 4.3 Slices

**`INVOICES_SLICE`** (`CLUB_SLICE_INVOICES` = 52): `invoices_slice_t`, 1,150,992 bytes.

| field | bytes | |
|---|---|---|
| `records[INVOICES_CAP = 8192]` of `invoices_record_t` (136) | 1,114,112 | id = index + 1, in order of submission |
| `ibans[INVOICES_IBANS_CAP = 1024]` of `invoices_iban_t` (36) | 36,864 | distinct IBANs; a record's `iban` is index + 1, 0 none |
| `n_records`, `n_ibans`, `n_rejected`, `reserved` | 16 | |

`invoices_record_t` (136): `seen_utc`, `modified_utc`, `decided_utc` (last person correction or mark), `checksum`,
`size`, the three days, the three amounts, `paid_ref`, `decided_by` (that person), `corrected` (mask of fields a
person set), `currency`, `iban`, `pending` (code fields declared and not yet received), `mime`, `reader_state`,
`verdict`, `kind`, `method`, `flags`, `paid_by`, `eik[13]` and `bic[11]` (NUL-padded ASCII), `confidence[16]`,
reserved bytes zero.

**`INVOICES_TEXTS_SLICE`** (`CLUB_SLICE_INVOICES + 1` = 53): `invoices_texts_t`, 2,031,632 bytes.

| field | bytes | |
|---|---|---|
| `used`, `n_refused`, `reserved[2]` | 16 | pool bytes used; declarations or parts the fold could not place |
| `refs[8192][INVOICES_TEXT_REFS = 7]` of `invoices_text_ref_t` (8) | 458,752 | per record, slots in this order: `supplier_name`, `supplier_vat_number`, `invoice_number`, `path`, `drive_file_id`, `reader_note`, `note` |
| `pool[INVOICES_TEXT_POOL = 1572864]` | 1,572,864 | append-only bytes |

`invoices_text_ref_t` (8): `at` (pool offset), `declared` (length, 0 none), and the textparts state as `received`
(bytes so far), `next_part`, `n_parts`; every text is at most 255 bytes, so the fold builds a `textparts_state_t`
from these three and writes them back.

Slice ids 54 and 55 stay free.

### 4.4 Capacity and memory

Assumed: about 150 files a month that pass the reader's folder filter (invoices plus delivery notes, statements and
exports it marks `not_an_invoice` or `skipped`), duplicates of one content counted once. 8,192 records last about
4.5 years. A record's text averages about 165 bytes (measured shape: path 50 to 120 bytes with Cyrillic folder and
file names, Drive id 33, supplier 30 to 60, number 10, VAT number 11, notes rare), so 8,192 records need about 1.35 MB;
the pool of 1.5 MiB leaves room for corrections and re-reads. Suppliers number in the low hundreds, so 1,024
distinct IBANs leave room for misread ones.

The core slice is over the 256 KiB guidance: it holds one 136-byte record per file for years, and splitting it would
not shrink the total. Both slices are under `HUB_SLICE_MAX_BYTES` (8,388,608). Together the two take 3,182,624
bytes of the root's slice memory: see 10, question 1.

When the records are full, `add_file` is refused (`FULL`) and `submit_invoice_file` says so; when the pool is full,
the command that declares a text is refused (`TEXTS_FULL`); the read tools warn from 90 % on (5.1). Slices are folds
of the log, so raising a capacity later is a code change and a replay.

### 4.5 Fold rules

`invoices_fold` (core); a fact for an id that does not exist adds 1 to `n_rejected` (saturating) unless noted:

- `file_added`: `invoice` = records + 1 and room: append (`seen_utc`, `modified_utc`, `checksum`, `size`, `mime`,
  reader state `new`, all else 0); `invoice` <= records: nothing; otherwise `n_rejected += 1`.
- `reading_set`: reader state = outcome; the three days, three amounts, currency, kind, method, flags, `review` and
  confidence copied; `eik`, `bic` zeroed, `iban` 0; `pending` = `codes`.
- `corrected`: each number field in `fields` copied, except that `paid_on_document` sets only the `PRINTED_PAID` bit
  of `flags` (`CLAUDE` is kept); each code field in `fields` cleared and its `pending` bit set when in `codes`,
  cleared otherwise; `corrected |= fields`; `review &= ~fields` (a person's value needs no check, even when it equals
  the reader's); verdict `INVOICE`; `decided_by`, `decided_utc`; when the kind is 0 and `document_kind` is not in
  `fields`, kind `invoice`.
- `text_set` of a code field whose `pending` bit is set: store it (`iban`: the index + 1 of the equal table entry, or
  a new entry; a full table adds 1 to `n_rejected` and leaves the bit set), clear the bit. Any other `text_set`:
  nothing.
- `marked`: verdict `NOT_INVOICE`, `decided_by`, `decided_utc`.
- `payment_set`: `paid_by` and `paid_ref` = `reference`.
- `rejected`: `n_rejected += 1`, saturating.

`invoices_texts_fold` (texts); ids outside 1..8192 change nothing:

- A **declaration** of length L for a slot: L = 0 zeroes the ref. A ref already declared L with nothing received
  (`received` 0, `next_part` 0) stays. Otherwise, when the pool has L free bytes: `at` = `used`, `used += L`,
  `declared` = L, state zero; else `n_refused += 1` and the ref is zeroed.
- `text_set` of a slot field: a complete text, or a part k >= 1 below `next_part`: nothing. Otherwise
  `textparts_apply` into the region (`cap` = `declared`); refused: `n_refused += 1`.

Other types, wrong versions and NULL arguments: nothing. Every fact applied twice in a row equals once.

### 4.6 Selectors

Pointers stay valid until the slice is next folded. NULL slice or out pointer: the failure value given. `requests`
may be NULL or have a NULL `status`: every request then counts as unknown.

| function | returns | bad input |
|---|---|---|
| name functions of 3.2 | the words of 3.2 | unknown: empty / false / 0 |
| `invoices_iban_valid`, `invoices_eik_valid`, `invoices_to_euro` | 3.2 | false |
| `invoices_record(slice, id)` | the record | 0 or unknown: NULL |
| `invoices_exists(slice, id)` (fixed) | true for every record, whatever its state | false |
| `invoices_by_checksum(slice, md5)` | the id with that checksum, 0 none | 0 |
| `invoices_state(slice, id)` | the effective state (1) | 0 |
| `invoices_gross_cents(slice, id)` (fixed) | effective state `read` and the gross has a euro amount: that euro amount in cents (a credit note negative); else 0 | 0 |
| `invoices_iban(slice, id)` (fixed) | effective state `read`, an IBAN stored and `invoices_iban_valid`: the IBAN; else empty | empty |
| `invoices_code(slice, id, field)` | the stored EIK, BIC or IBAN text (also an invalid one) | empty |
| `invoices_date(slice, id)` | the issue day, else the local day of `seen_utc` | 0 |
| `invoices_due_day(slice, id)` | the due day; else issue day + 14 (`INVOICES_UNPAID_AFTER_DAYS`); else 0 | 0 |
| `invoices_found_day(slice, id)` | the local day of the record's own `seen_utc` (the day its file reached `clubd`) | 0 or unknown: 0 |
| `invoices_pay_state(slice, ledger, requests, id)` | `NOT_PAYABLE` unless the effective state is `read` and the kind is not `credit_note`; then the first that holds: a request link whose status is paid: `PAID`; requested: `REQUESTED`; a ledger link to an entry not voided: `PAID`; elsewhere: `PAID`; flag `PRINTED_PAID`: `PAID`; else `UNPAID` | 0 |
| `invoices_twin(slice, texts, id)` | for a `read` record with an EIK and a complete number: the lowest other `read` record with the same EIK and number bytes; else 0. **One scan**: ids 1..`n_records` in order, comparing the 13 EIK bytes first and the number text only when they are equal, stopping at the first match; at most 8,191 records read per call | 0 |
| `invoices_check_fields(slice, texts, id)` | for a `read` record, the mask of fields a person should check: `review` (the reader's flags; a correction already cleared its fields), plus each field of `INVOICES_MASK_KEY`, and `iban` when the method is `bank_transfer`, that is missing (empty text or code, a 0 day, amount or currency) | 0 |
| `invoices_problems(slice, texts, id)` | `UNREADABLE` for an `unreadable` record; for a `read` one: `REVIEW` (`review` != 0), `MISSING` (a key field missing), `EIK_CHECK` (an EIK that fails), `IBAN_CHECK`, `TOTALS` (net, VAT and gross all non-zero and \|net + VAT - gross\| > 2 cents), `INCOMPLETE` (a declared text not complete or a `pending` bit), `TWIN` (`invoices_twin` != 0: one scan as above; "another record has this one as twin" adds nothing, since such a record shares the EIK and number and makes `invoices_twin` non-zero); other states 0 | 0 |
| `invoices_should_notify(slice, texts, ledger, requests, id, today)` | 4.7 rules 1 to 4 and 6 (not 5) | false |
| `invoices_waiting(slice, include_unreadable, skip, out, cap, &matched)` | ids, ascending, whose effective state is `new`, and with the flag also `unreadable` ones without verdict or correction; skipping `skip`, at most `cap`; `matched` = all | 0, `matched` 0 |
| `invoices_list(slice, texts, ledger, requests, filter, skip, out, cap, &matched)` | ids, ascending, that pass the filter, as `invoices_waiting` pages | NULL filter or from > to (both set): 0 |
| `invoices_of_request(slice, request, out, cap)` | ids whose stored link is that request (also when it is cancelled, 4.6 "live link"), ascending; the return value counts all, at most `cap` written; for bank's request views | 0 |
| `invoices_of_ledger_entry(slice, entry, out, cap)` | the same for a cash ledger entry | 0 |
| `invoices_cash_candidates(slice, ledger, id, entries, cap)` | for a `read` record with a positive euro gross: cash ledger entries not voided, direction out, kind expense, amount = that euro gross, night from issue day - 2 to (due day, else issue day) + 7, not linked to any invoice; ordered by distance of the night from the issue day, then id; at most `cap` | 0 |
| `invoices_text(texts, id, field)` | the complete text of a slot field (1, 3, 6, 17..20) | empty |
| `invoices_text_waiting(texts, id, field)` | declared and not complete | false |
| `invoices_space(slice, texts, &space)` | true and free records, IBAN entries and pool bytes | false |

**Filter** (`invoices_filter_t`): `from_day` / `to_day` bound `invoices_date` (0 = open); `status`: `unpaid` =
pay state `UNPAID` or `REQUESTED`; `paid` = `PAID`; `all` = every record; `problems` = `invoices_problems` != 0;
`supplier`: empty = all; only digits = the EIK equals it; otherwise the supplier name contains it (ASCII letters
compared case-insensitively, other bytes exactly).

**Live link** (for `ALREADY_LINKED`): a request whose status is requested or paid; a cash entry not voided;
elsewhere. A link to a cancelled request or a voided entry is dead: the invoice counts as unpaid and a new link may
replace it. A cancelled request's links are **not cleared** (no fact is written when a request is cancelled; bank
owns that): they stay as they are, are ignored for the pay state and the notification, show as `unpaid; request
<r> was cancelled`, and are overwritten by the next `set_payment` (a new request, a cash entry or elsewhere) or
removed by an unlink. `invoices_of_request` therefore also lists the invoices of a cancelled request until they are
linked elsewhere.

### 4.7 The unpaid notification (ruling 3)

`invoices_tick` consumes `CLUB_TICK`. today = `eutime_local_day(tick.now_utc, CLUB_UTC_OFFSET_S)`. For ids 1, 2, …
it raises for the first invoice for which every rule below holds, and stops: `INVOICES_RAISE_PER_TICK` is 1 (wave3
3, one raise per input). The rest waits for the next ticks. The rules, **in the order the tick checks them**:

1. the effective state is `read` and the kind is `invoice` or `debit_note` (record fields only);
2. due = `invoices_due_day` (the printed due date, else issue day + 14) is not 0 and today > due;
3. due >= `invoices_found_day(id)`: an invoice already past due, or past its 14-day mark, before **its own** file
   reached `clubd` is history: it is listed as unpaid but never notified (wave3 ruling 9);
4. today <= due + `INVOICES_NOTIFY_WINDOW_DAYS` (60): nor more than 60 days past due (wave3 ruling 9);
5. `notify_raised(notify slice, NOTIFY_KIND_INVOICE_UNPAID, club_id_from_u32(id))` is false (checked by the reactor,
   right after the date rules, so a notified invoice costs nothing more);
6. `invoices_pay_state` is `UNPAID` (a requested payment is not overdue here; bank raises its own kind).

`invoices_should_notify(…, id, today)` answers rules 1 to 4 and 6 (not 5, which needs notify's slice).

**No duplicate check in the tick.** Two records with the same supplier EIK and number (a rescan, 4.6
`invoices_twin`) are notified once each; the second notification and `list_invoices status problems` point a person
to the duplicate, who marks one of them not an invoice. **Cost per tick**: one pass over the records with O(1) work
each (rules 1 to 5 read the record, the index of notify's slice and nothing else; rule 6 reads the request's status
and at most one cash ledger entry by its id). With 8,192 records that is at most 8,192 record reads and one notify
index lookup per record within the 60-day window, each second; no scan is nested.

`NOTIFY_RAISE` payload: `kind` 0x0E01, `subsystem` `INVOICES_SUBSYSTEM` (0x0E), `night` 0 (a due date is a day, not
a night; notify prints `night -`), `raised_utc` = the tick's `now_utc` (as `uint32_t`), `subject` =
`club_id_from_u32(id)`, `amount_cents` = `invoices_gross_cents`, `title` = `Unpaid invoice ` + the number (or `#<id>`
when it has none), cut to 32 bytes on a UTF-8 boundary, zero padded; reserved bytes zero; `corr` and `mono_ms` of the
tick. A tick also emits nothing when the slices are missing.

### 4.8 Wiring (`invoices_module`)

Folds: `invoices_fold` on `INVOICES_SLICE` (`invoices.core`, `in` = the seven facts) and `invoices_texts_fold` on
`INVOICES_TEXTS_SLICE` (`invoices.texts`, `in` = every fact but `rejected`). Reactors: `invoices_react`
(`invoices`, `in` = the six commands, `emits` = the seven facts, `max_emit` 1) and `invoices_tick`
(`invoices.unpaid`, `in` = `CLUB_TICK`, `emits` = `NOTIFY_RAISE`, `max_emit` 1), both `CLUB_RANK_DOMAIN`, both with
`reads` = `INVOICES_SLICE`, `INVOICES_TEXTS_SLICE`, `LEDGER_SLICE`, notify's slice and the payreq slice. The stub
lists the first three; the implementer adds the other two (and the BUCK deps) once the notify and bank headers are
merged, by the names those headers give. The stub `src/invoices_types.c` holds the real rows.

### 4.9 Life of a record

| state (effective) | input | output | next |
|---|---|---|---|
| (none) | `add_file` accepted | `file_added` | `new` |
| any | `add_file` of a known checksum | nothing | unchanged |
| `new`, `unreadable`, `skipped` (no person) | `put_reading` | `reading_set` | the outcome |
| `read`, `not_an_invoice` (reader) | `put_reading` other values | `rejected` `ALREADY_READ` | unchanged |
| any, a person decided | `put_reading` | `rejected` `PERSON_DECIDED` | unchanged |
| any | `correct` accepted | `corrected` | `read` (by a person) |
| any but marked, no link | `mark` | `marked` | `not_an_invoice` (by a person) |
| `not_an_invoice` (by a person) | `correct` | `corrected` | `read` |
| `read`, payable | `set_payment` request / ledger / elsewhere | `payment_set` | `read`, pay state from 4.6 |
| `read`, linked | `set_payment` none (not an active request) | `payment_set` | `read`, unpaid unless printed paid |

## 5. `invtool`

`invtool_ctx_t` holds the invoices, invoice texts, ledger, ledger texts and people slices, an `invoices_requests_t`
bound to the payreq slice through a wrapper around `payreq_status`, a copy of the `club_env_t` and working memory
(ruling 33): `ids` for every matched record, cash candidates, supplier groups, the facts of one submit. `bind`
zeroes the context, reads the slices with `club_slice` and returns false (context zeroed) when `ctx` or `env` is
NULL, `env->call` is NULL or a slice is missing. `invtool_toolset.name` is `"invoices"`. "Now" is
`env.call->now_utc`; the caller is `env.call->person`.

### 5.1 Common text rules

- Every line ends with `\n`. No answer is longer than `INVTOOL_TEXT_BUDGET` (24,000 bytes). Listing tools stop after
  a whole line, keeping `INVTOOL_NOT_SHOWN_RESERVE` (128) bytes, plus `INVTOOL_TOTALS_RESERVE` (4,096) when totals
  follow, and then write `<n> more <invoices|files> not shown; call again with offset <m> to see them.` Counted words
  agree with the number (`1 invoice`, `2 invoices`, `1 file`).
- Amounts: two decimals, `-` for negative, no thousands separator, then the currency code (`437.38 EUR`); a BGN
  amount adds its euro amount (`855.43 BGN (437.37 EUR)`); a currency 0 prints `(currency not read)`; gross 0 prints
  `gross not read`. Dates `YYYY-MM-DD`, times local `YYYY-MM-DD HH:MM`. A person is `people_name`, or `person <id>`.
- Drive link: `https://drive.google.com/file/d/<drive_file_id>/view`.
- **State text**: `waiting to be read`; `read`; `unreadable: <reader_note>`; `not an invoice: <reader_note>`
  (reader); `not an invoice, marked by <person> <time>: <note>` (person); `skipped: <reader_note>`.
- **Pay text**: `unpaid`; `payment requested (request <r>)`; `paid by bank (request <r>)`; `paid in cash (cash entry
  <e>)`; `paid elsewhere: <note>`; `paid on the document`; `credit note, nothing to pay`; a dead link adds to
  `unpaid`: `; request <r> was cancelled` / `; cash entry <e> was voided`.
- **Due text**: `due <date>`; with no due date and an issue date: `due <issue + 14> (none printed)`; neither: `due
  unknown`. When the pay state is unpaid and today > due: ` (<d> days overdue)` (`1 day`).
- **File line F** (any record): `invoice <id> | found <seen time> | <state text> | <mime> | <size> bytes | md5 <32
  lower-case hex> | Drive file <drive_file_id> | <path>` (an incomplete text prints `(incomplete)`).
- **Invoice line L** (a `read` record): `invoice <id> | <issue date or found <date>> | <supplier_name or (supplier
  not read)> | EIK <eik or none> | no <number or none> | <gross text> | <due text> | <payment_method or method not
  printed> | IBAN <iban or none>[ (fails its check)] | <pay text>[ | check: <names of invoices_check_fields joined by
  ", ">][ | possible duplicate of invoice <t>]`. A record that is not `read` prints line F instead.
- **Check lines** (after a reading, a correction and in `get_invoice`), one per problem bit: `Check: the reader asks
  a person to check <fields>; correct_invoice with the right value (also the same value) clears this.`, `Check:
  <fields> not read.`, `Check: the EIK <e> fails its check digit.`, `Check: the IBAN
  <i> fails its check digits; it cannot be paid by bank until corrected.`, `Check: net <n> + VAT <v> is <s>, not the
  gross <g>.`, `Check: <field names> not recorded completely; send the same call again.`, `Check: invoice <t> has the
  same supplier EIK and number; one of them is probably a second scan: mark it with mark_not_an_invoice.`
- **Warning** (last line of the list tools and of every write that changed something) when free records, IBAN
  entries or pool bytes are below `INVTOOL_NEARLY_FULL_PERCENT` (10 %) of capacity: `Warning: the invoice list is
  nearly full: room for <r> more files, <i> IBANs and <t> bytes of text.`
- Argument errors (`is_error` true, one line, nothing submitted), in this order: `arguments: give a JSON object.`;
  `unknown argument: <name>.` (cut to 64 bytes on a character boundary); then each tool's own in schema order:

| case | text |
|---|---|
| `invoice_id` | `invoice_id: give a whole number from 1 to 8192.` |
| no such invoice | `invoice_id: no invoice <n>.` |
| `md5` | `md5: give the file's MD5 checksum as 32 hexadecimal digits.` |
| `drive_file_id` | `drive_file_id: give the Drive file id: 1 to 64 letters, digits, - or _.` |
| `path` | `path: give 1 to 255 bytes of text without line breaks.` |
| `size_bytes` | `size_bytes: give a whole number from 1 to 4294967295.` |
| `modified_utc_s` | `modified_utc_s: give Unix seconds from 0 to 4102444799.` |
| `mime_type` | `mime_type: give the MIME type as text, at most 255 bytes.` |
| `outcome` | `outcome: give read, unreadable, not_an_invoice or skipped.` |
| `reason` | `reason: give 1 to 160 bytes of text without line breaks.` |
| reason missing | `reason: required unless outcome is read.` |
| a reading field with another outcome | `<arg>: give reading fields only with outcome read.` |
| `supplier_name` | `supplier_name: give 1 to 120 bytes of text without line breaks.` |
| `supplier_eik` | `supplier_eik: give 9 or 13 digits.` |
| `supplier_vat_number` | `supplier_vat_number: give 4 to 14 letters and digits starting with two letters, for example BG204123454.` |
| `iban` | `iban: give 15 to 34 letters and digits starting with a country code and two digits; spaces are removed.` |
| `bic` | `bic: give 8 or 11 letters and digits starting with four letters.` |
| `invoice_number` | `invoice_number: give 1 to 32 bytes of text without line breaks.` |
| a date | `<arg>: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.` |
| an amount | `<arg>: give an amount from -1000000 to 1000000 with at most two decimals, for example 437.38.` |
| `currency` | `currency: give one of EUR, BGN, USD, GBP, CHF, RON, PLN, CZK, HUF, SEK, DKK, NOK, TRY.` |
| `payment_method` | `payment_method: give bank_transfer, card, cash or other.` |
| `document_kind` | `document_kind: give invoice, credit_note, debit_note or proforma.` |
| a boolean | `<arg>: give true or false.` |
| `confidence` | `confidence: give an object from reading field names to whole numbers from 0 to 100.` |
| confidence key | `confidence: <key> is not a reading field.` |
| `needs_review` | `needs_review: give an array of reading field names.` |
| `needs_review` item | `needs_review: <item> is not a reading field.` |
| `extractors` | `extractors: give local or local_and_claude.` |
| nothing to correct | `give at least one field to correct.` |
| `status` | `status: give unpaid, paid, all or problems.` |
| `to_date` before `from_date` | `to_date: must not be before from_date.` |
| `supplier` | `supplier: give 1 to 120 bytes: the EIK, or part of the name.` |
| `offset` | `offset: give a whole number from 0 to 8192.` |
| `cash_entry_id` | `cash_entry_id: give a whole number from 1 to 6144.` |
| no such entry | `cash_entry_id: no entry <n> in the cash ledger.` |
| `paid_elsewhere` | `paid_elsewhere: give 1 to 160 bytes of text without line breaks.` |
| both or neither | `give either cash_entry_id or paid_elsewhere.` |
| `invoice_id` and `md5` | `give either invoice_id or md5.` |
| missing | `<arg>: required.` |
| not bound | `the invoice list is not available.` |

Numbers are read exactly from the number text (`json_number_text`): an optional `-` only for amounts, digits, at
most one `.` with one or two decimals, no exponent, not a string; whole numbers have no `.`. Text: a JSON string,
valid UTF-8, no byte below 0x20 and no 0x7F, length in bytes. Codes are normalised before checking: spaces removed
from EIK, VAT number, IBAN and BIC, ASCII letters upper-cased in VAT number, IBAN and BIC. In `correct_invoice` an
empty string `""` clears a text, code or date field and `0` clears an amount. Limits in descriptions, schemas and
texts come from the constants (`_Static_assert` in `src/`).

**Reading arguments** (`submit_invoice_reading` and `correct_invoice`, schema fragment `R`):

```json
"supplier_name":{"type":"string","description":"The supplier's name as printed, at most 120 bytes."},
"supplier_eik":{"type":"string","description":"The supplier's EIK (Bulgarian company number), 9 or 13 digits."},
"supplier_vat_number":{"type":"string","description":"The supplier's VAT number, for example BG204123454."},
"iban":{"type":"string","description":"The supplier's IBAN as printed; spaces are removed."},
"bic":{"type":"string","description":"The supplier's bank BIC, 8 or 11 characters."},
"invoice_number":{"type":"string","description":"The invoice number as printed, at most 32 bytes."},
"issue_date":{"type":"string","description":"Date of issue, YYYY-MM-DD."},
"tax_event_date":{"type":"string","description":"Date of the tax event, YYYY-MM-DD."},
"due_date":{"type":"string","description":"Payment due date, YYYY-MM-DD, only when printed."},
"net":{"type":"number","description":"Net amount (tax base), at most two decimals."},
"vat":{"type":"number","description":"VAT amount, at most two decimals."},
"gross":{"type":"number","description":"Total to pay, at most two decimals; negative for a credit note when printed so."},
"currency":{"type":"string","enum":["EUR","BGN","USD","GBP","CHF","RON","PLN","CZK","HUF","SEK","DKK","NOK","TRY"],"description":"Currency of the amounts; the primary one when two are printed."},
"payment_method":{"type":"string","enum":["bank_transfer","card","cash","other"],"description":"Payment method as printed."},
"document_kind":{"type":"string","enum":["invoice","credit_note","debit_note","proforma"],"description":"Kind of document; default invoice."},
"paid_on_document":{"type":"boolean","description":"true when the document itself says it was paid (a paid mark, an attached till receipt, or card payment at a terminal)."}
```

### 5.2 `submit_invoice_file` (for the reader)

Title `Submit an invoice file`. Flags `MCP_TOOL_IDEMPOTENT`. Description (exact):

> Records one file found in the invoices folder so that it can be read: its Drive file id, its path in the folder,
> its MD5 checksum, size, MIME type and modified time. Files are kept once per checksum: a file whose content is
> already known adds nothing and the answer names the invoice id it has, so calling this again for the same file is
> safe. A new file gets an invoice id and waits to be read (list_invoice_files_to_read, submit_invoice_reading).
> The change is immediate and lives only in this system; nothing is read from Drive here.

Schema:

```json
{"type":"object","properties":{
 "drive_file_id":{"type":"string","description":"The Drive file id."},
 "path":{"type":"string","description":"Path of the file inside the invoices folder, at most 255 bytes."},
 "md5":{"type":"string","description":"MD5 checksum of the content, 32 hexadecimal digits."},
 "size_bytes":{"type":"integer","minimum":1,"maximum":4294967295,"description":"Size in bytes."},
 "mime_type":{"type":"string","description":"MIME type, for example application/pdf."},
 "modified_utc_s":{"type":"integer","minimum":0,"maximum":4102444799,"description":"Modified time in Drive as Unix seconds; 0 or absent when not known."}},
 "required":["drive_file_id","path","md5","size_bytes","mime_type"],"additionalProperties":false}
```

Steps: `invoices_by_checksum`. Known: when its `path` or `drive_file_id` text is waiting, send the given value's
parts for that field (part 0 restarts); answer `Already known: invoice <id> has the same content; nothing added.`,
line F, and when the given Drive id differs from the stored one `This copy (Drive file <id>, <path>) is not
recorded.` New: one `invoices.add_file` (`seen_utc` = now, `mime` = `invoices_mime_from_type`), then the parts of
`path` and `drive_file_id`, stopping at the first part not answered by `text_set`.

| outcome | first line | `is_error` |
|---|---|---|
| `file_added` | `Added invoice <id>: waiting to be read.` | false |
| known | `Already known: invoice <id> has the same content; nothing added.` | false |
| `FULL` | `Refused: the invoice list is full (8192 files); nothing changed.` | true |
| `TEXTS_FULL` | `Refused: the invoice text space is full; nothing changed.` | true |
| other rejection | `Refused: the file is not valid (reason <code>); nothing changed.` | true |
| submit not OK | `Not recorded: the change could not be recorded.` (only line) | true |

Then line F; `Warning: the path or Drive file id was not recorded completely; submit the file again to complete
it.` when a part failed; the warning of 5.1.

Example (invented), `{"drive_file_id":"1Exmpl0Fi1e0000000000000000000A01","path":"inbox/scan_20261203_101500.pdf",
"md5":"fd48da544e5a7e0b8d565c56f35ff65d","size_bytes":218344,"mime_type":"application/pdf","modified_utc_s":1796292900}`
at 2026-12-03 10:17:

```
Added invoice 412: waiting to be read.
invoice 412 | found 2026-12-03 10:17 | waiting to be read | pdf | 218344 bytes | md5 fd48da544e5a7e0b8d565c56f35ff65d | Drive file 1Exmpl0Fi1e0000000000000000000A01 | inbox/scan_20261203_101500.pdf
```

The same content found again in a month folder:

```
Already known: invoice 412 has the same content; nothing added.
invoice 412 | found 2026-12-03 10:17 | waiting to be read | pdf | 218344 bytes | md5 fd48da544e5a7e0b8d565c56f35ff65d | Drive file 1Exmpl0Fi1e0000000000000000000A01 | inbox/scan_20261203_101500.pdf
This copy (Drive file 1Exmpl0Fi1e0000000000000000000B02, 2026/2026-12/purchases/scan_20261203_101500.pdf) is not recorded.
```

### 5.3 `list_invoice_files_to_read` (for the reader)

Title `List invoice files to read`. Flags `MCP_TOOL_READ_ONLY`. Description (exact):

> Lists the invoice files that are waiting to be read, oldest first, with each file's invoice id, MD5 checksum, MIME
> kind, size, Drive file id and path, so a reader can find the file and submit what it read with
> submit_invoice_reading. Give include_unreadable true to also list files a reader found unreadable and no person has
> corrected, to try them again. A long answer stops after a whole line and its last line gives the offset that
> continues it. Reads only; changes nothing.

Schema: `include_unreadable` (boolean), `offset` (integer 0..8192). Text: `<m> files waiting to be read.` (`... to
be read or read again.` with the flag) or `No files waiting to be read.`; lines F from `offset`; the cut line; the
warning.

### 5.4 `submit_invoice_reading` (for the reader)

Title `Submit what was read from an invoice file`. Flags `MCP_TOOL_IDEMPOTENT`. Description (exact):

> Records what a reader read from one invoice file (invoice_id from list_invoice_files_to_read). outcome read gives
> the fields as printed: supplier_name, supplier_eik, supplier_vat_number, iban, bic, invoice_number, issue_date,
> tax_event_date, due_date (only when printed), net, vat, gross, currency, payment_method, document_kind and
> paid_on_document, each optional; confidence, an object from those field names to 0..100 (a field without one
> counts as 0); needs_review, the names of the fields a person must check (shown to people until a person corrects
> them); and extractors, local or local_and_claude (whether Claude was one of the extractors). reason is then an
> optional remark. outcome unreadable, not_an_invoice or skipped needs reason (at most 160 bytes) and no fields
> (extractors is still allowed). A file is read once: a second, different reading is refused once it was read or
> found not to be an invoice, and any reading is refused once a person corrected or marked it; unreadable and
> skipped files may be read again. Sending the same reading again changes nothing. The change is immediate and
> lives only in this system.

Schema: `invoice_id` (integer 1..8192, required), `outcome` (enum, required), `reason` (string), fragment `R`,
`confidence` (`{"type":"object","additionalProperties":{"type":"integer","minimum":0,"maximum":100}}`),
`needs_review` (`{"type":"array","items":{"type":"string","enum":[the 16 field names]},"uniqueItems":true}`),
`extractors` (`{"type":"string","enum":["local","local_and_claude"]}`, default `local`).

Steps: the invoice must exist (argument error otherwise). One `invoices.put_reading` (outcome, the fields,
`document_kind` default invoice with outcome read, confidence by field, `review` from `needs_review`, flag `CLAUDE`
for `local_and_claude`, `codes` for the codes given, lengths, the
reason as `reader_note`), then whether a fact came or nothing: the parts of `supplier_name`, `invoice_number`,
`supplier_vat_number`, `reader_note`, `supplier_eik`, `bic`, `iban` that are given, in that order, stopping at the
first part answered by a rejection.

| outcome | first line | `is_error` |
|---|---|---|
| `reading_set` | `Recorded the reading of invoice <id>: <read / unreadable / not an invoice / skipped>.` | false |
| nothing | `Already recorded; nothing changed.` | false |
| `PERSON_DECIDED` | `Refused: a person already corrected or marked invoice <id>; a reading is no longer taken. Nothing changed.` | true |
| `ALREADY_READ` | `Refused: invoice <id> was already read (<state text>); a different reading cannot replace it. A person can correct it with correct_invoice. Nothing changed.` | true |
| `TEXTS_FULL` | `Refused: the invoice text space is full; nothing changed.` | true |
| other | `Refused: the reading is not valid (reason <code>); nothing changed.` | true |
| submit not OK | `Not recorded: the change could not be recorded.` | true |

Then line L (or F); `Warning: the IBAN was not recorded: the list of IBANs is full (1024).` when the IBAN part got
`IBANS_FULL`; the check lines; the warning.

Example (invented), `{"invoice_id":412,"outcome":"read","supplier_name":"Примерна Търговия ООД",
"supplier_eik":"204123454","supplier_vat_number":"BG204123454","iban":"BG31 XMPL 9661 1012 3456 78","bic":"XMPLBGSF",
"invoice_number":"0000004711","issue_date":"2026-12-02","tax_event_date":"2026-12-02","due_date":"2026-12-16",
"net":364.48,"vat":72.9,"gross":437.38,"currency":"EUR","payment_method":"bank_transfer","document_kind":"invoice",
"paid_on_document":false,"confidence":{"supplier_name":96,"supplier_eik":99,"supplier_vat_number":99,"iban":84,
"bic":97,"invoice_number":99,"issue_date":98,"tax_event_date":95,"due_date":93,"net":97,"vat":97,"gross":99,
"currency":99,"payment_method":92,"document_kind":99,"paid_on_document":90},"needs_review":["iban"],
"extractors":"local_and_claude"}`:

```
Recorded the reading of invoice 412: read.
invoice 412 | 2026-12-02 | Примерна Търговия ООД | EIK 204123454 | no 0000004711 | 437.38 EUR | due 2026-12-16 | bank_transfer | IBAN BG31XMPL96611012345678 | unpaid | check: iban
Check: the reader asks a person to check iban; correct_invoice with the right value (also the same value) clears this.
```

### 5.5 `list_invoices`

Title `List invoices`. Flags `MCP_TOOL_READ_ONLY`. Description (exact):

> Lists supplier invoices with what is needed to pay them: supplier, EIK, invoice number, date, gross amount, due
> date, payment method, IBAN and whether and how it was paid (by bank through a payment request, in cash through a
> cash ledger entry, elsewhere, or as printed on the document). status is unpaid (default: unpaid and payment
> requested, with totals to pay per supplier and IBAN), paid, problems (unreadable files and readings to check) or
> all (every file, also those that are not invoices). Optionally give from_date and to_date (YYYY-MM-DD, the invoice
> date; a file not read yet counts by the day it was found) and supplier (the EIK, or part of the name). Euro totals
> convert BGN at the fixed rate 1.95583. A long answer stops after a whole line and its last line gives the offset
> that continues it. Reads only; changes nothing.

Schema: `status` (enum), `from_date`, `to_date` (strings), `supplier` (string), `offset` (integer 0..8192).

Text: first line `<m> <unpaid invoices | paid invoices | invoices with problems | files>[ from <from>][ to
<to>][ of supplier "<supplier>"].` or `No <...>[...].`; then lines L (F for records not `read`) from `offset`; the
cut line. Then, for `unpaid` over all matched (not only the page): `To pay, by supplier and IBAN (<k> groups):`
and per group (records with the same EIK text and IBAN index, both possibly empty, in order of their first id, at
most `INVTOOL_GROUPS_SHOWN` (30), then `<k> more groups not shown.`): `<supplier of the first> | EIK <eik or none> |
IBAN <iban or none> | <n> invoices | <euro sum> EUR[ | <r> payment requested]`; last `Total unpaid: <sum> EUR in <n>
invoices[; <k> in other currencies not summed][; <d> possible duplicates not summed].` A record whose twin has a
lower id is not summed. For `paid`: last `Total paid: <sum> EUR in <n> invoices.` Then the warning.

Example (invented), `{}` at 2026-12-20 09:00:

```
3 unpaid invoices.
invoice 380 | 2026-11-20 | Lemon Stall EOOD | EIK 175032867 | no 81 | 45.30 EUR | due 2026-12-04 (none printed) (16 days overdue) | cash | IBAN none | unpaid
invoice 412 | 2026-12-02 | Примерна Търговия ООД | EIK 204123454 | no 0000004711 | 437.38 EUR | due 2026-12-16 (4 days overdue) | bank_transfer | IBAN BG31XMPL96611012345678 | unpaid
invoice 431 | 2026-12-09 | Примерна Търговия ООД | EIK 204123454 | no 0000004790 | 884.91 EUR | due 2026-12-23 | bank_transfer | IBAN BG31XMPL96611012345678 | payment requested (request 7)
To pay, by supplier and IBAN (2 groups):
Lemon Stall EOOD | EIK 175032867 | IBAN none | 1 invoice | 45.30 EUR
Примерна Търговия ООД | EIK 204123454 | IBAN BG31XMPL96611012345678 | 2 invoices | 1322.29 EUR | 1 payment requested
Total unpaid: 1367.59 EUR in 3 invoices.
```

### 5.6 `get_invoice`

Title `Get one invoice`. Flags `MCP_TOOL_READ_ONLY`. Description (exact):

> Shows one invoice file with everything known about it: the file (path, Drive link, size, checksum, times), its
> state, every field read with its confidence, which fields the reader asks a person to check, which a person
> corrected, which extractors read it (local models, or local models and Claude), the payment (request, cash
> ledger entry, elsewhere or as printed) and, for an unpaid invoice paid in cash, cash ledger entries of the same
> amount that may be its payment. Give invoice_id, or md5 (the file's checksum). Reads only; changes nothing.

Schema: `invoice_id` (integer 1..8192), `md5` (string); exactly one.

Lines: (1) `Invoice <id>: <state text>[; <pay text>, <due text>].` (2) `File: <path> | Drive file <id> (<link>) |
<mime> | <size> bytes | md5 <hex> | modified <time or unknown> | found <time>`. For a `read` record: (3) one line
per field 1..16 in order: `<name>: <value or not read>` + ` (confidence <c>%)` + ` NEEDS CHECK` when its `review`
bit is set, or ` (corrected)` for a field in `corrected`; amounts as 5.1 without the euro part except gross;
`paid_on_document: yes|no`. (3b) `Read by local models.` or `Read by local models and Claude.` (flag `CLAUDE`).
(4) `Corrected by <person> <time>.` when `corrected` != 0. (5) For a request link: `Payment request <r>: <requested|paid|cancelled|
unknown>.`; for a cash link: `Cash entry <e>: out <amount> EUR on <date> | <counterparty>[ | VOIDED]; it pays
invoices <ids>.` (6) Method cash, pay state unpaid: `Possible cash entries: entry <e> (out <amount> EUR on <date>,
<counterparty>), ...` from `invoices_cash_candidates` (at most 5) or `No cash entry of <amount> EUR found near the
invoice date.` (7) The check lines. (8) `Reader note: <text>` and, for a person verdict or paid elsewhere, `Note:
<text>`. Not found by md5: `No invoice has md5 <hex>.` (`is_error` false).

Example (invented), `{"invoice_id":380}`:

```
Invoice 380: read; unpaid, due 2026-12-04 (none printed) (16 days overdue).
File: 2026/2026-11/purchases/scan_20261120_163000.pdf | Drive file 1Exmpl0Fi1e0000000000000000000C03 (https://drive.google.com/file/d/1Exmpl0Fi1e0000000000000000000C03/view) | pdf | 95211 bytes | md5 7eb7234657a05fb5e19cd82c552d9a45 | modified 2026-11-20 16:31 | found 2026-12-01 08:00
supplier_name: Lemon Stall EOOD (confidence 93%)
supplier_eik: 175032867 (confidence 97%)
supplier_vat_number: not read
iban: not read
bic: not read
invoice_number: 81 (confidence 95%)
issue_date: 2026-11-20 (confidence 98%)
tax_event_date: 2026-11-20 (confidence 98%)
due_date: not read
net: 37.75 EUR (confidence 96%)
vat: 7.55 EUR (confidence 96%)
gross: 45.30 EUR (confidence 99%)
currency: EUR (confidence 99%)
payment_method: cash (confidence 94%)
document_kind: invoice (confidence 99%)
paid_on_document: no (confidence 91%)
Read by local models.
Possible cash entries: entry 512 (out 45.30 EUR on 2026-11-20, Lemon Stall)
```

### 5.7 `correct_invoice`

Title `Correct an invoice`. Flags 0. Description (exact):

> Corrects fields of one invoice as a person read them; a corrected field always wins over what the reader read and
> is no longer flagged to check. Give invoice_id and any of supplier_name, supplier_eik, supplier_vat_number, iban,
> bic, invoice_number, issue_date, tax_event_date, due_date, net, vat, gross, currency, payment_method,
> document_kind and paid_on_document; "" clears a text or date and 0 clears an amount. Correcting a file that was
> not read, or was marked not an invoice, makes it an invoice read by you. While the invoice is in a payment request
> that is requested or paid, its supplier EIK, IBAN, gross, currency and kind cannot change. The change is immediate
> and lives only in this system.

Schema: `invoice_id` (required), fragment `R`. Submits one `invoices.correct` (`fields` = the arguments given,
`person` = caller, `decided_utc` = now, `codes` for non-empty codes), then the parts of the non-empty texts and codes
in the order of 5.4.

| outcome | first line | `is_error` |
|---|---|---|
| `corrected` | `Corrected invoice <id>: <field names joined by ", ">.` + ` It was marked not an invoice; it is an invoice again.` when the verdict was `NOT_INVOICE` | false |
| nothing | `Nothing to correct: invoice <id> already has these values.` | false |
| `REQUEST_ACTIVE` | `Refused: invoice <id> is in payment request <r> (<requested\|paid>); its supplier EIK, IBAN, gross, currency and kind cannot change while it stands. Nothing changed.` | true |
| `TEXTS_FULL` | `Refused: the invoice text space is full; nothing changed.` | true |
| other | `Refused: the correction is not valid (reason <code>); nothing changed.` | true |
| submit not OK | `Not recorded: the change could not be recorded.` | true |

Then line L; the IBAN warning of 5.4; the check lines; the warning. Example (invented), `{"invoice_id":412,
"iban":"BG70XMPL96611087654321"}`:

```
Corrected invoice 412: iban.
invoice 412 | 2026-12-02 | Примерна Търговия ООД | EIK 204123454 | no 0000004711 | 437.38 EUR | due 2026-12-16 (4 days overdue) | bank_transfer | IBAN BG70XMPL96611087654321 | unpaid
```

### 5.8 `link_invoice_payment`

Title `Link an invoice to its payment`. Flags 0. Description (exact):

> Records how one invoice was paid when it was not paid through a payment request: give cash_entry_id, the cash
> ledger entry (cash taken out) that paid it (one entry may pay several invoices), or paid_elsewhere, a short note
> on how it was paid (for example by the owner's own card), at most 160 bytes. Payment requests link their invoices
> themselves. Refused when the invoice already has a live payment; unlink it first with unlink_invoice_payment. The
> change is immediate and lives only in this system; no money moves.

Schema: `invoice_id` (required), `cash_entry_id` (integer 1..6144), `paid_elsewhere` (string); exactly one of the
last two. The entry must exist (argument error). Submits one `invoices.set_payment` (ledger with the entry id, or
elsewhere with the note's parts after `payment_set`).

| outcome | first line | `is_error` |
|---|---|---|
| `payment_set`, ledger | `Linked invoice <id> to cash entry <e>: paid in cash.` | false |
| `payment_set`, elsewhere | `Marked invoice <id> as paid elsewhere.` | false |
| nothing | `Already linked; nothing changed.` | false |
| `NOT_PAYABLE` | `Refused: invoice <id> is not a read invoice that can be paid (<state text, or a credit note>); nothing changed.` | true |
| `UNUSABLE` | `Refused: cash entry <e> is voided or is not cash taken out; nothing changed.` | true |
| `ALREADY_LINKED` | `Refused: invoice <id> is already <pay text>; unlink it first with unlink_invoice_payment. Nothing changed.` | true |
| `TEXTS_FULL` | `Refused: the invoice text space is full; nothing changed.` | true |
| other | `Refused: the link is not valid (reason <code>); nothing changed.` | true |
| submit not OK | `Not recorded: the change could not be recorded.` | true |

Then line L; for a cash link `Cash entry <e>: out <amount> EUR on <date> | <counterparty>; it pays invoices <ids>.`
and, when the euro gross of those invoices does not sum to the entry's amount, `Warning: cash entry <e> is <amount>
EUR but the invoices linked to it come to <sum> EUR.`; the warning.

Example (invented), `{"invoice_id":380,"cash_entry_id":512}`:

```
Linked invoice 380 to cash entry 512: paid in cash.
invoice 380 | 2026-11-20 | Lemon Stall EOOD | EIK 175032867 | no 81 | 45.30 EUR | due 2026-12-04 (none printed) | cash | IBAN none | paid in cash (cash entry 512)
Cash entry 512: out 45.30 EUR on 2026-11-20 | Lemon Stall; it pays invoices 380.
```

### 5.9 `unlink_invoice_payment`

Title `Unlink an invoice from its payment`. Flags `MCP_TOOL_DESTRUCTIVE`. Description (exact):

> Removes the payment link of one invoice (a cash ledger entry, a paid-elsewhere note, or a payment request that was
> cancelled), so the invoice counts as unpaid again unless the document says it was paid. A link to a payment
> request that is still requested or already paid cannot be removed here; cancel the request in the bank tools. The
> change is immediate and lives only in this system; no money moves.

Schema: `invoice_id` (required). Submits `invoices.set_payment` with `paid_by` none.

| outcome | first line | `is_error` |
|---|---|---|
| `payment_set` | `Unlinked invoice <id>; it was <pay text before>.` | false |
| `NOT_LINKED` | `Refused: invoice <id> has no payment link; nothing changed.` | true |
| `REQUEST_ACTIVE` | `Refused: invoice <id> is in payment request <r>, which is <requested\|paid>; cancel the request in the bank tools first. Nothing changed.` | true |
| other / submit not OK | as 5.8 | true |

Then line L and the warning. Example: `{"invoice_id":380}` → `Unlinked invoice 380; it was paid in cash (cash entry
512).` and line L ending `| unpaid`.

### 5.10 `mark_not_an_invoice`

Title `Mark a file as not an invoice`. Flags `MCP_TOOL_DESTRUCTIVE`. Description (exact):

> Marks one file of the invoice list as not an invoice (for example a delivery note, a statement, or a second scan of
> an invoice already listed), with a reason of at most 160 bytes. It then leaves the unpaid list and raises no
> notification; it stays in list_invoices with status all. Refused while the file has a payment link. To undo, give
> its fields with correct_invoice. The change is immediate and lives only in this system.

Schema: `invoice_id`, `reason` (both required). Submits `invoices.mark` (`person` = caller, `decided_utc` = now),
then the reason's parts.

| outcome | first line | `is_error` |
|---|---|---|
| `marked` | `Marked invoice <id> as not an invoice.` | false |
| `ALREADY_MARKED` | `Refused: invoice <id> is already marked not an invoice (by <person> <time>: <note>); nothing changed.` | true |
| `LINKED` | `Refused: invoice <id> has a payment link (<pay text>); unlink it first. Nothing changed.` | true |
| other / `TEXTS_FULL` / submit not OK | as 5.8 | true |

Then line F and the warning. Example (invented), `{"invoice_id":433,"reason":"second scan of invoice 412"}`:

```
Marked invoice 433 as not an invoice.
invoice 433 | found 2026-12-05 09:12 | not an invoice, marked by Ana Petrova 2026-12-20 09:05: second scan of invoice 412 | pdf | 230117 bytes | md5 c7382ce3941a33090ca32cf0dfe4ce2e | Drive file 1Exmpl0Fi1e0000000000000000000D04 | inbox/scan_20261205_091000.pdf
```

## 6. Who may do what

No roles: everyone signed in may call every tool; the reader is a person like any other (wave3 4) and its calls are
attributed in `CLUB_CALLED`. The reader's tools are 5.2 to 5.4, people's 5.5 to 5.10; nothing stops a person from
submitting a reading or the reader from reading lists. Every correction, mark and link carries the person and time
in its payload (the selectors show who corrected or marked).

## 7. Tests

**invoices** (wave2 section 9): layout of every payload, record and both slices (the header pins them);
`invoices_types` passes `ev_table_check`; the module validates in `hub` (with stand-in notify and payreq slices
until those modules merge); names to values and back for every enum and an unknown one; `invoices_mime_from_type`
for each listed type, a parameter, case and an unknown type; `invoices_to_euro` for EUR, BGN (positive, negative,
1 cent, 1.95583 BGN = 1.00 EUR), an other currency; `invoices_eik_valid` for valid 9- and 13-digit EIKs, each
fallback branch (a sum of 10), a wrong digit, a wrong length, a letter; `invoices_iban_valid` for the invented
examples, a changed digit, a BG IBAN of 21 bytes, lower case, a space. Reactor per command with one test per
rejection reason in check order and one "first failure wins"; `add_file` of a known checksum producing nothing;
reading: every outcome, the not-read field rules, `review` and the `CLAUDE` flag stored (also with a non-read
outcome), a correction clearing exactly its fields' `review` bits and keeping `CLAUDE`, a retry producing nothing, a re-read of `unreadable` and
`skipped`, `ALREADY_READ`, `PERSON_DECIDED` after a correction and after a mark; correction: each field kind set and
cleared, `codes` and `pending`, verdict flip from not-an-invoice, kind defaulting to invoice, `REQUEST_ACTIVE` for
each payment field and not for another field, nothing for equal numbers; texts: parts in order, out of order,
beyond the declared length, a last part leaving the text short, length 0, unknown owner, restart at part 0, a
120-byte Cyrillic supplier name in its parts, a complete text sent again (nothing) and changed (`TEXT_DONE`); codes:
each format refusal, a code part not pending (equal: nothing; other: `TEXT_ORDER`), IBAN interning (two records
sharing one entry), the IBAN table full; marks: `ALREADY_MARKED`, `LINKED`; payments: each kind, the same link
again, `NOT_PAYABLE` for each state and a credit note, `UNUSABLE` for a voided entry, an in entry and a cancelled
request, `ALREADY_LINKED` for each live link and replacement of a dead link, unlink with `NOT_LINKED` and
`REQUEST_ACTIVE`; capacity: record 8,192 accepted and 8,193 refused, the 1,024th IBAN and one more, the last pool
byte and one more; each fold rule including a fact applied twice and an id gap; every selector with order, `skip`,
`cap`, `matched` and bad input; pay state for each link and status with a fake `invoices_requests_t`; twins (the
lowest of three, the scan stopping at the first match);
check fields and problems for each bit; cash candidates (window edges, voided, in, other kind, already linked,
order); the notification: each rule of 4.7 at its edge (the due day itself, 14 days after the issue day without a due date,
the record's own found day: due on the day its file arrived is notified, due the day before is never, whatever other
records arrived earlier; day 60 and day 61 after due; a requested payment; a dead link to a cancelled request),
two twins notified once each, one raise per tick then the next on the next tick, nothing when `notify_raised` is
true (and the pay state then not consulted: a fake `invoices_requests_t` counts its calls), the payload bytes with
`night` 0, the title cut on a UTF-8 boundary; replay (all facts of a mixed history into zeroed slices give the same bytes
of both); one test through the real runtime with `invoices_module`.

**invtool**: every argument error of 5.1 and each tool's order of checks; code normalisation; each answer row of
5.2 to 5.10 with a fake sink (rejections, submit failure, a part refused mid-text); the examples checked whole with
the same invented data; the retry paths (a known file with an incomplete path; the same reading twice); paging at
the 24,000-byte budget with `offset` continuing exactly, the totals after a cut page, more than 30 groups; the
overdue and due texts; the nearly-full warning at its edge; `bind` with each slice missing; a `c_fuzz` target
driving all nine tools with arbitrary and templated JSON that checks every call returns, writes valid UTF-8 lines
and stays within the budget.

## 8. Implementation tasks

| task | paths | depends on |
|---|---|---|
| T300-invoices-state | `systems/club/invoices/invoices/**` | kit, `textparts`, `eutime`, `ledger` (merged); `systems/club/notify/alerts/alerts.h` (T300-notify) for `notify_raised`, `NOTIFY_RAISE`, its payload and `NOTIFY_KIND_INVOICE_UNPAID`; `systems/club/bank/payreq/payreq.h` (T300-bank) for `payreq_status` and its slice id; only the reactors need them. Starts with the reactors' `reads` and BUCK deps of 4.8. |
| T300-invtool | `systems/club/invoices/invtool/**` | T300-invoices-state merged; payreq header; `people`, `ledger`, `lib/fmt/mcp` (merged) |
| T302-registry | one task for all of wave 3, [wave3.md](../wave3.md) section 9 | appends `invoices_module` and `invtool_toolset` with the other wave 3 modules and toolsets |
| T300-reader (private) | the private repository | [reader.md](reader.md); the tool contract here (fixed); runs against a deployed `clubd` with T302-registry and T302-deploy |

The headers are the contract; each module task writes its sources, tests and `README.md`. T300-invtool may add
working-memory fields to `invtool_ctx_t` (ruling 33), nothing else. A static assertion in `invoices` src pins
`invoices_request_status_t` to `payreq_status_t` once the payreq header is in.

## 9. Departures and notes for the lead

- `invoices.h` takes the payreq status through `invoices_requests_t` (a context and a status function) instead of
  including `systems/club/bank/payreq/payreq.h`, and it does not include `systems/club/notify/alerts/alerts.h`
  either. This is kept on purpose: the header, the selectors and their tests stay independent of bank and notify,
  so T300-invoices-state can start its selectors and folds before those modules merge. Only the two reactors (in
  `src/`, with the BUCK deps and the `reads` of 4.8) call `payreq_status` and `notify_raised` directly; the
  values of `invoices_request_status_t` are pinned to `payreq_status_t` by a static assertion in `src/`.
- Owner additions to the fixed names: `INVOICES_PAID_ELSEWHERE` 3 (paid by the owner's card or another way outside
  `clubd`), and the paid mark of the document (`paid_on_document`) counts as paid.
- Wave2 3 "who and when": person and time are in the correction, mark and payment payloads because `get_invoice`
  and the mark text show who did it; `CLUB_CALLED` is not in any slice. The reader's readings carry no person.
- Duplicates by content are not stored (wave3 6: "deduplicates on the checksum"); duplicates by rescan are flagged
  (twin), not merged.
- The core slice (1.15 MB) is over the 256 KiB guidance; justified in 4.4.
- `mcp_tool_t` tables stay empty in the stub (`n_tools` 0); the descriptions above are exact.

## 10. Open questions (with recommendations)

1. **Root slice memory.** Decided (wave3 ruling 8): `APP_SLICE_BYTES` goes to 32 MiB in T302-registry; invoices
   takes 3.18 MB of it.
2. **History not notified** (4.7 rules 3 and 4). Decided (wave3 ruling 9, corrected after the review): per record,
   by the day **its own** file arrived (`invoices_found_day`), not by the first file ever; and never more than 60
   days past due.
3. **"Paid on the document" counts as paid.** Decided (wave3 ruling 9): accepted, as is `INVOICES_PAID_ELSEWHERE`.
4. **Proforma.** Payable (a request may link it) but never notified, because the final invoice follows.
   Recommended: accept.
5. **Matching to the bank.** Wallet transactions are not readable yet (wave3 6), so invoices are matched to the
   bank only through payment requests. When they are, bank adds a request status "matched" or links transactions to
   requests; invoices need no change. Recommended: accept.
6. **Re-reading.** A file is read once; to re-read after a better OCR a person corrects fields. Recommended: accept;
   a "reset reading" tool can follow if the reader improves a lot.
7. **Left out on purpose:** line items, sales invoices, storing every copy's location, supplier records of their
   own (EIK is the key; names come from the invoices), automatic linking of cash entries (only suggested), roles.
