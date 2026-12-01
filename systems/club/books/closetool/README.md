# closetool: the `monthend` tool family

The month-end checklist, fiscal devices and reports, supplier classes, the profit and loss, the accountant's package
and the close: toolset `monthend`, exposed by the root as the actions of the `monthend` family. The contract is
`plan/wave4/close.md` section 6 (rules of `plan/wave4.md` sections 8 and 16). Nothing here moves money: the commands
are `monthend.mark`, `close`, `reopen`, `put_class` and `fiscal.put_device`, `put_report`.

| # | tool | action | flags | does |
|---|---|---|---|---|
| 0 | `get_month_status` | `status` | read-only | the nine checklist steps of a month with the first gap of each |
| 1 | `confirm_month_item` | `confirm` | idempotent | confirms a manual step, waives a computed one, or withdraws either |
| 2 | `list_fiscal_devices` | `devices` | read-only | devices and the reports held for three months (or `month`) |
| 3 | `set_fiscal_device` | `set_device` | 0 | adds a device or changes its label, POS register or days |
| 4 | `submit_fiscal_report` | `submit_fiscal_report` | idempotent | records a payments or VAT report, printed or summed |
| 5 | `get_fiscal_month` | `fiscal` | read-only | reports against receipts per register, devices outside the mirror |
| 6 | `set_supplier_class` | `set_supplier_class` | idempotent | sets or removes the expense class of an EIK |
| 7 | `get_month_pnl` | `pnl` | read-only | profit and loss, view accounting, real or both |
| 8 | `export_month` | `export` | read-only | one CSV part (or the manifest) of a closed month, in pages |
| 9 | `close_month` | `close` | 0 | closes a ready month from the 8th of the next and stores its figures |
| 10 | `reopen_month` | `reopen` | destructive | reopens a closed month with a reason |

## Context and slices

`closetool_ctx_t` holds the bound `club_env_t`, `invoice_requests` (its status wraps `payreq_status`) and the working
memory of one call: the `monthcheck` inputs and checklist, the figures, the fiscal comparison and device checks, the
register months, one page of row ids and the facts of one submit. Nothing large lives on a stack frame. Without
`MONTHEND_SLICE` every tool answers `the month-end tools are not available.` (`is_error` true) before reading its
arguments. Another missing slice makes the steps it gives `unknown (<module> not available)` in status, and the
other answers leave its part out with the line `Not available: <module>.`.

## Arguments and answers

Arguments are checked in schema order before anything is submitted, one error line each (`arguments: give a JSON
object.`, `unknown argument: <name>.`, then the texts of close.md 6.1). A change is one command through
`club_submit`; the answer is read from its facts: the expected fact, `MONTHEND_REJECTED` or `FISCAL_REJECTED` with
the reason words of 6.1, or no fact (`Unchanged`). A failed submit answers `Not <done>: the change could not be
recorded.`. Every answer stays within `CLOSETOOL_TEXT_BUDGET`; long exports end with `<k> more rows not shown; call
again with offset <n>.`.

## Choices where the contract leaves room

- Status follows `monthcheck`: a computed step before its target day reads `not yet`, so the 6.2 example's steps 4
  and 5 read `not yet (target 2026-12-09)`; `<k> steps open` counts every step 1..8 neither done nor waived.
- `account` and `device` are accepted with `withdraw` too, to name the waiver being withdrawn.
- `fiscal_memory` `""` means none; `serial` and `fiscal_memory` are upper-cased. A change naming only `serial` (no
  label, POS register or day) is the argument error `device: give ...`; with one of those it is the `FIXED` refusal.
- `Unchanged: <eik> (<supplier>) is already <class>.` names the class asked for. A supplier whose invoices have no
  supplier text reads `no name read`.
- Profit and loss: sales net of VAT per register is `B + V + G - VAT` of `fiscal_register_month` (group A is the
  tips line, outside VAT); the sales note lists bar, door, other. Purchases are net euro by tax event date, credit
  notes negative, class `fees` left to the fee line. Card income received by the bank is the `cardpay` nights of the
  month (till and other sources); the receipts side is the card payments of the `sales` nights.
- Export: the `files` part names statements (and their source files), printed fiscal reports and the counted
  invoices of the month; the extension comes from the source path (letters and digits, at most 8), else from the
  mime type. `bank_lines` prints the booked day as `value` when the line has none, the live match ids joined by a
  space, and an own transfer as `own transfer <account>` when the other side is within 7 days, else `in transit`.
  `purchases.paid_by` is `bank` or `cash` from the live match money, else `request`, `cash` or `elsewhere` from the
  invoice. The manifest's closing is the latest statement overlapping the month; `IBAN none` and `statements none |
  no closing` when absent. Its `Part files` count is the rows of that part (the 6.9 example's 151 cannot follow from
  its own 142 invoices, 2 statements and 2 scans; the test prints 146).

## Layout

`src/closetool_serve.c` opens a call (slices, caller, today); `closetool_args.c`, `_lookup.c`, `_device_args.c`,
`_report_args.c`, `_figures.c` read arguments; `closetool_submit.c` and `_words.c` submit and word the outcome;
`closetool_text.c` and `_page.c` print amounts, dates and pages; one file per action (`_status.c` with `_gap.c`,
`_confirm.c`, `_devices.c` with `_device_text.c`, `_set_device.c`, `_report.c`, `_fiscal.c` with `_register.c`,
`_class.c`, `_pnl*.c`, `_export*.c`, `_close.c`); `closetool_docs.c` holds the exact descriptions and schemas.

Tests use the fixture library `tests/ctfx*` (a hub with every module the tools read, two people, a fake submit that
can fail, forge a rejection or stay silent) and three invented worlds: `ctfx_november` (the 6.2 to 6.6 examples),
`ctfx_package_ready` (a ready month: the close, manifest and reopen examples and every export part) and the worked
profit and loss of `closetool_pnl_test.c`, checked by hand. `closetool_fuzz` drives all eleven actions with
mutated arguments.
