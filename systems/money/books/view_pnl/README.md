# books view_pnl

A pure, stateless view module. It turns the answers of tools 16 `set_supplier_class` and 17 `get_month_pnl` on
`books.answered_pnl` into the old `closetool` reply texts, byte for byte. It holds no state and takes no tick. It reads, in this
order, `books.months`, `books.book`, `books.matches`, `books.fiscal`, `money.ledger_shared`, `money.invoices`,
`money.sales_shared`, `money.venue`, `money.bank` and a 2,048-byte scratch (512 invoice numbers), and emits one `call.reply`
per answer.

## What is mine

- `books.answered_pnl` for tool 16 and tool 17 only. The other `ask_close` tools belong to others: `view_devices` owns 12 to 15,
  `view_status` 10, 11, 19 and 20, `view_export` 18. A tool outside 16 and 17 is answered with nothing for every outcome
  (`view_pnl_basic_test`).
- Tool 16: DONE, UNCHANGED (printed as a plain reply) and REFUSED (an error); the tail must be an EIK of 9 or 13 digits and
  `supplier_class` at most 9.
- Tool 17: READ with an empty tail, `view` 1 to 3 (accounting, real, both) and a first of a month inside the books years.
- BAD_ARGUMENTS and BROKEN print the tail plus a newline as an error; an empty tail gives the broken text. Any other
  combination, a missing read or scratch, a `text_bytes` that is not the tail length, or a tail that does not fit gives
  "the month-end tools are not available.\n" as an error.

## Choices

- Every read is required, so the old "Not available: <module>." lines cannot occur; a missing read gives the broken text.
- There is no text budget. A reply that does not fit the text limit is flagged overflow, which Front reports as an internal
  failure, as the old text buffer did (`view_pnl_stored_test`).
- A refusal always ends "; nothing changed." because none of its words holds a semicolon: BAD_FIELD, FULL, else "the change is
  not valid (reason N)".
- Purchases per class, fee-invoice money from the recon members, sales sources per register and the dedupe of unclassified EIKs
  against the scratch were `closetool`'s own logic and stay here. Month rules come from `monthcheck`:
  `monthcheck_invoice_counted` (read, not proforma, `monthcheck_invoice_month_issued` is the month: tax day, else issued
  day; neither gives month 0, which is no month) selects purchases, fee invoices and "Not counted"; the issued month alone
  gives the closed months of a class change (ruling BT2).
- A stored class above the last class is read as none (a stored-values rule, `monthend_class_held` since T649f). Sums saturate at the 64-bit ends.
- The first line says "figures changed since" when `monthcheck_check` reports the month changed after its close.

## Tests and fuzz

Directed tests are in `tests/`: basic (ownership, text, broken), class (replies and refusals), month (the old worked example,
three views), notes (each note and each row), stored (extreme stored values and overflow). The fuzz `view_pnl_fuzz` builds a
small random world and random answers and compares the module byte for byte with a plain-C model of the full reply text; the
model never calls the module. One input in 64 goes through the event kit. Repeat a run with:

    setarch -R <binary> -seed=1 -runs=200000 -reload=0 -rss_limit_mb=2048

(about 3 minutes). `tests/mutate.sh <worktree>` applies each mutation one at a time, runs the tests and the fuzz, restores
`src/` and prints `git status`. The stored-class mutant left with the class fact (T649f): `monthend/tests/mutate.sh` covers it
as `class_past_last`.
