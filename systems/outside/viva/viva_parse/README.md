# outside.viva parse module

`viva.parse` reads the answers of the Viva connector (card sales, wallets, beneficiaries, account transactions and the
account token) and turns them into the mirror inputs of `bank` and the `outcall.result` of the call. It is a pure
module of the `viva` subsystem of Outside (system 3): it holds no secret, sends nothing and computes no request; the
requests are `viva_request`'s, the token and the pass plan `viva_sync`'s. The parsing cases of the old `vivawire` and
`vivasync` are kept as named tests.

## Contract

| Input | Handler | Emits |
|---|---|---|
| `outcall.answered` of a call in the go table | `on_answered` | puts, then `outcall.result`, or `viva.parse_next` when a walk pauses; `clock.wake` |
| `clock.tick` | `on_tick` | `viva.parse_slice` for the open walk (ruling BH1); `clock.wake` |
| `viva.parse_slice` of the open walk | `on_parse_slice` | the next slice: puts, then `parse_next` or `result`; the tick's `clock.wake` |
| `rt.step_refused` of a put of this module | `on_step_refused` | `viva.pull_again` with the window of the refused range; `clock.wake` |

| Selector | Folds | Content |
|---|---|---|
| `viva.walk` | `outcall.go`, `answered`, `result`, `done`, `viva.parse_next`, `viva.parse_slice`, `viva.pull_again`, `rt.started`, `clock.tick`, `clock.wake` | the go table, the call being read, the open walk, its slice count, two put ranges, the pending wake and the second of the last tick |
| `viva.config` | `viva.config_set` (T679a: replaces the whole config; initial from the instance, D49) | up to 16 till terminals and the configured start day |

Puts: `bank.cardpay.put_sale`, `put_taken_up_to`, `bank.wallet.put_balance`, `put_beneficiary`,
`put_beneficiary_name`, `put_txn`. At most 64 of a kind in one step (two marks). The scratch (26,400 bytes, within `VIVA_PARSE_SCRATCH_BYTES`, 40 KiB)
holds the walker and a copy of the walk the wake is judged on.

Go table (ruling BH2): the fold of `outcall.go` keeps the last four calls of operations 1..5 (`go_seq`, call,
operation, argument; the oldest is replaced). An `outcall.answered` is claimed only when its `go_seq` is in the table
with one of those operations, not yet answered and no walk is open; any other answer is left alone. A new go ends an
open walk.

The driver outcome of `answered` maps as: 0 read the answer; 1, 2 `UNREACHABLE`; 3 `TIMEOUT`; 4, 8 `TOO_LARGE`; 5
`BAD_ANSWER`; 6 `NOT_CONFIGURED`; 7 `LIMITED`; 9 and above `UNKNOWN`, with a zero `done`. For a list call HTTP 429 is
`LIMITED`, 401 and 403 `UNAUTHORIZED`, 204 of a transaction search `OK` with answer `END`, any other non-200
`BAD_ANSWER` (answer `HTTP_ERROR`). A 200 body that is not one JSON value of the expected shape is `BAD_ANSWER`
(`MALFORMED`); `Success: false` or a non-zero `ErrorCode` is `REFUSED` (`API_ERROR` with the code).

The token call (operation 5) never sees the token: the driver captures `access_token` as a secret and `expires_in` as
plain number 1. A 200 with a capture and a given lifetime of 300 to 86,400 s is `OK` with `viva_done_token`
(`answer TOKEN`, the lifetime); 400 and 401 are `UNAUTHORIZED` (`TOKEN_REFUSED`), 429 `LIMITED` (`HTTP_ERROR`), anything
else `BAD_ANSWER` (`MALFORMED`).

## Rows

Sales (`{"Transactions": [...], "Success": true}`) become `put_sale`: a uuid id, a zoned time inside bank days, a
status letter, a type 0..255, amounts up to 100,000.00, a tip between zero and the amount, euro only; a till flag when
the terminal is in the configured list (all terminals when the list is empty). The first window of a pass (`from` 0)
starts at noon of the start day (configured, or seven days back) for 30 minutes and is put first as
`put_taken_up_to`; the last window with a mark puts the mark after its rows. Wallets (an array) become `put_balance`
stamped with the call time. A transaction page (an array) becomes `put_txn`; fewer than 500 rows complete the list.
Beneficiaries are sorted by account into `put_beneficiary` and both names; the previous account chains them and an
end marker follows a page with no skipped row (128 at most). A row that fails a rule is counted as skipped.

## Walk

A list answer is read in slices of 64 rows (`VIVA_PARSE_SLICE_ROWS`), at most 13 slices (832 rows). The first slice
runs on `answered`: it reads the whole document once (one JSON value, the envelope, the number of rows) and only then
puts anything, so a broken document puts nothing. A page of more than 832 rows is `TOO_LARGE`, so the sync halves the
window. When rows remain, the module emits `parse_next` with the byte offset of the next row, the rows read, the blob
hash, the argument and the `done` so far, and its fold opens the walk. The fold checks the continuation first: it must
name the call being read with that call's operation and argument, the phase of the operation, an offset of 1 to
`VIVA_WALK_BYTES_MAX` and at most 832 rows (128 for beneficiaries); any other stops the walk, and the call ends at the
queue (`LOST`) and is read again. The fold counts the slices of the walk (saturating at 255); the thirteenth slice may
not pause, so rows left after it end the walk `BAD_ANSWER` (`MALFORMED`) and that slice's puts stand. Each `clock.tick` emits one `viva.parse_slice`;
its handler (the payload names the hash, so the engine opens the window) resumes the blob at the stored offset, checks
that the byte before it is the `,` before a row, and reads the next 64. A 500-row transaction page is 8 steps. A slice
that does not match the open walk is ignored; a refused slice step leaves the walk where it was and the next tick
emits it again. A walk needs the body in a blob: an inline answer of more than one slice, a moved offset or a missing
blob ends `BAD_ANSWER` (`MALFORMED`).

Beneficiaries are sorted, so each slice reads the whole list again and puts the next 32 (phase 1, `rows` the next
index): the only walk that does not resume at its stored offset, since a sorted list needs every entry; it is at most
128 entries in at most 4 slices.

## Refusals

The puts of a step are the records between its input (`answered` or `parse_slice`) and the step's closing
`parse_next` or `result`, so the folds of those three mark the range instead of a fold per put. The range of a call
(operation and argument from the go table) runs from its first put to its last; a new claimed answer or go moves it to
`ended`. A routed refusal of this system whose `origin_seq` falls in a held, unanswered range of a list read
(operations 1..4) emits `pull_again`, and its fold marks the range so it is pulled once. A token answer puts nothing
and has no range. `rt.started` drops the walk and the go table and moves the range in progress to `ended`, so a
refusal routed back after a restart still pulls its window again.

## Time

The module keeps no count and no age: it consumes `clock.tick` only to ask for the next slice of its open walk, one
slice per tick whatever `missed` says, so a gap delays a walk and changes nothing else (a walk that outlives its call
is closed by the queue's `outcall.done`). Nothing is set outside a tick step that a tick counts, so there is no `fresh`
mark. What a `need_s` reads is the walk: 1 while `walking` (the tick's slice either goes on or ends the walk), none
otherwise, whatever the time and the reads. The only record that opens the wait is the module's own `viva.parse_next`,
emitted in an `outcall.answered` or `viva.parse_slice` step of this subsystem (that step posts); `outcall.result`,
`outcall.done`, `outcall.go` and `rt.started` close it. No wait survives a start, so the `rt.started` step owes
nothing.

## Choices where the design is silent

- `commands` is the number of puts: rows put, plus the marks of a sales window, plus the end marker of beneficiaries.
- A failed answer keeps only `from`, `to`, `error_code` and `answer` in `done`; a token answer only its lifetime.
- The window is computed again from the argument and the configured start: wallets and beneficiaries carry none; an
  invalid window (backwards, over 72 hours, a search page 0, no clock, a start day outside bank days) is `BAD_ANSWER`.
- A later slice checks only the byte before its offset; a stored offset that lands on another row's `,` would be read
  from there. A state preset outside the fold's ranges is still read safely: the slice handler checks the phase, the
  rows and the offset against the blob again and ends the walk `BAD_ANSWER`. Stored values are capped when folded: retry to 3,600 s, status to 599.
- Old cases without a counterpart here: request building, credentials, the basic header, the terminal list and the
  start date text (`viva_request`, `viva_sync`); the session token cases (the token never reaches this module); the
  NULL argument, small arena and refused command cases (no pointer is public; the runtime refuses a step that overflows).

## The wake (P751)

The need (`viva_parse_need`, probe on `viva.walk`) is 1 second while a walk is open, else none: the walk goes on one
slice a tick. `wake_s` sits in the walk's former reserved bytes; `tick_at_s` (appended, the walk is 672 bytes) keeps the
second of the last tick. Each handler folds its input and its own emits on the scratch copy at the emit sites, then
posts after the step: an answer or a refusal posts as M9 (1 unless the pending wake is already 1), a tick posts its need
from `at_s` unless it emitted a slice, and the slice handler, which runs inside the tick's step, posts the tick's wake
from the stored `tick_at_s`, so a tick step posts exactly one wake. `viva_parse_wake_test` holds the named cases; the
fuzz folds the wakes into its model and judges the need after each delivery.

## Mutation

The type object's member loop (`take_type`) checks neither a failed skip nor how the loop ended: jpull's error and end
states are sticky (`lib/fmt/jpull/src/jpull.c:281`), so the row's next member read is broken and the read fails either
way.

## Files

| File | Content |
|---|---|
| `viva_parse.h` | constants, config, state and the module |
| `src/viva_parse_on.c`, `run.c`, `slice.c` | handlers, first checks, slices, results and continuations |
| `src/viva_parse_fold.c` | folds of `viva.walk` |
| `src/viva_parse_wake.c` | the need, the probe, the scratch copy and the wake posts |
| `src/viva_parse_config.c` | the fold of `viva.config_set` into `viva.config` |
| `src/viva_parse_verdict.c`, `survey.c`, `window.c` | status, envelope, token and window rules |
| `src/viva_parse_read.c`, `rows.c` | the JSON reader and the row walk |
| `src/viva_parse_sales.c`, `wallets.c`, `payees.c` | the rows of each operation |
| `src/viva_parse_text.c`, `ids.c` | status letters and IBANs; money, times, texts and ids are read by the helper `systems/outside/viva/viva_text` |
| `src/viva_parse_glue.c`, `glue.h` | declarations, thunks and emits in the evborders templates |
| `tests/viva_parse_bench.c`, `bench_records.c`, `bench_doc.c` | the evtest kit bench (plain and with the outcall queue), its record log and invented fixtures |
| `tests/*_test.c` | one suite per behaviour family |
| `tests/viva_parse_fuzz*.c` | the fuzz: a plain C model of transaction pages (whole walks, moved offsets, lifted slice counts, a second answer) and of the walk folds, with a `viva.config_set` of fuzz bytes and up to 12 extreme stored records folded before a final answer, tick, slice or refusal, and continuations shaped from their call with one field spoiled, starts and lifted slice counts |
