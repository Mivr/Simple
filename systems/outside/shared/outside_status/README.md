# outside.status

The system-scope selector of Outside that holds what the status of the outside systems is made of: for each connector
(iCash, the website database `d1`, Viva) and for the key fetch of Front, the open call, the last success, the last
failure, the outcome of that failure and the count of skipped records (`plan/wave5/port.md` sections 2.1 and 2.2 row 27,
4.5 and 4.7, decisions D20, D39, D14, ruling F and the T671c row of section 11.5; rulings T1, AE1, AE2). It is fold-only:
no handler, no read, no slot, no scratch. It replaces the `status()` of the four old adapters (`icash_status`,
`d1sync_status`, `viva_status`, `keysync_status`), which `synctool` read. `sync_ask` (T675a) and `sync_view` (T675b) read
it; the waiting and failed change counts of the old status line come from `outside.venue` and `outside.money`, not from
here.

| Part | Content |
|---|---|
| module name | `outside.status`; descriptor `outside_status_module`; C prefix `outside_status` (D50) |
| selector | `outside.status` (`outside_status_status`, 160 bytes), the one member of `outside_status_state`: four `outside_status_adapter` of 40 bytes, in the old registry order `ICASH` 0, `ACCESS` 1, `D1` 2, `VIVA` 3 |
| folds | the 8 entries below, in this order, each external in its catalog |
| reads | none |

| Entry | Kind | Effect |
|---|---|---|
| `rt.started` | `EV_KIND_STARTED` | every adapter is emptied except an open call and its start time (D14) |
| `icash.started`, `d1.started`, `viva.started` | `ICASH_STARTED`, `D1_STARTED`, `VIVA_STARTED` | the call opens: `call` and `started_s` (the head time in whole seconds) |
| `icash.ended`, `d1.ended`, `viva.ended` | `ICASH_ENDED`, `D1_ENDED`, `VIVA_ENDED` | for the open call only: it closes, and the record is judged (below) |
| `signin.fetch_status` | `SYNC_SIGNIN_FETCH_STATUS` | phase 1 opens the fetch, phase 2 closes the open fetch and is judged: outcome 0 is a success, any other a failure; any other phase changes nothing |

An `ended` for a call that is not the open one (or when no call is open, or its number is 0) changes nothing, as the old
`vivasync` and `keysync` folds ignored it. A new `started` replaces the open call. The time of a success or a failure is
the head time of the `ended` in whole seconds (`time_us / 1,000,000`); when that time is unknown (`INT64_MIN`) it is the
start time of the call, as the old folds took `started_utc`; an unknown start time is 0, which the view prints as
"never" (old: time 0 is never). No record holds a time: the head carries it (4.7).

## What an `ended` is judged as

Each judgement gives "success" (sets `last_ok_s`, adds the record's skipped count, saturating), "failure" (sets
`last_failure_s` and `last_outcome`), both, or neither. The rules are those of the old `apply_end` of each sync module,
reading the record only; where the old module decided from its own state, the choice is listed under "Choices".

| Record | Rule, first match wins |
|---|---|
| `icash.ended` | `note` NOT_CONFIGURED: failure NOT_CONFIGURED. `note` STALE, or `done.answer` LOGGED_IN, SESSION_LOST, SORT_REFUSED: neither. `done.answer` CHANGE_REFUSED: failure REFUSED. `outcome` OK: success with `done.skipped`. Else failure with `outcome` |
| `viva.ended` | `note` NOT_CONFIGURED: failure NOT_CONFIGURED. `note` ACCOUNT_OFF, `done.answer` TOKEN, or an account search refused for its missing token (`viva_ended_token_missing`, T677e): neither. `outcome` OK: success with `done.skipped`. Else failure with `outcome` |
| `d1.ended`, `outcome` OK, a read (operations 1 to 5) | success; if `done` verdict is not `ROWS`, also failure BAD_ANSWER; else its `skipped` is added (not for `RESV_MISSING`, whose field is `dropped`) |
| `d1.ended`, `outcome` OK, `CHECK` | neither when the verdict is APPLIED, FAILED or NOT_APPLIED; else failure BAD_ANSWER |
| `d1.ended`, `outcome` OK, `PUSH` | neither when the verdict is APPLIED, FAILED or UNSURE; else failure BAD_ANSWER |
| `d1.ended`, `outcome` OK, any other operation | failure BAD_ANSWER |
| `d1.ended`, `outcome` REFUSED with `http_status` 0 (the request was never built) | a read: failure NOT_CONFIGURED; a push or check: neither |
| `d1.ended`, any other outcome | failure with that outcome; NOT_CONFIGURED for a push too |
| `signin.fetch_status` ended | `outcome` OK: success; else failure with `outcome`. Skipped keys are not counted (the old key fetch status never showed them) |

An `outcome` or a `note` above its range is a stored value (T1): it is kept as it is for a failure (the view prints "unknown
outcome N"), and matches no rule above, so an unknown `note` or `answer` falls through to `outcome`.

## Choices where the design is silent

- **`rt.started` empties the status** (`starts_empty_after_rt_started`) except an open call: the old sync states were not
  persistent, so "last successful pull" was "never" after a restart. The sync modules keep their open calls at a restart
  (D14) and the queue answers them in or after the same step, so this module keeps the call and its start time too and
  closes it when its `ended` comes. A converted log has no open call, so the state starts equal to its initial state (7.3).
- **No state of the sync module is read.** Three old decisions depended on it and cannot be taken here: a viva `SALES` call
  that ends `TOO_LARGE` while the window can still be halved is not a failure in the old code (here it is a failure TOO_LARGE);
  the `relogins` limit of iCash that turns a re-login into a failure UNAUTHORIZED (here the re-login answers change neither time);
  and the iCash receipt that is skipped after three failed fetches (counted in the old `skipped`, not here).
- **`skipped` accumulates** for iCash and Viva as the old count did. The old d1 count was the skipped records of the last
  completed pull of each of its five streams, summed; the status cannot see where a pull ends, so here it also accumulates
  the `skipped` of each page that holds rows. The view saturates it to 65,535 as the old status did.
- **The old status `in_flight`** is `call != 0`. The old iCash and Viva flag was "an operation is open", the old d1 flag
  "a call is open"; both are the open call here.

## Selectors

Both take `const outside_status_status *` and treat NULL as unavailable.

| Function | Old | Returns |
|---|---|---|
| `outside_status_adapter_of` | the `sync_slice` | the adapter at an index, NULL for an index past 3 |
| `outside_status_line_of` | `status()` | `last_ok_utc`, `last_failure_utc`, `last_outcome`, `in_flight`, `skipped_records` (saturated to 16 bits) of an adapter; false for NULL or an index past 3 |

## Files

| File | Content |
|---|---|
| `outside_status.h` | types, constants, selector functions, `outside_status_module` |
| `src/outside_status_glue.h`, `.c` | the fold thunks, the table, the descriptor |
| `src/outside_status_status.c` | the eight folds, each handing its record to the book |
| `src/outside_status_book.c` | open, close, restart, the seconds of a head time |
| `src/outside_status_judge.c`, `_judge_d1.c` | what an `ended` is judged as |
| `src/outside_status_select.c` | the two selectors |
| `src/outside_status_part.h` | what the files of the module share |
| `tests/outside_status_bench.*`, `_bench_records.c` | the bench (a test kit): an Outside with the four subsystem catalogs and this module as a system-scope instance; record builders |
| `tests/outside_status_module_test.c` | the descriptor, the empty state, the selectors |
| `tests/outside_status_entry_test.c` | one test per status entry |
| `tests/outside_status_judge_test.c`, `_d1_test.c` | the rules above |
| `tests/outside_status_restart_test.c` | `starts_empty_after_rt_started` and the open call at a restart |
| `tests/outside_status_stored_test.c` | calls not open, call 0, unknown and extreme times, phases, saturation, extreme stored fields, refold |
| `tests/outside_status_model.*`, `outside_status_fuzz.c` | a model in standard C written from the old rules, and the fuzz target: up to 12 stored records with extreme fields first, then compared with the model, then the lines, then a refold |
