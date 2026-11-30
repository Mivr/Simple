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
its own login. Lists filter, sort and page as asked. Writes change its own items and groups. A wrong request gets
`status 0` with an error message, an unknown endpoint a 404. Faults: `LIMITED` (429 with Retry-After),
`LOST` (write applied, answer dropped), `EXPIRE` (session closed), `REFUSE` (Cyrillic reason), and for the group
calls `SHORT` (a list page of 8 rows while `TotalRecords` counts all), `NO_TOTAL` (a page of 8 rows without
`TotalRecords`) and `CREATES` (an update answered as a creation of a new group). `groups_off` makes the three group
calls unknown (404), as before the change. Every method served is logged in order (`ij_served_before`).

### Groups (`tests/icjoint_groups.c`), as found live

- `get-sale-item-groups`: `{"status":1,"data":{"TotalRecords":N,"Data":[...]}}`, rows of the 13 fields (id, name,
  stand id and stand name, null without a stand, comment, image null, order, four accounting fields `""`, creator,
  create date). `offset`, `count` (10 when absent), `sort` (one of the 13 names, else the live `sort must be in
  list: ...` refusal) and `order` (`ASC` or `DESC`, else `order must be ASC or DESC`); filters `SaleItemGroupID`
  (exact) and `SaleItemGroupName` (part of the name). Deleted groups are not listed.
- `add-sale-item-group` without `EditSaleItemGroupID` creates a group (order 0 unless given) and answers
  `{"SaleItemGroupID":N,"mode":"created"}`. With it, the group's every field is replaced: a name, order, comment or
  stand left out is blanked (empty, 0, empty, none), and the answer is `"mode":"updated"`. Duplicate names are
  accepted. Unknown fields are ignored. There is no delete call.
- `edit-sale-item-group` is the trap: it ignores any id and creates a new group, and counts `trap_calls`;
  `ij_quiet` (asserted by every scenario) fails when it was ever called.

`tests/icjoint_categories.c` seeds 20 invented categories (some Cyrillic), the last 3 empty, with 60 products in
the other 17, and compares the fake's groups with the mirrored categories (`ij_category_mismatches`): every live
group listed, not gone, with its name, order and stand, locked exactly when it holds a comment or a stand, and on
the POS (or its last change failed); every deleted group gone or unknown; every category of the catalog that is not
gone held by a live group of the fake.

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

- `icjoint_category_test`: a cold start with 20 categories (3 empty) and 60 products (6 exchanges); a second pull
  that adds no catalog fact, and a third that adds no fact at all (5 + 5); a category added here, applied with the
  outside id (3); renamed, the order kept on the POS (3 + 3); re-ordered, the name kept (3 + 3 + 3, the second
  re-order on a category of the POS); a category and at once a product in it, the category reaching the fake first
  (4); an add whose answer is lost, bound by name and not made twice (6); a rename to a name another category holds,
  refused here and never sent (0); a category renamed and one deleted outside, picked up by the next list (5); a
  category with a remark on the POS, locked here and never pushed (5).
- `icjoint_category_trouble_test`: a short list page below its total, continued (6); a list without a total, nothing
  marked gone (5); a first list without a total, category pushes held until a complete list (6, then 8); a rate limit
  (4) and an expired session (5) during a category add; a refused add with its reason, then discarded (3); an
  update answered as a creation, failed with the fixed reason (3).
- `icjoint_deploy_test` (categories.md section 13): the pull and push scenario with the group calls answering 404
  (125 + 3 exchanges, no fact above `0x074A`), then a restart: the replay gives the same product part of the slice and
  an empty category part; then the group calls on, with one more empty category: the first pull writes exactly one
  `pos.category_set` per listed category and one `pos.group_set` for the new one and leaves the items as they were
  (7), and a second pull writes no catalog fact (6; the receipt pass reads two pages each time).

The existing scenarios count one more exchange per pull (the group list) than before categories.

Every scenario but the week asserts its number of exchanges. All values are invented.
