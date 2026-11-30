#include <string.h>

#include "systems/club/pos/catalog/src/catalog_internal.h"

static uint32_t saturating_up(uint32_t count) {
    return count == UINT32_MAX ? count : count + 1u;
}

static uint32_t counted_down(uint32_t count) {
    return count == 0 ? 0 : count - 1u;
}

static uint32_t next_after(uint32_t next, uint32_t used) {
    uint32_t after = saturating_up(used);
    return next > after ? next : after;
}

static void unapplied(pos_slice_t *catalog) {
    catalog->n_unapplied = saturating_up(catalog->n_unapplied);
}

static void free_change_of(pos_slice_t *catalog, uint32_t key) {
    uint32_t slot = pos_change_at_key(catalog, key);
    if (slot == POS_MISSING) return;
    memset(&catalog->changes[slot], 0, sizeof catalog->changes[slot]);
    catalog->n_changes = counted_down(catalog->n_changes);
}

static pos_item_t *held_item(pos_slice_t *catalog, uint32_t key) {
    uint32_t slot = key == 0 ? POS_MISSING : pos_item_at(catalog, key);
    return slot == POS_MISSING ? NULL : &catalog->items[slot];
}

static pos_item_t *item_for(pos_slice_t *catalog, uint32_t key) {
    pos_item_t *item = held_item(catalog, key);
    uint32_t slot;
    if (item != NULL || key == 0) return item;
    slot = pos_item_at(catalog, 0);
    if (slot == POS_MISSING) return NULL;
    item = &catalog->items[slot];
    memset(item, 0, sizeof *item);
    item->key = key;
    catalog->n_items++;
    return item;
}

static void fold_item_set(pos_slice_t *catalog, const ev_t *event) {
    pos_item_set_t set;
    pos_item_t *item;
    if (!ev_get(event, pos_type(POS_ITEM_SET), &set, sizeof set) || set.key == 0) return;
    item = item_for(catalog, set.key);
    if (item == NULL) {
        unapplied(catalog);
        return;
    }
    item->pos_id = set.pos_id;
    item->price_cents = set.price_cents;
    item->tax_group = set.tax_group;
    item->unit = set.unit;
    memcpy(item->groups, set.groups, sizeof item->groups);
    item->n_groups = set.n_groups;
    item->status = set.status;
    item->forbid = set.forbid;
    memcpy(item->inv, set.inv, sizeof item->inv);
    item->flags = (uint8_t)((item->flags & POS_FLAG_NAME_CUT) | POS_FLAG_PULLED | (set.flags & POS_PUT_ITEM_FLAGS));
    if ((set.flags & POS_FLAG_OUTSIDE) != 0) item->last = POS_LAST_OUTSIDE;
    if (set.status == POS_STATUS_DELETED) free_change_of(catalog, set.key);
    catalog->next_key = next_after(catalog->next_key, set.key);
}

static void fold_item_named(pos_slice_t *catalog, const ev_t *event) {
    pos_item_named_t named;
    pos_item_t *item;
    if (!ev_get(event, pos_type(POS_ITEM_NAMED), &named, sizeof named)) return;
    item = held_item(catalog, named.key);
    if (item == NULL) {
        unapplied(catalog);
        return;
    }
    memcpy(item->name, named.name, sizeof item->name);
    item->flags = (uint8_t)((item->flags & ~POS_FLAG_NAME_CUT) | (named.flags & POS_FLAG_NAME_CUT));
    if ((named.flags & POS_FLAG_OUTSIDE) != 0) item->last = POS_LAST_OUTSIDE;
}

static void fold_item_gone(pos_slice_t *catalog, const ev_t *event, bool dropped) {
    pos_key_t gone;
    pos_item_t *item;
    if (!ev_get(event, pos_type(dropped ? POS_ITEM_DROPPED : POS_ITEM_GONE), &gone, sizeof gone)) return;
    item = held_item(catalog, gone.key);
    if (item == NULL) return;
    free_change_of(catalog, gone.key);
    if (!dropped) {
        item->flags = (uint8_t)(item->flags | POS_FLAG_GONE);
        return;
    }
    memset(item, 0, sizeof *item);
    catalog->n_items = counted_down(catalog->n_items);
}

static void fold_group_set(pos_slice_t *catalog, const ev_t *event) {
    pos_group_t group;
    uint32_t slot;
    if (!ev_get(event, pos_type(POS_GROUP_SET), &group, sizeof group) || group.group == 0) return;
    slot = pos_group_at(catalog, group.group);
    if (slot == POS_MISSING) {
        slot = pos_group_at(catalog, 0);
        if (slot == POS_MISSING) {
            unapplied(catalog);
            return;
        }
        catalog->n_groups++;
    }
    catalog->groups[slot] = group;
}

static void fold_group_dropped(pos_slice_t *catalog, const ev_t *event) {
    pos_group_id_t dropped;
    uint32_t slot;
    if (!ev_get(event, pos_type(POS_GROUP_DROPPED), &dropped, sizeof dropped) || dropped.group == 0) return;
    slot = pos_group_at(catalog, dropped.group);
    if (slot == POS_MISSING) return;
    memset(&catalog->groups[slot], 0, sizeof catalog->groups[slot]);
    pos_category_entry_freed(catalog, slot);
    catalog->n_groups = counted_down(catalog->n_groups);
}

static void fold_rejected(pos_slice_t *catalog, const ev_t *event) {
    pos_rejected_t rejected;
    if (!ev_get(event, pos_type(POS_REJECTED), &rejected, sizeof rejected)) return;
    catalog->n_rejected = saturating_up(catalog->n_rejected);
}

static uint32_t change_slot_for(const pos_slice_t *catalog, uint32_t change, bool *fresh) {
    uint32_t slot = pos_change_at(catalog, change);
    *fresh = slot == POS_MISSING;
    return *fresh ? pos_change_at(catalog, 0) : slot;
}

static void write_change(pos_change_t *change, const pos_change_set_t *set) {
    change->change = set->change;
    change->rev = set->rev;
    change->key = set->key;
    change->price_cents = set->price_cents;
    change->group = set->group;
    change->tax_group = set->tax_group;
    change->unit = set->unit;
    change->kind = set->kind;
    change->state = POS_STATE_WAITING;
    change->mask = set->mask;
    change->forbid = set->forbid;
    memset(change->reason, 0, sizeof change->reason);
}

static void create_local(pos_slice_t *catalog, uint32_t slot, uint32_t key) {
    pos_item_t *item = &catalog->items[slot];
    memset(item, 0, sizeof *item);
    item->key = key;
    item->flags = POS_FLAG_LOCAL;
    item->status = POS_STATUS_NORMAL;
    pos_club_inv(key, item->inv);
    catalog->n_items++;
}

static void fold_change_set(pos_slice_t *catalog, const ev_t *event) {
    pos_change_set_t set;
    uint32_t slot, item_slot = POS_MISSING;
    bool fresh, needs_item;
    if (!ev_get(event, pos_type(POS_CHANGE_SET), &set, sizeof set) || set.change == 0 || set.key == 0) return;
    needs_item = set.kind == POS_CHANGE_ADD && pos_item_at(catalog, set.key) == POS_MISSING;
    if (needs_item) item_slot = pos_item_at(catalog, 0);
    slot = change_slot_for(catalog, set.change, &fresh);
    if (slot == POS_MISSING || (needs_item && item_slot == POS_MISSING)) {
        unapplied(catalog);
        return;
    }
    if (fresh) {
        memset(&catalog->changes[slot], 0, sizeof catalog->changes[slot]);
        catalog->n_changes++;
    }
    write_change(&catalog->changes[slot], &set);
    if (needs_item) create_local(catalog, item_slot, set.key);
    catalog->next_change = next_after(catalog->next_change, set.change);
    catalog->next_key = next_after(catalog->next_key, set.key);
}

static pos_change_t *held_change(pos_slice_t *catalog, uint32_t change) {
    uint32_t slot = change == 0 ? POS_MISSING : pos_change_at(catalog, change);
    return slot == POS_MISSING ? NULL : &catalog->changes[slot];
}

static void fold_change_named(pos_slice_t *catalog, const ev_t *event) {
    pos_change_named_t named;
    pos_change_t *change;
    if (!ev_get(event, pos_type(POS_CHANGE_NAMED), &named, sizeof named)) return;
    change = held_change(catalog, named.change);
    if (change != NULL) memcpy(change->name, named.name, sizeof change->name);
}

static void apply_done(pos_item_t *item, const pos_change_t *change) {
    if ((change->mask & POS_FIELD_NAME) != 0) {
        memcpy(item->name, change->name, sizeof item->name);
        item->flags = (uint8_t)(item->flags & ~POS_FLAG_NAME_CUT);
    }
    if ((change->mask & POS_FIELD_PRICE) != 0) item->price_cents = change->price_cents;
    if ((change->mask & POS_FIELD_GROUP) != 0) {
        memset(item->groups, 0, sizeof item->groups);
        item->groups[0] = change->group;
        item->n_groups = 1;
        item->flags = (uint8_t)(item->flags & ~POS_FLAG_GROUPS_CUT);
    }
    if ((change->mask & POS_FIELD_SALES) != 0) item->forbid = change->forbid;
    if ((item->flags & POS_FLAG_LOCAL) != 0) {
        item->tax_group = change->tax_group;
        item->unit = change->unit;
        item->flags = (uint8_t)(item->flags & ~POS_FLAG_LOCAL);
    }
    item->last = POS_LAST_APPLIED;
}

static void fold_change_applied(pos_slice_t *catalog, const ev_t *event) {
    pos_change_applied_t applied;
    pos_change_t *change;
    pos_item_t *item;
    if (!ev_get(event, pos_type(POS_CHANGE_APPLIED), &applied, sizeof applied)) return;
    change = held_change(catalog, applied.change);
    item = held_item(catalog, applied.key);
    if (change == NULL || item == NULL || change->key != applied.key) return;
    item->pos_id = applied.pos_id;
    if (applied.outcome == POS_APPLIED_DONE) {
        apply_done(item, change);
        free_change_of(catalog, applied.key);
    } else if (applied.outcome == POS_APPLIED_STILL_WAITING) {
        change->kind = POS_CHANGE_UPDATE;
        change->state = POS_STATE_WAITING;
        memset(change->reason, 0, sizeof change->reason);
    }
}

static void fold_change_failed(pos_slice_t *catalog, const ev_t *event) {
    pos_failure_t failed;
    pos_change_t *change;
    if (!ev_get(event, pos_type(POS_CHANGE_FAILED), &failed, sizeof failed)) return;
    change = held_change(catalog, failed.change);
    if (change == NULL) return;
    change->state = POS_STATE_FAILED;
    memcpy(change->reason, failed.reason, sizeof change->reason);
}

void pos_fold(void *slice, const ev_t *event) {
    pos_slice_t *catalog = slice;
    if (catalog == NULL || event == NULL) return;
    switch (event->h.type) {
    case POS_ITEM_SET: fold_item_set(catalog, event); break;
    case POS_ITEM_NAMED: fold_item_named(catalog, event); break;
    case POS_ITEM_GONE: fold_item_gone(catalog, event, false); break;
    case POS_ITEM_DROPPED: fold_item_gone(catalog, event, true); break;
    case POS_GROUP_SET: fold_group_set(catalog, event); break;
    case POS_GROUP_DROPPED: fold_group_dropped(catalog, event); break;
    case POS_CHANGE_SET: fold_change_set(catalog, event); break;
    case POS_CHANGE_NAMED: fold_change_named(catalog, event); break;
    case POS_CHANGE_APPLIED: fold_change_applied(catalog, event); break;
    case POS_CHANGE_FAILED: fold_change_failed(catalog, event); break;
    case POS_REJECTED: fold_rejected(catalog, event); break;
    case POS_CATEGORY_SET: pos_fold_category_set(catalog, event); break;
    case POS_CATEGORY_GONE: pos_fold_category_gone(catalog, event); break;
    case POS_CATEGORY_CHANGE_SET: pos_fold_category_change_set(catalog, event); break;
    case POS_CATEGORY_APPLIED: pos_fold_category_applied(catalog, event); break;
    case POS_CATEGORY_FAILED: pos_fold_category_failed(catalog, event); break;
    case POS_CATEGORY_DROPPED: pos_fold_category_dropped(catalog, event); break;
    default: break;
    }
}
