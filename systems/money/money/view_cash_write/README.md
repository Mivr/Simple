# money.view_cash_write

The view module of Money's writing cash tools (`plan/wave5/port.md` 4.1, 4.5 and the T643h row of 11.4; D35, D43): it turns the one
closing record `money.answered_cash_write` into the bytes a client gets, as one `call.reply` of rows (`lib/view/rows`), with every
reply text of the writing half of the old `ledgertool` (`systems/club/money/ledgertool`: `add_cash_entry`, `void_cash_entry`,
`record_cash_count`, `book_till_cash`). The four reading tools are `view_cash_books`' (T643g). It is built against what `ask_cash`
(T643e) and `ledger` (T643c) put in `money.answered_cash_write`; the reading of that record is below, because the catalog gives only
names and ranges.

| Part | Content |
|---|---|
| module name | `money.view_cash_write`; descriptor `view_cash_write_module` (`src/view_cash_write_glue.c`) |
| handles | `money.answered_cash_write` (`MONEY_ANSWERED_CASH_WRITE`, with its tail: an argument error text, an internal failure text or the text of a till answer) |
| emits | `call.reply` (`MONEY_CALL_REPLY`), exactly one per answer, `conn` the answer's `call.ticket.conn` |
| reads | `money.ledger_shared` (the cash book), `money.sales_shared` (a booked night's final flag and the taken-up-to time), `money.venue` (the names of people) |
| state, selector | none; the module is pure |
| scratch | `view_cash_write_scratch` (3,856 bytes): one page of 128 ledger lines and the views of 16 counts |

The tool is `call.ticket.tool` (`MONEY_TOOL_*`, 7 `add_cash_entry`, 8 `void_cash_entry`, 9 `record_cash_count`, 10 `book_till_cash`);
any other tool, or a tool of the toolset that this module does not own, is a broken answer (below). The module reads no clock: every
time it prints is a time stored in the book or in `money.sales_shared`.

## What the answer carries

| Field | Meaning for this view |
|---|---|
| `outcome` | `CHANGED` (1), `REFUSED` (2), `NOT_BOOKED` (3, `book_till_cash` only), `BAD_ARGUMENTS` (4), `BROKEN` (5); any other value is a broken answer |
| tail | `BAD_ARGUMENTS`, `BROKEN` and `NOT_BOOKED`: the text of the ask, without a line end; the view writes it as it is (`rows_text`, as `ledgertool_fail` did) and adds `\n` |
| `subject` | `CHANGED`: the new entry (add, till), the voided entry, the new count; `REFUSED` of a void: the entry |
| `replaces` | `add_cash_entry`: the entry replaced, or 0 (`Added entry 2; it replaces voided entry 1.`; the entry named by a replacement refusal) |
| `night` | `add_cash_entry` and `book_till_cash`: the night of the entry asked for (the `BEFORE_COUNT` refusal names it) |
| `counted_cents`, `flags` | `record_cash_count`: the cash counted and the flags of the request (`SETTLE` is 2); for an add or a void `flags` 2 is `BEFORE_COUNT` |
| `reason` | `REFUSED`: the `ledger` reason (the `LEDGER_REASON_*` numbers, pinned by `the_reasons_of_the_view_are_the_ledgers`); `NOT_BOOKED`: `MONEY_TILL_*` |

## The state after the fold

`answered` is emitted last, so the view reads the book as it is after the change. The old tool read it after the change too, and
took a copy of the counts before it to say which differences moved (`ledgertool_watch_*`); the answer has no field for that
(catalog README: "the view derives it from the state after"), so `view_cash_write_put_changed_counts` computes it. When the call
asked `before_count`, every one of the first 16 counts of the entry's night and later that stands after the entry in the book's order
has had its book moved by the entry's signed amount: an added entry moved the difference by that amount, so the difference before was
`now` plus the entry's signed amount; a voided entry moved it the other way, so it was `now` minus the signed amount. A count before
the entry in the order did not move. The sum saturates (T1). A 17th count that stands after the walk's 16 held adds the line `Other
counts after it may have changed too; see list_cash_counts.`.

## Texts

Every text of `ledgertool`'s write half is written as it was: the head lines (`Added entry ...`, `Booked entry ... (Wkd).`, `The
night is not final yet: ...`, `Voided entry ...`, `Recorded count ...`), the entry line (date, `entry`, id, direction, amount,
`kind/category`, till, counterparty or `(none)`, running balance, `by <person> <time>`, `imported ...`, `provisional`, `replaces
entry`, `correction of count`, the void part, the note), the count line (counted with the pieces and coins, the book, the signed
difference with its verdict, who and when, `the book said ... when counted`, the correction entry, the note), the settlement line,
the `Count ... difference now ...` lines with `Its correction entry ... still stands`, `Book balance now: ... EUR.`, the
nearly-full warning, the note warning, and the hint after a void (`To enter it again ...`, or `To book the till cash of that night
again ...` for an entry that is income from both tills). A refusal is `Refused: ` and the old text of its reason, or `Refused: the
entry|void|count is not valid (reason N); nothing changed.` for a reason none of them names. Names of people, counterparties, notes
and reasons are written as they are (`rows_text`, D43), as `ledgertool_put_str` wrote them; there is no masked cell, since the ask
refuses a control byte in every text.

Amounts are `rows_cents`, a signed difference is `+` or the cents' own `-`. Times are local (`UTC+2`, summer time by the club's
rule, `lib/fmt/eutime`) as `YYYY-MM-DD HH:MM`, dates and times clamped to nights 0 to 84,005 (T1).

What is broken: an outcome outside 1 to 5; a tool outside 7 to 10; a `text_bytes` unlike the tail's length; `BAD_ARGUMENTS` or `BROKEN`
with no text; `NOT_BOOKED` for another tool, with no text or with a reason outside 1 to 5; `CHANGED` for an entry or a count the book
does not hold; a missing selector or scratch. These come only from a stored record (ruling T3); the reply is still given so the call
ends: `Not added: the change could not be recorded.` (add, till), `Not voided: ...` (void), `Not recorded: ...` (count and any other
tool), with `isError` (accepted difference 1 of `port.md` 6.4). `NOT_BOOKED` is an error except for no receipts and no cash, as the
old tool answered those two without an error. `BROKEN` with a text is the ask's `the cash ledger is not available.`.

## Choices where the design was open

- The check of the last night that blocks a count uses `money_ledger_shared_last_night_not_voided`, the selector `ledger` decides
  `COUNT_NOT_LAST` with, not the old tool's own scan (the last count's night against every entry not voided). The two give the same
  night for every book the ledger makes; they differ only for a stored book whose order is not by night.
- The nearly-full warning counts the text pool of the new book (262,144 bytes, ruling BF1) where the old one counted 1,048,576, so
  it appears earlier on the text bytes; the entry, count and void tables are the old ones.
- A note held as missing or partial prints `note incomplete` and, for an entry or a count just made, the note warning; the old
  tool printed them when a part of the note was not stored.

## Files

| File | Content |
|---|---|
| `view_cash_write.h` | shapes, keys, limits, the reasons, the scratch type, the descriptor |
| `src/view_cash_write_on.c` | the handler, the plan (which fill, error or not), what must hold of a stored answer |
| `src/view_cash_write_plain.c`, `src/view_cash_write_text.c` | the text fills, the broken texts; amounts, dates, times, names, verdicts |
| `src/view_cash_write_line.c`, `src/view_cash_write_count_line.c` | the entry line, the count line with its pieces |
| `src/view_cash_write_after.c`, `src/view_cash_write_find.c` | the counts that moved, the balance and the warnings; the walk over the book's lines |
| `src/view_cash_write_add.c`, `_void.c`, `_count.c` | the replies and refusals of the add and the till, of the void, of the count |
| `src/view_cash_write_glue.h`, `src/view_cash_write_glue.c` | the glue of `runtime.md` 5.2: thunk, handler row, read rows, descriptor, emit function |
| `tests/view_cash_write_bench.*` | the bench: the kit with `ask_cash`, `ledger` and this view, the shared `money.ledger_shared`, `money.sales_shared`, `money.venue`; a staged book built by the fold of facts, a call by JSON, a direct harness |
| `tests/view_cash_write_{entry,void,count,till,examples}_test.c` | the ported cases of `ledgertool_{entry,void,count,till,examples}_test`, `_fake_test` and `_amount_test`, with their names and texts, run through the whole chain (`call.asked` to `call.reply`) |
| `tests/view_cash_write_refusal_test.c` | every refusal text on a stored answer, and the pin of the reasons |
| `tests/view_cash_write_plan_test.c` | the descriptor, one reply per answer, the broken cases, `user_texts_are_written_as_ledgertool_wrote_them`, stored extremes |
| `tests/view_cash_write_model*.c`, `.h`, `tests/view_cash_write_fuzz.c` | the model in plain C and the fuzz target (below) |

## Old cases not ported here

The argument cases (`ledgertool_args_test`, the argument half of `ledgertool_amount_test`, the amount forms) belong to `ask_cash`;
the reading tools (`ledgertool_month_test`, `_paging_test`, `_import_test`, `_meta_test`, the list, balance, summary and counts texts
inside the entry, void and till tests: `list_cash_ledger`, `get_cash_balance`, `get_cash_summary`, `list_cash_counts`) to
`view_cash_books`; the tool rows (`_meta_test`) to the catalog. `ledgertool_fake_test` is a fake submit: the host stores before it
replies (accepted difference 1), `the other rejections give their code` is kept as stored refusals in `view_cash_write_refusal_test`,
and the two cases of a note part refused mid-way are `a_note_that_is_missing_is_warned_about` (count) and
`an_entry_stored_with_a_missing_note_shows_note_incomplete`. The commands that put a text in parts (`a_long_cyrillic_count_note_is_sent_in_parts`)
are one request with its text now: the case keeps its text and its reply, as `a_long_cyrillic_count_note_arrives_whole`.
The history of `ledgertool_examples_test` (400 entries and 40 counts, the numbers 401 to 408) is rebuilt by 400 staged entries and
40 staged counts with the same total, and every reply line of the examples is kept.

## The fuzz target

`view_cash_write_fuzz` stages a book from the input (ten facts with extreme fields folded as stored records first: nights and amounts
at and past each range, any direction, kind, category, till, flag and text length, counts with any pieces, voids of any entry, receipts
and marks at the ends of 64 bits; then ordinary entries, voids and counts, sometimes a full table of entries, counts or voids and a
nameless person), then an answer with any tool, outcome, reason, subject, replacement, night, counted cash and flags, a tail of
arbitrary bytes and a text length that sometimes disagrees, a missing scratch or a missing selector. Fifteen inputs in sixteen call the
handler directly; one in sixteen goes through the kit. The standard run (`-seed=1 -runs=200000`) ends clean in 225 seconds. The reply is compared with `tests/view_cash_write_model*.c`, a model in plain C
written from the old behaviour with its own text builder, calendar and summer-time rule: byte for byte for every outcome but `CHANGED`;
for `CHANGED` the head lines, the line that follows them, the `Count ... difference now` lines of a `before_count` call, `isError` and the `Book balance now:` line with a balance summed by the model.

The count a `BEFORE_COUNT` refusal of a void names is the first count after the entry in the book's order among the lines of the
entry's night up to night 47,481, as `ledgertool_count_after_entry` read it through `ledger_lines`: a count of an earlier night that
a stored book holds after the entry is skipped (`a_void_refusal_skips_counts_of_nights_before_the_entry`).

No line of the book has a night outside 10,957 to 47,481, so the walks need no upper bound of their own and the model of the counts
that moved (`tests/view_cash_write_model_moved.c`) has none: the book is only what the fold of `money.ledger_shared` made of stored
records (ruling T1), and that fold drops an entry or a count whose night lies outside the range (`entry_fact_ok` and `count_fact_ok`
in `systems/money/shared/money_ledger_shared/src/money_ledger_shared_fold.c`, pinned there by
`the_night_range_is_closed_at_both_ends`). Here `a_line_past_night_47481_never_enters_the_book` folds an entry and a count of night
47,482 and one count of 47,481: only the last is held, and a void refusal names it. The fuzz folds counts and entries of nights 47,482
and `INT32_MAX` among its extremes.

`tests/corpus/` holds inputs that once failed; replay one with `<bin> -runs=1 tests/corpus/<file>` (never pass the directory as a
corpus: libFuzzer writes new inputs into it). The repeatable run is
`setarch -R <bin> -seed=1 -runs=200000 -reload=0 -artifact_prefix=/data/simple-cache/<task>/`.

The module has no state, so there is no state mutation check; four guard mutants (the sign of the moved difference, the count-before-the-entry flag,
the text length against the tail, the night the walk for a void refusal starts from) each fail a directed test and the fuzz.
The model does not call the module under test; it reads the shared modules' selectors for names and texts, which they prove with
their own tests and fuzz.
