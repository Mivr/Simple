# P769: a failing D1 stream backs off on its own (ruling CU9, filed 2026-12-12, sb1)

Post-cutover. A product defect, not a parity difference: the old app has the same rule, so it is not a regression.

## Why

`d1_sync_pick_pull` (`systems/outside/d1/d1_sync/src/d1_sync_pick.c`) takes the first due stream in the order
`changed`, `events`, `series`, `all`, `missing`. A failure sets the connector's one retry count (`D1_SYNC_COUNT_RETRY`,
`d1_sync_failure` in `d1_sync_end.c`), and a failed stream stays due. So when `changed` keeps failing (a 429 storm, an
outage of that query, a statement the database refuses), it is picked first after every back-off, fails again, and
`events`, `series` and `missing` are never read. The parity run of `want_restart` with an hour's window (P751 notes,
section "CU8") showed it: seven more `changed` polls, no other stream read. The old app's `d1_next`
(`systems/club/d1/d1sync/src/d1sync_next.c`, `pull_call` and the one `backoff_utc` of `may_call`) has the same order
rule and one back-off for the connector.

## The rule

- A stream that fails backs off on its own: its own streak and its own wait (the doubling 60 s to 900 s of today, and a
  `Retry-After` or the 360 s limited wait when the answer gives one), kept per stream.
- While a stream waits, the pick goes on to the next due stream in the order; the order is unchanged otherwise.
- A failure that is not a stream's own (unauthorized, not configured, the transport down for every call: a
  connection refused or a timeout) keeps the connector's wait as today, so an outage is not hammered stream by stream.
- Pushes (check, update, insert) are unchanged: they still go before the pulls and keep their own rounds.
- The burst pacing (`D1_SYNC_BURST_CALLS`, `D1_SYNC_CALL_COST_S`) is unchanged.

## Tests

- `changed` answering 429 (or 500) for an hour while `events`, `series` and `missing` answer: they are read on their
  periods (600 s, 600 s, 3,600 s) all hour, and `changed` is tried on its own back-off.
- `changed` recovering: its streak resets and it is read on its 60 s period again.
- An outage of every call (no answer at all): the connector waits as today; no more calls than today over the hour.
- An unauthorized answer still stops every stream for `D1_SYNC_UNAUTHORIZED_WAIT_S`.
- The d1 parity kit (`tools/parity/cases/d1`) passes as before or with entries the lead accepts.

## Where

`systems/outside/d1/d1_sync` (pick, end, the per-stream counts in the state, the need for the wake), its catalog if the
state grows, and `systems/outside/d1/d1_sync/tests`. Nothing outside the D1 system.
