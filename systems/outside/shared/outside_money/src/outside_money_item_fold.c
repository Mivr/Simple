#include <string.h>

#include "systems/outside/shared/outside_money/src/outside_money_glue.h"
#include "systems/outside/shared/outside_money/src/outside_money_part.h"

enum { ITEM_PUT_FLAGS = POS_FLAG_INV_CUT | POS_FLAG_GROUPS_CUT };

static outside_money_item *held_item(outside_money_pos *pos, uint32_t key) {
    uint32_t slot = key == 0 ? OUTSIDE_MONEY_MISSING : outside_money_item_at(pos, key);
    return slot == OUTSIDE_MONEY_MISSING ? NULL : &pos->items[slot];
}

static outside_money_item *item_for(outside_money_pos *pos, uint32_t key) {
    outside_money_item *item = held_item(pos, key);
    if (item != NULL) return item;
    uint32_t slot = outside_money_item_at(pos, 0);
    if (slot == OUTSIDE_MONEY_MISSING) return NULL;
    item = &pos->items[slot];
    memset(item, 0, sizeof *item);
    item->key = key;
    pos->n_items = outside_money_up(pos->n_items);
    return item;
}

static bool set_in_range(const pos_item_set *event) {
    return event->n_groups <= POS_ITEM_GROUPS && event->status <= POS_STATUS_DELETED && event->forbid <= 1;
}

void outside_money_money_on_pos_item_set(outside_money_money *state, const ev_head *head, const pos_item_set *event) {
    outside_money_pos *pos = &state->pos;
    (void)head;
    if (event->key == 0) return;
    outside_money_item *item = set_in_range(event) ? item_for(pos, event->key) : NULL;
    if (item == NULL) {
        pos->n_unapplied = outside_money_up(pos->n_unapplied);
        return;
    }
    item->pos_id = event->pos_id;
    memcpy(item->inv, event->inv, sizeof item->inv);
    item->flags = (uint8_t)((item->flags & POS_FLAG_NAME_CUT) | POS_FLAG_PULLED | (event->flags & ITEM_PUT_FLAGS));
    if (event->status == POS_STATUS_DELETED) outside_money_free_change_of(pos, event->key);
}

void outside_money_money_on_pos_item_gone(outside_money_money *state, const ev_head *head, const pos_key *event) {
    (void)head;
    outside_money_item *item = held_item(&state->pos, event->key);
    if (item == NULL) return;
    outside_money_free_change_of(&state->pos, event->key);
    item->flags = (uint8_t)(item->flags | POS_FLAG_GONE);
}

void outside_money_money_on_pos_item_dropped(outside_money_money *state, const ev_head *head, const pos_key *event) {
    outside_money_pos *pos = &state->pos;
    (void)head;
    outside_money_item *item = held_item(pos, event->key);
    if (item == NULL) return;
    outside_money_free_change_of(pos, event->key);
    memset(item, 0, sizeof *item);
    pos->n_items = outside_money_down(pos->n_items);
}
