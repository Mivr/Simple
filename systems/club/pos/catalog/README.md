# catalog: the bar and door menu of the POS

The state module of the `pos` subsystem. It mirrors the items and groups (categories) of the venue's point-of-sale
system (the POS), records the changes asked for from chat until the POS has them, and shows the mirror with the
waiting changes on top. Pure: no allocation, no statics that change, no recursion, no I/O. The contracts are
`plan/wave2/pos.md` and, for categories, `plan/wave2/categories.md`; `plan/wave2.md` section 11 wins where they
differ.

Depends on `//lib/base/core`, `//lib/rt/ev`, `//lib/rt/rxwire` and `//systems/club/base/kit`. The reactor fills
`rx_emit_t` itself, as `rx_emit` would.

## Identity

| Word | Meaning |
|---|---|
| POS id | the outside item id, never 0; 0 in `pos_id` means "not on the POS yet" |
| key | the catalog's own item number, from 1, never reused |
| inventory number | the POS's unique text, 20 bytes; an add made here uses `CLUB-<key>` |
| group | a POS item group, never 0 |
| change | one waiting or failed request for one item; `rev` counts the merges into it |

## Events

Version 1, rank 0. Commands are `EV_EPHEMERAL`, facts `EV_DURABLE`.

| id | name | payload | bytes |
|---|---|---|---|
| 0x0700 | `pos.put_item` | `pos_put_item_t` | 64 |
| 0x0701 | `pos.put_item_name` | `pos_put_name_t` | 64 |
| 0x0702 | `pos.put_group` | `pos_group_t` | 64 |
| 0x0703 | `pos.pull_complete` | `pos_pull_complete_t` | 8 |
| 0x0704 | `pos.change_done` | `pos_change_done_t` | 16 |
| 0x0705 | `pos.change_refused` | `pos_failure_t` | 72 |
| 0x0706 | `pos.request_add` | `pos_request_add_t` | 72 |
| 0x0707 | `pos.request_change` | `pos_request_change_t` | 72 |
| 0x0740 | `pos.item_set` | `pos_item_set_t` | 64 |
| 0x0741 | `pos.item_named` | `pos_item_named_t` | 64 |
| 0x0742 | `pos.item_gone` | `pos_key_t` | 8 |
| 0x0743 | `pos.item_dropped` | `pos_key_t` | 8 |
| 0x0744 | `pos.group_set` | `pos_group_t` | 64 |
| 0x0745 | `pos.group_dropped` | `pos_group_id_t` | 8 |
| 0x0746 | `pos.change_set` | `pos_change_set_t` | 32 |
| 0x0747 | `pos.change_named` | `pos_change_named_t` | 64 |
| 0x0748 | `pos.change_applied` | `pos_change_applied_t` | 24 |
| 0x0749 | `pos.change_failed` | `pos_failure_t` | 72 |
| 0x074A | `pos.rejected` | `pos_rejected_t` | 24 |
| 0x0708 | `pos.put_category` | `pos_put_category_t` | 72 |
| 0x0709 | `pos.put_category_name` | `pos_group_t` | 64 |
| 0x070A | `pos.categories_complete` | `pos_categories_complete_t` | 8 |
| 0x070B | `pos.category_done` | `pos_category_done_t` | 16 |
| 0x070C | `pos.category_refused` | `pos_failure_t` | 72 |
| 0x070D | `pos.request_category_add` | `pos_request_category_add_t` | 60 |
| 0x070E | `pos.request_category_change` | `pos_request_category_change_t` | 64 |
| 0x070F | `pos.request_category_discard` | `pos_group_id_t` | 8 |
| 0x074B | `pos.category_set` | `pos_category_set_t` | 68 |
| 0x074C | `pos.category_gone` | `pos_group_id_t` | 8 |
| 0x074D | `pos.category_change_set` | `pos_category_change_set_t` | 72 |
| 0x074E | `pos.category_applied` | `pos_category_applied_t` | 24 |
| 0x074F | `pos.category_failed` | `pos_failure_t` | 72 |
| 0x0750 | `pos.category_dropped` | `pos_group_id_t` | 8 |

`pos_types` holds the 33 rows in this order: the first 19 never move, the 14 category rows follow.
`catalog_module`: fold `pos_fold` on `CLUB_SLICE_POS` (the 17 facts); reactor `pos_react`, rank `CLUB_RANK_DOMAIN`,
the 16 commands in, reads `CLUB_SLICE_POS`, emits the 17 facts, `max_emit` 8. With `pos_types` it validates with
depth 2 and fan-out 8. Slices `CLUB_SLICE_POS + 1 .. + 3` are unused.

Payload layouts and offsets are pinned by `_Static_assert` in `catalog.h` and by `catalog_layout_test`.
Little-endian, no implicit padding, `reserved` zero, text UTF-8 and NUL-padded (a full field has no terminator).

Flags (`POS_FLAG_*`): `NAME_CUT` 1, `INV_CUT` 2, `GROUPS_CUT` 4, `GONE` 8, `PULLED` 16, `LOCAL` 32, `OUTSIDE` 128
(facts only). Fields of a change (`POS_FIELD_*`): `NAME` 1, `PRICE` 2, `GROUP` 4, `SALES` 8.

## The slice

One `pos_slice_t` of 117,296 bytes; a zeroed slice is the empty catalog. The first 104,480 bytes are the product
part, laid out as before categories existed; `categories` starts at 104,480.

| Part | Entry | Capacity | Bytes |
|---|---|---|---|
| `items` | `pos_item_t`, key 0 = free | `POS_ITEMS_CAP` 512 | 61,440 |
| `groups` | `pos_group_t`, id 0 = free | `POS_GROUPS_CAP` 64 | 4,096 |
| `changes` | `pos_change_t`, id 0 = free | `POS_CHANGES_CAP` 256 | 38,912 |
| counters | `next_key`, `next_change`, `n_items`, `n_groups`, `n_changes`, `n_rejected`, `n_unapplied` | | 32 |
| `categories.entries` | `pos_category_t`; entry `i` describes `groups[i]` | 64 | 12,800 |
| category counters | `next_key` (category keys), `next_change` (category change ids), `n_changes` | | 16 |

Full: a new item (a put or an add) evicts the gone item with the lowest key (`pos.item_dropped`), else
`ITEMS_FULL`; a new group slot (a group put, a category name put, a category add) evicts, among slots no item and no
item change names that have no category change and are not local, the gone category with the lowest id, else the
lowest id (`pos.group_dropped`), else `GROUPS_FULL`; a change for an item without one is `CHANGES_FULL` when 256 are held. A key or change counter at
`UINT32_MAX` is full as well.

Names are 56 bytes. A longer POS name arrives cut with `NAME_CUT`; a cut name is never sent back. An inventory number
over 20 bytes arrives cut with `INV_CUT` and never matches anything.

## The reactor

Every fact copies `corr` and `mono_ms` from its command. A command whose `ev_get` fails, a non-command and NULL
arguments yield nothing. Checks run in order; the first failure emits one `pos.rejected` and nothing else, except
the gone facts of a put, which come before its rejection. An adapter command that changes nothing yields nothing; a
request that changes nothing is `NO_CHANGE`.

| command | checks, in order | facts |
|---|---|---|
| `put_item` | `BAD_COMMAND` (id 0, more than 4 groups, a 0 group inside the count or a group after it, status > 1, forbid > 1, a flag other than `INV_CUT`/`GROUPS_CUT`, reserved, invalid inventory text); gone facts; `ITEMS_FULL` | at most 6 `item_gone`; then by POS id: nothing when equal, else `item_set` (`OUTSIDE` when a differing value is not covered by a waiting change); or bind: `item_set` + `change_applied` `STILL_WAITING`; or new: [`item_dropped`] `item_set` |
| `put_item_name` | `BAD_COMMAND`, `BAD_NAME` (empty is fine), `UNKNOWN_ITEM` | `item_named` unless equal; `OUTSIDE` when the old name is not empty, the item not local and its name not waiting |
| `put_group` | `BAD_COMMAND`, `BAD_NAME`, `GROUPS_FULL` | [`group_dropped`] `group_set` unless identical |
| `pull_complete` | none | at most 8 `item_gone` above `last_pos_id`; nothing for `count` 0 |
| `change_done` | `BAD_COMMAND`, `UNKNOWN_CHANGE` (none or not waiting), `STALE` (rev above), add: `BAD_COMMAND` for POS id 0, `ID_TAKEN`; update: `BAD_COMMAND` for another POS id | `change_applied`, `DONE` at the current rev, `STILL_WAITING` below it |
| `change_refused` | `BAD_COMMAND`, `UNKNOWN_CHANGE`, `STALE` (rev not equal) | `change_failed`; an invalid reason is stored empty |
| `request_add` | `BAD_NAME`, `BAD_PRICE`, `UNKNOWN_GROUP`, `UNKNOWN_TAX_GROUP`, `UNKNOWN_UNIT`, `NO_DEFAULTS`, `DUPLICATE_NAME`, `ITEMS_FULL`, `CHANGES_FULL` | [`item_dropped`] `change_set` (kind ADD, mask all) `change_named` |
| `request_change` | `BAD_COMMAND`, `UNKNOWN_ITEM`, `NOT_ON_POS`, discard, `BAD_NAME`, `BAD_PRICE`, `UNKNOWN_GROUP`, `NO_CHANGE` (not for a failed change), `DUPLICATE_NAME`, `CHANGES_FULL` | `change_set` [`change_named`]; a retire of a failed add is `item_dropped` |

Gone: the adapter puts one pull in ascending POS id and names the previous one in `prev_pos_id`. A put with POS id X
and previous P < X marks every pulled, not gone, not local item with P < POS id < X; P >= X marks nothing.

Bind: a put whose POS id is unknown and whose uncut inventory number equals (ASCII case-insensitively) that of a
local add is that add, which reached the POS without a reply. The add goes on as an update.

Defaults of an add: the tax group and unit of the item with the highest POS id among the group's items on the POS
(not local, not gone, status normal) with forbid 0, else with forbid 1. A tax group or unit is in use when an item on
the POS (any status) has it.

The key of an add starts at `max(next_key, 1)` and skips every `CLUB-<k>` already held as an inventory number.

Duplicate names: an add or a change whose resulting item is on sale clashes with another item whose view is on
sale, shares a group and has a fold-equal name. A change that only sets the price, or retires, is not checked.

## Categories

A category is a POS item group. Its slot in `groups[]` and the entry of the same index in `categories.entries`
describe it. A category from the POS has its outside id as its ref and key 0. A category added here gets key
`max(categories.next_key, 1)` and the ref `POS_GROUP_LOCAL + key` (`pos_group_is_local`) until the POS gives it an id;
the fold then puts the id in the slot and in every item change that named the local ref. A local slot's own name stays
empty; its name is the change's `want_name`. At most one change per category, kept inline in the entry (`change`,
`rev`, `kind`, `state`, `mask`, `want_order`, `want_name`, `reason`); category change ids are their own counter.

Entry flags (`POS_CATEGORY_FLAG_*`): `LISTED` (the group list described it), `GONE`, `EXTRAS` (the POS holds a remark,
picture, accounting code, stand or unknown field that a change from here would erase), `STAND_CUT`, `LOCAL`.

| command | checks, in order | facts |
|---|---|---|
| `put_category_name` | `BAD_COMMAND` (id 0 or local, a flag other than `NAME_CUT`, reserved), `BAD_NAME`; `GROUPS_FULL` | bind: `category_applied` `STILL_WAITING` + `group_set`; else `group_set` unless identical, [`group_dropped`] for a new slot |
| `put_category` | `BAD_COMMAND` (id 0 or local, local previous id or stand, other flags, reserved, invalid stand name, a stand name without a stand); gone facts; `UNKNOWN_GROUP` | at most 6 `category_gone`; `category_set` unless listed and equal; `category_failed` for a waiting update that has become unsendable |
| `categories_complete` | none | at most 8 `category_gone` above `last_group`; nothing for `count` 0 |
| `request_category_add` | `BAD_COMMAND`, `BAD_NAME`, `BAD_ORDER`, `DUPLICATE_NAME`, `GROUPS_FULL` (also a key above 0x7FFFFFFF or a full change counter) | [`group_dropped`] `category_change_set` (kind ADD, local ref) |
| `request_category_change` | `BAD_COMMAND`, `UNKNOWN_GROUP`, `CATEGORY_GONE`, `BAD_NAME`, `BAD_ORDER`, `CATEGORY_LOCKED`, `CATEGORY_NAME_CUT`, `NO_CHANGE` (not for a failed change), `DUPLICATE_NAME`, `CHANGES_FULL` | `category_change_set`, merged into a waiting or failed change (rev + 1, union mask) |
| `request_category_discard` | `BAD_COMMAND`, `UNKNOWN_GROUP`, `NOT_DISCARDABLE` (only a failed local add), `CATEGORY_IN_USE` (`key` = lowest item key waiting for it) | `category_dropped` |
| `category_done` | `BAD_COMMAND`, `UNKNOWN_CHANGE`, `STALE`; add: id 0 or local `BAD_COMMAND`; update: an id `BAD_COMMAND` | `category_applied` (`DONE` at the rev, `STILL_WAITING` below); an add given an id another slot holds: `category_failed` |
| `category_refused` | `BAD_COMMAND`, `UNKNOWN_CHANGE`, `STALE` (rev not equal) | `category_failed`; an invalid reason is stored empty |

Bind: a name put for an id no slot holds, without `NAME_CUT`, whose name is fold-equal to the `want_name` of a local
add (waiting or failed; the lowest key wins) is that add, which reached the POS without a usable answer.

Names are unique here: an add or a rename is refused when another category that is not gone has a fold-equal view
name (ASCII and Cyrillic capitals folded as for products). The POS itself accepts duplicates.

Changes to the product part: `put_item` and `put_group` refuse local ids; `put_group` binds as above and changes
nothing for a listed category (the list is the authority for names); `request_add` and `request_change` with a group
refuse a gone category with `CATEGORY_GONE` and accept a local one.

## The fold

| fact | effect |
|---|---|
| `item_set` | find by key or take a slot; write the POS values, cut flags, set `PULLED`, clear `GONE` and `LOCAL`, keep the name; `OUTSIDE`: `last` = outside; deleted: free the change; `next_key` past the key |
| `item_named` | name and `NAME_CUT`; `OUTSIDE`: `last` = outside |
| `item_gone` | set `GONE`, free the change |
| `item_dropped` | free the item and its change |
| `group_set` / `group_dropped` | write / free the group |
| `change_set` | write the change, state waiting, reason cleared, name kept; an add with no item creates a local item with `CLUB-<key>` |
| `change_named` | the change's name |
| `change_applied` `DONE` | POS id; the masked fields into the POS values (and tax group and unit for a local item, which stops being local); `last` = applied; free the change |
| `change_applied` `STILL_WAITING` | POS id; the change becomes a waiting update |
| `change_failed` | state failed, the reason |
| `rejected` | `n_rejected` + 1, saturating |
| `category_set` | the slot's order, stand, stand name, `EXTRAS`, `STAND_CUT`; set `LISTED`, clear `GONE`; no slot: `n_unapplied` |
| `category_gone` | set `GONE`, free the category change |
| `category_change_set` | write the change (waiting, reason cleared); an add with a local ref and no slot takes a free slot as a local category (none: `n_unapplied`); move `next_change` and `next_key` |
| `category_applied` | a local slot takes the outside id, and item changes naming the local ref take it too; `DONE`: name (clears `NAME_CUT`) and order into the POS values, an add also resets order, stand and listing, then the change is freed; `STILL_WAITING`: the change becomes a waiting update |
| `category_failed` | state failed, the reason |
| `category_dropped` / `group_dropped` | free the slot and zero its entry |

A fact with no room counts `n_unapplied`. Applying a state fact twice gives the bytes of applying it once, and the
facts of a run folded into a zeroed slice give the same bytes.

## The view and the selectors

`pos_view` starts from the POS values. A waiting change, or any change of a local item, overlays the fields in its
mask (a name clears `NAME_CUT`, a group gives the single group and clears `GROUPS_CUT`); a local item also takes the
tax group and unit of its change. A failed update is not overlaid. `sale` is deleted, gone, retired or on; `sync` is
waiting, failed with its reason, on the POS (no change, on sale or retired) or none.

Case folding maps ASCII A-Z and Cyrillic U+0400..U+042F to lower case and keeps the byte length; every other code
point compares exactly. `pos_list` orders by the name of the first group (items without a group last), then the
name, then the key; `pos_group_list` lists every slot (local and gone ones too) by view name, then ref.

The view of a category: its name is `want_name` while a change with `NAME` waits or while it is local, else the POS
name (`NAME_CUT` only when not overlaid); its order is `want_order` likewise (0 for a local add without `ORDER`), else
the listed order, known only when local, overlaid or listed; its stand is known only when listed; sync is waiting,
failed, on the POS (listed, not gone, no change) or none; counts are the items not gone whose view groups hold it.
`pos_group_name`, `pos_group_by_name` (gone ones skipped) and `pos_group_info` use the view name.

`pos_category_push` gives the adapter the change to push: the group (0 for an add), the name and order to send back
(an update sends every value, so unrequested fields come from the POS values) and whether it is pushable: waiting, and
an add, or an update of a listed, not gone category without `EXTRAS` whose name is requested or not cut.
`pos_category_next_waiting` is the lowest pushable change above `after`. `pos_next_waiting` skips product changes
whose group is a local ref, so a category add is pushed before the products that need it. NULL catalogs, NULL outputs, keys and ids of 0 and a `cap` of
0 give false, 0 or the empty string.

## Readings of the contract

- The duplicate check of a change looks at the item as it would be after the merge (the POS values with the merged
  change on top), so the fields of an earlier failed change count too; a result that is not on sale never clashes.
- `change_set` is applied whole or not at all: with no change slot, or no item slot for a new add, the fold counts
  `n_unapplied` and writes nothing.
- `change_applied` from `change_done` carries the pushed rev; from a bind, the change's current rev.
- A new put with `next_key` at `UINT32_MAX` is `ITEMS_FULL`, and a new change with `next_change` at `UINT32_MAX` is
  `CHANGES_FULL`, so a counter never wraps.
- `change_named` and `change_failed` for an unknown change, and `change_applied` whose key is not the change's, change
  nothing.
- `pos_group_info.flags` drops `NAME_CUT` while the view name is overlaid, so it matches the name it returns.
- A category's item counts skip items flagged gone, also a deleted one.
- Rejections of category commands: `other` is the category concerned (the clashing one for `DUPLICATE_NAME`), `pos_id`
  the outside id of a put or a done; `put_group` keeps `pos_id` 0 as before.
- `category_applied` for a local slot with an id of 0, a local id or an id another slot holds changes nothing.

## Tests

`catalog_layout_test` (sizes, offsets, type table, module, wiring), `catalog_fold_test` (each fact and outcome,
`n_unapplied`, idempotence), `catalog_pull_test` and `catalog_add_test` and `catalog_change_test` (each command,
every rejection reason, accepted paths), `catalog_view_test` (overlay, selectors, case folding),
`catalog_capacity_test` (the last free slot, then full), `catalog_scenario_test` (pulls interleaved with changes,
replay) and `catalog_rx_test` (the real `lib/rt/rx` runtime built from `catalog_module`, `RX_VERSIONS_BY_CALL`).

Categories: `catalog_category_test` (the group list and the changed product commands), `catalog_category_request_test`
and `catalog_category_outcome_test` (every rejection in check order, merges, outcomes, discard),
`catalog_category_fold_test` (each fact, `n_unapplied`, twice gives once), `catalog_category_view_test` (view, push,
selectors), `catalog_category_capacity_test` (64 slots, eviction, counters), `catalog_category_scenario_test` (lists
interleaved with changes, replay), `catalog_category_rx_test` (the real runtime) and `catalog_compat_test` (a log of
the facts written before categories replays to the same views, and the first group list after it adds only listings).
