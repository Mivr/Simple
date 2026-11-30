# icashsync: the state machine of the POS adapter

The sync module of the `icash` adapter. It decides the next call to the venue's point-of-sale system (the POS):
catalog pulls into `pos` (`catalog`): the POS's group list (the menu categories), then its item pages; pushes of
the category and product changes waiting there; and the receipt passes and receipt details that feed `money`
(`sales`). `root` runs the exchange through `icashwire` (`icash_build`, `icash_parse`)
and answers with `CLUB_NET_DONE`. Pure: no allocation, no statics that change, no recursion, no I/O, no clock.
The contract is `plan/wave2/icash.md` section 9 and, for categories, `plan/wave2/categories.md` section 11.2;
`plan/wave2.md` section 11 wins where they differ.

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
| | idle and `icash_pick` gives a call | `icash.started`, then `CLUB_NET_WANTED` (15 s for list ops and the group list, else 10 s) |
| `CLUB_SYNC_NOW` | this adapter, and a wanted flag is 0, a back-off that is not a rate limit, or a configuration wait | `icash.sync_requested` |
| `CLUB_NET_DONE` | this adapter, a call in flight, same call number | `icash.ended`: a copy with `adapter` replaced by `note` |
| `icash.listed` | malformed | `icash.rejected` {0x0800, `BAD_COMMAND`} |
| | completed rows | `icash.queued` of the ids that need a fetch |
| | open rows, sorted | `icash.queued` of the open receipts in `sales` that left the open list |

A tick with nothing to do emits nothing. The counts are the sums of `pos_change_counts` and
`pos_category_change_counts`, so `get_sync_status` counts category changes too. Notes of `icash.ended`: `STALE` for
a build refusal (outcome `REFUSED`, HTTP 0, zero done bytes) of a push whose change has moved on: for a product
change gone, not waiting, at another rev, of the other kind, or waiting for a category still to be added; for a
category change gone (`pos_category_push` false), not waiting, at another rev, not pushable, of the other kind, or
for another group; `NOT_CONFIGURED` for any other build refusal and for outcome `CLUB_NET_NOT_CONFIGURED`; else
`NONE`.

## The next call (`icash_pick`)

Nothing starts while a call is in flight, in a wall second not later than the last start (unless the clock went
back by more than 5 s), before `retry_at_utc`, or while not configured before `config_retry_utc`. Then the first row
that applies:

| # | when | call |
|---|---|---|
| 1 | a pull is running | the next group page (phase `GROUPS`) or items page (phase `ITEMS`) |
| 2a | a complete group list was read in this session, no category add of unknown outcome, and `pos_category_next_waiting` gives a change | GROUP_ADD {id, rev} for an add, GROUP_UPDATE {id, rev, group} for an update |
| 2 | a product change is waiting | first group page (a pull) before the first pull or after an add of unknown outcome; else ADD (not on the POS) or UPDATE |
| 3 | a completed pass is running, and the queue has room for a page or no detail is due | its next page |
| 4, 5 | a deleted or open pass is running (and row 3 is not waiting) | its next page |
| 6 | receipts queued, no detail pause, and fewer than 900 details in the window or the window is an hour old | the queue head |
| 7 | a pull is wanted or 600 s old | first group page |
| 8 | a pass is wanted or its period is over: 120 s on a running night, else 900 s | completed from the sales mark minus 1,800 s (0 when none), with the slice mark when the queue is empty |
| 9 | wanted or 600 s old | deleted receipts of the last day |
| 10 | wanted or 600 s old | open receipts |

A pull is the group list, then the item pages: the names and gone categories are known before items name them,
and a category add whose answer was lost is bound by its name before any item page. Row 2a before row 2 pushes a
category add before the product changes that need it (`pos_next_waiting` holds those back until the category has
its outside id). Row 2a never starts a pull: with no complete group list yet, or after a category add of unknown
outcome, category changes wait for the next pull, which comes at once on a fresh start, after every push and after a
lost add, and otherwise every 600 s. A group list that keeps failing holds back category pushes only.

A night runs while a known calendar event (core set, published or completed) is between an hour before its start
and an hour after its end, or while a receipt completed in the last 1,800 s. Sorting turned off by the POS makes
every first page carry `SORT_OFF` and `UNSORTED`.

## The fold

`icash.started` takes the call; a first page starts its pull or pass; a detail call opens or counts the hour window.
The first group page starts a pull in phase `GROUPS` (cursor 0, sorted, `skipped` cleared, ruling 30); the first
items page sets phase `ITEMS` and keeps `skipped` when it follows the group list of the same pull. `icash.ended` ends the call (another call number, or none in flight:
ignored) at `now_utc`, or the start time when 0:

| case | effect |
|---|---|
| note `NOT_CONFIGURED` | `not_configured`, retry in 900 s, failure time, outcome `NOT_CONFIGURED` |
| note `STALE` | nothing more |
| login or lost session | `relogins` + 1; the fourth in a row is an `UNAUTHORIZED` failure |
| sort refused | sort off, pull restarts unsorted |
| change refused | failure time, outcome `REFUSED`, a pull wanted, no back-off |
| outcome OK | `last_ok_utc`, streaks 0, `skipped` += done; the op moves its cursor, ends its pass (a completed pass without overflow sets the mark 120 s before its start), removes a fetched receipt into the ring, or wants a pull after a push (products and categories) |
| other | failure |

A group page that is not the last moves the cursor (`pull_offset += rows`, `pull_prev`, `pull_count`, unsorted);
after `ICASH_GROUP_PAGES_MAX` x 100 = 200 rows the pull turns to the items. The last page (`END`) turns to the items
(phase `ITEMS`, cursor 0, unsorted when sorting is off) and, when the list concluded, sets `groups_listed` and
clears `groups_before_push`. A list concluded when it put at least one category and its own total says it is
complete: `pull_offset + rows == total` with a total above 0 (ruling 38). An empty list, an answer without a valid
total, or a total below the rows seen concludes nothing, so a lost add is retried only after a list that could have
bound it. A group list that ends `REFUSED`, `BAD_ANSWER` or `TOO_LARGE` is a failure (back-off) and the pull turns to
the items: the POS answered, but the list is unusable, so the products are not held back by it. Any other failure of
a group page asks the same page again after the back-off.

A failure records time and outcome. A rate limit waits `retry_after_s` (at most 3,600 s) or 10 s doubling to 900 s;
for a detail it pauses details instead (until `retry_after_s`, or the end of the window but at least 600 s) and
waits 10 s. Any other failure waits 60 s doubling to 900 s. A product add that may have landed (timeout,
unreachable, bad or too large answer, given up) wants a full pull before the next push. A category add that may have
landed sets `groups_before_push` and wants a pull: no category is pushed until a complete group list, in which the
catalog binds the add by its name, so it is not made twice. A category update of unknown outcome is simply sent
again (it carries absolute values). A category write whose build was refused because the change moved on or the
mirror's copy of the category is incomplete (`STALE`) also sets `groups_before_push` and wants a pull: the group
list refreshes the mirror, then the change is tried once more if it is still pushable. A detail refused or unreadable three times is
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

Queue 512 receipt ids (FIFO), fetched ring 256, at most 16 ids per listing chunk, a group list of 200 rows, a pull
of 8 item pages, a completed pass of 20, a side pass of 10. The open complement scans the lowest 64 open receipts of `sales` per chunk.

## The slice

`icash_slice_t` is 4,368 bytes. Three of the former reserved bytes hold the category state: `pull_phase` (263,
`ICASH_PHASE_GROUPS` 0, `ICASH_PHASE_ITEMS` 1), `groups_listed` (264, a complete group list in this session) and
`groups_before_push` (265, a category add of unknown outcome or a stale category write); `reserved` is 6 bytes at
266. During the group phase the pull cursor (`pull_offset`, `pull_prev`, `pull_count`, `pull_unsorted`) is the
group list's. A zeroed slice has phase `GROUPS` and `groups_listed` 0: the first call is the group list (a login
first), and no category is pushed before a complete group list.

## Readings of the contract

- A group list concludes (sets `groups_listed`, clears `groups_before_push`) only when its own total says it is
  complete (ruling 38); `categories.md` 11.2 says "END with at least one row put". The wire reports `END` also for a
  short last page without a valid total, which concludes nothing.
- A `STALE` category write sets `groups_before_push` and wants a pull (`categories.md` 11.2 keeps icash 9.3's
  "nothing more"): a build is refused when the mirror's copy of the category is incomplete, and a fresh group list
  is what can complete it. A stale product push still changes nothing.
- `skipped` is cleared by the first group page of a pull, not again by its first items page, so rows the group list
  skipped are shown.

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
`src/icashsync_select.c`, `src/icashsync_queue.c`, `src/icashsync_ops.c` (which ops are lists and writes).

## Tests

Unit tests over the fold and reactor with slices built by the real folds of `catalog`, `sales` and `cal`
(`tests/syncfx.c`): `icashsync_fold_test`, `icashsync_backoff_test`, `icashsync_react_test`, `icashsync_table_test`
(every state against every input), `icashsync_pick_test`, `icashsync_select_test`. Scenario tests through `hub`
with `cal_module`, `catalog_module`, `sales_module` and `icashsync_module` and a fake exchange that issues the
commands `icash_parse` would (`tests/synchub.c`, `tests/syncpos.c`): `icashsync_layout_test`,
`icashsync_start_test`, `icashsync_push_test`, `icashsync_trouble_test`, `icashsync_night_test`. Categories:
`icashsync_group_pick_test` and `icashsync_group_fold_test` (unit), `icashsync_group_test` (through `hub`: a cold
start still fills products and receipts, a second pull changes nothing, a category add before the product in it, a
lost category add bound by name, a failing group list holding back category pushes only). The fake exchange answers
the group list, a group add and a group update. Every scenario
checks that no fact of this module reaches the fact callback and that no tick yields more than 3 of its events.
