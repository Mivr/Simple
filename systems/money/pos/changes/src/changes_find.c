#include "systems/money/pos/changes/src/changes_part.h"

uint32_t changes_item_at(const items_menu *menu, uint32_t key) {
    for (uint32_t slot = 0; slot < POS_ITEMS_CAP; slot++) {
        if (menu->items[slot].key == key) return slot;
    }
    return CHANGES_MISSING;
}

uint32_t changes_item_at_pos_id(const items_menu *menu, uint32_t pos_id) {
    if (pos_id == 0) return CHANGES_MISSING;
    for (uint32_t slot = 0; slot < POS_ITEMS_CAP; slot++) {
        if (menu->items[slot].key != 0 && menu->items[slot].pos_id == pos_id) return slot;
    }
    return CHANGES_MISSING;
}

uint32_t changes_change_at(const items_menu *menu, uint32_t change) {
    for (uint32_t slot = 0; slot < POS_CHANGES_CAP; slot++) {
        if (menu->changes[slot].change == change) return slot;
    }
    return CHANGES_MISSING;
}

uint32_t changes_change_at_key(const items_menu *menu, uint32_t key) {
    if (key == 0) return CHANGES_MISSING;
    for (uint32_t slot = 0; slot < POS_CHANGES_CAP; slot++) {
        if (menu->changes[slot].change != 0 && menu->changes[slot].key == key) return slot;
    }
    return CHANGES_MISSING;
}

uint32_t changes_group_at(const items_menu *menu, uint32_t group) {
    for (uint32_t slot = 0; slot < POS_GROUPS_CAP; slot++) {
        if (menu->groups[slot].group == group) return slot;
    }
    return CHANGES_MISSING;
}

uint32_t changes_category_at_change(const items_menu *menu, uint32_t change) {
    if (change == 0) return CHANGES_MISSING;
    for (uint32_t slot = 0; slot < POS_GROUPS_CAP; slot++) {
        if (menu->groups[slot].group != 0 && menu->categories.entries[slot].change == change) return slot;
    }
    return CHANGES_MISSING;
}

uint32_t changes_first_key(const items_menu *menu) {
    return menu->next_key == 0 ? 1u : menu->next_key;
}

uint32_t changes_first_change(const items_menu *menu) {
    return menu->next_change == 0 ? 1u : menu->next_change;
}

uint32_t changes_first_category_key(const items_menu *menu) {
    return menu->categories.next_key == 0 ? 1u : menu->categories.next_key;
}

uint32_t changes_first_category_change(const items_menu *menu) {
    return menu->categories.next_change == 0 ? 1u : menu->categories.next_change;
}

bool changes_item_has_group(const items_item *item, uint32_t group) {
    for (uint32_t index = 0; index < item->n_groups && index < POS_ITEM_GROUPS; index++) {
        if (item->groups[index] == group) return true;
    }
    return false;
}

bool changes_entry_is(const items_category_entry *entry, unsigned flag) {
    return (entry->flags & flag) != 0;
}

bool changes_category_gone(const items_menu *menu, uint32_t group) {
    uint32_t slot = group == 0 ? CHANGES_MISSING : changes_group_at(menu, group);
    return slot != CHANGES_MISSING && changes_entry_is(&menu->categories.entries[slot], POS_CATEGORY_FLAG_GONE);
}

uint32_t changes_item_key_naming(const items_menu *menu, uint32_t group) {
    uint32_t best = 0;
    for (uint32_t slot = 0; slot < POS_CHANGES_CAP; slot++) {
        const items_change *change = &menu->changes[slot];
        if (change->change == 0 || change->group != group) continue;
        if (best == 0 || change->key < best) best = change->key;
    }
    return best;
}
