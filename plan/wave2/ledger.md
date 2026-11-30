# Wave 2 contract: `money` / cash ledger (`ledger`, `ledgertool`)

*2026-11-30 · T260 · contract designer · binds the implementers of `systems/club/money/ledger/**`,
`systems/club/money/ledgertool/**`, the registry change and the private converter*

## 1. Purpose and scope

The owner: "let's add also the cash ledger". The club keeps cash: till takings go in, cash payouts, purchases,
refunds and moves to or from the owner go out, and now and then the cash is counted. `ledger` keeps that book as an
append-only list of entries and counts; `ledgertool` lets staff and the owner read it, add to it and correct it.

Out of scope: bank, card terminal and owner accounts (the monthly money movements of the private analytics); Z
reports and fiscal checks; staff cost per shift (that is `shifts`); income per night (that is `sales`, which the
ledger reads but never copies into its own totals); roles (ruling: everyone signed in may call every tool).

Words used below:

- **night**: as in `plan/wave2.md` 3.6 and `money.md` 1 (local date of a moment minus 12 hours). Valid nights are
  10957 (2000-01-01) to 47481 (2099-12-31). The **current night** is `eutime_night(now, CLUB_UTC_OFFSET_S)`.
- **entry**: one movement of the club's cash, `in` (cash put in) or `out` (cash taken out), in euro cents, never
  edited. **count**: one physical count of the cash. **line**: an entry or a count.
- **position**: lines are ordered by night, then by the rule of 4.2 (normally the order they were recorded).
- **book balance** after a line: the sum, over every entry not voided at or before that line, of `+amount` (in) or
  `-amount` (out). It is derived by selectors, never stored.
- **difference** of a count: counted minus the book balance just before the count. It is shown, never hidden. A
  **correction** is an explicit entry (kind `correction`) that books a difference so the book follows the count.

## 2. What the sources show, and what follows from it

The private sources were read for structure only; nothing of them is copied here.

| source fact (measured) | decision |
|---|---|
| The ledger file has one row per movement: `date, seq, direction, kind, category, counterparty, amount_eur, balance_eur, confidence, note`; 291 rows over about three and a half months, about 100 rows a month once in full use (Sep, Oct, Nov 2026), 2 to 14 rows a day | entries are rows of one append-only list; capacity 6,144 entries (section 6) |
| `direction` is `in` (69), `out` (201) or `checkpoint` (21); every checkpoint has kind `physical_count`, category `count_reconciliation`, no amount, and `balance_eur` = the counted cash | a count is its own record, not an entry; `in` / `out` stay |
| `kind` takes income, expense, refund, transfer, physical_count; `category` takes operations, supplies, materials, delivery_handling, supplier_delivery, transport_waste, staff_advance, owner_transfer, pass_through, count_reconciliation; the staff tool offers exactly these | closed enums with the same names; the pairs seen in the data (and none else) are allowed (4.1) |
| After a checkpoint the staff tool writes "later entries anchor to the counted" amount: the next rows' balances start from the count, so the difference disappears from the book without any row saying so; once a difference was instead explained by an expense row booked before the count | the anchoring becomes an explicit `correction` entry booked right after the count (`book_difference`, default true); the difference stays on the count for ever |
| The staff tool computes expected = the ledger balance at that moment, variance = counted - expected, and marks the count closed within 10 euro, otherwise open; the reconciliation notes say: up to 10 euro till change, 10 to 50 recheck payouts and storno documents, over 50 a real gap; "collect every payout before comparing" | the tool prints the difference with that verdict; the count is compared with every entry booked before it |
| The staff tool inserts a new row after the last row of its date; it refuses a count that is not at the end, a second count on one date, and a row that would come before a later count ("ask the owner"); the owner did back-fill payouts before counts by hand | a count goes at the end (`COUNT_NOT_LAST`); an entry before a count is refused unless the caller confirms with `before_count` (no roles exist, so the confirmation replaces "ask the owner"); two counts in one night are allowed (the history has one such date) |
| Counts list notes by denomination (100, 50, 20, 10, 5 in the data; the staff tool accepts 500 to 1 euro, up to 9999 pieces each, plus a coins total) | a count may carry pieces of 9 denominations and a coins amount, or only a total |
| The staff tool's `income` books the bar and door cash of a Z-closed night from the receipts, once per till and night; its `crew` books cash payouts per role (bank pay does not touch the cash) | `book_till_cash` books the POS cash of a night once (one entry for both tills, because `sales` has no cash per register); crew payouts are ordinary entries |
| Amounts: the staff tool takes 0 < amount <= 20000 euro; the largest real movement is a four-figure transfer | `LEDGER_ENTRY_MAX_CENTS` 2,000,000 |
| Text: counterparty at most 25 bytes, all Latin; note at most 535 bytes, 95th percentile 334, mean 113 for entries, about 180 for rows written by the staff tool, 35 notes contain Cyrillic | counterparty 32 bytes, note 768 bytes, kept in a text slice of their own |
| `confidence` is `confirmed` (287) or `provisional` (4: an income before its Z, two open counts, an owner float of unsure day) | a `provisional` flag, set only by the import and shown |
| One row has an amount but leaves the balance unchanged (a pass-through leg that landed on a bank account); one date repeats `seq` 01 | imported with amount 0 (7.3); the import key is the position within the date, not `seq` |
| Older rows are dated by calendar day (a count "the morning after" a Saturday carries the Sunday date); rows written by the staff tool carry the event night | imported as the night of the given date, not corrected |
| Who did it lives in the note ("reported by", "via staff chat") | every entry, count and void records the person and the time; notes need not repeat it |

## 3. Event types

Sub-range of `CLUB_BASE_MONEY` (0x0500) for `ledger`: commands 0x0520..0x052F, facts 0x0560..0x056F
(`LEDGER_IDS_AT` = 0x20; `sales` holds 0x00..0x0F / 0x40..0x4F, `forecast` 0x10..0x1F / 0x50..0x5F). No signals.
Version 1 for every row. Commands `EV_EPHEMERAL`, facts `EV_DURABLE`. Little-endian, no implicit padding, pinned in
`ledger.h`.

| id | name | kind | payload (bytes) | emitted by | consumed by |
|---|---|---|---|---|---|
| base+0x20 | `ledger.add_entry` | command | `ledger_entry_t` (72) | `add_cash_entry`, `book_till_cash` | `ledger_react` |
| base+0x21 | `ledger.put_text` | command | `textparts_part_t` (72) | the three write tools, the converter | `ledger_react` |
| base+0x22 | `ledger.void_entry` | command | `ledger_void_t` (72) | `void_cash_entry` | `ledger_react` |
| base+0x23 | `ledger.record_count` | command | `ledger_count_t` (72) | `record_cash_count` | `ledger_react` |
| base+0x24 | `ledger.put_imported_entry` | command | `ledger_entry_t` (72) | the converter (`clubd import`) | `ledger_react` |
| base+0x25 | `ledger.put_imported_count` | command | `ledger_count_t` (72) | the converter (`clubd import`) | `ledger_react` |
| base+0x60 | `ledger.entry_added` | fact | `ledger_entry_t` (72) | `ledger_react` | `ledger_fold`, `ledger_texts_fold` |
| base+0x61 | `ledger.text_set` | fact | `textparts_part_t` (72) | `ledger_react` | `ledger_texts_fold` |
| base+0x62 | `ledger.entry_voided` | fact | `ledger_void_t` (72) | `ledger_react` | `ledger_fold`, `ledger_texts_fold` |
| base+0x63 | `ledger.count_recorded` | fact | `ledger_count_t` (72) | `ledger_react` | `ledger_fold`, `ledger_texts_fold` |
| base+0x64 | `ledger.rejected` | fact | `ledger_rejected_t` (16) | `ledger_react` | `ledger_fold` |

Eleven rows. The facts of one command keep its `corr` and `mono_ms`.

### 3.1 Payloads

`ledger_entry_t` (72): `entry` u32 at 0 (0 in a command; the new id in the fact), `night` i32 at 4, `amount_cents`
i32 at 8 (never negative; the direction gives the sign), `recorded_by` u32 at 12 (person; 0 for imported),
`recorded_utc` i64 at 16 (wall time of the call; 0 for imported), `import_key` u32 at 24 (0 in `add_entry`),
`replaces` u32 at 28 (`add_entry` only: the voided entry this one enters again; 0 none), `direction` u8 at 32
(`LEDGER_IN` 1, `LEDGER_OUT` 2), `kind` u8 at 33, `category` u8 at 34, `till` u8 at 35, `flags` u8 at 36,
`reserved` u8 at 37 (zero), `note_len` u16 at 38 (bytes of the note that follows as text parts; 0 none),
`counterparty` char[32] at 40 (UTF-8, NUL-padded; all 32 bytes may be text).

`ledger_void_t` (72): `entry` u32 at 0, `voided_by` u32 at 4, `voided_utc` i64 at 8, `number` u16 at 16 (0 in the
command; the void's number in the fact), `flags` u8 at 18, `reason_len` u8 at 19, `reason` char[52] at 20 (UTF-8,
the first `reason_len` bytes, the rest zero).

`ledger_count_t` (72): `count` u32 at 0 (0 in a command; the new id in the fact), `night` i32 at 4,
`counted_cents` i32 at 8, `recorded_by` u32 at 12, `counted_utc` i64 at 16 (when counted = the call time; 0 for
imported), `book_cents` i64 at 24 (0 in a command; in the fact the book balance just before the count when it was
recorded), `import_key` u32 at 32, `correction_entry` u32 at 36 (0 in a command; in the fact the id of the
correction entry booked with it, 0 none), `coins_cents` i32 at 40 (coins not given as pieces, part of the
counted amount), `pieces` u16[9] at 44 (number of pieces of 500, 200, 100, 50, 20, 10, 5, 2, 1 euro:
`ledger_denomination_cents`), `flags` u8 at 62, `reserved` u8 at 63, `note_len` u16 at 64, `reserved2[6]` at 66.

`ledger_rejected_t` (16): `id` u32 at 0 (the entry or count id the command names, the resolved owner of a text
part, else 0), `night` i32 at 4 (as received; 0 for `void_entry` and `put_text`), `command` u16 at 8, `reason` u8
at 10, `field` u8 at 11 (the text field of a `put_text`, else 0), `import_key` u32 at 12 (as received, else 0).

`textparts_part_t` (`lib/ds/textparts`): `owner` and `field` say whose note it is:

| field | owner (16 bytes) | meaning |
|---|---|---|
| 1 `LEDGER_TEXT_ENTRY_NOTE` | `club_id_from_u32(entry id)` | note of an entry |
| 2 `LEDGER_TEXT_COUNT_NOTE` | `club_id_from_u32(count id)` | note of a count |
| 3 `LEDGER_TEXT_IMPORTED_ENTRY_NOTE` | bytes 0..3 the night (i32 LE), 4..7 the import key (u32 LE), 8..15 zero | note of an imported entry |
| 4 `LEDGER_TEXT_IMPORTED_COUNT_NOTE` | as field 3 | note of an imported count |

`ledger.text_set` always carries the resolved form (field 1 or 2, owner from the id), so the text fold needs no
import keys.

### 3.2 Enums, flags and allowed combinations

Kinds: `income` 1, `expense` 2, `refund` 3, `transfer` 4, `correction` 5, `opening` 6. Categories: `operations` 1,
`supplies` 2, `materials` 3, `delivery_handling` 4, `supplier_delivery` 5, `transport_waste` 6, `staff_advance` 7,
`owner_transfer` 8, `pass_through` 9, `count_reconciliation` 10. Tills: none 0, `door` 1, `bar` 2, `both` 3 (both
registers, booked from the POS). The names are exactly those words (`ledger_kind_name`, `ledger_category_name`).

`ledger_combination_ok(direction, kind, category, till)` is true exactly for:

| kind | direction | categories | till |
|---|---|---|---|
| income | in | operations | none, door, bar, both |
| expense | out | operations, supplies, materials, delivery_handling, supplier_delivery, transport_waste | none |
| refund | out | operations | none |
| transfer | in or out | owner_transfer, staff_advance, pass_through | none |
| correction | in or out | count_reconciliation | none |
| opening | in | operations | none |

`ledger_default_category(kind)`: operations for income, expense, refund and opening; count_reconciliation for
correction; 0 for transfer and anything else.

Entry flags: `PROVISIONAL` 1 (import only), `BEFORE_COUNT` 2 (the caller confirmed that the entry may come before a
count; `add_entry` only), `FROM_COUNT` 4 (fact only: a correction booked by a count), `IMPORTED` 8 (fact only: from
`put_imported_entry`, or a correction of an imported count), `VOIDED` 16 (stored only). Void flags: `BEFORE_COUNT` 2
only. Count flags: `HAS_PIECES` 1, `SETTLE` 2 (book the difference), `PROVISIONAL` 4 (import only), `IMPORTED` 8
(fact only).

### 3.3 Rejection reasons (`ledger_reject_t`)

| code | name | meaning |
|---|---|---|
| 1 | `BAD_FIELD` | a field out of its set, a flag the command may not carry, a non-zero reserved or fact-only field, a bad combination (3.2), a person or time missing or present where it may not be, a text that is not NUL-padded, has a control byte (below 0x20 or 0x7F), or is longer than its limit, an import key 0 on anything but an opening, a text part that is not `textparts_part_ok`, a field not 1..4, an owner that does not decode |
| 2 | `BAD_NIGHT` | night outside 10957..47481; a night after the night of `recorded_utc` / `counted_utc` |
| 3 | `BAD_AMOUNT` | an entry amount <= 0 (`add_entry`) or < 0 (`put_imported_entry`) or > 2,000,000; a count < 0 or > 10,000,000, a piece count > 9999, coins < 0, pieces and coins not summing to the count; a difference to book above 2,000,000 |
| 4 | `UNKNOWN` | the entry to void or replace, or the owner of a text part, does not exist |
| 5 | `ALREADY_VOIDED` | a void of a voided entry |
| 6 | `NOT_VOIDED` | `replaces` names an entry that is not voided |
| 7 | `ALREADY_REPLACED` | `replaces` names an entry another entry already replaces |
| 8 | `BEFORE_COUNT` | the entry would come before a count, or the voided entry lies before one, without `BEFORE_COUNT` (always for imports) |
| 9 | `COUNT_NOT_LAST` | a count for a night before the night of an existing line |
| 10 | `NOT_EMPTY` | an `opening` entry while the ledger has a line |
| 11 | `IMPORT_CHANGED` | an imported entry or count whose night and key exist with other content |
| 12 | `FULL` | entries, counts or voids table full (for a settled count: also the entries table) |
| 13 | `TEXTS_FULL` | the text pool has fewer free bytes than the counterparty plus `note_len` (an entry), `note_len` (a count) or `reason_len` (a void) |
| 14 | `TEXT_ORDER` | a part for a record without a note (`note_len` 0), out of sequence, beyond `note_len`, or a last part that leaves the note shorter or longer than `note_len` |
| 15 | `TEXT_DONE` | a part for a complete note that differs from that note's part of the same number |

Rejections are durable, as in `sales`; the core fold counts them.

## 4. `ledger`

### 4.1 Commands, checks and facts

A command whose type row or version does not match, a non-command and NULL arguments produce nothing. Checks run
in the order given; the first failure emits `ledger.rejected` with that reason. "Nothing" means no fact.

**`ledger.add_entry`** (1 fact):

1. `BAD_FIELD`: `entry`, `import_key` or `reserved` not 0; flags other than `BEFORE_COUNT`; direction, kind,
   category, till out of set or not a combination of 3.2; `recorded_by` 0 or `recorded_utc` <= 0; `note_len` >
   768; counterparty with a control byte or a non-NUL byte after a NUL.
2. `BAD_NIGHT`: night out of range or `night > eutime_night(recorded_utc, CLUB_UTC_OFFSET_S)`.
3. `BAD_AMOUNT`: `amount_cents` <= 0 or > 2,000,000.
4. `replaces` != 0: `UNKNOWN`, `NOT_VOIDED`, `ALREADY_REPLACED`.
5. `NOT_EMPTY`: kind opening and the ledger has an entry or a count.
6. `BEFORE_COUNT`: the position (4.2) is before a count and the flag is not set.
7. `FULL`: 6,144 entries.
8. `TEXTS_FULL`: free pool bytes < counterparty length + `note_len`.
9. `ledger.entry_added` with `entry` = entries + 1 and the command's other fields unchanged.

**`ledger.put_imported_entry`** (at most 1 fact): `BAD_FIELD` as above except: `recorded_by` and `recorded_utc` and
`replaces` must be 0, flags other than `PROVISIONAL` are refused, `import_key` must be 0 for kind opening and
non-zero otherwise; `BAD_NIGHT` range only; `BAD_AMOUNT` < 0 or > 2,000,000; then, when an entry with flag
`IMPORTED` and not `FROM_COUNT` has this night and key: nothing if night, amount, direction, kind, category, till,
`PROVISIONAL`, `note_len` and the counterparty bytes are equal, else `IMPORT_CHANGED`; `NOT_EMPTY`; `BEFORE_COUNT`
(no confirmation possible); `FULL`; `TEXTS_FULL`; otherwise `ledger.entry_added` with flags `IMPORTED` plus
`PROVISIONAL` if given.

**`ledger.void_entry`** (1 fact): `BAD_FIELD` (`entry` 0, `voided_by` 0, `voided_utc` <= 0, `number` != 0, flags
other than `BEFORE_COUNT`, `reason_len` 0 or > 52, reason bytes past `reason_len` not zero, a control byte);
`UNKNOWN`; `ALREADY_VOIDED`; `BEFORE_COUNT` (a count lies after the entry's position and the flag is not set);
`FULL` (512 voids); `TEXTS_FULL`; otherwise `ledger.entry_voided` with `number` = voids + 1.

**`ledger.record_count`** (1 or 2 facts):

1. `BAD_FIELD`: `count`, `book_cents`, `import_key`, `correction_entry`, `reserved`, `reserved2` not 0; flags other
   than `HAS_PIECES` and `SETTLE`; `recorded_by` 0; `counted_utc` <= 0; `note_len` > 768; without `HAS_PIECES` a
   piece count or coins not 0.
2. `BAD_NIGHT`: range, or `night > eutime_night(counted_utc)`.
3. `BAD_AMOUNT`: counted < 0 or > 10,000,000; a piece count > 9999; coins < 0; with `HAS_PIECES` the sum of
   `pieces[k] * ledger_denomination_cents[k]` plus coins (computed in 64 bits) != counted.
4. `COUNT_NOT_LAST`: a line on a night after `night`.
5. `FULL`: 512 counts.
6. With `SETTLE` and D = counted - book balance != 0: `BAD_AMOUNT` when |D| > 2,000,000; `FULL` when the entries are
   full.
7. `TEXTS_FULL`: free pool bytes < `note_len`.
8. `ledger.count_recorded` with `count` = counts + 1, `book_cents` = the book balance now (a count goes at the end,
   so this is the balance just before it) and `correction_entry` = entries + 1 when it settles a D != 0, else 0;
   then, only in that case, `ledger.entry_added`: that entry id, the count's night, amount |D|, direction in for
   D > 0 and out for D < 0, kind correction, category count_reconciliation, till none, the count's `recorded_by` and
   `counted_utc`, flags `FROM_COUNT`, empty counterparty, `note_len` 0.

**`ledger.put_imported_count`** (at most 2 facts): as `record_count` except: `recorded_by` and `counted_utc` must be
0, `PROVISIONAL` is allowed, `import_key` must be non-zero, there is no future check; when a count with flag
`IMPORTED` has this night and key: nothing if night, counted, coins, pieces, `HAS_PIECES`, `SETTLE`,
`PROVISIONAL` and `note_len` are equal, else `IMPORT_CHANGED`. The facts carry `IMPORTED` (the count) and
`FROM_COUNT | IMPORTED` (its correction).

**`ledger.put_text`** (at most 1 fact): `BAD_FIELD`; resolve the owner (fields 1 and 2 by id, 3 and 4 by
`ledger_imported_entry` / `ledger_imported_count`): `UNKNOWN`; `TEXT_ORDER` when the record's `note_len` is 0; when
the note is complete: nothing if the part equals part `part` of the stored note made by `textparts_make` (owner and
field set as in the fact), else `TEXT_DONE`; otherwise `TEXT_ORDER` when `textparts_apply` on a copy of the stored
state with `cap` = `note_len` refuses, or when the part is the last and the note would then be shorter than
`note_len`; else `ledger.text_set` with the resolved owner and field. Part 0 of an incomplete note restarts it
(ruling 34), so a converter that stopped half-way can send the whole note again.

### 4.2 Position

The core slice keeps `order`, every line in ledger order. The position of a new line is decided by the reactor
and repeated exactly by the fold (one internal function):

- a count: after every line of nights up to and including its night (it is refused when a later night has lines,
  so this is the end);
- the correction of a count: directly after that count (it has the count's night and comes next);
- an entry without `BEFORE_COUNT`: after every line of nights up to and including its night;
- an entry with `BEFORE_COUNT`: directly before the first count of its night when that night has a count,
  otherwise after every line of nights up to and including its night.

An entry "comes before a count" when a count follows its position. Without the flag that happens exactly when a
count exists on a later night; the flag is what lets a forgotten payout of a counted night go before that night's
count. A voided entry "lies before a count" when a count follows it. Import commands never carry the flag.

### 4.3 Slices

**`LEDGER_SLICE`** (`CLUB_SLICE_MONEY + 2`): `ledger_slice_t`, 259,088 bytes (under the 256 KiB guidance).

| field | bytes | |
|---|---|---|
| `entries[LEDGER_ENTRIES_CAP = 6144]` of `ledger_record_t` (32) | 196,608 | id = index + 1, in recording order |
| `counts[LEDGER_COUNTS_CAP = 512]` of `ledger_count_t` (72) | 36,864 | id = index + 1, the fact as received |
| `voids[LEDGER_VOIDS_CAP = 512]` of `ledger_void_record_t` (24) | 12,288 | number = index + 1 |
| `order[LEDGER_LINES_CAP = 6656]` of u16 | 13,312 | an entry index, or `LEDGER_ORDER_COUNT_BASE` + a count index |
| `n_entries`, `n_counts`, `n_voids`, `n_rejected` | 16 | |

`ledger_record_t` (32): night, amount, `recorded_by`, `import_key`, `recorded_utc`, direction, kind, category, till,
flags (`VOIDED` added by the void), reserved. `ledger_void_record_t` (24): entry, `voided_by`, `voided_utc`,
`replaced_by` (set when an entry with `replaces` arrives), flags, reserved.

**`LEDGER_TEXTS_SLICE`** (`CLUB_SLICE_MONEY + 3`): `ledger_texts_t`, 1,132,560 bytes.

| field | bytes | |
|---|---|---|
| `used`, `n_refused`, `reserved[2]` | 16 | pool bytes used; parts or texts the fold could not place |
| `entries[6144]` of `ledger_text_ref_t` (12) | 73,728 | `at`, textparts state, `note_len`, `counterparty_len`, `assigned` |
| `counts[512]` of `ledger_text_ref_t` | 6,144 | the note of a count (`counterparty_len` 0) |
| `voids[512]` of `ledger_reason_ref_t` (8) | 4,096 | `at`, `len`, `assigned` |
| `pool[LEDGER_TEXT_POOL = 1048576]` | 1,048,576 | append-only bytes |

An entry's text is one region of `counterparty_len + note_len` bytes reserved when the entry is added: the
counterparty, then the note as its parts arrive. Texts are written once, so nothing is ever moved or freed.

Why a second slice and why 1.1 MB: long text goes in a slice of its own (wave2 3), and the core stays under 256 KiB.
The pool is sized for 6,144 entries at 160 bytes of text on average (measured: 121 for the whole history, about 180
for rows written by the staff tool, which repeat who reported them; here the person is a field) plus 512 count
notes of about 100 bytes and 512 reasons. Rulings 4 and 14 accept slices of this size; with it the root's slice
memory holds about 11.6 MB of its 16 MB.

**Capacity.** Assumed rate: about 100 entries and 6 counts a month, a correction for most counts, 5 % of entries
voided. 6,144 entries last about 4.6 years after the import of the history (about 310 entries), 512 counts about 7
years, 512 voids about 8 years. When a table is full its commands are refused (`FULL`, `TEXTS_FULL`) and the tools
warn from 90 % on (5.1). Slices are folds of the log, so raising a capacity later is a code change and a replay.

### 4.4 Fold rules

`ledger_fold` (core):

- `entry_added`: when `entry` != entries + 1, or the tables are full: `n_rejected += 1` if `entry` > entries + 1
  or full, nothing if `entry` <= entries (a fact applied twice). Otherwise append the record (flags of the fact),
  insert it into `order` at the position of 4.2, and when `replaces` != 0 set that void record's `replaced_by`.
- `entry_voided`: when `number` = voids + 1 and the entry exists and is not voided: append the void record and set
  `VOIDED` on the entry; `number` <= voids: nothing; otherwise `n_rejected += 1`.
- `count_recorded`: when `count` = counts + 1 and there is room: append, insert into `order` (4.2); `count` <=
  counts: nothing; otherwise `n_rejected += 1`.
- `rejected`: `n_rejected += 1`, saturating.

`ledger_texts_fold` (texts):

- `entry_added`: when the entry's ref is not `assigned` and the pool has room: reserve the region at `used`, copy
  the counterparty (up to its first NUL, at most 32 bytes), set `note_len`, zero state, `assigned` 1; no room:
  `n_refused += 1`. An assigned ref: nothing.
- `count_recorded`: the same for the count's ref (no counterparty).
- `entry_voided`: when the void's ref is not assigned: append the reason, `assigned` 1 (no room: `n_refused += 1`).
- `text_set`: `textparts_apply` of the part into the owner's note region (`cap` = `note_len`); refused:
  `n_refused += 1`.

Other types, wrong versions and NULL arguments: nothing. Every fact applied twice equals once.

### 4.5 Selectors

Pointers stay valid until the slice is next folded. NULL slice or out pointer: the failure value given.

| function | returns | bad input |
|---|---|---|
| `ledger_kind_name(kind)`, `ledger_category_name(category)` | the name of 3.2 | unknown: empty |
| `ledger_kind_from_name(name, &kind)`, `ledger_category_from_name` | true and the value for an exact name | false |
| `ledger_default_category(kind)` | as 3.2 | 0 |
| `ledger_combination_ok(direction, kind, category, till)` | the table of 3.2 | false |
| `ledger_entry(l, id)` | the record, or NULL | id 0 or unknown: NULL |
| `ledger_count(l, id)` | the count, or NULL | NULL |
| `ledger_void(l, entry)` | the void record of a voided entry, else NULL | NULL |
| `ledger_replaced_entry(l, entry)` | the voided entry this entry replaces, 0 none | 0 |
| `ledger_corrected_count(l, entry)` | the count whose `correction_entry` is this entry, 0 none | 0 |
| `ledger_imported_entry(l, night, key)` | id of the imported entry (not `FROM_COUNT`) with that night and key, 0 none | 0 |
| `ledger_imported_count(l, night, key)` | id of the imported count with that night and key, 0 none | 0 |
| `ledger_counterparty(t, entry)` | the counterparty text (may be empty) | empty |
| `ledger_note(t, entry)` / `ledger_count_note(t, count)` | the note when complete, else empty | empty |
| `ledger_note_complete(t, entry)` / `ledger_count_note_complete` | true when `note_len` > 0 and the note is complete | false |
| `ledger_void_reason(l, t, entry)` | the reason of a voided entry | empty |
| `ledger_balance(l)` | book balance after the last line | 0 |
| `ledger_balance_after(l, night)` | book balance after the last line of nights <= `night` | 0 |
| `ledger_last_night(l)` | night of the last line in order, 0 when empty | 0 |
| `ledger_lines(l, filter, skip, out, cap, &matched)` | lines in ledger order with `from_night <= night <= to_night` that pass the filter, skipping the first `skip` matches, at most `cap`; `matched` = all matches; each view has the entry or count id and the book balance after that line | NULL, `cap` 0, from > to: 0 and `matched` 0 |
| `ledger_last_count(l, up_to_night)` | id of the last count in order with night <= `up_to_night`, 0 none | 0 |
| `ledger_count_view(l, count, &view)` | true and: `previous` (the count before it in order, 0 none), `book_cents` (book balance just before it, now), `difference_cents`, and over the entries strictly between the previous count's correction entry (or the previous count when it has none, or the start) and this count: `since_in_cents`, `since_out_cents`, `since_entries` (not voided), `since_voided` | false |
| `ledger_counts_between(l, from, to, skip, out, cap, &matched)` | count views of counts with night in range, in order, as `ledger_lines` pages | 0 |
| `ledger_totals(l, from, to, &totals)` | true and, over entries not voided with night in range: `opening_cents` (`ledger_balance_after(from - 1)`), `closing_cents` (`ledger_balance_after(to)`), in and out sums and entry counts, `cents` and `entries` per [direction][kind][category], `voided` (voided entries in range), `till_cents` / `till_entries` (income with a till), `counts` (counts in range) | false; from > to: false |
| `ledger_till_cash(l, night)` | sum of entries not voided of that night with kind income and a till | 0 |
| `ledger_till_entry(l, night)` | the first such entry in order, 0 none | 0 |
| `ledger_space(l, t, &space)` | true and the free entries, counts, voids and pool bytes | false |

Filter (`ledger_filter_t`): `kinds`, `categories`, `directions` are bit sets (`1 << value`), 0 meaning all; an entry
passes when its bit is set in each non-zero set; a count passes only when `with_counts` is 1. Voided entries pass
like others (the tool marks them).

### 4.6 Wiring (`ledger_module`)

Fold `ledger_fold` on `LEDGER_SLICE` (`ledger.core`, `in` = entry_added, entry_voided, count_recorded, rejected) and
`ledger_texts_fold` on `LEDGER_TEXTS_SLICE` (`ledger.texts`, `in` = entry_added, text_set, entry_voided,
count_recorded). Reactor `ledger_react`, rank `CLUB_RANK_DOMAIN`, `in` = the six commands, `reads` = both slices,
`emits` = the five facts, `max_emit` `LEDGER_MAX_EMIT` (2). The stub `src/ledger_types.c` holds the real rows.

### 4.7 Life of an entry and a count

| state | input | output | next state |
|---|---|---|---|
| (none) | `add_entry` / `put_imported_entry` accepted | `entry_added` | active, note incomplete when `note_len` > 0 |
| active, note incomplete | `put_text` parts in order, the last one | `text_set` each | active, note complete |
| active | `void_entry` accepted | `entry_voided` | voided (counts for nothing, still listed) |
| voided | `add_entry` with `replaces` accepted | `entry_added` of the new entry | voided and replaced (once) |
| voided | `void_entry` | `rejected` `ALREADY_VOIDED` | voided |
| (none) | `record_count` / `put_imported_count` accepted | `count_recorded` (+ `entry_added` of its correction) | recorded; its difference follows every later change before it |

A count is never voided: a wrong count is followed by a new count (the history has such recounts); its correction
entry, if any, can be voided like any entry.

## 5. `ledgertool`

`ledgertool_ctx_t` holds the ledger, texts, `SALES_SLICE` and `CLUB_SLICE_PEOPLE` slices, a copy of the `club_env_t`
and working memory (ruling 33): views, count views before and after a change, totals, the facts of one submit, a
note buffer. `bind` zeroes the context, reads the four slices with `club_slice` and returns false (context zeroed)
when `ctx` or `env` is NULL, `env->call` is NULL or a slice is missing. `ledgertool_toolset.name` is `"cash"`. "Now"
is `env.call->now_utc`; the caller is `env.call->person`.

### 5.1 Common text rules

- Every line ends with `\n`. No answer is longer than `LEDGERTOOL_TEXT_BUDGET` (24,000 bytes); listing tools stop
  after a whole line, keeping `LEDGERTOOL_NOT_SHOWN_RESERVE` (128) bytes, and end with `<n> more lines not shown;
  call again with offset <m> to see them.` (`1 more line not shown`; "nights" in `get_cash_summary`, "counts" in
  `list_cash_counts`). An offset past the end shows no lines and no such line.
- Counted words agree with the number: `1 entry` / `2 entries`, `1 night`, `1 count`, `1 booked as a correction` /
  `2 booked as corrections`, `1 more line not shown`.
- Amounts: euro with two decimals, no thousands separator (`1849.30`); a difference always signed (`+1.50`,
  `-4.50`, `+0.00`). Dates `YYYY-MM-DD`; weekday three letters where shown; times local `YYYY-MM-DD HH:MM`
  (`lib/fmt/eutime`, `CLUB_UTC_OFFSET_S`). A person is `people_name`, or `person <id>` when that is empty.
- Verdict of a difference D (from the reconciliation practice): `exact` (D = 0); `within 10.00: till change`
  (|D| <= `LEDGERTOOL_TILL_CHANGE_CENTS`); `10.00 to 50.00: recheck the payouts and storno receipts` (|D| <=
  `LEDGERTOOL_RECHECK_CENTS`); `over 50.00: a real gap, walk the cash path`.
- Pieces text: the non-zero denominations, high to low, as `<pieces>x<euro>` joined by ` + `, then ` + coins <c>`
  when coins > 0 (`4x100 + 20x50 + 21x20 + 2x10 + 1x5 + coins 4.30`); only coins: `coins <c>`.
- **Entry line** E:
  `<date> entry <id>: <in|out> <amount> | <kind>/<category>[ | till <door|bar|both registers (POS)>] | <counterparty, or (none)> | balance <book balance after the line> | <recorded>[ | provisional][ | replaces entry <r>][ | correction of count <c>][ | voided by <person> <time>: <reason>[; replaced by entry <m>]][ | note: <note> or | note incomplete]`.
  A voided entry starts `<date> entry <id>: VOIDED, was <in|out> <amount>`. `<recorded>`: `by <person> <time>`;
  imported: `imported (row <date> #<key>)`, the opening `imported (opening balance)`, the correction of an imported
  count `imported`. The note segment is omitted when `note_len` is 0.
- **Count line** C:
  `<date> count <id>: counted <amount>[ = <pieces text>] | book <B> | difference <D> (<verdict>) | <recorded>[ | provisional][ | the book said <B0> when counted][ | difference booked as entry <e>[ (voided)]][ | note: <note> or | note incomplete]`
  where B and D are from `ledger_count_view` now, B0 is the stored `book_cents` (shown only when it differs from
  B), `<recorded>` is `by <person> <counted time>` or `imported (row <date> #<key>)`.
- **Changed counts**: a write that may move a count (an entry or void with `before_count` true) copies the views
  of the counts from the entry's night on before submitting (at most `LEDGERTOOL_COUNTS_COMPARED`, 16) and after;
  for each count whose difference changed, one line: `Count <id> of <date>: difference now <D> (<verdict>); it was
  <D0>.` followed, when that count has a correction entry not voided, by ` Its correction entry <e> (<in|out>
  <amount>) still stands; void it if the difference is now explained.` More than 16: `Other counts after it may
  have changed too; see list_cash_counts.`
- **Warning** (last line of `get_cash_balance` and of every write that changed something) when the free entries,
  counts, voids or pool bytes are below `LEDGERTOOL_NEARLY_FULL_PERCENT` (10 %) of their capacity: `Warning: the cash ledger is nearly full: room
  for <e> more entries, <c> counts, <v> voids and <t> bytes of text.`
- Argument errors (`is_error` true, one line, nothing submitted), checked in this order: `arguments: give a JSON
  object.`; `unknown argument: <name>.` (the name cut to 64 bytes on a character boundary); then each tool's own,
  in schema order (`add_cash_entry` checks `replaces_entry_id` first, because it supplies the defaults):

| case | text |
|---|---|
| a date of a listing tool | `<arg>: give a night as YYYY-MM-DD between 2000-01-01 and 2099-12-31.` |
| a date of a write tool (also after the current night) | `date: give a night as YYYY-MM-DD between 2000-01-01 and the current night, <current>.` |
| `to_date` before `from_date` | `to_date: must not be before from_date.` |
| range too long | `from_date, to_date: the range holds <n> nights; at most 366.` |
| `offset` | `offset: give a whole number from 0 to <6656 lines, 512 counts, 366 nights>.` |
| `entry_id`, `replaces_entry_id` not a whole number 1..6144 | `<arg>: give a whole number from 1 to 6144.` |
| no such entry | `<arg>: no entry <n> in the cash ledger.` |
| `amount` | `amount: give euro as a number from 0.01 to 20000 with at most two decimals, for example 45.50.` |
| `coins`, `total` | `<arg>: give euro as a number from 0 to 100000 with at most two decimals.` |
| `direction` | `direction: give in or out.` |
| `kind` | `kind: give one of income, expense, refund, transfer, correction, opening.` |
| `category` | `category: give one of operations, supplies, materials, delivery_handling, supplier_delivery, transport_waste, staff_advance, owner_transfer, pass_through, count_reconciliation.` |
| `till` | `till: give door or bar.` |
| direction against kind | `direction: an entry of kind <kind> is always <in or out>.` |
| category against kind | `category: an entry of kind <kind> takes <list of 3.2, joined by ", " and " or ">.` |
| transfer without category | `category: required for kind transfer: owner_transfer, staff_advance or pass_through.` |
| till against kind | `till: only an income entry comes from a till.` |
| `counterparty` | `counterparty: give 1 to 32 bytes of text without line breaks (about 16 Cyrillic or 32 Latin letters).` |
| `note` (entry) | `note: give 1 to 768 bytes of text without line breaks.` |
| `note` (count) | `note: give at most 768 bytes of text without line breaks.` |
| `reason` | `reason: give 1 to 52 bytes of text without line breaks (about 26 Cyrillic or 52 Latin letters).` |
| a boolean | `<arg>: give true or false.` |
| `pieces` | `pieces: give an object from denomination (500, 200, 100, 50, 20, 10, 5, 2, 1) to a whole number of pieces from 0 to 9999.` |
| nothing counted given | `give pieces, coins or total.` |
| total against pieces | `total: <t> does not match the pieces and coins, which make <s>.` |
| sum too large | `pieces, coins: together above 100000.00.` |
| missing | `<arg>: required.` |
| not bound | `the cash ledger is not available.` |

Numbers are read exactly from the number text (`json_number_text`): digits, at most one `.` with one or two
decimals, no sign, no exponent, not a string; whole numbers have no `.`. Text: a JSON string, valid UTF-8 (jdom),
no byte below 0x20 and no 0x7F, length in bytes. The limits in texts and schemas come from the constants
(`_Static_assert` in `src/`, as `moneytool` does).

### 5.2 `list_cash_ledger`

Title `List the cash ledger`. Flags `MCP_TOOL_READ_ONLY`. Submits nothing. Description (exact):

> Lists the club's cash ledger line by line for a range of nights, oldest first: every cash entry (cash put into or
> taken out of the club's cash) and every cash count, with the book balance after each entry. Give from_date and
> to_date (YYYY-MM-DD, the nights, both included, at most 366 nights); to_date defaults to the current night and
> from_date to 6 nights before to_date. Optionally give kind, category or direction to list only matching entries;
> counts are then not listed. Voided entries are listed, marked VOIDED, and count for nothing. Each line gives the
> entry or count id, the amount, kind and category, the till for till takings, the counterparty, who recorded it
> and when, and the note; a count line gives the counted cash, the book balance before it, the difference and
> whether it was booked as a correction. Amounts are euro; times are local time. A long answer stops after a whole
> line and its last line gives the offset that continues it. Reads only; changes nothing.

Schema:

```json
{"type":"object","properties":{
 "from_date":{"type":"string","description":"First night, YYYY-MM-DD; default 6 nights before to_date."},
 "to_date":{"type":"string","description":"Last night, YYYY-MM-DD, at most 365 days after from_date; default the current night."},
 "kind":{"type":"string","enum":["income","expense","refund","transfer","correction","opening"],"description":"Only entries of this kind."},
 "category":{"type":"string","enum":["operations","supplies","materials","delivery_handling","supplier_delivery","transport_waste","staff_advance","owner_transfer","pass_through","count_reconciliation"],"description":"Only entries of this category."},
 "direction":{"type":"string","enum":["in","out"],"description":"Only cash put in, or only cash taken out."},
 "offset":{"type":"integer","minimum":0,"maximum":6656,"description":"Matching lines to skip; the last line of a cut answer gives it."}},
 "additionalProperties":false}
```

Text: first line `<m> lines in the cash ledger from <from> to <to><F>. Amounts in EUR. Book balance before <from>:
<b>.` where `<F>` is empty or `, entries only (` + the given ones of `kind <k>`, `category <c>`, `direction <d>`
joined by `, ` + `)`; then lines E and C from `offset` on; the cut line if cut; last `Book balance after <to>: <b>.`
With m = 0 the only line is `No lines in the cash ledger from <from> to <to><F>. Book balance after <to>: <b> EUR.`

Example (invented), `{"from_date":"2026-12-04","to_date":"2026-12-05"}`:

```
8 lines in the cash ledger from 2026-12-04 to 2026-12-05. Amounts in EUR. Book balance before 2026-12-04: 1200.00.
2026-12-04 entry 401: out 18.50 | expense/supplies | Lemon Stall | balance 1181.50 | by Ana Petrova 2026-12-04 19:05 | note: lemons and limes for the bar
2026-12-04 entry 402: in 395.00 | income/operations | till both registers (POS) | POS cash | balance 1576.50 | by Ana Petrova 2026-12-05 12:30 | note: Cash of 88 POS receipts of night 2026-12-04, refunds subtracted, tips recorded at the POS included.
2026-12-04 entry 403: out 80.00 | expense/operations | Boris Kolev | balance 1496.50 | by Ana Petrova 2026-12-05 12:34 | note: bar shift, paid in cash
2026-12-05 entry 404: VOIDED, was out 60.00 | expense/operations | DJ Example | balance 1496.50 | by Boris Kolev 2026-12-06 03:10 | voided by Ana Petrova 2026-12-06 03:40: wrong amount; replaced by entry 405 | note: set fee
2026-12-05 entry 405: out 70.00 | expense/operations | DJ Example | balance 1426.50 | by Ana Petrova 2026-12-06 03:41 | replaces entry 404 | note: set fee
2026-12-05 entry 406: in 427.30 | income/operations | till both registers (POS) | POS cash | balance 1853.80 | by Ana Petrova 2026-12-06 03:50 | note: Cash of 97 POS receipts of night 2026-12-05, refunds subtracted, tips recorded at the POS included. Night not final: receipts taken in up to 2026-12-06 03:41.
2026-12-05 count 41: counted 1849.30 = 4x100 + 20x50 + 21x20 + 2x10 + 1x5 + coins 4.30 | book 1853.80 | difference -4.50 (within 10.00: till change) | by Ana Petrova 2026-12-06 03:55 | difference booked as entry 407 | note: coins in the bar drawer not counted
2026-12-05 entry 407: out 4.50 | correction/count_reconciliation | (none) | balance 1849.30 | by Ana Petrova 2026-12-06 03:55 | correction of count 41
Book balance after 2026-12-05: 1849.30.
```

Imported lines read (invented): `2026-09-12 entry 57: out 12.00 | expense/materials | Hardware Shop | balance 917.40
| imported (row 2026-09-12 #3) | provisional | note: tape and cable ties`, `2026-09-13 count 7: counted 916.40 =
2x100 + 10x50 + 10x20 + 1x10 + 3x2 + coins 0.40 | book 917.40 | difference -1.00 (within 10.00: till change) | imported (row 2026-09-13 #1) |
difference booked as entry 60 | note: counted by Ana Petrova: counted twice`, `2026-09-13 entry 60: out 1.00 |
correction/count_reconciliation | (none) | balance 916.40 | imported | correction of count 7`.

### 5.3 `get_cash_balance`

Title `Get the cash balance`. Flags `MCP_TOOL_READ_ONLY`. Description (exact):

> Shows the book balance of the club's cash (the sum of every cash entry not voided) now, or after the night given
> as date (YYYY-MM-DD), with the last cash count up to then: what was counted, by whom and when, what the book said
> before it, the difference and whether it was booked as a correction, and the cash put in and taken out since.
> Amounts are euro; times are local time. Reads only; changes nothing.

Schema: `{"type":"object","properties":{"date":{"type":"string","description":"A night as YYYY-MM-DD; default
now."}},"additionalProperties":false}`.

Lines: (1) `Book balance now: <b> EUR; the last line is on night <date>.` or, with date, `Book balance after night
<date> (<Wkd>): <b> EUR.`; an empty ledger: `The cash ledger is empty: no entries and no counts.` and nothing else
but the warning. (2) `Last count: none.` or `Last count: count <id> of <date>, counted <c> EUR by <person> <time>;
the book said <B> before it; difference <D> EUR (<verdict>).` + ` Booked as correction entry <e>.` / ` Booked as
correction entry <e>, since voided.` / ` Not booked.` (`... counted <c> EUR, imported;` for an imported count). (3)
With a count: `Since then: in <x> EUR in <n> entries, out <y> EUR in <m> entries.` over the entries not voided
after the count, its own correction left out, up to the date. (4) The warning.

Example (invented), `{}` at 2026-12-06 12:00:

```
Book balance now: 1849.30 EUR; the last line is on night 2026-12-05.
Last count: count 41 of 2026-12-05, counted 1849.30 EUR by Ana Petrova 2026-12-06 03:55; the book said 1853.80 before it; difference -4.50 EUR (within 10.00: till change). Booked as correction entry 407.
Since then: in 0.00 EUR in 0 entries, out 0.00 EUR in 0 entries.
```

### 5.4 `get_cash_summary`

Title `Summarize the cash ledger`. Flags `MCP_TOOL_READ_ONLY`. Description (exact):

> Sums the club's cash ledger over a range of nights: the book balance before and after, cash put in and taken out
> by kind and category, the cash counts and their differences, and night by night the cash of the point-of-sale
> (POS) receipts against the till cash booked into the ledger for that night. Give from_date and to_date
> (YYYY-MM-DD, both included, at most 366 nights). POS cash is the cash paid on the night's receipts, refunds
> subtracted, tips recorded at the POS included; nights with only imported night totals have no POS cash figure.
> Voided entries are not counted. Amounts are euro. A long answer stops after a whole night and its last line gives
> the offset that continues it. Reads only; changes nothing.

Schema: `from_date`, `to_date` (required, strings as in 5.2), `offset` (integer 0..366, "Nights of the till list to
skip").

Lines: (1) `Cash ledger from <from> to <to> (<n> nights). Amounts in EUR.` (2) `Book balance before <from>: <o>;
after <to>: <c>; change <c - o signed>.` (3) `In <in> in <k> entries; out <out> in <j> entries` + `; <v> voided
entries not counted` when v > 0, + `.` (4) one line per non-zero [direction][kind][category], in first, then by
kind and category value: `<in|out> <kind>/<category> <amount> (<n> entries)`. (5) when till entries > 0: `Till cash
booked: <t> in <u> entries.` (6) `Counts: none.` or `Counts: <k>: exact <a>, till change <b>, recheck <r>, real gap
<g>; differences sum <D>; <s> booked as corrections.` (7) When at least one night of the range has a `sales` record
of source receipts with `cash_cents` != 0, or a till entry not voided: `Till cash against the POS receipts (cash
paid on the night's receipts, refunds subtracted, tips recorded at the POS included):`, then per such night from
`offset` on: `<date> <Wkd> | POS cash <p>[, not final] | booked <t> | difference <t - p signed>`, or `| booked none
| not booked`, or for a night of source totals `| POS cash not known (imported night totals) | booked <t>`; then
the cut line if cut; last `POS cash <sum> on <k> nights; booked <sum>; difference <D>; <u> nights not booked.`
(`1 night`; over the POS nights of the whole range, whatever `offset`).

Example (invented), `{"from_date":"2026-12-04","to_date":"2026-12-05"}` (night 12-05 final by now, 2.40 more cash
taken in after the booking):

```
Cash ledger from 2026-12-04 to 2026-12-05 (2 nights). Amounts in EUR.
Book balance before 2026-12-04: 1200.00; after 2026-12-05: 1849.30; change +649.30.
In 822.30 in 2 entries; out 173.00 in 4 entries; 1 voided entry not counted.
in income/operations 822.30 (2 entries)
out expense/operations 150.00 (2 entries)
out expense/supplies 18.50 (1 entry)
out correction/count_reconciliation 4.50 (1 entry)
Till cash booked: 822.30 in 2 entries.
Counts: 1: exact 0, till change 1, recheck 0, real gap 0; differences sum -4.50; 1 booked as a correction.
Till cash against the POS receipts (cash paid on the night's receipts, refunds subtracted, tips recorded at the POS included):
2026-12-04 Fri | POS cash 395.00 | booked 395.00 | difference +0.00
2026-12-05 Sat | POS cash 429.70 | booked 427.30 | difference -2.40
POS cash 824.70 on 2 nights; booked 822.30; difference -2.40; 0 nights not booked.
```

### 5.5 `list_cash_counts`

Title `List cash counts`. Flags `MCP_TOOL_READ_ONLY`. Description (exact):

> Lists the cash counts of a range of nights, oldest first: who counted and when, the notes and coins counted, the
> book balance before the count, the difference (counted minus book) with how serious it is, whether it was booked
> as a correction, and the cash put in and taken out since the count before. Give from_date and to_date
> (YYYY-MM-DD, both included, at most 366 nights); to_date defaults to the current night and from_date to 365
> nights before it. Amounts are euro; times are local time. A long answer stops after a whole count and its last
> line gives the offset that continues it. Reads only; changes nothing.

Schema: `from_date`, `to_date` (optional, as 5.2), `offset` (integer 0..512).

Lines: `<k> counts from <from> to <to>. Amounts in EUR.` (`1 count`), or `No counts from <from> to <to>.`; then per
count line C + ` | since count <p>: in <x>, out <y> in <n> entries` (` (<v> voided)` when v > 0), or ` | since the
start: ...` for the first count; the cut line.

Example (invented):

```
2 counts from 2026-11-28 to 2026-12-05. Amounts in EUR.
2026-11-29 count 40: counted 1235.00 = 1x100 + 15x50 + 16x20 + 6x10 + 1x5 | book 1216.00 | difference +19.00 (10.00 to 50.00: recheck the payouts and storno receipts) | by Boris Kolev 2026-11-30 04:20 | difference booked as entry 396 | since count 39: in 980.00, out 1102.00 in 9 entries
2026-12-05 count 41: counted 1849.30 = 4x100 + 20x50 + 21x20 + 2x10 + 1x5 + coins 4.30 | book 1853.80 | difference -4.50 (within 10.00: till change) | by Ana Petrova 2026-12-06 03:55 | difference booked as entry 407 | note: coins in the bar drawer not counted | since count 40: in 1022.30, out 403.50 in 9 entries (1 voided)
```

### 5.6 `add_cash_entry`

Title `Add a cash entry`. Flags 0 (writes, not idempotent: every call adds). Description (exact):

> Records one movement of the club's cash: cash put in (direction in) or taken out (direction out), for example
> till takings, a supplier or a crew member paid in cash, a cash refund, or cash moved to or from the owner or a
> bank. Needs direction, amount (euro, at most two decimals, at most 20000), counterparty (who paid or was paid,
> or where the cash went; at most 32 bytes: about 16 Cyrillic or 32 Latin letters) and note (what it was for; at
> most 768 bytes). date (YYYY-MM-DD, the night it belongs to; a night runs from noon to noon) defaults to the
> current night. kind defaults to income for in and expense for out; give refund for cash given back to a guest,
> transfer for cash moved to or from the owner, a staff member's own money or a bank (category owner_transfer,
> staff_advance or pass_through), correction to book a count difference by hand (category count_reconciliation),
> opening only as the very first line of an empty ledger. category defaults to operations; an expense may also be
> supplies, materials, delivery_handling, supplier_delivery or transport_waste. till (door or bar) marks income
> taken from that till. The entry goes after every line already booked for its night. It is refused when that
> would put it before a cash count of a later night, unless before_count is true; before_count true also puts it
> before the first count of its own night (for a payout forgotten before that count). The answer then shows how
> each count's difference changed. To correct an entry, void it with void_cash_entry and call this with
> replaces_entry_id: every field not given is copied from the voided entry. The change is immediate and lives only
> in this system. Entries are never edited or deleted.

Schema:

```json
{"type":"object","properties":{
 "direction":{"type":"string","enum":["in","out"],"description":"in: cash put into the club's cash; out: cash taken out. Required unless replaces_entry_id is given."},
 "amount":{"type":"number","minimum":0.01,"maximum":20000,"description":"Euro, at most two decimals, for example 45.50. Required unless replaces_entry_id is given."},
 "counterparty":{"type":"string","description":"Who paid or was paid, or where the cash went; 1 to 32 bytes. Required unless replaces_entry_id is given."},
 "note":{"type":"string","description":"What it was for; 1 to 768 bytes. Required unless replaces_entry_id is given."},
 "date":{"type":"string","description":"The night as YYYY-MM-DD; default the current night."},
 "kind":{"type":"string","enum":["income","expense","refund","transfer","correction","opening"],"description":"Default income for in, expense for out."},
 "category":{"type":"string","enum":["operations","supplies","materials","delivery_handling","supplier_delivery","transport_waste","staff_advance","owner_transfer","pass_through","count_reconciliation"],"description":"Default operations (count_reconciliation for a correction)."},
 "till":{"type":"string","enum":["door","bar"],"description":"Income taken from this till."},
 "replaces_entry_id":{"type":"integer","minimum":1,"maximum":6144,"description":"A voided entry this one enters again; fields not given are copied from it."},
 "before_count":{"type":"boolean","description":"true to allow the entry before a cash count, which changes that count's difference."}},
 "additionalProperties":false}
```

Resolution: with `replaces_entry_id` (which must name an entry: argument error otherwise), each absent field among
date, direction, amount, kind, category, till, counterparty and note is copied from that entry (its note only when
complete); otherwise direction, amount, counterparty and note are required. Then the kind, category and till
defaults and checks of 5.1, the date (not after the current night). Submits one `ledger.add_entry`
(`recorded_by` = caller, `recorded_utc` = now, `BEFORE_COUNT` when `before_count` is true, `note_len` = the note's
bytes) and, after `ledger.entry_added`, the note's parts in order (`textparts_make`, field 1, owner the new id),
stopping at the first part that is not answered by `ledger.text_set`.

| outcome | first line | `is_error` |
|---|---|---|
| `entry_added` | `Added entry <id>.`, or `Added entry <id>; it replaces voided entry <r>.` | false |
| `BEFORE_COUNT` | `Refused: an entry for night <date> would come before count <c> of <count date> and change its difference; give before_count true if that is intended. Nothing changed.` | true |
| `NOT_VOIDED` | `Refused: entry <r> is not voided; void it first with void_cash_entry. Nothing changed.` | true |
| `ALREADY_REPLACED` | `Refused: entry <r> was already replaced by entry <m>. Nothing changed.` | true |
| `NOT_EMPTY` | `Refused: an opening balance can only be the first line of an empty cash ledger. Nothing changed.` | true |
| `FULL` | `Refused: the cash ledger is full (6144 entries); nothing changed.` | true |
| `TEXTS_FULL` | `Refused: the cash ledger's text space is full; give a shorter note or counterparty. Nothing changed.` | true |
| other rejection | `Refused: the entry is not valid (reason <code>); nothing changed.` | true |
| submit not OK | `Not added: the change could not be recorded.` (only line) | true |

After an added entry: line E of the new entry; the changed-count lines; `Warning: the note was not recorded
completely; the entry stands and shows "note incomplete".` when a part failed; `Book balance now: <b> EUR.`; the
warning of 5.1.

Example (invented), `{"direction":"out","amount":18.5,"counterparty":"Lemon Stall","note":"lemons and limes for
the bar","category":"supplies","date":"2026-12-04"}`:

```
Added entry 401.
2026-12-04 entry 401: out 18.50 | expense/supplies | Lemon Stall | balance 1181.50 | by Ana Petrova 2026-12-04 19:05 | note: lemons and limes for the bar
Book balance now: 1181.50 EUR.
```

A forgotten payout before a count (invented, after the example of 5.2), `{"direction":"out","amount":6,
"counterparty":"Boris Kolev","note":"card tips paid out in cash","date":"2026-12-05","before_count":true}`:

```
Added entry 408.
2026-12-05 entry 408: out 6.00 | expense/operations | Boris Kolev | balance 1847.80 | by Ana Petrova 2026-12-07 15:02 | note: card tips paid out in cash
Count 41 of 2026-12-05: difference now +1.50 (within 10.00: till change); it was -4.50. Its correction entry 407 (out 4.50) still stands; void it if the difference is now explained.
Book balance now: 1843.30 EUR.
```

### 5.7 `void_cash_entry`

Title `Void a cash entry`. Flags `MCP_TOOL_DESTRUCTIVE`. Description (exact):

> Voids one entry of the cash ledger: it stays listed, marked VOIDED with who voided it, when and why, and no longer
> counts in the balance. Give entry_id (from list_cash_ledger) and reason (at most 52 bytes: about 26 Cyrillic or
> 52 Latin letters). Voiding an entry that lies before a cash count changes that count's difference and needs
> before_count true; the answer shows how each count's difference changed. A void cannot be undone; to enter the
> entry again with the right values call add_cash_entry with replaces_entry_id, which copies every field not
> given. The change is immediate and lives only in this system.

Schema: `entry_id` (integer 1..6144, required), `reason` (string, required), `before_count` (boolean).

Submits one `ledger.void_entry` (`voided_by` = caller, `voided_utc` = now).

| outcome | first line | `is_error` |
|---|---|---|
| `entry_voided` | `Voided entry <id>.` | false |
| `ALREADY_VOIDED` | `Refused: entry <id> is already voided (by <person> <time>: <reason>); nothing changed.` | true |
| `BEFORE_COUNT` | `Refused: entry <id> lies before count <c> of <date>; voiding it changes that count's difference. Give before_count true if that is intended. Nothing changed.` | true |
| `FULL` | `Refused: the list of voided entries is full (512); nothing changed.` | true |
| `TEXTS_FULL` | `Refused: the cash ledger's text space is full; give a shorter reason. Nothing changed.` | true |
| other | `Refused: the void is not valid (reason <code>); nothing changed.` | true |
| submit not OK | `Not voided: the change could not be recorded.` | true |

After a void: line E; the changed-count lines; `Book balance now: <b> EUR.`; `To enter it again with the right
values, call add_cash_entry with replaces_entry_id <id>.`; the warning.

Example (invented), `{"entry_id":404,"reason":"wrong amount"}`:

```
Voided entry 404.
2026-12-05 entry 404: VOIDED, was out 60.00 | expense/operations | DJ Example | balance 1496.50 | by Boris Kolev 2026-12-06 03:10 | voided by Ana Petrova 2026-12-06 03:40: wrong amount | note: set fee
Book balance now: 1496.50 EUR.
To enter it again with the right values, call add_cash_entry with replaces_entry_id 404.
```

Then `{"replaces_entry_id":404,"amount":70}` answers `Added entry 405; it replaces voided entry 404.`, the line of
entry 405 as in 5.2 and `Book balance now: 1426.50 EUR.`

### 5.8 `record_cash_count`

Title `Record a cash count`. Flags 0. Description (exact):

> Records a count of the club's cash and compares it with the book balance; the difference (counted minus book) is
> always shown. Book the night's takings and payouts first: the count is compared with every entry booked so far
> and goes after them; it is refused when the ledger already has lines for a later night. Give the counted notes
> and coins as pieces, an object from denomination in euro (500, 200, 100, 50, 20, 10, 5, 2, 1) to the number of
> pieces (0 to 9999), plus coins (euro, other coins, at most two decimals), or give only total (euro) when the
> pieces were not counted; at most 100000 in all. date (YYYY-MM-DD) is the night whose cash is counted and defaults
> to the current night (a night runs from noon to noon, so a count at 05:00 belongs to the night before).
> book_difference (default true) also books the difference as a correction entry, so the book follows the counted
> cash from here on; give false to leave the book as it is, for example while payouts are still being collected. A
> note (at most 768 bytes) is optional. The change is immediate and lives only in this system.

Schema:

```json
{"type":"object","properties":{
 "date":{"type":"string","description":"The night as YYYY-MM-DD; default the current night."},
 "pieces":{"type":"object","properties":{"500":{"type":"integer","minimum":0,"maximum":9999},"200":{"type":"integer","minimum":0,"maximum":9999},"100":{"type":"integer","minimum":0,"maximum":9999},"50":{"type":"integer","minimum":0,"maximum":9999},"20":{"type":"integer","minimum":0,"maximum":9999},"10":{"type":"integer","minimum":0,"maximum":9999},"5":{"type":"integer","minimum":0,"maximum":9999},"2":{"type":"integer","minimum":0,"maximum":9999},"1":{"type":"integer","minimum":0,"maximum":9999}},"additionalProperties":false,"description":"Pieces counted per denomination in euro."},
 "coins":{"type":"number","minimum":0,"maximum":100000,"description":"Euro in coins not given as pieces."},
 "total":{"type":"number","minimum":0,"maximum":100000,"description":"The counted euro, when no pieces are given; with pieces it must match."},
 "book_difference":{"type":"boolean","description":"Default true: book the difference as a correction entry."},
 "note":{"type":"string","description":"Optional, at most 768 bytes."}},
 "additionalProperties":false}
```

Resolution: pieces or coins given: `HAS_PIECES`, counted = their sum (total, if also given, must match); only
total: counted = total. Submits one `ledger.record_count` (`recorded_by` = caller, `counted_utc` = now, `SETTLE`
unless `book_difference` is false), then the note's parts (field 2, owner the new count id).

| outcome | first line | `is_error` |
|---|---|---|
| `count_recorded` | `Recorded count <id>.` | false |
| `COUNT_NOT_LAST` | `Refused: the cash ledger already has lines for a later night (up to <last night>); a count can only go at the end. Nothing changed.` | true |
| `FULL`, counts full | `Refused: the list of cash counts is full (512); nothing changed.` | true |
| `FULL`, entries full | `Refused: the cash ledger is full (6144 entries), so the difference cannot be booked; record the count with book_difference false. Nothing changed.` | true |
| `BAD_AMOUNT` with a difference above the limit | `Refused: the difference (<\|D\|>) is larger than one entry may be (20000.00); record the count with book_difference false. Nothing changed.` | true |
| `TEXTS_FULL` | `Refused: the cash ledger's text space is full; record the count without a note. Nothing changed.` | true |
| other | `Refused: the count is not valid (reason <code>); nothing changed.` | true |
| submit not OK | `Not recorded: the change could not be recorded.` | true |

After a count: line C; then `Booked the difference as correction entry <e>: <in|out> <|D|>; the book now follows
the count.`, or `The count matches the book; nothing to book.`, or `The difference was not booked; the book stays
at <B>.`; the note warning as in 5.6; `Book balance now: <b> EUR.`; the warning.

Example (invented), `{"date":"2026-12-05","pieces":{"100":4,"50":20,"20":21,"10":2,"5":1},"coins":4.3,"note":"coins in the
bar drawer not counted"}`:

```
Recorded count 41.
2026-12-05 count 41: counted 1849.30 = 4x100 + 20x50 + 21x20 + 2x10 + 1x5 + coins 4.30 | book 1853.80 | difference -4.50 (within 10.00: till change) | by Ana Petrova 2026-12-06 03:55 | difference booked as entry 407 | note: coins in the bar drawer not counted
Booked the difference as correction entry 407: out 4.50; the book now follows the count.
Book balance now: 1849.30 EUR.
```

### 5.9 `book_till_cash`

Title `Book a night's till cash`. Flags 0. Description (exact):

> Books the cash of one night's point-of-sale (POS) receipts into the cash ledger as one income entry for both
> tills: the cash paid on the night's completed receipts, refunds subtracted, tips recorded at the POS included.
> Give date (YYYY-MM-DD, the night). A night that is not final yet is booked with the receipts taken in so far, and
> the answer says so. Refused when that night already has till cash booked (void that entry first) and for nights
> that have only imported night totals; nothing is booked for a night without POS cash. The entry goes after every
> line already booked for its night; before_count works as in add_cash_entry. The change is immediate and lives
> only in this system; it changes neither the POS nor the income figures.

Schema: `date` (string, required), `before_count` (boolean).

Steps: r = `sales_night(night)`. No record or source none: `Nothing booked: night <date> has no POS receipts.`
(`is_error` false). Source totals: `Refused: night <date> has only imported night totals (bar and door), no cash
figure; add its till cash with add_cash_entry. Nothing changed.` `cash_cents` <= 0: `Nothing booked: the POS
receipts of night <date> have no cash to book (cash <c>, card <k>).` (false). `ledger_till_entry` != 0: `Refused:
the till cash of night <date> is already booked as entry <e> (in <amount>); void that entry first to book it again.
Nothing changed.` Cash above 20000.00: `Refused: the POS cash of night <date> (<c>) is more than one entry may hold
(20000.00); add it with add_cash_entry in parts. Nothing changed.` Otherwise one `ledger.add_entry`: in, the cash,
kind income, category operations, till both, counterparty `POS cash`, note `Cash of <receipts + refunds> POS
receipts of night <date>, refunds subtracted, tips recorded at the POS included.` + ` Night not final: receipts taken
in up to <time of sales_taken_up_to>.` when `sales_night_final` is false; then its parts. Rejections as in 5.6.

Answer: `Booked entry <id>: in <amount> from the POS cash of night <date> (<Wkd>).`; when not final `The night is
not final yet: receipts taken in up to <time>; later receipts are not included.`; line E; the changed-count lines;
`Book balance now: <b> EUR.`; the warning.

Example (invented), `{"date":"2026-12-05"}` at 2026-12-06 03:50:

```
Booked entry 406: in 427.30 from the POS cash of night 2026-12-05 (Sat).
The night is not final yet: receipts taken in up to 2026-12-06 03:41; later receipts are not included.
2026-12-05 entry 406: in 427.30 | income/operations | till both registers (POS) | POS cash | balance 1853.80 | by Ana Petrova 2026-12-06 03:50 | note: Cash of 97 POS receipts of night 2026-12-05, refunds subtracted, tips recorded at the POS included. Night not final: receipts taken in up to 2026-12-06 03:41.
Book balance now: 1853.80 EUR.
```

## 6. Who may do what

No roles (ruling): everyone signed in may call every tool. Nothing is anonymous: every entry and count carries the
caller and the call time, every void the person, time and reason, and `root` adds `CLUB_CALLED` to every write.
The checks that the staff tool left to the owner (a line before a count) need the explicit `before_count` instead.
Imported lines carry person 0 and show `imported`.

## 7. Import of the existing history

### 7.1 Commands

The private converter (a later task) reads the ledger and counts files and writes one file of 96-byte command
records for `clubd import` (header: type id, version 1, the rest zero; payload as in 3.1). In file order:

1. One `ledger.put_imported_entry` for the opening balance: kind opening, category operations, direction in,
   night = the first row's date, key 0, amount = (first row's `balance_eur` - its `amount_eur`) in cents; omitted
   when that is 0; the converter stops when it is negative.
2. Per row, in file order: a checkpoint row gives a `ledger.put_imported_count`, any other row a
   `ledger.put_imported_entry`; then the record's note as `ledger.put_text` parts (field 3 or 4, owner night and
   key, `textparts_make`). The ids are not needed, so nothing depends on the ledger having been empty.

### 7.2 Mapping

- night = the row's `date` as a night; `import_key` = the row's 1-based position among the rows of the same date
  in file order (`seq` is not used: one date repeats it); at most 255 rows a date.
- entries: direction `in` / `out`; amount = |`amount_eur`| in cents, exactly from the text; kind and category by
  name (3.2; any other value stops the converter); till `bar` when kind is income and the counterparty starts with
  `bar cash`, `door` when it starts with `door cash`, else none (the labels the staff tool writes); counterparty
  as is (at most 32 bytes); `PROVISIONAL` when `confidence` is `provisional`; note = the row's note with line
  breaks turned into spaces (at most 768 bytes). Any text over its limit, or a combination refused by
  `ledger_combination_ok`, stops the converter with the row named.
- a row (not a checkpoint) whose `balance_eur` equals the balance of the row before while its amount is not 0 did
  not pass through the cash: it is imported with amount 0 and its note starts `not in the cash: <amount> EUR; `.
- checkpoints: counted = `balance_eur` in cents; `SETTLE` always (the file's later rows start from the counted
  cash); `PROVISIONAL` from `confidence`; pieces from the counts file when its rows for that date have one `TOTAL`
  equal to the counted amount and the date has one checkpoint: each denomination row into `pieces`, a `coins` row
  into `coins_cents`, `HAS_PIECES`; otherwise only the total. Note = `counted by <counterparty>: ` + the row's note.
- `confidence` survives only as the provisional flag; `balance_eur` is not imported, it is the check.

### 7.3 Checks

1. Before writing the file the converter simulates the ledger: book = opening; an entry adds its signed amount
   (0 for the rows of the second rule); a checkpoint compares and then sets book = counted (its correction). For
   every row, book must equal `balance_eur` in cents; a mismatch stops the converter naming the row. This proves
   the mapping reproduces the file's own balance column under 4.1 and 4.2.
2. The import must print `rejected 0`, and `facts appended` must equal the converter's own count (entries,
   counts, corrections for checkpoints with a difference, text parts).
3. Importing the same file again prints `facts appended 0, rejected 0`.
4. Afterwards `list_cash_ledger` over the imported nights shows every imported line as `imported (row <date>
   #<key>)` with its balance; the converter's verify mode compares those balances (for a checkpoint: the counted
   amount and the balance of its correction line, or the book when the difference was 0) with `balance_eur`.

### 7.4 Cut-over

The import runs once, right after the registry change is deployed and before anyone writes to the cash ledger
with the tools; from then on the staff tool no longer writes the ledger and counts files (the lead's and owner's
step). An import after tool use is refused where it would change a count (`BEFORE_COUNT`, `COUNT_NOT_LAST`), which
is the safe side.

## 8. Tests

**ledger** (wave2 section 9): layout of every payload, record, view and both slices; `ledger_types` passes
`ev_table_check`; the module validates in `hub`; names to values and back for every kind and category and an unknown
one; every cell of the combination table (table-driven over 2 x 6 x 10 x 4) and the default category; reactor per
command with one test per rejection reason in check order and one "first failure wins"; position: an entry at the
end of its night, an entry for an earlier night refused `BEFORE_COUNT`, accepted with the flag and placed before
the later count, the flag on a night with a count placing it before that night's first count, the flag on a night
without counts changing nothing, a count at the end, `COUNT_NOT_LAST`, two counts on one night, a correction right
after its count; balances with voided entries; void: twice, before a count with and without the flag, the voids
table full; replacement: `UNKNOWN`, `NOT_VOIDED`, `ALREADY_REPLACED`, `replaced_by` set; counts: `book_cents`,
settle with D > 0, D < 0, D = 0 (one fact), no settle, pieces and coins summing and not, pieces without
`HAS_PIECES`, a difference above the limit, the entries table full with and without settle; texts: parts in order,
out of order, beyond `note_len`, a last part leaving the note short, `note_len` 0, unknown owner, restart of an
incomplete note at part 0, a 768-byte Cyrillic note in its parts, a complete note sent again (nothing) and changed
(`TEXT_DONE`), imported owners (fields 3 and 4) resolved to fields 1 and 2 in the fact; import: first put, same
again (no fact, slice byte-identical), changed (`IMPORT_CHANGED`), key 0 only for an opening, `NOT_EMPTY`, an
imported count with its correction (`IMPORTED | FROM_COUNT`), same again; capacity: entry 6,144 accepted and 6,145
refused, counts 512/513, voids 512/513, the last pool byte used and one more refused; each fold rule including a
fact applied twice and an id gap; every selector with order, `skip`, `cap`, `matched` and bad input; count views
(`previous`, since figures excluding the previous correction); totals per cell with voided entries left out; till
cash and till entry; space; replay (all facts of a mixed history into zeroed slices give the same bytes of both);
an invented history shaped like the real one (an opening, a repeated `seq` date, a pass-through row imported as
0, two counts on one night, provisional rows) whose selector balances equal its invented balance column; one test
through the real runtime with `ledger_module`.

**ledgertool**: every argument error of 5.1 and each tool's order of checks; each answer row of 5.6 to 5.9 with a
fake sink (rejections, submit failure, a part refused mid-note); the examples of 5.2 to 5.9 checked whole with the
same invented data; defaults of dates; filters and the `F` text; voided, replaced, imported, provisional and
correction lines; paging at the 24,000-byte budget with `offset` continuing exactly and the last line; changed-count
lines (one, none, more than 16); replacement copying every field and a given field overriding; `book_till_cash` for
no record, imported totals, no cash, already booked, not final and final; the nearly-full warning at its edge;
`bind` with each slice missing; a `c_fuzz` target driving all eight tools with arbitrary and templated JSON that
checks every call returns, writes valid UTF-8 lines and stays within the budget.

## 9. Implementation tasks

| task | paths | depends on |
|---|---|---|
| T260-ledger | `systems/club/money/ledger/**` | kit, `lib/ds/textparts`, `lib/fmt/eutime` (all merged) |
| T260-ledgertool | `systems/club/money/ledgertool/**` | T260-ledger merged; `sales`, `people`, `lib/fmt/mcp` flags (merged) |
| T260-registry | `systems/club/root/app/src/registry.c`, `systems/club/root/app/BUCK`, the root tests that pin the registry or the server instructions | both merged; appends `ledger_module` to `app_modules` and `ledgertool_toolset` to `app_toolsets` at the end (ruling 18); checks the slices still fit `APP_SLICE_BYTES` |
| T260-import (private) | the private repository, a stdlib Python converter | the headers here (fixed); runs after T260-registry is deployed (7.4) |

The headers are the contract; each module task writes its sources, tests and `README.md`. T260-ledgertool may add
working-memory fields to `ledgertool_ctx_t` (ruling 33), nothing else.

## 10. Departures and notes for the lead

- Wave2 3 "who and when": person and time are in the payloads because the selectors and every tool line show them
  per entry, count and void; `CLUB_CALLED` is not in any slice.
- Entries are not "set" facts: `add_entry` always adds. Only the imports are idempotent puts.
- The text slice is 1.1 MB (justified in 4.3). The core slice is 259,088 bytes, under 256 KiB.
- The staff tool's refusal of a second count on one date is dropped (the history has two counts on one date). Its
  "ask the owner" refusal becomes `before_count`.
- `mcp_tool_t` tables stay empty in the stub (`n_tools` 0); the descriptions above are exact.

## 11. Open questions (with recommendations)

1. **Book the difference by default?** The staff tool anchors every count, even an open one with a large gap.
   Recommended: yes, `book_difference` defaults to true, because it keeps each count's difference to its own period;
   the correction is a visible entry and can be voided.
2. **Backdating before a count** needs `before_count` from anyone. Recommended: accept; with no roles it is the only
   honest middle between "nobody" and "silently".
3. **Bar and door till cash apart.** The staff tool booked them as two rows; `sales` keeps cash for the whole night
   only, so `book_till_cash` books one entry (`till both`) and manual entries may still name a till. Recommended:
   accept now; if the owner wants them apart, a later `sales` task adds cash per register (a new fact version) and
   `book_till_cash` books two entries.
4. **Crew payouts.** The staff tool's `crew` booked cash payouts per role and the labour cost. Here payouts are
   ordinary entries with the person as counterparty; `shifts` has pay but not whether it was paid in cash. Left out
   on purpose. Recommended: a later `book_shift_pay` once `shifts` records cash or bank per shift.
5. **What could not be mapped.** The pass-through row whose money never touched the cash (imported as 0 with its
   amount in the note); the calendar-day dates of the older rows (imported as nights unchanged, some one night late);
   the free-text "expected ... variance ... CLOSED" content of old count notes (kept as text; the new count derives
   it); amounts owed to staff ("owed back") which the history tracks only in notes. Recommended: accept.
6. **Left out on purpose:** Z reports and fiscal reconciliation, bank and card accounts, the pending / commit
   workflow (writes here are immediate; mistakes are voided), a clear-all or delete, editing in place, roles.
7. **Two tills or one cash?** The history treats all club cash (tills, a drawer, the owner's pocket) as one book.
   Recommended: one book, as now; a till field marks takings only.
8. **Cut-over timing** (7.4) is the lead's to schedule with the owner, together with retiring the staff tool's
   `ledger`, `count`, `income` and the cash part of `crew`.
9. **Voiding a count.** Not provided: a wrong count stays listed and a new count follows it; its correction entry
   can be voided. Recommended: accept; add `void_cash_count` only if the staff ask for it.
