# outside.d1 parse module

`d1.parse` reads the answers of the D1 connector (the reservations database of the booking site) and turns them into the
mirror inputs of `calendar` and `reservations` and the `outcall.result` of the call. It is a pure module of the `d1`
subsystem of Outside (system 3): it holds no secret, sends nothing and computes no request; the request and the manage
token are `d1_request`'s templates (D47). The old `d1sync` and `d1wire` parsing cases are kept as named tests.

## Contract

| Input | Handler | Emits |
|---|---|---|
| `outcall.answered` of a call in the go table | `on_answered` | puts, then `outcall.result`, or `d1.parse_next` when a walk pauses; `clock.wake` |
| `clock.tick` while a walk is open | `on_tick` | `d1.parse_slice` for the open walk (ruling BH1); `clock.wake` when no slice |
| `d1.parse_slice` of the open walk | `on_parse_slice` | the next slice: puts, then `parse_next` or `result`; `clock.wake` |
| `ev.step_refused` of a put of this module | `on_step_refused` | `d1.pull_again` with the window of the refused range; `clock.wake` |

| Selector | Folds | Content |
|---|---|---|
| `d1.walk` | `outcall.go`, `answered`, `result`, `done`, `d1.parse_next`, `d1.parse_slice`, `d1.pull_again`, `ev.started`, `clock.tick`, `clock.wake` | the go table, the call being read, the open walk, two put ranges, the wake and the tick's second (672 bytes) |
| `d1.brands` | `d1.brands_set` (T679a: replaces every brand, count cut to the records held and to 8) | up to 8 brands: outside id, brand number, name, page address |

Puts: `calendar.put_event`, `put_name`, `put_slug`, `put_brand`, `put_event_series`, `put_series`, `drop_event_gap`,
`drop_series_gap`, `reservations.put`, `put_cancelled`, `drop`. The scratch (`d1_parse_scratch`, 20 KiB) holds the room:
the walker and a copy of the walk (14,584 bytes).

Go table (ruling BH2): the fold of `outcall.go` keeps the last four calls of operations 1..7 (`go_seq`, call,
operation, window; the oldest is replaced). An `outcall.answered` is claimed only when its `go_seq` is in the table,
not yet answered and no walk is open; any other answer, and a go of another operation, is left alone (so an unknown
operation is no longer a `BAD_ANSWER`, it is not claimed). A new go ends an open walk.

The driver outcome of `answered` maps as: 0 read the body; 1, 2 `UNREACHABLE`; 3 `TIMEOUT`; 4, 8 `TOO_LARGE`; 5
`BAD_ANSWER`; 6 `NOT_CONFIGURED`; 7 `LIMITED`; 9 and above `UNKNOWN`. HTTP 401 and 403 are `UNAUTHORIZED`, 429
`LIMITED`, other 5xx `UNREACHABLE`, other non-200 `REFUSED`; a push reads the error body of a 4xx or 5xx to judge it.
`LOST` comes from the queue as `outcall.done`, never from this module; the done fold closes the call.

## Walk

A list answer is read in slices of 63 rows (`D1_PARSE_SLICE_ROWS`), at most 13 slices (819 rows). The first slice
runs on `answered`; when rows remain, the module emits `parse_next` with the element offset, the rows read, the blob
hash, the window and the call, and its fold opens the walk. Each `clock.tick` emits one `d1.parse_slice`, and its
handler (the payload names the hash, so the engine opens the window) re-parses the blob from the start with the rows
before `first_row` muted, checks that the resume offset is the start of that element, and reads the next 63. A slice
that does not match the open walk is ignored; a refused slice step leaves the walk where it was and the next tick
emits it again. A walk needs the body in a blob: an inline answer that needs a second slice, a walk past 13 slices, a
moved offset or a missing blob ends `BAD_ANSWER`. `done` of `parse_next` is zero; the result's `retry_after_s` comes
from the go table.

## The wake (P747, perf-ticks K)

The need is 1 while a walk is open and none otherwise; it reads no data time, as the walk goes on one slice a tick.
`d1_parse_clock_probe` names `d1.walk` and its `wake_s`. Each handler copies the walk into the room, folds its input and
every record it emits on the copy at the emit site, then posts the need of the copy: an answer and a refusal post
through `clockwake_after_step` (nothing behind a pending wake as short), a tick posts its need from its `at_s` unless
it emitted a slice, and the slice handler, which runs in the tick's step after the tick's fold, posts the tick's wake
from `tick_at_s`, so a tick step posts one wake. `ev.started` ends any open walk (the fold clears the walk), so the
need after a start is none and the module keeps no `ev.started` handler: perf-ticks' `started_posts_1_while_walking`
reads `a_restart_ends_the_walk_and_posts_nothing` here.

The wakes would have taken the package over the 2,000 code lines of evborders, so the pure text readers (ISO times,
row keys, arrival times, UUIDs, the notes hash and cutting on a character boundary) moved to the helper
`systems/outside/d1/d1_text` (ruling BU1, as `viva_text`) with their named tests; the slug rules stay here.

## Refusals

The puts of a step are the records between its input (`answered` or `parse_slice`) and the step's closing
`parse_next` or `result`, so the folds of those three mark the range instead of a fold per put. The range of a call
(operation and window from the go table) runs from its first put to its last; a new claimed answer or go moves it to
`ended`. A routed refusal of this system whose `origin_seq` falls in a held, unanswered range of a list read
(operations 1..5) emits `pull_again`, and its fold marks the range so it is pulled once. `CHECK` and `PUSH` ranges pull
nothing: the sync module handles their unsure results. Between the slices of a walk a range also covers records of
other modules (ticks and anything else numbered then); a refusal of one of those that is routed here pulls again.

## Choices where the design is silent

- `resv_valid` lives here (T671a). A FAILED reason travels in `d1_done_change.reserved_tail`.
- `commands` of the result is the number of puts issued; `phase` of `parse_next` is 0.
- An invalid window ends `BAD_ANSWER`. Stored values are capped when folded: retry to 3,600 s, status to 599.
- Only two ranges (current and ended) are kept for refusals, and four calls in the go table.
- Old shared tests that changed: the 200-row series page now walks a blob over 4 slices (inline it is `BAD_ANSWER`);
  text parts, e-mail normalising, the manage token text and key text belong to `d1_request`; the NULL argument cases are
  gone (no pointer is public); a reservation's texts are one put tail.

## Files

| File | Content |
|---|---|
| `d1_parse.h` | constants, brands, state and the module |
| `src/d1_parse_on.c`, `run.c` | the decisions of the handlers, slices, results and continuations |
| `src/d1_parse_wake.c` | the need, the probe, the room and the handlers that post the wake |
| `src/d1_parse_fold.c` | folds of `d1.walk`, the clock's included |
| `src/d1_parse_brands.c` | the fold of `d1.brands_set` into `d1.brands` |
| `src/d1_parse_setup.c`, `walk.c`, `rows.c`, `fields.c`, `resv.c`, `finish.c`, `error.c`, `issue.c`, `emit.c` | the JSON walk, rows, records and verdicts |
| `src/d1_parse_text.c` | slug rules (the other text readers are `d1_text`) |
| `src/d1_parse_glue.c`, `glue.h` | declarations, thunks and emits in the evborders templates |
| `tests/d1_parse_bench.c` | the evtest kit bench; `d1_parse_direct.c` a direct harness with the blob rule and the slice cascade; `d1_parse_fx.c` invented fixtures |
| `tests/*_test.c` | one suite per behaviour family; `d1_parse_wake_test.c` the wakes |
| `tests/d1_parse_model.c`, `fuzz.c`, `fuzz_raw.c` | the fuzz: a plain C model of a series page (whole walks, skipped ahead, moved offsets, a second answer), reservation rows with broken columns, raw bodies and extreme stored folds, a `d1.brands_set` with a count past its records among them; the direct harness judges the wake after every step |
