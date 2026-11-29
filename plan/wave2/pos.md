# Wave 2 contract: `pos` (the bar and door menu)

*2026-11-29 · task T200-pos · binds `systems/club/pos/catalog` and `systems/club/pos/postool`*

## 1. Purpose and scope

The menu of the bar and the door lives in the venue's point-of-sale system (the POS). `catalog` mirrors its items
and groups and records changes asked for from chat; `postool` lets staff read the menu and ask for changes. An
adapter (designed later, by someone else) pulls the menu into `catalog` and pushes the waiting changes back.

Out of scope: creating, renaming, removing or ordering categories (the POS has no call for it, section 13); per-store
prices, barcodes, supplements, refunds, stock; anything about receipts or sales; which register (door or bar) sells
an item: the POS has no such property, the door's items are a category like any other, and no field is invented.

Everything below is fixed: names, ids, layouts, rules, texts. The public headers
`systems/club/pos/catalog/catalog.h` and `systems/club/pos/postool/postool.h` are the code form of this file.

## 2. Identity

| Word | Meaning |
|---|---|
| **POS id** | The outside item id (`SaleItemID`), a `uint32_t`, never 0. Stored in `pos_id`. 0 means "not on the POS yet". |
| **key** | The catalog's own number for an item, `uint32_t`, from 1, never reused, never changes. Every item has one: a pulled item gets the next key when first seen, an item added here gets it at the request. |
| **product id** (tool text) | `<POS id>` (for example `17`) when the item has a POS id, otherwise `new-<key>` (for example `new-231`). Both forms are accepted for the life of the item: `new-231` still works after the POS has given the item id 240. |
| **inventory number** | The POS's required, unique, never-changed text (`SaleItemInventoryID`, at most 20 characters). Stored as up to `POS_INV_BYTES` = 20 bytes. For an item added here it is `CLUB-<key>` (section 6.7), which also serves as the idempotency key of the add. |
| **group** | A POS item group (a "category" in the tools), `uint32_t` outside id, never 0. |
| **change** | One record of what was asked here for one item and is not yet on the POS. `uint32_t` id from 1, never reused. `rev` counts the merges into it, from 1. |

Payloads carry `uint32_t` ids, never 16-byte ids. If another subsystem needs a 16-byte id of a POS item it is
`club_id_from_u32(pos_id)`; keys never leave this subsystem except as the `new-<key>` text.

## 3. Event types

Version 1, rank 0 for every row. Commands are `EV_EPHEMERAL`, facts `EV_DURABLE`. There are no signals.

| id | name | kind | payload | bytes | emitted by | consumed by |
|---|---|---|---|---|---|---|
| 0x0700 | `pos.put_item` | command | `pos_put_item_t` | 64 | adapter `parse` | `pos_react` |
| 0x0701 | `pos.put_item_name` | command | `pos_put_name_t` | 64 | adapter `parse` | `pos_react` |
| 0x0702 | `pos.put_group` | command | `pos_group_t` | 64 | adapter `parse` | `pos_react` |
| 0x0703 | `pos.pull_complete` | command | `pos_pull_complete_t` | 8 | adapter `parse` | `pos_react` |
| 0x0704 | `pos.change_done` | command | `pos_change_done_t` | 16 | adapter `parse` | `pos_react` |
| 0x0705 | `pos.change_refused` | command | `pos_failure_t` | 72 | adapter `parse` | `pos_react` |
| 0x0706 | `pos.request_add` | command | `pos_request_add_t` | 72 | `postool` | `pos_react` |
| 0x0707 | `pos.request_change` | command | `pos_request_change_t` | 72 | `postool` | `pos_react` |
| 0x0740 | `pos.item_set` | fact | `pos_item_set_t` | 64 | `pos_react` | `pos_fold` |
| 0x0741 | `pos.item_named` | fact | `pos_item_named_t` | 64 | `pos_react` | `pos_fold` |
| 0x0742 | `pos.item_gone` | fact | `pos_key_t` | 8 | `pos_react` | `pos_fold` |
| 0x0743 | `pos.item_dropped` | fact | `pos_key_t` | 8 | `pos_react` | `pos_fold` |
| 0x0744 | `pos.group_set` | fact | `pos_group_t` | 64 | `pos_react` | `pos_fold` |
| 0x0745 | `pos.group_dropped` | fact | `pos_group_id_t` | 8 | `pos_react` | `pos_fold` |
| 0x0746 | `pos.change_set` | fact | `pos_change_set_t` | 32 | `pos_react` | `pos_fold` |
| 0x0747 | `pos.change_named` | fact | `pos_change_named_t` | 64 | `pos_react` | `pos_fold` |
| 0x0748 | `pos.change_applied` | fact | `pos_change_applied_t` | 24 | `pos_react` | `pos_fold` |
| 0x0749 | `pos.change_failed` | fact | `pos_failure_t` | 72 | `pos_react` | `pos_fold` |
| 0x074A | `pos.rejected` | fact | `pos_rejected_t` | 24 | `pos_react` | `pos_fold` |

Wiring (`catalog_module`): one fold `pos_fold` on slice `CLUB_SLICE_POS` (`sizeof(pos_slice_t)` bytes, `in` = the
eleven facts); one reactor `pos_react`, rank `CLUB_RANK_DOMAIN`, `in` = the eight commands, `reads` =
{`CLUB_SLICE_POS`}, `emits` = the eleven facts, `max_emit` = `POS_MAX_EMIT` = 8. Depth 2, fan-out 8. Slices
`CLUB_SLICE_POS + 1 .. + 3` stay unused. `pos_type(id)` returns the row of `pos_types` for an id, NULL otherwise.

## 4. Payloads

Layouts, offsets and sizes are in `catalog.h` and pinned there. Little-endian, no implicit padding. Every `reserved`
field is zero. Text fields are UTF-8, NUL-padded; a full field has no terminator.

**Valid text** (used below): the bytes before the first NUL are strict UTF-8 (no overlong form, no surrogate,
nothing above U+10FFFF) and every byte after the first NUL is NUL. **Request name**: valid text, not empty, no byte
below 0x20 and no 0x7F, first and last byte not a space (0x20).

**Flags** (`POS_FLAG_*`, one set of bit values for every flags byte): `NAME_CUT` 1 (the POS name was longer than 56
bytes and is kept cut), `INV_CUT` 2 (the inventory number was longer than 20 bytes and is kept cut), `GROUPS_CUT` 4
(the POS item has more than 4 groups; the first 4 are kept), `GONE` 8, `PULLED` 16 (seen in at least one put),
`LOCAL` 32 (no POS values known yet: an add not yet applied), `OUTSIDE` 128 (in a fact only: the change came from the
POS itself). Allowed per field: `pos_put_item_t.flags` INV_CUT, GROUPS_CUT; `pos_put_name_t.flags` NAME_CUT;
`pos_group_t.flags` NAME_CUT; `pos_item_set_t.flags` INV_CUT, GROUPS_CUT, OUTSIDE; `pos_item_named_t.flags`
NAME_CUT, OUTSIDE.

**Fields** (`POS_FIELD_*`, the mask of a change): `NAME` 1, `PRICE` 2, `GROUP` 4, `SALES` 8 (the "sales forbidden"
flag, `forbid`); `POS_FIELDS_ALL` 15.

| Payload | Fields |
|---|---|
| `pos_put_item_t` | `pos_id`; `prev_pos_id` (POS id of the previous put of the same pull, 0 for the first; section 6.2); `price_cents` (with VAT); `tax_group`; `unit`; `groups[4]` and `n_groups` 0..4 (ids in POS order, unused entries 0); `status` 0 normal, 1 deleted; `forbid` 0/1; `flags`; `inv[20]`. |
| `pos_item_set_t` | as `pos_put_item_t` with `key` in place of `prev_pos_id` (first field `key`, then `pos_id`). |
| `pos_put_name_t` / `pos_item_named_t` | `pos_id` / `key`; `flags`; `name[56]`. |
| `pos_group_t` | `group`; `flags`; `name[56]`. Command, fact and slice entry. |
| `pos_pull_complete_t` | `last_pos_id` (the largest POS id put in this pull); `count` (items put in this pull). |
| `pos_key_t` / `pos_group_id_t` | `key` / `group`. |
| `pos_change_done_t` | `change`, `rev` (the rev that was pushed), `pos_id` (the POS id the POS gave, for an add; 0 or the item's POS id for an update). |
| `pos_failure_t` | `change`, `rev`, `reason[64]` (the POS's error message, cut by the adapter on a character boundary). |
| `pos_request_add_t` | `price_cents`; `group`; `tax_group` and `unit` (0 = take the default, section 6.6); `name[56]`. |
| `pos_request_change_t` | `key`; `price_cents`; `group`; `mask`; `forbid`; `name[56]`. Fields outside `mask` are zero. |
| `pos_change_set_t` | `change`, `rev`, `key`, `price_cents`, `group`, `tax_group`, `unit`, `kind` (`POS_CHANGE_ADD` 1, `POS_CHANGE_UPDATE` 2), `mask`, `forbid`. The full requested state after the merge. |
| `pos_change_named_t` | `change`; `name[56]`. |
| `pos_change_applied_t` | `change`, `rev`, `key`, `pos_id`, `outcome` (`POS_APPLIED_DONE` 1: the change is on the POS and ends; `POS_APPLIED_STILL_WAITING` 2: the item now has its POS id but the change stays waiting, as an update). |
| `pos_rejected_t` | `command` (the type id), `reason` (`POS_REJECT_*`), `key`, `other`, `change`, `pos_id` (section 6.10). |

## 5. The slice

One slice, `pos_slice_t`, id `CLUB_SLICE_POS`, 104,480 bytes (102 KiB, under the 256 KiB guidance; names are 56-byte
button labels, not long text, so they stay inline). A zeroed slice is the empty catalog. Only payload layouts are
promised; other modules read the slice only through the selectors of section 8.

| Part | Entry | Capacity | Bytes |
|---|---|---|---|
| `items` | `pos_item_t` (120 B): key (0 = free slot), POS id, the POS values (price, tax group, unit, groups, status, forbid, inventory number, name), flags, `last` (`POS_LAST_NONE`, `APPLIED` = the last change made here reached the POS, `OUTSIDE` = the POS changed it on its own since) | `POS_ITEMS_CAP` 512 | 61,440 |
| `groups` | `pos_group_t` (64 B), id 0 = free | `POS_GROUPS_CAP` 64 | 4,096 |
| `changes` | `pos_change_t` (152 B): id (0 = free), rev, key, requested values, kind, state (`POS_STATE_WAITING` 1, `POS_STATE_FAILED` 2), mask, forbid, requested name, failure reason | `POS_CHANGES_CAP` 256 | 38,912 |
| counters | `next_key`, `next_change`, `n_items`, `n_groups`, `n_changes`, `n_rejected` (rejections, saturating), `n_unapplied` (facts the fold had no room for; unreachable in normal operation) | | 32 |

Assumptions: 216 items and 23 groups today, deleted items included (the POS keeps them, and their inventory numbers
stay taken). Custom items are added a few times a month (about 50 a year), so 512 lasts more than five years; a
group count near 64 is not expected. At most one change per item, and changes end within minutes, so 256 is far
more than needed; it bounds failed changes nobody retries.

Full: an item put or an add when 512 items are held first evicts the gone item with the lowest key (gone items have
no change, 6.4) with `pos.item_dropped`; with no gone item it is rejected `ITEMS_FULL`. A group put when 64 groups are
held evicts the lowest group id that no item (its POS groups) and no change references, with `pos.group_dropped`;
otherwise `GROUPS_FULL`. A change request for an item without a change when 256 changes are held is rejected
`CHANGES_FULL`; the tool says how to free one (get_product_change, retry or retire failed ones).

**Names.** `POS_NAME_BYTES` = 56: 28 Cyrillic or 56 Latin letters, enough for a button label, and the size that lets
an add request fit one payload. A longer POS name is kept cut on a character boundary by the adapter with `NAME_CUT`
set; the item is never refused for it. The tools show it with `| name shortened`. A cut name is never sent back:
changes carry only the fields in their mask, so the POS keeps its long name until someone renames the item here.
Group names follow the same rule. Inventory numbers over 20 bytes (possible with Cyrillic) are kept cut with
`INV_CUT`; a cut number never matches anything (6.2, 6.7).

## 6. The reactor

`pos_react` reads `slices[0]` (the catalog). Every emitted event copies `corr` and `mono_ms` from the command. A
command whose `ev_get` fails (wrong version or size), a non-command type and NULL arguments yield nothing. Checks run
in the order listed; the first failure emits one `pos.rejected` and nothing else (except the gone facts of 6.2, which
are emitted before a put's rejection). An adapter command that changes nothing yields nothing (as `cal` does); this
is not a refusal. A tool request that would change nothing is rejected `NO_CHANGE`, so the tool can say so.

Shared definitions:

- **find by POS id**: the item with that `pos_id`. **find by key**: the item with that key.
- **the change of an item**: the change whose `key` is the item's key (at most one).
- **waiting-covered field**: a field in the mask of the item's change while that change is WAITING.
- **view**: section 7. **fold-equal**: equal after case folding (7.3).

### 6.1 `pos.put_item`

1. `BAD_COMMAND`: `pos_id` 0; `n_groups` > 4; a group id 0 below `n_groups` or non-zero at or above it; `status` > 1;
   `forbid` > 1; a flag other than INV_CUT, GROUPS_CUT; `reserved` not zero; `inv` not valid text.
2. Gone facts for the gap (6.2), at most `POS_GONE_PER_PUT` = 6.
3. Match, in this order:
   - **by POS id** (item E). Nothing more when E is not LOCAL, is PULLED, is not GONE and every value (price, tax
     group, unit, groups and their count, status, forbid, inventory number, INV_CUT, GROUPS_CUT) is equal. Otherwise
     `pos.item_set` with E's key; `OUTSIDE` is set when E is not LOCAL, was PULLED, and a differing value is not
     waiting-covered (price by PRICE, groups by GROUP, forbid by SALES; tax group, unit, status and inventory number
     are never covered).
   - **bind**: no item has the POS id, the put's INV_CUT is clear, and a LOCAL item with POS id 0 has an inventory
     number equal to the put's (ASCII letters compared case-insensitively, other bytes exactly). This is an add of
     ours that reached the POS without a reply (a timeout). Emit `pos.item_set` with that item's key (OUTSIDE clear),
     then `pos.change_applied` with outcome `STILL_WAITING`, its change, the change's current rev, the key and the POS
     id: the change goes on as an update and pushes the requested values again (harmless when equal).
   - **new**: `pos.item_set` with key `max(next_key, 1)`, OUTSIDE clear; when 512 items are held, first evict (5) or
     reject `ITEMS_FULL`.

### 6.2 Gone: items that left the POS

The POS soft-deletes (status deleted, still listed), so an item truly leaving the list is rare. The adapter puts the
items of one pull in strictly ascending POS id and names the previous POS id of the same pull in `prev_pos_id`
(0 for the first). On a put with POS id X and `prev_pos_id` P < X, every item that is PULLED, not GONE, not LOCAL,
with P < `pos_id` < X was skipped by the pull: `pos.item_gone` for the lowest six of them by POS id. On P >= X nothing
is concluded (an adapter that cannot sort sends P = X). `pos.pull_complete` with `count` > 0 does the same for
`pos_id` > `last_pos_id`, at most `POS_GONE_PER_PULL` = 8; with `count` 0 it yields nothing (an empty list is
taken as a failed read, not an empty menu). Items beyond the per-command bound are caught by the next pull. A gone
item that is put again is no longer gone (6.1 emits `pos.item_set`). This costs no event for an unchanged item, which a
"seen in this pull" mark per item could not avoid.

### 6.3 `pos.put_item_name`, `pos.put_group`, `pos.pull_complete`

`pos.put_item_name`: 1. `BAD_COMMAND`: `pos_id` 0, a flag other than NAME_CUT, `reserved` not zero. 2. `BAD_NAME`: not
valid text (an empty name is accepted). 3. `UNKNOWN_ITEM`: no item with that POS id (the adapter puts the item
before its name). Then nothing when name bytes and NAME_CUT are equal; otherwise `pos.item_named` with the item's key,
OUTSIDE set when the stored name is not empty, the item is not LOCAL and NAME is not waiting-covered.

`pos.put_group`: 1. `BAD_COMMAND`: `group` 0, a flag other than NAME_CUT, `reserved` not zero. 2. `BAD_NAME`: not
valid text. Then nothing when the stored group is byte-identical; otherwise `pos.group_set` (a new group when 64 are
held: evict (5) or reject `GROUPS_FULL`). The adapter puts each group seen on an item before the item.

`pos.pull_complete`: no rejection; 6.2.

### 6.4 `pos.change_done` and `pos.change_refused`

`pos.change_done`: 1. `BAD_COMMAND`: `change` 0, `rev` 0, `reserved` not zero. 2. `UNKNOWN_CHANGE`: no such change, or
it is not WAITING. 3. `STALE`: `rev` above the change's rev. 4. For kind ADD: `pos_id` 0 is `BAD_COMMAND`; another item
holding that POS id is `ID_TAKEN`. For kind UPDATE: `pos_id` other than 0 and the item's POS id is `BAD_COMMAND`.
Then `pos.change_applied` with the POS id (the given one for an add, the item's for an update) and outcome `DONE`
when `rev` equals the change's rev, `STILL_WAITING` when it is lower (the change was merged while the push was on its
way; the newer values still have to go).

`pos.change_refused`: 1. `BAD_COMMAND`: `change` 0, `rev` 0. 2. `UNKNOWN_CHANGE`: no such change, or not WAITING.
3. `STALE`: `rev` not equal to the change's rev (a newer merge will be pushed anyway). Then `pos.change_failed`; a
reason that is not valid text is replaced by an all-zero reason (shown as "no reason given"), so a failure is never lost.

### 6.5 `pos.request_add`

1. `BAD_NAME`: not a request name. 2. `BAD_PRICE`: `price_cents` < 0 or > `POS_PRICE_MAX_CENTS` (100,000 = 1,000.00
EUR). 3. `UNKNOWN_GROUP`: the group is not in the slice. 4. `UNKNOWN_TAX_GROUP`: `tax_group` not 0 and not in use
(6.6). 5. `UNKNOWN_UNIT`: likewise for `unit`. 6. `NO_DEFAULTS`: `tax_group` or `unit` is 0 and the group has no
default source (6.6). 7. `DUPLICATE_NAME` (6.8, with group set {group}). 8. `ITEMS_FULL` (after eviction, 5).
9. `CHANGES_FULL`. Then: [`pos.item_dropped` for the evicted item], `pos.change_set` (change `max(next_change, 1)`,
rev 1, key from 6.7, kind ADD, mask ALL, forbid 0, price, group, tax group and unit with defaults filled in),
`pos.change_named`.

### 6.6 Defaults for an add

The **default source** of group g: among items with a POS id, LOCAL clear, status normal, not GONE, whose POS groups
contain g, the one with the highest POS id among those with forbid 0, or if there is none, the one with the highest
POS id among those with forbid 1. Its tax group and unit fill whichever of `tax_group` and `unit` is 0; a given value
is kept. A tax group is **in use** when an item with a POS id and LOCAL clear (any status) has it; likewise a unit.
The newest item is taken because it best reflects how the venue sets up items today.

### 6.7 The key and the inventory number of an add

k starts at `max(next_key, 1)`. While `CLUB-<k>` (decimal, no leading zeros) equals the inventory number of any held
item, of any state (ASCII letters case-insensitively, other bytes exactly; a cut number never matches), k grows by 1.
At most 512 numbers are held, so at most 513 candidates are tried. The fold stores `CLUB-<k>` as the new item's
inventory number. Waiting adds hold distinct keys, so their numbers differ; a collision with a POS item that appears
later is handled by binding (6.1). `next_key` at `UINT32_MAX` is rejected `ITEMS_FULL`.

### 6.8 Duplicate names

Refused, not warned: two buttons with one name in one category confuse the barmen, and the model can pick another
name. For a subject S (none for an add) with resulting name N, resulting groups G and resulting forbid 0: a clash is
any item X other than S whose view is on sale, whose view groups meet G and whose view name is fold-equal to N.
`other` is the lowest clashing key. Items already duplicated on the POS do not block changes of price only.

### 6.9 `pos.request_change`

1. `BAD_COMMAND`: `mask` 0 or with bits above 15; `forbid` > 1; `reserved` not zero; a field outside `mask` not zero.
2. `UNKNOWN_ITEM`: no item with that key. 3. `NOT_ON_POS`: the item's status is deleted or it is GONE. 4. **Discard**:
the item's change is a FAILED add and the request is `mask` SALES with `forbid` 1: emit `pos.item_dropped` (the add
never reached the POS; it and its change go). 5. `BAD_NAME` (NAME in mask, not a request name). 6. `BAD_PRICE` (PRICE).
7. `UNKNOWN_GROUP` (GROUP). 8. `NO_CHANGE`: the item has no change or a WAITING one, and every requested field equals
its view (NAME by bytes; PRICE; GROUP: the view has exactly that one group; SALES: retired iff `forbid` 1). With a
FAILED change this check is skipped: any request is a retry. 9. `DUPLICATE_NAME` (6.8), only when the mask has NAME or
GROUP, or SALES with `forbid` 0. 10. `CHANGES_FULL`: the item has no change and 256 are held.

Then **merge**: with no change, a new one (id `max(next_change, 1)`, rev 1, kind UPDATE, mask = the request's, values
= the request's, tax group and unit 0); with a change (waiting or failed), the same id, rev + 1, the same kind, mask =
old | request, the request's values for its fields and the old ones for the rest. Emit `pos.change_set`, and
`pos.change_named` when the request has NAME. A request on a waiting add merges into the add (a retire of a waiting
add makes the add go out with "sales forbidden").

**Why one change per item.** The POS update call takes absolute values, so only the latest requested values matter;
pushing every intermediate state would spend calls against the POS's 20 calls per 5 s. One record per item keeps the
view a single overlay and bounds the capacity by items. `rev` keeps a push in flight safe: a reply for an older rev
leaves the change waiting (6.4).

### 6.10 Rejections

`pos.rejected` fields: `command` = the command type; `key` = the item concerned (request_change's key, the matched
item of a put, the item of a change), else 0; `other` = the clashing key for DUPLICATE_NAME, the group id for a
`pos.put_group` rejection, else 0; `change` = the change concerned, else 0; `pos_id` = the command's POS id, else 0.

| code | reason | commands |
|---|---|---|
| 1 | `ITEMS_FULL` | put_item, request_add |
| 2 | `GROUPS_FULL` | put_group |
| 3 | `CHANGES_FULL` | request_add, request_change |
| 4 | `BAD_COMMAND` | every adapter command, request_change |
| 5 | `BAD_NAME` | put_item_name, put_group, request_add, request_change |
| 6 | `BAD_PRICE` | request_add, request_change |
| 7 | `UNKNOWN_ITEM` | put_item_name, request_change |
| 8 | `UNKNOWN_GROUP` | request_add, request_change |
| 9 | `UNKNOWN_TAX_GROUP` | request_add |
| 10 | `UNKNOWN_UNIT` | request_add |
| 11 | `NO_DEFAULTS` | request_add |
| 12 | `DUPLICATE_NAME` | request_add, request_change |
| 13 | `NOT_ON_POS` | request_change |
| 14 | `NO_CHANGE` | request_change |
| 15 | `UNKNOWN_CHANGE` | change_done, change_refused |
| 16 | `STALE` | change_done, change_refused |
| 17 | `ID_TAKEN` | change_done |

Most events per command: put_item 8 (6 gone + item_set + change_applied, or 6 gone + item_dropped + item_set, or 6
gone + rejected), pull_complete 8, request_add 3, request_change 2, the rest 1 (put_group 2).

## 7. Folds, the view and case folding

### 7.1 `pos_fold`

Facts only; other types, wrong versions and NULL arguments change nothing; the fold never fails.

| fact | effect |
|---|---|
| `item_set` | Find by key or take a free slot (none: `n_unapplied` + 1, stop). Write POS id, price, tax group, unit, groups, count, status, forbid, inventory number; INV_CUT and GROUPS_CUT from the fact; clear GONE and LOCAL; set PULLED; keep name and NAME_CUT. OUTSIDE: `last` = OUTSIDE. Status deleted: free the item's change. `next_key` = max(`next_key`, key + 1). |
| `item_named` | Find by key (none: `n_unapplied` + 1). Name and NAME_CUT from the fact. OUTSIDE: `last` = OUTSIDE. |
| `item_gone` | Set GONE; free the item's change. |
| `item_dropped` | Free the item and its change. |
| `group_set` / `group_dropped` | Write the group (find by id or a free slot; none: `n_unapplied` + 1) / free it. |
| `change_set` | Find the change by id or take a free slot (none: `n_unapplied` + 1). Write the fields, state WAITING, clear the reason; a new record has an empty name. Kind ADD with no item of that key: create the item: key, POS id 0, flags LOCAL, status normal, inventory number `CLUB-<key>`, all else zero (no slot: `n_unapplied` + 1). `next_change` = max(`next_change`, change + 1); `next_key` likewise. |
| `change_named` | The change's name. |
| `change_applied` DONE | Item: POS id from the fact; copy the change's masked fields into the POS values (NAME clears NAME_CUT, GROUP sets the single group and clears GROUPS_CUT); if LOCAL also tax group and unit, then clear LOCAL; `last` = APPLIED. Free the change. |
| `change_applied` STILL_WAITING | Item: POS id from the fact. Change: kind UPDATE, state WAITING, reason cleared. |
| `change_failed` | Change: state FAILED, reason from the fact. |
| `rejected` | `n_rejected` + 1, saturating. |

`n_items`, `n_groups` and `n_changes` count used slots. State facts are idempotent: applied twice, the slice is
byte-identical to once. Replaying the facts a run produced into a zeroed slice gives the same bytes.

### 7.2 The view (`pos_view`)

For item I with change C:

- Start from I's POS values (name, NAME_CUT, INV_CUT, GROUPS_CUT included).
- **Overlay** when C exists and is WAITING, or I is LOCAL: each field in C's mask replaces the POS value (NAME clears
  NAME_CUT; GROUP gives the single group C.group and clears GROUPS_CUT; SALES gives forbid); if I is LOCAL, tax group
  and unit come from C. A failed update is not overlaid: the view shows what the POS has.
- `sale`: status deleted → `POS_SALE_DELETED`; GONE → `GONE`; forbid → `RETIRED`; else `ON`.
- `sync`: C WAITING → `POS_SYNC_WAITING`; C FAILED → `FAILED` with `reason`; no C → `ON_POS` when sale is ON or
  RETIRED, else `NONE`.
- `change` = C's id or 0; `last`, `pos_id`, `inv` from I. Strings point into the slice (valid until the next fold).

So a waiting change beats the mirror, field by field; a POS value that differs with no waiting change for that field
is taken and recorded (`last` = OUTSIDE).

### 7.3 Case folding

Search and name comparison fold ASCII A-Z to a-z and the Cyrillic capitals U+0400..U+040F to U+0450..U+045F and
U+0410..U+042F to U+0430..U+044F; every other code point compares exactly. This covers Bulgarian and English names;
it is not full Unicode folding (Greek, Latin with accents and the rest compare exactly). Folding keeps the byte
length, so it works in place on 56-byte buffers.

## 8. Selectors

All take `const pos_slice_t *catalog`. A NULL catalog, a NULL out pointer, a key or id of 0, or `cap` 0 give
`false`, 0 or the empty string, and write nothing.

| function | returns |
|---|---|
| `pos_menu_read(catalog)` | true when at least one item is PULLED. |
| `pos_key_of_pos_id(catalog, pos_id)` | the key of the item with that POS id, else 0. |
| `pos_view(catalog, key, out)` | the view (7.2) of the item with that key; false if none. |
| `pos_list(catalog, query, keys, cap)` | keys of the matching items, at most `cap`, in order: name of the view's first group (bytes; items without a group last), then view name (bytes), then key. Match: `query->group` 0 or among the view groups; `search` empty or a fold-equal substring of the view name; sale ON, or any sale when `include_retired`. A NULL query is all on-sale items. |
| `pos_group_name(catalog, group)` | the group's name, empty if unknown. |
| `pos_group_by_name(catalog, name)` | the lowest group id whose name is fold-equal to `name`, else 0. |
| `pos_group_info(catalog, group, out)` | id, name, flags, `on_sale` and `retired` = items whose view groups contain it with that sale state, and the defaults of 6.6 (0 and 0 when there is no default source); false if unknown. |
| `pos_group_list(catalog, groups, cap)` | group ids ordered by name (bytes), then id. |
| `pos_change_of(catalog, key, out)` | the change of that item. |
| `pos_change_get(catalog, change, out)` | the change with that id. |
| `pos_next_waiting(catalog, after)` | the lowest WAITING change id above `after`, else 0. |
| `pos_changes(catalog, changes, cap)` | ids of all changes, waiting and failed, ascending. |
| `pos_change_counts(catalog, waiting, failed)` | the two counts (0 and 0 for a NULL catalog). |

`pos_change_info_t`: `change`, `rev`, `key`, `kind`, `state`, `mask`, the requested `price_cents`, `group`, `forbid`,
`tax_group` and `unit` (non-zero only for an add, or an add turned update), `name` (empty when NAME is not in the
mask), `pos_id` (the item's; 0 for an add not yet on the POS), `inv` (the item's inventory number) and `reason`.

## 9. Change lifecycle

| state | input | facts | next |
|---|---|---|---|
| none | request_add / request_change accepted | change_set (+ change_named) | WAITING (rev 1) |
| WAITING | request_change accepted (merge) | change_set (+ change_named) | WAITING (rev + 1) |
| WAITING | change_done, rev equal | change_applied DONE | none; item `last` = APPLIED |
| WAITING | change_done, rev lower | change_applied STILL_WAITING | WAITING (update) |
| WAITING | change_refused, rev equal | change_failed | FAILED |
| WAITING | change_refused, rev not equal | rejected STALE | WAITING |
| WAITING or FAILED add | put_item binds by inventory number | item_set, change_applied STILL_WAITING | WAITING (update) |
| FAILED | request_change accepted (retry; no NO_CHANGE check) | change_set (+ change_named) | WAITING (rev + 1) |
| FAILED add | retire (request_change SALES, forbid 1) | item_dropped | none; item gone too |
| FAILED | change_done / change_refused | rejected UNKNOWN_CHANGE | FAILED |
| any | the item turns deleted on the POS, or gone | item_set / item_gone | none |

## 10. Adapter-facing interface

This is everything the adapter designer builds on.

**Pull** (mirror in), one pull = the whole item list:

1. For every group seen on an item (id and name from the item's group fields), `pos.put_group` once per pull before
   the first item that names it. Names over 56 bytes cut on a character boundary, NAME_CUT set.
2. Items in strictly ascending POS id (sort the list by `SaleItemID`; if that cannot be guaranteed send
   `prev_pos_id` = `pos_id`, which turns gone detection off for that put). For each: `pos.put_item`, then
   `pos.put_item_name`. Deleted items are put too (status 1): their inventory numbers stay taken.
   - price: the sale price with VAT in cents, rounded half away from zero, clamped to the `int32_t` range;
   - groups: the first 4 ids in POS order, GROUPS_CUT if there were more; an ungrouped item has `n_groups` 0;
   - inventory number: cut to 20 bytes on a character boundary, INV_CUT if cut; name: cut to 56 bytes, NAME_CUT.
3. `pos.pull_complete` with the largest POS id put and the number of items put.
4. No push between the first page of a pull and its `pos.pull_complete`: an item read before a push would bring
   back its old values.

**Push** (changes out):

- `pos_next_waiting(catalog, after)` gives the next change id to push (oldest first; `after` lets the adapter skip a
  change it is backing off). `pos_change_get(catalog, change, &info)` gives every value for the call, and the `rev`
  being pushed. `build` should use the values of the rev it was asked for and fail if `info.rev` has moved on.
- kind ADD (`info.pos_id` 0): the add call with inventory number `info.inv`, name `info.name` (also as the name
  printed on the fiscal device), type product, measure unit `info.unit`, tax group `info.tax_group`, sale price
  `info.price_cents` as euro with VAT, sales forbidden `info.forbid`, groups `info.group`.
- kind UPDATE: the update call with `EditSaleItemID` = `info.pos_id` and only the fields in `info.mask`: NAME (name,
  and the fiscal device name), PRICE (sale price with VAT), GROUP (groups = `info.group`, replacing all), SALES (sales
  forbidden = `info.forbid`).

**Outcome**:

- success: `pos.change_done` with `change`, the pushed `rev` and, for an add, the POS id from the reply;
- the POS answered with an error: `pos.change_refused` with the message cut to 64 bytes on a character boundary;
- no answer, a timeout, a rate limit or an unreachable POS: nothing; push again later. For an add whose outcome is
  unknown, pull before pushing it again: if it did reach the POS, the pull binds it by its inventory number (6.1)
  and no duplicate is made. What the POS does with an existing inventory number is not known; do not rely on it.

**Status**: `pos_change_counts` fills `waiting_changes` and `failed_changes` of `club_sync_status_t`.

The adapter never needs another selector, and `catalog` needs nothing from the adapter.

## 11. Tools (`postool`)

`postool_toolset`: name `postool`, seven tools in the order below, `ctx_bytes` = `sizeof(postool_ctx_t)`. `bind`
copies `*env` into `postool_ctx_t.env` and returns true; false for a NULL argument. Each call reads the slice with
`club_slice(&ctx->env, CLUB_SLICE_POS)`; NULL gives the tool error `the catalog is not available`.

### 11.1 Common rules

- Arguments: `args` NULL is `{}`; anything else not an object (JSON null included) is `arguments must be an object`.
  A key not in the schema is `unknown argument; the arguments are <list>` with the tool's argument names in schema
  order joined as `a, b and c`. Then each argument in schema order, then the cross rules, then lookups in the
  catalog, then the command. A tool error sets `*is_error`; the call returns false only when `text` overflows.
- `product_id`: a string `<digits>` (1 to 10 digits, no leading 0, at most 4294967295: a POS id), a string
  `new-<digits>` (same digit rule: a key), or a JSON integer 1..4294967295 (a POS id). Otherwise `product_id must be
  an id from list_products, for example 17 or new-231`. A POS id with no item, or a key with no item: `unknown
  product_id; list_products shows the ids`.
- `category`: a string. First the lowest group whose name is fold-equal to it; else, if it is 1 to 10 digits, the
  group with that id. Otherwise `unknown category; list_categories shows them`.
- `name`: a string; leading and trailing ASCII whitespace is removed; then 1 to 56 bytes and no byte below 0x20 or
  0x7F, else `name must be 1 to 56 bytes of text (about 28 Cyrillic or 56 Latin letters) without control characters`.
- Prices: `price_eur` is a JSON string, or a JSON number by its source text (`json_number_text`), matching
  `[0-9]{1,4}(\.[0-9]{1,2})?` and at most 1000.00; cents = euro x 100 exactly (`6.5` and `"6.50"` are 650, `6` is
  600). Else `price_eur must be euro with at most two decimals, from 0 to 1000, for example 6.50`. `price_cents` is a
  JSON integer (source text `[0-9]{1,6}`) from 0 to 100000, else `price_cents must be whole cents from 0 to 100000,
  for example 650 for 6.50 EUR`. Both given: `give the price as price_eur or as price_cents, not both`. The two names
  carry the unit, so a model cannot pass cents where euro are meant without the name saying so.
- `tax_group`, `unit`: JSON integers 1..4294967295, else `tax_group must be a positive integer` / `unit must be a
  positive integer`.
- A write tool submits one command with `club_submit` (facts cap `POSTOOL_FACTS_CAP` = 8). A return other than
  `CLUB_SUBMIT_OK` is the tool error `the catalog could not record the request`. Then: `pos.rejected` → a refusal;
  `pos.change_set` → success, the item is the fact's key; `pos.item_dropped` of the subject → discarded; no fact →
  the tool error `the catalog did not answer the request`.
- Refusals set `*is_error` (the action did not happen) and are one line `Refused: ...` (11.3). "Unchanged" does not.

**Product line**: `<id> | <name> | <price> | <category> | <sale> | <sync>`, then ` | name shortened` when the view
name is cut.

- `<id>`: the POS id, or `new-<key>`. `<name>`: the view name, control bytes printed as spaces; empty: `(no name)`.
- `<price>`: `[-]<euro>.<cc> EUR`, euro without leading zeros (`0.50 EUR`, `12.00 EUR`, `-1.20 EUR`).
- `<category>`: the view groups' names in order joined by `, `; a group without a name `group <id>`; none: `no category`.
- `<sale>`: `on sale`, `retired`, `deleted on the POS`, `gone from the POS`.
- `<sync>`: `on the POS`, `change waiting`, `last change failed: <reason>` (empty reason: `no reason given`), or `-`.

**Requested fields** (get_product_change): for an add `add with name "<name>", category <category>, price <price>,
tax group <t>, unit <u>, inventory number <inv>`, plus `, off sale` when forbid is 1; for an update the mask fields in
the order `name "<name>"`, `category <category>`, `price <price>`, `off sale` / `back on sale`, joined by `, `.

**Size**: lines are written while the text stays within `POSTOOL_TEXT_BUDGET` = 24,000 bytes (the root's text
buffer is 32 KiB); then one last line `<m> more not shown; narrow the list with category or search.` (list_products)
or `<m> more not shown.` (get_product_change). A typical product line is about 80 bytes, so today's 216 fit.

### 11.2 The tools

Flags are the `mcp_tool_t.flags` of T201.

**`list_products`**, title `List products`, flags READ_ONLY | IDEMPOTENT. Description:

> Lists the products of the bar and door menu as the POS (the point-of-sale system) has them, with changes asked for
> here and not yet on the POS shown on top. One line per product: id | name | price including VAT | category | on
> sale or retired | sync state (on the POS, change waiting, or last change failed with the POS's reason). An id is a
> number (the POS id) or new-N for a product not yet on the POS; both work as product_id in the other tools. Retired
> products are listed only with include_retired. The door's entries are a category like the others. Changes nothing.

Schema:

```json
{"type":"object","properties":{"category":{"type":"string","description":"Only products of this category: its name or number as list_categories shows it; case does not matter."},"search":{"type":"string","description":"Only products whose name contains this text; case does not matter for Latin and Cyrillic letters."},"include_retired":{"type":"boolean","default":false,"description":"Also list retired products and products deleted or gone from the POS."}},"additionalProperties":false}
```

`search`: a string, trimmed, 1 to 56 bytes, else `search must be 1 to 56 bytes of text`. `include_retired`: a JSON
boolean, else `include_retired must be true or false`. Output: first line `<n> products.` (`1 product.`), n = all
matches; when n is 0 and `pos_menu_read` is false, `0 products. The POS menu has not been read yet.`; then the lines
in `pos_list` order.

```
3 products.
17 | Gin tonic | 6.50 EUR | Cocktails | on sale | on the POS
22 | Espresso | 2.00 EUR | Hot drinks | on sale | last change failed: Item is locked
new-231 | Лимонада | 4.00 EUR | Soft drinks | on sale | change waiting
```

**`list_categories`**, title `List categories`, flags READ_ONLY | IDEMPOTENT. Description:

> Lists the menu categories (the POS's item groups) with their numbers, how many products of each are on sale and
> retired, and the tax group and unit a new product of that category gets unless add_product is told otherwise.
> Categories cannot be added, renamed or removed here; that is done on the POS itself. Changes nothing.

Schema `{"type":"object","properties":{},"additionalProperties":false}`. Output: `<n> categories.` (`1 category.`;
`0 categories. The POS menu has not been read yet.` before the first pull), then per group in `pos_group_list` order
`<id> | <name> | <on_sale> on sale, <retired> retired | defaults: tax group <t>, unit <u>` (or `| no defaults`),
plus ` | name shortened` when cut.

```
2 categories.
5 | Cocktails | 12 on sale, 1 retired | defaults: tax group 2, unit 1
9 | Entry | 3 on sale, 0 retired | defaults: tax group 2, unit 1
```

**`add_product`**, title `Add a product`, flags none. Description:

> Asks the POS to add a new product. Needs name (a short button label, at most 56 bytes: about 28 Cyrillic or 56
> Latin letters), category (name or number from list_categories) and the price including VAT, given either as
> price_eur (euro, for example 6.50) or as price_cents (whole cents, for example 650), never both. The tax group and
> unit are copied from a product of the same category unless tax_group and unit are given. Not immediate: the
> product is marked "change waiting" until the POS has accepted it, and its id is new-N until the POS gives it a
> number. Refused if a product on sale in that category already has the name (case does not matter).

Schema:

```json
{"type":"object","properties":{"name":{"type":"string","description":"Button label, 1 to 56 bytes (about 28 Cyrillic or 56 Latin letters)."},"category":{"type":"string","description":"Category name or number from list_categories."},"price_eur":{"type":["number","string"],"description":"Price including VAT in euro, at most two decimals, from 0 to 1000, for example 6.50. Give this or price_cents."},"price_cents":{"type":"integer","minimum":0,"maximum":100000,"description":"Price including VAT in whole cents, for example 650 for 6.50 EUR. Give this or price_eur."},"tax_group":{"type":"integer","minimum":1,"description":"POS tax group number; by default the one of a product of the same category."},"unit":{"type":"integer","minimum":1,"description":"POS measure unit number; by default the one of a product of the same category."}},"required":["name","category"],"additionalProperties":false}
```

Missing `name`: `name is required`; missing `category`: `category is required`; no price: `give the price as
price_eur or as price_cents`. Submits `pos.request_add`. Success:

```
Requested; not yet on the POS.
new-231 | Лимонада | 4.00 EUR | Soft drinks | on sale | change waiting
```

Refused (examples): `Refused: 17 in Cocktails already has that name.` followed by the line of 17;
`Refused: no product of Specials is on the POS to copy the tax group and unit from; give tax_group and unit
(list_categories shows the values in use).`

**`update_product`**, title `Change a product`, flags IDEMPOTENT. Description:

> Asks the POS to change a product's name, category or price including VAT. Needs product_id from list_products and
> at least one of name, category, price_eur or price_cents (the price in one form only). A new category replaces all
> the product's categories. Changes asked for while an earlier change of the same product is still waiting are
> merged into it. Not immediate: the product is marked "change waiting" until the POS has accepted it. Cannot change
> the tax group or unit, and cannot take a product off sale (use remove_product).

Schema:

```json
{"type":"object","properties":{"product_id":{"type":["string","integer"],"description":"The id from list_products, for example 17 or new-231."},"name":{"type":"string","description":"New button label, 1 to 56 bytes."},"category":{"type":"string","description":"New category: name or number from list_categories."},"price_eur":{"type":["number","string"],"description":"New price including VAT in euro, at most two decimals, for example 6.50. Give this or price_cents."},"price_cents":{"type":"integer","minimum":0,"maximum":100000,"description":"New price including VAT in whole cents, for example 650. Give this or price_eur."}},"required":["product_id"],"additionalProperties":false}
```

Missing `product_id`: `product_id is required`; no field: `give at least one of name, category, price_eur and
price_cents`. Submits `pos.request_change` with the mask of the given fields. Success as add_product. No change:

```
Unchanged; the product already reads so.
17 | Gin tonic | 6.50 EUR | Cocktails | on sale | on the POS
```

**`remove_product`**, title `Take a product off sale`, flags DESTRUCTIVE | IDEMPOTENT. Description:

> Takes a product off sale: the POS cannot delete products, so this sets its "sales forbidden" flag and the product
> stays in the list as retired. Undo with restore_product. Needs product_id from list_products. Not immediate: the
> product is marked "change waiting" until the POS has accepted it. A product added here whose addition the POS
> refused is discarded instead, as it never reached the POS.

Schema `{"type":"object","properties":{"product_id":{"type":["string","integer"],"description":"The id from
list_products, for example 17 or new-231."}},"required":["product_id"],"additionalProperties":false}`. Submits
`pos.request_change` with mask SALES, forbid 1. Success as add_product (the line reads `retired | change waiting`);
discarded: `Removed; the POS had refused to add it, so it never reached the POS.`; already retired: the "Unchanged"
answer.

**`restore_product`**, title `Put a product back on sale`, flags IDEMPOTENT. Description:

> Puts a retired product back on sale on the POS. Needs product_id (list_products with include_retired shows retired
> products). Not immediate: the product is marked "change waiting" until the POS has accepted it. Refused if another
> product on sale in the same category has the same name. Products deleted or gone from the POS cannot be restored.

Same schema as remove_product. Submits `pos.request_change` with mask SALES, forbid 0. Answers as update_product.

**`get_product_change`**, title `Check product changes`, flags READ_ONLY | IDEMPOTENT. Description:

> Tells whether changes asked for here have reached the POS. With product_id: the state of that product's change
> (waiting, failed with the POS's reason, or none, with whether the last change made here is on the POS or the POS
> changed the product itself since) and the values asked for. Without product_id: every change still waiting or
> failed, oldest first. To retry a failed change, ask for it again with update_product, remove_product or
> restore_product. Changes nothing.

Schema `{"type":"object","properties":{"product_id":{"type":["string","integer"],"description":"A product id from
list_products; leave out to list every waiting or failed change."}},"additionalProperties":false}`.

With `product_id`: first line `<id>: change waiting.`, or `<id>: last change failed: <reason>`, or with no change
`<id>: no change waiting.` with, by `last`, `; the last change made here is on the POS` or `; the POS changed it
itself since` before the period. A second line `Requested: <fields>.` when there is a change. Then the product line.

```
22: last change failed: Item is locked
Requested: price 2.20 EUR.
22 | Espresso | 2.00 EUR | Hot drinks | on sale | last change failed: Item is locked
```

Without: `<n> changes: <w> waiting, <f> failed.` (`1 change: ...`), or `0 changes: nothing is waiting for the POS.`,
then per change in `pos_changes` order `<id> | waiting | <fields>` or `<id> | failed: <reason> | <fields>`.

```
2 changes: 1 waiting, 1 failed.
new-231 | waiting | add with name "Лимонада", category Soft drinks, price 4.00 EUR, tax group 2, unit 1, inventory number CLUB-231
22 | failed: Item is locked | price 2.20 EUR
```

### 11.3 Refusal texts

| reason | text |
|---|---|
| ITEMS_FULL | `Refused: the catalog holds 512 products, the most it can.` |
| CHANGES_FULL | `Refused: 256 changes are waiting or failed, the most the catalog holds; get_product_change lists them.` |
| BAD_NAME | `Refused: the name is not valid text.` |
| BAD_PRICE | `Refused: the price must be from 0.00 to 1000.00 EUR.` |
| UNKNOWN_ITEM | `Refused: unknown product.` |
| UNKNOWN_GROUP | `Refused: unknown category.` |
| UNKNOWN_TAX_GROUP | `Refused: no product on the POS uses tax group <t>; list_categories shows the values in use.` |
| UNKNOWN_UNIT | `Refused: no product on the POS uses unit <u>; list_categories shows the values in use.` |
| NO_DEFAULTS | `Refused: no product of <category> is on the POS to copy the tax group and unit from; give tax_group and unit (list_categories shows the values in use).` |
| DUPLICATE_NAME | `Refused: <other id> in <category of the other> already has that name.` and the other's product line |
| NOT_ON_POS | `Refused: <id> is deleted on the POS and cannot be changed here.` (or `gone from the POS`) |
| NO_CHANGE | not a refusal: the "Unchanged" answer |
| any other | `Refused: the catalog did not accept the request (reason <code>).` |

## 12. Tests

`catalog` (section 9 of `plan/wave2.md`), each a test named after its behaviour:

- layout: size and every offset of each payload and of the slice entries; `pos_types` passes `ev_table_check`, ids
  and classes as in section 3; a wiring made from `catalog_module` passes `rxwire_validate` (depth 2, fan-out 8).
- fold, one test per fact and outcome of 7.1, including the `n_unapplied` cases and freeing a change on deleted,
  gone and dropped.
- reactor, one test per command per rejection reason of 6.10 (each check order case that matters: a bad name
  before a bad price), and per accepted path: new put, identical put yields nothing, changed put, OUTSIDE set only
  for fields not waiting-covered, bind by inventory number (also case-insensitive), name put, group put, eviction of
  a gone item and of an unreferenced group.
- gone: a gap marks the skipped items and at most 6 per put; P >= X marks nothing; pull_complete marks above
  `last_pos_id`, at most 8, nothing for count 0; LOCAL and never-pulled items are never marked; a gone item put again
  is back.
- adds: defaults from the highest POS id on-sale item of the group, then from a forbidden one, NO_DEFAULTS; given
  values kept; tax group and unit "in use" checks; the key skips `CLUB-<k>` and `club-<k>` already on the POS.
- changes: two requests merge into one change with rev 2 and the union mask; a waiting add absorbs an update and a
  retire; done with the current rev ends the change and copies the values into the POS values; done with an older
  rev keeps it waiting as an update with the POS id set; refused with the current rev fails it with the reason;
  refused with another rev is STALE; an invalid reason is stored empty; a failed change is retried by any request
  without the NO_CHANGE check; retiring a failed add drops it; NO_CHANGE against the view; duplicate names against
  on-sale items and waiting adds, not retired ones; restore checks duplicates; price-only change ignores old duplicates.
- capacity: the 512th item, then full with and without a gone item to evict; the 64th group, then full; the 256th
  change, then CHANGES_FULL.
- idempotent set: every state fact applied twice gives the bytes of once; the same pull twice appends nothing.
- replay: the facts produced by a scripted session (pull, add, merge, done, refused, retire) folded into a zeroed
  slice give the same bytes.
- view and selectors: overlay rules of 7.2 (waiting beats the POS per field, a failed update is not overlaid, a
  LOCAL failed add is); every selector of section 8 including order, filters, NULL and 0 inputs; case folding of
  Cyrillic capitals and of ASCII, and exact comparison of other letters.
- runtime: one test through `rx` with `catalog_module` (pull of three items, an add, done).

`postool`:

- every argument error message of 11.1 and 11.2, in check order; both price forms (`6.5`, `"6.50"`, `6`, `1000`,
  `1000.01`, `"6,50"`, `6.505`, `1e2`, `-1`, `650` as cents, `6.5` as cents); both product id forms and the integer
  form; category by name, by fold-equal name, by number.
- each tool's normal output against a fixture catalog built through `pos_react` and `pos_fold` (a fake sink that runs
  the reactor and folds the facts), byte for byte; each refusal text of 11.3; the "Unchanged" and "discarded"
  answers; the not-read-yet first lines; the size budget with 400 products.
- flags, titles and descriptions as written here; every input schema parses as JSON (with `jdom`).
- `postool_args_fuzz` (`c_fuzz`): arbitrary JSON as arguments to each tool over a fixture catalog; no crash, no
  overflow, every call returns.

## 13. Categories in a later wave

The POS has no call to list, create, rename or delete item groups; groups are only seen on items, so here they are
read-only and `add_category`, `rename_category` and `remove_category` are not designed. If the POS gains such calls,
this needs: commands `pos.request_group_add` (name) and `pos.request_group_change` (group key, name or removal) with
new ids from 0x0708; a group key like the item key, so a group made here can be named before the POS gives it an id;
group changes in their own table (one slice of `CLUB_SLICE_POS + 1`) with the same lifecycle as item changes; a rule
that an item add naming a group not yet on the POS waits until that group's add is applied (`pos_next_waiting` then
returns group changes first); a list call so a pull can see groups without items and mark removed groups gone; and
the three tools. Existing ids and layouts stay as they are.

## 14. Implementation tasks

| task | paths | depends on | notes |
|---|---|---|---|
| T200A catalog | `systems/club/pos/catalog/**` | kit (in tree), `lib/rt/ev`, `lib/rt/rxwire`, `lib/base/core`; tests also `lib/rt/rx`, `lib/rt/elog`, `lib/rt/rxindex` | can start now; README with the tables of sections 3 to 7 |
| T200B postool | `systems/club/pos/postool/**` | T200A (its tests need a working reactor and fold), T201 (`mcp_tool_t.flags`), `lib/fmt/jdom`, `lib/base/core` | code can be written in parallel with T200A; it is done when its tests pass on T200A |

The adapter task (wave2/adapters.md) reads section 10 only. The root binds `postool_toolset` and registers
`catalog_module` (T204).

## 15. Open questions for the lead

1. **Capacity of 512 items** counts retired and deleted items, which the POS never forgets. At 50 new items a year it
   lasts about five years. Recommendation: keep 512 as asked; 1,024 would cost 60 KiB more and still fit 256 KiB.
2. **Gone detection relies on the adapter sorting by POS id** (6.2). The POS's sort columns were not tested.
   Recommendation: the adapter designer checks it; if sorting is impossible, the adapter sends `prev_pos_id` =
   `pos_id` and items that leave the POS list stay shown until a later wave adds another way.
3. **Rejected adapter commands are durable**: an item the catalog cannot hold appends one `pos.rejected` per pull.
   Recommendation: accept it (it only happens when full or with an adapter bug, and the log then shows it); revisit
   if a pull runs more often than every few minutes.
4. **Duplicate inventory numbers on the POS's add call** behave in an unknown way. Recommendation: before go-live,
   try one add with an existing number on a scratch item; until then the adapter pulls before re-pushing an add with
   an unknown outcome (section 10).
