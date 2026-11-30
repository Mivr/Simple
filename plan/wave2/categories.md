# Wave 2 contract: writing product categories (`pos` and `icash`)

*2026-11-30 · task T270 · extends `plan/wave2/pos.md` and `plan/wave2/icash.md` · binds
`systems/club/pos/catalog`, `systems/club/pos/postool`, `systems/club/icash/icashwire`, `systems/club/icash/icashsync`*

## 1. Purpose and scope

Staff can now add a menu category, rename it and change its order number from chat, and put products into a
category that is still waiting to be added. The catalog mirrors every category of the POS from the POS's own group
list (empty ones too), with its order number and stand, and notices when one is deleted outside.

The system is live. Everything already in the production log keeps its id and layout; a log written before this
change replays into the new build with the same visible state (section 13).

Out of scope: deleting a category (the POS has no call for it, section 2); setting or changing a stand, a remark, a
picture or the accounting codes of a category; more than one category per product from the tools (unchanged);
hierarchy (the POS has none).

Binding: `plan/wave2.md` (sections 2 to 4, 7 to 9 and all rulings of section 11; in particular 12, 13, 15, 16, 18,
22, 25 to 28, 32 and 33), `pos.md` and `icash.md`. Where this file changes a rule of `pos.md` or `icash.md` it says
so; everything else in them stands. The public headers are the code form of this file.

## 2. What the POS offers (live investigation, 2026-11-30)

None of these calls is in the vendor's document; they were found and tried live on two scratch categories.

| Need | Call | Answer |
|---|---|---|
| List | `get-sale-item-groups` (`offset`, `count`, `sort`, `order`, filters) | `data.TotalRecords`, `data.Data[]` |
| Create | `add-sale-item-group` with `SaleItemGroupName` (and `SaleItemGroupOrder`) | `{"SaleItemGroupID":N,"mode":"created"}` |
| Update | the same call with `EditSaleItemGroupID` | `{"SaleItemGroupID":N,"mode":"updated"}` |
| Move a product | `update-sale-item` with `SaleItemSaleItemGroupID` (already used) | as today |
| Delete | none: five names answered 404, a status field is silently ignored | a person deletes it in the back office |

A list row holds `SaleItemGroupID` (integer), `SaleItemGroupName`, `SaleItemGroupStandID` and `StandName` (null
when no stand), `SaleItemGroupComment` (`""`), `SaleItemGroupImage` (null), `SaleItemGroupOrder` (integer),
`SaleItemGroupBulmarCreditSmetka`, `SaleItemGroupBulmarCreditSubSmetka`, `SaleItemGroupBulmarDebitSmetka`,
`SaleItemGroupBulmarDebitSubSmetka` (accounting codes, `""`), `SaleItemGroupCreateUserID`,
`SaleItemGroupCreateDate`. No parent, no status, no delete or update date. These 13 names are the sort list the
POS states. A new group gets order 0 and no stand.

**Trap 1.** An update replaces every field: a field left out is blanked (an update with only an order blanked the
name). An update must send back every field the group holds. **Trap 2.** `edit-sale-item-group` exists but ignores
the id and creates a new group; it must never be called. Unknown fields and misspelled id fields are accepted
silently (a misspelled id creates a group). Not known: what `SaleItemGroupOrder` does on the device, what the POS
answers to a duplicate name, and whether `SaleItemGroupStandID`, the remark, the picture or the accounting codes
can be written by this call.

## 3. Identity

| Word | Meaning |
|---|---|
| **category** | a POS item group (`group` in the payloads of `pos.md`). Its **outside id** is `SaleItemGroupID`, 1 to `ICASH_GROUP_ID_MAX` (0x7FFFFFFF: the POS's ids are signed 32-bit). |
| **category key** | the catalog's own number for a category added here: from 1, never reused, kept for the life of the category. Categories from the POS have key 0. |
| **local ref** | `POS_GROUP_LOCAL + key` (`POS_GROUP_LOCAL` = 0x80000000). The group value that stands for a category added here until the POS gives it an id, in every `uint32_t` group field (the slot of `groups[]`, an item change's `group`, a request's `group`). `pos_group_is_local(g)` is `g >= POS_GROUP_LOCAL`. No outside id is ever a local ref: the wire skips larger ids and the catalog refuses them (`BAD_COMMAND`). |
| **ref** | the group value of a category now: its outside id, or its local ref while it is local. |
| **category id** (tool text) | the outside id (`5`), or `new-<key>` (`new-3`) while local. `new-<key>` is accepted for the life of the category. |
| **category change** | one waiting or failed request for one category, at most one per category. Change ids are their own counter (`categories.next_change`), from 1, never reused; `rev` counts the merges. Item change ids are not shared. |

When the POS gives a local category its id G, the fold replaces the local ref by G in the category's slot and in
every item change that names it (8.1), so no record holds the ref of a category that is on the POS.

## 4. Event types

Version 1, rank 0. Commands `EV_EPHEMERAL`, facts `EV_DURABLE`. The ids follow the existing ones of `catalog`
(append-only); the existing 19 rows are unchanged. The 14 rows are written, as data, in
`systems/club/pos/catalog/src/catalog_category_types.c` (`pos_category_type_rows`); the implementer appends them to
`pos_types` in this order and removes that file and its declaration in `catalog_internal.h`.

| id | name | kind | payload | bytes | emitted by | consumed by |
|---|---|---|---|---|---|---|
| 0x0708 | `pos.put_category` | command | `pos_put_category_t` | 72 | adapter `parse` (list) | `pos_react` |
| 0x0709 | `pos.put_category_name` | command | `pos_group_t` | 64 | adapter `parse` (list) | `pos_react` |
| 0x070A | `pos.categories_complete` | command | `pos_categories_complete_t` | 8 | adapter `parse` (list) | `pos_react` |
| 0x070B | `pos.category_done` | command | `pos_category_done_t` | 16 | adapter `parse` | `pos_react` |
| 0x070C | `pos.category_refused` | command | `pos_failure_t` | 72 | adapter `parse` | `pos_react` |
| 0x070D | `pos.request_category_add` | command | `pos_request_category_add_t` | 60 | `postool` | `pos_react` |
| 0x070E | `pos.request_category_change` | command | `pos_request_category_change_t` | 64 | `postool` | `pos_react` |
| 0x070F | `pos.request_category_discard` | command | `pos_group_id_t` | 8 | `postool` | `pos_react` |
| 0x074B | `pos.category_set` | fact | `pos_category_set_t` | 68 | `pos_react` | `pos_fold` |
| 0x074C | `pos.category_gone` | fact | `pos_group_id_t` | 8 | `pos_react` | `pos_fold` |
| 0x074D | `pos.category_change_set` | fact | `pos_category_change_set_t` | 72 | `pos_react` | `pos_fold` |
| 0x074E | `pos.category_applied` | fact | `pos_category_applied_t` | 24 | `pos_react` | `pos_fold` |
| 0x074F | `pos.category_failed` | fact | `pos_failure_t` | 72 | `pos_react` | `pos_fold` |
| 0x0750 | `pos.category_dropped` | fact | `pos_group_id_t` | 8 | `pos_react` | `pos_fold` |

`pos.rejected` (0x074A), `pos.group_set` (0x0744) and `pos.group_dropped` (0x0745) are also emitted for category
commands, with their existing layouts. Wiring of `catalog_module` after the change: one fold on `CLUB_SLICE_POS`, `in` = the 17 facts; one
reactor, `in` = the 16 commands, `reads` = {`CLUB_SLICE_POS`}, `emits` = the 17 facts, `max_emit` 8. Depth 2,
fan-out 8, as before. No new slice id, no new module, no new signal; 33 rows in `pos_types`.

## 5. Payloads

Pinned in `catalog.h`. Little-endian, no implicit padding, every `reserved` zero, text UTF-8 NUL-padded.

| Payload | Fields |
|---|---|
| `pos_put_category_t` | `group` (outside id); `prev_group` (the outside id of the previous row of the same list, 0 for the first; as `prev_pos_id`, pos 6.2); `order` (`SaleItemGroupOrder` as read, any `int32_t`); `stand` (`SaleItemGroupStandID`, 0 = none); `flags` (`EXTRAS`, `STAND_CUT`); `stand_name[52]` (`StandName` cut to `POS_STAND_BYTES` on a character boundary, `STAND_CUT` when cut). |
| `pos_group_t` (put_category_name) | `group`, `flags` (`POS_FLAG_NAME_CUT`), `name[56]`: the list row's `SaleItemGroupName`. |
| `pos_categories_complete_t` | `last_group` (the largest outside id read in this list), `count` (categories put in this list; 0 when the list was not in ascending order). |
| `pos_category_done_t` | `change`, `rev` (the pushed rev), `group` (the POS's new id for an add; 0 for an update). |
| `pos_failure_t` (category_refused, category_failed) | `change`, `rev`, `reason[64]`. |
| `pos_request_category_add_t` | `order`; `mask` (`NAME` must be set, `ORDER` when an order is given); `name[56]`. `order` is 0 without `ORDER`. |
| `pos_request_category_change_t` | `group` (a ref); `order`; `mask` (`NAME` 1, `ORDER` 2); `name[56]`. Fields outside `mask` are zero. |
| `pos_group_id_t` (discard, gone, dropped) | `group` (a ref). |
| `pos_category_set_t` | `group`; `order`; `stand`; `flags` (`EXTRAS`, `STAND_CUT`); `stand_name[52]`. |
| `pos_category_change_set_t` | `change`, `rev`, `group` (the ref), `order`, `kind` (`POS_CHANGE_ADD`, `POS_CHANGE_UPDATE`), `mask`, `name[56]`: the full requested state after the merge; `name` zero without `NAME`, `order` 0 without `ORDER`. |
| `pos_category_applied_t` | `change`, `rev`, `group` (the ref when the fact is made), `pos_group` (the outside id), `outcome` (`POS_APPLIED_DONE`, `POS_APPLIED_STILL_WAITING`). |

**Category flags** (`POS_CATEGORY_FLAG_*`, the record's `flags` and the `flags` of a put and of `category_set`):
`LISTED` 1 (the POS's list has described it: order and stand are known), `GONE` 2, `EXTRAS` 4 (the POS holds a value
for it that a change from here would erase: a non-empty remark, a picture, an accounting code, a stand, or any field
the wire does not know with a value other than null, `""`, `0` or `"0"`), `STAND_CUT` 8, `LOCAL` 16 (an add not yet
applied). A put and `category_set` carry only `EXTRAS` and `STAND_CUT`. **Fields** (`POS_CATEGORY_FIELD_*`): `NAME`
1, `ORDER` 2, `ALL` 3. **Order range** of a request: 0 to `POS_CATEGORY_ORDER_MAX` = 9999 (today's values are 0 to
99; a 16-bit field is enough for a request, the POS value is kept as `int32_t`).

New rejection reasons of `pos.rejected` (`POS_REJECT_*`): `CATEGORY_LOCKED` 18, `CATEGORY_NAME_CUT` 19,
`CATEGORY_GONE` 20, `BAD_ORDER` 21, `CATEGORY_IN_USE` 22, `NOT_DISCARDABLE` 23. For a category command,
`pos_rejected_t.other` is the category concerned (the clashing one for `DUPLICATE_NAME`, the put's group for a put),
`key` the item key for `CATEGORY_IN_USE` (else 0), `change` the category change concerned, `pos_id` the outside
group id of a put or a done (else 0).

## 6. The slice

`pos_slice_t` gains one member at its end, `pos_categories_t categories;` at offset 104,480, after `reserved`. The
slice grows from 104,480 to **117,296 bytes** (115 KiB, under 256 KiB). Every existing offset is unchanged. This is a
change to existing code the catalog implementer makes (the header and `catalog_layout_test` pin 104,480 today); the
type `pos_categories_t` is already in the header.

| Part | Entry | Capacity | Bytes |
|---|---|---|---|
| `categories.entries` | `pos_category_t` (200 B), entry `i` describes `groups[i]` | `POS_GROUPS_CAP` 64 | 12,800 |
| counters | `next_key` (category keys), `next_change` (category change ids), `n_changes`, reserved | | 16 |

`pos_category_t`: `key`; `order`, `stand`, `stand_name` (the POS values from the list); `flags`; the change inline:
`change` (0 = none), `rev`, `kind`, `state` (`POS_STATE_WAITING`, `POS_STATE_FAILED`), `mask`, `want_order`,
`want_name`, `reason`.

**One slot per category.** A category of the POS, or one added here, occupies one slot of `groups[]` (its `group`
field is the ref; a local slot's `name` stays empty: the requested name is `want_name`) and the entry of the same
index. Because there is at most one change per category and at most 64 categories, category changes can never be
full. Whenever a slot of `groups[]` is freed (`pos.group_dropped`, `pos.category_dropped`) its entry is zeroed too; a
zeroed entry is "nothing known beyond the name". A zeroed slice is still the empty catalog.

**Full.** A new slot (a name put of an unknown category, an add request) with 64 slots used first evicts: the GONE
category with the lowest id that no item (POS groups or view groups) and no item change names and that has no
category change; else the lowest id with those conditions that is not LOCAL; else `GROUPS_FULL`. (This extends
pos 5: LOCAL slots and slots with a category change are never evicted; gone ones go first.) Assumption: 25
categories today (23 in use and 2 scratch), a few new ones a year; 64 lasts.

## 7. The reactor

The rules of pos 6 hold: checks in order, the first failure emits one `pos.rejected` (after any gone facts), an
adapter command that changes nothing yields nothing, a request that changes nothing is `NO_CHANGE`, every fact copies
`corr` and `mono_ms`. "View name" and "view order" are those of 9.1; "fold-equal" is pos 7.3; "a request name" is
pos 4.

### 7.1 Mirror in: the group list

**`pos.put_category_name`** (`pos_group_t`, issued for a list row before its `pos.put_category`):

1. `BAD_COMMAND`: `group` 0 or local; a flag other than `NAME_CUT`; `reserved` not zero.
2. `BAD_NAME`: not valid text (empty is accepted: the POS can hold an empty name).
3. **Bind**: no slot holds `group`, `NAME_CUT` is clear, and a LOCAL category whose change is an ADD (waiting or
   failed) has a `want_name` fold-equal to the name (names are unique here, 7.3; with several, the lowest key). This is
   an add of ours that reached the POS without a usable answer. Emit `pos.category_applied {its change, its rev, its
   local ref, pos_group = group, STILL_WAITING}`, then `pos.group_set {group, flags, name}`.
4. Otherwise as `pos.put_group` (pos 6.3): nothing when the stored group is byte-identical, else `pos.group_set`
   (a new one with 64 held: evict (6) or `GROUPS_FULL`).

**`pos.put_category`** (`pos_put_category_t`):

1. `BAD_COMMAND`: `group` 0 or local; `prev_group` local; `stand` local; a flag other than `EXTRAS`, `STAND_CUT`;
   `reserved` not zero; `stand_name` not valid text; `stand` 0 with a non-empty `stand_name`.
2. Gone: with `prev_group` P < `group` X, every slot that is not LOCAL and not GONE with P < id < X:
   `pos.category_gone` for the lowest `POS_CATEGORY_GONE_PER_PUT` = 6 by id. P >= X concludes nothing.
3. `UNKNOWN_GROUP`: no slot holds `group` (its name put was refused).
4. `pos.category_set` when the category is not LISTED, or is GONE, or its order, stand, stand name, `EXTRAS` or
   `STAND_CUT` differ; else nothing.
5. When the category has a WAITING UPDATE change that the new values make impossible to send:
   `pos.category_failed {change, rev, reason}` with reason `it now has POS settings a change from here would erase`
   when `EXTRAS` is set, or `its POS name is too long to send back; give a new name too` when the stored name has
   `NAME_CUT` and the change's mask lacks `NAME`.

At most 6 + 1 + 1 = 8 events.

**`pos.categories_complete`**: `count` 0 yields nothing (an empty or unsorted list concludes nothing). Otherwise every
slot that is not LOCAL and not GONE with id > `last_group`: `pos.category_gone`, the lowest
`POS_CATEGORY_GONE_PER_PULL` = 8 by id. No rejection. The ones beyond the bound are caught by the next list.

A gone category that is listed again is no longer gone (`category_set` clears `GONE`). Gone detection covers
categories learned only from items as well: the list is complete, so a category absent from it is not on the POS.

### 7.2 Changes to existing commands

- `pos.put_item`: `BAD_COMMAND` also for a local id among `groups`.
- `pos.put_group` (from item pages): `BAD_COMMAND` also for a local `group`; then the **bind** of 7.1 step 3; then,
  when the slot of `group` is LISTED, **nothing**: the list is the authority for the names of the categories it
  describes, so item pages cannot flip a name back and forth. Otherwise as before.
- `pos.request_add`: after `UNKNOWN_GROUP`, `CATEGORY_GONE` when the category is GONE. A local category is accepted
  (its slot exists). Its defaults (pos 6.6) are none, so an add into a new category needs `tax_group` and `unit`
  (`NO_DEFAULTS` otherwise, as for any empty category today).
- `pos.request_change` with `GROUP`: after `UNKNOWN_GROUP`, `CATEGORY_GONE`. A local category is accepted.
- Eviction of a group slot: section 6.

Nothing else of pos 6 changes. In a log written before this change none of these cases can occur (no local ids, no
LISTED or GONE categories), so its replay is unchanged (section 13).

### 7.3 Category requests

**`pos.request_category_add`**:

1. `BAD_COMMAND`: `mask` without `NAME` or with bits above 3; `reserved` not zero; `order` not 0 without `ORDER`.
2. `BAD_NAME`: not a request name.
3. `BAD_ORDER`: `order` > 9999.
4. `DUPLICATE_NAME`: a category that is not GONE (local ones included) has a view name fold-equal to the name.
5. `GROUPS_FULL`: 64 slots used and none evictable; or the key `max(next_key, 1)` is above 0x7FFFFFFF; or
   `next_change` is `UINT32_MAX`.

Then [`pos.group_dropped` for the evicted slot], `pos.category_change_set {change max(next_change, 1), rev 1, group
POS_GROUP_LOCAL + max(next_key, 1), order, kind ADD, mask, name}`.

**`pos.request_category_change`**:

1. `BAD_COMMAND`: `mask` 0 or with bits above 3; `reserved` not zero; `name` not all zero without `NAME`; `order` not
   0 without `ORDER`.
2. `UNKNOWN_GROUP`: no slot holds `group`.
3. `CATEGORY_GONE`.
4. `BAD_NAME` (`NAME`, not a request name). 5. `BAD_ORDER` (`ORDER`, above 9999).
6. `CATEGORY_LOCKED`: not LOCAL and `EXTRAS` set.
7. `CATEGORY_NAME_CUT`: not LOCAL, the POS name has `NAME_CUT`, and the mask after the merge lacks `NAME`.
8. `NO_CHANGE`: the category has no change or a WAITING one, and every requested field equals its view (name by
   bytes; order only when the view order is known). With a FAILED change this check is skipped: any request is a
   retry.
9. `DUPLICATE_NAME` (`NAME`): another category, not GONE, has a view name fold-equal to the new name.
10. `CHANGES_FULL`: the category has no change and `next_change` is `UINT32_MAX`.

Then **merge**, as pos 6.9: no change: a new one (id `max(next_change, 1)`, rev 1, kind UPDATE, the request's mask
and values); a waiting or failed change: the same id, rev + 1, the same kind, mask = old | request, the request's
values for its fields, the old ones for the rest. Emit `pos.category_change_set`. A request on a local category merges
into its add.

Why merge: an update sends absolute values (and must send all of them, trap 1), so only the latest requested values
matter, and the `rev` keeps a push in flight safe.

**`pos.request_category_discard`** (`pos_group_id_t`):

1. `BAD_COMMAND`: `group` 0 or `reserved` not zero. 2. `UNKNOWN_GROUP`.
3. `NOT_DISCARDABLE`: the category is not LOCAL, or its change is not a FAILED ADD (a waiting add may be on its way).
4. `CATEGORY_IN_USE`: an item change (waiting or failed) names its ref as `group` (an add, or an update with
   `GROUP`); `key` is the lowest such item key.

Then `pos.category_dropped {group}`.

### 7.4 Outcomes from the adapter

**`pos.category_done`**:

1. `BAD_COMMAND`: `change` 0, `rev` 0, `reserved` not zero.
2. `UNKNOWN_CHANGE`: no category has that change, or it is not WAITING.
3. `STALE`: `rev` above the change's rev.
4. Kind ADD: `group` 0 or local is `BAD_COMMAND`; a slot other than this category's holds `group`: emit
   `pos.category_failed {change, the change's rev, "the POS gave it a number another category has"}` and stop (a
   repeated push would make one more group on the POS each time, and the POS cannot delete groups). Kind UPDATE:
   `group` not 0 is `BAD_COMMAND`.
5. `pos.category_applied {change, the pushed rev, the category's ref, pos_group = group (ADD) or the category's id
   (UPDATE), DONE when the rev equals the change's, STILL_WAITING when lower}`.

**`pos.category_refused`**: `BAD_COMMAND` (`change` 0, `rev` 0); `UNKNOWN_CHANGE`; `STALE` (`rev` not equal);
then `pos.category_failed`; a reason that is not valid text becomes all zero ("no reason given"). Any refusal text
of the POS (a duplicate name included, whatever its wording) ends here, so a failed change always carries it.

Most events per command: `put_category` 8, `categories_complete` 8, `put_category_name` 2, `request_category_add`
2, the rest 1.

## 8. The fold

### 8.1 New facts

| fact | effect |
|---|---|
| `category_set` | the slot of `group` (none: `n_unapplied` + 1). Write `order`, `stand`, `stand_name`, `EXTRAS` and `STAND_CUT`; set `LISTED`; clear `GONE`. |
| `category_gone` | the slot: set `GONE`; free its category change. |
| `category_change_set` | the slot of `group`; none and kind ADD with a local ref: a free slot (none: `n_unapplied` + 1, stop) becomes `groups[i] = {group, 0, empty name}`, entry `{key = group - POS_GROUP_LOCAL, flags LOCAL}`. Write `change`, `rev`, `kind`, state WAITING, `mask`, `want_order`, `want_name`, `reason` zero. `next_change` = max(`next_change`, change + 1); for a local ref `next_key` = max(`next_key`, key + 1). |
| `category_applied` | the slot whose change is `change` and whose ref is `group` (none: nothing). If LOCAL: `groups[i].group = pos_group`, clear `LOCAL`, and every item change whose `group` is the local ref gets `pos_group`. DONE: `NAME` gives `groups[i].name = want_name` and clears `NAME_CUT`; `ORDER` gives `order = want_order`; after an add also `order` 0 without `ORDER`, `stand` 0, `stand_name` empty, `LISTED` stays clear (the next list fills it); then free the change. STILL_WAITING: kind UPDATE, state WAITING, `reason` zero. |
| `category_failed` | the slot whose change is `change`: state FAILED, `reason`. |
| `category_dropped` | the slot of `group`: zero `groups[i]` and the entry. |

"Free the change" zeroes `change`, `rev`, `kind`, `state`, `mask`, `want_order`, `want_name`, `reason` (the key and
the POS values stay). `n_changes` counts entries with `change` not 0. Every fact is idempotent: applied twice, the
bytes are those of once (a second `category_applied` finds no change of that id, or finds it already moved). Replay
of the facts of a run into a zeroed slice gives the same bytes.

### 8.2 Changed folds of existing facts

- `group_dropped` also zeroes the entry of the slot.
- `change_applied` DONE with `GROUP` copies the change's group into the item's POS groups as before; it is never a
  local ref there, because no item change naming a local category is pushed (9.3) and `category_applied` replaces the
  ref before.

Nothing else of pos 7.1 changes.

## 9. View and selectors

### 9.1 The view of a category

For the slot of ref R with entry E:

- **name**: E's `want_name` when E's change is WAITING with `NAME`, or E is LOCAL; else `groups[i].name`.
  `NAME_CUT` from `groups[i]` unless overlaid. A failed update is not overlaid; a local failed add is.
- **order**: `want_order` when the change is WAITING with `ORDER`, or E is LOCAL with `ORDER`; 0 when LOCAL without
  `ORDER`; else E's `order`. Known when LOCAL, overlaid, or LISTED.
- **stand**: E's `stand` and `stand_name` when LISTED; else unknown.
- **sync**: change WAITING: `POS_SYNC_WAITING`; FAILED: `POS_SYNC_FAILED` with `reason`; no change and LISTED, not
  GONE: `POS_SYNC_ON_POS`; else `POS_SYNC_NONE`.
- **counts**: items that are not GONE whose view groups contain R, by view sale: `on_sale`, `retired`, `deleted`;
  **empty** when all three are 0. Defaults (pos 6.6) as `pos_group_info`; none for a local category.

### 9.2 New selectors (`catalog.h`)

NULL catalog, NULL out, ref or key or change 0 give false, 0 or zeros, as pos 8.

| function | returns |
|---|---|
| `pos_group_is_local(g)` | `g >= POS_GROUP_LOCAL` (pure; implemented now). |
| `pos_category(catalog, group, out)` | the view of 9.1 in `pos_category_info_t` (`group` the ref, `key`, the change's `change`, `rev`, `kind`, `state`, `mask`, `flags` of the entry, `name_flags`, `order_known`, `empty`); false when no slot holds `group`. |
| `pos_category_of_key(catalog, key)` | the ref of the category with that key (its outside id once applied), else 0. |
| `pos_category_push(catalog, change, out)` | for the category change with that id: `change`, `rev`, `kind`, `state`, `mask`; `group` 0 for an ADD, else the outside id; `name` = `want_name` with `NAME`, else the POS name; `order` = `want_order` with `ORDER`, else E's `order`; `send_order` = UPDATE, or ADD with `ORDER`; `pushable` (below). False when no category has that change. |
| `pos_category_next_waiting(catalog, after)` | the lowest category change id above `after` that is WAITING and pushable, else 0. |
| `pos_category_change_counts(catalog, waiting, failed)` | the numbers of waiting and of failed category changes. |

**Pushable**: WAITING, and either kind ADD, or kind UPDATE with the category LISTED, not GONE, `EXTRAS` clear, and
`NAME` in the mask or `NAME_CUT` clear on the POS name. A waiting update that is not pushable only because it is not
LISTED waits for the next group list; the other cases are failed by 7.1 step 5 or refused at the request.

### 9.3 Changed selectors

- `pos_group_name`: the view name (9.1), so product lines show a waiting category name.
- `pos_group_by_name`: matches the view name; GONE categories are not matched.
- `pos_group_list`: every slot (local and gone ones too), ordered by view name (bytes), then ref.
- `pos_group_info`: `name` is the view name; the rest as before.
- `pos_next_waiting`: skips an item change whose `group` is local (an add, or an update with `GROUP`): it waits for
  its category. This is how a waiting category add is pushed before the product changes that need it.
- `pos_change_counts` is unchanged (product changes only).

## 10. Category change lifecycle

| state | input | facts | next |
|---|---|---|---|
| none | `request_category_add` accepted | [group_dropped] category_change_set (kind ADD) | WAITING, local |
| none | `request_category_change` accepted | category_change_set (kind UPDATE) | WAITING |
| WAITING | request accepted (merge) | category_change_set | WAITING (rev + 1) |
| WAITING | `category_done`, rev equal | category_applied DONE | none (local: now on the POS with its id) |
| WAITING | `category_done`, rev lower | category_applied STILL_WAITING | WAITING (UPDATE; local: now with its id) |
| WAITING ADD | `category_done` with an id another category holds | category_failed | FAILED |
| WAITING | `category_refused`, rev equal | category_failed | FAILED |
| WAITING | `category_refused`, rev not equal | rejected STALE | WAITING |
| WAITING or FAILED ADD | the list names an unknown category of the same name | category_applied STILL_WAITING, group_set | WAITING (UPDATE) |
| WAITING UPDATE | the list shows `EXTRAS`, or a cut name with no rename | category_failed | FAILED |
| FAILED | request accepted (retry, no `NO_CHANGE` check) | category_change_set | WAITING (rev + 1) |
| FAILED ADD | `request_category_discard`, no product waits for it | category_dropped | none, slot freed |
| FAILED | `category_done` / `category_refused` | rejected UNKNOWN_CHANGE | FAILED |
| any, not local | the category leaves the POS list | category_gone | none |

## 11. The adapter

### 11.1 `icashwire`

New ops in `icash_op_t` (in the header now): `ICASH_OP_GROUPS` 8, `ICASH_OP_GROUP_ADD` 9, `ICASH_OP_GROUP_UPDATE`
10. `icash_arg_t` gains `group` (offset 48, from former reserved bytes; zero for every other op): for GROUP_UPDATE
the category's outside id, so `parse` can check the answer. `deadline_ms`: `ICASH_DEADLINE_LIST_MS` for GROUPS,
`ICASH_DEADLINE_MS` for the two writes.

**Requests** (icash 7; same envelope, signing and session; fields after `api_key`, `nonce`, `signature`, in this
order):

| op | method | fields |
|---|---|---|
| GROUPS | `get-sale-item-groups` | `ses`, `sort=SaleItemGroupID`, `order=ASC`, `offset`, `count=100` |
| GROUP_ADD | `add-sale-item-group` | `ses`, `SaleItemGroupName=<name>`, then `SaleItemGroupOrder=<order>` only when `send_order` |
| GROUP_UPDATE | `add-sale-item-group` | `ses`, `EditSaleItemGroupID=<group>`, `SaleItemGroupName=<name>`, `SaleItemGroupOrder=<order>` |

`<order>` is signed decimal without leading zeros (an order read from the POS is sent back as read). No stand,
remark, picture or accounting field is ever sent: a category holding one is `EXTRAS` and is never updated (trap 1);
an add makes a category without them.

`build` refuses GROUP_ADD and GROUP_UPDATE (returns false, as icash 7) when: the catalog slice is missing;
`pos_category_push(catalog, arg.id)` is false; the change is not WAITING; its rev is not `arg.rev`; it is not
pushable; GROUP_ADD with kind not ADD or `arg.group` not 0; GROUP_UPDATE with kind not UPDATE, `group` 0, or `group`
not `arg.group`. `build` of an item ADD or UPDATE also refuses when the change's `group` is local (defence; the sync
never asks for it).

**Trap 2 cannot happen.** The method of every op comes from the one table of method names in `icashwire_build.c`,
indexed by op; both group writes map to `add-sale-item-group`; no other string of the module names a group write.
`icashwire_build_test` builds every op 0 to 255 in every session state over a fixture catalog and asserts that each
built path is one of `/clientapi/v1/` + {`login`, `get-sale-items`, `operations-list`, `get-operation`,
`add-sale-item`, `update-sale-item`, `get-sale-item-groups`, `add-sale-item-group`}, that none contains `edit-`, and
that every GROUP_UPDATE body has `EditSaleItemGroupID` as its first field after `ses`, followed by
`SaleItemGroupName` and `SaleItemGroupOrder`. `icash_build_fuzz` asserts the same path rule for every request it
builds. The joint fake back office implements `edit-sale-item-group` as the trap (it creates) and the joint tests
assert it was called 0 times.

**Answers** (icash 8; the table of answers and outcomes holds; status 0 errors other than icash 6.4 to 6.6 on a group
write are `CHANGE_REFUSED`).

GROUPS, per row of `data.Data`, valid when `SaleItemGroupID` is 1..`ICASH_GROUP_ID_MAX` (integer or digit string),
`SaleItemGroupName` a string that is valid text after cutting, `SaleItemGroupOrder` an integer in the `int32_t`
range (or a digit string with optional `-`; null is 0), `SaleItemGroupStandID` null or 0..`ICASH_GROUP_ID_MAX`, and
`StandName` null or a string. `EXTRAS` when `SaleItemGroupComment`, `SaleItemGroupImage` or one of the four
`SaleItemGroupBulmar...` fields holds anything but null or `""`, when `SaleItemGroupStandID` is not null or 0, or
when a key outside the 13 known names holds anything but null, `""`, `0` or `"0"`. Then:
`pos.put_category_name {group, name cut to 56, NAME_CUT}` and `pos.put_category {group, prev_group, order, stand,
flags, stand name cut to 52}`. `prev_group` is chained as `prev_pos_id` of icash 8.1 (from `arg.prev_id`, the id of
the last row whose id was read, invalid rows included; a row whose id is not above it, or `arg.flags` UNSORTED,
switches to `prev_group = group` for the rest of the answer and sets `done.flags` UNSORTED). The last page (`rows <
100` or `offset + rows >= TotalRecords`) sets END and issues `pos.categories_complete {largest id read, arg.count +
put}`, `count` 0 when unsorted. `done`: `rows`, `total`, `last_id`, `put` (rows put), `skipped`, `flags`.

GROUP_ADD: status 1 with `data.SaleItemGroupID` valid and `data.mode` exactly `created`:
`pos.category_done {arg.id, arg.rev, group}`, `done.pos_id` = the id, answer `CHANGE_DONE`, outcome OK. Status 1
otherwise: `MALFORMED` (outcome unknown: the sync lists groups and binds by name before any retry).

GROUP_UPDATE: status 1 with `data.mode` `updated` and `data.SaleItemGroupID` equal to `arg.group`:
`pos.category_done {arg.id, arg.rev, 0}`. `data.mode` `created`: `pos.category_refused {arg.id, arg.rev, "the POS
made a new category instead of changing this one"}`, answer `CHANGE_REFUSED`, outcome REFUSED (the stray group is
listed by the next pull as a POS category). Status 1 otherwise: `MALFORMED`.

ITEMS (change to icash 8.1): an item whose `SaleItemGroupID` list holds an id above `ICASH_GROUP_ID_MAX` is invalid
(skipped and counted). Today's ids are two-digit, so nothing visible changes.

### 11.2 `icashsync`

**Slice** (not stored, ruling 26): three `uint8_t` fields take the first three of the reserved bytes:
`pull_phase` (offset 263; `ICASH_PHASE_GROUPS` 0, `ICASH_PHASE_ITEMS` 1, in the header now), `groups_listed` (264:
a complete group list in this session), `groups_before_push` (265: a category add of unknown outcome); `reserved`
becomes 6 bytes at 266. The size stays 4,368; only the pin of `reserved` in `icashsync_layout_test` moves. During the
GROUPS phase the pull cursor fields (`pull_offset`, `pull_prev`, `pull_count`, `pull_unsorted`) are the group list's.

**A pull is the group list, then the item pages.** Every place of icash 9.2 that starts a pull ("ITEMS offset 0" of
rows 2 and 7) now starts GROUPS offset 0. Order, because names and gone categories are known before items name them,
and a lost add is bound before the item pages. Pick (icash 9.2) becomes:

| # | when | call |
|---|---|---|
| 1 | `pull_active` | phase GROUPS: GROUPS {`pull_offset`, `pull_prev`, `pull_count`, `UNSORTED` if `pull_unsorted`}; phase ITEMS: ITEMS as before |
| 2a | `groups_listed` 1, `groups_before_push` 0 and c = `pos_category_next_waiting(catalog, 0)` > 0 | GROUP_ADD {id c, rev} for kind ADD, GROUP_UPDATE {id c, rev, group} otherwise |
| 2 | as before (item pushes; "a pull first" is GROUPS offset 0) | |
| 3 to 10 | as before; row 7 starts GROUPS offset 0 | |

Row 2a before row 2 pushes a category add before the product changes that need it; `pos_next_waiting` holds those
back until then (9.3). Row 2a never starts a pull itself: with no complete group list yet, or after an add of unknown
outcome, category changes wait for the next pull, which comes at once on a fresh start (row 7, `pull_started_utc`
0), after every push and after a lost add (`pull_wanted`), and otherwise every 10 minutes. So a group list that keeps
failing holds back only category pushes, never product pushes, and causes no extra calls. One call in flight, one call per wall second, back-off and `max_emit` 3 are unchanged.

**Folds** (icash 9.3 and 9.4 hold; additions):

| signal, case | effect |
|---|---|
| `started` GROUPS offset 0 | `pull_active` 1, `pull_phase` GROUPS, `pull_wanted` 0, `pull_started_utc`, cursor 0, `pull_unsorted` 0 |
| `started` ITEMS offset 0 | as before, and `pull_phase` ITEMS |
| `ended` GROUPS OK, END | when `pull_count + done.put > 0`: `groups_listed` 1, `groups_before_push` 0; then `pull_phase` ITEMS, cursor 0, `pull_unsorted = sort_off` |
| `ended` GROUPS OK, not END | `pull_offset += rows`, `pull_prev = last_id`, `pull_count += put`, `pull_unsorted` \|= UNSORTED; at `ICASH_GROUP_PAGES_MAX` (2) x 100 rows: `pull_phase` ITEMS, cursor 0 |
| `ended` GROUPS, outcome REFUSED, BAD_ANSWER or TOO_LARGE | the failure of icash 9.4 (back-off), then `pull_phase` ITEMS, cursor 0: the POS answered but the list is unusable (the undocumented call may have gone), so the item pages are not held back by it; status shows the failure at each pull |
| `ended` GROUPS, other failures | icash 9.4: the same page after the back-off |
| `ended` GROUP_ADD or GROUP_UPDATE, OK | `pull_wanted` 1 |
| `ended` answer CHANGE_REFUSED (any write op) | as before |
| `ended` GROUP_ADD, TIMEOUT, UNREACHABLE, BAD_ANSWER, TOO_LARGE or GIVEN_UP | the failure of 9.4, and `groups_before_push` 1, `pull_wanted` 1 |

An empty group list (no row put) neither sets `groups_listed` nor clears `groups_before_push`: a lost add is only
retried after a list that could have bound it.

**Reactor** (icash 9.1): `icash.counts` carries the sums of `pos_change_counts` and `pos_category_change_counts`, so
`get_sync_status` counts category changes too. The note of a build refusal of a write op is STALE (not
NOT_CONFIGURED) when, for GROUP_ADD and GROUP_UPDATE, `pos_category_push(catalog, arg.id)` is false, not WAITING, at
another rev or not pushable; and, for ADD and UPDATE, also when the item change's `group` is local.

**Restart.** A zeroed slice has `groups_listed` 0: the first call is GROUPS offset 0 (a login first), no category is
pushed before a complete group list, and an add whose answer was lost before the restart is bound by its name.

**Calls**: a catalog pull is now 1 group page and 3 item pages every 10 minutes (24 calls an hour instead of 18),
well under the POS limit of 20 per 5 s at one call per second.

## 12. Tools (`postool`)

Three tools are appended to the end of `postool_tools`, in this order, after `get_product_change` (indices 7, 8, 9:
the index of a tool is in the log). `postool_ctx_t` does not change: `keys` holds group refs for the category
listings. Common rules of pos 11.1 and the postool README hold (argument order, errors, budget, refusals as
`is_error` with `Refused: `, write answers). Numbers in texts are written from their constants
(`POS_NAME_BYTES`, `POS_CATEGORY_ORDER_MAX`, `POS_GROUPS_CAP`).

### 12.1 Shared rules

- **`category` argument** (all tools that take it, changed from pos 11.1): a string; the lowest category, not GONE,
  whose view name is fold-equal; else `new-<digits>` (1 to 10 digits, no leading 0) naming a key
  (`pos_category_of_key`); else 1 to 10 digits naming a slot's outside id (GONE ones too, so the refusal can say so).
  Otherwise `unknown category; list_categories shows them`; not a string: `category must be a string`.
- **`order` argument**: a JSON integer whose source text is `[0-9]{1,4}`, 0..9999; else `order must be a whole
  number from 0 to 9999`.
- **`name`** as pos 11.1.
- **Category id**: the outside id, or `new-<key>` while local.
- **Category line** (list_categories, and after every category answer):
  `<id> | <name> | <on> on sale, <r> retired[, <d> deleted on the POS] | <defaults> | order <o> | <stand> | <sync>[ |
  empty][ | name shortened]`, where `<name>` is the view name (`(no name)` when empty, control bytes as spaces),
  `, <d> deleted on the POS` only when d > 0, `<defaults>` is `defaults: tax group <t>, unit <u>` or `no defaults`,
  `<o>` the view order or `-` when unknown, `<stand>` is `no stand`, `stand <stand name>` (`stand <id>` when the name
  is empty) or `stand -` when not LISTED, `<sync>` is `on the POS`, `change waiting`, `last change failed: <reason>`
  (`no reason given`) or `-`, ` | empty` when the view says empty, ` | name shortened` when the view name is cut.
- Write tools submit one command; outcome by the first fact: `pos.rejected` (refusal; `NO_CHANGE` is the
  "Unchanged" answer), `pos.category_change_set` (success: the category is the fact's `group`),
  `pos.category_dropped` (discarded), none: `the catalog did not answer the request`.

### 12.2 `list_categories` (changed)

Flags, title and schema unchanged (no arguments). New description:

> Lists the menu categories (the POS's item groups): number, name, how many products are on sale and retired, the
> tax group and unit a new product of that category gets unless add_product is told otherwise, the order number and
> the stand (the bar printer its orders print on) as the POS has them, and whether a change asked for here is
> waiting or failed. Changes asked for here and not yet on the POS are shown on top. A category added here has the
> number new-N until the POS gives it one; both work as category in the other tools. A category that holds no
> product at all is marked empty. Changes nothing.

Output: first line as before (`<n> categories.`, `1 category.`, `0 categories. The POS menu has not been read yet.`)
with n the number of lines; then one category line per category in `pos_group_list` order, GONE ones left out. What
changes against today: the description; four columns after the defaults (`order`, stand, sync, and ` | empty`);
`, <d> deleted on the POS` in the counts; local categories are listed; gone ones are not.

```
3 categories.
5 | Cocktails | 12 on sale, 1 retired | defaults: tax group 2, unit 1 | order 3 | no stand | on the POS
9 | Entry | 3 on sale, 0 retired, 1 deleted on the POS | defaults: tax group 2, unit 1 | order 7 | stand Door printer | on the POS
new-2 | Specials | 0 on sale, 0 retired | no defaults | order 0 | no stand | change waiting | empty
```

Before the first group list a category reads `... | order - | stand - | -`.

### 12.3 `add_category`

Title `Add a category`, flags 0. Description:

> Asks the POS to add a menu category (an item group). Needs name (at most 56 bytes: about 28 Cyrillic or 56 Latin
> letters); order, the category's order number on the POS from 0 to 9999, is optional (the POS gives 0 without it).
> The category gets no stand (bar printer); a stand is set in the POS back office. Not immediate: the category is
> marked "change waiting" and numbered new-N until the POS has accepted it; products can already be added to it or
> moved into it, and they follow it to the POS. Refused if another category already has the name (case does not
> matter).

Schema:

```json
{"type":"object","properties":{"name":{"type":"string","description":"Category name, 1 to 56 bytes (about 28 Cyrillic or 56 Latin letters)."},"order":{"type":"integer","minimum":0,"maximum":9999,"description":"Order number of the category on the POS, from 0 to 9999; leave out for 0."}},"required":["name"],"additionalProperties":false}
```

Missing name: `name is required`. Submits `pos.request_category_add` (mask `NAME`, plus `ORDER` when given).

```
Requested; not yet on the POS.
new-2 | Specials | 0 on sale, 0 retired | no defaults | order 0 | no stand | change waiting | empty
```

Refused (example): `Refused: category 9 already has that name.` followed by the line of 9.

### 12.4 `update_category`

Title `Change a category`, flags `MCP_TOOL_IDEMPOTENT`. Description:

> Asks the POS to rename a menu category or change its order number. Needs category (name or number from
> list_categories) and at least one of name (at most 56 bytes) and order (from 0 to 9999). The category keeps its
> products and everything else it has on the POS. Changes asked for while an earlier change of the same category is
> still waiting are merged into it. Not immediate: the category is marked "change waiting" until the POS has
> accepted it. Refused for a category that has a remark, a picture, accounting codes or a stand on the POS, because
> a change sent from here would erase them: change such a category in the POS back office. Refused if another
> category already has the new name (case does not matter).

Schema:

```json
{"type":"object","properties":{"category":{"type":"string","description":"The category to change: its name or number from list_categories, for example 5 or new-2."},"name":{"type":"string","description":"New name, 1 to 56 bytes."},"order":{"type":"integer","minimum":0,"maximum":9999,"description":"New order number, from 0 to 9999."}},"required":["category"],"additionalProperties":false}
```

Missing category: `category is required`; neither name nor order: `give at least one of name and order`. Submits
`pos.request_category_change` with the mask of the given fields.

```
Requested; not yet on the POS.
5 | House cocktails | 12 on sale, 1 retired | defaults: tax group 2, unit 1 | order 3 | no stand | change waiting
```

Unchanged: `Unchanged; the category already reads so.` and the line.

### 12.5 `remove_category`

Title `Remove a category`, flags `MCP_TOOL_DESTRUCTIVE | MCP_TOOL_IDEMPOTENT`. Description:

> Categories cannot be deleted through the POS's interface for this server: a person deletes an empty category in
> the POS back office (Стоки, Артикулни групи). Needs category (name or number from list_categories). For a category
> on the POS this changes nothing: it answers whether the category is empty and, if not, lists the products still
> in it, which update_product can move to another category (products deleted on the POS can only be moved in the
> back office). A category added here whose addition the POS refused is discarded instead, as it never reached the
> POS.

Schema:

```json
{"type":"object","properties":{"category":{"type":"string","description":"The category: its name or number from list_categories, for example 5 or new-2."}},"required":["category"],"additionalProperties":false}
```

Behaviour by the view (no command unless stated); `<label>` is `category <id> (<name>)`:

- GONE: `Refused: category <id> is gone from the POS.`
- on the POS, empty: `Refused: the POS does not let this server delete categories; <label> holds no products, so a
  person can delete it in the POS back office (Стоки, Артикулни групи).` and the category line.
- on the POS, not empty: `Refused: the POS does not let this server delete categories; <label> still holds <n>
  products. Move them to another category with update_product, then a person can delete it in the POS back office
  (Стоки, Артикулни групи).` (`1 product`), then the category line, then the product lines of `pos_list` with this
  category and `include_retired`, within the budget; a cut list ends `<m> more not shown; list_products with
  category <id> and include_retired shows them.`
- local, add WAITING: `Refused: <label> is still waiting to be added to the POS and cannot be withdrawn now; once it
  is on the POS, a person can delete it in the POS back office (Стоки, Артикулни групи).` and the category line.
- local, add FAILED: submits `pos.request_category_discard`. Discarded: `Removed; the POS had refused to add it, so it
  never reached the POS.` `CATEGORY_IN_USE`: `Refused: <n> products wait to go into <label>; give them another
  category with update_product, or remove them with remove_product, first.` (`1 product waits`), then the product
  lines of the products whose change names it.

```
Refused: the POS does not let this server delete categories; category 5 (Cocktails) still holds 2 products. Move them to another category with update_product, then a person can delete it in the POS back office (Стоки, Артикулни групи).
5 | Cocktails | 1 on sale, 1 retired | defaults: tax group 2, unit 1 | order 3 | no stand | on the POS
17 | Gin tonic | 6.50 EUR | Cocktails | on sale | on the POS
19 | Old fashioned | 8.00 EUR | Cocktails | retired | on the POS
```

### 12.6 Refusal texts of category requests

| reason | text after `Refused: ` |
|---|---|
| `DUPLICATE_NAME` | `category <other id> already has that name.` and the other's category line |
| `GROUPS_FULL` | `the catalog holds 64 categories, the most it can.` |
| `CATEGORY_LOCKED` | `category <id> has settings on the POS that a change sent from here would erase (a remark, a picture, accounting codes or a stand); change it in the POS back office.` |
| `CATEGORY_NAME_CUT` | `the POS name of category <id> is longer than 56 bytes and a change sent from here would cut it; give a new name as well, or change it in the POS back office.` |
| `CATEGORY_GONE` | `category <id> is gone from the POS.` (also for `add_product` and `update_product`) |
| `BAD_NAME` | `the name is not valid text.` |
| `BAD_ORDER` | `the order must be a whole number from 0 to 9999.` |
| `UNKNOWN_GROUP` | `unknown category.` |
| other | `the catalog did not accept the request (reason <code>).` |

### 12.7 Changes to the product tools

- `list_products`: arguments and description unchanged; `category` follows 12.1, and lines show view names of
  categories (a waiting rename or a local category's name).
- `add_product`: one sentence appended to the description: `The category may be one still waiting to be added
  (new-N): the product then waits until the category is on the POS.` Refusal `CATEGORY_GONE` (12.6).
- `update_product`: after `A new category replaces all the product's categories.` insert `It may be a category still
  waiting to be added (new-N): the change then waits until the category is on the POS.` Refusal `CATEGORY_GONE`.
- `get_product_change`: shows product changes only; there is no `get_category_change` (list_categories shows each
  category's sync state and reason, and a retry is the same request again). Description: append `Changes of
  categories are shown by list_categories.` With `product_id` whose change waits for a local category, the first
  line is `<id>: change waiting until category new-<k> is on the POS.`, or, when that category's add failed, `<id>:
  change waiting; category new-<k> was not added to the POS: <reason>`. Without `product_id`, when category changes
  exist, a second line `Category changes: <w> waiting, <f> failed; list_categories shows them.` follows the first
  line, and a first line with no product change reads `0 changes: no product change is waiting for the POS.`; with
  no change of either kind it stays `0 changes: nothing is waiting for the POS.`

## 13. Replay and deployment

**First start of the new build over the production log.** The log holds only ids 0x0700..0x074A of `catalog`. Every
existing command and fold behaves as before on such facts (7.2 and 8.2 change only cases that need a local ref, a
LISTED or a GONE category, none of which an old log can produce), so replay gives the first 104,480 bytes of the
slice exactly as the old build had them, and a zeroed `categories` part. Visible differences: `list_categories`
gains its columns, reading `order - | stand - | -` for every category; `list_products` is byte-identical.

**The first pull after it.** The sync starts with a group list (11.2). For each listed category the catalog appends
one `pos.category_set` (LISTED, order, stand); a `pos.group_set` only where the list's name differs from the stored
one (a category no item names, such as an empty scratch category, or a name item pages could not split); no
`category_gone`, because every category in the log was learned from an item that is in the list. The item pages
then add nothing: they are unchanged. A second pull appends nothing.

**Rollback.** The old build stops on an unknown type in the log (`APP_E_REPLAY`). Before deploying, copy the log;
rolling back after the first group list needs that copy (and loses the facts written since).

Required test (T270e, `icjoint_deploy_test`): (1) run the existing pull and push scenario of the joint tests with the
fake's group calls answering 404, so the sync records the GROUPS failure and goes on; assert that the log holds no
id above 0x074A; (2) restart (`ij_restart`: a fresh hub, the durable facts replayed); assert the replay succeeds, the
first 104,480 slice bytes equal those before the restart, the category part is zero, `list_products` is byte-equal
and `list_categories` shows `order - | stand - | -`; (3) switch the group calls on (with one extra empty category in
the fake) and tick until the first pull ends; assert the facts written are exactly one `pos.category_set` per listed
category plus one `pos.group_set` for the extra one, `list_products` is byte-equal to step 2, and a second pull
writes nothing. The catalog implementer also writes `catalog_compat_test`: a fixed script of pre-change commands
(pulls with groups from items, add, merge, done, refused, retire, deleted and gone items) produces no fact id above
0x074A, leaves the category part zero, gives views, group names and `pos_group_list` equal to hand-written expected
values, and folded again into a zeroed slice gives the same 117,296 bytes.

## 14. Live checklist for the lead (after deployment)

The scratch values are in the private note on item groups (section 6, end state): scratch category A (made first),
scratch category B, and the scratch product. Use no other category or product. Write every answer down verbatim.

1. [ ] Before deploying: copy the log; save the text of `list_products` with `include_retired` and of
   `list_categories`.
2. [ ] After the first pull: `list_categories` shows every category with an order and `no stand` or a stand, A and B
   `| empty`; compare order numbers with the back office's group page. `list_products` text equals the saved one.
   `get_sync_status` shows no failure.
3. [ ] Rename B to a Cyrillic name starting with `TEST-` (`update_category`); when `on the POS`, check in the back
   office that the name round-trips byte for byte and the order is still 0 (trap 1: the name and order were sent).
4. [ ] Re-order B to 98, then check the name is kept. Set it to 1 and look at the device's category screen: where
   does B appear, and does the device need a sync? Record what the order does; then set it back to 0.
5. [ ] With the private guard script (not through `clubd`), rename B to A's name: does the POS refuse (record the
   text) or accept a duplicate? Rename B back. `clubd` itself refuses duplicates before any call.
6. [ ] Move the scratch product into A (`update_product` with category A), wait for `on the POS`, check in the back
   office; `remove_category` A lists it and refuses; move it back to its original category; A is `empty` again.
7. [ ] In the back office give A a remark: after the next pull (or `sync_now`) `update_category` on A is refused as
   locked. Clear the remark; after the next pull it is accepted. Then give A a stand in the back office: refused as
   locked again. With the guard script send one update of A with its name, its order and `SaleItemGroupStandID` of
   that stand: does the stand survive (open question 1)? Remove the stand by hand.
8. [ ] Optional, recommended (open question 2): `add_category` with a `TEST-` name; check `new-N` turns into a number
   and `mode` was `created` (one call in the request record). This makes one more category no tool can delete.
9. [ ] The owner deletes A, B (and the one of step 8) in the back office (Стоки, Артикулни групи). After the next pull
   they are no longer listed and nothing failed.

## 15. Tests the implementers write

Section 9 of `plan/wave2.md` applies to `catalog`. Each test is named after its behaviour.

**catalog** (`catalog_category_test`, `catalog_category_fold_test`, `catalog_compat_test`, and the updated
`catalog_layout_test`):

- layout: every new payload's size and offsets; `pos_category_t`, `pos_categories_t`, the slice size 117,296 and the
  offset 104,480 of `categories`; 33 rows passing `ev_table_check`; the wiring validates with depth 2, fan-out 8.
- fold: each row of 8.1 and 8.2, including `n_unapplied`, freeing a change on gone, zeroing the entry on
  `group_dropped` and `category_dropped`, replacing the local ref in item changes; every fact twice gives the bytes of
  once.
- reactor: every rejection of section 7 in check order; name put that binds (waiting add, failed add,
  case-insensitively, not when cut, not for a known id) and that does not; `put_group` binds and is ignored for a
  LISTED category; `put_category` unchanged yields nothing, changed yields `category_set`, gone for a gap (at most 6),
  P >= X nothing, failed waiting update on EXTRAS and on a cut name without rename; `categories_complete` above the
  last id (at most 8), nothing for count 0, never a local slot; merge of two requests (rev 2, union mask); a request
  on a local add merges into it; done with an equal and with a lower rev, for an add (the ref is replaced in item
  changes) and an update; done of an add with a taken id fails it; refused equal and stale; invalid reason stored
  empty; retry of a failed change skips `NO_CHANGE`; discard and `CATEGORY_IN_USE`; `request_add` and
  `request_change` into a local category and into a gone one.
- capacity: the 64th slot, then eviction of a gone category before an unreferenced one, never a local one or one with
  a change, then `GROUPS_FULL`; the key and change counters at their maximum.
- view and selectors: overlay of name and order, a failed update not overlaid, a local failed add overlaid; order
  known or not; counts and `empty`; `pos_category_push` for add and update (name and order sent back, `send_order`),
  pushable in each case; `pos_category_next_waiting` skips unpushable; `pos_next_waiting` skips product changes that
  wait for a local category and returns them after the add is done; `pos_group_by_name` skips gone; NULL and 0 inputs.
- replay and compatibility: section 13 (`catalog_compat_test`), and a scripted session of every new command replayed
  into a zeroed slice gives the same bytes.

**postool**: every argument error of 12.1 to 12.5 in check order; each new tool's output byte for byte over a fixture
built through the hub, every refusal of 12.6, the "Unchanged" and "Removed" answers, each `remove_category` case;
`list_categories` before and after a group list, with local, waiting, failed, empty and deleted counts; the changed
product tool texts of 12.7; ten tools in order, titles, flags, descriptions, schemas parse; `postool_args_fuzz`
covers the three new tools.

**icashwire**: GROUPS body byte for byte; GROUP_ADD with and without order; GROUP_UPDATE with all fields and a
negative order read from the POS; every build refusal of 11.1; the trap-2 path test of 11.1; GROUPS rows: valid,
each invalid field, name and stand name cut with their flags, each `EXTRAS` cause, an unknown key with a value and
with null, ids as strings, the id above `ICASH_GROUP_ID_MAX` skipped (also on an item), unsorted rows, last page by
short page and by `TotalRecords`, `categories_complete` count 0 when unsorted; GROUP_ADD answers: created, missing
id, mode missing or `updated` (MALFORMED), status 0 (`category_refused`); GROUP_UPDATE answers: updated, created
(refused with the fixed reason), id mismatch (MALFORMED), status 0; `icash_parse_fuzz` and `icash_build_fuzz` cover
the three ops.

**icashsync**: pick rows 1 and 2a in priority order (a pull starts with GROUPS; category pushes only after a group
list, before product pushes, never during a pull; a failing group list holds back category pushes only and starts
no extra pull); the fold rows of 11.2 including the skip of the group phase on
REFUSED, BAD_ANSWER and TOO_LARGE and the repeat on TIMEOUT; an empty list does not set `groups_listed`; a lost add
sets `groups_before_push` and the next push waits for a list; the STALE note for group writes; counts include
category changes; the first tick from a zeroed slice asks for GROUPS.

**joint** (`systems/club/icash/joint`): the fake gains `get-sale-item-groups` (sort, order, paging, the 13 fields),
`add-sale-item-group` (create; with `EditSaleItemGroupID` an update that blanks every field left out, as the real
one), `edit-sale-item-group` that creates (trap 2; asserted never called), and faults `LOST` and `REFUSE` for group
writes. Scenarios: `icjoint_deploy_test` (section 13); `icjoint_category_test`: add a category and a product into it
in one go (the group add goes out first, the product after with the new id), rename and re-order (the fake's record
keeps every field), a lost add bound by name and not made twice, a refused add (the reason shown, then discarded), an
update answered `created` (failed), a category deleted in the fake goes gone, a locked category is never pushed. The
existing scenarios' exchange counts grow by one GROUPS call per pull; no other assertion changes.

## 16. Implementation tasks

| task | paths | needs merged first | notes |
|---|---|---|---|
| T270a catalog | `systems/club/pos/catalog/**` | nothing (headers in tree) | append the 14 rows to `pos_types` and delete `src/catalog_category_types.c`; append `categories` to `pos_slice_t` (size assert 117,296); update in `catalog_layout_test` only the pins of the old contract (19 types and 8 + 11 ids, `pos_type(0x0708) == NULL` becomes `0x0710`, fold `n_in` 17, reactor `n_in` 16 and `n_emits` 17, slice size); README |
| T270b postool | `systems/club/pos/postool/**`, `tools/mcp-conformance.sh` | T270a (tests run through the hub) | update in `postool_table_test` the tool count, names, titles, flags and the `list_categories` description, and in `postool_list_test` the expected `list_categories` lines; add the three names after `get_product_change` and `remove_category` to `DESTRUCTIVE` in the conformance script; README |
| T270c icashwire | `systems/club/icash/icashwire/**` | T270a for its tests (`pos_category_push`); code can start now | `icashwire_refuse_test`: the refused op 8 becomes op 11; README |
| T270d icashsync | `systems/club/icash/icashsync/**` | T270a, T270c | `icashsync_layout_test`: `reserved` at 266; tests that assert ITEMS offset 0 as the first call of a pull now assert GROUPS offset 0; no other assertion changes; README |
| T270e joint | `systems/club/icash/joint/**` | T270a, T270c, T270d (branch cut from T270d) | merged together with T270d, since T270d alone changes the exchange counts of the existing joint scenarios |

The root's registry needs no new row: no module, toolset or adapter is added (the three tools are rows of
`postool`'s own table, appended at its end). Tool count after the change: 45 of `APP_TOOLS_MAX` 64; types 14 more of
`HUB_MAX_TYPES` 256. No BUCK file changes: the new sources are picked up by the existing globs.

## 17. Departures and open questions

Departures from `pos.md` and `icash.md`, decided here:

1. `pos.md` 13 sketched `pos.request_group_add` / `pos.request_group_change` from 0x0708 and group changes in their
   own slice. Here: three request commands (add, change, discard), the change inline in a per-category entry of the
   existing slice (no capacity of its own, one fold), and local refs instead of a separate group key in payloads.
2. `pos.put_group` from item pages no longer changes the name of a category the list describes (7.2).
3. A pull starts with the group list (11.2); an item add of unknown outcome keeps its rules, a category add has its
   own (`groups_before_push`).
4. Categories holding a remark, a picture, accounting codes or a stand, or an unknown field, cannot be changed from
   here (trap 1); an add makes no stand. "Copy the stand from a named or the most common category" was not chosen:
   the stand field is untested on writes, every category read live has none, and a stand decides which bar printer
   prints orders, which a person sets in the back office.
5. No `get_category_change`: `list_categories` carries each category's sync state.

Open questions for the lead, each with a recommendation:

1. **Stands.** A category with a stand is locked against changes from here, because sending `SaleItemGroupStandID`
   back is untested and a misspelled or ignored field would blank the bar printer routing. *Recommendation:* keep it
   locked; if step 7 of the checklist (with the guard script: an update of A that sends the stand back) shows the
   stand survives, a later task sends it and drops the stand from `EXTRAS`.
2. **One scratch add in production** (checklist step 8) leaves one more category only a person can delete.
   *Recommendation:* do it once; the add path (`mode`, id, `new-N` to number) is the one most likely to differ from
   the fake.
3. **Unknown fields lock a category** (11.1). If the vendor adds a harmless field, every category with a value in it
   becomes locked until the wire learns its name. *Recommendation:* keep the conservative rule: a lock shows as a
   refusal with a clear text, a blanked field cannot be undone.
4. **Order wording.** The tools call `SaleItemGroupOrder` "the order number on the POS" without saying how the device
   sorts by it, since that is not known. *Recommendation:* after checklist step 4, sharpen the `add_category` and
   `update_category` descriptions in a small follow-up.
