# money.books ask_close

The `books.ask_close` module of the `books` subsystem of Money: the argument checks of the old `closetool`
(`systems/club/books/closetool`), the month-end group of the books family, over the month-end table `books.months`
(`monthend`), the bank book `books.book` (`bankbook`), the fiscal book `books.fiscal` (`fiscal`) and the shared
selector `money.invoices`. Contract: `plan/wave5/port.md` row T648e (of T648c–e), D8, D24, D28 and T1; the house
choices of `ask_lines` (T648c) and `ask_match` (T648d).

## Which tools are whose

The books family has 21 tools (`BOOKS_TOOLS`). Three asks share them, and each tool has exactly one ask:

| Tools | Ask | Group |
|---|---|---|
| 0 to 4 | `ask_lines` | bank lines (`accounts` to `lines`) |
| 5 to 9 | `ask_match` | matching (`suggest_matches` to `void_bank_entry`) |
| 10 to 20 | `ask_close` | month end (`get_month_status` to `reopen_month`) |
| 21 to `CALL_TOOL_MAX` | `ask_lines` | none: answered `BROKEN` |

`tests/ask_close_family_test.c` proves it by name (`the_three_asks_answer_every_books_tool_once`,
`a_tool_past_the_table_has_one_answer`): it delivers every tool from 0 to `CALL_TOOL_MAX` to the three handlers and
checks that exactly the ask of the table answers.

## Contract (D8)

The module handles one kind, `call.asked`, and reads four selectors in this order: `books.months`, `books.book`,
`books.fiscal`, `money.invoices`. It holds no state; its scratch is `ask_close_scratch` (a 256 KiB arena for the
argument reader and a 4 KiB text buffer: 266,240 bytes). Each call of one of its tools ends in exactly one output:

| Tool | Answer kind | Accepted |
|---|---|---|
| 10 `get_month_status` | `books.answered_status` | `READ`: `month_day`, `month_given` |
| 11 `confirm_month_item` | `books.answered_status` | `books.monthend_confirm` |
| 12 `list_fiscal_devices` | `books.answered_devices` | `READ`: `month_day` (this month by default), `month_given` |
| 13 `set_fiscal_device` | `books.answered_devices` | `books.monthend_set_device` |
| 14 `submit_fiscal_report` | `books.answered_devices` | `books.monthend_submit_fiscal_report` |
| 15 `get_fiscal_month` | `books.answered_devices` | `READ`: `month_day`, `month_given` |
| 16 `set_supplier_class` | `books.answered_pnl` | `books.monthend_set_supplier_class` |
| 17 `get_month_pnl` | `books.answered_pnl` | `READ`: `month_day`, `month_given`, `view` 1 to 3 |
| 18 `export_month` | `books.answered_export` | `READ`: `month_day`, `month_given` 1, `part` 1 to 6, `offset` |
| 19 `close_month` | `books.answered_status` | `books.monthend_close` |
| 20 `reopen_month` | `books.answered_status` | `books.monthend_reopen` |

A `READ` answer carries what the view needs to render the old reply from the selectors; the view (T649) renders it.
A refused call answers `BAD_ARGUMENTS` with the old error text, without its line break, in the tail.

## Order of checks

1. An envelope out of range (tool above `CALL_TOOL_MAX`, a reserved byte, a caller, system or slot out of range,
   `args_bytes` above `CALL_ARGS_MAX`) is dropped with no output; so are tools 0 to 9 and 21 and above.
2. As the old tool, the stores are checked before the arguments: a missing read, a missing or short scratch, a tail
   whose length is not `args_bytes`, arguments that are not one JSON object, or a reader that fails without a text
   answer `BROKEN` with "the month-end tools are not available.".
3. Unknown argument names: "unknown argument: NAME.", the name shown as `ask_lines` shows it.
4. Each field in the old order, the first failure wins:
   - `month`: "give a month as YYYY-MM." or "give a month that has started." (against the call's local day);
     required for `export_month`, `close_month` and `reopen_month`.
   - `confirm_month_item`: `month`, `item` (required), `mark`, `account` (label or id from the book), `device` (label
     or id from the fiscal book), `kind`, `note`; then the mark against the item, account only to waive statements,
     device only to waive fiscal, kind only with device, the note required to waive and not with withdraw.
   - `set_fiscal_device`: `device`, `label`, `vendor`, `register`, `mirror`, `pos_register`, `serial`,
     `fiscal_memory`, `from_date`, `to_date` (`""` clears it). A new device then needs label, vendor, register,
     mirror, serial and from_date, a POS register with mirror pos and none with mirror none, and mirror pos only
     for register door or bar. A change needs label, pos_register, from_date or to_date, and pos_register only on a
     mirrored device.
   - `submit_fiscal_report`: `device` (required), `month`, `kind` (required), `source`, `currency`, `figures` (the
     names of the kind), `other_groups` (only with kind vat), `first_z`, `last_z` (not below `first_z`), `z_count`
     (at most `last_z - first_z + 1` when `last_z` is given), `file_id` (a file of `money.invoices`, not with source
     zsum), `review`, `checked`.
   - `set_supplier_class`: `eik` (valid check digits), `class`. `get_month_pnl`: `month`, `view`.
     `export_month`: `month`, `part` (required), `offset` 0 to 65535. `reopen_month`: `month`, `reason` (required,
     1 to 56 bytes).

## Refusals from state (D28)

The old tool looked these up before it submitted, so no rejected fact is stored for them; each answers `REFUSED`
with no words (the view words it):

| Tool | When | Fields |
|---|---|---|
| `set_fiscal_device` | a change of vendor, register, mirror, serial or fiscal memory | `reason` `BOOKS_FISCAL_REJECT_FIXED`, `device` |
| `set_fiscal_device` | another device has the label | `refusal` 1 (`ASK_CLOSE_REFUSAL_LABEL_TAKEN`), `subject` the other device, `device`, `added`; tail the label |
| `set_fiscal_device` | another device has the serial on overlapping days | `refusal` 2 (`ASK_CLOSE_REFUSAL_SERIAL_TAKEN`), as above; tail the serial |
| `submit_fiscal_report` | source zsum for a device mirrored through the POS | `refusal` 3 (`ASK_CLOSE_REFUSAL_PRINTED_ONLY`), `device`, `report`, `report_source`, `month_day` |
| `export_month` | the month is not closed | `reason` `BOOKS_MONTHEND_REJECT_NOT_CLOSED`, `month_day`, `part`, `offset` |
| `reopen_month` | the month is not closed | `reason` `BOOKS_MONTHEND_REJECT_NOT_CLOSED`, `month_day`, `reopens`; tail the reason, as `monthend` answers |

The other refusals (a closed month, a month not ready to close, a device not in use, a report already checked, a
bad date order) are the domain modules' (`monthend`, `monthcheck`, `fiscal`).

## The requests

- `monthend_confirm`: the month (last month by default), the item, the mark, `subject` the account or else the device
  (0 for none), `report` the kind (0 for both), the note inline.
- `monthend_set_device`: only what was given. `given` marks label, pos_register, from_date and to_date; vendor,
  register and mirror are 0 when not given; the serial and fiscal memory are upper-cased, their length 0 when not
  given. `fiscal` merges a change over the held device.
- `monthend_submit_fiscal_report`: the figures in cents (amounts) and hundredths (rates); `figures_given` has bit 0
  to 4 for the amounts and 5 to 8 for the rates given; `review` bit `1 << n` per figure; `flags` checked and other
  groups; currency 978 (EUR, the default) or 975 (BGN).
- `monthend_set_supplier_class`: the EIK and the class (0 for none). `monthend_close`: the month.
  `monthend_reopen`: the month and the reason inline.

## The day

Today is the call's local day (`eutime_local_day`, UTC+2) kept within 2000-01-01 and 2099-12-31; an unknown or
early time counts as 2000-01-01, so the default month is never before 2000-01, as in `ask_lines`.

## Stored values (T1)

Every count read from a selector is clamped by its owner's reader (`fiscal_device`, `bankbook_account`,
`money_invoices_exists`, `monthend_month_closed`); a stored label, serial or memory length past its room counts as
the room.
