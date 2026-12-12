# outside.icash parse_receipts

The receipts parser of the `icash` subsystem of Outside (T672d; `plan/wave5/port.md` 4.7 and the T672d row; rulings
BG1, BG3, BH1, BH2, T1, T3, T4, D25, D40, D46). It is the receipt half of the old `icashwire` codec (`icash_parse`,
`icash_parse_receipt`, `icash_parse_lists`) as one pure module. It reads the driver's `outcall.answered` for the calls
it owns (`RECEIPT`, `COMPLETED`, `OPEN`, `DELETED`) and answers each with exactly one `outcall.result`; a listing page
becomes the Money inputs `money.sales_put_receipt` and `money.sales_put_taken_up_to` and the subsystem's own
`icash.listed`, in slices of at most 64 records of each kind per step, read from the stored blob one window per call.

| Part | Content |
|---|---|
| module | `icash.parse_receipts`; descriptor `icash_parse_receipts_module`; C prefix `icash_parse_receipts` |
| selectors | `icash.receipts` (`icash_parse_receipts_receipts`, 632 bytes: the gos, the walk, two ranges, the wake and the tick's second) and `icash.tills` (`icash_parse_receipts_tills`, 224 bytes), the two members of `icash_parse_receipts_state` |
| scratch | `icash_parse_receipts_scratch` (7,168 bytes): the room, which holds the run (the reader, its 4,096-byte string buffer, the row and the chunk being read) and a copy of `icash.receipts` |
| handlers | `outcall.answered` → records, then `icash.parse_next` or `outcall.result`; `clock.tick` → `icash.parse_slice`; `icash.parse_slice` → records, then `icash.parse_next` or `outcall.result`; `rt.step_refused` → `icash.pull_again`; each may end with `clock.wake` (below) |
| folds of `icash.receipts` | `outcall.go`, `icash.parse_next`, `outcall.result`, `icash.pull_again`, `money.sales_put_receipt`, `money.sales_put_taken_up_to`, `rt.started`, `clock.tick`, `clock.wake` |
| emits per call | `money.sales_put_receipt` and `icash.listed` at most 64, `money.sales_put_taken_up_to`, `icash.parse_next`, `icash.parse_slice`, `outcall.result`, `icash.pull_again`, `clock.wake` at most 1 |

The module is pure: no writable data, no I/O, no call into another module, no allocation, no recursion. It changes
state only in the folds of its own records (AE1); the handlers read the two selectors and the record.

`icash.tills` is the old `icash_map` of the venue (door and bar register ids, cash and card payment types, tip
inventory ids, 8, 8, 8, 8 and 4 of 20 bytes). It starts from the instance's initial table (AT1) and folds
`icash.tills_set` (T679a): each set replaces the whole table, field by field (`icash_parse_receipts_tills_from`). Every
count is read within its array (T1). The club's start reads the map from the host's credentials file, validates it as
the old `icash_map_load` did and posts the set (4.8).

## Which answers it claims (BH2)

The fold of `outcall.go` keeps the go's `seq`, `call`, `operation` and argument in a ring of 4 for the four operations
above. `outcall.answered` is claimed only when its `go_seq` is a kept go that is not yet taken; the folds of the
module's own `outcall.result` and `icash.parse_next` take it, so a second answer, an answer after a stored result, an
answer to a go never kept (T672c's operations among them) and an answer after a restart change nothing (T4).

| Answer | `outcall.result` |
|---|---|
| driver outcome not `ANSWERED` | mapped as in T672c: `UNREACHABLE`/`TLS` → `UNREACHABLE`, `TIMEOUT`, `TOO_LARGE`/`NO_ROOM` → `TOO_LARGE`, `BAD_ANSWER`, `NO_SECRET` → `NOT_CONFIGURED`, `BUSY` → `LIMITED`, `AGAIN` and anything above 9 → `UNKNOWN` (T3) |
| status other than 200 | `HTTP_ERROR`: 429 `LIMITED`, 401 and 403 `UNAUTHORIZED`, else `BAD_ANSWER` |
| status 0 in the body | `SESSION_LOST` `REFUSED`, `ACCESS_DENIED` and `BAD_SIGNATURE` `UNAUTHORIZED`, else `API_ERROR` `REFUSED` (the old message classes) |
| status 0 with `error_message` exactly `Wrong value for OperationID`, `get-operation` only | the receipt does not exist (any more): `DATA` `OK` with `skipped` 1, `status` 0 and nothing issued, as an answer without the receipt's row, so `icash_sync` settles it at once with no fail back-off (ruling CW6); for every other operation it stays `API_ERROR` `REFUSED` |
| `RECEIPT` | the old `icash_parse_receipt`: one `money.sales_put_receipt` when the receipt is the asked id and usable, else `DATA` with `skipped` 1 |
| `COMPLETED`, `OPEN`, `DELETED` | the page (below): `DATA` `OK` when the walk ends, `MALFORMED` `BAD_ANSWER` when it cannot |

A document that is not one object with `status` 0 or 1, known keys once each and nothing after it is `MALFORMED`;
`MALFORMED` zeroes `done`. `commands` counts every record the answer emitted for Money and Outside.

Listings (old `icash_parse_lists`): `COMPLETED` emits `money.sales_put_taken_up_to` first when the argument has a mark,
then the ids of `NORMAL` sales and refunds with a complete time as `icash.listed {COMPLETED}` in chunks of 16, and keeps
the newest complete time in `done.newest_utc`; `OPEN` emits per `POS_OPEN` row a `money.sales_put_receipt {OPEN}` (paid
sum as `other_cents`) and its id in `icash.listed {OPEN}` chunks with `prev_id` chaining, `UNSORTED` and the `END` flag
of the last chunk; `DELETED` emits `money.sales_put_receipt {VOID}`. Other statuses, types, times, repeated keys and
non-objects skip the row. The page ends (`done.flags` `END`) when it is shorter than 100 rows or reaches `TotalRecords`.

## The walk (D25, ruling BH1)

A listing answered in a blob is read in slices. The first slice runs in the step of `outcall.answered`; it surveys the
whole document once, then reads rows while their records fit the 64 of each kind left in the step. A slice that stops
emits `icash.parse_next {go_seq, call, operation, phase, offset, rows, hash, arg, done}` whose fold opens or advances the
walk: `offset` is the byte where the first row not read starts, `rows` the rows read so far, `done` the page so far,
and `phase` bit 0 says the survey found a `TotalRecords`. Each later `clock.tick` emits `icash.parse_slice` for the
open walk; the module handles it in the same cascade and **resumes at the stored offset**: it feeds the reader
`{"data":{"Data":[` and then the blob from `offset` on, so a slice reads only its own rows (T672c's note: no re-parse
from the start). The resumed reader needs a `,` before `offset`, the first row at exactly `offset`, `0 < rows < offset`
and a listing operation, else the walk ends `MALFORMED`. A slice of another walk, offset, row count, phase or hash is not
read; a walk whose stored offset, rows or phase is outside the record's ranges asks for no slice.

A walk is at most 13 slices (4.7): a page that still has rows after its 13th slice is `MALFORMED` (832 open rows is the
longest page that ends). A missing blob ends the walk with `BAD_ANSWER`, `exchanged` 1. A listing answered inline that
needs a second slice is `MALFORMED`. `rt.started` drops the walk. A refused slice leaves the walk where it was.

## The wake (P750, perf-ticks K)

The need is 1 while a walk is open and in its ranges (the tick handler's own gate,
`icash_parse_receipts_walk_in_ranges`) and none otherwise; it reads no data time, as the walk goes on one slice a tick.
`icash_parse_receipts_clock_probe` names `icash.receipts` and its `wake_s` (the former reserved word after `go_next`);
`tick_at_s` is appended with a reserved word. The fold of `clock.tick` sets `wake_s` to 0 and keeps the tick's `at_s`,
the fold of `clock.wake` keeps the least ask (`clockwake_fold`), and `rt.started` ends any walk, so the need after a
start is none and the module keeps no `rt.started` handler (perf-ticks' `started_posts_1_while_walking` reads
`a_restart_ends_the_walk_and_posts_nothing`).

The answer and slice handlers copy `icash.receipts` into the room behind the run and fold each `icash.parse_next` and
`outcall.result` they emit on the copy at the emit site (`icash_parse_receipts_put_next`, `_put_result`); the Money
puts, `icash.listed` and `icash.pull_again` touch only the ranges, which the need does not read. An answer and a routed
refusal post through `clockwake_after_step` (nothing behind a pending wake as short); a tick posts its need from its
`at_s` unless it emitted a slice; the slice handler, which runs in the tick's step after the tick's fold, posts the
tick's wake from `tick_at_s`, so a tick step posts one wake (`icash_parse_menu`'s form).

## Refusals routed back (D40, 4.7)

The folds of the two Money puts keep the smallest and largest `seq` of the answer in progress (`current`); the fold of
its result moves the range to `last`, with the operation and argument. A routed `rt.step_refused` of this system whose
`origin_seq` lies in one of the two ranges emits `icash.pull_again {operation, arg}` once; its fold marks the range so
a second refusal answers nothing. `icash.listed` is Outside's own kind and keeps no range.

## Choices where the design is silent

- Chunks per slice (BG1): a slice flushes its last, possibly short, chunk. `OPEN` slices stop after 64 puts, a multiple
  of 16, so the `icash.listed` records of a walk are byte for byte those of one pass; only their place in the log
  differs, each slice's chunks following its puts (`same_records_as_one_pass` compares per kind).
- `commands` of a resumed slice is rebuilt from `done` (puts, plus listed ids / 16, plus the mark), not stored.
- The go table holds 4 gos; a fifth overwrites the oldest. A walk result has `retry_after_s` 0.
- A slice past the 13th is judged after it is read, so the 13th slice's puts stand before its `MALFORMED` result
  (puts are idempotent).

## Old cases with no counterpart

The old answer cases on login and writes are T672c's; `missing_arguments_and_another_adapter_are_malformed` and
`an_arena_too_small_for_the_work_is_malformed` have no arguments, arena or adapter here. `icashwire_refuse_test`'s map
cases are the club's (`apps/club/venue`).

## Files

| File | Content |
|---|---|
| `icash_parse_receipts.h` | state, scratch and constants |
| `src/icash_parse_receipts_glue.c`, `.h` | the fixed-shape glue |
| `src/icash_parse_receipts_part.h` | the reader, the run, internal functions |
| `src/icash_parse_receipts_text.c`, `_read.c`, `_survey.c` | numbers and times, the JSON reader and resume, the survey |
| `src/icash_parse_receipts_rows.c`, `_op.c`, `_list.c`, `_receipt.c` | the element walk and budget, row fields, listings, the receipt |
| `src/icash_parse_receipts_slice.c`, `_verdict.c`, `_answered.c`, `_tick.c` | slices, verdicts, the answer, tick and slice handlers |
| `src/icash_parse_receipts_fold.c`, `_refused.c` | the folds (the clock's included), the ranges and the refusal handler |
| `src/icash_parse_receipts_wake.c` | the need, the probe, the room's copy and the handlers that post the wake |
| `src/icash_parse_receipts_tills.c` | the fold of `icash.tills_set` into `icash.tills` |
| `tests/` | the bench (with an `outcall.queue` variant), the ported cases, the walk, forward, conversation, stored, queue, tills, text and wake tests, the fuzz target (wild tills enter as a folded `icash.tills_set`; its host keeps wakes apart from the outputs, and the target judges each step's wake and `wake_s` against the model's own need) |
