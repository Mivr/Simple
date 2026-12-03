# money.ledger

The domain module of the cash book of the `money` subsystem of the `money` system (`plan/wave5/port.md` sections 4.1 to 4.3 and 4.5, the
T643c row of 11.4). It decides the three typed requests that change the cash book: `money.ledger_add` (sent by `add_cash_entry` and by
`book_till_cash`), `money.ledger_void` and `money.ledger_count`. It replaces the reactor of the old `systems/club/money/ledger`
(`ledger_react.c`, `ledger_react_entry.c`, `ledger_react_count.c`, `ledger_check.c`); the state and every selector moved to the
system-scope selector `money.ledger_shared` (T642b, `systems/money/shared/money_ledger_shared`), which this module reads and does not
change. The catalog is the merged `systems/money/money/catalog` (T640a), unchanged.

| Part | Content |
|---|---|
| module name | `money.ledger`; descriptor `ledger_module` (`src/ledger_glue.c`) |
| handles | `money.ledger_add`, `money.ledger_void`, `money.ledger_count` |
| emits | add: `money.ledger_entry_added`, `money.ledger_rejected`, `money.answered_cash_write`; void: `money.ledger_entry_voided`, `money.ledger_rejected`, `money.answered_cash_write`; count: `money.ledger_count_recorded`, `money.ledger_entry_added` (the correction), `money.ledger_rejected`, `money.answered_cash_write`; at most one of each per request |
| selector | none (the facts fold into `money.ledger_shared`) |
| reads | `money.ledger_shared` (`money_ledger_shared_ledger`, 578,592 bytes) |
| state | none (`state_bytes` 0); no scratch |

The module is pure: no writable data, no I/O, no allocation, no recursion. It calls only the read-only selectors of
`money_ledger_shared.h` and `eutime_night`, `json_utf8_seq_len`.

## The requests

A request whose `call` is outside the catalog's ranges (a tool above 159, a reserved byte, a caller outside 1 to 3, arguments above
65,472 bytes, a system outside 1 to 16, a slot outside 1 to 5) is dropped with no answer (ruling AF2, as `money.forecast`). Every other
request ends with exactly one `money.answered_cash_write`, emitted last, which copies the request's `call` whole.

`seconds` below is the head time in whole seconds, 0 when it is unknown (D11). The recording night of a request is
`eutime_night(seconds, 7200)`. The person of a line is the call's `person`; its time is the head time (the folds take it). The checks
run in the old order; the first failure emits `money.ledger_rejected` (`subject`, `night`, `command`, `reason`) and then the answer
`REFUSED` with the same reason. Nothing else is emitted for a refused request (BF1: a text that does not fit is refused before any
fact).

| request | check, in order | reason |
|---|---|---|
| add | counterparty at most 32 bytes, note at most 768, the tail exactly counterparty + note | `BAD_FIELD` (1) |
| add | reserved bytes zero; flags only `BEFORE_COUNT`; the direction, kind, category and till a combination of the table (`_combination_ok`); a person and a known time; the counterparty printable (no byte below 0x20, no 0x7F) | `BAD_FIELD` |
| add | the night in 10,957..47,481 and not after the recording night | `BAD_NIGHT` (2) |
| add | the amount in 1..2,000,000 cents | `BAD_AMOUNT` (3) |
| add | `replaces` names an entry / that entry is voided / it was not replaced yet | `UNKNOWN` (4), `NOT_VOIDED` (6), `ALREADY_REPLACED` (7) |
| add | an `OPENING` only into a ledger with no entry and no count (`n_entries > 0 \|\| n_counts > 0`, T1: no sum) | `NOT_EMPTY` (10) |
| add | without `BEFORE_COUNT`, no count may follow the entry's place (`_entry_position`, `_count_follows`) | `BEFORE_COUNT` (8) |
| add | `n_entries` below 6,144 / counterparty + note fit the pool | `FULL` (12), `TEXTS_FULL` (13) |
| void | the entry not 0; a person and a known time; reserved bytes zero; flags only `BEFORE_COUNT`; the reason 1..52 bytes, printable | `BAD_FIELD` |
| void | the entry exists / is not voided | `UNKNOWN`, `ALREADY_VOIDED` (5) |
| void | without `BEFORE_COUNT`, no count may follow the entry's line | `BEFORE_COUNT` |
| void | `n_voids` below 512 / the reason fits the pool | `FULL`, `TEXTS_FULL` |
| count | the note at most 768 bytes and the tail exactly the note; the 7 reserved bytes zero; flags only `HAS_PIECES`, `SETTLE`; a person and a known time; without `HAS_PIECES` no piece and no coins | `BAD_FIELD` |
| count | the night as for an entry | `BAD_NIGHT` |
| count | counted in 0..10,000,000; coins not negative; each piece at most 9,999; with `HAS_PIECES` the pieces and coins sum (64 bits) to the counted cash | `BAD_AMOUNT` |
| count | no line that is not voided on a later night (`_last_night_not_voided`) | `COUNT_NOT_LAST` (9) |
| count | `n_counts` below 512 | `FULL` |
| count | with `SETTLE` and a difference, the difference at most 2,000,000 cents either way / room for the correction entry | `BAD_AMOUNT`, `FULL` |
| count | the note fits the pool | `TEXTS_FULL` |

Reasons 11 (`IMPORT_CHANGED`), 14 (`TEXT_ORDER`) and 15 (`TEXT_DONE`) keep their numbers in the catalog and are no longer emitted: the
import commands were dropped (T640a) and a text arrives whole in the tail of its request (D10).

An accepted request emits:

- add: `money.ledger_entry_added` with `entry = n_entries + 1`, the request's fields and flags, `import_key` 0, the counterparty and
  the note in the tail; then `CHANGED` with `subject` the new entry.
- void: `money.ledger_entry_voided` with `number = n_voids + 1`, `voided_by` the person, the request's flags, the reason in the tail; then
  `CHANGED` with `subject` the entry.
- count: `money.ledger_count_recorded` with `count = n_counts + 1`, `book_cents` the balance before it, the pieces, coins and flags,
  the note in the tail, `correction_entry = n_entries + 1` when it settles (else 0); when it settles, a `money.ledger_entry_added` of
  kind `CORRECTION`, category `COUNT_RECONCILIATION`, flag `FROM_COUNT`, `IN` for a surplus and `OUT` for a shortfall, amount the
  difference, no texts; then `CHANGED` with `subject` the count.

A note (of an entry or a count) that is not valid UTF-8 is a partial outcome (D9): the line stands, the fact has `note_bytes` 0 and
`text_missing` 1, as the old "note incomplete". A counterparty or a reason is checked as printable only, as the old `ledger_check.c`.

The answer's fields: `subject` (above; 0 on a refused add or count, the entry on a refused void), `replaces` (add), `night` (add and
count, 0 for a void), `counted_cents` (count), `flags` the request's flags, `reason` (0 on `CHANGED`), `text_bytes` 0. The rejected
fact's `subject` is what the request named: `replaces` for an add, the entry for a void, 0 for a count.

`book_till_cash` (T640a) sends an ordinary `money.ledger_add` (`INCOME`, `OPERATIONS`, till `BOTH`, counterparty `POS cash`, its note):
its till pre-checks (no receipts, already booked, too much) are outcomes of the ask and do not reach this module, so the module does not
read `money.sales_shared`. `book_till_in_one_request` shows the entry, both texts and the answer from one request.

## Values from state (T1)

Every count read from state is compared to its table size before use (`_entry`, `_void_of`, `_space_of`, the line scan clamp
`n_entries` and `n_counts`); the `FULL` checks compare before `n + 1`, so a stored `UINT32_MAX` refuses and never wraps. The balance
is a sum over the order of at most 6,656 stored `int32` amounts in 64 bits, so its magnitude is below 6,656 x 2^31 (about 1.4 x 10^13)
whatever the state holds, and `counted - balance` cannot overflow: the settlement needs no bound of its own (a bound would be
unreachable, and a mutation of it could fail no test). The difference is compared to 2,000,000 cents before it is narrowed to the
correction's `int32` amount. A void of an entry missing
from the order (a corrupt state) is treated as before every count, as the old `ledger_line_index(...) + 1` wrapped to 0.

## BF1: the text pool

The texts live in the 256 KiB (262,144-byte) pool of `money.ledger_shared`; the old module kept 1,048,576 bytes of text. A request
whose texts do not fit what is left is refused `TEXTS_FULL` before any fact (the counterparty and the note of an add together, the
reason of a void, the note of a count, counted even when the note will be dropped as not UTF-8), so a refused request leaves the pool
as it was (`texts_that_do_not_fit_are_refused_before_anything_is_emitted`, `a_till_booking_whose_note_does_not_fit_is_refused_whole`).

## What differs from the old module

- One request, one answer: the old reactor emitted at most one fact (two for a settled count) and the tool read the outcome from it.
- The texts come in the request's tail (D10): no `put_text`, no parts, no `TEXT_ORDER` or `TEXT_DONE`.
- No import commands (T640a): the old `put_imported_entry` and `put_imported_count` have no sender; a converted log carries their facts,
  which the tests fold (`bench_import`, `bench_import_count`).
- The person and the time come from the call and the head, not from the payload.
- The till pre-checks moved to the ask (T640a).

## Ported old cases (D24)

Every old test name of `systems/club/money/ledger/tests` whose case is the reactor's is below with its new test, in `tests/`. The
fold, selector, name, layout and replay cases were ported by T642b (`money_ledger_shared/README.md`).

| Old case | New |
|---|---|
| ledger_entry: 10 | `ledger_entry_test.c`, same names, except `an_emit_buffer_too_small_is_marked_overfull` n/a (the runtime reserves and commits; a full output is the runtime's, not the module's) |
| ledger_count: 11 | `ledger_count_test.c`, same names |
| ledger_amount: 6 | `ledger_amount_test.c`, same names; the imported row of `the_largest_amounts_are_accepted_and_one_cent_more_refused` is an `IN` entry (no import command) |
| ledger_capacity: 6 | `ledger_capacity_test.c`, same names; the full tables are presets of the kit |
| ledger_position: 3 of 9 (the refusals) | `ledger_position_test.c`: `an_entry_before_a_later_count_needs_the_flag`, `a_count_goes_at_the_end_and_not_before_a_later_line`, `a_void_before_a_count_needs_the_flag`; the six placement cases are T642b's |
| ledger_voided_line: 8 | `ledger_voided_line_test.c`, same names |
| ledger_reasons: 2 | `ledger_reasons_test.c`, same names; the scenarios of reasons 3, 8, 9 and 10 use requests instead of imports; reasons 11, 14 and 15 are no longer emitted (above) |
| ledger_live_replay: 3 | `ledger_live_replay_test.c`, same names; the imported history is folded as facts |
| ledger_property: 2 | `ledger_property_test.c`: `a_long_mixed_sequence_matches_the_live_entries` (1,500 steps through the kit against `tests/ledger_model.c`, then a refold); `another_seed_matches_too_and_replays_to_the_same_bytes` is `another_seed_matches_too_when_handled_directly` (2,600 steps; the replay is the first case's refold) |
| ledger_text: 12 | `ledger_text_test.c`: `a_768_byte_cyrillic_note_round_trips_in_its_parts` is `..._in_one_request`; `a_mixed_note_is_cut_on_character_boundaries` is `a_mixed_note_is_stored_whole`; `cyrillic_counterparty_and_reason_round_trip_at_their_limits` same name; the nine part cases are n/a (a note arrives whole) |
| ledger_import: 9 | n/a (the import commands were dropped, T640a); the history and the imported count's correction are in `ledger_live_replay_test.c` |
| ledger_rx: 4 | n/a as named (no rx hub): the commands through a hub are `the_module_wires_into_its_subsystem` and the kit tests; the identical import appends nothing is n/a; replaying the log is `refold_gives_the_same_state` |

New cases: `book_till_in_one_request` and three more in `ledger_till_test.c`; `ledger_answer_test.c` (the answer); `ledger_stored_test.c`
(T1 and D11: stored counters past their limits, a pool past its size, amounts of `INT32_MAX`, extreme stored fields, an entry missing
from the order, the refold, a step older than the last, a step of unknown time); `ledger_module_test.c` (the descriptor).

## Tests

`tests/ledger_bench.c` runs the module in the kit with `money.ledger_shared` as the shared selector; `tests/ledger_direct.c` calls the
handlers and the shared folds directly (for what the kit refuses before the module: reserved bytes, values outside a bounded field, a tail
that does not match its lengths). `tests/ledger_model.c` and `tests/ledger_model_rules.c` are the model: plain C written from the old
reactor, computing the expected output records byte for byte from the state; it never calls this module (it uses the shared placement
selectors `_entry_position`, `_count_follows`, `_last_night_not_voided` and `_combination_ok`, and keeps its own balance, lookups, line
scan and checks).

`tests/ledger_fuzz.c`: up to 12 stored facts with extreme ids, nights, amounts, flags, `text_missing` and texts (stored on and off), then
presets of the pool and the counters near and past their limits and of the order, then up to 3 requests with extreme fields, texts at
and past their limits, call variants, spoiled tails and head times (unknown, zero, negative, far), each compared byte for byte with the
model. One input in 16 goes through the kit (and ends with a refold); the rest call the handlers and folds directly.

The standard run (`-seed=1 -runs=200000`) finished clean in 142 s, run locally from the built binary (the build farm had left the
`fuzz_run` action waiting for more than 10 minutes). The kit is chosen by a hash of the whole input, not by a header byte: with a
header byte the fuzzer bred inputs that reach the kit's own code, each of which digests the 578,592-byte state around every call, and
the run slowed to about 280 inputs a second.

## Mutation check

Each guard below was broken once, alone; the sanitizer build of the package's tests and the fuzz target (`-seed=1 -runs=200000`, run
locally from the built binary) were run each time, and `src/` was restored with `git checkout` (`git status` clean for `src/` after the
last one). The first round missed two: the `BEFORE_COUNT` mutant did not compile (an unused variable) and the fuzz missed the
`TEXTS_FULL` mutant; the fuzz then got valid fields more often (calls, times, `replaces` 0, a pool within 64 bytes of full) and both were
run again with it.

| Mutation | Directed (tests failing) | Fuzz (inputs to the failure) |
|---|---|---|
| add `FULL`: `n_entries >= 6,144` to `>` | 1 (`entry_6144_is_accepted_and_6145_refused_full`) | found (11,689) |
| add `TEXTS_FULL`: only the counterparty counted | 3 (`texts_that_do_not_fit_are_refused_before_anything_is_emitted`, ...) | found (42,977) |
| add `BEFORE_COUNT` removed | 7 (`an_entry_before_a_later_count_needs_the_flag`, ...) | found (35,702) |
| add amount lower bound `< 1` to `< 0` | 5 (`amounts_outside_one_cent_to_twenty_thousand_euro_are_refused`, ...) | found (73) |
| night: one night in the future allowed | 3 (`nights_out_of_range_or_in_the_future_are_refused`, ...) | found (2,548) |
| recorder: a time of 0 seconds accepted | 3 (`a_step_of_unknown_time_decides_nothing_that_needs_it`, ...) | found (at once) |
| settlement: a difference of exactly -2,000,000 refused | 1 (`a_difference_of_exactly_the_limit_settles_both_ways`) | found (80,367) |
| count `FULL`: `n_counts >= 512` to `>` | 2 (`count_512_is_accepted_and_513_refused_full`, ...) | found (10,813) |
| `COUNT_NOT_LAST`: one later night tolerated | 7 (`a_count_never_skips_an_earlier_count`, ...) | found (59,057) |
| pieces: a sum above the counted cash accepted | 1 (`pieces_up_to_the_count_limit_are_summed_in_64_bits`) | found (15,149) |
| void `FULL`: `n_voids >= 512` to `>` | 1 (`void_512_is_accepted_and_513_refused_full`) | found (107,219) |
| `NOT_EMPTY`: a count alone no longer blocks an opening | 2 (`an_opening_goes_only_into_an_empty_ledger`, ...) | found (79,092) |
