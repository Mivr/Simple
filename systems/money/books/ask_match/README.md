# money.books ask_match

The `books.ask_match` module of the `books` subsystem of Money: the old `booktool` argument checks for the matching
group, over the bank book `books.book` (T647a), the matches `books.matches` (T647b) and the shared selectors
`money.ledger_shared`, `money.invoices`, `money.bank` and `money.venue`. Contract: `plan/wave5/port.md` row T648d (of
T648c–e), D8, D24, D28 and T1; the house choices of `ask_lines` (T648c), `invoices_ask` and `bank_ask`.

## Contract (D8)

The module handles one kind, `call.asked`, and reads six selectors in this order: `books.book`, `books.matches`,
`money.ledger_shared`, `money.invoices`, `money.bank`, `money.venue`. It holds no state; its scratch is
`ask_match_scratch` (a 256 KiB arena for the argument reader and a 4 KiB text buffer: 266,240 bytes). Each call of one
of its tools ends in exactly one output:

| Tool | Refused | Accepted |
|---|---|---|
| 5 `suggest_matches` | `books.answered_match` | `books.suggest` (answered by `rules`, T648a) |
| 6 `apply_certain_matches` | `books.answered_match` | `books.apply_suggestions` (answered by `planner`, T648b) |
| 7 `match_money` | `books.answered_match` | `books.match` (tail: 1 to 32 `books_match_member`) |
| 8 `dissolve_match` | `books.answered_match` | `books.unmatch` (tail: the why text) |
| 9 `void_bank_entry` | `books.answered_match` | `books.void` |

A refused call answers `BAD_ARGUMENTS` with the old error text (without its line break) in the tail; the view
(`view_match`, T649b) adds the line break.

## Order of checks

1. An envelope out of range (tool above `CALL_TOOL_MAX`, a reserved byte, a caller, system or slot out of range,
   `args_bytes` above `CALL_ARGS_MAX`) is dropped with no output. Tools 0 to 4 (`ask_lines`) and 10 and above
   (`ask_close`; `ask_lines` answers 21 and above `BROKEN`) are dropped too.
2. As the old tool, the books are checked before the arguments: no `books.book` answers `BROKEN` with "the bank books
   are not available."; for tools 5 to 8 a missing `books.matches` (or another of the five reads) answers `BROKEN` with
   "matching is not available yet."; `void` needs only the book, as the old void did.
3. A missing or short scratch, a tail whose length is not `args_bytes`, arguments that are not one JSON object, or a
   reader that fails without a text (an exhausted arena) answer `BROKEN` with "the bank books are not available.".
4. Unknown argument names: "unknown argument: NAME.", the name cut to 64 bytes on a character boundary, control bytes
   shown as `?`.
5. Each field in the old order:
   - `suggest_matches`: `month`, `account` (label or id, looked up in the book), `source`, `offset`; then account with
     source cash.
   - `apply_certain_matches`: `month` (required), `account`.
   - `match_money`: the four id lists, `amounts`, `reason`, `class`, `night`, `payee` (id or email, looked up in
     `money.venue`), `note`, `each`; then money given (`line_ids` or `cash_ids` not empty); then each id looked up
     (lines, cash entries, invoices, requests, in that order); then the plan of at most 32 items; then the rules that
     join the why fields (class, night, payee, note); then `each`; then every `amounts` key must name an item of the plan.
   - `dissolve_match`: `match_id` (required, looked up in `books.matches`), `why` (required).
   - `void_bank_entry`: `line_id`, `statement_id`, `void_reason` (required); then exactly one of the two ids; then the
     line or statement looked up in the book.

The closed-month, voided, dissolved, in-match and balance refusals are the planner's: the old tool made them from
state after the argument checks, and the planner answers them with the same words through the view.

## The request

- `suggest`: `from_day` and `to_day` the month given, or last month from the call's local day (`eutime_local_day`,
  UTC+2; an unknown time counts as 1970, and the day is kept within 2000-01-01 and 2099-12-31, so the default is at
  least 2000-01, as in `ask_lines`); `month_given` is always 1 (the old reply always names the month); `source` bank
  unless cash is given; `offset` as given (paging is the view's).
- `apply_suggestions`: the first day of the month and the account (0 for all).
- `match`: the plan's members in the old order: lines, cash entries, invoices, the invoices linked to each request
  (`money_invoices_of_request`, an invoice already listed is not added twice), then the requests. The reason is not a
  member: the planner adds it (T648b), so the members plus one reason are at most 32. `amounts` set the member's
  `amount_cents` with `amount_given` 1, or `reason_cents` with `reason_cents_given` 1; the planner signs them. The note
  travels inline (`note_len`), `night` as a day, `payee` as the person id, `each` 0 or 1.
- `unmatch`: the match id and the why text as the tail (`why_len`).
- `void`: `what` line or statement, `target` its id, `reason` 1 to 3.

## Apply in steps, and the step bound

The planner stops an apply when the next match would take the records of one step past 64 (`EV_MAX_MOST`); its
answer's `count` is the certain suggestions found and `item` the ones processed. This module sends only the month and
the account and keeps nothing, so it passes nothing on: the planner's answer goes to the view, which says how many are
left, and the caller goes on by calling `apply_certain_matches` again with the same arguments. The matches already
made are settled and leave the list, so the next call starts where the last stopped.

No request of this module can make the planner exceed a step: a match carries at most 32 members including the reason
(the ask refuses a 33rd with "line_ids: a match holds at most 32 items."), so a match adds at most 32 members and 32
links of each kind; an `each` match needs a reason, so it carries at most 31 money items and makes at most 62 members;
an unmatch names one match (at most 32 members by `recon`'s rule); a void names one line or statement; an apply is
bounded by the planner itself.

## Decisions

- House choices as the merged asks: arguments that are not an object answer `BROKEN` (the old text was "arguments:
  give a JSON object."); the ported cases keep their names and expect `BROKEN`.
- The argument rules the planner leaves here (T648b): `each` needs a reason and no invoice or request, and a match
  needs money (`line_ids` or `cash_ids`); without them the planner would answer an `each` match without money `DONE`
  with count 0.
- A books account id that does not fit 32 bits is refused (port.md 6.4, difference 6).

## Old cases

Ported with their names: `lines_suggest_and_apply_check_arguments_in_order` (its `list_bank_lines` rows are
`ask_lines`' tool and are in its `lines_range_errors_in_order`), `match_checks_arguments_then_their_combinations`,
`unmatch_and_void_check_arguments`, `without_recon_matching_is_not_available` and
`a_missing_bank_book_is_not_available_to_every_tool`; the request side of `a_request_brings_its_invoices_with_amount_zero`,
`each_makes_one_match_per_money_item` and `void_takes_a_statement_with_its_lines`. The two texts of port.md 6.3 that no
old test held have their own tests: #241 `invoice_ids_take_at_most_sixteen_different_ids` and #264
`a_match_holds_at_most_thirty_two_items`. The reply cases (suggestions, applied matches, matched, dissolved and voided
texts, closed months, refusals from state) belong to `rules`, `planner` and `view_match`.

## Files

| File | Holds |
|---|---|
| `ask_match.h` | The scratch, the tool numbers and `ask_match_module` |
| `src/ask_match_glue.c`, `src/ask_match_glue.h` | The module descriptor, emits and the six reads |
| `src/ask_match_on.c` | The envelope and read checks, the tool table, the answers, the call's local day |
| `src/ask_match_range.c` | Unknown names, account, `suggest_matches` and `apply_certain_matches` |
| `src/ask_match_match.c` | `match_money` in the old order |
| `src/ask_match_ids.c` | The id lists, amounts, lookups and the plan |
| `src/ask_match_why.c` | reason, class, night, payee, note, each and the rules that join them |
| `src/ask_match_change.c` | `dissolve_match` and `void_bank_entry` |

## Tests

Four `c_test` targets (`args`, `request`, `call`, `stored`) run the module in the evtest kit beside stand-ins for the six
selectors, with images preset per case; the `call` tests also use a direct harness for the paths the kit refuses (an
envelope out of range, a tail of the wrong length, a missing scratch or selector, extreme times). The `stored` tests
(T1) preset every count past its cap, at `0x80000000`, below an id and at 0, a label length past its room and a request
linked to more invoices than a match holds.

## Fuzz

`ask_match_fuzz` sends structured or raw calls. A structured call picks, for each argument of its tool, an absent, good
or wrong value from a fixed table (`tests/ask_match_model*.c`), sometimes behind an unknown key; a plain C model of the
old order, which never calls the module, writes the expected record, and the output must match it byte for byte.
Structured calls are also sent with a tail of the wrong length, a missing book, a short scratch or one of the other
reads missing, which must answer `BROKEN` with the right text (a void without the other reads still goes through). A
raw call sends the input bytes or a structured argument object, with the envelope, `args_bytes` and the time also taken
from the input, after every stored count is set at an extreme (0, 1, cap - 1, cap, cap + 1, `0x80000000`,
`UINT32_MAX`, random) and up to four account labels and six invoice links are spoiled; a dropped call must have no
output. Every output is checked with `evcat_layout` and `evcat_values`. One input in about 128 goes through the kit,
the rest straight to the handler; inputs shorter than the 64-byte header are padded with zeros.

The standard run (`-seed=1 -runs=200000`) ends clean in 225 s on the fuzz-mode binary run locally (machine loaded).

## Mutation check

Thirteen guards were mutated one at a time (`src/` restored after each, `git status` clean). Each failed at least one
directed test and the fuzz (`-seed=1 -runs=200000`, run locally on the fuzz-mode binary, found within 46,000 runs):

| Guard | Mutant | Directed test that fails |
|---|---|---|
| tail length | `!=` to `>` | `a_tail_unlike_the_arguments_is_broken` |
| own tools | `>= FIRST` to `> FIRST` | `suggest_reads_last_month_of_every_account` and 7 more |
| void needs only the book | the void exception aimed at tool 10 | `without_recon_matching_is_not_available` |
| scratch size | `< sizeof *scratch` to `< 1` | `a_missing_or_short_scratch_is_broken` |
| account with cash | `CASH` to `BANK` | `lines_suggest_and_apply_check_arguments_in_order` and 1 more |
| money given | the cash list dropped | `the_why_fields_are_carried` and 1 more |
| 32 items with the reason | `>=` to `>` | `a_match_holds_at_most_thirty_two_items` |
| each needs a reason | the reason test dropped | `match_checks_arguments_then_their_combinations` |
| a request's invoice listed once | the duplicate test dropped | `a_request_brings_its_invoices_with_amount_zero` |
| amounts for the reason | `reason != 0` to true | `match_checks_arguments_then_their_combinations` |
| night with card income | `CARD_INCOME` to `SALARY` | `the_why_fields_are_carried` |
| default month at 2000-01 | the clamp dropped | `an_unknown_time_reads_the_first_month` |
| either line or statement | `==` of the two to `&&` | `unmatch_and_void_check_arguments` |
