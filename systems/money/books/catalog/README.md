# money.books catalog

The subsystem catalog of the `books` subsystem of the `money` system (scope 5, kinds from 20,480; slot 5 of Money, fixed
from phase 3). Contract: `plan/wave5/port.md` sections 4.1 (the catalog part), 4.5 (books row and its conversation), 7.2
(books kinds), D8, D9, D10, D12, D13, D33, D34, D35, D40, D50 and the T640a–e row of section 11.4. The modules of
T647a–e, T648a–e and T649a–f are built on it.

The old books subsystem has four event modules (`bankbook`, `recon`, `fiscal`, `monthend`) and two tool families
(`books` from `booktool`, `monthend` from `closetool`). By D34 the family of an old fact becomes the first word of its
entry (`fiscal.device_set` is `books.fiscal_device_set`). Requests and answers are named after the action; a
`monthend` action's request starts with `monthend_`.

| Index | Entries | Border | What |
|---|---|---|---|
| 0 to 17 | `books.bankbook_*` (6), `books.recon_*` (4), `books.fiscal_*` (3), `books.monthend_*` (5) | external | the 18 old stored facts (7.2), the texts joined into tails |
| 18 to 31 | `set_account`, `submit_statement`, `submit_lines`, `suggest`, `apply_suggestions`, `match`, `unmatch`, `void`, `monthend_confirm`, `monthend_set_device`, `monthend_submit_fiscal_report`, `monthend_set_supplier_class`, `monthend_close`, `monthend_reopen` | internal | typed requests (D8), each starting with `call_request` |
| 32 to 38 | `answered_lines`, `answered_batch`, `answered_match`, `answered_status`, `answered_pnl`, `answered_devices`, `answered_export` | internal | the closing answers, one per view (D35); `answered_batch` is the second kind of `view_lines` |
| 39 | `books.raise_refused` | internal | `monthcheck`'s own answer to a routed refusal of its `notify.raise` (D13, D40) |
| 40 to 43 | `clock.tick`, `call.asked`, `call.reply`, `declare.row` | library | listed once, in that library order |

`call.request_2`, `endpoints.verdict` and `notify.*` are in `money.foreign` (T650a), not here.

## Facts

The old payloads of `systems/club/books/*/*.h`, field for field, less the "when this happened" fields that 4.10 removes
(`bankbook.void`, `recon.member`, `recon.dissolve`, `monthend.mark`, `monthend.close`, `monthend.reopen` `decided_utc`);
the fold reads `head->time_us` instead. `command` of a rejected fact is `request` (`BOOKS_REQUEST_*`, the request kind
the old command maps to: put_account 1, put_statement 2, put_line and put_text 3, recon add_member and its note 5,
dissolve and its text 6, void 7, mark 8, put_device 9, put_report 10, put_class 11, close 12, reopen 13). The `id` of a
rejected fact is `subject`, the `id` of a voided fact `target` (the house rule bans two-letter names). Inline `char`
arrays stay arrays (iban, label, serial, memory, notes of `monthend`, eik).

Texts that the old code sent as `textparts` follow their record as its tail (D10, 7.2):

- `bankbook_line_set`: `name_len`, `reference_len`, `party_account_len` are the three parts, in that order.
- `recon_member_added`: `note_len` is the note of the match; it travels once, on the first member of its match.
- `recon_dissolved`: `reason_len` is the dissolve reason.
- `bankbook_text_set`, `recon_text_set`: a text that changes alone (the converter's "sequence alone").

A text that could not be stored (a cut sequence) has length 0 and its bit in `text_missing` (D12: line bit 1 name, 2
reference, 4 party account; member and dissolve 1); the view prints the old words.

## Requests and answers

A request carries what the `ask` module read, after the state lookups the old tool made before submitting (an account
label is its id, a device label its id, the plan of a match its members): `account` 0 in `set_account` and `device` 0 in
`monthend_set_device` mean add, and `given` says what a change sets. `submit_lines` carries its lines as records of 376
bytes (`books_line_put`, the texts inline), so one request holds 50 lines with every text at its longest: 18,840 bytes
(D9; `fifty_lines_fit_one_request`). `match` carries its plan as records (`books_match_member`, at most 32) and the note
inline. The six text answers share one 120-byte layout (`books_answered`): `call_request`, `outcome`
(`BOOKS_OUTCOME_*`), the fields any of their views prints (a view leaves the others 0) and a text tail of at most 4,096
bytes for the argument error text, the internal-failure text or the user text the reply echoes. `answered_batch` closes
a `submit_lines` that reached its handler, with one 24-byte result per line (outcome, reason, the text that stopped and
why, the line id, day and amount the reply prints), at most 50.

## Ranges (D33)

- Facts bound what the old reactors accepted: ids (account 1..16, statement 1..1024, line and match 1..16,384, device
  1..8), enumerations, text lengths, flags and the old reject codes. Days, amounts, files and persons have no range:
  a fold or handler checks every value in code (D41), since a stored record is checked for layout only.
- Requests bound what the `ask` module lets through: days 2000-01-01..2099-12-31 (10,957..47,481; 0 where a day is
  optional), line amounts to 1,000,000.00, offsets, counts and lengths.
- `raise_refused.kind` is one of the five books notification kinds of `monthcheck` (0x1001..0x1005, the old values).

## Tool rows

`books_table` (`declare_table`, tool rows only) holds the 21 tools of the old `booktool` and `closetool` toolsets,
books first, each in toolset order, byte for byte. `books_rows` is exported with `BOOKS_TOOLS` (ruling AT1); the rows
are the `initial` content of Money's books `declare.rows` instance (T650b). `tool_rows_equal_golden_books` and
`tool_rows_equal_golden_monthend` compare them with `tools/parity/golden/rows/{books,monthend}.txt`.

## `clock.wake`

`clock.wake` (`BOOKS_CLOCK_WAKE` 20524, index 44) is appended after the last entry, so no kind listed before it moves;
`clock.tick` is now 16 bytes (`at_s`, `asked_s`), so its line and the head of `books.lock` changed and the lock was
produced again with `tools/evlock.py write`. `tests/books_wake_test.c` checks both against
`tests/books_before_wake.lock`, this catalog's lock before the wake (`no_listed_kind_moves`,
`every_listing_lock_is_produced_again`). No module emits or folds the wake yet.

## Files

| File | Content |
|---|---|
| `books_limits.h` | limits, enumerations, old codes |
| `books_facts.h`, `books_calls.h` | the payload structs with their size assertions |
| `books_catalog.h` | kinds, counts and the declarations |
| `books_bankbook_entries.c`, `books_month_entries.c` | the fact entries (bankbook; recon, fiscal, monthend) |
| `books_request_entries.c`, `books_monthend_entries.c` | the request entries of the two families |
| `books_answered_entries.c` | the answers and `raise_refused` |
| `books_catalog.c`, `books_table.c` | the entry list and catalog; the tool rows |
| `books.lock` | produced by `python3 -I -B tools/evlock.py write systems/money/books/catalog` |
| `tests/books_kit.c` | payload builder and a standard-C model of the layout and value checks, records included |
| `tests/*_test.c` | lock, catalog, shapes, values, one test per entry (facts, calls, raise), tool rows |
| `tests/books_values_fuzz.c` | fuzz of `evcat_layout` and `evcat_values` on the 40 own entries against the model |
