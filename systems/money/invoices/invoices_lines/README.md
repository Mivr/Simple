# money.invoices invoices_lines

The one place where Money's invoice lines are written: a BU1 helper library (ruling BU1, `plan/wave5/rulings.md`): no glue file, no
`ev_module`, no state, and only modules of the `invoices` subsystem and tests depend on it. Its users are `view_list` (T646d) and
`view_files` (T646e); `tools/evborders.py` gives it the place kind `helper` and checks that. Both call it, so a line, a check or a warning has one text and one code. Contract: the coordinator's
ruling on T646e, "one rule in one place".

## Contract

Every function writes through `rows` (`lib/view/rows`) into the builder it is given and reads the records of the four selectors
through an `invoices_lines_world`: `money.invoices`, `money.ledger_shared`, `money.bank`, `money.venue` and the local day. The
caller builds the world from its own reads; the library keeps nothing. Stored values may be anything (T1): every index, reference,
day, time, amount and enumeration is bounds-checked, days and times are clamped to 1970-01-01 to 2199-12-31 and a code outside its
table is printed as a number or not at all.

| Group | Functions |
|---|---|
| numbers and sums | `seconds_of`, `add`, `put_count`, `put_number`, `put_id` |
| dates, times, money | `put_date`, `put_time`, `put_cents`, `put_euro`, `put_currency`, `put_amount`, `put_hex` |
| user text | `put_user`, `put_or`, `put_person`, `put_field_names`, `text`, `text_missing`, `put_note`, `put_text_field`, `put_code` |
| names | `field_name`, `method_name`, `kind_name` (the shared `money_invoices_kind_name`: NULL pointer and length 0 for kind 0 and past the table), `mime_name`, `currency_code`, `missing_bit`, `text_limit`, `incomplete_fields` |
| payment | `link_of`, `request_status`, `entry_live`, `pay_state`, `put_request_word`, `put_state`, `put_pay`, `put_due` |
| lines | `put_file_line`, `put_invoice_line` |
| checks and warnings | `put_checks`, `put_warning`, `warning_bytes`, `put_iban_warning` |

All names carry the prefix `invoices_lines_`. The shape and key numbers of the rows (`INVOICES_LINES_SHAPE_*`, `INVOICES_LINES_KEY_*`)
and the limits are in the header.

## Choices

- The ruling says "a `core_buf`"; the helpers write through `rows`, as every view module does, so the library takes a `rows` builder.
- The helpers were copied into `view_list` and `view_files` and were identical apart from the name prefix; `view_list` had two more
  functions (`add` and `put_request_word`), which every caller may now use.

## Tests

`invoices_lines_format_test` (counts, dates, times, amounts, hex, persons, field names, names), `invoices_lines_line_test` (invoice,
file and state lines, the pay and due words) and `invoices_lines_checks_test` (checks and warnings). The bench in `tests/` stages the
four selectors directly and renders a draw function through `rows`. The views keep their own integrated tests and fuzz.

## Mutation check

`tests/mutate.sh <worktree>` (`ONLY=<regex of names>` picks some) applies five guard mutations one at a time, runs the tests of this
package, and restores `src/`: the nearly-full threshold (the integer comparison `<=` is an equivalent mutant: 8,192 is not a multiple of 10), the hex nibble, the overdue boundary, the
field-name separator and the cancelled request word. Each must be killed by a directed test. The singular-count mutant left with the
count formatter (T701a): `lib/view/words/tests/mutate.sh` covers it as `noun one for zero`.
