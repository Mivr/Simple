# outcall

`outcall.queue` is the generic pure module through which every subsystem calls an outside service (the point-of-sale
back office, the bank, the invoice service, the key server). One instance per subsystem that lists the `outcall`
and `clock` library catalogs. It queues calls, lets one be in flight per service, sends each call with a start-by
time and a deadline, repeats only what never left the host, and gives every asker exactly one final answer.
`plan/wave5/host.md` sections 3.8, 6.5 to 6.7, decisions D14, D18, D23, D37 and rulings AE1, AE2 are the contract; the records are those
of the merged catalog `lib/mod/outcall/catalog`.

| Part | Content |
|---|---|
| module name | `outcall.queue`; descriptor `outcall_module` |
| handles | `outcall.want`, `outcall.result`, `clock.tick` (all through slots), `rt.started` |
| emits | `outcall.done` (at most 1 per want or result, 16 per tick or start), `outcall.go` (at most 8 per tick), `clock.wake` (at most 1 per step) |
| folds | `outcall.want`, `outcall.go`, `outcall.result`, `outcall.done`, `clock.tick`, `rt.started`, `clock.wake` into `outcall.calls`; `io.blob_stored` into `outcall.blobs` |
| slots | 0 `outcall.want`, 1 `outcall.go`, 2 `outcall.result`, 3 `outcall.done`, 4 `clock.tick`, 5 `io.blob_stored` (fold only), 6 `clock.wake` |
| state | `outcall_state` of 1,656 bytes: `outcall_calls` of 1,624 bytes (`outcall.h`, the block of `host.md` 3.8) and `outcall_blobs` of 32 bytes |
| scratch | 1,664 bytes: a copy of `outcall.calls` the handler folds its own records into, to post the wake |

The module is pure: no writable data, no I/O, no call into another module, no allocation, no recursion.

## The life of a call

The asker (a service's sync module) emits `outcall.want {call, service, operation, budget_ms, attempts_max, arg}`.
The service's codec module turns `outcall.go` into `outcall.request` and the driver's `outcall.answered` into
`outcall.result {go_seq, outcome, exchanged, ...}`.

A call changes only in the folds of the queue's own records (ruling AE1): the fold of `outcall.want` queues it, the
fold of `outcall.go` opens its flight, the fold of `outcall.done` closes it. The folds of inputs only mark: the fold
of `outcall.result` sets `repeat` and keeps `retry_after_s` in `hold_s`, the fold of `clock.tick` counts seconds
down, the fold of `rt.started` takes `starts`. Handlers run on the state before their record is folded.

| State | Record | Condition | The handler emits | The fold that moves the call |
|---|---|---|---|---|
| none | `outcall.want` | service 1 to 8 and fewer than 16 calls held | nothing | the want's: queued |
| none | `outcall.want` | service 0 or above 8, or 16 calls held | `outcall.done {LIMITED, attempts 0}` | none (the want's fold counts `refused`) |
| queued, or in flight with `repeat` | `clock.tick` of known time `now` | the oldest such call of its service, no other call of the service in flight, the service's hold and the call's `hold_s` end at this tick | `outcall.go {start_by_us = now + 5 s, deadline_us = start_by_us + budget, attempt}` (stamps saturate) | the go's: in flight, `go_seq` = the go's `seq`, `attempts` + 1, `repeat` 0, `lost_left_s` = 5 + the budget in whole seconds rounded up + 15 (at most 35), `fresh` |
| queued, or in flight with `repeat` | `rt.started` | | nothing | stays (ruling W2: nothing of it left the host) |
| in flight | `outcall.result` with its `go_seq` | a failure (outcome 1 to 8) with `exchanged` 0 and attempts left | nothing | the result's: `repeat` 1, `hold_s` = `min(retry_after_s, 3600)`, `fresh` |
| in flight | `outcall.result` with its `go_seq` | anything else | `outcall.done` with the result's outcome | the done's: closed; the service holds `max(hold, min(retry_after_s, 3600))`, `fresh` when raised |
| in flight | `clock.tick` | this tick brings `lost_left_s` to 0 | `outcall.done {LOST}` | the done's: closed |
| in flight | `rt.started` | | `outcall.done {UNKNOWN}` | the done's: closed |
| none | `outcall.result` | no call in flight with that `go_seq` | nothing | the result's: `strays` + 1 |

"In flight" without more is in flight with `repeat` 0. The fold of `outcall.done` closes the oldest call in flight
with the done's `call`, `service`, `operation` and `attempts` (a `LIMITED` done has `attempts` 0 and closes nothing).
`outcall.go` is emitted only in `clock.tick` steps: a want is sent at the first tick of known time after it.

## The blobs the system stored (ruling AV1)

When the HTTPS driver stores an answer as a blob (over 65,400 bytes, or when the request asks), the blob driver pushes
`io.blob_stored` (source 1) to the system that asked, and a system without that input stops its host. So every system
that binds `outcall.request` to the HTTPS driver declares `io.blob_stored` as an input, and this module subscribes to it:
the fold into the selector `outcall.blobs` (`outcall_blobs`) counts by outcome (0 stored to 4 expired, index
`by_outcome`) the records with source 1 and `system` equal to the `system` the instance was started with (its own
system number, set in the instance's `initial` state; 0 counts nothing). Another system, another source and an outcome
above 4 change nothing; each count stops at `UINT32_MAX`. The fold emits nothing and touches nothing of `outcall.calls`:
the answer itself is complete in `outcall.answered`. The state of `outcall.calls` and its layout are as before.

## What a refused step leaves

A refused step stores and folds its input; its outputs are dropped (`runtime.md` 9.4). Since only the queue's own
records move a call, a call is afterwards exactly as before the step, plus what its input's fold marks:

| Refused step | What is left | How it ends |
|---|---|---|
| a result (or answer) whose done was dropped | the call in flight, `repeat` 0 | `LOST` when `lost_left_s` reaches 0, or the done of the same result if it comes again |
| a result to repeat | the call marked `repeat` with its `hold_s` | it goes again at a tick, as without the refusal |
| a tick whose go was dropped | the call queued, the tick's seconds counted | it goes at a later tick |
| a tick whose `LOST` was dropped | the call in flight with `lost_left_s` 0 | `LOST` at the next tick |
| `rt.started` whose `UNKNOWN` was dropped | the calls in flight, `starts` taken | `LOST` each at its count |

So every want still gets exactly one `outcall.done` and no go follows a done.

## Outcomes for the asker

| Outcome | When | May the outside effect have happened? |
|---|---|---|
| `OK` 0 and `REFUSED` 1 to `NOT_CONFIGURED` 8 | the codec's reading of the answer, passed unchanged with its `http_status` (0 when above 599), `retry_after_s` (capped at 3,600), `commands` and `done_arg` | yes when `exchanged` was 1, no when 0 |
| `LIMITED` 7 with `attempts` 0 | the want could not be queued (service outside the table, queue full) | no: nothing was sent |
| `BAD_ANSWER` 4 | the codec could not read the answer, or the driver refused one that echoed a secret (ruling AB4): only the status, and what the codec put in `done_arg`, reach the asker | yes |
| `UNKNOWN` 9 | in flight at a restart; a request the driver got again after a restart (`AGAIN`); any outcome above 10 (ruling T3) | yes |
| `LOST` 10 | no result when `lost_left_s` reaches 0 | yes |

`attempts` in `outcall.done` is the number of gos sent for the want.

## What is repeated and what never

- A result with outcome 1 to 8 and `exchanged` 0 (nothing left the host) marks the call `repeat` while the want has
  attempts left (`attempts_max`, 0 read as 1 and above 8 as 8); the call goes again at a tick. Club operations ask
  for 1.
- `OK`, `UNKNOWN`, `LOST`, an outcome above 10 and any result with `exchanged` other than 0 are never repeated.
- A call that ended `UNKNOWN` or `LOST` is gone from the queue: no `outcall.go`, so no `outcall.request`, is ever
  emitted for it again, whatever arrives later. A late result for it changes nothing.
- `Retry-After`: a done with `retry_after_s` above 0 holds its service for `min(retry_after_s, 3600)` seconds; a
  result to repeat holds its own call (the oldest of its service, so the service) for `hold_s`. A later hold never
  shortens an earlier one, and a start clears every hold (ruling AX5: a restart fetches at once).

## Deadlines in seconds (ruling AE2, D18)

Every deadline and hold is a count of seconds left: `lost_left_s` of a call in flight, `hold_s` of a call to repeat,
`hold_left_s` of a service. The fold of every `clock.tick`, of known time or not, lowers each by `1 + missed`,
stopping at 0. The handler judges "this tick brings it to 0" with the same function (`outcall_left_after`). A count set
outside a tick step, or by the go's fold after the tick's own fold, is `fresh`: the next tick clears the mark and
lowers nothing, so a deadline ends at most one second late. No decision compares wall-clock stamps: a clock set back
or forward neither delays nor hurries anything, and a long stall (a large `missed`) ends every count that is not
fresh at the first tick after it. The stamps `start_by_us` and `deadline_us` stay in the go for people and the driver.

| Wait | Seconds | Ends at |
|---|---|---|
| a want until its go | | the next tick of known time, unless its service is busy or held |
| a go until its result | `lost_left_s`: 5 of start-by, the budget (0 is 10 s, above 15 s is 15 s) rounded up, 15 more; 21 to 35 | the tick that brings it to 0: 31 ticks after the go for the default budget |
| a service after `Retry-After` | `hold_left_s`, at most 3,600 | from the tick after the done |
| a repeat after its `Retry-After` | `hold_s`, at most 3,600 | from the tick after the result |

## The wake (P751)

Each step posts `clock.wake` by the rules of `perf-ticks.md` (M3, M7, M9): a tick posts the need counted from its
`at_s`, a start posts the need from 0, and a want or a result posts 1 only when the need exists and the pending
`wake_s` is 0 or later. The need (`outcall_need`) is the least wait: a call in flight waits for `lost_left_s`; a service
that is not flying and has a call to send waits for its hold and that call's repeat hold; a fresh count, or a count
below 1, gives 1. A call that is ready waits 1 at known time and 60 (a data time) otherwise, because only a tick of
known time sends a go. The handler computes the need on its scratch copy after folding the input and every go and done
it emitted. The folds of the tick and of `rt.started` set `wake_s` to 0, and the fold of `clock.wake` keeps the least.

## A restart

`rt.started` ends every call in flight with `outcall.done {UNKNOWN}` (the done's fold closes it), keeps every queued
want and every call marked to repeat (they go at a tick with the new `starts`), and its fold clears every service hold (`hold_left_s` 0, ruling AX5) and
stores the new `starts`, which every later go carries.

## Capacities

| Constant | Value | Past it |
|---|---|---|
| `OUTCALL_QUEUE_SLOTS` | 16 wants held, queued or in flight | `outcall.done {LIMITED}` at once |
| `OUTCALL_QUEUE_SERVICES` | services 1 to 8 | `outcall.done {LIMITED}` at once |

## What a subsystem that uses the module must do itself

- Number its own calls and match each `outcall.done` to its want by `call` (and `service`); the queue answers each
  want exactly once, a repeated call number included.
- Handle `UNKNOWN` and `LOST` with its operation class's rule (`port.md` 4.7, ruling V1): the effect may have
  happened, and the queue never repeats it. Only the owning subsystem decides whether asking again is safe (a read,
  a write keyed so that a repeat converges) or whether it must first ask the service what happened.
- Handle `LIMITED` (the queue is full or the service unknown) as a refusal that sent nothing.
- Keep its own pacing (exponential back-off, schedules); the queue applies only `Retry-After`.

## Values from stored records (ruling T1)

Every value from an event or from state is checked before use: the call count is capped at 16, a service outside 1
to 8 never indexes the table, the go's stamps saturate at `INT64_MAX`, `1 + missed` is summed in 64 bits, counts
stop at 0, attempts and counters saturate, `retry_after_s` is capped at 3,600, and every emitted record is inside
its ranges (status above 599 becomes 0, an outcome above 10 becomes `UNKNOWN`, budgets above 15,000 become 15,000).

## Files

| File | Content |
|---|---|
| `outcall.h` | the state types, the capacities, the descriptor |
| `src/outcall_on.c` | the handlers |
| `src/outcall_fold.c` | the folds of `outcall.calls` |
| `src/outcall_rules.c`, `.h` | the decisions handlers and folds share |
| `src/outcall_glue.c`, `.h` | the glue of `runtime.md` 5.2 |
| `src/outcall_need.c` | the need: the least wait over calls and services |
| `src/outcall_wake.c` | the probe, the scratch copy, and the handlers that post the wake |
| `tests/outcall_bench.*`, `tests/outcall_codec.*` | the kit bench: the queue with a test codec and a test instance that refuses a go or a done on a flag, in one subsystem; a ledger of every want, go and done |
| `tests/outcall_model.*`, `tests/outcall_model_need.c` | the model in standard C the fuzz target compares with, and its own need and wake |
| `tests/outcall_wake_test.c` | the wake of a want, a go, an unknown time, a hold and a start |
| `tests/outcall_test.c` | sending, times, budgets, one call per service, order |
| `tests/outcall_reply_test.c` | rules T3 and T4, `BAD_ANSWER`, outcomes passed on |
| `tests/outcall_wait_test.c` | the waits of ruling V1, restarts, `missed`, never sent again |
| `tests/outcall_repeat_test.c` | repeats and `Retry-After` |
| `tests/outcall_queue_test.c` | capacities and services, one done per want |
| `tests/outcall_stored_test.c` | ruling T1: extreme stored records before the delivery |
| `tests/outcall_range_test.c` | every range of every record at its edge and one past |
| `tests/outcall_refused_test.c` | refused result, tick and start steps (ruling AE1, `runtime.md` 4.8 item 11) |
| `tests/outcall_blobs_test.c` | the blob counts: by outcome, other system or source, saturation, extreme stored values (ruling AV1) |
| `tests/outcall_count_test.c` | deadlines in seconds: wall clock set back and forward, a long stall, `fresh` (ruling AE2) |
| `tests/outcall_fuzz.c` | stored records of every kind (blob answers included) with extreme values, blob counts preset at the limit, then wants, ticks with stamps that jump both ways, answers, results, restarts and repeated replies, some steps refused, against the model; then ticks until every want has its one done |
