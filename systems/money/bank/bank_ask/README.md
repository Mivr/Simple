# bank.ask

The argument module of Money's six bank tools (`plan/wave5/port.md` 4.1, 4.5 and the T645d row; `plan/wave5/host.md`
5.1 its shape). It reads the raw arguments of a `call.asked` with `lib/view/args`, `argday`, `argnum`, `argtext`,
`argcode` and `argpick` in the order and with the texts of the old `banktool` (`systems/club/bank/banktool`), looks up
what the old tool looked up before it submitted (the beneficiary in the wallet, the invoices and their payment state,
the request), and turns the call into a typed request (`bank.payreq_request`, `bank.payreq_mark_paid`,
`bank.payreq_cancel`) or a closing answer (`bank.answered_card`, `bank.answered_requests`). It replaces the argument
half of `banktool`; the replies are the views'.

| Part | Content |
|---|---|
| module name | `bank.ask`; descriptor `bank_ask_module` (`src/bank_ask_glue.c`) |
| handles | `call.asked` (`BANK_CALL_ASKED`, with its tail: the arguments object) |
| emits | exactly one of `bank.payreq_request`, `bank.payreq_mark_paid`, `bank.payreq_cancel`, `bank.answered_card`, `bank.answered_requests` per call that is not dropped |
| reads | `money.bank` (T642c), `money.invoices` (T642d), `money.ledger_shared` (T642b), `bank.wallet` (T645b), in that order |
| state | none; scratch `bank_ask_scratch` (arena 262,144 and text 4,096 bytes, 266,240) |
| tool index | `call.ticket.tool` is the row of `bank_table`: 0 `get_card_income`, 1 `get_wallet`, 2 `request_payment`, 3 `list_payment_requests`, 4 `mark_payment_paid`, 5 `cancel_payment_request` (`BANK_ASK_TOOL_*`) |

The module is pure: no writable data, no I/O, no call into another module, no allocation, no recursion. Two reads go
beyond the row's dependencies: `money.ledger_shared`, because the payment state of an invoice paid in cash depends on
whether its ledger entry is voided (as `payreq`, T645c), and `bank.wallet`, because `beneficiary_id` names a wallet
beneficiary (T645b notes).

## Order of checks

1. A `call.asked` whose fixed part is outside the ranges the answers accept (`ticket.tool` above 159, a caller outside
   1..3, a non-zero reserved byte, a system outside 1..16, a slot outside 1..5, `args_bytes` above 65,472) is dropped
   without an answer (rulings AQ1, AF2).
2. A missing selector, no scratch or a smaller one, a tool of 6 or more, a tail not as long as `args_bytes`, or
   arguments that are not a JSON object (not JSON, a duplicate key, another JSON type): the closing answer `{BROKEN}`
   with the old internal-failure text `the bank tools are not available.` as its tail. Tools 0, 1 and 6 or more answer
   with `bank.answered_card`, tools 2 to 5 with `bank.answered_requests`.
3. The unknown-key check over the whole object: `unknown argument: <key>.`, the key cut to 64 bytes on a UTF-8
   boundary, control bytes shown as `?` (`ARGS_ECHO_QUESTION`, as `banktool`).
4. The arguments in `banktool`'s order; the first failure is `{BAD_ARGUMENTS}` with the text in the tail and no line
   end (the view adds the `\n`).

| Tool | Order and texts |
|---|---|
| `get_card_income` | `date`, `from_date`, `to_date` (each `argday_day_2000`: `<name>: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.`); `date` with either of the others: `date: give either date or from_date and to_date.`; the range: `from_date` alone runs six nights on, cut at tonight when it crosses it; `to_date` alone runs six nights back; neither is the last seven nights to tonight; the ends are kept inside 2000-01-01..2099-12-31; `to_date: must not be before from_date.`; `to_date: give at most 62 nights from from_date.`; `offset` 0..1024: `offset: give a whole number from 0 to 1024.` |
| `get_wallet` | `include_archived` (`include_archived: give true or false.`), `from_date` (default 2000-01-01), `to_date` (default today, kept inside the days), the date texts, `to_date: must not be before from_date.` |
| `request_payment` | exactly one of `beneficiary_id` and `iban` (a `null` member is present): `give either beneficiary_id or iban.`; `beneficiary_id` (a wallet id that names a beneficiary: `beneficiary_id: give a beneficiary_id from get_wallet.`) or `iban` (`argcode_iban_checked`: `iban: give 15 to 34 letters and digits starting with a country code and two digits; spaces are removed.`); `amount` (required, `argnum_euro_9` 0.01..100000: `amount: give euro from 0.01 to 100000 with at most two decimals.`); `reason` (required, `argtext_printable` 1..140 bytes: `reason: give 1 to 140 bytes of text without line breaks (about 70 Cyrillic or 140 Latin letters).`); `due_date` (required, the date text, then today..today+366: `due_date: give a date from today to <date>.`); `invoice_ids` (`argpick_distinct_ids` 1..16 ids of 1..999999999: `invoice_ids: give 1 to 16 different invoice ids.`, then each in order must exist: `invoice_ids: no invoice <n>.`) |
| `list_payment_requests` | `status` (`open`, `paid`, `cancelled`, `all`, exact: `status: give open, paid, cancelled or all.`, default open), `request_id` (1..2048: `request_id: give a whole number from 1 to 2048.`, then `request_id: no request <n>.`), `offset` 0..2048 (`offset: give a whole number from 0 to 2048.`) |
| `mark_payment_paid` | `request_id` (`request_id: required.`, the range and existence texts), `paid_date` (the date text, default today, then today-366..today: `paid_date: give a date from <date> to today.`) |
| `cancel_payment_request` | `request_id` as above |

Then the checks the old tool made against the books before it submitted, as typed refusals
(`bank.answered_requests {REFUSED}` with `refusal`):

| Tool | Order |
|---|---|
| `request_payment` | the beneficiary gone (`BENEFICIARY_GONE`, `account` set; archived beneficiaries are still paid); each invoice in order not payable (`INVOICE_PAID`, `INVOICE_IN_REQUEST` with `other_request`, `INVOICE_NOT_PAYABLE`; a link to a cancelled request or a voided entry is dead and accepted); then each invoice's IBAN (`INVOICE_NO_IBAN`; `INVOICE_OTHER_IBAN` with the invoice's IBAN as the tail); the request list full (`LIST_FULL`); a stored beneficiary IBAN shorter than 15 (`NOT_VALID`, `module_reason` `BANK_PAYREQ_REJECT_BAD_IBAN`). Every refusal carries the request's IBAN in `iban`/`iban_len` and `invoice` the failing id |
| `mark_payment_paid`, `cancel_payment_request` | the request paid (`REQUEST_PAID`, `paid_day` its day or 0 outside the days) or cancelled or of a status this module does not know (`REQUEST_CANCELLED`); for mark, a default paid day outside 2000..2099 (`NOT_VALID`, `module_reason` `BANK_PAYREQ_REJECT_BAD_DATE`) |

## Outputs

Every record starts with the `call.asked` fixed part copied whole; reserved bytes are zero.

| Tool | Record | Fields set | Tail |
|---|---|---|---|
| `get_card_income` | `bank.answered_card {READ}` | `night` (with `date`) or `from_day`, `to_day`; `offset` | none |
| `get_wallet` | `bank.answered_card {READ}` | `from_day`, `to_day`, `dates_given` (1 from, 2 to), `include_archived` | none |
| `request_payment` | `bank.payreq_request` | `amount_cents`, `due_day`, `iban_len`, `iban` (compacted), `invoice_count`, `invoices` | the reason |
| `list_payment_requests` | `bank.answered_requests {READ}` | `status`, `request` (0 for a list), `offset` | none |
| `mark_payment_paid` | `bank.payreq_mark_paid` | `request`, `paid_day` | none |
| `cancel_payment_request` | `bank.payreq_cancel` | `request` | none |
| any, refused | the closing answer `{BAD_ARGUMENTS}` | nothing else | the argument text |
| any, broken | the closing answer `{BROKEN}` | nothing else | `the bank tools are not available.` |

"Today" and "tonight" are the local day and the night (noon to noon) of the head time (D11), Bulgarian time with
summer time (`eutime`, base offset 7,200 s). An unknown head time (`INT64_MIN`) counts as second 0, as `ask_cash`
does: its defaults and windows then name 1970 and are refused by the day ranges.

## Values from state (T1, D41)

Every stored count is cut to its table (`money_bank_requests_used`, `money_invoices_used`, `wallet_payees_used`,
`n_entries` against the ledger table) by the selectors' accessors; an invoice's IBAN index is checked against
`n_ibans` and the table, its length against the entry; a stored beneficiary IBAN longer than 34 is cut to 34
(`wallet_payee_iban`); a stored paid day outside 2000..2099 is echoed as 0; a stored request status this module does
not know reads as cancelled, as the old tool's `else`. The only arithmetic is on the head time's days (today ± 366,
tonight - 6), which `eutime` keeps within 0..84,006, and on argument days, which are inside 2000..2099. The fuzz
target builds a fixture of fifteen invoices, four requests, two ledger entries and two beneficiaries, then changes up
to 12 stored fields to extremes (counts 0, one past each table, `UINT32_MAX`; references past each table; IBAN
indexes and lengths past their arrays; any status, kind, verdict, flag and reader state; paid days from `INT32_MIN`
to `INT32_MAX`), and only then delivers.

## Texts of `port.md` 6.3

The three bank texts 6.3 lists are argument texts of this module: 113 (`date: give a date ...` of `get_card_income`)
in `a_card_date_outside_the_days_is_named`, 182 (`from_date: ...`) in `a_card_from_date_outside_the_days_is_named`,
131 (`due_date: ...`) in `a_due_date_outside_the_days_is_named`.

## Choices

- `INVOICE_OTHER_IBAN` carries the invoice's IBAN as the tail and the request's in `iban`, so a view can name both.
- A stored beneficiary IBAN of a bad length, and a default paid day outside the days (only from a head time past 2099
  or unknown), are refused here as `NOT_VALID` with the `module_reason` `payreq` would have given, instead of sending
  a request `payreq` would reject.
- The card list end is cut at 2099-12-31 and tonight is kept inside the days before the default range is made (the
  catalog's day range); the old tool differs only for head times past 2099.
- A tool of 6 or more is answered `{BROKEN}` on `bank.answered_card`.

## Files

| File | Content |
|---|---|
| `bank_ask.h` | `bank_ask_scratch`, the tool indexes, the limits and the descriptor |
| `src/bank_ask_on.c` | the handler: envelope, selectors, scratch, tool and tail checks, the reader, the closing answers, the clock |
| `src/bank_ask_card.c`, `_wallet.c`, `_request.c`, `_list.c`, `_close.c` | the tools |
| `src/bank_ask_allowed.c` | the book checks of `request_payment` and the request it sends |
| `src/bank_ask_text.c` | days and numbers in texts, the request id, the day range |
| `src/bank_ask_glue.h`, `src/bank_ask_glue.c` | the glue of `runtime.md` 5.2 |
| `tests/bank_ask_bench.c`, `_world.c`, `.h` | the bench: the bank catalog with this module and a `bank.wallet` stand-in, the real `money.bank` and stand-ins for `money.invoices` and `money.ledger_shared` as shared instances on the kit; builders for the four books; a direct harness for what the kit cannot deliver |
| `tests/bank_ask_args_test.c` | every case of the old `banktool_args_test.c` with its text |
| `tests/bank_ask_request_test.c` | the request cases of the old `banktool_request_test.c`: refusals, their order, the request sent |
| `tests/bank_ask_close_test.c` | the argument and refusal halves of the old `banktool_close_test.c` |
| `tests/bank_ask_read_test.c` | the ranges of the old card and wallet cases, the clock, texts 113, 182, 131 |
| `tests/bank_ask_call_test.c` | broken and dropped calls, the call prefix, one record per call, the descriptor |
| `tests/bank_ask_stored_test.c` | stored extremes (T1) |
| `tests/bank_ask_model*.c`, `.h`, `tests/bank_ask_fuzz.c` | structured arguments against a model in standard C written from `banktool` (its own JSON, day texts, IBAN check, payment state and a table of days for the head times), and arbitrary fixed parts and tails; one input in 256 through the kit, the rest straight to the handler |

## Old cases (D24)

`banktool_args_test.c`, all 12: kept by name in `bank_ask_args_test.c`. `every_tool_refuses_a_non_object_and_an_unknown_argument`
now expects `{BROKEN}` for a non-object (host 4.9: Front sends only objects); `every_tool_says_when_a_slice_is_missing`
is a view without its selectors.

`banktool_request_test.c`: `each_unpayable_invoice_is_refused_before_anything_is_submitted`,
`the_second_of_two_invoices_failing_refuses_both`, `dead_links_are_accepted_and_relinked`,
`a_gone_beneficiary_is_refused` and `a_full_list_is_refused_before_submitting` keep their names (the refusal or the
request sent is pinned; the line the old tool printed is the view's). The warnings and the reported rejections
(`a_refused_link_is_a_warning_and_the_next_is_tried`, `a_sum_that_differs_is_a_warning`,
`rejections_and_failures_of_the_request_are_reported`, `the_reason_travels_in_parts`,
`a_reason_part_lost_is_a_warning`) are `payreq`'s and the view's.

`banktool_close_test.c`: `mark_paid_defaults_to_today_and_shows_the_request`,
`a_closed_request_is_refused_without_submitting`, `cancel_shows_the_cancelled_request`,
`one_request_shows_what_to_enter_while_open`, `lists_filter_by_status_with_counted_headers` and
`a_long_list_pages_by_fifty` keep their names for their argument half; the rest are the view's.
`banktool_card_test.c` and `banktool_wallet_test.c`: `the_last_seven_nights_are_listed_newest_first`,
`a_range_lists_each_night_with_a_record`, `one_night_shows_every_viva_figure_that_is_not_zero`,
`wallet_transactions_are_listed_newest_first_by_local_day` and `archived_beneficiaries_only_when_asked_and_gone_never`
keep their names for the range or flag they ask for; every other card, wallet, example and table case is a reply or
a catalog row. `banktool_fuzz.c` is replaced by `bank_ask_fuzz.c` here and the views' fuzz targets.

## Mutation check

Each key guard of `src/` was broken once, alone; the san build of the package's tests and the fuzz target
(`-seed=1 -runs=200000`, a local run of the fuzz build) were run each time against the final tests and fuzz, and
`src/` was restored with `git checkout` (clean after every run). The fuzz column is the input count the run had
reached when it stopped on the mutant.

| Mutant | File | Guard broken | Directed tests failing | Fuzz stopped near |
| --- | --- | --- | --- | --- |
| M1 | `bank_ask_on.c` | a tool of 159 (`CALL_TOOL_MAX`) is dropped | 1 (`a_tool_past_the_table_is_broken_on_the_card_answer`) | 10,534 |
| M2 | `bank_ask_on.c` | a tail longer than `args_bytes` passes | 1 (`a_tail_unlike_its_length_is_broken`) | 1,495 |
| M3 | `bank_ask_on.c` | no scratch size check | 1 (`no_scratch_or_a_small_one_is_broken`) | 1,566 |
| M4 | `bank_ask_request.c` | a due date of today is refused | 1 (`due_date_runs_from_today_to_a_year_ahead`) | 11,493 |
| M5 | `bank_ask_close.c` | a paid date of today is refused | 7 | 2,114 |
| M6 | `bank_ask_card.c` | 63 nights pass | 1 (`card_income_checks_dates_then_the_range_then_offset`) | 16,366 |
| M7 | `bank_ask_allowed.c` | a full request list is not refused | 2 | 22,047 |
| M8 | `bank_ask_allowed.c` | a gone beneficiary is paid | 2 | 12,625 |
| M9 | `bank_ask_allowed.c` | a stored beneficiary IBAN of 1 to 14 bytes is sent | 1 (`a_stored_beneficiary_iban_of_a_bad_length_is_not_valid`) | 29,774 |
| M10 | `bank_ask_text.c` | a stored day of 1999-12-31 is echoed | 1 (`a_stored_paid_day_outside_the_days_is_echoed_as_zero`) | 114,364 |
| M11 | `bank_ask_text.c` | a shown day past 2199-12-31 is not cut | 1 (`the_due_window_names_its_last_day_from_the_call_time`) | 89,673 |
| M12 | `bank_ask_text.c` | request 3 is found without a record | 1 (`a_request_beyond_the_count_is_not_found`) | 30,840 |
| M13 | `bank_ask_request.c` | invoice ids up to 100 need not exist | 1 (`invoice_ids_are_one_to_sixteen_different_existing_ids`) | 13,565 |
| M14 | `bank_ask_card.c` | a range from tonight runs past it | 1 (`a_range_lists_each_night_with_a_record`) | 4,778 |
| M15 | `bank_ask_allowed.c` | `other_request` is not named | 1 (`each_unpayable_invoice_is_refused_before_anything_is_submitted`) | 26,491 |
| M16 | `bank_ask_on.c` | slot 6 is answered | 1 (`an_address_outside_its_ranges_is_dropped`) | 15,596 |
