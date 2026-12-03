#include <string.h>

#include "systems/outside/shared/outside_money/tests/outside_money_model.h"

enum { PUT_FLAGS = POS_CATEGORY_FLAG_EXTRAS | POS_CATEGORY_FLAG_STAND_CUT };

static uint32_t slot_with_change(const outside_money_pos *pos, uint32_t change) {
    for (uint32_t slot = 0; change != 0 && slot < POS_GROUPS_CAP; slot++) {
        if (pos->groups[slot].group != 0 && pos->categories[slot].change == change) return slot;
    }
    return MODEL_NONE;
}

static void forget_change(outside_money_category *entry) {
    outside_money_category kept = *entry;
    memset(entry, 0, sizeof *entry);
    entry->key = kept.key;
    entry->order = kept.order;
    entry->stand = kept.stand;
    entry->flags = kept.flags;
    memcpy(entry->reserved, kept.reserved, sizeof kept.reserved);
    memcpy(entry->stand_name, kept.stand_name, sizeof kept.stand_name);
}

static void listed(outside_money_pos *pos, const pos_category_set *set) {
    uint32_t slot = set->group == 0 ? MODEL_NONE : model_find_group(pos, set->group);
    if (set->group == 0) return;
    if (slot == MODEL_NONE) {
        pos->n_unapplied = model_count_up(pos->n_unapplied);
        return;
    }
    outside_money_category *entry = &pos->categories[slot];
    entry->order = set->order;
    entry->stand = set->stand;
    memcpy(entry->stand_name, set->stand_name, sizeof entry->stand_name);
    entry->flags = (uint8_t)((entry->flags & ~(PUT_FLAGS | POS_CATEGORY_FLAG_GONE)) | POS_CATEGORY_FLAG_LISTED | (set->flags & PUT_FLAGS));
}

static void group_out(outside_money_pos *pos, uint16_t kind, uint32_t group) {
    uint32_t slot = group == 0 ? MODEL_NONE : model_find_group(pos, group);
    if (slot == MODEL_NONE) return;
    if (kind == OUTSIDE_FOREIGN_POS_CATEGORY_GONE) {
        pos->categories[slot].flags = (uint8_t)(pos->categories[slot].flags | POS_CATEGORY_FLAG_GONE);
        forget_change(&pos->categories[slot]);
        return;
    }
    memset(&pos->groups[slot], 0, sizeof pos->groups[slot]);
    memset(&pos->categories[slot], 0, sizeof pos->categories[slot]);
    pos->n_groups = model_count_down(pos->n_groups);
}

static uint32_t new_local(outside_money_pos *pos, uint32_t group) {
    uint32_t slot = model_find_group(pos, 0);
    if (group <= POS_GROUP_LOCAL || slot == MODEL_NONE) return MODEL_NONE;
    memset(&pos->groups[slot], 0, sizeof pos->groups[slot]);
    memset(&pos->categories[slot], 0, sizeof pos->categories[slot]);
    pos->groups[slot].group = group;
    pos->categories[slot].key = group - POS_GROUP_LOCAL;
    pos->categories[slot].flags = POS_CATEGORY_FLAG_LOCAL;
    pos->n_groups = model_count_up(pos->n_groups);
    return slot;
}

static void wanted(outside_money_pos *pos, const pos_category_change_set *set) {
    uint32_t slot = set->group == 0 ? MODEL_NONE : model_find_group(pos, set->group);
    if (set->change == 0) return;
    if (slot == MODEL_NONE && set->kind == POS_CHANGE_ADD) slot = new_local(pos, set->group);
    if (slot == MODEL_NONE) {
        pos->n_unapplied = model_count_up(pos->n_unapplied);
        return;
    }
    outside_money_category *entry = &pos->categories[slot];
    entry->change = set->change;
    entry->rev = set->rev;
    entry->kind = set->kind;
    entry->state = POS_STATE_WAITING;
    entry->mask = set->mask;
    entry->want_order = set->order;
    memcpy(entry->want_name, set->name, sizeof entry->want_name);
    memset(entry->reason, 0, sizeof entry->reason);
}

static bool adopt(outside_money_pos *pos, uint32_t slot, uint32_t pos_group) {
    if ((pos->categories[slot].flags & POS_CATEGORY_FLAG_LOCAL) == 0) return true;
    if (pos_group == 0 || pos_group >= POS_GROUP_LOCAL || model_find_group(pos, pos_group) != MODEL_NONE) return false;
    for (uint32_t change = 0; change < POS_CHANGES_CAP; change++) {
        bool local = pos->changes[change].change != 0 && pos->changes[change].group == pos->groups[slot].group;
        if (local) pos->changes[change].group = pos_group;
    }
    pos->groups[slot].group = pos_group;
    pos->categories[slot].flags = (uint8_t)(pos->categories[slot].flags & ~POS_CATEGORY_FLAG_LOCAL);
    return true;
}

static void done(outside_money_pos *pos, uint32_t slot) {
    outside_money_category *entry = &pos->categories[slot];
    if (entry->kind == POS_CHANGE_ADD) {
        entry->order = 0;
        entry->stand = 0;
        memset(entry->stand_name, 0, sizeof entry->stand_name);
    }
    if ((entry->mask & POS_CATEGORY_FIELD_NAME) != 0) {
        memcpy(pos->groups[slot].name, entry->want_name, sizeof entry->want_name);
        pos->groups[slot].flags = (uint8_t)(pos->groups[slot].flags & ~POS_FLAG_NAME_CUT);
    }
    if ((entry->mask & POS_CATEGORY_FIELD_ORDER) != 0) entry->order = entry->want_order;
    forget_change(entry);
}

static void applied(outside_money_pos *pos, const pos_category_applied *result) {
    uint32_t slot = slot_with_change(pos, result->change);
    bool known = result->outcome == POS_APPLIED_DONE || result->outcome == POS_APPLIED_STILL_WAITING;
    if (!known || slot == MODEL_NONE || pos->groups[slot].group != result->group) return;
    if (!adopt(pos, slot, result->pos_group)) return;
    if (result->outcome == POS_APPLIED_DONE) {
        done(pos, slot);
        return;
    }
    pos->categories[slot].kind = POS_CHANGE_UPDATE;
    pos->categories[slot].state = POS_STATE_WAITING;
    memset(pos->categories[slot].reason, 0, sizeof pos->categories[slot].reason);
}

static void failed(outside_money_pos *pos, const pos_failure *failure) {
    uint32_t slot = slot_with_change(pos, failure->change);
    if (slot == MODEL_NONE) return;
    pos->categories[slot].state = POS_STATE_FAILED;
    memcpy(pos->categories[slot].reason, failure->reason, sizeof failure->reason);
}

void model_category_apply(outside_money_pos *pos, uint16_t kind, const unsigned char *payload) {
    pos_category_set set;
    pos_group_id group;
    pos_category_change_set change;
    pos_category_applied result;
    pos_failure failure;
    memcpy(&set, payload, sizeof set);
    memcpy(&group, payload, sizeof group);
    memcpy(&change, payload, sizeof change);
    memcpy(&result, payload, sizeof result);
    memcpy(&failure, payload, sizeof failure);
    if (kind == OUTSIDE_FOREIGN_POS_CATEGORY_SET) listed(pos, &set);
    if (kind == OUTSIDE_FOREIGN_POS_CATEGORY_GONE || kind == OUTSIDE_FOREIGN_POS_CATEGORY_DROPPED) group_out(pos, kind, group.group);
    if (kind == OUTSIDE_FOREIGN_POS_CATEGORY_CHANGE_SET) wanted(pos, &change);
    if (kind == OUTSIDE_FOREIGN_POS_CATEGORY_APPLIED) applied(pos, &result);
    if (kind == OUTSIDE_FOREIGN_POS_CATEGORY_FAILED) failed(pos, &failure);
}

static bool pushable(const outside_money_pos *pos, uint32_t slot) {
    const outside_money_category *entry = &pos->categories[slot];
    unsigned listing = entry->flags & (POS_CATEGORY_FLAG_LISTED | POS_CATEGORY_FLAG_GONE | POS_CATEGORY_FLAG_EXTRAS);
    bool whole = (entry->mask & POS_CATEGORY_FIELD_NAME) != 0 || (pos->groups[slot].flags & POS_FLAG_NAME_CUT) == 0;
    if (entry->change == 0 || entry->state != POS_STATE_WAITING) return false;
    return entry->kind == POS_CHANGE_ADD || (entry->kind == POS_CHANGE_UPDATE && listing == POS_CATEGORY_FLAG_LISTED && whole);
}

uint32_t model_category_next_waiting(const outside_money_pos *pos, uint32_t after) {
    uint32_t best = 0;
    for (uint32_t slot = 0; slot < POS_GROUPS_CAP; slot++) {
        uint32_t change = pos->categories[slot].change;
        bool candidate = pos->groups[slot].group != 0 && change > after && pushable(pos, slot);
        if (candidate && (best == 0 || change < best)) best = change;
    }
    return best;
}
