# outside.icash sync

The sync module of the `icash` subsystem of Outside (T672a; `plan/wave5/port.md` 4.1 shape F, 4.7 and the T672a row;
rulings T1, T3, T4, D14, D39, D40, BG). It is the old `icashsync` (pick, react, ended, group hub) as one pure module: it
chooses the next call on each `clock.tick`, emits `icash.started` with its `outcall.want`, ends the call on its
`outcall.done` with `icash.ended` (and the result of a write as `pos.change_done`, `pos.change_refused`,
`pos.category_done` or `pos.category_refused`), turns an `icash.listed` page into `icash.queued`, and answers a routed
refusal of its own write result with `icash.unsure`. Everything else happens in the folds of its own records.

| Part | Content |
|---|---|
| module | `icash.sync`; descriptor `icash_sync_module`; C prefix `icash_sync` |
| selector | `icash.sync` (`icash_sync_sync`, 4,536 bytes), the one member of `icash_sync_state`; scratch 4,608 (a copy of the selector, P748) |
| handlers | `clock.tick` → `icash.started` + `outcall.want`, or `icash.ended` (give-up); `outcall.done` → result (at most one) + `icash.ended`; `icash.listed` → `icash.queued`; `rt.step_refused` → `icash.unsure`; each of these and `rt.started`, `icash.pull_again`, the slot `sync.run_wanted` and six foreign facts → at most one `clock.wake` (P748) |
| folds | `icash.started`, `icash.ended`, `icash.queued`, `icash.unsure`, `icash.refusal_text`, `icash.pull_again`, `clock.tick`, `clock.wake`, `rt.started`, the slot `sync.run_wanted`, and `pos.change_done`, `pos.change_refused`, `pos.category_done`, `pos.category_refused` (the book, D40) |
| reads | `icash.sync`, `outside.money`, `outside.venue` |
| slot | `sync.run_wanted` (fold only; the binding is T676b's) |

## A call's life (shape F)

A tick of known time (`time_us` at least one second) with no open call, no retry or config count left, picks one call
and emits `icash.started` and `outcall.want` (service 1, one attempt, 15 s for a listing, 10 s otherwise). The fold of
`icash.started` opens the call and sets the give-up count to 60; a started for an open call, for the last call's number
or of an unknown operation changes nothing. The call number goes up by one and wraps to 1.

`outcall.done` answers the open call only when its service, call and operation match; any other done changes nothing
(T4). Its outcome above `LOST` (10) is handled as `UNKNOWN` (T3: `an_outcome_this_module_does_not_know_is_handled_as_unknown`).
The result of a write is emitted before `icash.ended`; the fold of `icash.ended` closes the call and does the rest.
`rt.started` keeps the open call and the book and clears the rest (D14); the call then ends either by its done
(`UNKNOWN` from the host for a call in flight at a restart, or `LOST`) or by the give-up of 60 s, which a tick emits as
`icash.ended` with note `GIVEN_UP` and outcome `TIMEOUT`.

| Outcome (4.7) | Reads (`ITEMS`, `COMPLETED`, `DELETED`, `OPEN`, `GROUPS`) | `RECEIPT` | `ADD` | `UPDATE`, `GROUP_UPDATE` | `GROUP_ADD` |
|---|---|---|---|---|---|
| `OK` | advance the listing | detail kept | `pos.change_done` | `pos.change_done` / `pos.category_done` | `pos.category_done` |
| `REFUSED` with a refusal answer | retry | head attempt | `pos.change_refused` with the reason of `icash.refusal_text` | `..._refused` | `pos.category_refused` |
| `TIMEOUT`, `UNREACHABLE`, `BAD_ANSWER`, `TOO_LARGE`, `UNKNOWN`, `LOST`, give-up | retry, doubling 60 to 900 | retry; unreadable answers count a head attempt (3) | retry and `pull_before_push`: list items before any push | retry | retry and `groups_before_push` |
| `LIMITED` | retry 10 doubling to 900, or `Retry-After` up to 3,600 | detail pause (`Retry-After`, else the window or 600) | same as reads | same | same |
| `NOT_CONFIGURED`, a build refusal | config count 900 | same | same (a stale push is noted `STALE`) | same | same |

`icash.pull_again` (the parse module's "again") asks the listing once more: `ITEMS` and `GROUPS` the pull, `COMPLETED`
the pass, `DELETED` and `OPEN` their side passes, and `RECEIPT` puts the receipt back in the queue.

## The book (D40)

The fold of the module's own `pos.change_done`, `pos.change_refused`, `pos.category_done` or `pos.category_refused`
records its head seq, change and operation in a ring of 8 (`the_book_remembers_the_seq_of_its_own_pos_change_done`). A
routed `rt.step_refused` from this system whose `origin_seq` is an open book entry of a write makes the module emit
`icash.unsure`; its fold closes the entry and fails the operation as `UNKNOWN`: an `ADD` sets `pull_before_push`, an
`UPDATE` retries (`a_refusal_routed_back_is_answered`, both cases).

## Times in the state (4.7, D39)

Every old `*_utc` field is a count of seconds or a data time. Counts are `left_s[9]`: a fold sets one and marks it
fresh, the next tick does not lower a fresh count, and each later tick lowers it by `1 + missed`. So a deadline is at
most one second late and never early, and a period set outside a tick starts at the next tick (the scenes' gaps are the
old ones plus one second).

| Count | Old field | Set by | Value |
|---|---|---|---|
| `CALL` | `started_utc` + `ICASH_GIVE_UP_S` | `icash.started` | 60 (the give-up) |
| `RETRY` | `retry_at_utc` | `icash.ended` failure | 60 doubling to 900; limited 10 doubling to 900 or `Retry-After` ≤ 3,600 |
| `CONFIG` | `config_retry_utc` | `NOT_CONFIGURED` or a build refusal | 900 |
| `PAUSE` | detail pause | limited `RECEIPT` | `Retry-After`, else the detail window left or 600 |
| `PULL` | `pull_started_utc`, `ICASH_CATALOG_S` | end of a pull | 600 |
| `PASS_RUNNING` | `pass_started_utc`, `ICASH_RECEIPTS_RUNNING_S` | end of a pass | 120 |
| `PASS_IDLE` | `pass_started_utc`, `ICASH_RECEIPTS_IDLE_S` | end of a pass | 900 |
| `DELETED` | `deleted_started_utc`, `ICASH_SIDE_PASS_S` | end of the deleted pass | 600 |
| `OPEN` | `open_started_utc`, `ICASH_SIDE_PASS_S` | end of the open pass | 600 |

| Data time | Meaning |
|---|---|
| `pass_from_utc`, `mark_utc`, `newest_utc` | the receipts window, with `ICASH_OVERLAP_S`, `ICASH_COMPLETE_LAG_S`, `ICASH_ACTIVE_S` |
| `deleted_from_utc` | the deleted window, `ICASH_DELETED_WINDOW_S` |
| `detail_window_utc` | the detail window, `ICASH_DETAIL_WINDOW_S` |
| `pass_listed_utc` | the reference time of the pass, from the tick step that chose it |
| `last_ok_utc`, `last_failure_utc` | head times of the last `icash.ended` of each kind; not stamped when the time is unknown |
| `icash_arg.now_utc` | the pull's reference time, data sent (with the event lead and tail of the venue calendar) |

Calls start only in ticks of known time, a tick starts at most one call, and no started time is held, so the old clock-back
guard of the call (`ICASH_CLOCK_BACK_S`) is gone.

## Choices

- `icash.listed` carries flags and `prev_id`; a malformed listing is dropped with no output.
- `icash.counts` and `sync_requested` are replaced by the slot `sync.run_wanted`: it asks every listing again and
  clears the config count and, unless limited, the retry count and streak.
- The reason of a refusal is `icash.refusal_text` of the open call (ruling BG); without one the reason is empty.
- `pulled` replaces `pull_done_utc`; `retry_set` and `config_set` say whether those counts are running.
- A `RECEIPT` that comes back with "again" is queued again.
- `LOGGED_IN` and `SESSION_LOST` count as relogins (more than 3 fail as `UNAUTHORIZED`), but not a `SESSION_LOST` with the
  done flag `LOGIN_ASKED`: that is the request module asking for a login it has not made yet, and a failed login never
  counted in the old module (F1 of T677a). A relogin loop counts once per lost session here, twice in the old module.

## Old cases with no counterpart

| Old case | Why |
|---|---|
| `counts_are_copied`, `counts_are_sent_only_when_they_change`, `the_counts_include_category_changes` | the status module reads `outside.money` |
| `rejections_are_counted_and_saturate` | a malformed record is not folded (the kit refuses it) |
| `a_listing_of_another_version_is_ignored` | records have no version |
| `an_expired_session_logs_in_again_and_repeats_the_call` | login is the request module's |
| `an_add_that_timed_out_but_landed_is_bound_by_the_pull_first` | binding is the parse module's and Money's; `pull_before_push` is tested here |
| `a_replay_of_the_log_rebuilds...` | `refold_gives_the_same_state` |
| `the_types_are...`, `the_reactor...`, `a_tick_fans_out...`, `the_adapter_names...` | hub layout; `selector_sizes_and_offsets_are_pinned` and the declaration tests |
| `three_hundred_receipts_are_read_once_each_under_every_limit` | parse and listing modules |
| `a_cold_start_still_fills_products...`, `a_second_pull_changes_nothing...` | group hub; parse module |

## The wake (P748, `perf-ticks.md` K)

`icash_sync_need(sync, money, venue, time)` is the need of the tick's choice (`icash_sync_pick`): none without
`icash.sync`; 1 while a count is fresh; while a call is open the give-up count (`left_s[CALL]`, at least 1); 60 seconds
for an unknown time; else, when there is work, the larger of the gate (`left_s[RETRY]`, and `left_s[CONFIG]` while not
configured) and the work, at least 1; none without work. The work is 0 while a listing is open or a write waits in
`outside.money` (a category or a push the pick would take), else the least of the detail queue (`left_s[PAUSE]`, and
the end of the detail window, a data time, once the budget of 900 is spent), the pull, the receipts pass and the
deleted and open passes (each 0 when wanted, else its count). The pass waits `left_s[PASS_RUNNING]` while the venue
runs, else the lesser of `left_s[PASS_IDLE]` and the larger of `left_s[PASS_RUNNING]` and the time until the next
published event of the next hour comes within `ICASH_SYNC_EVENT_LEAD_S` (a data time). The probe is
`icash_sync_clock_probe` on `icash.sync`, `wake_s`.

- A tick posts the need of the state after its own fold, its `icash.started` or its give-up `icash.ended`.
- `outcall.done`, `icash.listed`, the refusal, `rt.started` and `icash.pull_again` post the need of the state after
  their records, only below the pending wake (M9).
- The slot `sync.run_wanted` (BK4) and the facts that can make work due sooner (ruling BM1: `pos.group_set`,
  `pos.change_set`, `pos.category_set`, `pos.category_change_set`, `pos.category_applied`, `calendar.event_set`) have
  a handler whose only emit is a wake of 1. The facts that only take work away (applied, failed, named, gone and
  dropped changes and groups, items, sales, `calendar.event_removed`) are not handled: a pending wake can then be
  early, never late.

## Files

| File | Content |
|---|---|
| `icash_sync.h` | constants, the state, the module, the selectors |
| `src/icash_sync_glue.c`, `.h` | declarations, thunks, emits |
| `src/icash_sync_pick.c`, `_push.c`, `_tick.c` | the choice of the next call; the tick handler |
| `src/icash_sync_done.c`, `_listed.c`, `_refused.c` | the other handlers |
| `src/icash_sync_fold_call.c`, `_fold_marks.c` | the folds |
| `src/icash_sync_succeed.c`, `_fail.c` | the ended fold by outcome |
| `src/icash_sync_count.c`, `_queue.c`, `_part.h` | counts, queue and fetched ring, book |
| `src/icash_sync_need.c`, `_wake.c`, `_lift.c` | the need, the wakes after each step, the wake-only handlers |
| `tests/icash_sync_bench*.c`, `.h` | the kit bench, records, Money and venue fixtures, the scene host |
| `tests/icash_sync_*_test.c` | 16 test files, 197 tests |
| `tests/icash_sync_fuzz*.c`, `.h` | `icash_sync_fuzz`: a raw state, up to 12 stored records with extreme fields (some tied to the state's call, operation, book or change) through every fold row, then one tick, done, listing or routed refusal to its handler, each fold and the outputs checked against independent models |

The fuzz calls the handlers through a small host of its own (the view's three reads over an empty or a seeded world, an
`ev_out` that holds the handler to its emit table and checks each output's layout and values), because a kit step sums
the 770 KB of `outside.money` and `outside.venue` twice and would take the run past ten minutes; the kit path is the
directed tests'.
