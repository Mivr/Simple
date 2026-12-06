# books view_devices

A pure, stateless view module. It turns the answers of the `ask_devices` tools (12 to 15) into the old closetool reply texts,
byte for byte. It holds no state, takes no tick and uses no scratch. It reads `books.fiscal`, `books.months` and
`money.sales_shared` and emits one `call.reply` per answer.

## What is mine

- `books.answered_devices` for tools 12 `list_fiscal_devices`, 13 `set_fiscal_device`, 14 `submit_fiscal_report`,
  15 `get_fiscal_month`.
- Outcomes: tools 12 and 15 READ; tool 13 DONE, UNCHANGED, REFUSED (refusal 1 label taken, 2 serial taken); tool 14 DONE,
  UNCHANGED, REFUSED (refusal 3 printed only). BAD_ARGUMENTS and BROKEN apply to all four tools (the tail plus a newline, as
  an error; an empty tail gives "the month-end tools are not available."). Any other combination, a missing read, a text length
  unlike the tail, or a `month_day` outside the calendar gives the broken text.
- Not mine, answered with the broken text, never silence (`view_devices_broken_test`): tools 10, 11, 19, 20 (`view_status`), 16, 17 (`view_pnl`),
  18 (`view_export`), 0 to 4 and 21 and up (`view_lines`), 5 to 9 (`view_match`).

## Choices

- A refusal ends ". Nothing changed." when its words hold a semicolon (reasons FIXED, CLOSED, PERSON_DECIDED, and NOT_ACTIVE
  when the label holds one), else "; nothing changed.". Tool 13 prints a refused person-decided report as a payments, printed one.
- The VAT of a register from its groups comes from `fiscal_register_groups_vat` in `fiscal`; the comparison from
  `fiscal_compare_of`, a device check from `fiscal_device_check_of`; a waiver is a live mark with action WAIVE (`monthend_mark_of`).
- The listing counts the devices walked; a given month lists that month, otherwise the month asked and the two before it.
  A day inside a month is taken as its first.
- Labels, serials and memory are clamped to their rooms (16); an empty label prints "device N". Since T649f the label,
  the words, the rate and the both-held text come from `books_labels`, with the facts `fiscal_device_label`, `fiscal_reports_held` and
  `monthend_fiscal_waived`; dates, counts and amounts come from `lib/view/words` (T701b).

## Tests and fuzz

Directed tests in `tests/`: list, set, report, month, broken (ownership, reads, odd combinations), stored (over-long lengths,
counts past the caps, extreme figures). The fuzz `view_devices_fuzz` builds a random small book (devices, reports of both
currencies and sources, receipts, a waiver, sometimes damaged lengths) and random answers, and compares the module byte for byte
with a plain-C model of the full reply text of the four tools (`tests/view_devices_model*.c`, which never calls the module;
it reads facts through `fiscal` and `monthend` only). One input in 64 goes through the event kit. Repeat a run with:

    setarch -R <binary> -seed=1 -runs=200000 -reload=0

(about 25 seconds). `tests/mutate.sh <worktree>` applies twelve mutations one at a time, runs the tests and the fuzz,
restores `src/` and prints `git status`; every mutant is killed by both. The journal and waiver mutants left with the code (T649f):
`books_labels/tests/mutate.sh` covers the first as `printed_journal` and `monthend/tests/mutate.sh` the second as `waive_action`.
Both still fail this view's directed tests when applied where the code now lives; the waiver mutant never failed this fuzz (before
or after T649f), as the fuzz seeds WAIVE marks only.
