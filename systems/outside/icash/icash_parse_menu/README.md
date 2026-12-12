# outside.icash parse_menu

The menu parser of the `icash` subsystem of Outside (T672c; `plan/wave5/port.md` 4.7 and the T672c row; rulings BG2,
BG3, BH1, BH2, T1, T3, T4, D25, D40, D46). It is the item and group half of the old `icashwire` codec (`icash_parse`,
`icash_parse_items`, `icash_parse_groups`, `icash_group_answer`) as one pure module. It reads the driver's
`outcall.answered` for the calls it owns (login, `ITEMS`, `GROUPS`, `ADD`, `UPDATE`, `GROUP_ADD`, `GROUP_UPDATE`) and
answers each with exactly one `outcall.result`; a listing page becomes the Money inputs `pos.put_*` in slices of at most
64 records of each kind per step, read from the stored blob one window per handler call.

| Part | Content |
|---|---|
| module | `icash.parse_menu`; descriptor `icash_parse_menu_module`; C prefix `icash_parse_menu` |
| selector | `icash.menu` (`icash_parse_menu_menu`, 632 bytes: the gos, the walk, two ranges, the wake and the tick's second), the one member of `icash_parse_menu_state` |
| scratch | `icash_parse_menu_scratch` (8,192 bytes): the room, which holds the run (the reader, its 4,096-byte string buffer and the row being read) and a copy of the menu |
| handlers | `outcall.answered` → puts, then `icash.parse_next` or (`icash.refusal_text` and) `outcall.result`; `clock.tick` → `icash.parse_slice`; `icash.parse_slice` → puts, then `icash.parse_next` or `outcall.result`; `rt.step_refused` → `icash.pull_again`; each may end with `clock.wake` (below) |
| folds | `outcall.go`, `icash.parse_next`, `outcall.result`, `icash.pull_again`, the seven puts (`pos.put_group`, `pos.put_item`, `pos.put_item_name`, `pos.pull_complete`, `pos.put_category_name`, `pos.put_category`, `pos.categories_complete`), `rt.started`, `clock.tick` and `clock.wake` |
| emits per call | each put kind at most 64, `pos.pull_complete` and `pos.categories_complete` at most 1, `icash.parse_next`, `icash.parse_slice`, `icash.refusal_text`, `outcall.result`, `icash.pull_again`, `clock.wake` at most 1 |

The module is pure: no writable data, no I/O, no call into another module, no allocation, no recursion. It changes
state only in the folds of records (AE1); the handlers read `icash.menu` and the record.

## Which answers it claims (BH2)

The fold of `outcall.go` keeps the go's `seq`, `call`, `operation` and argument in a ring of 4 for the operations above
(login is its own call, `ICASH_OP_LOGIN` 0). `outcall.answered` is claimed only when its `go_seq` is a kept go that is
not yet taken; the folds of the module's own `outcall.result` and `icash.parse_next` for that `go_seq` take it, so a
second answer, an answer after a stored result, an answer to a go never kept (`T672d`'s receipt operations among them)
and an answer after a restart change nothing (T4). The fold of `rt.started` clears the ring.

| Answer | `outcall.result` |
|---|---|
| driver outcome not `ANSWERED` | the outcome mapped: `UNREACHABLE` and `TLS` → `UNREACHABLE`, `TIMEOUT`, `TOO_LARGE` and `NO_ROOM` → `TOO_LARGE`, `BAD_ANSWER`, `NO_SECRET` → `NOT_CONFIGURED`, `BUSY` → `LIMITED`, `AGAIN` and anything above 9 → `UNKNOWN` (T3); `done` zero |
| status other than 200 | `HTTP_ERROR`: 429 `LIMITED`, 401 and 403 `UNAUTHORIZED`, else `BAD_ANSWER` |
| login | from the plain texts of the driver's capture rules (host 4.11: rule 1 `status`, rule 2 `error_message`): `"1"` with a captured session → `LOGGED_IN` `OK`; `"0"` → the message class below; anything else `MALFORMED` |
| `ADD`, `UPDATE`, `GROUP_ADD`, `GROUP_UPDATE` | the old `icash_parse` verdicts (below); `CHANGE_REFUSED` emits `icash.refusal_text {call, reason}` first (BG2) |
| `ITEMS`, `GROUPS` | the page (below): `DATA` `OK` when the walk ends, `MALFORMED` `BAD_ANSWER` when it cannot |

Every result carries the answer's `go_seq`, `retry_after_s`, `status` (0 above 599) and `exchanged`; a walk's later
results carry status 200 and `exchanged` 1. `commands` counts the records of the page for Money (0 for the rest).

Status 0 answers: `Session expired` or `Missing value for ses` → `SESSION_LOST` `REFUSED`; `Access denied…` or
`Authentication Error` → `ACCESS_DENIED` `UNAUTHORIZED`; `Bad signature or nonce` → `BAD_SIGNATURE` `UNAUTHORIZED`;
`sort must be in list…` on `ITEMS` → `SORT_REFUSED` `REFUSED`; a write → `CHANGE_REFUSED` `REFUSED` with the message cut to
64 bytes on a character boundary, control bytes and DEL as spaces; else `API_ERROR` `REFUSED`. Status 1 writes: `ADD`
needs a positive `SaleItemID` (`done.pos_id`), `UPDATE` is done, `GROUP_ADD` needs mode `created` and an id 1 to
2,147,483,647 (`done.pos_id`), `GROUP_UPDATE` needs mode `updated` and its own group (mode `created` is refused with
"the POS made a new category instead of changing this one"); anything else is `MALFORMED`. A document that is not one
object with known keys once each, `status` 0 or 1 and nothing after it is `MALFORMED`; `MALFORMED` zeroes `done`.

## The walk (D25, ruling BH1)

A listing answered with status 1 is read in slices. The first slice runs in the step of `outcall.answered`; a slice
that stops emits `icash.parse_next {go_seq, call, operation, offset, rows, hash, arg, done}` whose fold opens or
advances the walk. Each later `clock.tick` emits `icash.parse_slice {go_seq, hash, offset, rows, phase}` for the open
walk; the module handles it in the same cascade (its payload names the hash, so the engine opens the window) and emits
the next slice's puts and `icash.parse_next`, or the walk's `outcall.result`, whose fold closes the walk. A slice
of another walk, offset, row count or phase is not read; a walk whose stored offset, row count or phase is outside the
record's ranges asks for no slice.

Each slice surveys the whole document, then reads it from the first element: the rows before `rows` are read without
emitting (they keep the order, the groups already put and the counts exactly as in one pass), the element at `rows`
must start at `offset`, and rows are emitted while a row's records fit the 64 of each kind left in the step; a row that
does not fit starts the next slice. So the records, their order and `done` are those of the old one-pass parse
(`same_records_as_one_pass`). A walk is at most 13 slices (4.7): a page that still has rows after its 13th slice is
`MALFORMED`. A missing blob ends the walk with `BAD_ANSWER`, `exchanged` 1 (`a_missing_blob_ends_the_walk_as_a_failed_read`).
A listing answered inline is read the same way and is `MALFORMED` if it needs a second slice. `rt.started` drops the walk.

Items (old `icash_parse_items`): per row the new named groups (first 4 ids, once per answer, a set of 400) as
`pos.put_group`, then `pos.put_item` (cents rounded half away from zero, clamped to int32, prev id chaining, `GROUPS_CUT`,
`INV_CUT`) and `pos.put_item_name` (a name with a NUL is skipped alone); required fields, repeated keys and non-objects
skip the row. Groups (old `icash_parse_groups`): `pos.put_category_name` then `pos.put_category` with the 13 known keys
and the extras rule. The page end: `TotalRecords` equal to offset + rows completes with the count (0 when unsorted), more
continues, fewer ends with count 0, an empty page before the total is `MALFORMED`, no total ends a short page with
count 0.

## The wake (P749, perf-ticks K)

The need is 1 while a walk is open and in its ranges (the tick handler's own gate, `icash_parse_menu_walk_in_ranges`)
and none otherwise; it reads no data time, as the walk goes on one slice a tick. `icash_parse_menu_clock_probe` names
`icash.menu` and its `wake_s` (the former reserved word after `go_next`); `tick_at_s` is appended with a reserved word.
The fold of `clock.tick` sets `wake_s` to 0 and keeps the tick's `at_s`, the fold of `clock.wake` keeps the least ask
(`clockwake_fold`), and `rt.started` ends any walk, so the need after a start is none and the module keeps no
`rt.started` handler (perf-ticks' `started_posts_1_while_walking` reads `a_restart_ends_the_walk_and_posts_nothing`).

The answer and slice handlers copy the menu into the room and fold each `icash.parse_next` and `outcall.result` they
emit on the copy at the emit site (`icash_parse_menu_put_next`, `_put_result`); the puts and `icash.pull_again` touch
only the ranges, which the need does not read, so the copy does not take them. An answer and a routed refusal post
through `clockwake_after_step` (nothing behind a pending wake as short); a tick posts its need from its `at_s` unless it
emitted a slice; the slice handler, which runs in the tick's step after the tick's fold, posts the tick's wake from
`tick_at_s`, so a tick step posts one wake (`d1_parse`'s and `viva_parse`'s form).

The wakes would have taken the package over the 2,000 code lines of evborders, so the pure readers (cents, digits,
comma parts, cuts and cut copies) moved to the helper `systems/outside/icash/icash_text` (ruling BU1, as `d1_text`)
with their named tests; the message classes, the refusal reason and the clamp stay here.

## Refusals routed back (D40, 4.7)

The folds of the seven puts keep the smallest and largest `seq` of the walk in progress (`current`) and the fold of the
walk's result moves it to `last`, each with the operation and window. A routed `rt.step_refused` of this system whose
`origin_seq` lies in one of the two ranges emits `icash.pull_again {operation, arg}` once; its fold marks the range so a
second refusal answers nothing. Nothing else is emitted (`a_refusal_routed_back_forwards_nothing`).

## Choices where the design is silent

- The go table holds 4 gos (the queue keeps one call in flight per service); a fifth overwrites the oldest.
- `rows` of `icash.parse_next` is the index of the row the next slice starts with; `phase` is always 0.
- A walk result has `retry_after_s` 0; `commands` of a walk counts the records of the whole page.
- A login answer is judged only from the plain texts and `captured`; the session id's format is the driver's (the old
  codec's own check of its characters is gone with the id).
- `icash.refusal_text` is emitted for `CHANGE_REFUSED` only, with an empty reason when the POS gave none.

## Old cases with no counterpart

`a_failed_command_stops_the_page_as_malformed` and `a_command_that_is_not_taken_stops_the_page` (no command can fail:
records are emitted, and a step over its budget is refused by the host); the failing-command line of
`an_add_without_a_new_id_or_a_refused_command_is_malformed`; `missing_arguments_and_another_adapter_are_malformed` and
`an_arena_too_small_for_the_work_is_malformed` (no arguments, arena or adapter); `an_add_given_an_id_another_category_holds_is_not_done`
and `an_add_given_a_free_id_puts_the_category_on_the_pos` (the catalog's side, now Money and `icash_sync`); the session
and nonce assertions (T672b's builder holds the session). The receipt-operation lines of the answer cases run on
`ITEMS`, `GROUPS` and the writes; `pos.change_done` and `pos.change_refused` checks became `done` and `icash.refusal_text`.

## Files

| File | Content |
|---|---|
| `icash_parse_menu.h` | state, scratch and constants |
| `src/icash_parse_menu_glue.c`, `.h` | the fixed-shape glue |
| `src/icash_parse_menu_part.h` | the reader, the run, internal functions |
| `src/icash_parse_menu_text.c`, `_read.c`, `_survey.c` | message classes, the reason and the clamp (the other readers are `icash_text`), the JSON reader, the document survey |
| `src/icash_parse_menu_rows.c`, `_items.c`, `_groups.c`, `_slice.c` | the element walk and budget, rows, page end, slices |
| `src/icash_parse_menu_verdict.c`, `_answered.c`, `_tick.c` | verdicts, the answer, tick and slice handlers |
| `src/icash_parse_menu_fold.c`, `_refused.c` | the folds (the clock's included), the ranges and the refusal handler |
| `src/icash_parse_menu_wake.c` | the need, the probe, the room's copy and the handlers that post the wake |
| `tests/` | the bench (with an `outcall.queue` variant), the ported cases, the walk, forward, conversation, stored, queue and wake tests, the fuzz target (its host keeps wakes apart from the outputs, and the target judges each step's wake and `wake_s` against the model's own need) |
