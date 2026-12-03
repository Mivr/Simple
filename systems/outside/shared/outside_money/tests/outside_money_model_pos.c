#include <string.h>

#include "systems/outside/shared/outside_money/tests/outside_money_model.h"

uint32_t model_count_up(uint32_t count) {
    return count < UINT32_MAX ? count + 1u : UINT32_MAX;
}

uint32_t model_count_down(uint32_t count) {
    return count > 0 ? count - 1u : 0;
}

uint32_t model_find_group(const outside_money_pos *pos, uint32_t group) {
    for (uint32_t slot = 0; slot < POS_GROUPS_CAP; slot++) {
        if (pos->groups[slot].group == group) return slot;
    }
    return MODEL_NONE;
}

static uint32_t find_item(const outside_money_pos *pos, uint32_t key) {
    for (uint32_t slot = 0; slot < POS_ITEMS_CAP; slot++) {
        if (pos->items[slot].key == key) return slot;
    }
    return MODEL_NONE;
}

static uint32_t find_change(const outside_money_pos *pos, uint32_t change) {
    for (uint32_t slot = 0; slot < POS_CHANGES_CAP; slot++) {
        if (pos->changes[slot].change == change) return slot;
    }
    return MODEL_NONE;
}

static void group_set(outside_money_pos *pos, const pos_group *group) {
    uint32_t slot;
    if (group->group == 0) return;
    slot = model_find_group(pos, group->group);
    if (slot == MODEL_NONE && model_find_group(pos, 0) == MODEL_NONE) {
        pos->n_unapplied = model_count_up(pos->n_unapplied);
        return;
    }
    if (slot == MODEL_NONE) {
        slot = model_find_group(pos, 0);
        pos->n_groups = model_count_up(pos->n_groups);
    }
    pos->groups[slot] = *group;
}

static void group_dropped(outside_money_pos *pos, const pos_group_id *dropped) {
    uint32_t slot = dropped->group == 0 ? MODEL_NONE : model_find_group(pos, dropped->group);
    if (slot == MODEL_NONE) return;
    memset(&pos->groups[slot], 0, sizeof pos->groups[slot]);
    memset(&pos->categories[slot], 0, sizeof pos->categories[slot]);
    pos->n_groups = model_count_down(pos->n_groups);
}

static void local_item(outside_money_pos *pos, uint32_t slot, uint32_t key) {
    char digits[16];
    int length = 0;
    memset(&pos->items[slot], 0, sizeof pos->items[slot]);
    pos->items[slot].key = key;
    pos->items[slot].flags = POS_FLAG_LOCAL;
    for (uint32_t rest = key; length == 0 || rest != 0; rest /= 10u) digits[length++] = (char)('0' + rest % 10u);
    memcpy(pos->items[slot].inv, "CLUB-", 5);
    for (int index = 0; index < length; index++) pos->items[slot].inv[5 + index] = digits[length - 1 - index];
    pos->n_items = model_count_up(pos->n_items);
}

static bool change_room(const outside_money_pos *pos, const pos_change_set *set, bool local, uint32_t *slot) {
    *slot = find_change(pos, set->change);
    if (*slot == MODEL_NONE) *slot = find_change(pos, 0);
    return *slot != MODEL_NONE && (!local || find_item(pos, 0) != MODEL_NONE);
}

static void change_set(outside_money_pos *pos, const pos_change_set *set) {
    bool local = set->kind == POS_CHANGE_ADD && find_item(pos, set->key) == MODEL_NONE;
    bool fresh = find_change(pos, set->change) == MODEL_NONE;
    uint32_t slot = MODEL_NONE;
    if (set->change == 0 || set->key == 0) return;
    if (!change_room(pos, set, local, &slot)) {
        pos->n_unapplied = model_count_up(pos->n_unapplied);
        return;
    }
    outside_money_change *change = &pos->changes[slot];
    char name[POS_NAME_BYTES];
    memcpy(name, change->name, sizeof name);
    *change = (outside_money_change){.change = set->change, .rev = set->rev, .key = set->key, .price_cents = set->price_cents,
                                     .group = set->group, .tax_group = set->tax_group, .unit = set->unit, .kind = set->kind,
                                     .state = POS_STATE_WAITING, .mask = set->mask, .forbid = set->forbid};
    if (!fresh) memcpy(change->name, name, sizeof name);
    if (fresh) pos->n_changes = model_count_up(pos->n_changes);
    if (local) local_item(pos, find_item(pos, 0), set->key);
}

static void applied_done(outside_money_pos *pos, uint32_t item, uint32_t key) {
    pos->items[item].flags = (uint8_t)(pos->items[item].flags & ~POS_FLAG_LOCAL);
    for (uint32_t other = 0; other < POS_CHANGES_CAP; other++) {
        if (pos->changes[other].change == 0 || pos->changes[other].key != key) continue;
        memset(&pos->changes[other], 0, sizeof pos->changes[other]);
        pos->n_changes = model_count_down(pos->n_changes);
        return;
    }
}

static void change_applied(outside_money_pos *pos, const pos_change_applied *applied) {
    uint32_t slot = applied->change == 0 ? MODEL_NONE : find_change(pos, applied->change);
    uint32_t item = applied->key == 0 ? MODEL_NONE : find_item(pos, applied->key);
    if (slot == MODEL_NONE || item == MODEL_NONE || pos->changes[slot].key != applied->key) return;
    pos->items[item].pos_id = applied->pos_id;
    if (applied->outcome == POS_APPLIED_DONE) {
        applied_done(pos, item, applied->key);
    } else if (applied->outcome == POS_APPLIED_STILL_WAITING) {
        pos->changes[slot].kind = POS_CHANGE_UPDATE;
        pos->changes[slot].state = POS_STATE_WAITING;
        memset(pos->changes[slot].reason, 0, sizeof pos->changes[slot].reason);
    }
}

static void change_text(outside_money_pos *pos, uint16_t kind, const unsigned char *payload) {
    pos_change_named named;
    pos_failure failure;
    memcpy(&named, payload, sizeof named);
    memcpy(&failure, payload, sizeof failure);
    uint32_t number = kind == OUTSIDE_FOREIGN_POS_CHANGE_NAMED ? named.change : failure.change;
    uint32_t slot = number == 0 ? MODEL_NONE : find_change(pos, number);
    if (slot == MODEL_NONE) return;
    if (kind == OUTSIDE_FOREIGN_POS_CHANGE_NAMED) {
        memcpy(pos->changes[slot].name, named.name, sizeof named.name);
        return;
    }
    pos->changes[slot].state = POS_STATE_FAILED;
    memcpy(pos->changes[slot].reason, failure.reason, sizeof failure.reason);
}

void model_pos_apply(outside_money_pos *pos, uint16_t kind, const unsigned char *payload) {
    pos_group group;
    pos_group_id dropped;
    pos_change_set set;
    pos_change_applied applied;
    memcpy(&group, payload, sizeof group);
    memcpy(&dropped, payload, sizeof dropped);
    memcpy(&set, payload, sizeof set);
    memcpy(&applied, payload, sizeof applied);
    if (kind == OUTSIDE_FOREIGN_POS_GROUP_SET) group_set(pos, &group);
    if (kind == OUTSIDE_FOREIGN_POS_GROUP_DROPPED) group_dropped(pos, &dropped);
    if (kind == OUTSIDE_FOREIGN_POS_CHANGE_SET) change_set(pos, &set);
    if (kind == OUTSIDE_FOREIGN_POS_CHANGE_APPLIED) change_applied(pos, &applied);
    if (kind == OUTSIDE_FOREIGN_POS_CHANGE_NAMED || kind == OUTSIDE_FOREIGN_POS_CHANGE_FAILED) change_text(pos, kind, payload);
}

uint32_t model_next_waiting(const outside_money_pos *pos, uint32_t after) {
    uint32_t best = 0;
    for (uint32_t slot = 0; slot < POS_CHANGES_CAP; slot++) {
        const outside_money_change *change = &pos->changes[slot];
        bool candidate = change->change > after && change->state == POS_STATE_WAITING && change->group < POS_GROUP_LOCAL;
        if (candidate && (best == 0 || change->change < best)) best = change->change;
    }
    return best;
}
