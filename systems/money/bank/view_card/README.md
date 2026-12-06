# bank.view_card

The view module of Money's two card and wallet read tools (`plan/wave5/port.md` 4.1, 4.5 and the T645e row; `plan/wave5/host.md`
5.2, 11.4; rulings D29, D35, D43, T1): it turns the closing record `bank.answered_card` of `bank_ask` (T645d) into the bytes a
client gets, as one `call.reply` of rows (`lib/view/rows`), with every text of `get_card_income` and `get_wallet` of the old module
`systems/club/bank/banktool`. The replies of the four payment request tools are `view_requests`' (T645f).

| Part | Content |
|---|---|
| module name | `bank.view_card`; descriptor `view_card_module` (`src/view_card_glue.c`) |
| handles | `bank.answered_card` (`BANK_ANSWERED_CARD`, with its tail: the argument error text or the internal-failure text) |
| emits | `call.reply` (`BANK_CALL_REPLY`), exactly one per answer, `conn` the answer's `call.ticket.conn` |
| reads | `money.bank` (the Viva nights and payments), `money.sales_shared` (the receipts), `bank.wallet` (balances, beneficiaries, transactions), in that order |
| state, selector | none; the module is pure |
| scratch | `view_card_scratch`, 23,072 bytes: the match of one night (`cardpay_match`, 20,592) and the pointer lists of a range (62 nights of each side), of the beneficiaries (128), the balances (8) and the transactions (50) |
| uses | `cardpay_match_night` (T645a, the same subsystem) and the selectors of `money_bank`, `money_sales_shared` and `wallet` |

The tool is `call.ticket.tool`: 0 `get_card_income`, 1 `get_wallet` (`VIEW_CARD_TOOL_*`, equal to `BANK_ASK_TOOL_*`). The head time of the
answer is the call time: "tonight" is the night (noon to noon, Bulgarian time with summer time, base offset 7,200 s) of the head time,
and an unknown head time counts as second 0, as `bank_ask` does. Nothing else about the call time is needed: the answer carries the
resolved nights and days.

## What each answer prints

| Outcome | Text | `is_error` |
|---|---|---|
| `READ`, tool 0, `night` set | one night: `Night <date> (<weekday>): ...` with the state line (not started, final on both sides, or not final with the two marks), the Viva figures, the receipts, the difference, the matching line, then the Viva payments without a receipt (as many as fit the budget, each with its suggestion), the receipts without a payment and the suggested lines; a night with no record on either side `Night <date> (<weekday>): no card payments on either side.` or `: not started.` | 0 |
| `READ`, tool 0, no `night` | `Card income <from> to <to>: <n> night(s) with card money, Viva <v> EUR, receipts <r> EUR, difference: ...` and one line per night with a record, newest first (final or not, Viva figure and count, receipts, tips, which side is more); with no night `No card income from <from> to <to>.` | 0 |
| `READ`, tool 1 | `Viva wallet: <n> wallet(s), <m> saved beneficiary(ies).`, one line per wallet, the saved beneficiaries (archived ones only with `include_archived`, gone ones never; `<k> more saved beneficiaries not shown.` when the budget ends the list), the wallet transactions newest first (`Wallet transactions <from> to <to>: <n>.`, at most 50) or `Wallet transactions: not available yet (...)`; a book with no wallet and no beneficiary `Viva wallet: not read from Viva yet; see get_sync_status.` | 0 |
| `BAD_ARGUMENTS`, `BROKEN` with a tail | the tail and a line feed (the ask's texts carry none) | 1 |
| anything else | `the bank tools are not available.` and a line feed (the old text of a tool with no bound slices) | 1 |

"Anything else" is what the old tool never met and the new chain cannot give, but a stored record can (ruling T3: a reply is still
given so the call ends): a tool above 1 (the ask answers a tool of 6 or more `BROKEN` on this record); an outcome other than `READ`,
`BAD_ARGUMENTS` and `BROKEN`; a text length unlike the tail; a `READ` with a tail, a `BAD_ARGUMENTS` or `BROKEN` with none; a night,
a first or last day outside 2000-01-01 to 2099-12-31; a card range of more than 62 nights or inverted; a wallet range inverted;
`dates_given` above 3 or `include_archived` above 1; a missing selector or scratch.

Dates are `YYYY-MM-DD` (days outside 0..84,005 are clamped as the old tool did), times local `YYYY-MM-DD HH:MM`, amounts euro with
two decimals (the old `put_cents` writes ` EUR` after an amount in euro, a wallet of another currency prints the bare amount), a
transaction amount with its sign. User texts (beneficiary names, the transaction note) are written as they are (`rows_text`, D43;
the old tool wrote them with `core_buf_put_str`); an empty one is `-`. The ids are the lower-case UUID text of the 16 bytes
(payments, transactions) or `wallet_id_to_text` (a wallet beneficiary: decimal when the upper 8 bytes are zero).

## The budget (D29)

The text is at most 24,000 bytes, and a list stops at a record boundary with 128 bytes kept for the closing line, as in the old tool:

- one night: the Viva payments without a receipt are listed from `offset` as many as fit together with their suggested till lines
  (each payment is measured with its suggestion, the heading and the receipts line are kept back), the rest is announced with `<k> more
  not shown; call again with offset <n>.`; the receipts without a Viva payment fill what is left and `<k> more receipts without a Viva
  payment not shown.` closes their list;
- `get_wallet`: the transactions are measured first (a stack of at most 50 lines), then the beneficiaries fill what is left and `<k>
  more saved beneficiaries not shown.` closes their list.

The measuring uses `rows_shown`, `rows_restore` and the same fill in both passes of `rows_prepare` and `rows_fill`.

## Values from state (T1, D41)

Every number from the answer is checked in code before it is used (nights and days within 2000..2099, at most 62 nights, so no loop
runs long and no `to_day + 1` wraps); the match's counts are cut to its arrays; a stored count of a table is cut by the owners'
selectors; a stored text length is cut to its field (note 20, IBAN 34, names 52); a stored time is clamped to 0..84,005 days before
it is printed; stored 64-bit sums and differences saturate (`bank_lines_sum` of the helper library `bank_lines`, `view_card_sub`; a stored difference of `INT64_MIN` prints
as `INT64_MAX` on the "receipts have" side, one cent short of its true size: only a stored record can hold it); the budget
arithmetic cannot wrap (`view_card_budget_after`).

## Where the new text differs from the old

- The old tool read the call time when it ran; the view reads the time of the answer's step (the same step).
- A wallet amount or a transaction amount of `INT64_MIN` is printed whole (the old negated it, a signed overflow).
- The old tool answered `the bank tools are not available.` when one of its slices was missing; the view does the same for a missing
  selector, a missing scratch and for every record it never met (see above).
- `get_wallet` prints the date of the last transaction shown by the clamped time (the old code printed an unclamped day).

## Files

| File | Content |
|---|---|
| `view_card.h` | shapes, keys, limits, `view_card_scratch`, the descriptor |
| `src/view_card_on.c` | the handler, the plan (which text, error or not), the checks of the answer |
| `src/view_card_put.c`, `src/view_card_ids.c`, `src/view_card_figures.c` | dates, weekdays, local times, money, counts, the cut line; the UUID and account texts; the saturating arithmetic, the difference sentence |
| `src/view_card_night.c`, `src/view_card_list.c`, `src/view_card_unmatched.c` | one night; the list of nights; the unmatched payments and receipts |
| `src/view_card_wallet.c`, `src/view_card_wallet_txn.c` | the wallet; its transactions |
| `src/view_card_text.c` | the argument error, the internal failure, the broken text |
| `src/view_card_glue.h`, `.c` | the glue of `runtime.md` 5.2 |
| `tests/view_card_bench.c`, `_seed.c`, `_story.c`, `.h` | the bench (the bank catalog with this module, `bank.wallet` as an instance and `money.bank`, `money.sales_shared` as shared stand-ins, all three preset before each delivery), seeds built through the owners' folds (`money_bank`, `money_sales_shared`, `wallet`), the week of the old tests and the wallet story, a direct harness for what the kit cannot deliver (a record outside the layout, a missing selector or scratch, an unknown head time) |
| `tests/view_card_night_test.c` | the cases of the old card and example tests for one night |
| `tests/view_card_list_test.c` | the list of nights |
| `tests/view_card_wallet_test.c` | the cases of the old wallet tests and example |
| `tests/view_card_paging_test.c` | the kept window, the long night, the receipts that do not fit, the beneficiaries that do not fit |
| `tests/view_card_text_test.c` | `user_texts_are_written_as_banktool_wrote_them` (every byte value 0 to 255), the texts of the ask |
| `tests/view_card_broken_test.c`, `view_card_stored_test.c`, `view_card_clock_test.c`, `view_card_reply_test.c` | the records no tool gives, stored extremes, the head time, one reply per answer and the descriptor |
| `tests/view_card_model*.c`, `.h`, `tests/view_card_fuzz.c` | a model in plain C written from the old `banktool` (its own text builder, writing the old code's measure-and-cut budget logic on a char buffer; it reads the state through the owners' selectors and `cardpay_match_night`, never through this module), and the fuzz target: pairs, lone payments and receipts, marks, wallets, beneficiaries and transactions, then up to 11 stored fields set to extremes, then an answer with extreme fields, compared byte for byte; 255 in 256 inputs go straight to the handler, the rest through the kit |

## Old cases (D24)

`banktool_card_test.c`, all nine cases, by name: `the_last_seven_nights_are_listed_newest_first`, `a_range_lists_each_night_with_a_record`
(the ranges the ask resolves are the answer's `from_day` and `to_day`; the three defaults are `bank_ask`'s), `one_night_shows_every_viva_figure_that_is_not_zero`,
`a_night_without_records_and_a_future_night`, `a_side_never_read_says_so`, `summer_and_winter_times_are_local`,
`a_night_older_than_the_kept_window_shows_totals_only`, `a_long_night_pages_within_the_text_budget`, `receipts_that_do_not_fit_are_counted`.
`banktool_wallet_test.c`: `nothing_read_says_so`, `archived_beneficiaries_only_when_asked_and_gone_never`,
`wallet_transactions_are_listed_newest_first_by_local_day`, `many_beneficiaries_stop_at_the_text_budget` and the get_wallet half of
`a_name_equal_to_the_friendly_name_is_shown_once`; the block of what to enter and the list of requests
(`the_block_names_saved_archived_and_unsaved_ibans` and the request half) are `view_requests`'. `banktool_examples_test.c`:
`the_card_income_example_is_exact` and `the_wallet_example_is_exact`; the request and list examples are `view_requests`'.
`banktool_args_test.c`, `banktool_request_test.c`, `banktool_close_test.c` and `banktool_table_test.c` are the ask's and the catalog's;
`banktool_fuzz.c` is replaced by `bank_ask_fuzz` and `view_card_fuzz`. The texts of `port.md` 6.3 for bank (113, 131, 182) are argument
texts of `bank_ask`.

## Fuzz and mutation check

`view_card_fuzz` (`-seed=1 -runs=200000`, the built binary run locally) ran clean: 200,000 runs in 221 seconds, about 1 ms a run. Each
run clears the three books, seeds pairs of a Viva payment and a receipt, lone payments and receipts, the two marks, wallets,
beneficiaries (archived, with names, with empty names) and transactions, in one run in 256 a bulk of 150 to 1,100 payments for the
paging, then folds up to 11 stored fields set to extremes (night sums, payment times and amounts, marks, balances, transaction amounts,
text lengths, counts), in one run in 16 every night sum of both sides at `INT64_MAX` or `INT64_MIN`, and only then delivers an
answer with extreme days, offsets, flags, outcomes, tools, tails and head times. 63 in 64 runs call the handler straight, the rest go
through the kit (when the answer is inside the layout). The reply is compared byte for byte with the model of `tests/view_card_model*.c`
(for a read), with the tail and a line feed (for a text outcome) or with the internal-failure text (for everything else).

The module has no state, so there is no table of guards of a state; ten guards of the plan, the clock and the budgets were broken
once each, alone (a source edit, the san build of the package's tests and the fuzz build run for up to 200,000 runs), and `src/` was
restored with `git checkout` (clean after every run). The fuzz column is the run it had reached when it stopped on the mutant.

| Mutant | File | Guard broken | Directed tests failing | Fuzz stopped near |
| --- | --- | --- | --- | --- |
| M1 | `view_card_on.c` | a tool 2 is answered like a card read | 1 (`a_tool_the_ask_never_gives_is_not_available`) | 152,496 |
| M2 | `view_card_on.c` | 63 nights pass | 2 (`a_range_of_62_nights_is_listed_and_63_is_not_available`, `a_card_query_the_ask_never_gives_is_not_available`) | 75,185 |
| M3 | `view_card_night.c` | tonight is "not started" | 1 (`the_head_time_decides_which_night_is_not_started`) | 99,571 |
| M4 | `view_card_unmatched.c` | a payment that fills the page exactly is cut | 1 (`a_page_filled_to_the_last_byte_lists_its_last_payment`) | not stopped in 200,000 runs |
| M5 | `view_card_unmatched.c` | a receipt that fills its room exactly is cut | 1 (`a_receipt_ending_on_the_last_byte_is_listed`) | not stopped in 200,000 runs |
| M6 | `view_card_figures.c` | a sum past the largest 64-bit figure wraps | 1 (`stored_sums_of_the_largest_nights_saturate`) | 100,350 (the sanitizer) |
| M7 | `view_card_wallet.c` | a beneficiary that fills its room exactly is cut | 1 (`a_beneficiary_ending_on_the_last_byte_is_listed`) | not stopped in 200,000 runs |
| M8 | `view_card_wallet_txn.c` | a stored note length past 20 is printed | 1 (`stored_text_lengths_past_their_fields_are_cut`) | 103,065 |
| M9 | `view_card_wallet_txn.c` | the last day of the transactions is cut | 1 (`dates_choose_the_days_of_the_transactions`) | 62,808 |
| M10 | `view_card_list.c` | a night with one side only is not counted | 4 | 77,376 |

The three budget mutants (M4, M5, M7) are killed by a directed test and not by the fuzz: a boundary at the exact last byte of a budget is
met by no random input, so `tests/view_card_exact_test.c` builds each page to the last byte (it renders a page, reads from the text how
many bytes of room are left, and lengthens terminals, receipt numbers or names by exactly that many digits and letters). The fuzz
gained the run in which every night sum is extreme, which kills M6 at once.
