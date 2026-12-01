# Wave 4 contract: `books` part 1 (`bankbook`, `recon`, `booktool`)

*2026-12-01 · T400-design · binds `systems/club/books/bankbook`, `systems/club/books/recon`,
`systems/club/books/booktool`, T402-registry and the papers reader where it calls these tools*

[wave4.md](../wave4.md), [wave3.md](../wave3.md) and [wave2.md](../wave2.md) bind this file; where they disagree with
it, they win. Style: include guards, no comments, no macros, no one- or two-letter identifiers (`tasks/STYLE.md`).
Every example value is invented.

## 1. Purpose and scope

`bankbook` keeps the venue's bank accounts (with the day each opened and closed), the statements imported for them
and every statement line. `recon` keeps **matches**: balanced groups of money (bank lines, cash ledger entries) and
what explains it (invoices, payment requests, reasons). `booktool` lets the papers reader submit statements and lines,
and lets people list lines, see suggestions, match and dissolve.

Out of scope: reading files (the papers reader does, wave4.md 12); calling a bank (no adapter, wave4 ruling 1);
moving money; editing or deleting a line (wave4 ruling 7); the month checklist and close (`monthend`,
[close.md](close.md)); the P&L (closetool); changing wave 3 modules (`booktool` keeps their links in step with their
own commands, 7.7).

## 2. Words

- **Day**: a local calendar day as days since 1970-01-01 (`eutime_day_from_text`), valid 10957..47481.
  **Month** of a day: `eutime_month_first(day)` (T401-eutime), written `M`.
- **Account**: a bank or payment account of the venue, id 1..16, a counter born in `clubd`. **Active on a day**:
  `opened_day <= day` and (`closed_day == 0` or `day <= closed_day`).
- **Statement**: what the bank says about one account for a range of days: opening and closing balance and the
  number of lines. **Line**: one statement row as submitted (after the reader's daily sums, wave4 ruling 6), signed:
  money in `+`, money out `−`.
- **Money**: a bank line, or a cash ledger entry (`LEDGER_IN` `+`, `LEDGER_OUT` `−`). **Explanation**: an invoice,
  a payment request or a reason.
- **Allocation**: the signed part of a money item or document that one match uses. **Match**: money and explanations
  whose allocations sum to 0 (**balanced**). A money item is **matched** when the allocations of the live matches
  that hold it equal its amount and each of those matches is balanced.
- **Closed month**: `monthend_month_closed(monthend, day)` ([close.md](close.md) 5.3) is true for the day's month.
  `monthend` is the leaf state module of `books` (close.md 5): it depends on nothing else in `books`, so `bankbook`,
  `recon` and `fiscal` may read its slice and call it without a dependency cycle; the month checklist that reads them
  all is the separate module `monthcheck` (close.md 6).
- **Currency.** A line's amount and every balance of a statement are in the **account's currency** (minor units:
  cents, stotinki). `recon` works in **euro cents**: each money member's allocation is the euro value of its part,
  converted with `invoices_to_euro` (the fixed BGN rate and its rounding); money in a currency `invoices_to_euro`
  refuses cannot be matched (`NOT_USABLE`). Tools print a non-euro amount as `<amount> <code> (<euro> EUR)`; the P&L
  and every month sum use the euro values.
- **Voided**: a line or statement a person took out of the books (a duplicate or a wrong import, 4.3 `void`). It
  stays listed with its reason and counts nowhere: not in coverage, sums, `bankbook_statement_done` or matching.

## 3. Event types

Type base `CLUB_BASE_BOOKS` (0x1000). Version 1. Commands `EV_EPHEMERAL`, facts `EV_DURABLE`. Little-endian, no
implicit padding, pinned in the headers. Every fact copies `corr` and `mono_ms` of its command. A command whose type
row or version does not match, a fact given to a reactor, and NULL arguments produce nothing. Every command produces
at most one fact (`BANKBOOK_MAX_EMIT`, `RECON_MAX_EMIT` = 1). Rejections are facts, folded as a counter.

| id | name | kind | payload (bytes) | emitted by | consumed by |
|---|---|---|---|---|---|
| 0x1000 | `bankbook.put_account` | command | `bankbook_account_t` (72) | `booktool` | `bankbook_react` |
| 0x1001 | `bankbook.put_statement` | command | `bankbook_statement_t` (64) | `booktool` | `bankbook_react` |
| 0x1002 | `bankbook.put_line` | command | `bankbook_line_t` (72) | `booktool` | `bankbook_react` |
| 0x1003 | `bankbook.put_text` | command | `textparts_part_t` (72) | `booktool` | `bankbook_react` |
| 0x1004 | `bankbook.void` | command | `bankbook_void_t` (24) | `booktool` | `bankbook_react` |
| 0x1040 | `bankbook.account_set` | fact | `bankbook_account_t` | `bankbook_react` | `bankbook_fold` |
| 0x1041 | `bankbook.statement_set` | fact | `bankbook_statement_t` | `bankbook_react` | `bankbook_fold` |
| 0x1042 | `bankbook.line_set` | fact | `bankbook_line_t` | `bankbook_react` | `bankbook_fold` |
| 0x1043 | `bankbook.text_set` | fact | `textparts_part_t` | `bankbook_react` | `bankbook_fold` |
| 0x1044 | `bankbook.rejected` | fact | `bankbook_rejected_t` (16) | `bankbook_react` | `bankbook_fold` |
| 0x1045 | `bankbook.voided` | fact | `bankbook_void_t` | `bankbook_react` | `bankbook_fold` |
| 0x1010 | `recon.add_member` | command | `recon_member_t` (72) | `booktool` | `recon_react` |
| 0x1011 | `recon.dissolve` | command | `recon_dissolve_t` (24) | `booktool` | `recon_react` |
| 0x1012 | `recon.put_text` | command | `textparts_part_t` (72) | `booktool` | `recon_react` |
| 0x1050 | `recon.member_added` | fact | `recon_member_t` | `recon_react` | `recon_fold` |
| 0x1051 | `recon.dissolved` | fact | `recon_dissolve_t` | `recon_react` | `recon_fold` |
| 0x1052 | `recon.text_set` | fact | `textparts_part_t` | `recon_react` | `recon_fold` |
| 0x1053 | `recon.rejected` | fact | `recon_rejected_t` (16) | `recon_react` | `recon_fold` |

18 of the 40 types of the `books` budget; `fiscal` and `monthend` take 14 ([close.md](close.md)), `monthcheck` none.

## 4. `bankbook`

### 4.1 Payloads

**`bankbook_account_t`** (72): `account` u8 @0 (0 in a command that adds one; the new id in the fact), `kind` u8 @1
(`BANKBOOK_ACCOUNT_BANK` 1, `PAYMENT_INSTITUTION` 2, `ACQUIRER_WALLET` 3, `OTHER` 4), `currency` u16 @2 (ISO 4217
numeric 1..999; 978 EUR), `opened_day` i32 @4, `closed_day` i32 @8 (0 = open), `iban_len` u8 @12 (0, or 15..34),
`label_len` u8 @13 (1..20), `reserved` u16 @14, `iban` u8[34] @16 (upper-case letters and digits, zero after
`iban_len`), `label` u8[20] @50 (lower-case ASCII letters, digits and `-`, starting with a letter; zero after
`label_len`; used in file names of the package), `reserved2` u8[2] @70.

**`bankbook_statement_t`** (64): `statement` u16 @0 (0 for a new one; the new id in the fact), `account` u8 @2,
`source` u8 @3 (`BANKBOOK_SOURCE_FILE` 1 = parsed from an export, `TYPED` 2 = typed by a person, `API` 3 =
later), `from_day` i32 @4, `to_day` i32 @8, `file` u32 @12 (the `invoices` record id of the statement file to give
the accountant, 0 = none yet), `opening_cents` i64 @16, `closing_cents` i64 @24 (both in the account's currency), `n_lines` u32 @32 (lines
the statement holds after the reader's sums), `source_file` u32 @36 (the `invoices` record of the parsed source
file, for example the transaction export behind a PDF statement; 0 none or the same as `file`), `checksum` u8[16]
@40 (md5 of the parsed source file; all zero for typed), `void_reason` u8 @56 (0 in a command; the fold sets it, 4.4),
`reserved` u8[7] @57.

**`bankbook_line_t`** (72): `line` u32 @0 (0 in the command; the new id in the fact), `statement` u16 @4, `account` u8
@6, `kind` u8 @7 (`bankbook_kind_t`, the reader's guess, 4.2), `booked_day` i32 @8, `value_day` i32 @12 (0 = the
booked day; for an `AGGREGATE` line of card credits or their fees: the bar night the rows belong to, wave4 ruling 6),
`amount_cents` i64 @16 (not 0; in the account's currency), `balance_cents` i64 @24 (balance after the line, or
`BANKBOOK_NO_BALANCE` = `INT64_MIN` when the source gives none), `bank_ref` u8[16] @32, `rows` u16 @48 (source rows
in this line, 1 unless `AGGREGATE`), `flags` u8 @50 (`BANKBOOK_LINE_AGGREGATE` 1, `NAME_CUT` 2, `REFERENCE_CUT` 4),
`name_len` u8 @51 (0..140), `reference_len` u8 @52 (0..140), `party_account_len` u8 @53 (0..34), `seq` u16 @54
(1-based position in its statement), `subtype` u16 @56 (the source's own row type, for example Viva's `subTypeId`; 0
none), `void_reason` u8 @58 (0 in a command; the fold sets it in the stored record, 4.4), `reserved` u8[13] @59.

**`bank_ref`** is the bank's own id of the row: a UUID as 16 raw bytes; a decimal id as a little-endian u64 in bytes
0..7, zero after; without an id (a PDF, a daily sum), the first 16 bytes of SHA-256 of the UTF-8 text
`<label>|<booked YYYY-MM-DD>|<amount cents>|<n>` (`n` = 1 for the first line of that day and amount in the
statement, 2 for the second, ...), or for an aggregate `agg|<label>|<night YYYY-MM-DD>|<subtype>`. The reader
computes it; `clubd` only stores and compares it. Never all zero.

Texts of a line (`textparts_part_t`, owner `club_id_from_u32(line)`): field `BANKBOOK_TEXT_NAME` 1 (the other
party's name, 1..140 bytes, no control byte), `BANKBOOK_TEXT_REFERENCE` 2 (the payment reference or description,
1..140 bytes, no control byte), `BANKBOOK_TEXT_PARTY_ACCOUNT` 3 (the other party's IBAN or account number, 1..34
bytes of `A-Z0-9`, one part). Longer source texts are cut on a character boundary by the tool, with the `*_CUT` flag.

**`bankbook_void_t`** (24): `id` u32 @0 (the line or statement), `what` u8 @4 (`BANKBOOK_VOID_LINE` 1,
`BANKBOOK_VOID_STATEMENT` 2), `reason` u8 @5 (`BANKBOOK_VOID_DUPLICATE` 1, `WRONG_IMPORT` 2, `OTHER` 3), `reserved` u16
@6, `person` u32 @8, `reserved2` u32 @12, `decided_utc` i64 @16.

**`bankbook_rejected_t`** (16): `id` u32 @0 (the line, statement or account as received; the decoded owner for a text
part), `day` i32 @4 (the booked or from day as received, else 0), `command` u16 @8, `reason` u8 @10, `field` u8 @11
(a text part's field, else 0), `reserved` u32 @12.

### 4.2 Enums

`bankbook_kind_t` (tool word in brackets): 0 `unknown`, 1 `card_settlement`, 2 `fee`, 3 `transfer_in`, 4
`transfer_out`, 5 `own_transfer`, 6 `payout`, 7 `cash_deposit`, 8 `cash_withdrawal`, 9 `card_payment`, 10 `tax`,
11 `salary`, 12 `interest`, 13 `refund`, 14 `other`.

`bankbook_reject_t`:

| code | name | meaning |
|---|---|---|
| 1 | `BAD_FIELD` | a field outside its set or limit, non-zero reserved bytes, a text part that is not `textparts_part_ok` or fails its format |
| 2 | `BAD_DATE` | a day outside 10957..47481; `to_day < from_day`; a range over 400 days; a booked day outside its statement; `closed_day` before `opened_day` |
| 3 | `BAD_AMOUNT` | a line amount 0 or above 100,000,000 cents in size; a balance above 10,000,000,000 cents in size (other than `NO_BALANCE`) |
| 4 | `UNKNOWN` | no such account, statement or line; a line whose account is not its statement's |
| 5 | `NOT_ACTIVE` | a statement range or a booked day outside the account's active days |
| 6 | `CLOSED` | a statement or line in a closed month (a statement that only attaches `file` is allowed) |
| 7 | `CHANGED` | a line with a known `(account, bank_ref, AGGREGATE bit)` and other content; a statement update that changes more than `file` |
| 8 | `FIXED` | an account update that changes `kind`, `currency` or the IBAN |
| 9 | `HAS_LINES` | an account update that would leave a held line or statement outside the active days |
| 10 | `FULL` | 16 accounts, 1,024 statements or 16,384 lines |
| 11 | `TEXTS_FULL` | the pool has fewer free bytes than the line declares |
| 12 | `TEXT_ORDER` | a part for a text not declared, out of order, beyond its length, or a last part that leaves it short |
| 13 | `TEXT_DONE` | a part for a complete text that differs from it |
| 14 | `VOIDED` | a void of something already voided; a line put into a voided statement |

### 4.3 Reactor `bankbook_react`

Reads `BANKBOOK_SLICE` and `MONTHEND_SLICE`. Checks run in the order given; the first failure emits
`bankbook.rejected`.

**`put_account`**:

1. `BAD_FIELD`: `kind` not 1..4; `currency` 0 or > 999; `label_len` 0 or > 20 or a label byte outside its set or not
   starting with a letter; `iban_len` not 0 and not 15..34, or an IBAN byte outside `A-Z0-9`; bytes after the lengths
   or reserved bytes not zero.
2. `BAD_DATE`: `opened_day` out of range; `closed_day` not 0 and (out of range or < `opened_day`).
3. `account` not 0: `UNKNOWN` when not held; `FIXED` when `kind`, `currency`, `iban_len` or the IBAN differ;
   `HAS_LINES` when a held line or statement of the account lies outside the new active days; equal to the record:
   nothing.
4. `account` 0: `FULL` at 16 accounts; another account with the same label: `BAD_FIELD`.
5. `bankbook.account_set` (a new one with `account = n_accounts + 1`).

**`put_statement`**:

1. `BAD_FIELD`: `account` 0; `source` not 1..3; `void_reason` or reserved not 0.
2. `UNKNOWN`: no such account; `statement` not 0 and not held.
3. `statement` not 0 (an update): `CHANGED` when any field but `file` differs from the record; the same `file`:
   nothing; otherwise `bankbook.statement_set` (attaching or changing `file` is allowed in a closed month).
4. `BAD_DATE`: a day out of range, `to_day < from_day`, `to_day - from_day >= 400`.
5. `NOT_ACTIVE`: `from_day` or `to_day` not an active day of the account.
6. `BAD_AMOUNT`: an opening or closing balance above 10,000,000,000 cents in size.
7. A held statement with equal `account`, days, balances, `n_lines` and checksum: nothing (a retry).
8. `CLOSED`: any month from `from_day` to `to_day` is closed.
9. `FULL`: 1,024 statements.
10. `bankbook.statement_set` with `statement = n_statements + 1`.

**`put_line`**:

1. `BAD_FIELD`: `line` not 0; `kind` > 14; flags outside the three bits; `rows` 0, or > 1 without `AGGREGATE`;
   `name_len` or `reference_len` > 140; `party_account_len` > 34; `bank_ref` all zero; `seq` 0; `void_reason` or
   reserved not 0.
2. `UNKNOWN`: no such statement, or its account is not `account`. `VOIDED`: the statement is voided.
3. `BAD_DATE`: `booked_day` outside the statement's days; `value_day` not 0 and out of range, or more than 7 days
   from `booked_day`.
4. `BAD_AMOUNT`: amount 0 or above 100,000,000 cents in size; a balance other than `NO_BALANCE` above
   10,000,000,000 cents in size.
5. `NOT_ACTIVE`: `booked_day` not an active day of the account.
6. A held line with the same `account`, `bank_ref` and `AGGREGATE` bit: nothing when every field but `line`,
   `statement` and `seq` is equal (a re-import, also from an overlapping statement); otherwise `CHANGED`.
7. `CLOSED`: the month of `booked_day` is closed.
8. `FULL`: 16,384 lines. `TEXTS_FULL`: free pool bytes < `name_len + reference_len + party_account_len`.
9. `bankbook.line_set` with `line = n_lines + 1`, the rest as received.

**`put_text`** (one part): `BAD_FIELD` (not `textparts_part_ok`; field not 1..3; the owner does not decode to a held
line id; field 3 not one part or a byte outside `A-Z0-9`; a control byte); `UNKNOWN`; then as `invoices.put_text`
for text-slice fields (`invoices.md` 4.1 step 4): `TEXT_ORDER` when the line declared length 0 for the field; a
complete text: nothing for a part equal to the same part of it (`textparts_make`), else `TEXT_DONE`; `TEXT_ORDER` when
`textparts_apply` on a copy refuses or a last part leaves the text short; else `bankbook.text_set`. Part 0 of an
incomplete text restarts it (wave 2 ruling 34).

**`void`**: `BAD_FIELD` (`what` not 1..2, `reason` not 1..3, `person` 0, `decided_utc <= 0`, reserved); `UNKNOWN`;
`VOIDED`; `CLOSED` (the line's booked month, or any month of the statement's days, is closed); else
`bankbook.voided`. `bankbook` cannot see matches (`recon` depends on it); `booktool` refuses to void a line that a
live match holds (7.11), and `recon` refuses new members for a voided line (6.1).

### 4.4 Fold `bankbook_fold`

- `account_set`: write record `account - 1`; a new id equal to `n_accounts + 1` raises `n_accounts`; another id
  above it counts `n_rejected`.
- `statement_set`: a new id `n_statements + 1` appends; an held id replaces the record (only `file` can differ);
  else `n_rejected`.
- `line_set`: `line == n_lines + 1` appends the payload and declares its three texts (`declared` = the lengths, at
  pool offset `pool_used`, which grows by their sum); `line <= n_lines`: nothing; else `n_rejected`.
- `text_set`: apply the part to the declared text with `textparts_apply` (capacity = declared length); a refused part
  counts `n_refused`.
- `voided`: set `void_reason` of the stored line, or of the statement and every held line of it (a line already
  voided keeps its reason).
- `rejected`: `n_rejected` + 1 (saturating).

Every state fact applied twice equals once; a replay of the facts into a zero slice gives the same bytes.

### 4.5 Slice `BANKBOOK_SLICE` (`CLUB_SLICE_BOOKS + 0` = 56), 3,736,736 bytes

| part | capacity | bytes | full |
|---|---|---|---|
| `accounts[16]` of `bankbook_account_t` (72) | 16 accounts | 1,152 | `FULL` |
| `statements[1024]` of `bankbook_statement_t` (64) | 1,024 statements | 65,536 | `FULL` |
| `lines[16384]` of `bankbook_line_rec_t` (96: the 72-byte line and `refs[3]` of `bankbook_text_ref_t` (8): `at` u32, `declared` u8, `received` u8, `next_part` u8, `n_parts` u8) | 16,384 lines (`BANKBOOK_LINES_CAP`) | 1,572,864 | `FULL` |
| `pool[2097152]` | 2 MiB of text | 2,097,152 | `TEXTS_FULL` |
| `n_accounts`, `n_statements`, `n_lines`, `pool_used`, `n_rejected`, `n_refused`, `reserved[2]` (u32) | - | 32 | - |

Assumptions: about 200 lines a month (an acquirer wallet about 110 after the nightly sums, two banks about 50 each),
plus a one-off backfill of the history since the accounts opened (about 20 months, roughly 3,000 lines): 16,384
lines last about 5.5 years; a text averages about 105 bytes (name 40, reference 50, account 22 on most lines), so the
pool holds about 20,000 lines; statements: about 3 a month. Above the 256 KiB guidance: the line
table must last years (wave 2 ruling 14 allows 8 MiB; T20B removed the per-fold copies). The tools warn from 90 %
(7.1). Raising a capacity later is a code change and a replay.

### 4.6 Selectors

| function | returns | bad input |
|---|---|---|
| `bankbook_account(slice, account)` | the record or NULL | NULL |
| `bankbook_accounts(slice, out, cap)` | records in id order | 0 |
| `bankbook_account_by_label(slice, label)` | the id or 0 | 0 |
| `bankbook_active(slice, account, from_day, to_day)` | the account is active on some day of the range | false |
| `bankbook_statement(slice, statement)` | the record or NULL | NULL |
| `bankbook_statements_of(slice, account, from_day, to_day, out, cap)` | ids of statements of the account overlapping the range, ascending by (`from_day`, id) | 0 |
| `bankbook_statement_done(slice, statement, lines, sum)` | true when the statement is not voided and the held, not voided lines of its account booked in its days number `n_lines` and sum to `closing - opening`; `*lines`, `*sum` (not NULL) get the counts | false |
| `bankbook_coverage(slice, account, month_day, out)` | fills `bankbook_coverage_t` (below); true when the account is active in the month | false |
| `bankbook_line(slice, line)` | the 72-byte stored line (with `void_reason`) or NULL | NULL |
| `bankbook_line_euro(slice, line, euro)` | the line's amount in euro cents (`invoices_to_euro` with the account's currency) | false (also for a currency it refuses) |
| `bankbook_line_by_ref(slice, account, bank_ref, aggregate)` | the id or 0 | 0 |
| `bankbook_lines_between(slice, account, from_day, to_day, skip, out, cap, matched)` | line ids of the account (0 = all accounts) booked in the range, ordered by (`booked_day`, `account`, `statement`, `seq`, id), after skipping `skip`; `*matched` = all in range | 0 |
| `bankbook_text(slice, line, field)` | the text when complete, else empty | empty |
| `bankbook_kind_name(kind)`, `bankbook_kind_from_name(name, out)` | the words of 4.2; `_from_name` returns `bool` and writes the value (kind 0 is a word) | empty / false |
| `bankbook_ref_from_text(text, out)` | 36-character UUID or 32 hex digits (either case) → 16 raw bytes; 1..19 decimal digits without a leading zero → u64 LE in bytes 0..7 | false |
| `bankbook_ref_to_text(ref, out, cap)` | the UUID form, or the decimal form when bytes 8..15 are zero | 0 when `cap` is short |
| `bankbook_space(slice, out)` | used and free counts of each table and the pool | false |

`bankbook_coverage_t` (48): `needed_from` i32 @0, `needed_to` i32 @4 (the month's days intersected with the active
days; 0 when not active), `covered_days` u32 @8 (days of that range inside some statement), `first_gap_day` i32 @12
(first needed day in no statement, 0 none), `balance_break_day` i32 @16 (the `from_day` of the first statement in the
range whose opening differs from the closing of the statement that ends the day before, 0 none),
`incomplete_statement` u16 @20 (the first statement in the range for which `bankbook_statement_done` is false, 0
none), `no_file_statement` u16 @22 (the first without `file`, 0 none), `closing_cents` i64 @24 (closing balance of
the statement that covers `needed_to`, else 0; account currency), `ok` u8 @32 (all of gaps, breaks, incomplete and
files clean), `closed_not_zero` u8 @33 (the account closed in this month and `closing_cents` is not 0), `reserved`
u8[14] @34. Voided statements cover nothing. The coverage of a month with no active day is `ok` with `needed_from` 0.

### 4.7 Wiring (`bankbook_module`)

Fold `bankbook_fold` on `BANKBOOK_SLICE`, `in` = the six facts. Reactor `bankbook_react`: `in` = the five commands,
`reads` = {`BANKBOOK_SLICE`, `MONTHEND_SLICE`} (`monthend` is registered before or with `bankbook`, wave4.md 16),
`emits` = the six facts, `max_emit` 1, rank `CLUB_RANK_DOMAIN`.

## 5. `recon` payloads and enums

**`recon_member_t`** (72), command and fact alike:

| off | field | rule |
|---|---|---|
| 0 | `match` u32 | 0 opens a new match with this member (the fact carries the new id); else an existing match |
| 4 | `kind` u8 | `RECON_LINE` 1, `RECON_CASH` 2, `RECON_INVOICE` 3, `RECON_REQUEST` 4, `RECON_REASON` 5 |
| 5 | `reason` u8 | `RECON_REASON` only: `FEE` 1, `CARD_INCOME` 2, `SALARY` 3, `CONTRIBUTIONS` 4 (social and health contributions, income tax withheld), `OWNER` 5, `OWN_TRANSFER` 6, `REFUND` 7, `UNDOCUMENTED` 8, `OTHER` 9, `VAT` 10 (VAT paid to or refunded by the tax office), `OTHER_TAX` 11 (local and other taxes), `COUNT_DIFFERENCE` 12 (a cash correction after a count: the count is its document); else 0 |
| 6 | `undocumented` u8 | `UNDOCUMENTED` only: `SHIFT_PAY` 1 (pay for a shift without a payroll document), `PURCHASE` 2, `OTHER` 3; else 0 |
| 7 | `note_len` u8 | the match's note that follows as text field 1: 1..160 for `OTHER`; 0..160 for `OWNER`, `OWN_TRANSFER`, `REFUND`, `UNDOCUMENTED`; else 0 |
| 8 | `ref` u32 | the line, cash entry, invoice or request id; 0 for a reason |
| 12 | `person` u32 | who decided (the caller); not 0 |
| 16 | `night` i32 | `CARD_INCOME` and `SHIFT_PAY`: the night (required); `SALARY`: optional; else 0 |
| 20 | `payee` u32 | `SHIFT_PAY`: the person paid (required); `SALARY`: optional; else 0 |
| 24 | `amount_cents` i64 | the signed allocation (5.1), in **euro cents** (for money in another currency, the euro value of the part allocated) |
| 32 | `decided_utc` i64 | > 0 |
| 40 | `reserved` u8[32] | zero |

**`recon_dissolve_t`** (24): `match` u32 @0, `person` u32 @4, `decided_utc` i64 @8, `reason_len` u8 @16 (1..160, the
reason follows as text field 2), `reserved` u8[7] @17.

**`recon_rejected_t`** (16): `match` u32 @0 (as received), `ref` u32 @4 (as received), `command` u16 @8, `reason` u8
@10, `kind` u8 @11 (the member kind, or the text field for a part), `reserved` u32 @12.

Texts (`textparts_part_t`, owner `club_id_from_u32(match)`): `RECON_TEXT_NOTE` 1 (the match's note, at most one per
match), `RECON_TEXT_DISSOLVE` 2 (why it was dissolved).

### 5.1 Signs and bounds

| member | allocation sign | bound (sum over live matches, this one included) | usable when |
|---|---|---|---|
| line | the line's sign | \|allocated\| <= \|euro value of the amount\| (`bankbook_line_euro`) | held, not voided, its currency convertible |
| cash entry | `+` for `LEDGER_IN`, `−` for `LEDGER_OUT` | \|allocated\| <= amount | held and not `LEDGER_FLAG_VOIDED` |
| invoice | `+` (invoice, debit note), `−` (credit note) | \|allocated\| <= \|`invoices_gross_cents`\| | effective state `read`, kind not proforma, `invoices_gross_cents` not 0 |
| request | 0 when `invoices_of_request` is not empty, else `+` | allocated <= the request's amount | `payreq_status` is requested or paid |
| reason `FEE`, `SALARY`, `CONTRIBUTIONS`, `OTHER_TAX`, `UNDOCUMENTED` | `+` | none | - |
| reason `CARD_INCOME` | `−` | none | - |
| reason `OWNER`, `OWN_TRANSFER`, `REFUND`, `OTHER`, `VAT`, `COUNT_DIFFERENCE` | either | none | `COUNT_DIFFERENCE`: only in a match whose money is cash entries of kind `LEDGER_KIND_CORRECTION` |

Only a request member may have amount 0.

`recon_reject_t`: 1 `BAD_FIELD`, 2 `UNKNOWN`, 3 `DISSOLVED`, 4 `MATCH_FULL` (32 members), 5 `TWICE`, 6 `NOT_USABLE`,
7 `SIGN`, 8 `OVER`, 9 `CLOSED`, 10 `FULL` (16,384 matches, 40,960 members, or a subject held by 255 live matches), 11 `TEXTS_FULL`, 12 `TEXT_ORDER`, 13
`TEXT_DONE`, 14 `NO_MONEY` (a new match whose first member is not money), 15 `SPAN` (money of a month other than the
match's month or the month after it).

**Month of a match**: the month of its first money member (`month_day`). A match may hold money of that month and of
the next one only (money in transit across a month end); reason allocations and the match belong to its month. A
match holding money of a closed month is refused changes (`CLOSED`).

**In transit.** An own transfer, payout or cash deposit whose other side is not booked yet (it is in next month's
statement) is matched alone with reason `OWN_TRANSFER`; when the other side arrives it gets its own match with
`OWN_TRANSFER`. `recon_transit(recon, bankbook, ledger, month_day, out)` lists, for the package and the P&L, the
month's `OWN_TRANSFER` money whose counterpart is not matched yet.

## 6. `recon`

### 6.1 Reactor `recon_react`

Reads `RECON_SLICE`, `BANKBOOK_SLICE`, `LEDGER_SLICE`, `INVOICES_SLICE`, `PAYREQ_SLICE`, `MONTHEND_SLICE` (all
registered before `recon`, wave4.md 16). Checks
in this order.

**`add_member`**:

1. `BAD_FIELD`: `kind` not 1..5; `reason`, `undocumented`, `note_len`, `night`, `payee` against the table of 5;
   `ref` 0 for kinds 1..4 or not 0 for a reason; `person` 0; `decided_utc <= 0`; amount 0 for a kind other than
   request; reserved not 0; `note_len > 0` while the match already declared a note; reason not 1..12.
2. `NO_MONEY`: `match` 0 and the kind is not line or cash.
3. `UNKNOWN`: `match` not 0 and not held; the line, entry, invoice or request does not exist.
4. `DISSOLVED`: the match is dissolved.
5. `MATCH_FULL`: the match holds 32 members.
6. `TWICE`: the match holds a member of the same kind and `ref` (a reason: the same reason, `night` and `payee`).
7. `NOT_USABLE`, 8. `SIGN`, 9. `OVER`: by the table of 5.1 (a voided line, a line whose currency
   `invoices_to_euro` refuses: `NOT_USABLE`).
10. `SPAN`: money whose month is neither the match's month nor the next.
11. `CLOSED`: the member is money and its month (line: `booked_day`; cash entry: its night's start day) is closed;
    or the match holds money of a closed month.
12. `FULL`; `TEXTS_FULL` (pool < `note_len`).
13. `recon.member_added` (with `match = n_matches + 1` when it was 0).

**`dissolve`**: `BAD_FIELD` (`person` 0, `decided_utc <= 0`, `reason_len` 0 or > 160, reserved); `UNKNOWN`;
`DISSOLVED`; `CLOSED` (a money member of a closed month); `TEXTS_FULL`; else `recon.dissolved`.

**`put_text`**: as `bankbook` (4.3) with fields 1 and 2 of a held match: field 1 needs a declared note, field 2 a
dissolved match.

### 6.2 Fold `recon_fold`

- `member_added`: when `match == n_matches + 1`, append a match record (`month_day` = the money member's month,
  `opened_by` = `person`); when `match <= n_matches`, use it; else `n_rejected`. Append the member record (index
  `n_members`), link it after the match's `last`, add `amount_cents` to the match's `sum_cents` and to the
  allocation slot of its subject (`line_allocated[ref - 1]`, `cash_allocated`, `invoice_allocated`,
  `request_allocated`; a reason has none); declare the note when `note_len > 0`. Recompute `BALANCED`
  (`sum_cents == 0`); when it changes, move the match in and out of its month's `unbalanced` count (the month row is
  created in ascending order when missing) and add or subtract 1 in the `*_unbalanced` counter of every subject the
  match holds (so `recon_line_matched` is O(1)).
- `dissolved`: set `DISSOLVED` and `dissolved_by`; subtract every member's allocation; when it was not balanced,
  decrement its month's `unbalanced` and its subjects' `*_unbalanced` counters; declare the dissolve reason.
- `text_set`: apply the part; a refused part counts `n_refused`. `rejected`: `n_rejected` + 1.

Idempotent per fact id order (a `member_added` whose match id is above `n_matches + 1` is refused; one that would make
`n_members` pass its capacity is refused); replay into a zero slice gives the same bytes.

### 6.3 Slice `RECON_SLICE` (`CLUB_SLICE_BOOKS + 1` = 57), 3,245,984 bytes

| part | capacity | bytes |
|---|---|---|
| `matches[16384]` of `recon_match_t` (32): `month_day` i32, `n_members` u16, `flags` u16 (`DISSOLVED` 1, `BALANCED` 2), `sum_cents` i64, `first` u32, `last` u32, `opened_by` u32, `dissolved_by` u32 | 16,384 matches | 524,288 |
| `members[40960]` of `recon_member_rec_t` (40): `match` u32, `next` u32 (index + 1, 0 = last), `ref` u32, `night` i32, `payee` u32, `decided_by` u32, `amount_cents` i64, `kind` u8, `reason` u8, `undocumented` u8, `flags` u8, `reserved` u32 | 40,960 members | 1,638,400 |
| `line_allocated[BANKBOOK_LINES_CAP]`, `cash_allocated[LEDGER_ENTRIES_CAP]`, `invoice_allocated[INVOICES_CAP]`, `request_allocated[PAYREQ_CAP]` (i64, euro cents) | one per subject | 262,144 |
| `line_unbalanced`, `cash_unbalanced`, `invoice_unbalanced`, `request_unbalanced` (u8 each, same lengths): live unbalanced matches holding the subject | one per subject | 32,768 |
| `months[240]` of `recon_month_t` (8): `month_day` i32, `unbalanced` u32; ascending | 20 years | 1,920 |
| `refs[16384][2]` of `bankbook_text_ref_t` (8) | note and dissolve reason per match | 262,144 |
| `pool[524288]` | text | 524,288 |
| `n_matches`, `n_members`, `pool_used`, `n_rejected`, `n_refused`, `n_months`, `reserved[2]` (u32) | - | 32 |

Assumptions: about 600 members a month (200 lines, 100 cash entries taken out, 300 explanations) in about 250 matches,
plus the backfill (about 3,000 lines, 9,000 members): 40,960 members last about 4.4 years after it and 16,384 matches
about 4.5 years. A subject is held by at most 255 live matches (`FULL` beyond). Notes are rare (reasons `other` and some `undocumented`).

### 6.4 Selectors

| function | returns | bad input |
|---|---|---|
| `recon_match(slice, match)` | the record or NULL | NULL |
| `recon_members(slice, match, out, cap)` | its member records in order | 0 |
| `recon_line_allocated(slice, line)`, `recon_cash_allocated`, `recon_invoice_allocated`, `recon_request_allocated` | the live allocation sum | 0 |
| `recon_line_matched(recon, bankbook, line)` | allocated equals the line's euro value and `line_unbalanced` is 0 (O(1)); a voided line counts as matched | false |
| `recon_cash_matched(recon, ledger, entry)` | the same for a cash entry; a voided entry counts as matched | false |
| `recon_transit(recon, bankbook, ledger, month_day, out)` | `recon_transit_t`: count and euro sum of the month's money matched `OWN_TRANSFER` alone whose counterpart is not matched yet | false |
| `recon_matches_of(slice, kind, ref, out, cap)` | live match ids that hold this subject, ascending | 0 |
| `recon_month_unbalanced(slice, month_day)` | live unbalanced matches whose month is this one | 0 |
| `recon_month_open_money(recon, bankbook, ledger, month_day, out)` | fills `recon_open_t`: count and absolute sum of unmatched lines booked in the month and of unmatched cash entries taken out with a night in the month | false |
| `recon_reason_sum(recon, month_day, reason, undocumented, sum)` | the euro sum of reason allocations of live balanced matches whose month is `month_day` (for the P&L); `undocumented` 0 = all classes | false |
| `recon_text(slice, match, field)` | the text when complete | empty |
| `recon_reason_name`, `recon_undocumented_name`, `recon_kind_name` and their `_from_name(name, out)` | the tool words (7.1); `_from_name` returns `bool` | empty / false |

### 6.5 Wiring (`recon_module`)

Fold `recon_fold` on `RECON_SLICE`. Reactor `recon_react`: `in` = the three commands, `reads` = the six slices of
6.1, `emits` = the four facts, `max_emit` 1, rank `CLUB_RANK_DOMAIN`.

## 7. `booktool` (family `books`)

### 7.1 Common rules

- Toolset name `books`. Context `booktool_ctx_t`: the env, an `invoices_requests_t` bound like `banktool`'s, and the
  working memory of one call. Slices read at call time through `club_slice`: `BANKBOOK_SLICE`, `RECON_SLICE`,
  `MONTHEND_SLICE`, `LEDGER_SLICE`, `LEDGER_TEXTS_SLICE`, `INVOICES_SLICE`, `INVOICES_TEXTS_SLICE`, `PAYREQ_SLICE`,
  `CARDPAY_SLICE`, `SALES_SLICE`, `CLUB_SLICE_PEOPLE`. A missing `BANKBOOK_SLICE`: `the bank books are not
  available.` (`is_error` true). Another missing slice leaves out what it gives (until `recon` is registered, line
  states read `match state not available`; suggest, apply_suggestions, match and unmatch answer `matching is not
  available yet.`, `is_error` true), so the submit and list actions ship before `recon` (wave4.md 16, first round).
- Tool table, in this order (the index is `CLUB_CALLED.tool`; wave4.md 11): 0 `list_bank_accounts` (7.2), 1
  `set_bank_account` (7.3), 2 `submit_bank_statement` (7.4), 3 `submit_bank_lines` (7.5), 4 `list_bank_lines` (7.6),
  5 `suggest_matches` (7.8), 6 `apply_certain_matches` (7.9), 7 `match_money` (7.7), 8 `dissolve_match` (7.10), 9
  `void_bank_entry` (7.11). Each schema below is the exact `input_schema` text once every line break and the spaces after it are removed.
- Text rules of wave 2 section 8 and wave 3 (`bank.md` 9.1): days `YYYY-MM-DD`, local times `YYYY-MM-DD HH:MM`, people
  by name (`nobody` for 0), a month as `YYYY-MM`, every line ends with a newline. A counted noun is singular when the
  count is 1 (`1 bank line`, `2 bank lines`). Output budget 24,000 bytes: stop at
  a record boundary and end with `<k> more not shown; call again with offset <n>.`
- **Money** (written M below): two decimals, `-` for negative, no `+`, no thousands separator, then the code:
  `-245.80 EUR`. An amount in another currency adds its euro value (`invoices_to_euro`): `-480.75 BGN (-245.80 EUR)`;
  a currency `invoices_to_euro` refuses prints `(no euro value)` instead. Sums over lines are euro and print as
  `<x> EUR`. Allocations, open amounts and `amounts` are euro.
- Refusals: `is_error` true, the text starts `Refused: `, and nothing was recorded. A refusal ends `; nothing
  changed.`, or `. Nothing changed.` when its own words already hold a `;`. A submit that is not `CLUB_SUBMIT_OK`:
  `is_error` true, `Not <done>: the change could not be recorded.` with `<done>` the tool's verb (`added`, `changed`,
  `recorded`, `matched`, `dissolved`, `voided`).
- Words: line kinds of 4.2; account kinds `bank`, `payment_institution`, `acquirer_wallet`, `other` (printed `bank`,
  `payment institution`, `acquirer wallet`, `other`); reasons `fee`, `card_income`, `salary`, `contributions`,
  `owner`, `own_transfer`, `refund`, `undocumented`, `other`, `vat`, `other_tax`, `count_difference`; undocumented
  classes `shift_pay`, `purchase`, `other`; void reasons `duplicate`, `wrong_import`, `other`.
- **Family schema rule** (families.md 3.3.2): a property name used by two actions of the family has one identical
  sub-schema, description included. Hence `entered` (submit_statement: `file` or `typed`), `source` (lines and
  suggest: `bank` or `cash`), `reason` (match: the reason words), `why` (unmatch: free text) and `void_reason`
  (void). Shared properties:

  | property | actions | sub-schema |
  |---|---|---|
  | `month` | accounts, lines, suggest, apply_suggestions | `{"type":"string","minLength":7,"maxLength":7,"description":"A month as YYYY-MM. Default: the last three months (accounts), the previous month (lines, suggest); required by apply_suggestions."}` |
  | `account` | set_account, submit_statement, submit_lines, lines, suggest, apply_suggestions | `{"type":"string","minLength":1,"maxLength":20,"description":"An account's label or id, as accounts shows them."}` |
  | `statement_id` | submit_statement, submit_lines, void | `{"type":"integer","minimum":1,"maximum":1024,"description":"A statement id, as submit_statement and accounts show it."}` |
  | `from_date` | submit_statement, lines | `{"type":"string","minLength":10,"maxLength":10,"description":"YYYY-MM-DD: the first day of the statement, or of the range listed."}` |
  | `to_date` | submit_statement, lines | `{"type":"string","minLength":10,"maxLength":10,"description":"YYYY-MM-DD: the last day of the statement, or of the range listed (at most 62 days)."}` |
  | `source` | lines, suggest | `{"type":"string","enum":["bank","cash"],"description":"bank lines (default) or cash ledger entries."}` |
  | `offset` | lines, suggest | `{"type":"integer","minimum":0,"maximum":16384,"description":"Lines or items to skip; the last line of a cut answer gives it."}` |

  Every other property is used by one action only. `action` is never a member property (it is the family's).
- Argument errors (one line, `is_error` true, nothing submitted), in this order: `arguments: give a JSON object.`;
  `unknown argument: <name>.` (cut to 64 bytes on a character boundary); then each argument in schema order; then the
  combination rules in the order each tool's steps give them:

  | case | text |
  |---|---|
  | a day | `<arg>: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.` |
  | `month` | `month: give a month as YYYY-MM.` |
  | `month` with `from_date` or `to_date` | `month: give either month or from_date and to_date.` |
  | one of `from_date`, `to_date` alone | `to_date: required with from_date.` / `from_date: required with to_date.` |
  | `to_date` before `from_date` | `to_date: must not be before from_date.` |
  | a range too long | `to_date: give at most <62\|400> days from from_date.` (lines 62, submit_statement 400) |
  | `account` | `account: give an account label or id from accounts.` |
  | a line amount | `<arg>: give an amount with at most two decimals, not 0, at most 1000000 in size.` |
  | a balance | `<arg>: give an amount with at most two decimals, at most 100000000 in size.` |
  | `label` | `label: give 1 to 20 lower-case letters, digits or '-', starting with a letter.` |
  | account `kind` | `kind: give bank, payment_institution, acquirer_wallet or other.` |
  | `currency` | `currency: give one of EUR, BGN, USD, GBP, CHF, RON, PLN, CZK, HUF, SEK, DKK, NOK, TRY.` |
  | `iban` | `iban: give 15 to 34 letters and digits; spaces are removed.` |
  | `md5` | `md5: give 32 hex digits.` |
  | `file_id`, `source_file_id` | `<arg>: give a whole number from 1 to 8192.` / `<arg>: no file <n>.` |
  | `statement_id` | `statement_id: give a whole number from 1 to 1024.` / `statement_id: no statement <n>.` |
  | `line_count` | `line_count: give a whole number from 0 to 8192.` |
  | `entered` | `entered: give file or typed.` |
  | `lines` | `lines: give 1 to 50 lines.` then `lines[<i>].<field>: ...` (`i` from 0) with the texts of this table |
  | `bank_ref` | `lines[<i>].bank_ref: give a UUID, 32 hex digits or a decimal id of up to 19 digits.` |
  | line `kind` | `lines[<i>].kind: give one of unknown, card_settlement, fee, transfer_in, transfer_out, own_transfer, payout, cash_deposit, cash_withdrawal, card_payment, tax, salary, interest, refund or other.` |
  | `seq`, `subtype`, `rows` | `lines[<i>].<field>: give a whole number from <1\|0\|1> to 65535.` |
  | `value_date` | `lines[<i>].value_date: give a day at most 7 days from booked_date.` |
  | `night` | `lines[<i>].night: required when rows is above 1.` / `lines[<i>].night: give either value_date or night.` |
  | `name`, `reference` | `lines[<i>].<field>: give text without control characters.` |
  | `party_account` | `lines[<i>].party_account: give 1 to 34 letters and digits; spaces are removed.` |
  | `offset` | `offset: give a whole number from 0 to 16384.` |
  | `status` | `status: give unmatched, matched or all.` |
  | `source` | `source: give bank or cash.` |
  | id arrays | `<arg>: give at most <16\|4> different ids.` |
  | an id that is not held | `line_ids: no line <n>.`, `cash_ids: no cash entry <n>.`, `invoice_ids: no invoice <n>.`, `request_ids: no request <n>.`, `line_id: no line <n>.` |
  | `line_id` | `line_id: give a whole number from 1 to 16384.` |
  | `amounts` | `amounts: give euro above 0 with at most two decimals, at most 1000000, for keys line:<id>, cash:<id>, invoice:<id>, request:<id> or reason.` / `amounts: <key> is not an item of this match.` |
  | `reason` | `reason: give fee, card_income, salary, contributions, owner, own_transfer, refund, undocumented, other, vat, other_tax or count_difference.` |
  | `class` | `class: give shift_pay, purchase or other.` |
  | `payee` | `payee: give a person id or email from people.` |
  | a boolean | `<arg>: give true or false.` |
  | `void_reason` | `void_reason: give duplicate, wrong_import or other.` |
  | `why` | `why: give 1 to 160 bytes of text without line breaks.` |
  | `match_id` | `match_id: give a whole number from 1 to 16384.` / `match_id: no match <n>.` |
  | a note | `note: give 1 to 160 bytes of text without line breaks.` |
  | missing | `<arg>: required.` |

- **Reason words.** A rejection fact is printed with these words (`<words>`), with the id and day taken from the
  rejection and the command; a tool may print a more precise refusal where its section says so:

  | `bankbook` reason | words |
  |---|---|
  | `BAD_FIELD` | `the <account\|statement\|line\|text> is not valid (a field outside its limits)` |
  | `BAD_DATE` | `a date is outside its limits (the days of the statement, at most 400 days, value_date within 7 days)` |
  | `BAD_AMOUNT` | `an amount is 0 or too large` |
  | `UNKNOWN` | `the account, statement or line is not known` |
  | `NOT_ACTIVE` | `<label> was not active on <date>` |
  | `CLOSED` | `<YYYY-MM> is closed; reopen it first` |
  | `CHANGED` | `a line with this bank_ref is held with other content` (a line) / `statement <id> differs; only file_id can be set` (a statement) |
  | `FIXED` | `kind, currency and IBAN cannot change; add a new account instead` |
  | `HAS_LINES` | `account <id> has lines or statements outside those days (first <date>)` |
  | `FULL` | `the list of accounts is full (16)` / `the list of statements is full (1024)` / `the list of bank lines is full (16384)` |
  | `TEXTS_FULL` | `the text store of the bank books is full` |
  | `TEXT_ORDER` | `a text part came out of order` |
  | `TEXT_DONE` | `the text is already complete with other content` |
  | `VOIDED` | `<line\|statement> <id> is already voided` / `statement <id> is voided` (a line put into it) |

  | `recon` reason | words |
  |---|---|
  | `BAD_FIELD` | `the match is not valid (a field outside its limits)` |
  | `UNKNOWN` | `match <m> or <item> is not known` |
  | `DISSOLVED` | `match <m> is dissolved` |
  | `MATCH_FULL` | `match <m> already holds 32 items` |
  | `TWICE` | `<item> is already in match <m>` |
  | `NOT_USABLE` | `<item> cannot take money (voided, not read, a proforma, no euro amount, or a cancelled request)` |
  | `SIGN` | `<item> has the wrong sign for this match` |
  | `OVER` | `<item> has only <x> EUR open` |
  | `CLOSED` | `<YYYY-MM> is closed; reopen it first` |
  | `FULL` | `the matches are full (16384 matches, 40960 items, or 255 matches on one item)` |
  | `TEXTS_FULL` | `the text store of the matches is full` |
  | `TEXT_ORDER`, `TEXT_DONE` | as for `bankbook` |
  | `NO_MONEY` | `a match starts with a bank line or a cash entry` |
  | `SPAN` | `<item> is of <YYYY-MM>, not of the match's month <YYYY-MM> or the next` |

  `<item>` is `line <id>`, `cash entry <id>`, `invoice <id>`, `request <id>` or `reason <word>`. A reason code the
  tables do not hold (a newer reactor) prints `the change is not valid (reason <code>)`.
- **Line L** (lines, suggest, match, unmatch, void): `Line <id> | <date> | <account label> | <M> | <kind> | <name> |
  <reference> | <party account> | <state>[ | sum of <rows> rows[ | night <date>]]` where `<M>` is the line's amount in
  its account's currency, state is `unmatched`, `matched (match <m>[, <n>])`, `partly matched <a> of <b> EUR (match
  <m>)`, `in unbalanced match <m>`, `in transit (match <m>)`, `voided (<void reason>)` or `match state not
  available`; the last part is added for an aggregate line; an empty text is left out with its bar.
- **Cash line C**: `Cash <id> | night <date> | <in|out> <amount> EUR | <category> | <counterparty> | <state>`
  (amount without sign; category and counterparty as `ledgertool` prints them; state as in L, `voided` for a voided
  entry).
- **Invoice line I**: `Invoice <id> | <supplier> | <number> | <gross> | now <open> EUR open`, gross as the invoice
  prints it (`invtool`), open = its euro gross minus its live allocation.

### 7.2 `list_bank_accounts` (action `accounts`)

Title `List bank accounts`. Flags `MCP_TOOL_READ_ONLY`. Description (exact):

> Lists the venue's bank and payment accounts with the days each opened and closed, and for each of the last three
> months (or the month given) whether its statements cover every active day, chain their balances, hold all their
> lines and have their file for the accountant. Shows the closing balance of the last statement. Reads only.

Schema:

```json
{"type":"object","properties":{
 "month":{"type":"string","minLength":7,"maxLength":7,"description":"A month as YYYY-MM. Default: the last three months (accounts), the previous month (lines, suggest); required by apply_suggestions."}},
 "additionalProperties":false}
```

Steps: the months are `month`, or the current month and the two before it (today's local day). Accounts in id order,
each with `bankbook_coverage` per month.

Output: `Accounts: <n>.` (and nothing more when 0), then per account `Account <id> <label> | <kind words> |
<currency code> | IBAN <iban> | opened <date>[ | closed <date>] | <last balance <M> on <date>|no statement yet>`
(`| IBAN ...` left out when there is none; the last balance is the closing of the statement with the latest
`to_day`, voided ones skipped) and per month `  <YYYY-MM>: <state>` where state is `covered`, `not active`, or the
first problem: `no statement from <date>`, `balance does not chain at <date>`, `statement <s> incomplete (<k> of <n>
lines, <sum> of <expected> EUR)`, `statement <s> has no file`, `closed with <M>, not 0.00`. Then, for each part of
`bankbook_space` at 90 % or more: `Warning: the <accounts|statements|lines|text store> of the bank books are <p> %
full (<used> of <cap>).` A bad `month` is an argument error; a missing slice the text of 7.1.

Example (invented), `{}` on 2026-12-18:

```
Accounts: 2.
Account 1 pay-old | payment institution | EUR | IBAN LT123500010001234567 | opened 2025-03-01 | closed 2026-12-15 | last balance 0.00 EUR on 2026-12-15
  2026-10: covered
  2026-11: covered
  2026-12: covered
Account 2 wallet-eur | acquirer wallet | EUR | IBAN BG18XMPL91550123456789 | opened 2025-06-01 | last balance 3120.55 EUR on 2026-11-30
  2026-10: covered
  2026-11: statement 14 has no file
  2026-12: no statement from 2026-12-01
```

### 7.3 `set_bank_account` (action `set_account`)

Title `Add or change a bank account`. Flags 0. Description (exact):

> Adds a bank or payment account the venue holds or held, or changes one: give label (short, used in file names),
> kind (bank, payment_institution, acquirer_wallet or other), currency, iban and opened_date to add; give account and
> any of label, opened_date and closed_date to change. Set closed_date when the account is closed: its last
> statement must end that day with a balance of 0.00. Kind, currency and IBAN cannot change; an account opened again
> is added as a new one. The change is immediate and lives only in this system.

Schema:

```json
{"type":"object","properties":{
 "account":{"type":"string","minLength":1,"maxLength":20,"description":"An account's label or id, as accounts shows them."},
 "label":{"type":"string","minLength":1,"maxLength":20,"description":"1 to 20 lower-case letters, digits or '-', starting with a letter; used in file names of the package."},
 "kind":{"type":"string","enum":["bank","payment_institution","acquirer_wallet","other"],"description":"What the account is; only when adding."},
 "currency":{"type":"string","enum":["EUR","BGN","USD","GBP","CHF","RON","PLN","CZK","HUF","SEK","DKK","NOK","TRY"],"description":"The account's currency; only when adding."},
 "iban":{"type":"string","maxLength":42,"description":"The account's IBAN, spaces allowed; only when adding, and only when it has one."},
 "opened_date":{"type":"string","minLength":10,"maxLength":10,"description":"YYYY-MM-DD: the first day the account was active; required when adding."},
 "closed_date":{"type":"string","maxLength":10,"description":"YYYY-MM-DD: the last day the account was active; \"\" when it is still open."}},
 "additionalProperties":false}
```

Steps:

1. Arguments (7.1). `iban`: spaces removed, letters upper-cased, then 15..34 of `A-Z0-9`. `closed_date` `""` means 0.
2. Without `account` (add): `label`, `kind`, `currency` and `opened_date` are required (`<arg>: required.`); `iban`
   and `closed_date` are optional. With `account` (change): the account must be held (`account: give an account
   label or id from accounts.`); at least one of `label`, `opened_date`, `closed_date` is required (`account: give
   label, opened_date or closed_date to change.`); `kind`, `currency` and `iban` may be given only equal to the held
   values, else the refusal `FIXED` below, before submitting.
3. Before submitting: another account with the label (`bankbook_account_by_label`; the reactor checks it only when
   adding): `Refused: <label> is already used by account <id>; nothing changed.`
4. Submit `bankbook.put_account`: for an add `account` 0 and the given fields; for a change the held record with
   the given fields replaced.

| outcome | text | `is_error` |
|---|---|---|
| `account_set`, new | `Added account <id> <label>.` then the account line of 7.2 | false |
| `account_set`, change | `Changed account <id>.` then the account line | false |
| no fact | `Unchanged.` then the account line | false |
| `FIXED` (also step 2) | `Refused: kind, currency and IBAN cannot change; add a new account instead. Nothing changed.` | true |
| `HAS_LINES` | `Refused: account <id> has lines or statements outside those days (first <date>); nothing changed.` (`<date>` the first held, not voided line or statement day outside the new days, found by the tool) | true |
| `FULL` | `Refused: the list of accounts is full (16); nothing changed.` | true |
| `BAD_FIELD` | `Refused: the account is not valid (a field outside its limits); nothing changed.` | true |
| `BAD_DATE` | `Refused: closed_date is before opened_date; nothing changed.` | true |
| `UNKNOWN` | `Refused: account <id> is not known; nothing changed.` | true |
| submit not OK | `Not added: the change could not be recorded.` / `Not changed: ...` | true |

Example (invented), `{"account":"pay-old","closed_date":"2026-12-15"}`:

```
Changed account 1.
Account 1 pay-old | payment institution | EUR | IBAN LT123500010001234567 | opened 2025-03-01 | closed 2026-12-15 | last balance 0.00 EUR on 2026-12-15
```

### 7.4 `submit_bank_statement` (action `submit_statement`)

Title `Submit a bank statement`. Flags `MCP_TOOL_IDEMPOTENT`. Description (exact):

> For the papers reader, or a person typing a short statement: records one statement of one account (from_date,
> to_date, opening and closing balance, the number of lines it holds after daily sums, and the md5 of the parsed
> file) and, optionally, file_id: the invoices file record of the statement document to give the accountant. Submit
> the lines with submit_lines. The same statement again changes nothing; for a held statement only file_id can be
> set. Refused for a closed month or days the account was not active.

Schema:

```json
{"type":"object","properties":{
 "account":{"type":"string","minLength":1,"maxLength":20,"description":"An account's label or id, as accounts shows them."},
 "statement_id":{"type":"integer","minimum":1,"maximum":1024,"description":"A statement id, as submit_statement and accounts show it."},
 "from_date":{"type":"string","minLength":10,"maxLength":10,"description":"YYYY-MM-DD: the first day of the statement, or of the range listed."},
 "to_date":{"type":"string","minLength":10,"maxLength":10,"description":"YYYY-MM-DD: the last day of the statement, or of the range listed (at most 62 days)."},
 "opening":{"type":"number","minimum":-100000000,"maximum":100000000,"description":"Opening balance in the account's currency, at most two decimals."},
 "closing":{"type":"number","minimum":-100000000,"maximum":100000000,"description":"Closing balance in the account's currency, at most two decimals."},
 "line_count":{"type":"integer","minimum":0,"maximum":8192,"description":"Lines the statement holds after the reader's nightly sums."},
 "md5":{"type":"string","minLength":32,"maxLength":32,"description":"32 hex digits of the parsed source file; omit when typed."},
 "file_id":{"type":"integer","minimum":1,"maximum":8192,"description":"The invoices file record of the statement document to give the accountant."},
 "entered":{"type":"string","enum":["file","typed"],"description":"file (parsed from an export; default with md5) or typed by a person (default without md5)."},
 "source_file_id":{"type":"integer","minimum":1,"maximum":8192,"description":"The invoices file record of the parsed source file when it is not file_id (for example the transaction export behind a PDF statement)."}},
 "required":["account"],"additionalProperties":false}
```

Steps:

1. Arguments (7.1). With `statement_id`: the statement must be held and belong to `account`
   (`statement_id: no statement <n>.`), `file_id` is required and nothing else may be given (`statement_id: give
   only account and file_id with statement_id.`). Without it: `from_date`, `to_date`, `opening`, `closing`,
   `line_count` are required; the range is at most 400 days; `entered` defaults to `file` with `md5` and `typed`
   without; `entered` `file` needs `md5` (`md5: required with entered file.`), `typed` refuses it (`md5: not with
   entered typed.`). `file_id` and `source_file_id` must be held `invoices` records (`invoices_exists`).
2. Balances are in the account's currency (cents, `opening * 100` rounded to the cent after checking two decimals).
   Before submitting, the tool looks for a held statement equal to the command (step 7 of 4.3) to name it.
3. Submit `bankbook.put_statement` (`source` `FILE` or `TYPED`, `checksum` from `md5`, all zero for typed;
   `source_file` 0 when absent or equal to `file_id`).

| outcome | text | `is_error` |
|---|---|---|
| `statement_set`, new | `Recorded statement <id> of <label>, <from> to <to>: <n> lines expected, <opening M> to <closing M>.` | false |
| no fact, an equal statement held | `Already recorded as statement <id>.` | false |
| `statement_set`, `file` attached | `Attached file <f> to statement <id>.` | false |
| no fact, the same `file` | `Unchanged: statement <id> already has file <f>.` | false |
| `NOT_ACTIVE` | `Refused: <label> was not active on <date>; nothing changed.` (the first of `from_date`, `to_date` that is not an active day) | true |
| `CLOSED` | `Refused: <YYYY-MM> is closed; reopen it first. Nothing changed.` (the first closed month of the range) | true |
| `CHANGED` | `Refused: statement <id> differs; only file_id can be set. Nothing changed.` | true |
| `BAD_DATE` | `Refused: the days are not valid (to_date before from_date, or more than 400 days); nothing changed.` | true |
| `BAD_AMOUNT` | `Refused: a balance is above 100000000 in size; nothing changed.` | true |
| `UNKNOWN` | `Refused: the account or statement is not known; nothing changed.` | true |
| `FULL` | `Refused: the list of statements is full (1024); nothing changed.` | true |
| `BAD_FIELD` | `Refused: the statement is not valid (a field outside its limits); nothing changed.` | true |
| submit not OK | `Not recorded: the change could not be recorded.` | true |

Example (invented), `{"account":"wallet-eur","from_date":"2026-11-01","to_date":"2026-11-30","opening":2875.10,
"closing":3120.55,"line_count":112,"md5":"9b2f6c1d0e4a4b7c8d9e0f1a2b3c4d5e","source_file_id":1388}`:

```
Recorded statement 14 of wallet-eur, 2026-11-01 to 2026-11-30: 112 lines expected, 2875.10 EUR to 3120.55 EUR.
```

### 7.5 `submit_bank_lines` (action `submit_lines`)

Title `Submit bank statement lines`. Flags `MCP_TOOL_IDEMPOTENT`. Description (exact):

> For the papers reader: records up to 50 lines of a statement recorded with submit_statement. Each line gives
> booked_date, amount (signed, in the account's currency: money in positive, out negative), bank_ref (the bank's id
> of the row; for rows without one, the reader's derived id), seq (its position in the statement), and optionally
> value_date, balance_after, kind, subtype, rows and night (for a nightly sum of card credits or their fees), name,
> reference and party_account. A line already held with the same content changes nothing; with other content it is
> refused, and the others are still recorded. Texts longer than 140 bytes are cut. The answer lists what was
> recorded and refused, and whether the statement is now complete.

Schema:

```json
{"type":"object","properties":{
 "account":{"type":"string","minLength":1,"maxLength":20,"description":"An account's label or id, as accounts shows them."},
 "statement_id":{"type":"integer","minimum":1,"maximum":1024,"description":"A statement id, as submit_statement and accounts show it."},
 "lines":{"type":"array","minItems":1,"maxItems":50,"description":"The lines, each with booked_date, amount, bank_ref and seq.","items":{"type":"object","properties":{
  "booked_date":{"type":"string","minLength":10,"maxLength":10,"description":"YYYY-MM-DD: the day the bank booked it."},
  "amount":{"type":"number","minimum":-1000000,"maximum":1000000,"description":"Signed, in the account's currency: money in positive, out negative; not 0."},
  "bank_ref":{"type":"string","minLength":1,"maxLength":36,"description":"The bank's id of the row (UUID, 32 hex digits or a decimal id), or the reader's derived id."},
  "seq":{"type":"integer","minimum":1,"maximum":65535,"description":"Position of the line in its statement, from 1."},
  "value_date":{"type":"string","minLength":10,"maxLength":10,"description":"YYYY-MM-DD, when it differs from booked_date (at most 7 days apart)."},
  "balance_after":{"type":"number","minimum":-100000000,"maximum":100000000,"description":"Balance after the line, when the source gives it."},
  "kind":{"type":"string","enum":["unknown","card_settlement","fee","transfer_in","transfer_out","own_transfer","payout","cash_deposit","cash_withdrawal","card_payment","tax","salary","interest","refund","other"],"description":"The reader's guess of what the line is; default unknown."},
  "subtype":{"type":"integer","minimum":0,"maximum":65535,"description":"The source's own row type; default 0."},
  "rows":{"type":"integer","minimum":1,"maximum":65535,"description":"Source rows summed into this line; default 1."},
  "night":{"type":"string","minLength":10,"maxLength":10,"description":"YYYY-MM-DD: the bar night of a nightly sum of card credits or their fees; required when rows is above 1."},
  "name":{"type":"string","description":"The other party's name; cut at 140 bytes."},
  "reference":{"type":"string","description":"The payment reference or description; cut at 140 bytes."},
  "party_account":{"type":"string","maxLength":42,"description":"The other party's IBAN or account number; spaces are removed."}},
  "required":["booked_date","amount","bank_ref","seq"],"additionalProperties":false}}},
 "required":["statement_id","lines"],"additionalProperties":false}
```

Steps:

1. Arguments (7.1): the statement must be held (`statement_id: no statement <n>.`); `account`, when given, must be
   its account (`account: statement <n> belongs to <label>.`). Every line is validated before anything is submitted:
   `night` and `value_date` not both; `rows` above 1 needs `night`; `value_date`/`night` within 7 days of
   `booked_date`; `party_account` spaces removed and upper-cased, 1..34 of `A-Z0-9`; `bank_ref` by
   `bankbook_ref_from_text`, or, when it is none of the three forms, the first 16 bytes of SHA-256 of its UTF-8 text
   (the reader's derived id).
2. A line is an aggregate (`AGGREGATE`) when `night` is given or `rows` is above 1; its `value_day` is `night`.
   `name` and `reference` longer than 140 bytes are cut on a character boundary with the `*_CUT` flag.
3. Per line in order: `bankbook.put_line`, then its text parts (name, reference, party account) in that order,
   stopping a line's texts at the first part not answered by `text_set`. A text part of a line already held is not
   sent.

Output: `Statement <id> of <label>: <r> recorded, <u> already held, <x> refused.` then one line per refused line `-
line <i> (<booked> <M>): <words>` (`i` from 0, words of 7.1; a submit failure reads `could not be recorded`); then
one line per recorded line whose texts stopped `- line <i>: its <name|reference|party account> was not recorded
completely (<words>).`; then `Statement <id> is complete: <n> lines, <sum> EUR from <opening M> to <closing M>.` or
`Statement <id> is not complete yet: <k> of <n> lines, sum <s> EUR, expected <e> EUR.` (`bankbook_statement_done`;
sums in the account's currency, printed with its code). `is_error` true only when nothing at all was recorded or held
and at least one line was refused.

Example (invented), statement 14 with three lines, the second already held with another amount:

```
Statement 14 of wallet-eur: 2 recorded, 0 already held, 1 refused.
- line 1 (2026-11-03 -0.30 EUR): a line with this bank_ref is held with other content
Statement 14 is not complete yet: 110 of 112 lines, sum 240.15 EUR, expected 245.45 EUR.
```

### 7.6 `list_bank_lines` (action `lines`)

Title `List bank lines or cash entries`. Flags `MCP_TOOL_READ_ONLY`. Description (exact):

> Lists the bank lines of a month (or a date range of at most 62 days) with how each is matched, or, with source
> cash, the cash ledger entries taken out or put in with how each is explained. Filter by account and by status:
> unmatched (default), matched or all. Ids are what match takes. Totals first: lines, money in and out, and what is
> still unmatched. Reads only.

Schema:

```json
{"type":"object","properties":{
 "month":{"type":"string","minLength":7,"maxLength":7,"description":"A month as YYYY-MM. Default: the last three months (accounts), the previous month (lines, suggest); required by apply_suggestions."},
 "from_date":{"type":"string","minLength":10,"maxLength":10,"description":"YYYY-MM-DD: the first day of the statement, or of the range listed."},
 "to_date":{"type":"string","minLength":10,"maxLength":10,"description":"YYYY-MM-DD: the last day of the statement, or of the range listed (at most 62 days)."},
 "account":{"type":"string","minLength":1,"maxLength":20,"description":"An account's label or id, as accounts shows them."},
 "source":{"type":"string","enum":["bank","cash"],"description":"bank lines (default) or cash ledger entries."},
 "status":{"type":"string","enum":["unmatched","matched","all"],"description":"unmatched (default), matched or all."},
 "offset":{"type":"integer","minimum":0,"maximum":16384,"description":"Lines or items to skip; the last line of a cut answer gives it."}},
 "additionalProperties":false}
```

Steps: exactly one of `month` or a range (default: the previous month); `account` with `source` `cash` is an
argument error (`account: not with source cash.`). Bank lines: `bankbook_lines_between` (booked days); cash entries:
live and voided entries whose night starts in the range. `matched` takes matched, in transit and voided items;
`unmatched` the rest. Order: as the selector (bank), night then id (cash); `offset` skips shown items.

Output: `Bank lines <range>[ of <label>]: <n> lines, in <a> EUR, out <b> EUR; unmatched <k>, <c> EUR.` (or `Cash
entries <range>: <n> entries, in <a> EUR, out <b> EUR; unexplained <k>, <c> EUR.`), where `<range>` is `YYYY-MM` or
`<from> to <to>`, the counts and euro sums cover every not voided item of the range whatever `status` says, and `<c>`
is the sum of the open parts in size; then lines L (or C), oldest first; when none is shown `No <unmatched|matched>
<lines|entries>.` (nothing for `all`). Without `recon`: the totals leave out `; unmatched ...` and every state reads
`match state not available`.

Example (invented), `{"month":"2026-11","account":"bank-main"}`:

```
Bank lines 2026-11 of bank-main: 48 lines, in 6210.00 EUR, out -5880.42 EUR; unmatched 2, 305.80 EUR.
Line 907 | 2026-11-12 | bank-main | -60.00 EUR | transfer_out | Example Print Ltd | Order 77 | unmatched
Line 812 | 2026-11-30 | bank-main | -245.80 EUR | transfer_out | Example Ice Ltd | Invoice 0000001234 | BG95EXMP12341012345678 | unmatched
```

### 7.7 `match_money` (action `match`)

Title `Match money to documents`. Flags 0. Description (exact):

> Explains money: give bank line ids and/or cash entry ids, and what explains them: invoice ids, payment request ids
> and/or one reason (fee, card_income, salary, owner, own_transfer, refund, undocumented with class shift_pay,
> purchase or other, or other with a note; contributions, vat, other_tax, count_difference). Amounts are euro and
> default to what is still open on each item; give amounts to split (a partial payment). The match must balance:
> money in equals what explains it, to the cent; an own transfer is two bank lines of opposite sign, or one line with
> reason own_transfer while the other side is still in transit. With each true, every listed money item gets its own
> match with the same reason. When an invoice is fully paid by its matches, it is linked to the cash entry, or as
> paid by bank, if it has no payment link yet; a completed match marks a payment request paid. Refused for closed
> months. The change is immediate and lives only in this system; dissolve a wrong match with unmatch.

Schema:

```json
{"type":"object","properties":{
 "line_ids":{"type":"array","maxItems":16,"items":{"type":"integer","minimum":1,"maximum":16384},"description":"Bank line ids from lines."},
 "cash_ids":{"type":"array","maxItems":16,"items":{"type":"integer","minimum":1,"maximum":6144},"description":"Cash entry ids from lines with source cash."},
 "invoice_ids":{"type":"array","maxItems":16,"items":{"type":"integer","minimum":1,"maximum":8192},"description":"Invoice ids that explain the money."},
 "request_ids":{"type":"array","maxItems":4,"items":{"type":"integer","minimum":1,"maximum":2048},"description":"Payment request ids; their invoices are added."},
 "amounts":{"type":"object","additionalProperties":{"type":"number","minimum":0.01,"maximum":1000000},"description":"Optional euro allocations by key line:<id>, cash:<id>, invoice:<id>, request:<id> or reason; positive, at most two decimals."},
 "reason":{"type":"string","enum":["fee","card_income","salary","contributions","owner","own_transfer","refund","undocumented","other","vat","other_tax","count_difference"],"description":"A reason that explains the money, alone or with documents."},
 "class":{"type":"string","enum":["shift_pay","purchase","other"],"description":"With reason undocumented: what the money paid."},
 "night":{"type":"string","minLength":10,"maxLength":10,"description":"YYYY-MM-DD: the bar night, with card_income or shift_pay."},
 "payee":{"type":["integer","string"],"description":"Person id (the number after #) or email; with shift_pay (required) or salary."},
 "note":{"type":"string","minLength":1,"maxLength":160,"description":"1 to 160 bytes without line breaks; required with reason other."},
 "each":{"type":"boolean","description":"true: one match per money item, each with the reason given."}},
 "additionalProperties":false}
```

Steps:

1. Arguments; at least one of `line_ids`, `cash_ids` (`line_ids: give line_ids or cash_ids.`); ids distinct within
   each array; each exists (`line_ids: no line <n>.`); a request's invoices are added to `invoice_ids` when not
   listed (and the request's member has amount 0); at most 32 members (`line_ids: a match holds at most 32 items.`);
   `class` only and always with `undocumented` (`class: only with reason undocumented.` / `class: required with reason
   undocumented.`); `night` with `card_income` or `shift_pay` only (`night: only with card_income or shift_pay.`);
   `payee` with `shift_pay` or `salary` only (`payee: only with shift_pay or salary.`); `note` with `other`,
   `owner`, `own_transfer`, `refund` or `undocumented` only (`note: not with reason <word>.`); `each` needs a reason
   and no document (`each: give a reason and no invoice or request with each.`); each key of `amounts` names an item
   of the call.
2. Allocations: given amounts get their sign by 5.1; an item without an amount takes what is still open on it (its
   euro amount minus its live allocation; for an invoice its euro gross minus its allocation); the reason takes what
   balances the match. With `each`: one match per money item, the reason taking the item's open amount.
3. Checks before submitting anything (refusals, nothing submitted), first failing wins: a closed month (`Refused:
   <YYYY-MM> is closed; reopen it first. Nothing changed.`); an item with nothing open (`Refused: line <n> is already
   matched (match <m>); nothing changed.`, also `cash entry <n>`, `invoice <n>`); a voided line or cash entry
   (`Refused: <line|cash entry> <n> is voided; nothing changed.`); an invoice not read or a proforma, a cancelled
   request (`Refused: invoice <n> cannot take money (not read, a proforma, or no euro amount); nothing changed.` /
   `Refused: request <n> is cancelled; nothing changed.`); a sign or bound of 5.1 (`Refused: invoice <n> has only <x>
   EUR open; nothing changed.`); money more than one month after the first money's month (`Refused: <item> is of
   <YYYY-MM>, not of the match's month <YYYY-MM> or the next; nothing changed.`); **the sum is not 0** (`Refused: the
   match does not balance: money <m> EUR, explained <e> EUR, difference <d> EUR. Give amounts, add a reason, or add
   the missing item. Nothing changed.`); `card_income`/`shift_pay` without `night`, `shift_pay` without `payee`,
   `other` without `note` (`Refused: reason <word> needs <night|payee|note>; nothing changed.`).
4. Submit `recon.add_member` for the money members first (the first with `match` 0), then the explanations, then the
   note's parts. When the first member is refused, nothing was recorded: `Refused: <words>; nothing changed.` (7.1);
   a submit failure there: `Not matched: the change could not be recorded.`. A later member refused or not submitted
   (a race) stops the call: `Not matched completely: match <m> holds <k> of <n> members and does not balance;
   dissolve it with unmatch and match again.` (`is_error` true). A note part not answered by `text_set` adds the
   warning `Warning: the note was not recorded completely.`. With `each`, a failing match stops the call after the
   matches already made: `Made <k> of <n> matches; then: <the text above>`.
5. Keeping wave 3 in step, after `recon.member_added` for every member, for each invoice **whose live allocation
   (`recon_invoice_allocated`) now equals its euro gross** (a partial payment links nothing yet): when
   `invoices_pay_state` is `INVOICES_PAY_UNPAID` and the money is one cash entry, submit `invoices.set_payment`
   (`INVOICES_PAID_BY_LEDGER`, the entry); when unpaid and the money is bank lines, submit `invoices.set_payment`
   (`INVOICES_PAID_ELSEWHERE`, note `bank <label> line <id>, match <m>`). For each request with status
   `PAYREQ_REQUESTED`, submit `payreq.mark_paid` (`paid_by` `WALLET` with `txn` = the line's `bank_ref` when the line's
   account is an acquirer wallet, else `PERSON`; `paid_day` = the line's booked day). A refusal here is a warning
   line, never an error: `Warning: invoice <i> was not linked (reason <code>).` / `Warning: request <r> was not marked
   paid (reason <code>).`

Output: `Matched <k> items as match <m>: money <a> EUR, explained by <list>.` (`<list>`: `invoice <i>`, `request
<r>`, `reason <word>[ <class>][ night <date>][ payee <name>]`, joined by `, `), or with `each` `Made <n> matches:`
and one line per match `Match <m>: <item> <M>, reason <word>`; then lines L/C of the money, lines I of the invoices,
`Request <r> | <amount> EUR | <state>` for requests; then the wave 3 notes `Invoice <i> is now marked paid by bank (it
had no payment link).`, `Invoice <i> is now linked to cash entry <e>.`, `Request <r> is now marked paid.`; then
warnings. Example (invented), `{"line_ids":[812],"invoice_ids":[31]}`:

```
Matched 2 items as match 240: money -245.80 EUR, explained by invoice 31.
Line 812 | 2026-11-30 | bank-main | -245.80 EUR | transfer_out | Example Ice Ltd | Invoice 0000001234 | BG95EXMP12341012345678 | matched (match 240)
Invoice 31 | Example Ice Ltd | 0000001234 | 245.80 EUR | now 0.00 EUR open
Invoice 31 is now marked paid by bank (it had no payment link).
```

### 7.8 `suggest_matches` (action `suggest`)

Title `Suggest matches`. Flags `MCP_TOOL_READ_ONLY`. Description (exact):

> Proposes how to match the unmatched money of a month: for each bank line or cash entry taken out, the candidates
> with why (same IBAN and amount as an unpaid invoice or a payment request, invoices of that IBAN that add up to the
> amount, the other side of a transfer between own accounts, a cash deposit, a fee row, a day of card settlements),
> and whether the candidate is certain. Certain ones can be applied together with apply_suggestions. Reads only.

Schema:

```json
{"type":"object","properties":{
 "month":{"type":"string","minLength":7,"maxLength":7,"description":"A month as YYYY-MM. Default: the last three months (accounts), the previous month (lines, suggest); required by apply_suggestions."},
 "account":{"type":"string","minLength":1,"maxLength":20,"description":"An account's label or id, as accounts shows them."},
 "source":{"type":"string","enum":["bank","cash"],"description":"bank lines (default) or cash ledger entries."},
 "offset":{"type":"integer","minimum":0,"maximum":16384,"description":"Lines or items to skip; the last line of a cut answer gives it."}},
 "additionalProperties":false}
```

Rules, per unmatched, not voided money item in the order of 7.6 (bank lines; with `source` `cash` the cash entries
taken out): the rules are tried in order and the first rule that gives at least one candidate gives the item's
candidates (at most 4, in the order the rule lists them):

| rule | words | candidate | certain when |
|---|---|---|---|
| R1 | `own transfer` (`in transit`) | an unmatched line of another account with the opposite euro amount, booked within 3 days, in this month or the next or previous one | exactly one; none found for a line of kind `own_transfer`, `payout` or `cash_deposit` booked in the last 3 days of the month: maybe "in transit" (reason `own_transfer` alone) |
| R2 | `cash deposit` / `cash withdrawal` | a cash entry of kind transfer with the opposite sign and equal amount, night within 3 days of the booked day | exactly one |
| R3 | `fee row` | a line of kind `fee`, or a negative line of at most 5.00 EUR whose reference contains `fee`, `такса` or `комисион` (case-insensitive) | kind `fee` and no invoice of class `fees` from a supplier whose IBAN is the account's own provider is unpaid in the month (then: maybe, match the fee rows to that invoice) |
| R4 | `card settlement` | a positive line of kind `card_settlement` of an acquirer wallet | always (reason `card_income`, night = `value_day` of an aggregate line, else the value day − 1) |
| R5 | `payment request by IBAN` | a request requested or paid, same amount, the request's IBAN equals the line's party account, requested within 30 days before the booked day | exactly one |
| R6 | `invoice by IBAN` | unpaid invoices (allocation below gross) whose IBAN equals the party account: one with the open amount equal; else up to 4 of them (of at most 16, oldest first) whose open amounts add up exactly | never |
| R7 | `invoice number in the reference` | an unpaid invoice whose number's digits appear in the reference and whose open amount equals | never |
| R8 | `cash entry linked to invoices` | a cash entry whose invoices (`invoices_of_ledger_entry`) add up to the entry | exactly so |
| R9 | `cash correction` / `staff advance` | a cash entry of kind `LEDGER_KIND_CORRECTION`: reason `count_difference`; of category `LEDGER_CATEGORY_STAFF_ADVANCE` without invoices: `undocumented` / `shift_pay` with the entry's night | correction: always; staff: never |

Output: `Suggestions <month>[ of <label>]: <n> items, <c> certain.` (`n` counts the unmatched items, `c` those with
a certain candidate), then per item line L/C and per candidate `  -> <certain|maybe>: <what> (<R#> <words>) | match
<arguments>` where `<what>` is `line <id> of <label>`, `cash entry <id>`, `reason <word>[ <class>][ night <date>]`,
`request <id>`, `invoice <id>, <open> EUR open` or `invoices <id> + <id>[ + ...], <sum> EUR open`, and `<arguments>`
is the compact JSON object that `match` takes for it (members in the order line, cash, invoice, request, then
`reason`, `class`, `night`). An item without a candidate: `  -> no suggestion`. Example (invented),
`{"month":"2026-11","account":"bank-main"}`:

```
Suggestions 2026-11 of bank-main: 3 items, 2 certain.
Line 802 | 2026-11-02 | bank-main | -0.30 EUR | fee | Example Bank | Transfer fee | unmatched
  -> certain: reason fee (R3 fee row) | match {"line_ids":[802],"reason":"fee"}
Line 805 | 2026-11-04 | bank-main | 500.00 EUR | own_transfer | Example Venue Ltd | Payout | unmatched
  -> certain: line 1290 of wallet-eur (R1 own transfer) | match {"line_ids":[805,1290]}
Line 812 | 2026-11-30 | bank-main | -245.80 EUR | transfer_out | Example Ice Ltd | Invoice 0000001234 | BG95EXMP12341012345678 | unmatched
  -> maybe: invoice 31, 245.80 EUR open (R6 invoice by IBAN) | match {"line_ids":[812],"invoice_ids":[31]}
```

### 7.9 `apply_certain_matches` (action `apply_suggestions`)

Title `Apply certain suggestions`. Flags 0. Description (exact):

> Applies, for one month, every suggestion that suggest marks certain (transfers between own accounts, cash deposits,
> fee rows, card settlement nights, a single matching payment request, cash entries already linked to invoices, cash
> count corrections), as if match had been called for each. Refused for a closed month. Answers how many matches
> were made and lists what is still unmatched. The change is immediate; dissolve a wrong match with unmatch.

Schema:

```json
{"type":"object","properties":{
 "month":{"type":"string","minLength":7,"maxLength":7,"description":"A month as YYYY-MM. Default: the last three months (accounts), the previous month (lines, suggest); required by apply_suggestions."},
 "account":{"type":"string","minLength":1,"maxLength":20,"description":"An account's label or id, as accounts shows them."}},
 "required":["month"],"additionalProperties":false}
```

Steps: a closed month: `Refused: <YYYY-MM> is closed; reopen it first. Nothing changed.`. The certain candidates of
7.8 for bank lines and cash entries (bank first) are computed once at the start; then, in that order, each is
applied with steps 2 to 5 of 7.7, skipping an item that a match made earlier in this call already holds. At most 200
matches per call. A match refused at step 3 or 4 is reported and the next one is tried.

Output: `Applied certain suggestions for <M>[ of <label>]: <k> matches made, <f> not made.` (or `No certain
suggestions for <M>[ of <label>].`), then one line per match `Match <m>: <items> (<R#> <words>)` (`<items>`: `line <id> <M>`,
`cash <id> <M>`, `invoice <id>`, `request <id>`, `reason <word>[ <class>][ night <date>]`, joined by `, `); one line
per failure `Not made: <items>: <words>.`; the wave 3 notes and warnings of 7.7; then `Still unmatched in <M>: <k>
bank lines, <a> EUR; <j> cash entries, <b> EUR.`; when the 200 were reached `<r> more certain suggestions; call
again for the rest.`. `is_error` true only for the refusal. A second call with nothing new makes nothing. Example
(invented), `{"month":"2026-11","account":"bank-main"}` after 7.8:

```
Applied certain suggestions for 2026-11 of bank-main: 2 matches made, 0 not made.
Match 241: line 802 -0.30 EUR, reason fee (R3 fee row)
Match 242: line 805 500.00 EUR, line 1290 -500.00 EUR (R1 own transfer)
Still unmatched in 2026-11: 1 bank line, 245.80 EUR; 31 cash entries, 2310.00 EUR.
```

### 7.10 `dissolve_match` (action `unmatch`)

Title `Dissolve a match`. Flags `MCP_TOOL_DESTRUCTIVE`. Description (exact):

> Dissolves a match that was wrong: its money and documents count as unmatched again; the match stays listed as
> dissolved with the reason. Payment links made in step with it (an invoice marked paid by bank or linked to the cash
> entry) are removed when they still point to it; a payment request marked paid stays paid. Refused for a closed
> month. The change is immediate and cannot be undone; match again instead.

Schema:

```json
{"type":"object","properties":{
 "match_id":{"type":"integer","minimum":1,"maximum":16384,"description":"The match to dissolve, as match and lines show it."},
 "why":{"type":"string","minLength":1,"maxLength":160,"description":"Why the match was wrong: 1 to 160 bytes without line breaks."}},
 "required":["match_id","why"],"additionalProperties":false}
```

Steps: the match must be held (`match_id: no match <n>.`); before submitting: dissolved (`Refused: match <m> is
already dissolved; nothing changed.`), a money member in a closed month (`Refused: <YYYY-MM> is closed; reopen it
first. Nothing changed.`). Submit `recon.dissolve` (`reason_len` = the bytes of `why`) and its text parts, then
`invoices.set_payment` `INVOICES_PAID_BY_NONE` for each invoice of the match whose link is the cash entry of the
match, or `elsewhere` with a note starting `bank ` and naming this match.

| outcome | text | `is_error` |
|---|---|---|
| `dissolved` | `Dissolved match <m>.` then its money as lines L/C and its explanations (lines I, `Request <r> \| <amount> EUR \| <state>`, `Reason <word>[ <class>][ night <date>][ payee <name>] <amount> EUR`) as they now are, then `Removed the payment link of invoice <i> (<paid by bank\|cash entry <e>>, match <m>).` per link removed, then warnings (`Warning: the reason was not recorded completely.`, `Warning: the payment link of invoice <i> was not removed (reason <code>).`) | false |
| `DISSOLVED`, `CLOSED`, `TEXTS_FULL`, `UNKNOWN`, `BAD_FIELD` | `Refused: <words>; nothing changed.` (7.1; `CLOSED` and the pre-checks as above) | true |
| submit not OK | `Not dissolved: the change could not be recorded.` | true |

Example (invented), `{"match_id":240,"why":"Paid from the wallet, not from the bank"}`:

```
Dissolved match 240.
Line 812 | 2026-11-30 | bank-main | -245.80 EUR | transfer_out | Example Ice Ltd | Invoice 0000001234 | BG95EXMP12341012345678 | unmatched
Invoice 31 | Example Ice Ltd | 0000001234 | 245.80 EUR | now 245.80 EUR open
Removed the payment link of invoice 31 (paid by bank, match 240).
```

### 7.11 `void_bank_entry` (action `void`)

Title `Take a bank line or statement out of the books`. Flags `MCP_TOOL_DESTRUCTIVE`. Description (exact):

> Takes a duplicated or wrongly imported bank line, or a whole statement with its lines, out of the books: give
> line_id or statement_id and void_reason (duplicate, wrong_import or other). It stays listed as voided and counts
> nowhere (coverage, sums, matching). Refused for a line in a live match (dissolve it with unmatch first) and for a
> closed month. The change is immediate and cannot be undone; submit the line again with a new bank_ref if needed.

Schema:

```json
{"type":"object","properties":{
 "line_id":{"type":"integer","minimum":1,"maximum":16384,"description":"The bank line to take out."},
 "statement_id":{"type":"integer","minimum":1,"maximum":1024,"description":"A statement id, as submit_statement and accounts show it."},
 "void_reason":{"type":"string","enum":["duplicate","wrong_import","other"],"description":"duplicate, wrong_import or other."}},
 "required":["void_reason"],"additionalProperties":false}
```

Steps: exactly one of `line_id`, `statement_id` (`give either line_id or statement_id.`), held (`line_id: no line
<n>.` / `statement_id: no statement <n>.`); before submitting: the line (for a statement, the first of its lines in
id order) held by a live match (`recon_matches_of`): `Refused: line <id> is in match <m>; dissolve it with unmatch
first. Nothing changed.`; already voided: `Refused: <line|statement> <id> is already voided; nothing changed.`.
Submit `bankbook.void` (`what`, `reason`, `person` the caller, `decided_utc` now).

| outcome | text | `is_error` |
|---|---|---|
| `voided`, a line | `Voided line <id> (<void reason>).` then its line L | false |
| `voided`, a statement | `Voided statement <s> of <label>, <from> to <to>, and its <n> lines (<void reason>).` | false |
| `CLOSED` | `Refused: <YYYY-MM> is closed; reopen it first. Nothing changed.` | true |
| `VOIDED`, `UNKNOWN`, `BAD_FIELD` | `Refused: <words>; nothing changed.` (7.1) | true |
| submit not OK | `Not voided: the change could not be recorded.` | true |

Example (invented), `{"line_id":907,"void_reason":"duplicate"}`:

```
Voided line 907 (duplicate).
Line 907 | 2026-11-12 | bank-main | -60.00 EUR | transfer_out | Example Print Ltd | Order 77 | voided (duplicate)
```

## 8. Tests the implementers write

**bankbook**: layout of every struct; `bankbook_types` passes `ev_table_check`; every rejection of 4.3 with its
reason; an account added, changed (label, closed day), refused changes (kind, currency, IBAN; closed day before a held
line); statements: new, retry (nothing), file attached (also in a closed month), changed fields refused, overlapping
statements; lines: re-import of an equal line from an overlapping statement (nothing), changed content (`CHANGED`),
aggregate and single with the same ref are different lines; a nightly aggregate with `value_day` the night and its
7-day limit; void of a line and of a statement (its lines voided, coverage and `statement_done` without them, a line
into a voided statement refused, a second void `VOIDED`, closed month); a BGN account's line and its euro value;
texts in parts, cut flags, a restart; coverage: a gap at
the start, in the middle, at the end; a balance break; an incomplete statement; no file; an account opened and closed
in the month (only its active days needed); closed not at zero; capacity of each table and the pool; replay into a
zero slice; through `hub` with `monthend_module` (the leaf, merged before).

**recon**: layout; each rejection of 6.1 in order; the eleven cases of wave4.md 6.2 as matches; allocation sums and
`matched` across two matches (partial payment); a request with invoices (amount 0) and without; signs of every row of
5.1; a BGN line allocated in euro (the rounding of `invoices_to_euro`), a currency it refuses (`NOT_USABLE`), a
voided line; `SPAN` (money two months apart) and a payout in transit across a month end (two matches, `recon_transit`
before and after the second); `COUNT_DIFFERENCE` only with correction entries; the `*_unbalanced` counters against a
full scan; dissolve restores allocations and the month's unbalanced count; closed month refusals for add and dissolve
(lines and cash entries); one note per match; capacity (32 members per match, the tables); a property test against an
independent model of allocations over random add and dissolve sequences; replay.

**booktool**: every example byte for byte from slices built through `hub`; each argument error in order; `match`
balancing (including the refusal text with the difference), defaults of open amounts, `each`, the wave 3 side effects
(an unpaid invoice linked to the cash entry, one linked elsewhere for bank money, a partial payment that links
nothing until the second match completes it, an invoice already linked left alone, a request marked paid with `WALLET` and `txn`, with `PERSON`), the stop on a failing sink; every rule of 7.8
with a certain and an ambiguous case; `apply_suggestions` idempotent (a second call makes nothing); `unmatch` removes
only the links it made; `submit_lines` with mixed recorded, held and refused lines; text cutting on a UTF-8 boundary;
budget and `offset`; `void` refused for a matched line; the merged family schema validates (`entered`, `source`,
`reason`, `why`, `void_reason`); a `c_fuzz` target over the argument JSON of all ten tools.

## 9. Implementation tasks

| task | paths | depends on |
|---|---|---|
| T401-bankbook | `systems/club/books/bankbook/**` | T401-caps (kit ids), T401-eutime, `textparts`, `invoices` (`invoices_to_euro`), T401-monthend (the leaf state module, close.md 5) |
| T401-booktool-in | `systems/club/books/booktool/**`: 7.1 to 7.5 | T401-bankbook; `invoices` (`invoices_exists` for `file_id`) |
| T401-recon | `systems/club/books/recon/**` | T401-bankbook; `ledger`, `invoices`, `payreq` headers |
| T401-booktool-match | `systems/club/books/booktool/**`: 7.6 to 7.11 | T401-booktool-in, T401-recon |

Each writes its `README.md`, tests and sources. Registration is T402-registry (wave4.md 16).

## 10. Departures and open questions

Departures (decided here):

1. Lines are never edited or deleted (wave4 ruling 7). A duplicated or wrongly imported line or statement in an open
   month is **voided** (4.3): it stays listed and counts nowhere.
2. One note per match: a match is explained by its members; a note is for the rare `other` and `undocumented`.
3. The wave 3 links are kept in step by `booktool` with existing commands (wave4 ruling 11) instead of a fourth way
   of being paid in `invoices`.

Open questions for the lead:

1. **A fourth way of being paid** (`INVOICES_PAID_BY_MATCH = 4`, reference = the match) would replace the `elsewhere`
   note in 7.7 step 5 with a real link that `invoices_pay_state` follows. *Recommendation:* not in wave 4; the note
   works with no change to a merged module. Revisit if people find the `elsewhere` links confusing.
2. **Viva account transactions by API.** When Data Services is granted, the wave 3 adapter's `ACCOUNT_TXNS` could
   submit `bankbook.put_line` instead of (or besides) `wallet.put_txn`. *Recommendation:* a later task; the file import
   stays the path for history and for every other bank.
3. **Statement files for the accountant.** The `file` of a statement must be a record of `invoices` (the reader
   submits every file it mirrors). *Recommendation:* keep; it means the statements folder must be inside the reader's
   folder filter (private configuration).
