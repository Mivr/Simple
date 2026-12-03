# outside.foreign catalog

The foreign catalog of the `outside` system (scope 15, kinds from 61440): the entries of other systems that Outside receives
or emits across the system border (decisions D8, D22, D36, D40 of `plan/wave5/port.md`; sections 2.2, 2.3, 4.5, 4.7 and 4.8).
It lists the owners' entries by pointer, owns none, and its lock lines are those of the owners' locks. No subsystem catalog of
Outside lists them. Outside is system 3, so the envelope is `call.request_3`.

| Indices | Entries | Owner | Use |
|---|---|---|---|
| 0 | `call.request_3` | `lib/mod/call` | the envelope Front routes to system 3; the `sync` subsystem's `call.unwrap_3` resolves its named slot to it |
| 1 | `endpoints.verdict` | `lib/mod/endpoints` | Front's verdict on a declared row; `declare.rows` of `sync` folds the verdicts of its own address |
| 2 to 8 | `calendar.event_set`, `event_named`, `event_slugged`, `event_removed`, `event_series_set`, `series_set`, `series_removed` | Venue `calendar` | facts the copy `outside.venue` folds (rows 15 and 18 of 2.2); `calendar.brand_set` and `rejected` are not read by Outside |
| 9 to 14 | `reservations.requested`, `applied`, `failed`, `change_forgotten`, `set`, `removed` | Venue `reservations` | the six external facts of the owner; the copy `outside.venue` folds them (row 16) |
| 15 to 26 | `pos.group_set`, `group_dropped`, `change_set`, `change_named`, `change_applied`, `change_failed`, `category_set`, `category_gone`, `category_change_set`, `category_applied`, `category_failed`, `category_dropped` | Money `pos` | waiting changes, categories and groups; the copy `outside.money` folds them (row 19) |
| 27, 28 | `money.sales_receipt_set`, `money.sales_taken_up_to` | Money `money` | open receipts and the taken-up-to mark (row 20) |
| 29 to 32 | `bank.cardpay_sale_set`, `cardpay_taken_up_to`, `wallet_balance_set`, `wallet_txn_set` | Money `bank` | the newest marks and the primary wallet (row 22); the beneficiary facts are not read |
| 33 to 42 | `calendar.put_event`, `put_name`, `put_slug`, `put_brand`, `drop_event`, `put_event_series`, `put_series`, `drop_series`, `drop_event_gap`, `drop_series_gap` | Venue `calendar` | mirror inputs `d1_parse` emits (D22, row 17); the walk's forwards (D40) |
| 43 to 47 | `reservations.put`, `put_cancelled`, `drop`, `apply`, `fail` | Venue `reservations` | mirror inputs of `d1_parse`, and the results `d1_sync` emits (`apply`, `fail`) |
| 48 to 58 | `pos.put_item`, `put_item_name`, `put_group`, `pull_complete`, `put_category`, `put_category_name`, `categories_complete`, `change_done`, `change_refused`, `category_done`, `category_refused` | Money `pos` | mirror inputs of the iCash parse modules and the results `icash_sync` emits (row 21) |
| 59, 60 | `money.sales_put_receipt`, `money.sales_put_taken_up_to` | Money `money` | mirror inputs of `icash_parse_receipts` |
| 61 to 66 | `bank.cardpay_put_sale`, `cardpay_put_taken_up_to`, `wallet_put_balance`, `wallet_put_beneficiary`, `wallet_put_beneficiary_name`, `wallet_put_txn` | Money `bank` | mirror inputs of `viva_parse` (row 23) |
| 67 to 69 | `notify.raise`, `notify.opened`, `notify.rejected` | Front `notify` | the raise `viva_sync` sends, and Front's answers routed back (BC1, D13) |
| 70 to 72 | `pos.item_set`, `pos.item_gone`, `pos.item_dropped` | Money `pos` | the pulled items, appended by T671b (the lock only grows): `outside.money` needs their `pos_id` and inventory number for `pos_change_get`, the end of a waiting change of a pulled item and every held item for the item-full refusal; `pos.item_named` is not read |

The kind constants are `OUTSIDE_FOREIGN_<ENTRY NAME>` with the dot written as `_` (`OUTSIDE_FOREIGN_CALENDAR_EVENT_SET`). Every
listed entry is external in its owner's catalog (`every_entry_crosses_the_border`). Outside's own kinds, and `signin.fetch_now`
and `signin.fetch_status` (listed by the `sync` catalog), are not here.

## Choices where the design leaves the list open

Section 4.5 and 2.2 name the copied facts by family (`cal.*`, `pos.change_*`, `pos.category_*`, `pos.group_*`). The list above is
the facts the old connector code reads through `cal_events_between`, `cal_series_list`, `cal_event`, `cal_series`,
`resv_*`, `pos_next_waiting`, `pos_change_*` (which needs the pulled items), `pos_category_*`, `pos_group_is_local`, `sales_receipt`, `sales_open_receipts`,
`sales_taken_up_to`, `cardpay_newest_utc` and `wallet_primary`. Every mirror input of the owners' catalogs that the old parse
modules issue is listed; none the old code never issues.

## Files

| File | Content |
|---|---|
| `outside_foreign.h`, `outside_foreign.c` | the kind names and the catalog |
| `outside_foreign.lock` | produced by `python3 -I -B tools/evlock.py write systems/outside/foreign` |
| `tests/outside_foreign_lock_test.c` | `outside_foreign_lock_matches`: the lock against the catalog through `lib/rt/evcat` |
| `tests/outside_foreign_entries_test.c` | name, scope, count, the envelope and verdict, the owner entries by pointer and in order, kinds, resolution, borders, the item facts last, the lock's lines, hashes and ranges |
