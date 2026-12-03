#include "systems/money/pos/items/src/items_part.h"

uint32_t items_up(uint32_t count) {
    return count == UINT32_MAX ? count : count + 1u;
}

uint32_t items_down(uint32_t count) {
    return count == 0 ? 0 : count - 1u;
}

uint32_t items_past(uint32_t next, uint32_t used) {
    uint32_t after = items_up(used);
    return next > after ? next : after;
}

uint32_t items_item_at(const items_menu *menu, uint32_t key) {
    for (uint32_t slot = 0; slot < POS_ITEMS_CAP; slot++) {
        if (menu->items[slot].key == key) return slot;
    }
    return ITEMS_MISSING;
}

uint32_t items_item_at_pos_id(const items_menu *menu, uint32_t pos_id) {
    if (pos_id == 0) return ITEMS_MISSING;
    for (uint32_t slot = 0; slot < POS_ITEMS_CAP; slot++) {
        if (menu->items[slot].key != 0 && menu->items[slot].pos_id == pos_id) return slot;
    }
    return ITEMS_MISSING;
}

uint32_t items_change_at(const items_menu *menu, uint32_t change) {
    for (uint32_t slot = 0; slot < POS_CHANGES_CAP; slot++) {
        if (menu->changes[slot].change == change) return slot;
    }
    return ITEMS_MISSING;
}

uint32_t items_change_at_key(const items_menu *menu, uint32_t key) {
    if (key == 0) return ITEMS_MISSING;
    for (uint32_t slot = 0; slot < POS_CHANGES_CAP; slot++) {
        if (menu->changes[slot].change != 0 && menu->changes[slot].key == key) return slot;
    }
    return ITEMS_MISSING;
}

uint32_t items_group_at(const items_menu *menu, uint32_t group) {
    for (uint32_t slot = 0; slot < POS_GROUPS_CAP; slot++) {
        if (menu->groups[slot].group == group) return slot;
    }
    return ITEMS_MISSING;
}

uint32_t items_first_key(const items_menu *menu) {
    return menu->next_key == 0 ? 1u : menu->next_key;
}

bool items_item_has_group(const items_item *item, uint32_t group) {
    for (uint32_t index = 0; index < item->n_groups && index < POS_ITEM_GROUPS; index++) {
        if (item->groups[index] == group) return true;
    }
    return false;
}

bool items_waiting_covers(const items_menu *menu, uint32_t key, unsigned field) {
    uint32_t slot = items_change_at_key(menu, key);
    if (slot == ITEMS_MISSING) return false;
    return menu->changes[slot].state == POS_STATE_WAITING && (menu->changes[slot].mask & field) != 0;
}

bool items_group_is_local(uint32_t group) {
    return group >= POS_GROUP_LOCAL;
}

bool items_entry_is(const items_category_entry *entry, unsigned flag) {
    return (entry->flags & flag) != 0;
}
