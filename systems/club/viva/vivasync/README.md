# vivasync

The state machine of the Viva Wallet adapter (`plan/wave3/viva.md` sections 5, 9, 11 and 12). It decides the next
Viva call on each `CLUB_TICK`, folds how calls ended into one slice, and raises `NOTIFY_KIND_ADAPTER_FAILING` when the
adapter has failed for a day. The codec is `vivawire`; the root does the exchange.

**It never moves money.** The only operations are `SALES`, `WALLETS`, `BENEFICIARIES` and `ACCOUNT_TXNS`, all reads.

## Wiring

| part | in | reads | emits | max emit |
|---|---|---|---|---|
| fold `viva.sync_fold` on `VIVA_SLICE` (48, 216 bytes) | `viva.started`, `viva.ended`, `viva.sync_requested` | - | - | - |
| reactor `viva.sync_tick`, rank sync | `CLUB_TICK`, `CLUB_SYNC_NOW` | viva, cardpay, wallet, calendar | `viva.started`, `viva.ended`, `viva.sync_requested`, `CLUB_NET_WANTED` | 2 |
| reactor `viva.sync_done`, rank sync | `CLUB_NET_DONE` | viva, notify | `viva.ended`, `NOTIFY_RAISE` | 2 |

The slice is changed only by the module's own signals and starts zeroed at every start: nothing of this module is
stored. What must survive a restart lives in `bank`: the card mark `cardpay_taken_up_to`, the sales, balances and
transactions.

## The next call (`viva_pick`)

Nothing while a call is in flight, within 2 s after the last start (or up to 5 s before it, when the clock moved
back), before `retry_at_utc`, or while not configured and before `config_retry_utc`. Otherwise the first row that
applies:

1. the next window of an active card pass;
2. the next page of an active transaction pull (unless account off);
3. wallets, wanted or every 15 minutes;
4. beneficiaries, wanted or every 6 hours;
5. without a mark: one call for the configured start (`VIVA_SALES_FROM`, else 7 days back), wanted or every 30 minutes;
6. with a mark: a new pass from the mark to `min(now, start of the mark's night + 3)` when wanted, when its period is
   over (5 minutes while running, 30 otherwise) or while catching up (the mark's night ended 6 hours ago or more);
   a pass end before the mark starts nothing;
7. transactions page 1 from a day before the newest one, wanted or every 30 minutes, not within 6 hours after the
   operation was found off.

Windows are at most `window_s` (24 h when 0). The last window of a pass carries the new mark: the end of the last night
that ended at least 6 hours before the pass began (`viva_pass_mark`), only when it moves the mark forward.

**Running** (`viva_running`): a published or completed calendar event from an hour before its start to an hour after
its end, or a Viva sale inserted less than 30 minutes ago.

## How a call ended (`viva.ended`)

| case | effect |
|---|---|
| build refused (outcome refused, status 0, no answer bytes) for ops 1 to 3 | not configured: retried every 15 minutes or on sync now; no failure |
| the same for op 4 | account off for 6 hours; no failure, no notification |
| token answer | nothing; the page is asked again |
| sales answer too large, window above 30 minutes | the window halves; not a failure |
| OK | streaks and the failing episode cleared; the cursor, list time or page moves on; small answers double the window |
| anything else, a given-up call included | failure: back-off 60 s doubling to 900 s, or for 429 the `Retry-After` (at most an hour) else 10 s doubling to 900 s |

## Notification

On a failed `CLUB_NET_DONE` of the call in flight, when the failing episode began at least 24 hours before the done's
time and notify holds no notification for the subject: one `NOTIFY_RAISE` with kind `0x0D01`, subsystem `0x0D`,
night 0, `raised_utc` from the done, amount 0, title `Viva sync failing`. The subject is the adapter id 4 in bytes 0 to
3 and the night (noon to noon, local) in which the episode began as a little-endian `int32` in bytes 4 to 7
(`viva_failing_subject`), so each failure episode notifies once. Not configured and account off never notify.

## Tests

`tests/vsfx.c` drives the fold and reactors on bare slices; `tests/vshub.c` opens a hub with `cal`, `cardpay`,
`wallet`, `alerts` and this module, and `tests/vsviva.c` answers calls as a fake Viva behind the real `viva_build`
(so a missing key makes no exchange).
