# outside.d1 parse module

`d1.parse` reads the answers of the D1 connector (the reservations database of the booking site) and turns them into the
mirror inputs of `calendar` and `reservations` and the `outcall.result` of the call. It is a pure module of the `d1`
subsystem of Outside (system 3): it holds no secret, sends nothing and computes no request; the request and the manage
token are `d1_request`'s templates (D47). The old `d1sync` and `d1wire` parsing cases are kept as named tests.

## Contract

| Input | Handler | Emits |
|---|---|---|
| `outcall.answered` of the booked `outcall.go` | `on_answered` | puts, then `outcall.result`, or `d1.parse_next` when a walk pauses |
| `clock.tick` while a walk is open | `on_tick` | the next slice: puts, then `parse_next` or `result` |
| `ev.step_refused` of a put of this module | `on_step_refused` | `d1.pull_again` with the window of the refused range |

| Selector | Folds | Content |
|---|---|---|
| `d1.walk` | `outcall.go`, `answered`, `result`, `done`, `parse_next`, `pull_again`, `ev.started`, the 11 puts | the booked call, the open walk and two put ranges |
| `d1.brands` | none (constant, from the instance `initial`, D49) | up to 8 brands: outside id, brand number, name, page address |

Puts: `calendar.put_event`, `put_name`, `put_slug`, `put_brand`, `put_event_series`, `put_series`, `drop_event_gap`,
`drop_series_gap`, `reservations.put`, `put_cancelled`, `drop`. The scratch is the walker (`d1_parse_scratch`, 20 KiB).

The driver outcome of `answered` maps as: 0 read the body; 1, 2 `UNREACHABLE`; 3 `TIMEOUT`; 4, 8 `TOO_LARGE`; 5
`BAD_ANSWER`; 6 `NOT_CONFIGURED`; 7 `LIMITED`; 9 and above `UNKNOWN`. HTTP 401 and 403 are `UNAUTHORIZED`, 429
`LIMITED`, other 5xx `UNREACHABLE`, other non-200 `REFUSED`; a push reads the error body of a 4xx or 5xx to judge it.
`LOST` comes from the queue as `outcall.done`, never from this module; the done fold closes the call.

## Walk

A list answer is read in slices of 63 rows (`D1_PARSE_SLICE_ROWS`), at most 13 slices (819 rows). The first slice
runs on `answered`; when rows remain, the module emits `parse_next` with the element offset, the rows read, the blob
hash, the window and the call, and its fold opens the walk. Each `clock.tick` re-parses the blob from the start with
the rows before `first_row` muted, checks that the resume offset is the start of that element, and reads the next 63.
A walk needs the body in a blob: an inline answer that needs a second slice, a walk past 13 slices, a moved offset or a
missing blob ends `BAD_ANSWER`. `done` of `parse_next` is zero; the result's `retry_after_s` comes from the book.

Defect, not solved here: the evstep blob rule gives `ev_view_blob` only a hash named in the handled event, and
`clock.tick` names none, so in the engine and the evtest kit every slice after the first reads nothing and the walk
ends `BAD_ANSWER` (pinned by `a_tick_names_no_blob_so_a_later_slice_reads_nothing`). Walks are tested on a direct
harness that lets the tick reach the blob. D25 or the blob rule must change before pages over 63 rows can be read.

## Refusals

Each put's `seq` extends the current range (operation and window of the book); a new `go` moves it to `ended`. A
routed refusal of this system whose `origin_seq` falls in a held, unanswered range of a list read (operations 1..5)
emits `pull_again`, and its fold marks the range so it is pulled once. `CHECK` and `PUSH` ranges pull nothing: the
sync module handles their unsure results.

## Choices where the design is silent

- `resv_valid` lives here (T671a). A FAILED reason travels in `d1_done_change.reserved_tail`.
- `commands` of the result is the number of puts issued; `phase` of `parse_next` is 0.
- An invalid window or an operation outside 1..7 ends `BAD_ANSWER`. Stored values are capped when folded: retry to
  3,600 s, status to 599.
- Only two ranges (current and ended) are kept for refusals.
- Old shared tests that changed: the 200-row series page now walks a blob over 4 slices (inline it is `BAD_ANSWER`);
  text parts, e-mail normalising, the manage token text and key text belong to `d1_request`; the NULL argument cases are
  gone (no pointer is public); a reservation's texts are one put tail.

## Files

| File | Content |
|---|---|
| `d1_parse.h` | constants, brands, state and the module |
| `src/d1_parse_on.c`, `run.c` | handlers, slices, results and continuations |
| `src/d1_parse_fold.c` | folds of `d1.walk` |
| `src/d1_parse_setup.c`, `walk.c`, `rows.c`, `fields.c`, `resv.c`, `finish.c`, `error.c`, `issue.c`, `emit.c` | the JSON walk, rows, records and verdicts |
| `src/d1_parse_text.c`, `time.c` | text and local time rules |
| `src/d1_parse_glue.c`, `glue.h` | declarations, thunks and emits in the evborders templates |
| `tests/d1_parse_bench.c` | the evtest kit bench; `d1_parse_direct.c` the direct harness for walks; `d1_parse_fx.c` invented fixtures |
| `tests/*_test.c` | one suite per behaviour family |
| `tests/d1_parse_model.c`, `fuzz.c`, `fuzz_raw.c` | the fuzz: a plain C model of a series page, raw bodies and extreme stored folds |
