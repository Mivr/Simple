# outside.d1 sync

The sync module of the `d1` subsystem of Outside (T673a; `plan/wave5/port.md` 4.1 shape F, 4.7 and the T673a row;
rulings T1, T3/T4, AE1, AE2). It decides which call to the website's database goes out next, keeps the reading
streams, the write of the waiting reservation change and their waits, and forwards a settled write to Venue. It
builds no request and parses no answer: `d1_request` builds, `d1_parse` reads the rows and puts them to Venue
(T673c). It follows the sibling `icash_sync` (T672a).

| Part | Content |
|---|---|
| module | `d1.sync`; descriptor `d1_sync_module`; C prefix `d1_sync` |
| selector | `d1.sync` (`d1_sync_sync`, 600 bytes, `wake_s` last), the one member of `d1_sync_state`; a scratch of 640 bytes (`d1_sync_after`: the state after the step's own records, for the wake) |
| handlers | `clock.tick` → `d1.started` + `outcall.want`, or `d1.ended` (give-up); `outcall.done` → `resv.apply` or `resv.fail` (at most one) + `d1.ended`; `rt.step_refused` → `d1.unsure`; each of them, `rt.started`, `d1.pull_again`, the slot `sync.run_wanted` and Outside's `reservations.requested`, `applied`, `failed`, `change_forgotten`, `set` → `d1.clock_wake` (see "The wake") |
| folds | `d1.started`, `d1.ended`, `d1.unsure`, `d1.pull_again`, `clock.tick`, `rt.started`, the slot `sync.run_wanted`, and Outside's `reservations.apply`, `reservations.fail` (the book, D40); own `d1.clock_wake` for `wake_s` |
| reads | `d1.sync`, `outside.venue` |
| slot | `sync.run_wanted` (fold only; the binding is T676b's) |
| public | `d1_sync_pick`, `d1_sync_left_after`, `d1_sync_change_arg`, `d1_sync_wait_s`, `d1_sync_need`, `d1_sync_need_view`, `d1_sync_clock_probe` |

## A call's life (shape F)

A tick of known time (at least one second), with no open call, the retry count over, not marked not configured and
the call-cost hold at most 114 s after this tick, picks one call (`d1_sync_pick`). The waiting change comes first
once a pull has answered (`configured`): a change other than the one in hand starts with `CHECK` and round 0; the
change in hand goes when its `PUSH` count is over, as `PUSH` in the push phase, else `CHECK`. Then the pulls: a
stream in progress, in the order `RESV_CHANGED`, `EVENTS`, `SERIES`, `RESV_ALL`, `RESV_MISSING`; then a due stream in
the same order. `RESV_CHANGED` reads from two minutes before the cursor; `RESV_MISSING` names up to 128 mirror ids
of `outside.venue`; an empty calendar lets an empty listing sweep (`D1_PAGE_EMPTY_OK`).

The tick emits `d1.started` and `outcall.want` (service 1, one attempt, 10 s; a `PUSH` 15 s). The fold of
`d1.started` opens the call, sets the give-up count (120) and adds 6 s to the hold. `outcall.done` of the open call
(same call, operation and service) becomes `d1.ended`, after `resv.apply` (verdict `APPLIED`) or `resv.fail`
(verdict `FAILED`, the reason from the answer's tail) of a `CHECK` or `PUSH` answered `OK`. A call with no answer is
ended by the first tick after its give-up count, as `d1.ended` `TIMEOUT`. The next call goes out at the next tick,
never in the step of an answer.

| Outcome | Pulls | `CHECK` | `PUSH` |
|---|---|---|---|
| `OK` | rows: next page or the pull completes (period count); an empty listing refused completes; no verdict is a failure | `APPLIED`/`FAILED`: settled; `NOT_APPLIED`: push phase, now or after the wait of its rounds | `APPLIED`/`FAILED`: settled; `UNSURE`: `CHECK` at once with one more round |
| `REFUSED` with no HTTP status (a build refusal), `NOT_CONFIGURED` | not configured: no call until `sync.run_wanted` or a restart | the change is dropped, no back-off | same |
| `UNAUTHORIZED` | retry 900, or `Retry-After` up to 3,600 | same | same, then `CHECK` |
| `LIMITED` | retry at least 360, or the back-off, or `Retry-After` up to 3,600 | same | same, then `CHECK` |
| other, `UNKNOWN`, `LOST`, an outcome past `LOST`, give-up | retry 60 doubling to 900 (or `Retry-After` up to 3,600); the pull starts again | same | same, then `CHECK` (never written again before a check) |

`rt.started` keeps the open call, the book and the call number and clears the rest (D14): the call then ends by its
done (`UNKNOWN` from the host for a call in flight, the real outcome for a want still queued) or by the give-up.
After a restart the module pulls the whole table again before it writes, and the waiting change starts with `CHECK`.

## The book (D40)

The fold of the own `reservations.apply` or `reservations.fail` of the open `CHECK` or `PUSH` of the same change
books its seq, change, operation and rounds in a ring of eight. A `rt.step_refused` routed back with the seq of an
open entry and this system's number emits `d1.unsure`; its fold closes the entry and puts the change back to
`CHECK` with one more round, at once. A second refusal, a refusal never forwarded or from another system answers
nothing.

## Times in the state (4.7, D39, AE2)

Every wait is a count of seconds (`left_s`) with a fresh bit: a count set by a fold is not lowered by the next tick,
and each later tick lowers it by `1 + missed`. A deadline is at most one second late and never early; a period
starts at the next tick, so the scenes' gaps are the old ones plus one second.

| Count | Old field | Set by | Value |
|---|---|---|---|
| `CALL` | `since_utc` with `D1_STALE_S` | `d1.started` | 120 (the give-up) |
| `RETRY` | `backoff_utc` | `d1.ended` failure | 60 doubling to 900; unauthorized 900; limited 360; `Retry-After` up to 3,600 |
| `HOLD` | `tat_utc` | `d1.started` | 6 a call; a call needs at most 114 left (20 at once, then one each 6 s) |
| `PUSH` | `push.next_utc` | `d1.ended` of a `CHECK` | 0 for round 0, else the back-off of its rounds |
| `DUE` + stream | `stream.due_utc` | completion of a pull; `sync.run_wanted` and `d1.pull_again` set 0 | 60, 600, 600, 3,600, 3,600 |

| Old field | Now |
|---|---|
| `cursor.k_ms`, `cursor.id` | `cursor_ms`, `cursor_id`: a data time (the website's change time), moved forward only by rows, back by `d1.pull_again`; read with `D1_SYNC_OVERLAP_MS` |
| `d1_started_t.now_utc`, `run.now_utc` | removed (row 937 of 4.7's table): no decision needs the time but "known" |
| `stream.done_utc`, `last_ok_utc`, `last_failure_utc` | removed: the status comes from `d1.ended` in `outside_status` |

## Choices

- `since_utc` is the start of the call in flight (`d1sync.c` sets it from `started.now_utc`, `d1sync_next.c` compares
  it with `D1_STALE_S`), not the mark sent with `RESV_CHANGED` as 4.7's table says: it is the `CALL` count here.
- A stale call is ended as `d1.ended` `TIMEOUT` (a failure with back-off); the old code started a new call over it.
- A not-configured mark waits for `sync.run_wanted` or a restart, as the old code; 4.7 names no config count for d1.
- The hold is not marked fresh, so 20 calls then one every 6 s holds to the second.
- `d1.unsure` follows the d1 catalog: `CHECK`, one more round, no back-off.
- `d1.pull_again` ends the stream in progress and makes it due; for `RESV_CHANGED` the cursor moves back to the
  window's start (never below 0) with no id.
- A stored record may be anything (T1): unknown operations, calls and changes are ignored; every sum saturates;
  `book_next` is taken modulo the ring; a stored `outcall.done` above the HTTP or `Retry-After` limits is cut.

## Old cases with no counterpart

| Old case | Why |
|---|---|
| `counts_are_copied_and_twice_is_once`, `status_reports_every_field`, `status_of_a_fresh_start_says_never` | the status module reads `d1.ended` and `outside.venue` |
| `a_cold_start_chains_every_pull_in_one_instant`, `three_event_pages_chain_without_a_tick` | one call per tick (`a_cold_start_pulls_every_stream_one_call_per_tick`) |
| `a_done_is_ended_with_the_last_signal_time`, `a_late_answer_with_time_zero_uses_the_last_signal_time` | records carry no time; the head has it |
| `the_four_types_are_signals`, `the_adapter_names_the_website`, `a_hub_with_calendar_and_reservations_opens`, `the_signals_reach_the_hub_output_as_signals`, `reactors_ignore_null_and_foreign_inputs` | hub layout; `selector_sizes_and_offsets_are_pinned` and the module tests |
| `five_unsure_writes_fail_the_change`, `a_reservation_deleted_outside_is_noticed_by_the_reconcile` | the round limit and the deletion are `d1_parse`'s and Venue's; the forward of `FAILED` and the reconcile calls are tested here |
| d1wire cases other than `change_arg` | `d1_request` and `d1_parse` (T673c) |

## The wake (P746, `perf-ticks.md` K)

`d1_sync_need(sync, venue, time)` is the need of rules M2 to M9, the same choice as the tick (`d1_sync_pick`): none
without `d1.sync` or `outside.venue`; 1 while a count is fresh (the next tick only clears it); while a call is open
the give-up count (`left_s[CALL]`, at least 1); 60 seconds for an unknown time; none when not configured; else, when
there is work, the larger of the gate (`left_s[RETRY]`, and `left_s[HOLD]` above the burst limit) and the work, at
least 1, where the work is the least of a push (the waiting change: `left_s[PUSH]` if it is the change in hand, else
0), a stream that is going (0; `RESV_MISSING` only when the mirror has ids after it) and a due stream's count
(`RESV_MISSING` only when the mirror has ids); none without work. The need scans `outside_venue_record_at` for those
ids (a call to `outside_venue_record_ids` from every handler would be new `indirect-cycle-possible` debt). No wait is
a data time: every count runs by ticks.
The probe is `d1_sync_clock_probe` on `d1.sync`, `wake_s`.

- A tick posts the need of the state after its own fold, its `d1.started` or its give-up `d1.ended`.
- `outcall.done`, the refusal (`d1.unsure`), `rt.started` and `d1.pull_again` post the need of the state after their
  records, only below the pending wake (M9).
- The slot `sync.run_wanted` (BK4) and the Venue facts that change what the need reads in `outside.venue` (ruling
  BM1: `reservations.requested`, `applied`, `failed`, `change_forgotten` move the waiting change; `reservations.set`
  adds ids) have a handler whose only emit is a wake of 1, and nothing behind a pending wake of 1.
  `reservations.removed` and the calendar facts are not handled: they cannot make work due sooner.

## Files

| File | Content |
|---|---|
| `d1_sync.h` | constants, the state, the module, the public functions |
| `src/d1_sync_glue.c`, `.h` | declarations, thunks, emits |
| `src/d1_sync_pick.c`, `_push.c`, `_tick.c` | the choice of the next call; the tick handler |
| `src/d1_sync_need.c`, `_wake.c`, `_lift.c` | the need, the probe, the scratch and the handlers that post wakes; the wake-only handlers |
| `src/d1_sync_done.c`, `_refused.c` | the other handlers; the book |
| `src/d1_sync_fold_call.c`, `_fold_marks.c` | the folds |
| `src/d1_sync_end.c`, `_verdict.c`, `_count.c` | the ended fold by outcome and verdict; counts and tables |
| `tests/d1_sync_bench*.c` | the kit bench, records, Venue facts, the scene and its fake website |
| `tests/d1_sync_*_test.c` | directed tests and scenes; `d1_sync_wake_test.c` the wake (P746's names, an outbound change, `rt.started`, unknown time, the probe); the kit judges every step's wake against `d1_sync_need`, with `sync.run_wanted` and the five reservation facts as cross kinds |
| `tests/d1_sync_fuzz*.c` | the fuzz target, its direct host, the model of the folds and outputs, the ties |
