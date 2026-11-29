# icash joint tests

Test-only. Runs the real `cal`, `catalog`, `sales` and `icashsync` modules in one hub against a scripted
I-Cash back office, so the sync and the wire are checked together.

## How one call runs

The hub's `CLUB_NET_WANTED` signal is queued. The executor in `tests/icjoint_hub.c` does what the root does
for one call (platform.md 5.2): the real `icash_adapter.build` with invented config and the session memory,
the fake back office (`ij_serve`), the real `parse` with a command runner that refuses root-range types,
then `CLUB_NET_DONE`. `ij_ticks` sends one tick per second, since the sync starts calls only on ticks.

## The fake back office

`ij_pos` holds its own groups, items and receipts. It answers by reading the real request: the envelope
(POST, host, form content type, no authorization), the endpoint, the form field names in order, the api
key, a rising nonce and the HMAC signature (recomputed in `tests/icjoint_form.c`), and the session id from
its own login. Lists filter, sort and page as asked. Writes change its own items. A wrong request gets
`status 0` with an error message, an unknown endpoint a 404. Faults: `LIMITED` (429 with Retry-After),
`LOST` (write applied, answer dropped), `EXPIRE` (session closed), `REFUSE` (Cyrillic reason).

## Scenarios

- `icjoint_pull_test`: cold start (60 items in 8 groups, 120 receipts over two nights with cash, card,
  tips, refunds and a void), a repeated pull with no new fact after the taken-up-to mark, outside edits
  and deletions, a receipt first open then complete.
- `icjoint_push_test`: add, update, retire and restore, each pushed and confirmed against the fake's
  items; a refused change ends failed with the reason; a lost add is bound, not added twice.
- `icjoint_trouble_test`: rate limits on items and on one receipt, an expired session, missing key.

- `icjoint_week_test`: data of the real shape (`tests/icjoint_week.c`): four nights of 135 completed receipts
  each (more than the 512-id queue), completing out of id order, 7 receipts per night that stay open for ever with
  payments and no completion date, two voids without lines, and pulls over simulated hours. A cold start makes the
  ended nights final one idle period later; open receipts never hold a night back; on a running night the mark
  stays within 20 minutes; a late completion moves an open receipt to its night (a backdated one corrects a final
  night); a restart (`ij_restart`: a fresh hub, the durable facts replayed, the session lost) keeps final nights
  final, never moves the mark back and moves it on, also when it happens in the middle of the first pull.

Every scenario but the week asserts its number of exchanges. All values are invented.
