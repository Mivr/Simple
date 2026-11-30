# ledgertool: the cash ledger tools

The tool module of the cash ledger (toolset `cash`). Eight MCP tools read and write the `ledger` state module of
`money`, and `book_till_cash` reads the night records of `sales`. The contract is `plan/wave2/ledger.md` section 5
with the rulings of `plan/wave2.md` section 11 (12: a read tool declares `MCP_TOOL_READ_ONLY` alone; 13: local
time, refusals start `Refused: `; 16: the text budget; 22: `from_date` / `to_date`; 33: working memory in the
context; 37: the ledger decisions). No allocation, no mutable statics, no recursion; every call works in the
caller's `ledgertool_ctx_t`, which `bind` zeroes and fills with the four slices and the `club_env_t`.

## Tools

| tool | flags | submits |
|---|---|---|
| `list_cash_ledger` | read only | nothing |
| `get_cash_balance` | read only | nothing |
| `get_cash_summary` | read only | nothing |
| `list_cash_counts` | read only | nothing |
| `add_cash_entry` | 0 | `ledger.add_entry`, then the note's `ledger.put_text` parts (field 1, owner the new id) |
| `void_cash_entry` | destructive | `ledger.void_entry` |
| `record_cash_count` | 0 | `ledger.record_count`, then the note's parts (field 2, owner the new count) |
| `book_till_cash` | 0 | `ledger.add_entry` (in, income/operations, till both, counterparty `POS cash`), then its note |

A write submits the record first and its text parts after it, stopping at the first part not answered by
`ledger.text_set`; the answer then warns that the note is incomplete. A write answers with the outcome first and
then the record as it now reads: the entry or count line with the running balance, the counts whose difference
moved (only when `before_count` is true, up to `LEDGERTOOL_COUNTS_COMPARED` counts from the entry's night on), the
book balance now and the nearly-full warning. A refusal is one line, `is_error` true, and changes nothing.

## Text

- Lines end with `\n`; no answer is longer than `LEDGERTOOL_TEXT_BUDGET` (24,000) bytes. Listing tools stop after a
  whole line, keep `LEDGERTOOL_NOT_SHOWN_RESERVE` bytes, and write `<n> more lines not shown; call again with offset
  <m> to see them.` before their closing line (`nights` in the summary's till list, `counts` in `list_cash_counts`).
- Amounts are euro with two decimals and no separator; differences are signed. Dates `YYYY-MM-DD`, times local
  `YYYY-MM-DD HH:MM` (`lib/fmt/eutime`, `CLUB_UTC_OFFSET_S`). A person is `people_name`, else `person <id>`.
- Verdicts: `exact`; up to `LEDGERTOOL_TILL_CHANGE_CENTS` `within 10.00: till change`; up to
  `LEDGERTOOL_RECHECK_CENTS` `10.00 to 50.00: recheck the payouts and storno receipts`; above `over 50.00: a real
  gap, walk the cash path`.
- The nearly-full warning appears when any of entries, counts, voids or pool bytes has less than
  `LEDGERTOOL_NEARLY_FULL_PERCENT` of its capacity free.

## Arguments

Checked before anything is submitted, in this order: `arguments: give a JSON object.`, `unknown argument: <name>.`
(cut to 64 bytes on a character), then each tool's own in schema order (`add_cash_entry` reads
`replaces_entry_id` first). Every refusal names the argument; the texts are those of the contract table in 5.1.

- **Money:** a JSON number whose text is digits with at most one `.` and one or two decimals: no sign, exponent,
  string, comma or currency sign. `amount` is 0.01 to 20000 (`LEDGER_ENTRY_MAX_CENTS`); `coins` and `total` 0 to
  100000 (`LEDGER_COUNT_MAX_CENTS`). Parsing is exact integer arithmetic on the text.
- **Whole numbers** (`offset`, ids, pieces): digits only. **Text:** a JSON string, no byte below 0x20 and no 0x7F,
  length in bytes. **Dates:** `YYYY-MM-DD` between 2000-01-01 and 2099-12-31; a write date also not after the
  current night (for `add_cash_entry` that is checked after the kind, category and till rules, since a date may be
  copied from the replaced entry).
- **Ranges:** at most `LEDGERTOOL_RANGE_MAX_NIGHTS`; `list_cash_ledger` defaults to the last
  `LEDGERTOOL_DEFAULT_NIGHTS` nights up to the current night, `list_cash_counts` to 366 nights. Default dates are
  clamped to 2000-01-01..2099-12-31 when the clock is outside that range.
- **Replacement:** with `replaces_entry_id` every absent field (date, direction, amount, kind, category, till,
  counterparty, and the note when it is complete) is copied from that entry, then the kind rules apply as for a
  new entry.

## Summary details

The till list of `get_cash_summary` lists the nights with POS cash on receipts or a till entry not voided. Nights
of imported night totals show `POS cash not known` and are left out of the closing line's sums, so the closing
difference equals the sum of the differences shown (a night not booked counts as booked 0). The closing line says
so: `POS cash <p> on <k> nights; till cash booked on those nights <b>; difference <D>; <u> nights not booked`, then
`; <i> nights of imported night totals left out` when such nights are listed (`that night` and `1 night` in the
singular). `, not final` is shown for nights of receipts that are not final yet.

## Voids and counts

After a void the last line tells how to enter the entry again: `To enter it again with the right values, call
add_cash_entry with replaces_entry_id <id>.`, or for a till booking (income, till both, as `book_till_cash` makes it)
`To book the till cash of that night again, call book_till_cash with date <date>.`; a voided till entry no longer
counts as booked, so `book_till_cash` books the night again. A voided entry never blocks `record_cash_count`
(ruling 39); `COUNT_NOT_LAST` names the last night with a count or an entry not voided.

## Failure cases

Rejections of `ledger` are answered in plain words as the contract tables 5.6 to 5.9 give them; any other reason
is `Refused: the <entry|void|count> is not valid (reason <code>); nothing changed.` A failed submit is `Not added`,
`Not voided` or `Not recorded`. Without a bound context every tool answers `the cash ledger is not available.`

## Layout

- `ledgertool.h`: the public contract (the context gained no fields).
- `src/ledgertool.c` descriptions, schemas, tool table, `bind`; `src/ledgertool_put.c` text pieces;
  `src/ledgertool_args.c`, `src/ledgertool_names.c`, `src/ledgertool_range.c` argument readers;
  `src/ledgertool_line.c` entry and count lines; `src/ledgertool_find.c` lookups over the lines;
  `src/ledgertool_submit.c` commands, text parts, changed counts, warnings; one file per tool
  (`_list`, `_balance`, `_summary` with `_pos`, `_counts`, `_add` with `_entry_args`, `_void`, `_count`, `_till`).
- `tests/ltfx.*`: a hub over `people`, `sales` and `ledger` with invented people, the toolset bound through a sink
  that can fail a submit or forge a rejection, and a log of the facts. `tests/ltstory.*`: an invented history of
  400 entries and 40 counts and the week of the contract examples. `tests/ledgertool_fuzz.c` drives all eight
  tools with arbitrary and templated JSON and checks that every answer is non-empty, at most 24,000 bytes, valid
  UTF-8 and ends with a line feed.
