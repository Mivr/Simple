# money.pos items

The `pos.items` module of the `pos` subsystem of Money: the old `catalog` module's pull, item and group work, over the merged
catalog `systems/money/pos/catalog` (T640b). Contract: `plan/wave5/port.md` row T644a ("old pull, item and group cases; inputs from
Outside answered in their step"), D24, D49, AD1, AE1, AE2, D11, T1 and BF1.

## State: one selector, `pos.menu`

The module owns one selector, `pos.menu`, of 117,296 bytes. Its layout is the old `pos_slice_t` with only the `_t` suffix gone:
512 items, 64 groups, 256 product changes, the counters, then the category part (64 entries and its counters). Every old
`_Static_assert` on sizes and offsets is kept in `items.h`.

By D49 a fold reads only its own part and the record. The old facts cross the parts: `change_applied` writes an item and frees a
change, `item_set` frees a change, and `category_applied` moves product changes to the new group id. So the whole menu is one
selector, and all 17 stored facts fold here: `item_set`, `item_named`, `item_gone`, `item_dropped`, `group_set`, `group_dropped`,
`change_set`, `change_named`, `change_applied`, `change_failed`, `rejected`, `category_set`, `category_gone`,
`category_change_set`, `category_applied`, `category_failed` and `category_dropped`. The folds are the old fold, case by case.

## Inputs answered in their step

| Input | Emits (most) |
|---|---|
| `put_item` | `item_gone` (6), `item_dropped`, `item_set`, `change_applied`, `rejected` (1 each) |
| `put_item_name` | `item_named`, `rejected` |
| `put_group` | `group_dropped`, `group_set`, `category_applied`, `rejected` |
| `pull_complete` | `item_gone` (8) |

The rules are the old reactor's, in the same order:

- A put gap marks at most 6 items gone. A pull marks at most 8.
- A full item table evicts the gone item with the lowest key. A full group table evicts the lowest unreferenced group, a gone one
  first, and never a local category or one with a change.
- A put binds a local add by its inventory number. The bind is a `change_applied` that is still waiting.
- A put of an item group binds a local category of that name. The bind is a `category_applied` that is still waiting.
- An item group put is ignored once its category is listed.
- `rejected.command` is the old command id (`POS_COMMAND_*`), and `reason` is the old code.

A reserved byte that is not zero is refused by the runtime's layout check. The handlers also check it, and so does
`items_direct_test`, so the old `BAD_COMMAND` answer stays.

## Split with T644b (`changes`)

T644b depends on this module. It handles the requests, `change_done`, `change_refused` and the category inputs. Like
`resv_change`, it is stateless and reads `pos.menu` through the selectors below. Items holds no conversation of its own.

## Selectors (`items.h`, every one safe on NULL)

| Area | Selectors |
|---|---|
| Items | `items_menu_read`, `items_key_of_pos_id`, `items_item_view`, `items_list` |
| Groups | `items_group_name`, `items_group_by_name`, `items_group_describe`, `items_group_list`, `items_group_is_local` |
| Changes | `items_change_of`, `items_change_get`, `items_changes`, `items_change_counts` |
| Categories | `items_category_describe`, `items_category_of_key`, `items_category_change_counts` |
| Text | `items_text_ok`, `items_fold_equal` |

## Deviations (T1)

- A stored `item_set` with more than 4 groups, a status above 1 or a forbid above 1 counts `n_unapplied` and changes nothing.
- A stored group count above 4 is read as 4 by the views and the group match.
- The counters saturate both ways.
- The old adapter-only selectors are not ported: `pos_next_waiting`, `pos_category_push` and `pos_category_next_waiting`. Outside
  keeps its own copy. So the old view cases about pushes are not here: `push_of_an_add_sends_the_name_and_the_order_only_when_given`,
  `push_of_an_update_sends_back_every_value`, `an_update_is_pushable_only_when_listed_unlocked_and_whole`,
  `next_waiting_skips_unpushable_changes_and_starts_after` and `product_pushes_wait_for_their_local_category`.

## Old tests

| Old (`systems/club/pos/catalog/tests`) | Here |
|---|---|
| `catalog_pull_test` | `items_put_test`, `items_name_test`, `items_group_test`, `items_pull_test` and `items_direct_test` (`null_arguments_facts_and_wrong_versions_yield_nothing`; a version is now a wrong length) |
| `catalog_fold_test` | `items_fold_test` (items, groups, `rejected`, twice gives once) and `items_fold_change_test` |
| `catalog_category_fold_test` | `items_fold_category_test` |
| `catalog_view_test` | `items_view_test`. Requests are replaced by folded facts. |
| `catalog_category_view_test` | `items_category_view_test`, without the push cases |
| `catalog_capacity_test` | `items_capacity_test` (the item cases) and `items_group_test` (the two group cases) |
| `catalog_category_capacity_test` | `items_group_test` (eviction rules) |

The request, change, done/refused and category input cases go to T644b. The layout and compat cases went to the catalog (T640b).

## Tests

| Kind | Targets |
|---|---|
| Behaviour and selectors | 13 `c_test` targets |
| Stored records | `items_stored_test`: extreme stored values, saturating counters, gone runs at `UINT32_MAX` |
| Descriptor | `items_module_test` |
| Fuzz | `items_fuzz` |

The fuzz target folds up to 12 stored records of any of the 17 kinds, with extreme ids and counts, then delivers up to 3 inputs.
It checks:

- every output against the catalog's layout and values, and against the handler's emits and their `most`;
- the counts against the tables;
- items, groups and the gone runs of `put_item` and `pull_complete` against a plain-C model;
- every selector on the result;
- a refold against the stepped state.
