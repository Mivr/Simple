#include <string.h>

#include "systems/outside/shared/outside_money/src/outside_money_glue.h"
#include "systems/outside/shared/outside_money/src/outside_money_part.h"

enum { CATEGORY_PUT_FLAGS = POS_CATEGORY_FLAG_EXTRAS | POS_CATEGORY_FLAG_STAND_CUT };

static void free_category_change(outside_money_category *entry) {
    entry->change = 0;
    entry->rev = 0;
    entry->kind = 0;
    entry->state = 0;
    entry->mask = 0;
    entry->want_order = 0;
    memset(entry->want_name, 0, sizeof entry->want_name);
    memset(entry->reason, 0, sizeof entry->reason);
}

static uint32_t slot_of(const outside_money_pos *pos, uint32_t group) {
    return group == 0 ? OUTSIDE_MONEY_MISSING : outside_money_group_at(pos, group);
}

void outside_money_money_on_pos_category_set(outside_money_money *state, const ev_head *head, const pos_category_set *event) {
    outside_money_pos *pos = &state->pos;
    (void)head;
    if (event->group == 0) return;
    uint32_t slot = slot_of(pos, event->group);
    if (slot == OUTSIDE_MONEY_MISSING) {
        pos->n_unapplied = outside_money_up(pos->n_unapplied);
        return;
    }
    outside_money_category *entry = &pos->categories[slot];
    entry->order = event->order;
    entry->stand = event->stand;
    memcpy(entry->stand_name, event->stand_name, sizeof entry->stand_name);
    entry->flags = (uint8_t)(entry->flags & ~(CATEGORY_PUT_FLAGS | POS_CATEGORY_FLAG_GONE));
    entry->flags = (uint8_t)(entry->flags | POS_CATEGORY_FLAG_LISTED | (event->flags & CATEGORY_PUT_FLAGS));
}

void outside_money_money_on_pos_category_gone(outside_money_money *state, const ev_head *head, const pos_group_id *event) {
    (void)head;
    uint32_t slot = slot_of(&state->pos, event->group);
    if (slot == OUTSIDE_MONEY_MISSING) return;
    outside_money_category *entry = &state->pos.categories[slot];
    entry->flags = (uint8_t)(entry->flags | POS_CATEGORY_FLAG_GONE);
    free_category_change(entry);
}

static uint32_t local_slot_for(outside_money_pos *pos, uint32_t group) {
    uint32_t slot = outside_money_group_at(pos, 0);
    if (slot == OUTSIDE_MONEY_MISSING) return OUTSIDE_MONEY_MISSING;
    memset(&pos->groups[slot], 0, sizeof pos->groups[slot]);
    pos->groups[slot].group = group;
    memset(&pos->categories[slot], 0, sizeof pos->categories[slot]);
    pos->categories[slot].key = group - POS_GROUP_LOCAL;
    pos->categories[slot].flags = POS_CATEGORY_FLAG_LOCAL;
    pos->n_groups = outside_money_up(pos->n_groups);
    return slot;
}

static uint32_t change_set_slot(outside_money_pos *pos, const pos_category_change_set *event) {
    uint32_t slot = slot_of(pos, event->group);
    if (slot != OUTSIDE_MONEY_MISSING || event->kind != POS_CHANGE_ADD) return slot;
    if (!outside_money_group_is_local(event->group) || event->group == POS_GROUP_LOCAL) return OUTSIDE_MONEY_MISSING;
    return local_slot_for(pos, event->group);
}

void outside_money_money_on_pos_category_change_set(outside_money_money *state, const ev_head *head,
                                                    const pos_category_change_set *event) {
    (void)head;
    if (event->change == 0) return;
    uint32_t slot = change_set_slot(&state->pos, event);
    if (slot == OUTSIDE_MONEY_MISSING) {
        state->pos.n_unapplied = outside_money_up(state->pos.n_unapplied);
        return;
    }
    outside_money_category *entry = &state->pos.categories[slot];
    entry->change = event->change;
    entry->rev = event->rev;
    entry->kind = event->kind;
    entry->state = POS_STATE_WAITING;
    entry->mask = event->mask;
    entry->want_order = event->order;
    memcpy(entry->want_name, event->name, sizeof entry->want_name);
    memset(entry->reason, 0, sizeof entry->reason);
}

static void move_local_refs(outside_money_pos *pos, uint32_t local, uint32_t group) {
    for (uint32_t slot = 0; slot < POS_CHANGES_CAP; slot++) {
        if (pos->changes[slot].change != 0 && pos->changes[slot].group == local) pos->changes[slot].group = group;
    }
}

static bool take_outside_id(outside_money_pos *pos, uint32_t slot, uint32_t pos_group) {
    outside_money_category *entry = &pos->categories[slot];
    if ((entry->flags & POS_CATEGORY_FLAG_LOCAL) == 0) return true;
    if (pos_group == 0 || outside_money_group_is_local(pos_group)) return false;
    if (outside_money_group_at(pos, pos_group) != OUTSIDE_MONEY_MISSING) return false;
    move_local_refs(pos, pos->groups[slot].group, pos_group);
    pos->groups[slot].group = pos_group;
    entry->flags = (uint8_t)(entry->flags & ~POS_CATEGORY_FLAG_LOCAL);
    return true;
}

static void apply_category_done(outside_money_pos *pos, uint32_t slot) {
    outside_money_category *entry = &pos->categories[slot];
    pos_group *group = &pos->groups[slot];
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

void outside_money_money_on_pos_category_applied(outside_money_money *state, const ev_head *head,
                                                 const pos_category_applied *event) {
    outside_money_pos *pos = &state->pos;
    (void)head;
    if (event->outcome != POS_APPLIED_DONE && event->outcome != POS_APPLIED_STILL_WAITING) return;
    uint32_t slot = outside_money_category_at_change(pos, event->change);
    if (slot == OUTSIDE_MONEY_MISSING || pos->groups[slot].group != event->group) return;
    if (!take_outside_id(pos, slot, event->pos_group)) return;
    if (event->outcome == POS_APPLIED_DONE) {
        apply_category_done(pos, slot);
        return;
    }
    pos->categories[slot].kind = POS_CHANGE_UPDATE;
    pos->categories[slot].state = POS_STATE_WAITING;
    memset(pos->categories[slot].reason, 0, sizeof pos->categories[slot].reason);
}

void outside_money_money_on_pos_category_failed(outside_money_money *state, const ev_head *head, const pos_failure *event) {
    (void)head;
    uint32_t slot = outside_money_category_at_change(&state->pos, event->change);
    if (slot == OUTSIDE_MONEY_MISSING) return;
    state->pos.categories[slot].state = POS_STATE_FAILED;
    memcpy(state->pos.categories[slot].reason, event->reason, sizeof state->pos.categories[slot].reason);
}

void outside_money_money_on_pos_category_dropped(outside_money_money *state, const ev_head *head, const pos_group_id *event) {
    outside_money_pos *pos = &state->pos;
    (void)head;
    uint32_t slot = slot_of(pos, event->group);
    if (slot == OUTSIDE_MONEY_MISSING) return;
    memset(&pos->groups[slot], 0, sizeof pos->groups[slot]);
    outside_money_category_freed(pos, slot);
    pos->n_groups = outside_money_down(pos->n_groups);
}
