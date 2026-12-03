#include <string.h>

#include "systems/outside/shared/outside_money/tests/outside_money_model.h"

static uint32_t item_slot(const outside_money_pos *pos, uint32_t key) {
    for (uint32_t slot = 0; slot < POS_ITEMS_CAP; slot++) {
        if (pos->items[slot].key == key) return slot;
    }
    return MODEL_NONE;
}

static void forget_change_of(outside_money_pos *pos, uint32_t key) {
    for (uint32_t slot = 0; slot < POS_CHANGES_CAP; slot++) {
        if (pos->changes[slot].change == 0 || pos->changes[slot].key != key) continue;
        memset(&pos->changes[slot], 0, sizeof pos->changes[slot]);
        pos->n_changes = model_count_down(pos->n_changes);
        return;
    }
}

static uint32_t claim_item(outside_money_pos *pos, uint32_t key) {
    uint32_t slot = item_slot(pos, key);
    if (slot != MODEL_NONE) return slot;
    slot = item_slot(pos, 0);
    if (slot == MODEL_NONE) return MODEL_NONE;
    memset(&pos->items[slot], 0, sizeof pos->items[slot]);
    pos->items[slot].key = key;
    pos->n_items = model_count_up(pos->n_items);
    return slot;
}

static void item_set(outside_money_pos *pos, const pos_item_set *set) {
    if (set->key == 0) return;
    bool fits = set->n_groups <= 4u && set->status <= 1u && set->forbid <= 1u;
    uint32_t slot = fits ? claim_item(pos, set->key) : MODEL_NONE;
    if (slot == MODEL_NONE) {
        pos->n_unapplied = model_count_up(pos->n_unapplied);
        return;
    }
    outside_money_item *item = &pos->items[slot];
    item->pos_id = set->pos_id;
    memcpy(item->inv, set->inv, sizeof item->inv);
    item->flags = (uint8_t)((item->flags & 1u) | 16u | (set->flags & 6u));
    if (set->status == 1u) forget_change_of(pos, set->key);
}

static void item_end(outside_money_pos *pos, uint16_t kind, uint32_t key) {
    uint32_t slot = key == 0 ? MODEL_NONE : item_slot(pos, key);
    if (slot == MODEL_NONE) return;
    forget_change_of(pos, key);
    if (kind == OUTSIDE_FOREIGN_POS_ITEM_GONE) {
        pos->items[slot].flags = (uint8_t)(pos->items[slot].flags | 8u);
        return;
    }
    memset(&pos->items[slot], 0, sizeof pos->items[slot]);
    pos->n_items = model_count_down(pos->n_items);
}

void model_item_apply(outside_money_pos *pos, uint16_t kind, const unsigned char *payload) {
    pos_item_set set;
    pos_key key;
    memcpy(&set, payload, sizeof set);
    memcpy(&key, payload, sizeof key);
    if (kind == OUTSIDE_FOREIGN_POS_ITEM_SET) item_set(pos, &set);
    if (kind == OUTSIDE_FOREIGN_POS_ITEM_GONE || kind == OUTSIDE_FOREIGN_POS_ITEM_DROPPED) item_end(pos, kind, key.key);
}

uint32_t model_item_pos_id(const outside_money_pos *pos, uint32_t key) {
    uint32_t slot = key == 0 ? MODEL_NONE : item_slot(pos, key);
    return slot == MODEL_NONE ? 0 : pos->items[slot].pos_id;
}
