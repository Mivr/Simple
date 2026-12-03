#include <string.h>

#include "systems/money/pos/items/src/items_glue.h"

static void unapplied(items_menu *menu) {
    menu->n_unapplied = items_up(menu->n_unapplied);
}

void items_free_change_of(items_menu *menu, uint32_t key) {
    uint32_t slot = items_change_at_key(menu, key);
    if (slot == ITEMS_MISSING) return;
    memset(&menu->changes[slot], 0, sizeof menu->changes[slot]);
    menu->n_changes = items_down(menu->n_changes);
}

items_item *items_held_item(items_menu *menu, uint32_t key) {
    uint32_t slot = key == 0 ? ITEMS_MISSING : items_item_at(menu, key);
    return slot == ITEMS_MISSING ? NULL : &menu->items[slot];
}

static items_item *item_for(items_menu *menu, uint32_t key) {
    items_item *item = items_held_item(menu, key);
    if (item != NULL) return item;
    uint32_t slot = items_item_at(menu, 0);
    if (slot == ITEMS_MISSING) return NULL;
    item = &menu->items[slot];
    memset(item, 0, sizeof *item);
    item->key = key;
    menu->n_items = items_up(menu->n_items);
    return item;
}

static bool set_in_range(const pos_item_set *event) {
    return event->n_groups <= POS_ITEM_GROUPS && event->status <= POS_STATUS_DELETED && event->forbid <= 1;
}

static void write_item(items_item *item, const pos_item_set *event) {
    item->pos_id = event->pos_id;
    item->price_cents = event->price_cents;
    item->tax_group = event->tax_group;
    item->unit = event->unit;
    memcpy(item->groups, event->groups, sizeof item->groups);
    item->n_groups = event->n_groups;
    item->status = event->status;
    item->forbid = event->forbid;
    memcpy(item->inv, event->inv, sizeof item->inv);
    item->flags = (uint8_t)((item->flags & POS_FLAG_NAME_CUT) | POS_FLAG_PULLED | (event->flags & ITEMS_PUT_FLAGS));
    if ((event->flags & POS_FLAG_OUTSIDE) != 0) item->last = ITEMS_LAST_OUTSIDE;
}

void items_menu_on_item_set(items_menu *state, const ev_head *head, const pos_item_set *event) {
    (void)head;
    if (event->key == 0) return;
    items_item *item = set_in_range(event) ? item_for(state, event->key) : NULL;
    if (item == NULL) {
        unapplied(state);
        return;
    }
    write_item(item, event);
    if (event->status == POS_STATUS_DELETED) items_free_change_of(state, event->key);
    state->next_key = items_past(state->next_key, event->key);
}

void items_menu_on_item_named(items_menu *state, const ev_head *head, const pos_item_named *event) {
    (void)head;
    items_item *item = items_held_item(state, event->key);
    if (item == NULL) {
        unapplied(state);
        return;
    }
    memcpy(item->name, event->name, sizeof item->name);
    item->flags = (uint8_t)((item->flags & ~POS_FLAG_NAME_CUT) | (event->flags & POS_FLAG_NAME_CUT));
    if ((event->flags & POS_FLAG_OUTSIDE) != 0) item->last = ITEMS_LAST_OUTSIDE;
}

void items_menu_on_item_gone(items_menu *state, const ev_head *head, const pos_key *event) {
    (void)head;
    items_item *item = items_held_item(state, event->key);
    if (item == NULL) return;
    items_free_change_of(state, event->key);
    item->flags = (uint8_t)(item->flags | POS_FLAG_GONE);
}

void items_menu_on_item_dropped(items_menu *state, const ev_head *head, const pos_key *event) {
    (void)head;
    items_item *item = items_held_item(state, event->key);
    if (item == NULL) return;
    items_free_change_of(state, event->key);
    memset(item, 0, sizeof *item);
    state->n_items = items_down(state->n_items);
}

void items_menu_on_group_set(items_menu *state, const ev_head *head, const pos_group *event) {
    (void)head;
    if (event->group == 0) return;
    uint32_t slot = items_group_at(state, event->group);
    if (slot == ITEMS_MISSING) {
        slot = items_group_at(state, 0);
        if (slot == ITEMS_MISSING) {
            unapplied(state);
            return;
        }
        state->n_groups = items_up(state->n_groups);
    }
    state->groups[slot] = *event;
}

void items_menu_on_group_dropped(items_menu *state, const ev_head *head, const pos_group_id *event) {
    (void)head;
    uint32_t slot = event->group == 0 ? ITEMS_MISSING : items_group_at(state, event->group);
    if (slot == ITEMS_MISSING) return;
    memset(&state->groups[slot], 0, sizeof state->groups[slot]);
    items_category_freed(state, slot);
    state->n_groups = items_down(state->n_groups);
}

void items_menu_on_rejected(items_menu *state, const ev_head *head, const pos_rejected *event) {
    (void)head;
    (void)event;
    state->n_rejected = items_up(state->n_rejected);
}

void items_menu_count_unapplied(items_menu *state) {
    unapplied(state);
}
