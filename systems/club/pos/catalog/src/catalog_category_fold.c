#include <string.h>

#include "systems/club/pos/catalog/src/catalog_internal.h"

static uint32_t next_past(uint32_t next, uint32_t used) {
    uint32_t after = used == UINT32_MAX ? used : used + 1u;
    return next > after ? next : after;
}

static void count_unapplied(pos_slice_t *catalog) {
    if (catalog->n_unapplied != UINT32_MAX) catalog->n_unapplied++;
}

static void recount_changes(pos_slice_t *catalog) {
    uint32_t slot, count = 0;
    for (slot = 0; slot < POS_GROUPS_CAP; slot++) {
        if (catalog->categories.entries[slot].change != 0) count++;
    }
    catalog->categories.n_changes = count;
}

static void free_category_change(pos_category_t *entry) {
    entry->change = 0;
    entry->rev = 0;
    entry->kind = 0;
    entry->state = 0;
    entry->mask = 0;
    entry->want_order = 0;
    memset(entry->want_name, 0, sizeof entry->want_name);
    memset(entry->reason, 0, sizeof entry->reason);
}

static pos_category_t *entry_at(pos_slice_t *catalog, uint32_t slot) {
    return &catalog->categories.entries[slot];
}

static uint32_t slot_of(const pos_slice_t *catalog, uint32_t group) {
    return group == 0 ? POS_MISSING : pos_group_at(catalog, group);
}

void pos_category_entry_freed(pos_slice_t *catalog, uint32_t slot) {
    memset(entry_at(catalog, slot), 0, sizeof *entry_at(catalog, slot));
    recount_changes(catalog);
}

void pos_fold_category_set(pos_slice_t *catalog, const ev_t *event) {
    pos_category_set_t set;
    pos_category_t *entry;
    uint32_t slot;
    if (!ev_get(event, pos_type(POS_CATEGORY_SET), &set, sizeof set) || set.group == 0) return;
    slot = slot_of(catalog, set.group);
    if (slot == POS_MISSING) {
        count_unapplied(catalog);
        return;
    }
    entry = entry_at(catalog, slot);
    entry->order = set.order;
    entry->stand = set.stand;
    memcpy(entry->stand_name, set.stand_name, sizeof entry->stand_name);
    entry->flags = (uint8_t)(entry->flags & ~(POS_PUT_CATEGORY_FLAGS | POS_CATEGORY_FLAG_GONE));
    entry->flags = (uint8_t)(entry->flags | POS_CATEGORY_FLAG_LISTED | (set.flags & POS_PUT_CATEGORY_FLAGS));
}

void pos_fold_category_gone(pos_slice_t *catalog, const ev_t *event) {
    pos_group_id_t gone;
    uint32_t slot;
    if (!ev_get(event, pos_type(POS_CATEGORY_GONE), &gone, sizeof gone)) return;
    slot = slot_of(catalog, gone.group);
    if (slot == POS_MISSING) return;
    entry_at(catalog, slot)->flags = (uint8_t)(entry_at(catalog, slot)->flags | POS_CATEGORY_FLAG_GONE);
    free_category_change(entry_at(catalog, slot));
    recount_changes(catalog);
}

static uint32_t local_slot_for(pos_slice_t *catalog, uint32_t group) {
    uint32_t slot = pos_group_at(catalog, 0);
    if (slot == POS_MISSING) return POS_MISSING;
    memset(&catalog->groups[slot], 0, sizeof catalog->groups[slot]);
    catalog->groups[slot].group = group;
    memset(entry_at(catalog, slot), 0, sizeof *entry_at(catalog, slot));
    entry_at(catalog, slot)->key = group - POS_GROUP_LOCAL;
    entry_at(catalog, slot)->flags = POS_CATEGORY_FLAG_LOCAL;
    catalog->n_groups++;
    return slot;
}

static uint32_t change_set_slot(pos_slice_t *catalog, const pos_category_change_set_t *set) {
    uint32_t slot = slot_of(catalog, set->group);
    if (slot != POS_MISSING || set->kind != POS_CHANGE_ADD) return slot;
    if (!pos_group_is_local(set->group) || set->group == POS_GROUP_LOCAL) return POS_MISSING;
    return local_slot_for(catalog, set->group);
}

static void write_category_change(pos_category_t *entry, const pos_category_change_set_t *set) {
    entry->change = set->change;
    entry->rev = set->rev;
    entry->kind = set->kind;
    entry->state = POS_STATE_WAITING;
    entry->mask = set->mask;
    entry->want_order = set->order;
    memcpy(entry->want_name, set->name, sizeof entry->want_name);
    memset(entry->reason, 0, sizeof entry->reason);
}

void pos_fold_category_change_set(pos_slice_t *catalog, const ev_t *event) {
    pos_category_change_set_t set;
    uint32_t slot;
    if (!ev_get(event, pos_type(POS_CATEGORY_CHANGE_SET), &set, sizeof set) || set.change == 0) return;
    slot = change_set_slot(catalog, &set);
    if (slot == POS_MISSING) {
        count_unapplied(catalog);
        return;
    }
    write_category_change(entry_at(catalog, slot), &set);
    catalog->categories.next_change = next_past(catalog->categories.next_change, set.change);
    if (pos_group_is_local(set.group)) {
        catalog->categories.next_key = next_past(catalog->categories.next_key, set.group - POS_GROUP_LOCAL);
    }
    recount_changes(catalog);
}

static void move_local_refs(pos_slice_t *catalog, uint32_t local, uint32_t group) {
    uint32_t slot;
    for (slot = 0; slot < POS_CHANGES_CAP; slot++) {
        if (catalog->changes[slot].change != 0 && catalog->changes[slot].group == local) {
            catalog->changes[slot].group = group;
        }
    }
}

static bool take_outside_id(pos_slice_t *catalog, uint32_t slot, uint32_t pos_group) {
    pos_category_t *entry = entry_at(catalog, slot);
    if (!pos_entry_is(entry, POS_CATEGORY_FLAG_LOCAL)) return true;
    if (pos_group == 0 || pos_group_is_local(pos_group) || pos_group_at(catalog, pos_group) != POS_MISSING) {
        return false;
    }
    move_local_refs(catalog, catalog->groups[slot].group, pos_group);
    catalog->groups[slot].group = pos_group;
    entry->flags = (uint8_t)(entry->flags & ~POS_CATEGORY_FLAG_LOCAL);
    return true;
}

static void apply_category_done(pos_slice_t *catalog, uint32_t slot) {
    pos_category_t *entry = entry_at(catalog, slot);
    pos_group_t *group = &catalog->groups[slot];
    if (entry->kind == POS_CHANGE_ADD) {
        entry->order = 0;
        entry->stand = 0;
        memset(entry->stand_name, 0, sizeof entry->stand_name);
    }
    if ((entry->mask & POS_CATEGORY_FIELD_NAME) != 0) {
        memcpy(group->name, entry->want_name, sizeof group->name);
        group->flags = (uint8_t)(group->flags & ~POS_FLAG_NAME_CUT);
    }
    if ((entry->mask & POS_CATEGORY_FIELD_ORDER) != 0) entry->order = entry->want_order;
    free_category_change(entry);
}

void pos_fold_category_applied(pos_slice_t *catalog, const ev_t *event) {
    pos_category_applied_t applied;
    uint32_t slot;
    if (!ev_get(event, pos_type(POS_CATEGORY_APPLIED), &applied, sizeof applied)) return;
    if (applied.outcome != POS_APPLIED_DONE && applied.outcome != POS_APPLIED_STILL_WAITING) return;
    slot = pos_category_at_change(catalog, applied.change);
    if (slot == POS_MISSING || catalog->groups[slot].group != applied.group) return;
    if (!take_outside_id(catalog, slot, applied.pos_group)) return;
    if (applied.outcome == POS_APPLIED_DONE) {
        apply_category_done(catalog, slot);
    } else {
        entry_at(catalog, slot)->kind = POS_CHANGE_UPDATE;
        entry_at(catalog, slot)->state = POS_STATE_WAITING;
        memset(entry_at(catalog, slot)->reason, 0, sizeof entry_at(catalog, slot)->reason);
    }
    recount_changes(catalog);
}

void pos_fold_category_failed(pos_slice_t *catalog, const ev_t *event) {
    pos_failure_t failed;
    uint32_t slot;
    if (!ev_get(event, pos_type(POS_CATEGORY_FAILED), &failed, sizeof failed)) return;
    slot = pos_category_at_change(catalog, failed.change);
    if (slot == POS_MISSING) return;
    entry_at(catalog, slot)->state = POS_STATE_FAILED;
    memcpy(entry_at(catalog, slot)->reason, failed.reason, sizeof entry_at(catalog, slot)->reason);
}

void pos_fold_category_dropped(pos_slice_t *catalog, const ev_t *event) {
    pos_group_id_t dropped;
    uint32_t slot;
    if (!ev_get(event, pos_type(POS_CATEGORY_DROPPED), &dropped, sizeof dropped)) return;
    slot = slot_of(catalog, dropped.group);
    if (slot == POS_MISSING) return;
    memset(&catalog->groups[slot], 0, sizeof catalog->groups[slot]);
    pos_category_entry_freed(catalog, slot);
    if (catalog->n_groups != 0) catalog->n_groups--;
}
