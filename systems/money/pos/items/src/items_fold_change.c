#include <string.h>

#include "systems/money/pos/items/src/items_glue.h"

static void write_change(items_change *change, const pos_change_set *event) {
    change->change = event->change;
    change->rev = event->rev;
    change->key = event->key;
    change->price_cents = event->price_cents;
    change->group = event->group;
    change->tax_group = event->tax_group;
    change->unit = event->unit;
    change->kind = event->kind;
    change->state = POS_STATE_WAITING;
    change->mask = event->mask;
    change->forbid = event->forbid;
    memset(change->reason, 0, sizeof change->reason);
}

static void create_local(items_menu *menu, uint32_t slot, uint32_t key) {
    items_item *item = &menu->items[slot];
    memset(item, 0, sizeof *item);
    item->key = key;
    item->flags = POS_FLAG_LOCAL;
    items_club_inv(key, item->inv);
    menu->n_items = items_up(menu->n_items);
}

static void record_change(items_menu *state, const pos_change_set *event, uint32_t slot, bool fresh) {
    if (fresh) memset(&state->changes[slot], 0, sizeof state->changes[slot]);
    if (fresh) state->n_changes = items_up(state->n_changes);
    write_change(&state->changes[slot], event);
}

void items_menu_on_change_set(items_menu *state, const ev_head *head, const pos_change_set *event) {
    (void)head;
    if (event->change == 0 || event->key == 0) return;
    bool needs_item = event->kind == POS_CHANGE_ADD && items_item_at(state, event->key) == ITEMS_MISSING;
    uint32_t item_slot = needs_item ? items_item_at(state, 0) : 0;
    bool fresh = items_change_at(state, event->change) == ITEMS_MISSING;
    uint32_t slot = items_change_at(state, fresh ? 0 : event->change);
    if (slot == ITEMS_MISSING || item_slot == ITEMS_MISSING) {
        items_menu_count_unapplied(state);
        return;
    }
    record_change(state, event, slot, fresh);
    if (needs_item) create_local(state, item_slot, event->key);
    state->next_change = items_past(state->next_change, event->change);
    state->next_key = items_past(state->next_key, event->key);
}

static items_change *held_change(items_menu *menu, uint32_t change) {
    uint32_t slot = change == 0 ? ITEMS_MISSING : items_change_at(menu, change);
    return slot == ITEMS_MISSING ? NULL : &menu->changes[slot];
}

void items_menu_on_change_named(items_menu *state, const ev_head *head, const pos_change_named *event) {
    (void)head;
    items_change *change = held_change(state, event->change);
    if (change != NULL) memcpy(change->name, event->name, sizeof change->name);
}

static void apply_group(items_item *item, uint32_t group) {
    memset(item->groups, 0, sizeof item->groups);
    item->groups[0] = group;
    item->n_groups = 1;
    item->flags = (uint8_t)(item->flags & ~POS_FLAG_GROUPS_CUT);
}

static void apply_done(items_item *item, const items_change *change) {
    if ((change->mask & POS_FIELD_NAME) != 0) {
        memcpy(item->name, change->name, sizeof item->name);
        item->flags = (uint8_t)(item->flags & ~POS_FLAG_NAME_CUT);
    }
    if ((change->mask & POS_FIELD_PRICE) != 0) item->price_cents = change->price_cents;
    if ((change->mask & POS_FIELD_GROUP) != 0) apply_group(item, change->group);
    if ((change->mask & POS_FIELD_SALES) != 0) item->forbid = change->forbid;
    if ((item->flags & POS_FLAG_LOCAL) != 0) {
        item->tax_group = change->tax_group;
        item->unit = change->unit;
        item->flags = (uint8_t)(item->flags & ~POS_FLAG_LOCAL);
    }
    item->last = ITEMS_LAST_APPLIED;
}

void items_menu_on_change_applied(items_menu *state, const ev_head *head, const pos_change_applied *event) {
    (void)head;
    items_change *change = held_change(state, event->change);
    items_item *item = items_held_item(state, event->key);
    if (change == NULL || item == NULL || change->key != event->key) return;
    item->pos_id = event->pos_id;
    if (event->outcome == POS_APPLIED_DONE) {
        apply_done(item, change);
        items_free_change_of(state, event->key);
        return;
    }
    if (event->outcome != POS_APPLIED_STILL_WAITING) return;
    change->kind = POS_CHANGE_UPDATE;
    change->state = POS_STATE_WAITING;
    memset(change->reason, 0, sizeof change->reason);
}

void items_menu_on_change_failed(items_menu *state, const ev_head *head, const pos_failure *event) {
    (void)head;
    items_change *change = held_change(state, event->change);
    if (change == NULL) return;
    change->state = POS_STATE_FAILED;
    memcpy(change->reason, event->reason, sizeof change->reason);
}
