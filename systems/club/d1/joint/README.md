# d1 joint tests

Test-only. Runs the real `cal`, `resv` and `d1sync` modules in one hub against a scripted D1 site, so the
sync and the wire are checked together instead of each against its own fixtures.

## How one call runs

The hub's `CLUB_NET_WANTED` signal is queued. The executor in `tests/d1joint_hub.c` then does what the
root does for one call (platform.md 5.2): it calls the real `d1_adapter.build` with invented config and the
session memory, hands the request to the fake site (`dj_serve`), passes the answer to the real `parse`
with a command runner that refuses root-range types, and pushes `CLUB_NET_DONE`. A refused build gives
`CLUB_NET_REFUSED` with status 0; a lost answer skips `parse` and ends `CLUB_NET_TIMEOUT`.

## The fake site

`dj_site` holds its own events, series and reservations. It answers by reading the real request: the
envelope (POST, account and database path, bearer token), then the SQL text, which must equal one of the
contract's statements in `tests/d1joint_sql.c`, then the bound params. It evaluates the pull predicates
itself and applies writes to its own rows. A wrong statement or binding gets a 400 with code 7500.
Faults: `LIMITED` answers 429 with Retry-After; `LOST` applies the write and drops the answer.

## Scenarios

- `d1joint_pull_test`: cold start (30 events, 5 series, 40 reservations with Cyrillic text and both
  timestamp precisions), a second full pull with no new fact, an outside edit, an outside deletion, a
  quiet hour.
- `d1joint_push_test`: update, cancel, reinstate and book, each checked and pushed, then the site's rows
  compared; a refused booking ends failed with the site's reason; a lost update and a lost booking
  apply once.
- `d1joint_trouble_test`: rate limits with short and long Retry-After; missing token makes no exchange.

Every scenario asserts its number of exchanges. All values are invented.
