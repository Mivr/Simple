# ledger: the club's cash book

The cash ledger state module of the `money` subsystem. It keeps the club's cash as an append-only list of entries
(cash put in or taken out, in euro cents) and counts (a physical count of the cash), turns `ledger.*` commands into
facts and folds the facts into two slices. Pure: no allocation, no globals, no recursion, no I/O, no clock. The
contract is `plan/wave2/ledger.md` sections 3 and 4 and `plan/wave2.md` sections 3, 5, 9 and 11.

Words: a **night** is `eutime_night(utc, CLUB_UTC_OFFSET_S)`, valid from 10957 (2000-01-01) to 47481 (2099-12-31).
A **line** is an entry or a count. The **book balance** after a line is the sum of `+amount` (in) and `-amount`
(out) over the entries not voided at or before that line; it is never stored. The **difference** of a count is
counted minus the book balance just before it, and is always computed from the book as it is now.

## Rules that hold the money right

- Nothing is ever edited or deleted. A void marks an entry `VOIDED`; it stays listed and counts for nothing. A void
  cannot be undone; a replacement is a new entry with `replaces` set, at most one per voided entry.
- Balances, totals and differences are selectors over the live entries; `book_cents` on a count is only what the
  book said when the count was recorded.
- A count with `SETTLE` and a difference D != 0 is followed by an explicit correction entry (kind `correction`,
  category `count_reconciliation`, `FROM_COUNT`), in for D > 0 and out for D < 0, placed right after the count.
- A count goes at the end: it is refused (`COUNT_NOT_LAST`) when a count or an entry not voided exists on a later
  night. A voided entry never blocks a count (ruling 39): the count goes after every line of its night and so
  before voided entries of later nights, which count for nothing in its book or difference. An entry or a void
  that would come before a count is refused (`BEFORE_COUNT`) unless the command carries `BEFORE_COUNT`; imports can
  never carry it.
- An import (`put_imported_entry`, `put_imported_count`) is keyed by night and import key; the same row again
  produces no fact, the same key with other content is `IMPORT_CHANGED`. Key 0 is only for the opening balance.
- Amounts are 32-bit cents within limits (entry 1 cent to 20,000.00, imported entry from 0, count 0 to 100,000.00,
  a settled difference at most 20,000.00 either way); every sum is 64-bit, so a full ledger of the largest entries
  (122,880,000.00) is exact. A balance may go negative.

## Event types (version 1; commands `EV_EPHEMERAL`, facts `EV_DURABLE`)

| id | name | payload |
|---|---|---|
| 0x0520 | `ledger.add_entry` | `ledger_entry_t` (72) |
| 0x0521 | `ledger.put_text` | `textparts_part_t` (72) |
| 0x0522 | `ledger.void_entry` | `ledger_void_t` (72) |
| 0x0523 | `ledger.record_count` | `ledger_count_t` (72) |
| 0x0524 | `ledger.put_imported_entry` | `ledger_entry_t` |
| 0x0525 | `ledger.put_imported_count` | `ledger_count_t` |
| 0x0560 | `ledger.entry_added` | `ledger_entry_t` |
| 0x0561 | `ledger.text_set` | `textparts_part_t` |
| 0x0562 | `ledger.entry_voided` | `ledger_void_t` |
| 0x0563 | `ledger.count_recorded` | `ledger_count_t` |
| 0x0564 | `ledger.rejected` | `ledger_rejected_t` (16) |

Payload offsets are pinned in `ledger.h` and in `tests/ledger_layout_test.c`. Text fields of `put_text`: 1 entry
note and 2 count note (owner `club_id_from_u32(id)`), 3 and 4 the same for imported rows (owner bytes 0..3 the
night, 4..7 the import key, 8..15 zero). `text_set` always carries field 1 or 2 and the id owner.

## Reactor `ledger_react`

Reads `LEDGER_SLICE` and `LEDGER_TEXTS_SLICE`, emits at most 2 facts, which keep the command's `corr` and `mono_ms`.
A wrong type row or version, a fact and NULL arguments produce nothing. Checks run in the order of the contract,
section 4.1; the first failure emits `ledger.rejected` with one of the 15 reasons:

| command | reasons, in check order |
|---|---|
| `add_entry` | BAD_FIELD, BAD_NIGHT, BAD_AMOUNT, UNKNOWN / NOT_VOIDED / ALREADY_REPLACED (`replaces`), NOT_EMPTY, BEFORE_COUNT, FULL, TEXTS_FULL |
| `put_imported_entry` | BAD_FIELD, BAD_NIGHT, BAD_AMOUNT, (same row: nothing) IMPORT_CHANGED, NOT_EMPTY, BEFORE_COUNT, FULL, TEXTS_FULL |
| `void_entry` | BAD_FIELD, UNKNOWN, ALREADY_VOIDED, BEFORE_COUNT, FULL, TEXTS_FULL |
| `record_count` | BAD_FIELD, BAD_NIGHT, BAD_AMOUNT, COUNT_NOT_LAST, FULL (counts), BAD_AMOUNT / FULL (settling), TEXTS_FULL |
| `put_imported_count` | as `record_count`, with (same row: nothing) / IMPORT_CHANGED after BAD_AMOUNT |
| `put_text` | BAD_FIELD, UNKNOWN, TEXT_ORDER (no note), (complete: same part nothing) TEXT_DONE, TEXT_ORDER |

The rejection's `id` is what the command names: `replaces` for `add_entry`, the entry for `void_entry`, the
resolved (or, when unknown, the given) owner for `put_text`, else 0. `night` is as received (0 for `void_entry`
and `put_text`), `field` is the received text field, `import_key` is as received (the owner's key for an imported
text part).

Position of a new line (one function, `ledger_entry_position`, used by reactor and fold): a count and an entry
without the flag go after every line of nights up to their night; an entry with `BEFORE_COUNT` goes directly before
the first count of its night when that night has one; a correction goes directly after its count. Lines are thus
always ordered by night.

Text parts: part 0 of an incomplete note restarts it (ruling 34); a later part must follow the one before with the
same part count and fit `note_len`; a last part must complete exactly `note_len` bytes. A note is complete when
`textparts` says so and its length is `note_len`.

## Folds

`ledger_fold` (core, `LEDGER_SLICE`) and `ledger_texts_fold` (texts, `LEDGER_TEXTS_SLICE`) follow section 4.4 of the
contract. In addition, the core fold refuses (counts in `n_rejected`) an `entry_added` whose direction, kind,
category and till are not an allowed combination or whose night or amount is out of range, and a `count_recorded`
whose night or counted amount is out of range, so selectors never index outside their tables. The text fold treats
a part equal to the last part it applied, or to the same part of a complete note, as nothing, and refuses any other
part for a complete note: a complete note is never restarted. Every state fact applied twice equals once; a
`rejected` fact is a counter and counts each time. A replay of the facts into zeroed slices gives the same bytes.

## Slices

| slice | type | bytes | holds |
|---|---|---|---|
| `LEDGER_SLICE` (`CLUB_SLICE_MONEY + 2`) | `ledger_slice_t` | 259,088 | 6,144 entry records, 512 counts, 512 void records, the order of 6,656 lines |
| `LEDGER_TEXTS_SLICE` (`CLUB_SLICE_MONEY + 3`) | `ledger_texts_t` | 1,132,560 | text refs and a 1 MiB append-only pool: counterparty then note per entry, count notes, void reasons |

Ids are table index + 1. `order` holds an entry index, or `LEDGER_ORDER_COUNT_BASE` + a count index. Full tables
refuse new commands (`FULL`, `TEXTS_FULL`); a full table never loses a line.

## Selectors

As section 4.5 of the contract: records by id, imported rows by night and key, texts, `ledger_balance`,
`ledger_balance_after`, `ledger_lines` (paged by `skip`, `cap` and `matched`, filtered by kind, category and
direction bit sets, counts only with `with_counts`), count views (previous count, book, difference, and the
entries since the previous count with its own correction left out), `ledger_totals` per direction, kind and
category, till cash per night and `ledger_space`. NULL or bad arguments give the failure value of the contract;
pointers stay valid until the slice is next folded.

## Cost

A command costs a binary search of the order and one backward scan to the last count; an imported row adds a scan
of the entries for its key. A fact inserts into the order with one `memmove` of at most 6,655 two-byte lines.
Balances, views and totals are one pass over the lines or entries.

## Layout

- `ledger.h`: the public contract (fixed).
- `src/ledger_types.c` type table and `ledger_module`; `src/ledger_names.c` names and the combination table;
  `src/ledger_check.c` field checks; `src/ledger_order.c` positions and balances over the order;
  `src/ledger_react*.c` the reactor; `src/ledger_fold.c`, `src/ledger_texts_fold.c` the folds;
  `src/ledger_select.c`, `src/ledger_lines.c`, `src/ledger_counts.c`, `src/ledger_totals.c`, `src/ledger_texts.c`
  the selectors.
- `tests/lgfx.*`: fixtures (invented counterparties, notes and amounts). `tests/lgmodel.*`: an independent model
  of the book (linear placement, direct sums) for `ledger_property_test`, which runs long random sequences of
  entries, voids, replacements, counts with and without correction and shuffled imports with repeats, and compares
  order, every running balance, count differences and every per-cell total at several nights.
  `ledger_import_test` imports an invented history shaped like the real one and checks its balance column;
  `ledger_live_replay_test` builds a log shaped like the live one (opening, 270 rows, 21 counts, 16 corrections,
  two entries added and voided) and checks that it folds to the books and differences it was recorded with;
  `ledger_voided_line_test` covers voided entries against the count rules;
  `ledger_rx_test` runs the module through `lib/rt/rx` with `RX_VERSIONS_BY_CALL` and through `hub`.
