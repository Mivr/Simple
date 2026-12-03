#include "systems/money/pos/items/src/items_part.h"

static uint32_t lowest_gone(const items_menu *menu) {
    uint32_t best = ITEMS_MISSING;
    for (uint32_t slot = 0; slot < POS_ITEMS_CAP; slot++) {
        const items_item *item = &menu->items[slot];
        if (item->key == 0 || (item->flags & POS_FLAG_GONE) == 0) continue;
        if (best == ITEMS_MISSING || item->key < menu->items[best].key) best = slot;
    }
    return best;
}

bool items_item_room(const items_menu *menu, uint32_t *evict) {
    *evict = ITEMS_MISSING;
    if (items_item_at(menu, 0) != ITEMS_MISSING) return true;
    *evict = lowest_gone(menu);
    return *evict != ITEMS_MISSING;
}

static bool group_referenced(const items_menu *menu, uint32_t group) {
    for (uint32_t slot = 0; slot < POS_ITEMS_CAP; slot++) {
        if (menu->items[slot].key != 0 && items_item_has_group(&menu->items[slot], group)) return true;
    }
    for (uint32_t slot = 0; slot < POS_CHANGES_CAP; slot++) {
        if (menu->changes[slot].change != 0 && menu->changes[slot].group == group) return true;
    }
    return false;
}

static bool evictable(const items_menu *menu, uint32_t slot) {
    const items_category_entry *entry = &menu->categories.entries[slot];
    uint32_t group = menu->groups[slot].group;
    if (group == 0 || entry->change != 0 || items_entry_is(entry, POS_CATEGORY_FLAG_LOCAL)) return false;
    return !group_referenced(menu, group);
}

static bool evicted_first(const items_menu *menu, uint32_t slot, uint32_t best) {
    if (best == ITEMS_MISSING) return true;
    bool gone = items_entry_is(&menu->categories.entries[slot], POS_CATEGORY_FLAG_GONE);
    bool best_gone = items_entry_is(&menu->categories.entries[best], POS_CATEGORY_FLAG_GONE);
    if (gone != best_gone) return gone;
    return menu->groups[slot].group < menu->groups[best].group;
}

uint32_t items_evictable_group(const items_menu *menu) {
    uint32_t best = ITEMS_MISSING;
    for (uint32_t slot = 0; slot < POS_GROUPS_CAP; slot++) {
        if (evictable(menu, slot) && evicted_first(menu, slot, best)) best = slot;
    }
    return best;
}

static bool default_candidate(const items_item *item, uint32_t group) {
    bool on_pos = item->key != 0 && item->pos_id != 0 && (item->flags & (POS_FLAG_LOCAL | POS_FLAG_GONE)) == 0;
    return on_pos && item->status == POS_STATUS_NORMAL && items_item_has_group(item, group);
}

uint32_t items_default_source(const items_menu *menu, uint32_t group) {
    uint32_t best[2] = {ITEMS_MISSING, ITEMS_MISSING};
    for (uint32_t slot = 0; slot < POS_ITEMS_CAP; slot++) {
        const items_item *item = &menu->items[slot];
        size_t forbidden = item->forbid != 0 ? 1u : 0u;
        if (!default_candidate(item, group)) continue;
        if (best[forbidden] == ITEMS_MISSING || item->pos_id > menu->items[best[forbidden]].pos_id) best[forbidden] = slot;
    }
    return best[0] != ITEMS_MISSING ? best[0] : best[1];
}
