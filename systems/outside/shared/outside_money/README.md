# outside.money

The system-scope selector of Outside that copies the facts of Money that Outside reads: the point-of-sale groups, item
changes and categories, the sales receipts and their mark, the card sales and their mark, the wallet balances and
transactions (`plan/wave5/port.md` 4.1 shape D, D49, D50, the T676a notes and the T671b row; rulings T1, AE4). It is
fold-only: no handler, no read, no slot, no scratch. It replaces the reads of the old `icashwire` code from the POS slice
(`pos_next_waiting`, `pos_change_get`, `pos_change_counts`, `pos_group_is_local`, `pos_category_next_waiting`,
`pos_category_push`, `pos_category_change_counts`), the sales slice (`sales_receipt`, `sales_open_receipts`,
`sales_taken_up_to`) and the bank slice (`cardpay_newest_utc`, `cardpay_taken_up_to`, `wallet_primary`,
`wallet_newest_txn_utc`). The modules of `outside.icash` read it.

| Part | Content |
|---|---|
| module name | `outside.money`; descriptor `outside_money_module`; C prefix `outside_money` (D50) |
| selector | `outside.money` (`outside_money_money`, 248,784 bytes), the one member of `outside_money_state`; four parts side by side: `pos` (`outside_money_pos`, 72,208 bytes), `sales` (`outside_money_sales`, 167,960 bytes), `card` (`outside_money_card`, 8,216 bytes), `wallet` (`outside_money_wallet`, 400 bytes) |
| folds | the 21 Money entries of `outside.foreign`: kinds `OUTSIDE_FOREIGN_POS_GROUP_SET` to `OUTSIDE_FOREIGN_BANK_WALLET_TXN_SET`, then `OUTSIDE_FOREIGN_POS_ITEM_SET`, `_ITEM_GONE`, `_ITEM_DROPPED` (indices 70 to 72, appended by this task) |
| reads | none |

One selector holds the four parts because a change of an item names a group and a category push needs the group (D49:
a fold reads only its own selector).

## Fold rules

The rules are those of `pos.items` (`systems/money/pos/items`), `money.sales` (`systems/money/shared/money_sales_shared`),
`money.bank` (`systems/money/shared/money_bank`) and `bank.wallet` (`systems/money/bank/wallet`), so the copy holds the
same records as its owners for the same facts. What Outside does not read is not copied: of an item only the key, `pos_id`,
flags and inventory number are kept (no name, price or groups; `pos.item_named` is not listed), the sales totals (so
the nights of `sales` come from receipts only), the card sale records (only their nights
and the newest time) and the transactions (only the newest time).

| Fact | Effect | Counted (`n_unapplied` or `n_rejected`, saturating) and nothing else changed |
|---|---|---|
| `pos.item_set` | the item of that key (a new one in the first free slot of 512) takes `pos_id` and inventory number; flags keep NAME_CUT, gain PULLED and the event's INV_CUT and GROUPS_CUT (LOCAL cleared); DELETED frees the change of the key | `n_groups` above 4, status above DELETED or `forbid` above 1; no free slot; key 0 ignored |
| `pos.item_gone` | the change of the key is freed and the item marked GONE | never; ignored without a held item |
| `pos.item_dropped` | the change of the key is freed, the item cleared, `n_items` down | never; ignored without a held item |
| `pos.group_set` | the group of that id (a new one in the first free slot of 64) takes the record | no free slot |
| `pos.group_dropped`, `pos.category_dropped` | the group and its category are cleared, `n_groups` down | never |
| `pos.change_set` | the change of that id (a new one in the first free slot of 256) takes the core, state WAITING; an ADD for an unknown key adds a local item with inventory number `CLUB-<key>` | no free change; no free item for an ADD |
| `pos.change_named`, `pos.change_failed` | the name; state FAILED and the reason | never |
| `pos.change_applied` | the held item of the key takes `pos_id`; DONE clears its LOCAL flag and frees the change of the key; STILL_WAITING makes the change an UPDATE | never; ignored without a held change and item of that key |
| `pos.category_set` | the category of a held group takes order, stand and flags, LISTED set, GONE cleared | an unknown group |
| `pos.category_gone` | GONE set, the change freed | never |
| `pos.category_change_set` | the change of a held group; an ADD for a new local group takes a free slot | unknown non-local group; no free slot |
| `pos.category_applied` | a local group takes the outside id once (and the item changes follow it); DONE writes name and order and frees the change; STILL_WAITING makes it an UPDATE | never; ignored for another group or a taken id |
| `pos.category_failed` | state FAILED and the reason | never |
| `money.sales_receipt_set` | void amounts zeroed; the receipt replaces its kept record or takes the next slot of a ring of 4,096; its night joins the sorted nights; `complete_utc` 0 unless complete | the owner's checks; a new night when 1,024 are held |
| `money.sales_taken_up_to` | the mark rises, never falls | never |
| `bank.cardpay_sale_set` | the night joins the sorted nights, `newest_utc` rises | the owner's checks; a new night when 2,048 are held |
| `bank.cardpay_taken_up_to` | the mark rises | not after the epoch or past the last night |
| `bank.wallet_balance_set` | the balance replaces its wallet or is inserted in wallet order | the owner's checks; a ninth wallet |
| `bank.wallet_txn_set` | `newest_txn_utc` rises | the owner's checks |

Counts saturate or floor; a stored count above its array never indexes past it (ruling T1). Applying a state fact twice
gives the bytes of once. A copy folds the fact of a refused step like any input (AE4): `a_refused_step_still_copies_the_fact`.

## The item facts

The first `outside.foreign` (T676a) listed no item facts, so a pulled item had no `pos_id` or inventory number, an UPDATE of
a pulled item never left the waiting list and the item-full refusal of an ADD saw local items only. On the lead's ruling
this task appended `pos.item_set`, `pos.item_gone` and `pos.item_dropped` to `outside.foreign` (its lock grew by three
entries, nothing moved) and folds them here by the rules of `pos.items`; `next_waiting_as_pos_next_waiting` now runs on
pulled items too.

## Selectors

All take `const outside_money_money *` and treat NULL as empty.

| Function | Old | Returns |
|---|---|---|
| `outside_money_next_waiting` | `pos_next_waiting` | the lowest waiting change above `after` whose group is not local |
| `outside_money_change_get`, `_change_counts` | `pos_change_get`, `pos_change_counts` | a change with name, reason, inventory number and `pos_id`; waiting and failed counts |
| `outside_money_group_is_local` | `pos_group_is_local` | the local range from `POS_GROUP_LOCAL` |
| `outside_money_category_next_waiting`, `_category_push`, `_category_change_counts` | `pos_category_*` | the lowest pushable category change (an ADD, or an UPDATE of a listed, whole group without extras); the push; counts |
| `outside_money_receipt`, `_open_receipts`, `_sales_taken_up_to` | `sales_*` | a kept receipt; the open ones in receipt order, the first `capacity`; the mark |
| `outside_money_card_newest_utc`, `_card_taken_up_to` | `cardpay_*` | the newest sale time; the mark |
| `outside_money_wallet_primary`, `_wallet_newest_txn_utc` | `wallet_*` | the primary wallet of a currency, else its first; the newest transaction time |

## Files

| File | Content |
|---|---|
| `outside_money.h` | types, constants, selector functions, `outside_money_module` |
| `src/outside_money_glue.h`, `.c` | the fold thunks, tables, descriptor |
| `src/outside_money_part.h`, `_find.c`, `_nights.c`, `_check.c` | shared helpers, the searches, the sorted nights, the owners' checks |
| `src/outside_money_pos_fold.c`, `_item_fold.c`, `_category_fold.c`, `_sales.c`, `_bank.c` | the folds and the money selectors |
| `src/outside_money_pos_select.c`, `_category_select.c` | the POS selectors |
| `tests/outside_money_bench*` | the bench (a test kit): Outside with `outside.foreign`, the icash catalog, a test-only refuser and this module; one sample fact per entry |
| `tests/outside_money_{module,refused,pos,item,category,sales,bank,stored}_test.c` | the descriptor; refused steps; the old POS, push, sales and bank cases; the item facts; stored extremes and refolds |
| `tests/outside_money_model_*.c`, `outside_money_fuzz*.c` | a model in plain C and the fuzz target: a seated state with extreme counts, up to 13 facts (1 input in 16 through the kit, the rest folded directly), compared with the model, then reads |
