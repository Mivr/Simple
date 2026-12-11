# money.ledger_shared

The system-scope selector of Money that folds the four external ledger facts of the `money` subsystem into the cash book
(`plan/wave5/port.md` sections 2.1, 4.1, 4.2, 4.5, D5, D11, D33, D36, D41, D49, D50 and the T642b row of section 11.4; rulings
T1, AD1, AE4, BF1). It is fold-only: no handler, no read, no slot, no scratch. It replaces the slices `ledger_slice_t` and
`ledger_texts_t` of the old `ledger` module (`systems/club/money/ledger`) and every selector that read them. The Money modules
`ledger`, the ask and view modules of the cash tools, `invoices`, `bank` and `books` read it.

| Part | Content |
|---|---|
| module name | `money.ledger_shared`; descriptor `money_ledger_shared_module`; C prefix `money_ledger_shared` (D50) |
| selector | `money.ledger_shared` (`money_ledger_shared_ledger`, 1,365,024 bytes), the one member of `money_ledger_shared_state` |
| folds | `money.ledger_entry_added`, `money.ledger_entry_voided`, `money.ledger_count_recorded`, `money.ledger_rejected` (catalog `systems/money/money/catalog`) |
| reads | none |

## The state

| Part | Size | Content |
|---|---|---|
| `entries` | 6,144 records of 32 bytes | entry id = index + 1: night, amount, person, import key, `recorded_utc`, direction, kind, category, till, flags |
| `counts` | 512 records of 72 bytes | count id = index + 1: night, counted and coin cents, person, `counted_utc`, the book as it was said, import key, `correction_entry`, 9 piece counts, flags, `text_missing`, `note_len` |
| `voids` | 512 records of 24 bytes | void number = index + 1: entry, person, `voided_utc`, `replaced_by`, flags |
| `order` | 6,656 lines of 16 bits | an entry index, or 6,144 + a count index, in ledger order |
| `entry_text`, `count_text`, `void_text` | 8 bytes each | where the counterparty and note of an entry, the note of a count and the reason of a void are in the pool, their lengths, a state |
| `pool` | 1,048,576 bytes | append-only text pool |
| counters | 32 bytes | the three table counts, `n_rejected`, `pool_used`, `n_texts_refused` |

Table sizes are the old ones (6,144 entries, 512 counts, 512 voids). Ruling BF1: the old module kept a text slice of 1,132,560
bytes (1 MiB pool). The pool was 256 KiB at first, since the runtime digests every state object around every call; P760
raised it back to the old 1,048,576 bytes, since a live ledger's texts would have filled 256 KiB within the life of
one file. A text that does not fit is held as "not held" (below) instead of the old `TEXTS_FULL` refusal
of a command; the converter stops with the sizes if a log's texts do not fit. An entry's counterparty and note are at
most 800 bytes, so the pool holds 1,310 entries with the longest texts.

Measured cost of the larger state (P760, same core, before and after): verifying replay of the converted fill chain
(141,135 records, three rounds) 4,124 to 4,299 ms before and 4,239 after; a fold 4,178 to 4,199 and 4,152; the cash read
sweep case of the chain 23.9 to 24.3 s of CPU before and 23.0 after; `ledger_fuzz` about 5,000 to 5,900 runs a second
before and 4,990 after (each input clears the whole state). Replay and reads show no change beyond noise.

## Fold rules

The old `ledger_fold` and `ledger_texts_fold` followed. Counts are idempotent: a fact whose id is not above the stored count is
nothing (applied twice equals once), and does not count as rejected.

| Fact | Effect | Counted in `n_rejected` and nothing else changed |
|---|---|---|
| `money.ledger_entry_added` | entry `n_entries + 1` is stored at its place in the order and `n_entries` rises; `recorded_utc` is the head time in seconds (0 for an unknown time, ruling 4.10); the voided flag of the fact is never stored; a replacement marks `replaced_by` of the voided entry once; the counterparty and the note of the tail are stored in the pool | an id above `n_entries + 1`; 6,144 held; a night outside 10,957 to 47,481; an amount outside 0 to 2,000,000; a direction, kind, category and till that are not an allowed combination |
| `money.ledger_entry_voided` | void `n_voids + 1` is stored, the entry gets the voided flag, `voided_utc` is the head time; the reason of the tail is stored | an entry that is not held or is voided already; a number above `n_voids + 1`; 512 held |
| `money.ledger_count_recorded` | count `n_counts + 1` is stored in the order after every line of its night or an earlier one; `counted_utc` is the head time; the note of the tail is stored | an id above `n_counts + 1`; 512 held; a night out of range; counted cents outside 0 to 10,000,000 |
| `money.ledger_rejected` | nothing but the count | never |

Position of a new line (old `ledger_entry_position`): an entry without a flag goes after every line of nights up to its night; with
`BEFORE_COUNT` directly before the first count of its night when that night has one; with `FROM_COUNT` directly after the count that
names it in `correction_entry`; a count goes after every line of nights up to its night. The count saturates at `UINT32_MAX`.

Texts. The old module received a note in parts (`text_set`) and a note was complete only when every part had come. The catalog
carries the texts in the tail of the fact (D10), so the fold stores them at once. A text state is `STORED` (held whole),
`PARTIAL` (held, but the fact says its note was cut by the conversion, `text_missing`, D12) or `NOT_HELD` (the tail is not the
two lengths of the fixed part, a length is above its limit, or the pool has no room). Every case but `STORED` counts in
`n_texts_refused` where the old text fold counted a refusal; the entry, void or count itself is applied in every case, since
the old fold applied it too (its text refusals only stopped a command). A note of a count or an entry is complete when it is `STORED`
and not empty (as the old `ledger_note_complete`, which was false for a note of length 0); a reader that must say "note not
available" asks `money_ledger_shared_note_missing`. A void reason of length 0 or above 52 is `NOT_HELD`.

Stored values are not trusted (ruling T1): every id, length, night, amount and flag of a fact is checked in code before it is used
as an index, a size or an amount; a stored count past its table never indexes past it (every selector clamps to the table); the
pool reference sum is computed in 64 bits; the amounts of a sum are 32-bit cents added into 64-bit totals, so a ledger of 6,144 entries of
the largest amount is exact.

A copy folds the fact of a refused step like any input (AE4): `a_refused_step_still_copies_the_fact`.

## Selectors

All take `const money_ledger_shared_ledger *` and treat NULL as an empty book. Old names are those of `ledger.h`.

| Function | Old | Returns |
|---|---|---|
| `money_ledger_shared_entry`, `_count_of`, `_void_of` | `ledger_entry`, `ledger_count`, `ledger_void` | the record of an id, NULL for 0 or an unknown id |
| `_replaced_entry`, `_corrected_count` | same names | the voided entry a new entry replaces, the count a correction entry settles |
| `_imported_entry`, `_imported_count` | same names | the first imported row of a night and key |
| `_counterparty`, `_note`, `_count_note`, `_void_reason` | `ledger_counterparty`, `ledger_note`, `ledger_count_note`, `ledger_void_reason` | a view into the pool; empty unless the state is `STORED` (the counterparty also for `PARTIAL`); `_void_reason` takes no texts argument |
| `_note_complete`, `_count_note_complete`, `_note_missing`, `_count_note_missing`, `_note_len` | `ledger_note_complete`, `ledger_count_note_complete` (the other three are new) | see Texts |
| `_balance`, `_balance_after`, `_last_night`, `_balance_before` | `ledger_balance`, `ledger_balance_after`, `ledger_last_night`; `_balance_before` was internal | sums over the live entries |
| `_lines` | `ledger_lines` | up to `page->cap` rows after `page->skip`, `page->matched` all matching lines |
| `_last_count`, `_count_view_of`, `_counts_between` | `ledger_last_count`, `ledger_count_view`, `ledger_counts_between` | count views: book, difference, previous count, the entries since it |
| `_totals_of`, `_till_cash`, `_till_entry`, `_space_of` | `ledger_totals`, `ledger_till_cash`, `ledger_till_entry`, `ledger_space` | totals per direction, kind and category; till cash; free table and pool space (`ledger_space` took the texts slice too) |
| `_entry_position`, `_count_position`, `_count_follows`, `_last_night_not_voided` | internal to the old reactor | the placement and the "a count follows" tests the `ledger` module (T643c) needs |
| `_kind_name`, `_kind_from_name`, `_category_name`, `_category_from_name`, `_default_category`, `_combination_ok`, `money_ledger_shared_denomination_cents` | same names (`ledger_names.c`, `ledger_types.c`) | the tables of the old header; the fold needs `_combination_ok`, so the rest of its file came with it |

`ledger_lines` (six parameters) and `ledger_counts_between` (seven) exceed the limit of four, so the page (`skip`, `cap`, and `matched` as an
output) is `money_ledger_shared_page` and the night range of `_counts_between` is `money_ledger_shared_range`.

## Where the old behaviour differs

- Texts: see Texts and the pool above; `ledger_texts_t` and `LEDGER_TEXTS_SLICE` are gone. An entry whose texts do not fit is kept without them.
- `recorded_utc`, `voided_utc`, `counted_utc` come from the head time (the catalog has no "when" fields, ruling 4.10).
- The old fold stored an entry's flags without the voided bit and kept other unknown bits; so does this one.
- `count.note_len` is the number of note bytes held, 0 for a count whose note was not held.
- The old reactor's checks (field shape, `recorded_by`, night not after the recording night, pieces summing to the count, the count
  rules `COUNT_NOT_LAST`, `BEFORE_COUNT`, `NOT_EMPTY`) are not in the fold; they belong to the `ledger` module (T643c), which emits the facts.

## Files

| File | Content |
|---|---|
| `money_ledger_shared.h` | constants, record, state and view types with their size assertions, the selectors, `money_ledger_shared_module` |
| `src/money_ledger_shared_glue.h`, `.c` | the four fold thunks, tables, descriptor |
| `src/money_ledger_shared_fold.c` | the four folds |
| `src/money_ledger_shared_order.c` | the order of the lines and the position of a new line |
| `src/money_ledger_shared_select.c` | record, link, balance, till and space selectors |
| `src/money_ledger_shared_text.c` | the text pool and the text selectors |
| `src/money_ledger_shared_lines.c`, `_counts.c`, `_totals.c` | the pages, the count views and the totals |
| `src/money_ledger_shared_names.c` | names, the combination table, the denominations |
| `src/money_ledger_shared_part.h` | internal declarations |
| `tests/ledger_scene.h`, `.c` | fact builders and a direct delivery of a fact to a state through the descriptor (a test kit) |
| `tests/ledger_bench.h`, `.c` | the bench (a test kit): Money's catalog with a test-only refuser and this module (system number 2) |
| `tests/ledger_model*.h`, `.c` | an independent model of the fold and of every selector, in plain C (a test kit, used by the fuzz target and the property test) |
| `tests/ledger_module_test.c` | the descriptor and the plan |
| `tests/ledger_fold_test.c` | one test per folded entry on the kit |
| `tests/ledger_refused_test.c` | `a_refused_step_still_copies_the_fact`, only what the fact carries, refold |
| `tests/ledger_direct_test.c` | the old `ledger_fold_test` cases: appended and applied twice equals once, gaps, malformed facts, full tables, voids, replacements, counts, the counter |
| `tests/ledger_position_test.c` | the old `ledger_position_test` cases on facts |
| `tests/ledger_select_test.c` | the old `ledger_select_test` cases (lines, filters, balances, count views, counts between, totals, till) |
| `tests/ledger_text_test.c` | the texts: 768 Cyrillic bytes, limits, missing text, tails that do not fit, the last pool byte |
| `tests/ledger_stored_test.c` | ruling T1: counts past the arrays, a stored pool count, extreme fields, exact sums at the largest amounts |
| `tests/ledger_capacity_test.c` | 6,144 entries, 512 counts, 512 voids, the space selector |
| `tests/ledger_names_test.c` | the old `ledger_names_test`: every cell of the combination table, names, default categories |
| `tests/ledger_replay_test.c` | the old `ledger_replay_test` cases and the kit refold |
| `tests/ledger_property_test.c` | 2,600 random facts against the model, selectors compared every 130 steps |
| `tests/ledger_fuzz.c` | up to 48 stored facts with extreme ids, nights, amounts, flags, text lengths, tail mismatches and head times against the model, scalar presets of the pool and the counters near their limits; one input in 16 goes through the kit (layout checks, refold) |

Old cases not ported: the cases of the reactor (`ledger_entry_test`, `ledger_count_test`, `ledger_amount_test`, `ledger_reasons_test`,
`ledger_rx_test`, `ledger_import_test`'s reactor part, `ledger_live_replay_test`, `ledger_voided_line_test`'s refusals) belong to T643c, which
ports the reactor; the part-by-part text cases of `ledger_text_test` have no equivalent since a note arrives whole.

## Mutation check

Each guard below was broken once, alone; the sanitizer build of the package's tests and the fuzz target (`-seed=1 -runs=200000`, run locally from the built binary) were run each time, and `src/` was restored with `git checkout` (`git status` clean for `src/` after the last one). Three first results (night bound, count placement, `FROM_COUNT`) were repeated after a directed test was added (`the_night_range_is_closed_at_both_ends`, `a_correction_goes_right_after_its_count_before_a_later_entry`) or the mutant was made to compile.

| Mutation | Directed (tests failing) | Fuzz |
|---|---|---|
| entry id idempotence `<=` to `<` | 4 fail | found |
| full entry table check removed | 3 fail | not found: 6,144 entries are out of reach of 48 operations; the directed capacity test finds it |
| night upper bound `>` to `>=` | 1 fail | found |
| entry amount upper bound removed | 2 fail | found |
| combination check always true | 1 fail | found |
| voided flag of the fact kept | 1 fail | found |
| void of a voided entry accepted | 3 fail | found |
| void number gap accepted | 1 fail | found |
| replacement overwrites replaced_by | 2 fail | found |
| count placed at the front | 28 fail | found |
| BEFORE_COUNT flag ignored | 4 fail | found |
| FROM_COUNT placement ignored | 1 fail | found |
| pool room check `>` to `>=` | 1 fail | found |
| stored text reference sum in 32 bits | 1 fail | not found: only a preset reference reaches it; the directed test fails under the sanitizer |
| unknown head time read as a number | 1 fail | found |
| stored pool count not clamped | 1 fail | found |
| rejection counter wraps | 1 fail | found |
| entry id past the table not refused by the selector | 1 fail | not found: needs a stored id past the table; the directed test fails under the sanitizer |
| previous correction not left out of the figures since | 3 fail | found |
| voided entry counted as live in the totals | 3 fail | found |
| balance after a night `<=` to `<` | 6 fail | found |
| text kept as complete when the fact says it is missing | 1 fail | found |
| void reason stored for an entry text slot | 6 fail | found |
