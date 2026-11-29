# d1sync: the state machine of the website adapter

The sync module of the `d1` adapter. It decides the next call to the website's hosted database: reservation pulls
into `resv` (changed rows every minute, the whole table by id every hour, then the ids gone outside), event and
series pulls into `cal` every ten minutes, and the writes of the reservation changes waiting in `resv`, one at a
time, oldest first. `root` runs the exchange through `d1wire` (`d1wire_build`, `d1wire_parse`) and answers with
`CLUB_NET_DONE`. Pure: no allocation, no statics that change, no recursion, no I/O, no clock. The contract is
`plan/wave2/d1.md` sections 3, 7 and 8; `plan/wave2.md` section 11 wins where they differ.

## Nothing is stored

The four types are `EV_EPHEMERAL` signals (ruling 26) that only this module's fold consumes. The hub folds them and
hands them to the root, which ignores them; none is appended to the log and `hub_replay` never sees one. A zeroed
slice is a fresh start: nothing in flight, the cursor at the start, every pull due, nothing configured. The cursor
is rebuilt by the first reservation pull, which reads the table from its start and counts as the hourly reconcile;
a waiting change is always read (`CHECK`) before it is written (`PUSH`), so a write repeated after a lost answer or
a restart finds its own row and is not sent again.

| id | name | payload | emitted by |
|---|---|---|---|
| 0x0980 | `d1.started` | `d1_started_t` | both reactors, before each `CLUB_NET_WANTED` |
| 0x0981 | `d1.ended` | `club_net_done_t`, `now_utc` 0 replaced by the slice's | `d1sync_done_react` |
| 0x0982 | `d1.counts` | `d1_counts_t` (`waiting`, `failed` of `resv_counts`) | `d1sync_tick_react` |
| 0x0983 | `d1.wake` | `d1_wake_t` | `d1sync_tick_react` on `CLUB_SYNC_NOW` for adapter 2 |

## Reactors

Both read the sync slice, the calendar and the two `resv` slices, rank `CLUB_RANK_SYNC`, `max_emit` 3; every event
copies `corr` and `mono_ms` of its input.

| input | emits |
|---|---|
| `CLUB_TICK` | `d1.counts` when `resv_counts` differs from the slice; then the next call at the tick's time, if any |
| `CLUB_SYNC_NOW` for adapter 2 | `d1.wake` only; the next tick calls |
| `CLUB_NET_DONE` of adapter 2, the call and op in flight | `d1.ended`; then the next call decided on the state the answer leaves, so pages chain without a tick |

A call is `d1.started {call = last + 1, 0 skipped, op, now, arg}` then `CLUB_NET_WANTED {call, op, adapter 2,
deadline 10 s, 15 s for PUSH, arg}`.

## The next call

None when the time is 0, not configured, a call is in flight for less than 120 s (an older one is lost and its late
answer ignored), before the back-off, or when the bucket is empty (`tat_utc - now > 114`: 20 calls at once, then
one per 6 s). Otherwise the first that applies:

1. Once a pull answered (`configured`): the ready change with the smallest id (`resv_next_change`). Another change
   than the slice's starts fresh (`CHECK`, rounds 0). When its time has come: `CHECK` or `PUSH` by phase.
2. The first pull in progress in priority order (`RESV_CHANGED`, `EVENTS`, `SERIES`, `RESV_ALL`, `RESV_MISSING`):
   its next page. The missing-id range is recomputed with `resv_record_ids` (at most 128 ids after `after`).
3. The first pull that is due, page 0: changes from the cursor minus 120 s (0 below 1); events and series with
   `GAPS_OK`, plus `EMPTY_OK` when the calendar holds no event with a core / no series; all reservations with
   `GAPS_OK`; missing ids from the lowest. A missing-id check with no mirror id makes no call.

## The fold

`d1.started` takes the call, advances the bucket and starts the page (page 0 clears `pages` and `skipped`) or the
push. `d1.ended` of the call and op in flight applies the answer:

| answer | effect |
|---|---|
| OK | streak 0; a pull sets `last_ok_utc` and `configured`; then the verdict |
| refused with status 0, or not configured | a pull: not configured, outcome `CLUB_NET_NOT_CONFIGURED`; a check or write: the change is not ready any more, the push is cleared |
| unauthorized | failure; wait max(900 s, `retry_after_s`) |
| limited | failure; wait max(360 s, the failure wait) |
| anything else | failure: streak + 1, wait max(60 s doubling to 900 s, `retry_after_s` up to 3,600 s); a pull is abandoned (retried from page 0), a write goes back to `CHECK` |

Verdicts: a full page continues (events 16, series 4, reservations 128, missing 32 pages at most), a short one
completes the stream (due again after its period); `EMPTY_REFUSED` completes with a bad-answer note; no verdict is a
failure. Changed rows move the cursor forward only. A completed reservation reconcile makes the missing check due;
a change pull that started from the table start completes the reconcile too. `CHECK` applied or failed clears the
push, not applied writes now (round 0) or after 60 s doubling (later rounds); `PUSH` applied or failed clears it,
unsure checks again at once with one more round. `d1.counts` copies; `d1.wake` makes everything due and clears the
back-off and the configuration wait. Every signal but `d1.started` applied twice gives the bytes of once.

## Readings of the contract

- **The 512-byte stack frame.** The reactors cannot copy the 512-byte slice. They decide on `d1_step_t` (the run
  fields, the cursor, the one stream the answer touches and two side effects) that the fold applies the same way.
- **A whole-table change pull** is marked by `going` 2 (1 is a pull in progress), so its completion can complete the
  reconcile.
- **`d1.started` of a check or write** also sets the phase from the op and `push.next_utc` to the start time.
- **A check answered "not applied" keeps the streak.** The table of 8.1 resets it on every OK answer, which would
  retry a failing write every 60 s forever; keeping it gives the growing wait of 8.6 (60, 120, 240 ... 900 s).
- **A due stream already marked in progress restarts at page 0** when step 2 could not continue it (a missing-id
  range that came up empty).
- **The push argument** is built here from `resv_outbound_t` (`d1_change_arg`) with `d1wire_notes_hash`, field for
  field as `d1wire_change_arg` is specified, so this module works before `d1wire` is implemented.
- `skipped_records` of the status is the sum of `skipped_last`, cut to 65,535.

## Layout

`src/d1sync_module.c` (types, module, adapter), `src/d1sync.c` (fold, status), `src/d1sync_step.c` (the working
copy, periods, waits), `src/d1sync_end.c` (outcomes), `src/d1sync_verdict.c` (verdicts), `src/d1sync_next.c` (the
next call), `src/d1sync_react.c` (reactors).

## Tests

A hub with `cal_module`, `resv_module` and `d1sync_module` and a fake website that issues the commands
`d1wire_parse` would (`tests/d1fx.c`, `tests/d1site.c`, `tests/d1serve.c`); unit helpers that call the reactors
and the fold on a slice of their own (`tests/d1unit.c`). `d1sync_layout_test`, `d1sync_fold_test`,
`d1sync_end_test` (8.1), `d1sync_verdict_test` (8.2), `d1sync_next_test` (8.3), `d1sync_react_test` (reactors,
status), `d1sync_table_test` (every state against every input of 8.5); scenarios `d1sync_start_test` (cold start,
steady state), `d1sync_push_test` (checks, writes, retries, two changes, restart), `d1sync_trouble_test` (a row
deleted outside, rate limits, unauthorized, not configured, a sync-now storm, a day under the API limit). Every
scenario checks that no fact of this module reaches the fact callback and that no tick or answer yields more than
3 of its events.
