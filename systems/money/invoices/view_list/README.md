# money.invoices view_list

The `invoices.view_list` view module of Money: it turns `invoices.answered_list` (T646c) into the old `invtool` reply text for the
tools 3 to 8 (`list`, `get`, `correct`, `link_payment`, `unlink_payment`, `mark_not_invoice`), byte for byte. The reading and file
tools (0 to 2) belong to `view_files` (T646e). Contract: `plan/wave5/port.md` row T646d, D8, D49, D50, T1, and the notes of T642d,
T646a and T646c in `plan/wave5/decisions.md`.

## Contract

The module handles one kind, `invoices.answered_list`, and emits one `call.reply` per answer. It holds no state and takes no
tick. It reads four selectors, `money.invoices`, `money.ledger_shared`, `money.bank` and `money.venue` (the person names of
"corrected by" and "marked by"), and one scratch, `view_list_scratch` (512 supplier groups of 24 bytes, 12,288 bytes). The
filters and the cash candidates are passed by `invoices_ask` as given: the list filter, the payment states, the totals, the
status lines and the cash candidates are computed here from the selectors.

| Outcome | Reply |
|---|---|
| `BAD_ARGUMENTS` | the tail (the old error text) plus a line end, as an error |
| `READ`, `DONE`, `REFUSED` | the old text of the tool; a refusal is an error |
| anything else, a missing selector or scratch, a call that does not agree with its parts | "the invoice list is not available." as an error |

A tool outside 3 to 8, a tail whose parts do not add up, an outcome a tool cannot have (a read from a change tool, a change from
a read tool), a status outside 1 to 4 or dates out of order on `list`, an unknown invoice on `get` or on a change that needs its
record, a refusal reason out of range, a `correct` that changed nothing given, and any nonzero `supplier_bytes` outside `list`
are all answered with the unavailable text, as the old tool would not have produced them.

## Choices

- Stored values may be anything (T1): every record index, text reference, pool offset, day, time, amount and enumeration read from
  `money.invoices`, the ledger, the bank or the venue is bounds-checked first; days are clamped to 1970-01-01 to 2199-12-31, times
  to the same range, sums saturate (`view_list_add`), a text reference past the pool reads as empty, and a stored code outside its
  table is printed as a number.
- The unpaid listing keeps at most 512 supplier groups (the scratch); further invoices still count in the total but not in a group,
  and 30 groups are shown with "N more groups not shown.".
- A page is cut at 24,000 bytes less 128 for the "not shown" line, the totals and the IBAN warning; "call again with offset N"
  names where the next page starts.
- The cash candidates are the 5 live, unlinked cash expense entries of the same amount from 2 days before the issue date to 7
  days after the due date (or the issue date), nearest first.
- A user text is written through `rows_text` under `VIEW_LIST_KEY_TEXT`, as the other view modules write theirs; the `reply` tests
  check that every byte value survives.

## Differences from the old tool

None are intended. The old reading, file and table cases are not here (`view_files`, `invoices_ask` and the catalog rows). The
module is 1,322 lines (it was 1,951 before the line helpers moved to `invoices_lines`) against the 820 of the design estimate: the old texts are many.

## Files

| File | Holds |
|---|---|
| `view_list.h` | the scratch, the shape and key numbers, the tool numbers, the limits and `view_list_module` |
| `src/view_list_glue.c`, `src/view_list_glue.h` | the module descriptor, the reply emit, the four reads and the shared declarations |
| `src/view_list_on.c`, `src/view_list_holds.c` | the plan for an answer: which fill, and whether the answer agrees with itself |
| `src/view_list_list.c`, `src/view_list_filter.c`, `src/view_list_totals.c` | the `list` reply, its filter and its totals |
| `src/view_list_get.c`, `src/view_list_fields.c` | the `get` reply and its fields |
| `src/view_list_change.c`, `src/view_list_refuse.c`, `src/view_list_remove.c` | the changes and their refusals |
| `src/view_list_cash.c` | cash entries and candidates |

## Tests

Nine `c_test` targets (`list`, `get`, `link`, `correct`, `examples`, `reply`, `stored`, `filter`, `module`) run the module in the
evtest kit beside the merged `money.invoices` (the bench in `tests/view_list_bench.c` builds worlds through its real folds), and
call the handlers directly for the paths the kit refuses. The `stored` tests preset counts past the caps, extreme days, times and
amounts, references outside the pool and enumerations outside their names.

## Fuzz

`view_list_fuzz` builds a random world (raw records with extreme values, ledger entries, requests and people, counts at 0, the
cap, cap + 1 and `UINT32_MAX`) and sends structured and broken answers. A plain C model (`tests/view_list_model*.c`), written from
the old texts, never calls the module, and its text must equal the module's byte for byte. Every output is checked with
`evcat_layout` and `evcat_values`. Stored `money.invoices` records with extreme values are folded through that module's own folds
before a call. Most inputs go straight to the handler, the rest through the kit. Repeat a run with:

    setarch -R <binary> -seed=1 -runs=200000 -reload=0 -rss_limit_mb=2048

## Mutation check

`tests/mutate.sh <worktree>` (`ONLY=<regex of names>` picks some) applies ten guard mutations one at a time, runs the tests and
the fuzz binary (`setarch -R`, same seed), restores `src/` and prints `git status`. Nine are killed by a directed test and by the
fuzz: the text length and supplier length checks, the tail length, dates in order, the `given` check of `correct`, the inclusive end
date, the digit fold and the case fold of the supplier filter, and the page budget. One is killed by a directed test only: the group
cap (the fuzz world has at most 14 records, the cap is 512). The nearly-full threshold moved to `invoices_lines`. The saturating sum `invoices_lines_add` is
defensive: a sum of at most 8,192 amounts of 32 bits cannot overflow 64 bits, so removing its positive guard is an equivalent
mutant and is not in the script.

The line, checks, pay, text and name helpers are in `systems/money/invoices/invoices_lines`, shared with `view_files`.
