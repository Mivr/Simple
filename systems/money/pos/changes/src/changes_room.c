#include "systems/money/pos/changes/src/changes_part.h"

static uint32_t lowest_gone(const items_menu *menu) {
    uint32_t best = CHANGES_MISSING;
    for (uint32_t slot = 0; slot < POS_ITEMS_CAP; slot++) {
        const items_item *item = &menu->items[slot];
        if (item->key == 0 || (item->flags & POS_FLAG_GONE) == 0) continue;
        if (best == CHANGES_MISSING || item->key < menu->items[best].key) best = slot;
    }
    return best;
}

bool changes_item_room(const items_menu *menu, uint32_t *evict) {
    *evict = CHANGES_MISSING;
    if (changes_item_at(menu, 0) != CHANGES_MISSING) return true;
    *evict = lowest_gone(menu);
    return *evict != CHANGES_MISSING;
}

bool changes_change_room(const items_menu *menu) {
    return changes_change_at(menu, 0) != CHANGES_MISSING && changes_first_change(menu) < UINT32_MAX;
}

static bool group_referenced(const items_menu *menu, uint32_t group) {
    for (uint32_t slot = 0; slot < POS_ITEMS_CAP; slot++) {
        if (menu->items[slot].key != 0 && changes_item_has_group(&menu->items[slot], group)) return true;
    }
    for (uint32_t slot = 0; slot < POS_CHANGES_CAP; slot++) {
        if (menu->changes[slot].change != 0 && menu->changes[slot].group == group) return true;
    }
    return false;
}

static bool evictable(const items_menu *menu, uint32_t slot) {
    const items_category_entry *entry = &menu->categories.entries[slot];
    uint32_t group = menu->groups[slot].group;
    if (group == 0 || entry->change != 0 || changes_entry_is(entry, POS_CATEGORY_FLAG_LOCAL)) return false;
    return !group_referenced(menu, group);
}

static bool evicted_first(const items_menu *menu, uint32_t slot, uint32_t best) {
    if (best == CHANGES_MISSING) return true;
    bool gone = changes_entry_is(&menu->categories.entries[slot], POS_CATEGORY_FLAG_GONE);
    bool best_gone = changes_entry_is(&menu->categories.entries[best], POS_CATEGORY_FLAG_GONE);
    if (gone != best_gone) return gone;
    return menu->groups[slot].group < menu->groups[best].group;
}

uint32_t changes_evictable_group(const items_menu *menu) {
    uint32_t best = CHANGES_MISSING;
    for (uint32_t slot = 0; slot < POS_GROUPS_CAP; slot++) {
        if (evictable(menu, slot) && evicted_first(menu, slot, best)) best = slot;
    }
    return best;
}

static bool on_pos(const items_item *item) {
    return item->key != 0 && item->pos_id != 0 && (item->flags & POS_FLAG_LOCAL) == 0;
}

static bool default_candidate(const items_item *item, uint32_t group) {
    return on_pos(item) && (item->flags & POS_FLAG_GONE) == 0 && item->status == POS_STATUS_NORMAL &&
           changes_item_has_group(item, group);
}

uint32_t changes_default_source(const items_menu *menu, uint32_t group) {
    uint32_t best[2] = {CHANGES_MISSING, CHANGES_MISSING};
    for (uint32_t slot = 0; slot < POS_ITEMS_CAP; slot++) {
        const items_item *item = &menu->items[slot];
        size_t forbidden = item->forbid != 0 ? 1u : 0u;
        if (!default_candidate(item, group)) continue;
        if (best[forbidden] == CHANGES_MISSING || item->pos_id > menu->items[best[forbidden]].pos_id) best[forbidden] = slot;
    }
    return best[0] != CHANGES_MISSING ? best[0] : best[1];
}

bool changes_tax_group_in_use(const items_menu *menu, uint32_t tax_group) {
    for (uint32_t slot = 0; slot < POS_ITEMS_CAP; slot++) {
        if (on_pos(&menu->items[slot]) && menu->items[slot].tax_group == tax_group) return true;
    }
    return false;
}

bool changes_unit_in_use(const items_menu *menu, uint32_t unit) {
    for (uint32_t slot = 0; slot < POS_ITEMS_CAP; slot++) {
        if (on_pos(&menu->items[slot]) && menu->items[slot].unit == unit) return true;
    }
    return false;
}

bool changes_inv_taken(const items_menu *menu, const char *inv) {
    for (uint32_t slot = 0; slot < POS_ITEMS_CAP; slot++) {
        const items_item *item = &menu->items[slot];
        if (item->key == 0 || (item->flags & POS_FLAG_INV_CUT) != 0) continue;
        if (changes_inv_equal(item->inv, inv)) return true;
    }
    return false;
}

uint32_t changes_free_key(const items_menu *menu) {
    uint32_t key = changes_first_key(menu);
    char inv[POS_INV_BYTES];
    for (uint32_t tries = 0; tries <= POS_ITEMS_CAP && key < UINT32_MAX; tries++, key++) {
        changes_club_inv(key, inv);
        if (!changes_inv_taken(menu, inv)) return key;
    }
    return 0;
}
