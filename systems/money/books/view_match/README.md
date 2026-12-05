# books view_match

A pure, stateless view module. It turns the answers of the `ask_match` tools (5 to 9) into the old booktool reply texts. It holds
no state and takes no tick. It reads `books.book`, `books.matches`, `money.ledger_shared`, `money.invoices`, `money.bank` and
`money.venue` and scratch, and emits one `call.reply` per answer.

## What is mine

- `books.answered_match` for tools 5 `suggest_matches`, 6 `apply_certain_matches`, 7 `match_money`, 8 `dissolve_match`, 9 `void_bank_entry`.
- Outcomes: READ (tool 5 only), DONE and REFUSED (tools 6 to 9), BAD_ARGUMENTS and BROKEN (the tail plus a newline, as an error;
  an empty tail gives "the bank books are not available."). Any other combination, a missing read or scratch, or a tail that does
  not fit its tool gives the broken text.
- A tool outside 5 to 9 is answered with nothing (`view_match_basic_test`).

## Choices

- The refusal ending is ". Nothing changed." when the words hold a semicolon (a closed month, an unbalanced match), else
  "; nothing changed."; the text budget is 24000 bytes with a 128-byte reserve for the "more not shown" line.
- An apply reads its one 18-byte line per processed item with `planner_apply_line`, rebuilds the item and plan from the line
  (`planner_item_of`, `rules_plan_of`) and prints made matches, "Not made" lines (not the skipped ones), notes, warnings, the
  still-unmatched line and the continuation line when `item` is below `count`.
- A match, unmatch or void is printed from the stored match (members, reason member) and from the planner's 9-byte note lines.
  The "could not be recorded" texts of the old tools for a note or a reason are not reachable now (the note travels inline).
- Payee and night of an "explained by reason" come from the stored reason member.

## Open point (STOPPED)

A line state "in transit" needs a per-match in-transit rule. `recon` has no public function for it and the brief forbids a
third private copy, so `view_match_in_transit` returns false: a line settled by exactly one in-transit match prints "matched".
What is needed: a public `recon_match_in_transit(const recon_matches *, uint32_t match)` (or an export of `recon`'s walker).

## Tests and fuzz

Directed tests are in `tests/`. The fuzz `view_match_fuzz` builds a small random book and random answers (tools, outcomes,
tails, missing reads) and compares the module with a plain-C model of the reply class: silence, text echo, broken text, tool and
outcome fit, the "Suggestions " head. It does not model the full text of a DONE reply; those texts are covered by the directed
tests, which port the old reply cases with invented values. One input in 64 goes through the event kit. Repeat a run with:

    setarch -R <binary> -seed=1 -runs=200000 -reload=0

(about 45 seconds). `tests/mutate.sh <worktree>` applies seven guard mutations one at a time, runs the tests and the fuzz,
restores `src/` and prints `git status`.
