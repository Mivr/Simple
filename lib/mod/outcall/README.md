# outcall

`outcall.queue` is the generic pure module through which every subsystem calls an outside service (the point-of-sale
back office, the bank, the invoice service, the key server). One instance per subsystem that lists the `outcall`
and `clock` library catalogs. It queues calls, lets one be in flight per service, sends each call with a start-by
time and a deadline, repeats only what never left the host, and gives every asker exactly one final answer.
`plan/wave5/host.md` sections 3.8, 6.5 to 6.7 and decisions D14, D18, D23, D37 are the contract; the records are those
of the merged catalog `lib/mod/outcall/catalog`.

| Part | Content |
|---|---|
| module name | `outcall.queue`; descriptor `outcall_module` |
| handles | `outcall.want`, `outcall.result`, `clock.tick` (all through slots), `rt.started` |
| emits | `outcall.done` (at most 1 per want or result, 16 per tick or start), `outcall.go` (at most 8 per tick) |
| folds | `outcall.want`, `outcall.go`, `outcall.result`, `clock.tick`, `rt.started` into `outcall.calls` |
| slots | 0 `outcall.want`, 1 `outcall.go`, 2 `outcall.result`, 3 `outcall.done`, 4 `clock.tick` |
| state | `outcall_state`: one `outcall_calls` of 1,688 bytes (`outcall.h`) |
| scratch | none |

The module is pure: no writable data, no I/O, no call into another module, no allocation, no recursion.

## The life of a call

The asker (a service's sync module) emits `outcall.want {call, service, operation, budget_ms, attempts_max, arg}`.
The service's codec module turns `outcall.go` into `outcall.request` and the driver's `outcall.answered` into
`outcall.result {go_seq, outcome, exchanged, ...}`.

| State | Event | Condition | Emits | Next state |
|---|---|---|---|---|
| none | `outcall.want` | service 1 to 8 and fewer than 16 calls held | nothing | queued |
| none | `outcall.want` | service 0 or above 8, or 16 calls held | `outcall.done {LIMITED, attempts 0}` | none |
| queued | `clock.tick` of known time `now` | it is the oldest queued call of its service, no call of the service is in flight, the service's back-off is over, `now` at most `INT64_MAX` − 20 s | `outcall.go {start_by_us = now + 5 s, deadline_us = start_by_us + budget, attempt}` | in flight (`go_seq` = the go's `seq`, `lost_at` = `deadline_us` + 15 s) |
| queued | `rt.started` | | nothing | queued (ruling W2) |
| in flight | `outcall.result` with its `go_seq` | a failure (outcome 1 to 8) with `exchanged` 0 and attempts left | nothing | queued again |
| in flight | `outcall.result` with its `go_seq` | anything else | `outcall.done` with the result's outcome | none |
| in flight | `clock.tick` of known time `now` | `now >= lost_at` | `outcall.done {LOST}` | none |
| in flight | `rt.started` | | `outcall.done {UNKNOWN}` | none |
| none | `outcall.result` | no call in flight has that `go_seq` | nothing (counted in `strays`) | none |

`outcall.go` is emitted only in `clock.tick` steps: a want is sent at the first tick after it, within a second.
Every due time is computed from the time of a tick or of the step that emitted the go (a tick), and compared only
in `clock.tick` steps; a tick of unknown time (`INT64_MIN`) changes nothing; `missed` is never read, since every
deadline is a time and a late tick is judged by its own time.

## Outcomes for the asker

| Outcome | When | May the outside effect have happened? |
|---|---|---|
| `OK` 0 and `REFUSED` 1 to `NOT_CONFIGURED` 8 | the codec's reading of the answer, passed unchanged with its `http_status` (0 when above 599), `retry_after_s` (capped at 3,600), `commands` and `done_arg` | yes when `exchanged` was 1, no when 0 |
| `LIMITED` 7 with `attempts` 0 | the want could not be queued (service outside the table, queue full) | no: nothing was sent |
| `BAD_ANSWER` 4 | the codec could not read the answer, or the driver refused one that echoed a secret (ruling AB4): only the status, and what the codec put in `done_arg`, reach the asker | yes |
| `UNKNOWN` 9 | in flight at a restart; a request the driver got again after a restart (`AGAIN`); any outcome above 10 (ruling T3) | yes |
| `LOST` 10 | no result by `lost_at` | yes |

`attempts` in `outcall.done` is the number of gos sent for the want.

## What is repeated and what never

- A result with outcome 1 to 8 and `exchanged` 0 (nothing left the host) is queued again while the want has
  attempts left (`attempts_max`, 0 read as 1 and above 8 as 8). Club operations ask for 1.
- `OK`, `UNKNOWN`, `LOST`, an outcome above 10 and any result with `exchanged` other than 0 are never repeated.
- A call that ended `UNKNOWN` or `LOST` is gone from the queue: no `outcall.go`, so no `outcall.request`, is ever
  emitted for it again, whatever arrives later. A late result for it changes nothing.
- `Retry-After`: every result for a call in flight with `retry_after_s` above 0, whatever its outcome, holds its service for `min(retry_after_s, 3600)` seconds,
  counted from the first tick of known time after the result; a later hold never shortens an earlier one, and a
  hold survives a restart.

## Deadlines in ticks (one tick a second)

| Wait | Deadline |
|---|---|
| a want until its go | the next tick of known time, unless its service is busy or held |
| a go until its result | `lost_at = deadline_us + 15 s`: 5 s of start-by, the budget (0 is 10 s, above 15 s is 15 s) and 15 s, so 30 to 35 ticks after the go |

A stored go whose `deadline_us` would put `lost_at` later than 35 s after the go's own time is held to 35 s after
it; a go folded with unknown time takes its `lost_at` from the first tick of known time (at most 35 s after that).

## A restart

`rt.started` ends every call in flight with `outcall.done {UNKNOWN}`, keeps every queued want (they go at the next
tick with the new `starts`), keeps every back-off, and stores the new `starts`, which every later go carries.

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
to 8 never indexes the table, time sums saturate at `INT64_MAX`, a tick at `INT64_MIN` is unknown, attempts and
counts saturate, `retry_after_s` is capped before it is multiplied, and every emitted record is inside its ranges
(status above 599 becomes 0, an outcome above 10 becomes `UNKNOWN`, budgets above 15,000 become 15,000).

## Files

| File | Content |
|---|---|
| `outcall.h` | the state types, the capacities, the descriptor |
| `src/outcall_on.c` | the handlers |
| `src/outcall_fold.c` | the folds of `outcall.calls` |
| `src/outcall_rules.c`, `.h` | the decisions handlers and folds share |
| `src/outcall_glue.c`, `.h` | the glue of `runtime.md` 5.2 |
| `tests/outcall_bench.*`, `tests/outcall_codec.*` | the kit bench: the queue with a test codec in one subsystem, a ledger of every want, go and done |
| `tests/outcall_model.*` | the model in standard C the fuzz target compares with |
| `tests/outcall_test.c` | sending, times, budgets, one call per service, order |
| `tests/outcall_reply_test.c` | rules T3 and T4, `BAD_ANSWER`, outcomes passed on |
| `tests/outcall_wait_test.c` | the waits of ruling V1, restarts, `missed`, never sent again |
| `tests/outcall_repeat_test.c` | repeats and `Retry-After` |
| `tests/outcall_queue_test.c` | capacities and services, one done per want |
| `tests/outcall_stored_test.c` | ruling T1: extreme stored records before the delivery |
| `tests/outcall_range_test.c` | every range of every record at its edge and one past |
| `tests/outcall_fuzz.c` | stored records of every kind with extreme values, then wants, ticks, answers, results, restarts and repeated replies against the model |
