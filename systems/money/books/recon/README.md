# books.recon

The domain module of the `books` subsystem of the `money` system that keeps the matches: balanced groups of money
(bank lines, cash ledger entries) and what explains it (invoices, payment requests, reasons), every allocation in euro
cents (`plan/wave5/port.md` sections 4.1 to 4.3, 4.5 (books row) and the T647b row; D10, D11, D12, D33, D50; rulings
T1, AE1, BF1). It replaces the fold, the selectors and the reactor of the old module `systems/club/books/recon`
(`plan/wave4/books.md` sections 5 and 6).

| Part | Content |
|---|---|
| module name | `books.recon`; descriptor `recon_module` (`src/recon_glue.c`) |
| selector | `books.matches`: `recon_matches`, 3,245,984 bytes, the old `recon_slice_t` byte for byte |
| folds | `books.recon_member_added`, `books.recon_dissolved`, `books.recon_text_set`, `books.recon_rejected` |
| handles, emits, reads | none: the module has no handler, no scratch, no tick, no conversation |
| public functions | the checks `recon_member_check`, `recon_dissolve_check` with `recon_draft_*` and `recon_closed_*`; `recon_rejected_member`, `recon_rejected_dissolve`; the selectors of the old module; the tool words |

The module is pure: no writable data, no I/O, no allocation, no recursion. The catalog (T640e) has no recon request:
the planner (T648b) and the rules (T648a) decide `books.match` and `books.unmatch`, so the old reactor's decisions are
pure functions they call with what they read, and the facts they emit are folded here.

## Checks

`recon_member_check(reads, draft, candidate, fact)` and `recon_dissolve_check(reads, dissolving)` answer
`RECON_VALID` (0), a `BOOKS_RECON_REJECT_*` reason, or `RECON_UNCHECKED` (255) when an argument or one of the five
reads (`book`, `ledger`, `invoices`, `bank`, `closed`) is NULL. On `RECON_VALID` the member check writes the fact to
emit: a new match (`match` 0) gets `n_matches + draft->opened + 1`, a line or cash member carries its money's day in
`night`. A refusal is one `books.recon_rejected` from `recon_rejected_member` or `recon_rejected_dissolve` (`request`
`BOOKS_REQUEST_MATCH` or `_UNMATCH`, `kind` the member kind, 0 for a dissolve).

| Check | In order, the first failure is the reason |
|---|---|
| member | `BAD_FIELD` 1: kind outside 1..5, person 0, `seconds <= 0`, a reserved byte, `text_missing`, an amount above 10,000,000,000 cents in size, a note whose length is not `note_len` or holds a byte below 0x20 or 0x7F, the field rules of a subject or a reason (the old table), a note on a match whose note is taken (stored, missing, or drafted in this step); `NO_MONEY` 14; `UNKNOWN` 2 (match or subject); `DISSOLVED` 3; `MATCH_FULL` 4 (32 members with the draft); `TWICE` 5 (in the book or the draft); `NOT_USABLE` 6 (also money whose day is outside 10,957..47,481); `SIGN` 7; `OVER` 8 (the book's and the draft's allocations, checked sums); `SPAN` 15; `CLOSED` 9; `FULL` 10 (1,024 drafted, 16,384 matches, 40,960 members, 255 live holders); `TEXTS_FULL` 11 (the pool less the drafted notes) |
| dissolve | `BAD_FIELD`: person 0, `seconds <= 0`, `reason_len` 0 or above 160, the reason's length or bytes, `text_missing`, a reserved byte; `UNKNOWN`; `DISSOLVED`; `CLOSED`; `TEXTS_FULL` |

The draft (`recon_draft`, up to 1,024 facts) holds the members already accepted in the same step, so one step can open
a match and add to it; `recon_draft_add(draft, book, fact)` appends a fact and counts the matches it opens. A step folds
its facts in the order they were added. The closed months are the caller's list (`recon_closed`, up to 1,200 month
firsts, which is every month of 2000 to 2099).

## Fold

| Fact | Effect |
|---|---|
| `recon_member_added` | nothing when the match already holds the same subject (or the same reason, night and payee); `n_rejected` + 1 when it cannot be placed: kind outside 1..5, an amount above 10,000,000,000 in size, a subject ref of 0 or past its table, the member table full, a new match that is not `n_matches + 1` or not opened by money of a day in 2000 to 2099 or past 16,384, a dissolved or full match, a list index past the members, a sum that would overflow; else the member is appended, the sums and allocations move (saturating) and the unbalanced counters follow |
| `recon_dissolved` | `n_rejected` + 1 for an unknown match; nothing when dissolved; else the match is dissolved, its allocations released (a stored `INT64_MIN` member is skipped, the rest saturate) |
| `recon_text_set` | `n_refused` + 1 for an unknown match, a field outside 1..2 or 0 bytes; else as a tail below |
| `recon_rejected` | `n_rejected` + 1 |

A text arrives whole in the fact's tail (D10): a stored text is never replaced; length 0 with `text_missing` marks it
missing (a text the converter could not keep, D12) until a `recon_text_set` fills it; a length above 160, a tail
shorter than the length, or a full pool counts `n_refused`. The pool keeps its 512 KiB (BF1). Every fact applied twice
equals once, and a refold gives the same bytes.

## Selectors

As the old module, over `recon_matches`: `recon_match_of`, `recon_members_of`, `recon_*_allocated`,
`recon_unbalanced_of`, `recon_matches_of` (live holders in id order, the lowest kept), `recon_month_unbalanced`,
`recon_line_matched`, `recon_cash_matched`, `recon_transit`, `recon_reason_sum`, `recon_text`, `recon_text_missing`.
Bank lines belong to `books.bankbook` (T647a), so a line's facts come as `recon_line` (known, booked day, voided, euro
value). The old `recon_month_open_money` is `recon_open_cash(book, ledger, month, report)` followed by
`recon_open_line(book, line, report)` for each line; `recon_transit` no longer takes the bankbook and the ledger it
only checked for NULL; `recon_reason_sum` takes a `recon_reason_filter`; `recon_matches_of` takes a `recon_ref`.

## Values read from state (ruling T1)

Every count is clamped to its array (`n_matches`, `n_members`, `n_months`, `pool_used`), a list index is followed only
forward and inside the members, a text reference only inside the pool and 160 bytes. Sums are checked: a fold that
would overflow a match sum or an allocation is refused, a release saturates, `recon_transit`, `recon_reason_sum` and
`recon_open_line` answer false on an overflow, a check treats an overflowing allocation as `OVER`. Unbalanced counters
saturate at 255 and 0.

## Differences from the old module

- No reactor: the checks are functions for the planner, with a draft for steps of several members, and the caller
  passes the line facts and the closed months (bankbook and monthend are not merged; T647a, T647d).
- Texts are whole (D10): `put_text` and its parts are gone, so `TEXT_ORDER` 12 and `TEXT_DONE` 13 are never answered;
  a missing text exists only from the converter.
- A note or reason byte below 0x20 or 0x7F is `BAD_FIELD` (the old text parts refused it the same way).
- Money of a day outside 2000 to 2099 is `NOT_USABLE`, and the fold refuses the extreme stored values above.

## Old tests

| Old file | New file | Changes |
|---|---|---|
| `recon_member_test`, `recon_usable_test`, `recon_balance_test`, `recon_month_test`, `recon_cases_test`, `recon_capacity_test`, `recon_model_test` | same names | every case by name, through the checks with an empty draft and direct folds; `open_money_*` through `recon_open_cash` and `recon_open_line`; `the_owner_and_anything_else_with_a_note` sends the note with its member; the dissolve of a full pool is checked, not run |
| `recon_text_test` | `recon_text_test` | `a_long_note_arrives_in_parts` is `a_long_note_arrives_whole_with_its_member`; `a_complete_note_refuses_other_content` folds a second text; `text_parts_need_a_declared_text_of_a_held_match` is `text_sets_need_a_known_match_field_and_text` and `a_missing_note_is_filled_by_a_text_set`; `a_text_rejection_names_the_match_and_the_field` has no counterpart (a text set is a fold), `a_bad_note_or_a_missing_text_is_refused_by_the_check` is new |
| `recon_replay_test` | `recon_replay_test` | the log has 15 facts and 4 rejections (no text parts; a missing note filled by a text set) |
| `recon_layout_test`, `recon_hub_test` | `recon_module_test` | payload layouts and kind numbers are the catalog's (T640e); `the_module_folds_four_kinds_into_one_selector`, `the_matches_and_the_reports_are_pinned`, the words, `selectors_refuse_bad_input`, `checks_refuse_missing_reads`; the hub cases are `the_module_opens_in_the_kit`, `facts_folded_through_the_kit_equal_direct_folds`, `refold_gives_the_same_state` |

New: `recon_draft_test` (steps of several members, the closed list), `recon_stored_test` (stored extremes:
`add_member_on_a_stored_count_past_the_limit_is_refused_full`,
`stored_fold_outside_the_array_changes_nothing_in_a_full_state`, amounts and allocations past the limit of both
signs, list indexes, texts and counts past their arrays, sums that would overflow),
`matches_of_lists_the_live_holders_in_order`, `a_short_fact_is_refused_by_the_kit`.

## Fuzz and mutation

`recon_fuzz` (`tests/recon_fuzz*.c`, `tests/recon_model*.c`): a fixed world (six lines, five cash entries, three
invoices, three requests), closed months, a pool left with 200 bytes, then up to 12 stored records with extreme
fields (match ids 0, past the end and `UINT32_MAX`, refs past their tables, amounts at and past the limit and at the
64-bit ends, days outside 2000 to 2099, texts longer or shorter than declared) folded directly, then up to 16 member and
dissolve candidates checked with a draft and folded. Every answer and fact is compared with a model in standard C
written from the old reactor and fold, and at the end every count, match, member, text, allocation, unbalanced count,
month count and matched line or entry. One run in 64 folds the same facts through the kit as well (skipping those its
layout check refuses) and compares the state byte for byte. The standard run (`-seed=1 -runs=200000`) passes in
about a minute on the farm (16 s locally).

Six mutants of the key guards (the fold's amount limit, the fold's idempotence, the bound of a check, the closed month,
the pool room of a stored text, the draft's allocations) each fail a directed test and the fuzz.

## Files

| File | Content |
|---|---|
| `recon.h` | the types, limits, descriptor, checks and selectors |
| `src/recon_glue.h`, `src/recon_glue.c` | the glue of runtime 5.2: four fold thunks, the selector, the descriptor |
| `src/recon_fold.c`, `src/recon_fold_marks.c` | the folds; unbalanced counters, months, texts |
| `src/recon_check.c`, `src/recon_fields.c`, `src/recon_subject.c` | the member check, the field rules, the subjects' views |
| `src/recon_plan.c`, `src/recon_plan_sums.c`, `src/recon_draft.c` | the book and the draft together; the dissolve check, closed list, draft, refusals |
| `src/recon_select.c`, `src/recon_money.c`, `src/recon_transit.c`, `src/recon_names.c` | the selectors and the tool words |
| `src/recon_common.c`, `src/recon_sums.c`, `src/recon_part.h` | shared helpers, checked and saturating sums |
| `tests/recon_world*`, `tests/recon_bench.*` | the fixture (ledger, invoices, bank, lines, closed months, direct folds, a log) and the kit (test kits) |
