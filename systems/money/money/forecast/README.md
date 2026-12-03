# money.forecast

The domain module of the forecast part of the `money` subsystem of the `money` system (`plan/wave5/port.md` sections 4.1 to 4.3 and
4.5, the T643b row of 11.4). It keeps the expected income per night and decides the one request that changes it, the typed
`money.forecast_put` that `set_night_forecast`'s ask sends. It replaces the old `systems/club/money/forecast` (`forecast_react`,
`forecast_fold`) and is built on the merged catalog `systems/money/money/catalog` (T640a), which it does not change.

| Part | Content |
|---|---|
| module name | `money.forecast`; descriptor `forecast_module` (`src/forecast_glue.c`) |
| handles | `money.forecast_put` |
| emits | `money.forecast_set`, `money.forecast_rejected`, `money.answered_money` (at most one of each per request) |
| selector | `money.forecast` (`forecast_nights`, 57,352 bytes), folds `money.forecast_set`, `money.forecast_cleared`, `money.forecast_rejected` |
| reads | `money.forecast` |
| state | `forecast_state` (the table alone); no scratch |

The module is pure: no writable data, no I/O, no calls into another module, no allocation, no recursion. Another module of the subsystem
(`view_money`, T643f) reads the selector `money.forecast` as `forecast_nights` and the functions `forecast_find`, `forecast_full` and
`forecast_stored` of `forecast.h`.

## State

`forecast_nights` holds `FORECAST_CAP` (1,024) records ascending by night, then `n_nights` and `n_rejected`. A zeroed table is the empty
table and slots past `n_nights` stay zero, so the table is a pure function of the records folded into it. `forecast_record` is the 48 bytes
of `money_forecast_set` followed by `made_utc` (56 bytes): `made_utc` is the head time of the set fact in whole seconds (ruling 4.10 and
D11 took the field out of the payload), 0 when the head time is unknown.

- `money.forecast_set` replaces the record of its night or inserts it in night order. With no room the fact is counted in `n_rejected` and
  not stored (the handler's `FULL` check makes that unreachable in normal operation).
- `money.forecast_cleared` removes the night, shifts the later nights down and zeroes the freed slot; an unknown night changes nothing.
  Nothing in the new code emits it (the old `forecast.drop` was sent only by `clubd import`, which the port drops, T640a): the conversion
  writes it.
- `money.forecast_rejected` increments `n_rejected`, saturating.
- A fold reads its part and the record only (AD1) and changes the table only for the module's own facts (AE1). The stored count is read as
  `min(n_nights, 1,024)` before any index (T1); the folds do no arithmetic on a stored amount, night or time.

## The request

A request whose `call` is outside the catalog's ranges (a tool above 159, a caller outside 1 to 3, a reserved byte, a system outside 1 to
16, a slot outside 1 to 5, arguments above 65,472 bytes) is dropped with no answer (ruling AF2). Every other request ends with exactly one
`money.answered_money`, emitted last, which copies the request's `call` whole. `made` below is the head time in seconds (0 when unknown).

The checks, in the old order; the first failure emits `money.forecast_rejected` (the night, command 1, the reason) and then the answer
with outcome `REFUSED` and the same reason:

| reason | rule |
|---|---|
| `BAD_FIELD` (1) | `has` only bits 1, 2, 4, 8; the three reserved bytes zero; `made` above 0 (a head time of unknown, zero or before 1970-01-01 00:00:01 refuses) |
| `BAD_NIGHT` (2) | night in 10,957..47,481 |
| `BAD_AMOUNT` (3) | every amount in 0..100,000,000 (checked before the sum, T1); a non-zero part has its `has` bit; low <= expected when low is given; high >= expected when high is given; bar + door <= expected |
| `OLDER` (4) | the stored record of the night has a later `made` |
| `FULL` (5) | a new night while 1,024 nights are stored |

Then a request equal to the stored record in every field but `made` (the source counts: a request is always a hand edit, `source` 2)
answers `UNCHANGED` and emits nothing else, and the stored record keeps its `made`. Otherwise the module emits `money.forecast_set` (source
2) and answers `CHANGED`; when a record was stored, the answer carries it (`replaced` 1, `replaced_made_utc`, `replaced_expected_cents`,
`replaced_source`) because the view prints "it replaces the forecast made ... by ..." after the fold has replaced it. An equal `made` with
other values replaces (a corrected re-import); a stored record made later refuses.

`BAD_NIGHT` and `BAD_AMOUNT` have no name in the catalog header (T640a declares only reasons 1, 4 and 5 there, the lock bounds `reason`
to 1..5): `forecast.h` names them `FORECAST_REJECT_BAD_NIGHT` and `FORECAST_REJECT_BAD_AMOUNT`.

## What differs from the old module

- One request, one answer: the old reactor emitted at most one fact and the tool read the outcome from it; here the answer is a record
  and the view reads the replaced record from it.
- The put carries no `source` and no `made_utc` (T640a): the source is always hand and the time is the head time. The old import put
  (source 1) has no sender any more; a stored record of source 1 (converted) is replaced by a put of the same figures, as before.
- The old `drop` command is gone (see above); its reactor cases are ported as folds of `money.forecast_cleared` where a state is needed.
- No `corr` or `mono_ms`: the runtime's `cause` and head time do that (a test reads them).

## Ported old cases (D24)

Every old test name of `systems/club/money/forecast/tests` is below with its new test, in `tests/`. A name that was kept is in the file
named; "n/a" says why a case cannot exist any more.

| Old case | New |
|---|---|
| forecast_put: 23 | `forecast_put_test.c`, same names, except: `source_other_than_import_or_hand_is_a_bad_field` n/a (the put has no source), replaced by `a_put_is_always_a_hand_edit`; `reserved_byte_not_zero_is_a_bad_field` is in `forecast_direct_test.c` (the kit refuses a non-zero reserved byte before the module sees it) |
| forecast_fold: 11 | `forecast_fold_test.c`: `commands_and_wrong_versions_change_nothing` is `commands_and_other_kinds_change_nothing`; `null_arguments_change_nothing` n/a (no NULL state, `ev_view_state` checks the size: `a_view_of_the_wrong_size_decides_nothing`); `clearing_every_night_gives_the_empty_slice` is `..._empty_table`; `set_inserts_into_an_empty_slice` is `..._table` |
| forecast_capacity: 7 | `forecast_capacity_test.c`; `drop_when_full_frees_a_slot` is `a_cleared_night_when_full_frees_a_slot` (a cleared fact folded); `filling_through_the_reactor_in_reverse_keeps_order` is `..._the_handler_...` |
| forecast_select: 5 | `forecast_select_test.c`; `null_slice_has_no_night_and_is_not_full` n/a (no NULL table); `empty_slice_has_no_night` is `empty_table_has_no_night` |
| forecast_drop: 9 | n/a: the command is gone (T640a); `dropped_night_can_be_set_again` is `a_cleared_night_when_full_frees_a_slot`; `facts_and_unknown_types_are_not_answered`, `commands_of_another_version_are_not_answered`, `null_arguments_are_not_answered` and `answer_without_room_sets_the_overflow_mark` are the runtime's (`evstep` refuses an emit without room and drops a kind the module does not declare) |
| forecast_replay: 3 | `forecast_replay_test.c`: `history_produces_the_expected_facts`, `only_facts_and_answers_are_produced`, `replaying_the_log_rebuilds_the_same_table` |
| forecast_rx: 5 | `forecast_replay_test.c` (`a_put_through_the_step_folds_the_set_fact`, `an_identical_put_through_the_step_stores_nothing`, `a_refusal_through_the_step_is_stored_and_counted`) and `forecast_module_test.c` (`the_module_wires_into_its_subsystem`) |
| forecast_layout: 10 | `forecast_module_test.c` (sizes, limits, descriptor); the type ids and rows are the catalog's tests |

## Tests

| File | Content |
|---|---|
| `tests/forecast_bench.*` | the bench on the kit (`system_number` 2) with a refusing instance, and the fixtures |
| `tests/forecast_direct.*` | a direct harness for what the kit refuses to deliver (a non-zero reserved byte, too many argument bytes) |
| `tests/forecast_put_test.c` | the checks and the replace rules |
| `tests/forecast_answer_test.c` | the answer: outcomes, the replaced record, the call copied whole, one answer, a call dropped, the cause and time |
| `tests/forecast_fold_test.c`, `forecast_select_test.c`, `forecast_capacity_test.c` | the three folds, the selectors, the 1,024 limit |
| `tests/forecast_stored_test.c` | ruling T1 (stored extremes, counts past the limit, sums), refold, a refused step, D11 (an older step, an unknown time) |
| `tests/forecast_replay_test.c`, `forecast_module_test.c`, `forecast_direct_test.c` | history and replay, the descriptor, the direct cases |
| `tests/forecast_model.*`, `tests/forecast_fuzz.c` | the model of the fuzz target in standard C (linear searches), and the fuzz target: up to 12 stored records with extreme fields (any `has`, source, night, amounts, time), then up to 3 requests compared with the model byte for byte, the fold of their outputs and the refold |

## Files

| File | Content |
|---|---|
| `forecast.h` | the record, the table, the state, the descriptor, `forecast_find`, `forecast_full`, `forecast_stored` |
| `src/forecast_glue.h`, `src/forecast_glue.c` | the glue of runtime 5.2 |
| `src/forecast_table.c` | the lookup and the three folds |
| `src/forecast_check.c` | the call ranges, the checks, the candidate record |
| `src/forecast_put.c` | the handler |
| `src/forecast_answer.c` | the emit helpers |

## Mutation check

Each key guard of `src/` was broken once, alone; the san build of the module's tests and the fuzz target (`-seed=1 -runs=100000`, local run)
were run each time, and `src/` was restored with `git checkout` (`git status` clean for `src/` after the last one). A "directed" failure
is at least one failing test of this package.

| Mutation | Directed | Fuzz |
|---|---|---|
| `OLDER` strict (`>` to `>=`) | 6 fail | found |
| call guard on `tool` removed | 1 fails | found |
| `FULL` check never true | 2 fail | found |
| `made > 0` to `made >= 0` | 3 fail | found |
| amount range lower bound only | 2 fail | found |
| bar + door sum check removed | 1 fails | found |
| stored count not clamped to 1,024 | 2 fail (sanitizer) | found |
| fold: full table inserts instead of counting | 2 fail | found |
| candidate source import instead of hand | many fail | found |
| replaced `made` not carried | 7 fail | found |
| fold stores `made` plus one | many fail | found |
| unknown head time read as a number, not 0 | 1 fails (`a_set_of_unknown_time_is_stored_with_made_zero`, added after the first run found no directed failure) | found |
| `cleared` removes nothing | 4 fail | found |
| night upper bound `>` to `>=` | 1 fails | found (after boundary nights were added to the fuzz; the first run missed it in 100,000 runs) |
| night lower bound `<` to `<=` | 1 fails | found |
| part declared test inverted | many fail | found |
