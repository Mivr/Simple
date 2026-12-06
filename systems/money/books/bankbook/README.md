# books.bankbook

The domain module of the `books` subsystem of the `money` system that keeps the bank book: accounts, statements and
statement lines with their texts (`plan/wave5/port.md` sections 4.5 and 6.3, the T647a row of section 11.4; D11, D12,
D49, D50; rulings T1, BF1, AD1). It replaces the reactor, folds and selectors of the old module
`systems/club/books/bankbook`. The catalog is `systems/money/books/catalog` (T640e).

| Part | Content |
|---|---|
| module name | `books.bankbook`; descriptor `bankbook_module` (`src/bankbook_glue.c`) |
| handles | `books.set_account`, `books.submit_statement`, `books.submit_lines` (Inside requests with a `call_request`) |
| emits | `books.bankbook_account_set`, `_statement_set`, `_line_set` (texts in its tail), `_rejected`, and one answer: `books.answered_lines` for an account or a statement, `books.answered_batch` with one `books_line_result` per line for lines |
| folds | selector `books.book` (`bankbook_book`, 2,558,048 bytes): the six bankbook facts and `books.monthend_closed`, `books.monthend_reopened` |
| reads | its own `books.book` (AD1) |
| scratch | `bankbook_batch` (5,184 bytes): the batch's records made so far, so a ref twice in one batch is held by the first |
| public functions | `bankbook.h`: the old selectors (account, statement, line, text, coverage, space, euro value, lines between, statements of a range, kind and ref names) and the void decision `bankbook_void_problem` / `bankbook_void_day` for the planner |

The module is pure: no writable data, no I/O, no allocation, no recursion, no time (no rule reads the step time).

## Requests

A request whose call does not hold (`call_request` tool, caller, address, args bytes), an account above 16, a
statement above 1,024 or, for lines, statement 0, a count outside 1..50 or a tail that is not `count` records is
dropped: nothing is emitted. Without its book (or, for lines, its scratch) the answer is `BROKEN` (6).

| Request | Checks in order, the first failure is the reason | Change |
|---|---|---|
| `set_account`, account 0 | `BAD_FIELD`: kind outside 1..4, currency outside 1..999, label not `[a-z][a-z0-9-]*` up to 20 bytes with zero bytes after it, IBAN neither empty nor 15..34 of `[A-Z0-9]` with zero bytes after it, a reserved byte; `BAD_DATE`: opened outside 10,957..47,481, closed not 0 and outside that range or before opened; `FULL` with 16 accounts; `BAD_FIELD` when the label is taken | `account_set` with the next id |
| `set_account`, account n | `UNKNOWN` for an unheld id; the held account with kind, currency and IBAN replaced when given non-zero and label, opened, closed replaced by the `given` bits (1, 2, 4), then the checks above; `FIXED` when kind, currency or IBAN differ; `HAS_LINES` when a statement day or a line's booked day of the account leaves the active days; nothing new: `UNCHANGED`; `BAD_FIELD` when the label is another account's | `account_set` |
| `submit_statement`, statement 0 | `BAD_FIELD`: account 0, source outside 1..3; `UNKNOWN`: no such account; `BAD_DATE`: a day out of range, to before from, 400 days or more; `NOT_ACTIVE`: from or to outside the account's days; `BAD_AMOUNT`: opening or closing beyond ±10,000,000,000; `UNCHANGED` when a held statement has the same account, days, balances, line count and checksum; `CLOSED`: a closed month in the range; `FULL` with 1,024 | `statement_set` with the next id |
| `submit_statement`, statement n | `UNKNOWN` for an unheld id; else only the file is taken (attach, also in a closed month and on a voided statement, as the old module): the same file is `UNCHANGED` | `statement_set` (the held statement, new file) |
| `submit_lines` | per line, in order: `BAD_FIELD`: kind 15 or more, flags above 7, rows 0, rows above 1 without `AGGREGATE`, seq 0, a text length above its maximum, a zero ref, a reserved byte; `UNKNOWN`: no such statement; `VOIDED`: the statement is voided; `BAD_DATE`: booked outside the statement, a value day out of range or more than 7 days from booked; `BAD_AMOUNT`: amount 0 or beyond ±100,000,000, a balance neither `INT64_MIN` (none) nor within ±10,000,000,000; `NOT_ACTIVE`; a held line (or one made earlier in the batch) of the same account, aggregate kind and ref: same content `HELD`, else `CHANGED`; `CLOSED`; `FULL` at 16,384 lines; `TEXTS_FULL` when the pool cannot take the texts | `line_set` with the next id and its texts |

The account and the statement of a line come from the held statement; the request's `account` is not read for lines.
Each refusal is one `books.bankbook_rejected`: `subject` the id (0 for a new one), `day` the statement's from day or the
line's booked day (0 for an account), `request` 1, 2 or 3, `reason`, `field` (only for a stopped text). Reserved bytes
in a request are refused by the layout check before the handler runs; the handler still answers `BAD_FIELD`, tested
through direct calls.

### Texts (D12, BF1)

A line's three texts (name, reference, party account) arrive whole with the line, in that order, and travel in the
`line_set` tail. Each text is checked in order: invalid UTF-8 is left out quietly (the old `textparts_count` of 0); a
control byte, or a party account that is not `[A-Z0-9]`, stops the text: the line is still recorded, the text and the
ones after it are left out, and one `rejected` names the line and the `field`. A left-out text has length 0 and its bit
in `text_missing`. A later `books.bankbook_text_set` (from a module that has the text) fills a missing text once; for
a text already held it changes nothing. Re-importing a line compares the lengths of the texts held, not of those left
out. The pool is 1 MiB (BF1, the old pool was 2 MiB); `bankbook_text` reads only inside it.

## Answers (for T648c and T649a)

`books.answered_lines` (`books_answered`, 120 bytes): `call` the request's call; `outcome` `DONE` 2, `UNCHANGED` 3,
`REFUSED` 4 or `BROKEN` 6; `reason` the reject reason when refused; `account` the account; `subject` the account or
statement id (for an unchanged new statement, the held one it equals); `added` 1 when the request asked for a new id;
`from_day`: for `HAS_LINES` the first day held outside the new days, for a statement `NOT_ACTIVE` the inactive end, for
`CLOSED` the first closed month. Every other field is 0.

`books.answered_batch` (`books_answered_batch`, 40 bytes) with `line_count` × `books_line_result` (24 bytes) in its
tail: `outcome` `REFUSED` when every line was refused, `DONE` when one was recorded, else `UNCHANGED`. Each result:
`amount_cents` and `booked_day` as given; `outcome` `RECORDED` 1, `HELD` 2 or `REFUSED` 3; `line` the new or held id
(0 refused); `reason`; `stopped_field` and `stopped_reason` for a text left out by a stop.

## Folds

`account_set` and `statement_set` take the next id or a held one (a held statement takes only the file); `line_set`
takes the next id, ignores a held one, and places the tail texts; anything else is counted in `n_rejected`. A tail that
does not match the declared lengths, or that the pool cannot take, leaves all texts missing and counts `n_refused`.
`voided` marks a line, or a statement and all its lines, once. `monthend_closed` and `monthend_reopened` keep up to 240
closed month firsts (`n_refused` when full); `books.monthend` (T647d) folds the same facts and should agree.

## Values read from state (ruling T1)

Every count is clamped to its array before it is used as an index, every pool offset is checked against the pool,
day differences and sums are computed in 64 bits with checked additions, and the month walk is bounded by
`eutime` (2000..2099). `tests/bankbook_stored_test.c` presets counts at `UINT32_MAX` and extreme days and amounts.

## Old cases

| Old file | Cases | Here |
|---|---|---|
| `bankbook_account_test` | 9 | `bankbook_account_test` (8 ported; `a_fact_copies_corr_and_time` has no counterpart: the runtime sets the head) plus a change with given bits, the reserved bytes, and the answer |
| `bankbook_statement_test` | 8 | `bankbook_statement_test` (7 ported; `an_update_that_changes_more_than_the_file` became `an_attach_keeps_every_held_field_but_the_file`: an update reads only the file, so `CHANGED` cannot happen for a statement) plus dropped requests |
| `bankbook_line_test` | 9 | `bankbook_line_test` (all; the line's own `line`, `account` and `void_reason` fields are gone from the request) plus `bankbook_batch_test` (7 new) |
| `bankbook_text_test` | 6 | `bankbook_text_test` (4): texts arrive whole, so part order, part restarts and part zero have no counterpart; bad texts are in `bankbook_batch_test` |
| `bankbook_void_test` | 4 | `bankbook_void_test` (all, through `bankbook_void_problem` and the `voided` fold) plus a fold that cannot place |
| `bankbook_coverage_test`, `bankbook_names_test` | 7, 3 | the same names |
| `bankbook_select_test` | 7 | the same, except `bankbook_accounts` (a list copy) which is not kept; `bankbook_lines_between` with no output array now reports 0 matched |
| `bankbook_capacity_test` | 4 | the same; the pool case is sized for 1 MiB |
| `bankbook_replay_test` | 3 | the same plus `refold_gives_the_same_state` |
| `bankbook_layout_test` | 6 | `bankbook_module_test` (descriptor, pinned sizes, broken answers, kit against direct) |
| `bankbook_hub_test` | 4 | none: there is no hub |

`bankbook_fuzz` drives a plain-C model of the old rules (`tests/bankbook_model*.c`) with accounts, statements, line
batches, month closes and voids, after stored facts with extreme days and amounts, through direct calls, and one run
in 64 again through the kit, comparing the book bytes.

## Mutation check

| Guard | Mutation | Directed test | Fuzz |
|---|---|---|---|
| a known ref is held or changed (`bankbook_known_problem`) | never known | `an_equal_line_from_an_overlapping_statement_makes_nothing` and 8 more | fails |
| a line in a closed month (`bankbook_line_standing`) | check removed | `a_line_in_a_closed_month_is_refused_but_a_reimport_makes_nothing` and 3 more | fails |
| days of a changed account keep its statements and lines (`bankbook_update_problem`) | check removed | `a_closed_day_before_a_held_line_is_refused`, `..._held_statement_...` | fails |
| a new statement equal to a held one (`bankbook_addition_problem`) | check removed | `a_new_statement_gets_the_next_id_and_a_retry_makes_nothing` and 2 more | fails |
| a party account is `[A-Z0-9]` (`bankbook_bytes_fit`) | check removed | `a_party_account_with_small_letters_is_stopped` | fails |
| a value day within 7 days (`bankbook_value_day_ok`) | 8 allowed before | `a_nightly_aggregate_keeps_its_night_within_seven_days` | fails |
| the line count clamped to the array (`bankbook_lines_used`, T1) | clamp removed | `put_line_on_a_stored_count_past_the_limit_is_refused`, `selectors_on_stored_counts_past_the_limits_stay_inside` | clean: the fuzz never stores counts past the arrays |

Each mutant was built in release with the package's tests and the fuzz binary, run with `-seed=1 -runs=200000`, and
the source restored.

## Facts for the views (T649f)

`bankbook_account_label(book, account, &label)` gives an account's label bytes, the stored length held to
`BOOKS_LABEL_MAX`; false (and an empty label) when there is no such account. The views format it (`books_labels`).
`tests/bankbook_label_test.c` covers it and `tests/mutate.sh <worktree>` mutates each of its guards.
