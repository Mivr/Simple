# icashsync: the state machine of the POS adapter

The sync module of the `icash` adapter. It decides the next call to the venue's point-of-sale system (the POS):
catalog pulls into `pos` (`catalog`), pushes of the changes waiting there, and the receipt passes and receipt
details that feed `money` (`sales`). `root` runs the exchange through `icashwire` (`icash_build`, `icash_parse`)
and answers with `CLUB_NET_DONE`. Pure: no allocation, no statics that change, no recursion, no I/O, no clock.
The contract is `plan/wave2/icash.md` section 9; `plan/wave2.md` section 11 wins where they differ.

## Nothing is stored

Every type of this module is `EV_EPHEMERAL` (ruling 26). The bookkeeping travels as six signals that only the
module's own fold consumes; the hub folds them and hands them to the root, which ignores them. The module appends
no fact, so `hub_replay` never sees it, and a zeroed slice is a fresh start: nothing in flight, nothing pulled,
every pass due at once. What survives a restart is durable elsewhere: the catalog, the receipts and the "taken up
to" mark of `sales`, and the POS itself.

| id | name | kind | payload | consumed by |
|---|---|---|---|---|
| 0x0800 | `icash.listed` | command | `icash_listed_t` | `icash_react` |
| 0x0880 | `icash.started` | signal | `icash_started_t` | `icash_fold` |
| 0x0881 | `icash.ended` | signal | `icash_ended_t` | `icash_fold` |
| 0x0882 | `icash.queued` | signal | `icash_queued_t` | `icash_fold` |
| 0x0883 | `icash.counts` | signal | `icash_counts_t` | `icash_fold` |
| 0x0884 | `icash.sync_requested` | signal | `icash_sync_requested_t` | `icash_fold` |
| 0x0885 | `icash.rejected` | signal | `icash_rejected_t` | `icash_fold` |

`icashsync_module`: fold `icash_fold` on `ICASH_SLICE` (4,368 bytes); reactor `icash_react`, rank
`CLUB_RANK_SYNC`, in {`CLUB_TICK`, `CLUB_SYNC_NOW`, `CLUB_NET_DONE`, `icash.listed`}, reads {sync, `CLUB_SLICE_POS`,
`SALES_SLICE`, `CLUB_SLICE_CALENDAR`}, emits the six signals and `CLUB_NET_WANTED`, `max_emit` 3. No reactor consumes
what it emits, so a tick fans out to at most 3 events. `icash_adapter` names it `pos`.

## The reactor

| input | when | emits |
|---|---|---|
| `CLUB_TICK` | `now <= 0` | nothing |
| | `pos_change_counts` differs from the slice | `icash.counts` first |
| | a call in flight for 60 s | `icash.ended` {note `GIVEN_UP`, outcome `TIMEOUT`} |
| | idle and `icash_pick` gives a call | `icash.started`, then `CLUB_NET_WANTED` (15 s for list ops, else 10 s) |
| `CLUB_SYNC_NOW` | this adapter, and a wanted flag is 0, a back-off that is not a rate limit, or a configuration wait | `icash.sync_requested` |
| `CLUB_NET_DONE` | this adapter, a call in flight, same call number | `icash.ended`: a copy with `adapter` replaced by `note` |
| `icash.listed` | malformed | `icash.rejected` {0x0800, `BAD_COMMAND`} |
| | completed rows | `icash.queued` of the ids that need a fetch |
| | open rows, sorted | `icash.queued` of the open receipts in `sales` that left the open list |

A tick with nothing to do emits nothing. Notes of `icash.ended`: `STALE` for a build refusal (outcome `REFUSED`,
HTTP 0, zero done bytes) of a push whose change is gone, not waiting, at another rev or of the other kind;
`NOT_CONFIGURED` for any other build refusal and for outcome `CLUB_NET_NOT_CONFIGURED`; else `NONE`.

## The next call (`icash_pick`)

Nothing starts while a call is in flight, in a wall second not later than the last start (unless the clock went
back by more than 5 s), before `retry_at_utc`, or while not configured before `config_retry_utc`. Then the first row
that applies:

| # | when | call |
|---|---|---|
| 1 | a pull is running | the next items page |
| 2 | a change is waiting | first page of a pull before the first pull or after an add of unknown outcome; else ADD (not on the POS) or UPDATE |
| 3 | a completed pass is running, and the queue has room for a page or no detail is due | its next page |
| 4, 5 | a deleted or open pass is running (and row 3 is not waiting) | its next page |
| 6 | receipts queued, no detail pause, and fewer than 900 details in the window or the window is an hour old | the queue head |
| 7 | a pull is wanted or 600 s old | first items page |
| 8 | a pass is wanted or its period is over: 120 s on a running night, else 900 s | completed from the sales mark minus 1,800 s (0 when none), with the slice mark when the queue is empty |
| 9 | wanted or 600 s old | deleted receipts of the last day |
| 10 | wanted or 600 s old | open receipts |

A night runs while a known calendar event (core set, published or completed) is between an hour before its start
and an hour after its end, or while a receipt completed in the last 1,800 s. Sorting turned off by the POS makes
every first page carry `SORT_OFF` and `UNSORTED`.

## The fold

`icash.started` takes the call; a first page starts its pull or pass (a pull also clears `skipped`, ruling 30); a
detail call opens or counts the hour window. `icash.ended` ends the call (another call number, or none in flight:
ignored) at `now_utc`, or the start time when 0:

| case | effect |
|---|---|
| note `NOT_CONFIGURED` | `not_configured`, retry in 900 s, failure time, outcome `NOT_CONFIGURED` |
| note `STALE` | nothing more |
| login or lost session | `relogins` + 1; the fourth in a row is an `UNAUTHORIZED` failure |
| sort refused | sort off, pull restarts unsorted |
| change refused | failure time, outcome `REFUSED`, a pull wanted, no back-off |
| outcome OK | `last_ok_utc`, streaks 0, `skipped` += done; the op moves its cursor, ends its pass (a completed pass without overflow sets the mark 120 s before its start), removes a fetched receipt into the ring, or wants a pull after a push |
| other | failure |

A failure records time and outcome. A rate limit waits `retry_after_s` (at most 3,600 s) or 10 s doubling to 900 s;
for a detail it pauses details instead (until `retry_after_s`, or the end of the window but at least 600 s) and
waits 10 s. Any other failure waits 60 s doubling to 900 s. An add that may have landed (timeout, unreachable, bad
or too large answer, given up) wants a full pull before the next push. A detail refused or unreadable three times is
dropped as skipped. Cursors are kept, so the same page is asked again.

`icash.queued` appends ids not yet queued while there is room; an overflow of a completed pass blocks its mark.
`icash.counts` copies the counts, `icash.sync_requested` wants every pass and clears the waits (a rate limit
stays), `icash.rejected` counts. Every signal but `rejected` applied twice gives the bytes of once.

## Selectors

`icash_status` (last success, last failure and its outcome, counts, in flight, skipped cut to 65,535),
`icash_running`, `icash_pick`, `icash_needs_fetch` (not queued; for a completed row: not complete in `sales` and not
fetched as complete or skipped; for a receipt that left the open list: not fetched with a status other than open),
`icash_queue_head`, `icash_queue_len`, `icash_skipped`. NULL gives false or 0.

## Limits

Queue 512 receipt ids (FIFO), fetched ring 256, at most 16 ids per listing chunk, a pull of 8 pages, a completed
pass of 20, a side pass of 10. The open complement scans the lowest 64 open receipts of `sales` per chunk.

## Readings of the contract

- `last_outcome` keeps the outcome of the last failure after a success, so `get_sync_status` can say why the last
  failure happened (platform departure 7); icash.md 9.3 says it is set to 0.
- A pull cut at 8 pages counts as done for the pull-before-push rule, so pushes cannot stall behind a long menu.
- A first page with the mark is also sent when the first page of a running pass is asked again after a failure.
- A completed pass waits for details while the queue has less room than a page (100 ids) and a detail is due
  (icash.md 9.2 puts row 3 before row 6). The first pass of a cold start lists every receipt since
  `ICASH_RECEIPTS_FROM`; with more than 512 of them (four busy nights are enough) the queue overflowed, the
  pass set no mark, and the nights before the start stayed not final for two more periods (about 30 minutes when
  idle). Paging only into room keeps that pass whole, so its mark is sent by the next pass. With the detail budget
  spent the pages go on as before and an overflow still withholds the mark.
- Receipts that stay open on the POS never hold the mark back: the mark covers the completion window that was
  listed and fetched; an open receipt is kept apart by `sales` and counts on the night it completes in.
- The complement of the open pass scans 64 open receipts, not 256: a 256-entry list does not fit the 512-byte stack
  frame the build allows.

## Layout

`src/icashsync_module.c` (wiring, adapter), `src/icashsync_react.c` (reactor, emits), `src/icashsync_listed.c`
(listings), `src/icashsync_pick.c`, `src/icashsync_fold.c`, `src/icashsync_ended.c` (end of a call, back-off),
`src/icashsync_select.c`, `src/icashsync_queue.c`.

## Tests

Unit tests over the fold and reactor with slices built by the real folds of `catalog`, `sales` and `cal`
(`tests/syncfx.c`): `icashsync_fold_test`, `icashsync_backoff_test`, `icashsync_react_test`, `icashsync_table_test`
(every state against every input), `icashsync_pick_test`, `icashsync_select_test`. Scenario tests through `hub`
with `cal_module`, `catalog_module`, `sales_module` and `icashsync_module` and a fake exchange that issues the
commands `icash_parse` would (`tests/synchub.c`, `tests/syncpos.c`): `icashsync_layout_test`,
`icashsync_start_test`, `icashsync_push_test`, `icashsync_trouble_test`, `icashsync_night_test`. Every scenario
checks that no fact of this module reaches the fact callback and that no tick yields more than 3 of its events.
