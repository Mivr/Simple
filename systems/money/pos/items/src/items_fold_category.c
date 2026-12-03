#include <string.h>

#include "systems/money/pos/items/src/items_glue.h"

static void recount_changes(items_menu *menu) {
    uint32_t count = 0;
    for (uint32_t slot = 0; slot < POS_GROUPS_CAP; slot++) {
        if (menu->categories.entries[slot].change != 0) count++;
    }
    menu->categories.n_changes = count;
}

static void free_category_change(items_category_entry *entry) {
    entry->change = 0;
    entry->rev = 0;
    entry->kind = 0;
    entry->state = 0;
    entry->mask = 0;
    entry->want_order = 0;
    memset(entry->want_name, 0, sizeof entry->want_name);
    memset(entry->reason, 0, sizeof entry->reason);
}

static uint32_t slot_of(const items_menu *menu, uint32_t group) {
    return group == 0 ? ITEMS_MISSING : items_group_at(menu, group);
}

void items_category_freed(items_menu *menu, uint32_t slot) {
    memset(&menu->categories.entries[slot], 0, sizeof menu->categories.entries[slot]);
    recount_changes(menu);
}

void items_menu_on_category_set(items_menu *state, const ev_head *head, const pos_category_set *event) {
    (void)head;
    if (event->group == 0) return;
    uint32_t slot = slot_of(state, event->group);
    if (slot == ITEMS_MISSING) {
        items_menu_count_unapplied(state);
        return;
    }
    items_category_entry *entry = &state->categories.entries[slot];
    entry->order = event->order;
    entry->stand = event->stand;
    memcpy(entry->stand_name, event->stand_name, sizeof entry->stand_name);
    entry->flags = (uint8_t)(entry->flags & ~(ITEMS_CATEGORY_PUT_FLAGS | POS_CATEGORY_FLAG_GONE));
    entry->flags = (uint8_t)(entry->flags | POS_CATEGORY_FLAG_LISTED | (event->flags & ITEMS_CATEGORY_PUT_FLAGS));
}

void items_menu_on_category_gone(items_menu *state, const ev_head *head, const pos_group_id *event) {
    (void)head;
    uint32_t slot = slot_of(state, event->group);
    if (slot == ITEMS_MISSING) return;
    items_category_entry *entry = &state->categories.entries[slot];
    entry->flags = (uint8_t)(entry->flags | POS_CATEGORY_FLAG_GONE);
    free_category_change(entry);
    recount_changes(state);
}

static uint32_t local_slot_for(items_menu *menu, uint32_t group) {
    uint32_t slot = items_group_at(menu, 0);
    if (slot == ITEMS_MISSING) return ITEMS_MISSING;
    memset(&menu->groups[slot], 0, sizeof menu->groups[slot]);
    menu->groups[slot].group = group;
    memset(&menu->categories.entries[slot], 0, sizeof menu->categories.entries[slot]);
    menu->categories.entries[slot].key = group - POS_GROUP_LOCAL;
    menu->categories.entries[slot].flags = POS_CATEGORY_FLAG_LOCAL;
    menu->n_groups = items_up(menu->n_groups);
    return slot;
}

static uint32_t change_set_slot(items_menu *menu, const pos_category_change_set *event) {
    uint32_t slot = slot_of(menu, event->group);
    if (slot != ITEMS_MISSING || event->kind != POS_CHANGE_ADD) return slot;
    if (!items_group_is_local(event->group) || event->group == POS_GROUP_LOCAL) return ITEMS_MISSING;
    return local_slot_for(menu, event->group);
}

static void write_category_change(items_category_entry *entry, const pos_category_change_set *event) {
    entry->change = event->change;
    entry->rev = event->rev;
    entry->kind = event->kind;
    entry->state = POS_STATE_WAITING;
    entry->mask = event->mask;
    entry->want_order = event->order;
    memcpy(entry->want_name, event->name, sizeof entry->want_name);
    memset(entry->reason, 0, sizeof entry->reason);
}

void items_menu_on_category_change_set(items_menu *state, const ev_head *head, const pos_category_change_set *event) {
    (void)head;
    if (event->change == 0) return;
    uint32_t slot = change_set_slot(state, event);
    if (slot == ITEMS_MISSING) {
        items_menu_count_unapplied(state);
        return;
    }
    write_category_change(&state->categories.entries[slot], event);
    state->categories.next_change = items_past(state->categories.next_change, event->change);
    if (items_group_is_local(event->group)) {
        state->categories.next_key = items_past(state->categories.next_key, event->group - POS_GROUP_LOCAL);
    }
    recount_changes(state);
}

static void move_local_refs(items_menu *menu, uint32_t local, uint32_t group) {
    for (uint32_t slot = 0; slot < POS_CHANGES_CAP; slot++) {
        if (menu->changes[slot].change != 0 && menu->changes[slot].group == local) menu->changes[slot].group = group;
    }
}

static bool take_outside_id(items_menu *menu, uint32_t slot, uint32_t pos_group) {
    items_category_entry *entry = &menu->categories.entries[slot];
    if (!items_entry_is(entry, POS_CATEGORY_FLAG_LOCAL)) return true;
    if (pos_group == 0 || items_group_is_local(pos_group) || items_group_at(menu, pos_group) != ITEMS_MISSING) return false;
    move_local_refs(menu, menu->groups[slot].group, pos_group);
    menu->groups[slot].group = pos_group;
    entry->flags = (uint8_t)(entry->flags & ~POS_CATEGORY_FLAG_LOCAL);
    return true;
}

static void apply_category_done(items_menu *menu, uint32_t slot) {
    items_category_entry *entry = &menu->categories.entries[slot];
    pos_group *group = &menu->groups[slot];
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

void items_menu_on_category_applied(items_menu *state, const ev_head *head, const pos_category_applied *event) {
    (void)head;
    if (event->outcome != POS_APPLIED_DONE && event->outcome != POS_APPLIED_STILL_WAITING) return;
    uint32_t slot = items_category_at_change(state, event->change);
    if (slot == ITEMS_MISSING || state->groups[slot].group != event->group) return;
    if (!take_outside_id(state, slot, event->pos_group)) return;
    items_category_entry *entry = &state->categories.entries[slot];
    if (event->outcome == POS_APPLIED_DONE) {
        apply_category_done(state, slot);
    } else {
        entry->kind = POS_CHANGE_UPDATE;
        entry->state = POS_STATE_WAITING;
        memset(entry->reason, 0, sizeof entry->reason);
    }
    recount_changes(state);
}

void items_menu_on_category_failed(items_menu *state, const ev_head *head, const pos_failure *event) {
    (void)head;
    uint32_t slot = items_category_at_change(state, event->change);
    if (slot == ITEMS_MISSING) return;
    state->categories.entries[slot].state = POS_STATE_FAILED;
    memcpy(state->categories.entries[slot].reason, event->reason, sizeof state->categories.entries[slot].reason);
}

void items_menu_on_category_dropped(items_menu *state, const ev_head *head, const pos_group_id *event) {
    (void)head;
    uint32_t slot = slot_of(state, event->group);
    if (slot == ITEMS_MISSING) return;
    memset(&state->groups[slot], 0, sizeof state->groups[slot]);
    items_category_freed(state, slot);
    state->n_groups = items_down(state->n_groups);
}
