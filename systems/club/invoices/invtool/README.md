# invtool: the tools of the invoices subsystem

The tool module of `invoices`: nine MCP tools over the `invoices` state module that let the invoice agent add Drive
files, submit what it read from them, and let a person list, check, correct, link to a payment or mark the invoices.
The contract is `plan/wave3/invoices.md` section 5 (with `plan/wave3.md` row 8b and the tool rules of
`plan/wave2.md`); this file records the result and what was decided where the contract is silent.

## Toolset

`invtool_toolset` = `"invoices"`, the tools in this fixed order, `sizeof(invtool_ctx_t)`, `bind`. Through the family
layer (`plan/wave3/families.md`) each tool is an action of the `invoices` family; the layer strips `action`.

| # | tool | title | flags |
|---|---|---|---|
| 0 | `submit_invoice_file` | Submit an invoice file | `MCP_TOOL_IDEMPOTENT` |
| 1 | `list_invoice_files_to_read` | List invoice files to read | `MCP_TOOL_READ_ONLY` |
| 2 | `submit_invoice_reading` | Submit what was read from an invoice file | `MCP_TOOL_IDEMPOTENT` |
| 3 | `list_invoices` | List invoices | `MCP_TOOL_READ_ONLY` |
| 4 | `get_invoice` | Get one invoice | `MCP_TOOL_READ_ONLY` |
| 5 | `correct_invoice` | Correct an invoice | 0 |
| 6 | `link_invoice_payment` | Link an invoice to its payment | 0 |
| 7 | `unlink_invoice_payment` | Unlink an invoice from its payment | `MCP_TOOL_DESTRUCTIVE` |
| 8 | `mark_not_an_invoice` | Mark a file as not an invoice | `MCP_TOOL_DESTRUCTIVE` |

`bind(ctx, env)` zeroes the context, copies `*env` and takes `INVOICES_SLICE`, `INVOICES_TEXTS_SLICE`,
`LEDGER_SLICE`, `LEDGER_TEXTS_SLICE`, `CLUB_SLICE_PEOPLE` and `PAYREQ_SLICE` with `club_slice`; the payment request
status is read with `payreq_status` through `ctx.requests`. It is false, with the context zeroed, for a NULL `ctx`
or `env`, a NULL `env->call` and any missing slice. "Now" is `env.call->now_utc`, the caller `env.call->person`.

## Limits

| what | value |
|---|---|
| one answer | at most `INVTOOL_TEXT_BUDGET` 24,000 bytes; a list stops after a whole line, keeping `INVTOOL_NOT_SHOWN_RESERVE` 128 bytes, the bytes of its warnings and, for `list_invoices`, the totals |
| totals | reserve `max(INVTOOL_TOTALS_RESERVE 4096, the measured totals)`; `INVTOOL_GROUPS_CAP` 512 supplier groups kept, `INVTOOL_GROUPS_SHOWN` 30 shown |
| ids read per selector call | 8192 (`ctx.ids`) |
| cash candidates | `INVTOOL_CANDIDATES` 5, nearest date first |
| facts read back per command | `INVTOOL_FACTS_CAP` 4 (`ctx.facts`) |
| dates | `YYYY-MM-DD`, 2000-01-01 to 2099-12-31 |
| warnings | below `INVTOOL_NEARLY_FULL_PERCENT` 10 % free of files, IBANs or text bytes |

The fixed numbers in descriptions and schemas are pinned with `_Static_assert` in `src/invtool.c`.

## Text

Every line ends with LF. Times are local `YYYY-MM-DD HH:MM` (`lib/fmt/eutime`, `CLUB_UTC_OFFSET_S`), money has two
decimals, a minus sign when negative and the currency code; a BGN amount is followed by its euro value in brackets.
A currency not read is `(currency not read)`, an unknown code its three digits. A person is `people_name`, or
`person <id>` when that is empty. The file line (`F`) and the invoice line (`L`), the state, pay and due texts, the
check lines, the `Refused: ` texts and the warnings are the contract's, word for word; the examples of the
contract are tested whole.

## Arguments

Checked in this order, each failure one line with `is_error` true and nothing submitted: `arguments: give a JSON
object.` (absent arguments count as `{}`), `unknown argument: <name>.`, each argument in schema order (`<arg>: give
…`), then `the invoice list is not available.` when the context is not bound. Numbers are read from the number text.
Codes (EIK, VAT number, IBAN, BIC) lose their spaces and are upper-cased before their checks. Unknown keys are
refused, so a caller (such as the family layer) must strip keys of its own, like `action`.

## Decisions where the contract is silent

- A zero amount, day or method in `get_invoice` shows `not read`.
- A confidence is shown only when above 0 and the field was not corrected.
- `Read by local models…` is shown only when the reader state is read.
- A refusal prints only its first line.
- The nearly-full warning follows an answered write only (or parts sent for a known file).
- Other mark refusals say `Refused: the mark is not valid (reason N)`, like the other tools.
- The totals reserve is measured, because 30 groups can exceed 4,096 bytes; suppliers beyond 512 groups are summed
  in the total but not grouped.
- `No files waiting to be read.` is used also when `include_unreadable` is set.
- Paid totals sum only records that have a euro amount.
- Link and mark warn when their note or reason was not recorded completely.
- A dead link to any request that is not live shows `was cancelled`.
- Unknown argument names are cut to 64 bytes on a character boundary, control bytes shown as `?`.

## Layout

- `invtool.h`: the public header (fixed). `src/invtool_internal.h`: what the sources share.
- `src/invtool.c` (bind, the toolset, shared lookups), `src/invtool_table.c` (descriptions, schemas, tool table).
- Helpers: `invtool_put.c`, `invtool_money.c`, `invtool_args.c`, `invtool_values.c`, `invtool_codes.c`,
  `invtool_values_send.c`, `invtool_submit.c`, `invtool_state.c`, `invtool_line.c`, `invtool_checks.c`,
  `invtool_cash.c`, `invtool_review.c`, `invtool_totals.c`.
- Tools: `invtool_file.c`, `invtool_waiting.c`, `invtool_reading.c`, `invtool_list.c`, `invtool_get.c`,
  `invtool_fields.c`, `invtool_correct.c`, `invtool_link.c`, `invtool_unlink.c`, `invtool_mark.c`.
- `tests/itfx.h`, `tests/itfx.c`: a hub of people, sales, cardpay, alerts, payreq, ledger and invoices with invented
  people, suppliers (checksum-valid EIKs and IBANs), files, cash entries and payment requests; a sink that can fail
  the n-th submit, forge a rejection or silence and refuse the n-th text part.
- Tests: `invtool_table_test` (toolset, flags, exact descriptions and schemas, bind), `invtool_args_test`,
  `invtool_examples_test` (the contract's examples, whole), `invtool_file_test`, `invtool_reading_test`,
  `invtool_list_test`, `invtool_get_test`, `invtool_correct_test`, `invtool_link_test`, `invtool_text_test`.
  `invtool_fuzz` (`c_fuzz`): input bytes as the arguments of every tool, raw, as one key's value or in templates,
  over a seeded store reset every 96 records; every call returns a non-empty answer of valid UTF-8 within 24,000
  bytes that ends with LF.
