# catalog: the bar and door menu of the POS

The state module of the `pos` subsystem. It mirrors the items and groups of the venue's point-of-sale system (the
POS), records the changes asked for from chat until the POS has them, and shows the mirror with the waiting changes
on top. Pure: no allocation, no statics that change, no recursion, no I/O. The contract is
`plan/wave2/pos.md`; `plan/wave2.md` section 11 wins where they differ.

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

`catalog_module`: fold `pos_fold` on `CLUB_SLICE_POS` (the eleven facts); reactor `pos_react`, rank
`CLUB_RANK_DOMAIN`, the eight commands in, reads `CLUB_SLICE_POS`, emits the eleven facts, `max_emit` 8. With
`pos_types` it validates with depth 2 and fan-out 8. Slices `CLUB_SLICE_POS + 1 .. + 3` are unused.

Payload layouts and offsets are pinned by `_Static_assert` in `catalog.h` and by `catalog_layout_test`.
Little-endian, no implicit padding, `reserved` zero, text UTF-8 and NUL-padded (a full field has no terminator).

Flags (`POS_FLAG_*`): `NAME_CUT` 1, `INV_CUT` 2, `GROUPS_CUT` 4, `GONE` 8, `PULLED` 16, `LOCAL` 32, `OUTSIDE` 128
(facts only). Fields of a change (`POS_FIELD_*`): `NAME` 1, `PRICE` 2, `GROUP` 4, `SALES` 8.

## The slice

One `pos_slice_t` of 104,480 bytes; a zeroed slice is the empty catalog.

| Part | Entry | Capacity | Bytes |
|---|---|---|---|
| `items` | `pos_item_t`, key 0 = free | `POS_ITEMS_CAP` 512 | 61,440 |
| `groups` | `pos_group_t`, id 0 = free | `POS_GROUPS_CAP` 64 | 4,096 |
| `changes` | `pos_change_t`, id 0 = free | `POS_CHANGES_CAP` 256 | 38,912 |
| counters | `next_key`, `next_change`, `n_items`, `n_groups`, `n_changes`, `n_rejected`, `n_unapplied` | | 32 |

Full: a new item (a put or an add) evicts the gone item with the lowest key (`pos.item_dropped`), else
`ITEMS_FULL`; a new group evicts the lowest group id no item and no change names (`pos.group_dropped`), else
`GROUPS_FULL`; a change for an item without one is `CHANGES_FULL` when 256 are held. A key or change counter at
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

A fact with no room counts `n_unapplied`. Applying a state fact twice gives the bytes of applying it once, and the
facts of a run folded into a zeroed slice give the same bytes.

## The view and the selectors

`pos_view` starts from the POS values. A waiting change, or any change of a local item, overlays the fields in its
mask (a name clears `NAME_CUT`, a group gives the single group and clears `GROUPS_CUT`); a local item also takes the
tax group and unit of its change. A failed update is not overlaid. `sale` is deleted, gone, retired or on; `sync` is
waiting, failed with its reason, on the POS (no change, on sale or retired) or none.

Case folding maps ASCII A-Z and Cyrillic U+0400..U+042F to lower case and keeps the byte length; every other code
point compares exactly. `pos_list` orders by the name of the first group (items without a group last), then the
name, then the key; `pos_group_list` by name, then id. NULL catalogs, NULL outputs, keys and ids of 0 and a `cap` of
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

## Tests

`catalog_layout_test` (sizes, offsets, type table, module, wiring), `catalog_fold_test` (each fact and outcome,
`n_unapplied`, idempotence), `catalog_pull_test` and `catalog_add_test` and `catalog_change_test` (each command,
every rejection reason, accepted paths), `catalog_view_test` (overlay, selectors, case folding),
`catalog_capacity_test` (the last free slot, then full), `catalog_scenario_test` (pulls interleaved with changes,
replay) and `catalog_rx_test` (the real `lib/rt/rx` runtime built from `catalog_module`, `RX_VERSIONS_BY_CALL`).
