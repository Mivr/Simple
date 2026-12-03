# money.view_cash_books

The view module of Money's four cash read tools (`plan/wave5/port.md` 4.1, 4.5 and the T643g row; `plan/wave5/host.md` 5.2, 11.4;
rulings D29, D35, D43, T1): it turns the one closing record `money.answered_cash_books` of `ask_cash` (T643e) into the bytes a
client gets, as one `call.reply` of rows (`lib/view/rows`), with every text of the read tools of the old module
`systems/club/money/ledgertool` (`list_cash_ledger`, `get_cash_balance`, `get_cash_summary`, `list_cash_counts`). The write tools'
replies (`Added entry`, `Booked entry`, the count verdicts) are the cash write view's (T643h).

| Part | Content |
|---|---|
| module name | `money.view_cash_books`; descriptor `view_cash_books_module` (`src/view_cash_books_glue.c`) |
| handles | `money.answered_cash_books` (`MONEY_ANSWERED_CASH_BOOKS`, with its tail: the argument error text or the internal-failure text) |
| emits | `call.reply` (`MONEY_CALL_REPLY`), exactly one per answer, `conn` the answer's `call.ticket.conn` |
| reads | `money.ledger_shared` (the cash book), `money.sales_shared` (the POS nights of the summary's till list), `money.venue` (the names of the people who recorded a line) |
| state, selector | none; the module is pure |
| scratch | `view_cash_books_scratch`, 6,688 bytes: a page of 128 lines, a page of 16 count views and the totals of a range (a stack frame is limited to 512 bytes) |

The tool is `call.ticket.tool`: 3 `list_cash_ledger`, 4 `get_cash_balance`, 5 `get_cash_summary`, 6 `list_cash_counts`.

## What each answer prints

| Outcome | Text | `is_error` |
|---|---|---|
| `READ`, tool 3 | `<n> line(s) in the cash ledger from <from> to <to>[, entries only (kind K, category C, direction D)]. Amounts in EUR. Book balance before <from>: <b>.` then one line for each entry or count (balance running, voids, notes, who and when), a cut line `<m> more line(s) not shown; call again with offset <k> to see them.` when the 24,000-byte budget ends the page, and `Book balance after <to>: <b>.`; with nothing in the range `No lines in the cash ledger from <from> to <to>[...]. Book balance after <to>: <b> EUR.` | 0 |
| `READ`, tool 4 | `Book balance now: <b> EUR; the last line is on night <d>.` (with `night_given`: `Book balance after night <d> (<weekday>): <b> EUR.`), the last count with its book, difference and verdict, `Booked as correction entry <n>[, since voided].` or `Not booked.`, `Since then: in <a> EUR in <k> entries, out <b> EUR in <m> entries.`, and the nearly-full warning; an empty ledger `The cash ledger is empty: no entries and no counts.` | 0 |
| `READ`, tool 5 | head, flows, one line per kind and category, `Till cash booked`, `Counts: ...` and the till list against the POS receipts with its closing line, cut at the budget as the list is | 0 |
| `READ`, tool 6 | `<n> count(s) from <from> to <to>. Amounts in EUR.`, one line per count with the cash since the count before, the cut line; `No counts from <from> to <to>.` | 0 |
| `BAD_ARGUMENTS`, `BROKEN` with a tail | the tail and a line feed (the ask's texts carry none) | 1 |
| anything else | `the cash ledger is not available.` and a line feed (the old text of a tool with no bound slices) | 1 |

"Anything else" is what the old tool never met and the new chain cannot give, but a stored record can (ruling T3, a reply is still
given so the call ends): a tool outside 3..6; an outcome other than `READ`, `BAD_ARGUMENTS` and `BROKEN`; a text length unlike the
tail; a `READ` with a tail, a `BAD_ARGUMENTS` or `BROKEN` with none; a range that is inverted, longer than 366 nights, or outside
0..47,481; a kind above 6, a category above 10, a direction above 2; a balance night outside 0..47,481; a missing selector or
scratch.

Dates are `YYYY-MM-DD` (nights outside 0..84,005 are clamped, as the old tool did), times local `YYYY-MM-DD HH:MM` (UTC+2 with the
summer rule, a time outside 0..84,005 days is clamped), amounts euro with two decimals, differences signed. A person is the
`money.venue` name, else `person <id>`. Verdicts: `exact`, up to 10.00 `within 10.00: till change`, up to 50.00 `10.00 to 50.00:
recheck the payouts and storno receipts`, above `over 50.00: a real gap, walk the cash path`. User texts (counterparty, note, void
reason, names) are written with `rows_text` (D43: every byte as it is). A note that was cut by the conversion (`note_missing`)
prints ` | note incomplete`, as the old tool did for a note whose parts had not all come.

The budget of the three lists is the old one: a page stops after a whole line while its text is below 24,000 less 128 bytes less
the closing line (`rows_shown`, `rows_restore`), and the cut line says how many remain and the offset to ask for.

## Values from state (T1)

Every number from the answer is checked in code before it is used (`first_night`, `last_night` and `night` within 0..47,481, at
most 366 nights, so no loop runs long and `first_night - 1` cannot wrap); the page sizes are fixed; the ledger's selectors clamp
the stored counts to their tables; sums are 64-bit sums of 32-bit cents over at most 6,144 entries; a stored time is clamped
before it is printed; a stored kind or category outside the name table prints an empty name.

## Where the new text differs from the old

- The warning `nearly full` counts the pool of `money.ledger_shared` (256 KiB, ruling BF1), not the old megabyte, so its
  `<n> bytes of text` is another figure and it appears when 26,214 bytes or fewer are free.
- A line whose entry or count the ledger does not hold prints nothing (as before) but counts as shown.
- Arguments: the range, filters and offset are the ask's (T643e); the default ranges (`list_cash_ledger` the last seven nights,
  `list_cash_counts` 366 nights) are in the answer's `first_night` and `last_night`.

## Files

| File | Content |
|---|---|
| `view_cash_books.h` | shapes, keys, limits, `view_cash_books_scratch`, the descriptor |
| `src/view_cash_books_on.c` | the handler and the plan (which text, error or not) |
| `src/view_cash_books_put.c` | dates, weekdays, local times, people, verdicts, signed amounts, counts, the cut line, notes |
| `src/view_cash_books_line.c`, `src/view_cash_books_count.c` | the entry line, the count line and its pieces |
| `src/view_cash_books_list.c`, `src/view_cash_books_counts.c` | the two paged lists |
| `src/view_cash_books_balance.c` | the balance, the last count, the cash since it, the nearly-full warning |
| `src/view_cash_books_summary.c`, `src/view_cash_books_till.c` | the summary and its till list |
| `src/view_cash_books_text.c` | the argument error, the internal failure, the broken text |
| `src/view_cash_books_glue.h`, `.c` | the glue of `runtime.md` 5.2 |
| `tests/view_cash_books_bench.c`, `_seed.c`, `_story.c`, `_story_more.c`, `.h` | the bench (Money's catalog with this module, the real `money.ledger_shared`, `money.sales_shared` and `money.venue` as shared instances), seeds built through the owners' folds, the 400-entry story of the old `ltstory` (the days of the old examples), the month and the imported book |
| `tests/view_cash_books_list_test.c` | the cases of the old examples, month, import and void tests |
| `tests/view_cash_books_balance_test.c` | the balance cases of the old examples and import tests, the warning |
| `tests/view_cash_books_summary_test.c` | the summary cases of the old examples, month, till and void tests |
| `tests/view_cash_books_counts_test.c` | the counts list, the verdict bands, the amounts |
| `tests/view_cash_books_paging_test.c` | the six cases of the old paging test, one more for the counts |
| `tests/view_cash_books_text_test.c` | `user_texts_are_written_as_ledgertool_wrote_them`, people shown by number, incomplete notes |
| `tests/view_cash_books_broken_test.c` | the texts of the ask, stored answers no tool gives, a missing selector or scratch |
| `tests/view_cash_books_stored_test.c` | stored extremes: sums at the largest amounts, counts past the tables, times and nights |
| `tests/view_cash_books_reply_test.c` | one reply per answer, the descriptor |
| `tests/view_cash_books_model*.c`, `.h`, `tests/view_cash_books_fuzz.c` | a model in plain C of the four tools over a state, written from the old behaviour (the whole text of the summary, of the empty list, of the counts' head and every balance answer; the heads, closing lines, cut lines and the skeleton of every line of the two lists: date, id, direction, amount, running balance, book, difference, the cash since the count before), and the fuzz target: up to 11 stored facts with extreme ids, nights, amounts, kinds, flags and text lengths folded first, then ordinary facts, sales facts and scalar pokes of stored entries and counts, then answers with extreme fields and tails; 15 in 16 go straight to the handler, the rest through the kit |

## Old cases not ported here

- The arguments and the refusals (`ledgertool_args_test`, `ledgertool_amount_test`, the checks of the write tools) are `ask_cash`'s;
  the replies of the write tools (`ledgertool_entry_test`, `_count_test`, `_void_test` first lines, `_till_test` booking,
  `_examples_test` writing steps, `ledgertool_fake_test`, `ledgertool_meta_test`) are `view_cash_write`'s (T643h) and the ledger's.
- The old default-range cases (`the_default_range_is_the_last_seven_nights`) are ported as the header the answer's nights give
  (`the_default_range_header_is_what_the_answer_names`): the dates are the ask's.

## Fuzz and mutation check

`view_cash_books_fuzz` (`-seed=1 -runs=200000`) ran clean: 200,000 runs in 223 seconds (the farm was not used; the built binary
was run locally). The module has no state, so there is no table of guards of a state; five guards of the plan, the sign and the
budget were broken once each and run under the sanitizers (`toolchains//:linux_san` tests, and the fuzz for 60,000 runs):

| Guard | Mutant | Killed by |
|---|---|---|
| `view_cash_books_on.c` range of at most 366 nights | `<=` 366 to 367 | `a_range_the_ask_never_gives_is_broken`; not the fuzz (answers carry ranges of up to 6 nights or the extreme values) |
| `view_cash_books_put.c` a difference of 0 prints `+` | `>=` to `>` | seven directed tests; the fuzz (run 4,000 or so) |
| `view_cash_books_put.c` 128 bytes kept for the cut line | the 128 dropped | `a_long_till_list_is_cut_after_a_whole_night`; not the fuzz (no input fills a 24,000-byte till list) |
| `view_cash_books_till.c` a night of receipts is final once taken in | inverted | three directed tests; the fuzz |

A fifth mutant (`reserved >= 24000` to `> 24128` in `view_cash_books_budget_left`) is equivalent: a reserve that large never occurs.
