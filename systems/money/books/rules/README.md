# books.rules

The suggestion engine of the `books` subsystem of the `money` system: which bank lines and cash entries of a range are
open, what each one probably is (the nine rules R1 to R9), and the plan of a match that would settle it
(`plan/wave5/port.md` section 4.5, books row, and the T648a row). It replaces `_candidate.c`, `_plan.c`, `_rules.c` and
`_rules_docs.c` of the old `systems/club/books/booktool`.

| Part | Content |
|---|---|
| module name | `books.rules`; descriptor `rules_module` (`src/rules_glue.c`) |
| handles | `books.suggest` (one `books_suggest`), emits one `books.answered_match` |
| reads | `books.book`, `books.matches`, `money.ledger_shared`, `money.invoices`, `money.bank`, in that order |
| state, scratch, selectors, slots | none |
| public functions | items, candidates, plans and money of `rules.h`, for the planner (T648b) and the views (T649b) |

The module is pure: no writable data, no I/O, no allocation, no recursion. Every function takes a `rules_inputs`
(the five reads and an optional `recon_draft`); a NULL read makes the functions answer false, 0 or no item.

## The answer of books.suggest

A request whose `call_request` does not hold (tool, caller, arguments size, system or slot out of range, a reserved
byte) or whose `reserved` byte is not 0 is dropped without an answer. Otherwise one `books_answered` (120 bytes, no
tail) answers: `outcome` `READ`, `count` the items of the range, `item` the items with a certain candidate, and the
request's `from_day`, `to_day`, `month_given`, `offset`, `account`, `source` echoed when inside their ranges (0
otherwise; `month_day` is `from_day` when `month_given`). When one of the five reads is missing the answer is `BROKEN`
with only `call` and `outcome` set. The view builds the text of the old `booktool suggest` from the same range with
`rules_next_item`, `rules_find`, `rules_words`, `rules_line_ids`, `rules_cash_ids` and `rules_invoices_of`.

## Items

`rules_next_item` walks a `rules_range` (`from_day`, `to_day`, `account` 0 for all, `source`): for `BOOKS_FROM_CASH`
the outgoing cash entries by (night, entry); for any other source the bank lines by (booked day, account, statement,
seq, place). Settled money is skipped: voided, or fully allocated in `books.matches` with no unbalanced match.
`rules_find` fills up to four candidates; the first rule that finds any wins (bank R1 to R4, then R5 to R7; cash R8,
then R9). `rules_to_apply` is the first certain candidate of an applicable rule (R1 not in transit, R2 to R5, R8, R9
count difference only).

| Rule | Item | Candidates | Certain |
|---|---|---|---|
| R1 own transfer | line | every line of another account, not voided, not settled, within 3 days, with the opposite open amount | one side, and that side has one side; else maybe |
| R1 in transit | line of kind 5, 6 or 7 with no side | reason own transfer, booked on or after the month's next first day less 3 | never |
| R2 cash movement | line | open transfer entries within 3 days with the opposite open amount (words: withdrawal when the line is negative) | exactly one |
| R3 fee row | line with a negative open amount | reason fee: a fee kind line, or one of at least -500 cents whose reference names a fee (fee, такса, комисион, ASCII and Cyrillic case folded) | fee kind |
| R4 card settlement | positive card settlement line of an acquirer wallet | reason card income, night the value day of an aggregate, else the booked day less one | always |
| R5 request by IBAN | line with a party account | requested or paid requests of `-open`, same IBAN, requested 0 to 30 local days before booking, not in a live match | exactly one |
| R6 invoice by IBAN | line with a party account | open invoices (read, not proforma, open with the gross's sign) with that IBAN of exactly `-open`; else the first combination of 2 to 4 of the 16 oldest | never |
| R7 invoice number | line with a reference | open invoices of `-open` whose number's digits (at most 48) appear in the reference | never |
| R8 linked invoices | cash entry | the 1 to 31 invoices linked to it, all open, summing to `-open` | always |
| R9 cash only | cash entry | a correction: count difference; a staff advance with no linked invoice: undocumented shift pay of its night | correction |

## Plans for the planner

`rules_plan_of(inputs, item, candidate, plan)` lists the members of the match (`books_match_member`, at most 32): the
money first (the two lines of R1 by booked day, the line, the cash entry), then the explanation (the invoices, a
request after its linked invoices, or one reason member with ref 0). `rules_allocation` gives each member's amount:
its open amount, or a given `amount_cents` (0 to 10,000,000,000, signed like the member's money or gross) when
`amount_given`; a request with linked invoices allocates 0; the reason takes minus the sum of the others, or a given
amount signed by the reason (fee, salary, contributions, other tax, undocumented +; card income -; else by the
balance). `rules_money_sum` and `rules_explained_sum` add them. A `recon_draft` in the inputs lowers what is open by
the members already accepted in the same step.

## Stored values (T1)

Every count is cut to its array (`n_lines`, `n_entries`, the draft, the plan, the linked invoices). Open amounts,
draft sums, linked sums, combination sums and allocation sums use checked arithmetic: an overflow, or an open amount of
`INT64_MIN`, leaves nothing open or refuses the sum. Day gaps and the request window are computed in 64 bits, the night
before day `INT32_MIN` saturates, a stored `iban_len` above 34 never matches.

## Differences from the old code

The order of equal lines ends with the line's place where the old one used its line field (the same in a stored book).
The answer carries counts, not text. The checked sums refuse where the old code would have wrapped. The in-transit
rule keeps the old month arithmetic: a day outside 2000 to 2099 has no month, so a late-kind line there counts as in
transit, as before.

## Tests

| Target | Cases |
|---|---|
| `rules_suggest_test` | the old `booktool_suggest` world (`every_rule_gives_its_candidates`); apply picks; the plans balance; applied items leave the list |
| `rules_bank_rule_test` | R1 to R4 edges: 3 and 4 days, same account, voided and matched sides, two sides, month end, fee limit, Cyrillic folding, wallet and value day |
| `rules_doc_rule_test` | R5 to R7 edges: 30 and 31 days, status, amount, IBAN, matched requests, combinations, the 16 oldest, proformas, credit notes, 48 digits |
| `rules_cash_rule_test` | R8, R9; item order, account filter, settled lines and entries |
| `rules_plan_test` | allocations, given amounts and their signs, request with invoices, draft, 32 members, apply |
| `rules_stored_test` | T1: allocations and drafts past the limit, counts past arrays, extreme days and times, sums past the limit |
| `rules_module_test` | the answer through the kit and directly, dropped requests, BROKEN, out-of-range echoes, the descriptor |
| `rules_fuzz` | a plain C model (`tests/rules_model*.c`) against the module over decoded worlds with extreme stored values; every item, candidate, apply choice, plan allocation and tally; the handler directly, the kit 1 run in 64 |

The old `apply_*` cases (matches made once, refusals, the 200 cap) belong to the planner (T648b).

Fuzz: `-seed=1 -runs=200000` passes, 297 s locally. Mutation check, each mutant failing a directed test and the
fuzz: near days `>` to `>=`, fee limit `<` to `<=`, request window `>=` to `>`, the `INT64_MIN` open guard removed,
the in-transit month end `<` to `<=`.
