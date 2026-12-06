# money.invoices view_files

The `invoices.view_files` view module of Money: it turns `invoices.answered_files` (T646a and T646c) into the old `invtool` reply
text for the file and reading tools 0 to 2 (`submit_invoice_file`, `list_invoice_files_to_read`, `submit_invoice_reading`), byte for
byte. The list and change tools 3 to 8 belong to `view_list` (T646d). Contract: `plan/wave5/port.md` row T646e, D8, D49, D50, T1,
and the notes of T642d, T646a, T646c and T646d in `plan/wave5/decisions.md`.

## What is yours and what is not

| Tool | Name | Answered by | Kind |
|---|---|---|---|
| 0 | `submit_file` | `view_files` | `invoices.answered_files` |
| 1 | `list_files` | `view_files` | `invoices.answered_files` |
| 2 | `submit_reading` | `view_files` | `invoices.answered_files` |
| 3 to 8 | `list`, `get`, `correct`, `link_payment`, `unlink_payment`, `mark_not_invoice` | `view_list` | `invoices.answered_list` |

`invoices_ask` and `invoices` send every answer of tools 0 to 2 as `answered_files` and every answer of tools 3 to 8 as
`answered_list`, so each kind has one view and each view answers every outcome of its tools: a call gets exactly one reply. This module
answers an `answered_files` of a tool above 2, which no module emits, as a broken answer: the "not available" text as an error, as
`view_list` does; a test checks it for the tools 3 to 39 and every outcome (`a_files_answer_for_another_tool_gets_the_broken_text`), and a second test hands every tool and outcome of the family to the view that owns its kind and
counts one reply each (`view_files_module_test`).

## Contract

The module handles one kind, `invoices.answered_files`, and emits one `call.reply` per answer. It holds no state, takes no tick and
needs no scratch. It reads four selectors, `money.invoices`, `money.ledger_shared`, `money.bank` and `money.venue` (the payment state
of an invoice line and the person names of "marked by"). The tail holds the argument text (`text_bytes`), the path (`path_len`) and the
Drive file id (`drive_id_len`), in that order.

| Tool | Outcome | Reply |
|---|---|---|
| any of 0 to 2 | `BAD_ARGUMENTS` | the tail text plus a line end, as an error |
| any of 0 to 2 | `BROKEN`, anything that does not agree, a missing selector | "the invoice list is not available." as an error |
| 0 | `DONE`, result `DONE` | "Added invoice N: waiting to be read.", the file line, a text warning if the record still lacks its path or Drive file id, the nearly-full warning |
| 0 | `DONE`, result `UNCHANGED` | "Already known: invoice N has the same content; nothing added.", the file line, "This copy (Drive file X, PATH) is not recorded." when the stored Drive file id is not the request's, the text warning for `TEXT_INCOMPLETE`, the nearly-full warning for `TOPPED_UP` |
| 0 | `REFUSED` | "Refused: the invoice list is full (8192 files)..." for FULL, the text-space line for TEXTS_FULL, else "Refused: the file is not valid (reason N)..."; an error |
| 1 | `READ` | the waiting files from `offset` (`include_unreadable` adds the unreadable ones), a "not shown" line, the nearly-full warning |
| 2 | `DONE`, result `DONE` | "Recorded the reading of invoice N: WORD.", the invoice line, the IBAN warning for `IBANS_FULL`, the checks, the nearly-full warning |
| 2 | `DONE`, result `UNCHANGED` | "Already recorded; nothing changed.", the invoice line, the IBAN warning, the checks |
| 2 | `REFUSED` | the PERSON_DECIDED, ALREADY_READ (with the stored state) or TEXTS_FULL line, else "Refused: the reading is not valid (reason N)..."; an error |

A call is answered with the unavailable text when its parts do not add up to the tail, an outcome is one the tool cannot have (a read
from tools 0 and 2, a done or refused from tool 1), a result, flag, reading state or refusal is out of range for the tool, the
invoice is not in `money.invoices` where its text needs the record (every `DONE` of tools 0 and 2, and the PERSON_DECIDED and
ALREADY_READ refusals), `path_len` or `drive_id_len` is 0 on a file `DONE`, or a selector is missing. `BAD_ARGUMENTS` needs no selector.

## Choices

- Stored values may be anything (T1): every record index, text reference, pool offset, day, time, amount and enumeration read from
  the selectors is bounds-checked first; days and times are clamped to 1970-01-01 to 2199-12-31, a text reference past the pool reads
  as empty and a stored code outside its table is printed as a number. The page loop stops at the stored record count clamped to 8,192.
- A page is cut at 24,000 bytes less 128 for the "not shown" line and the nearly-full warning; "call again with offset N" names where
  the next page starts. An offset past the matches shows the header only.
- The old tool printed "not recorded completely" when one of its separate text parts failed. Texts now travel whole, so the line
  follows what the answer and the record say: `TEXT_INCOMPLETE` for a top-up that did not fit, and for a new file a path or Drive
  file id that the record still marks as missing.
- The old tool printed the nearly-full warning after a top-up it had sent; here that is the flag `TOPPED_UP`.
- The IBAN warning and the "Check: ... not recorded completely" lines come from `IBANS_FULL` and from the record's missing-text bits.
- A user text is written through `rows_text` under `INVOICES_LINES_KEY_TEXT`, as the other view modules write theirs; the `reply` tests
  check that every byte value survives.
- The invoice, file and check lines are the same text as `view_list` writes (the helpers are copied, as modules call no other module):
  the two views must stay equal in those lines.

## Differences from the old tool

None are intended. The old argument cases belong to `invoices_ask`; the old fixture, table and bind cases to the catalog rows.

## Files

| File | Holds |
|---|---|
| `view_files.h` | the shape and key numbers, the tool numbers, the limits and `view_files_module` |
| `src/view_files_glue.c`, `src/view_files_glue.h` | the module descriptor, the reply emit, the four reads and the shared declarations |
| `src/view_files_on.c`, `src/view_files_holds.c` | the plan for an answer: which fill, and whether the answer agrees with itself |
| `src/view_files_file.c`, `src/view_files_reading.c`, `src/view_files_waiting.c` | the three tools |
| `src/view_files_line.c`, `src/view_files_checks.c` | the file line, the invoice line, the checks and the warnings |
| `src/view_files_pay.c`, `src/view_files_text.c`, `src/view_files_names.c` | state, payment and due texts; numbers, dates, amounts and texts; names |
| `src/view_files_refuse.c` | the argument and unavailable replies and the generic refusal |

## Tests

Six `c_test` targets (`file`, `reading`, `waiting`, `reply`, `stored`, `module`) run the module in the evtest kit beside the merged
`money.invoices` (the bench in `tests/view_files_bench.c` builds worlds through its real folds), and call the handler directly for the
paths the kit refuses (a tail of the wrong length, missing selectors). The ported old cases: the file cases of `invtool_file_test`
(known checksum, refused part, each refusal text, new copy), the reading cases of `invtool_reading_test` (normalised codes are state,
each outcome word, the same reading twice, a part refused, a full IBAN table, person decisions, review and missing-field check
lines), the waiting cases of `invtool_list_test` and `invtool_text_test` (budget and offset, unreadable on request, nearly-full
warning) and the file and reading examples of `invtool_examples_test`. The MIME mapping, argument order and codes' normal form are
`invoices_ask`'s and `invoices`'s tests. The `stored` tests preset counts past the caps, extreme days, times and amounts, references
outside the pool and enumerations outside their names.

## Fuzz

`view_files_fuzz` builds a random world (raw records with extreme values, ledger entries, requests and people, counts at 0, the cap,
cap + 1 and `UINT32_MAX`) and sends structured and broken answers of every tool number 0 to 13, with random tails. A plain C model
(`tests/view_files_model*.c`), written from the old texts, never calls the module, and its text must equal the module's byte for byte;
for a tool above 2 the module must emit nothing. Every output is checked with `evcat_layout` and `evcat_values` by the kit path. Stored
`money.invoices` records with extreme values are folded through that module's own folds before a call. Most inputs go straight to the
handler, the rest through the kit. Repeat a run with:

    setarch -R <binary> -seed=1 -runs=200000 -reload=0 -rss_limit_mb=2048

## Mutation check

`tests/mutate.sh <worktree>` (`ONLY=<regex of names>` picks some) applies guard mutations one at a time, runs the tests and the fuzz
binary (`setarch -R`, same seed), restores `src/` and prints `git status`. Sixteen mutations: fifteen are killed by a directed test and
by the fuzz (the list flag range, the tail length, the file's path and Drive file id lengths, the file flags, the "this copy" line,
the three flag lines of a file and a reading, the nearly-full warning after a reading, the reading state range, the record a refusal
needs, the offset skip, the unreadable switch, the broken answer for a tool outside the view, the FULL text). One is killed by a
directed test only: the page budget (the page-cut line). The nearly-full threshold moved with the helpers to `invoices_lines`, whose own
`tests/mutate.sh` guards it.

## The line helpers

The invoice and file lines, the checks, the pay and due words, the text and name helpers and the nearly-full warning are not here: they
live once in `systems/money/invoices/invoices_lines`, which `view_list` calls too. This module holds only what is its own: the plan
per tool and outcome, the holds, the three tools and the refusal texts.
