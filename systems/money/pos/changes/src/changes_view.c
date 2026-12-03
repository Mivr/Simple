#include "systems/money/pos/changes/src/changes_part.h"

static bool groups_meet(const items_view *shown, const changes_wanted *wanted) {
    for (uint32_t index = 0; index < shown->n_groups && index < POS_ITEM_GROUPS; index++) {
        for (uint32_t other = 0; other < wanted->n_groups && other < POS_ITEM_GROUPS; other++) {
            if (shown->groups[index] == wanted->groups[other]) return true;
        }
    }
    return false;
}

uint32_t changes_clash(const items_menu *menu, const changes_wanted *wanted) {
    uint32_t best = 0;
    items_view shown;
    for (uint32_t slot = 0; slot < POS_ITEMS_CAP; slot++) {
        uint32_t key = menu->items[slot].key;
        if (key == 0 || key == wanted->key || (best != 0 && key > best)) continue;
        if (!items_item_view(menu, key, &shown)) continue;
        if (shown.sale != ITEMS_SALE_ON || !groups_meet(&shown, wanted)) continue;
        if (items_fold_equal(shown.name, wanted->name)) best = key;
    }
    return best;
}

core_str_t changes_category_name_at(const items_menu *menu, uint32_t slot) {
    return items_group_name(menu, menu->groups[slot].group);
}

bool changes_category_order_at(const items_menu *menu, uint32_t slot, int32_t *order) {
    items_category_info info;
    *order = 0;
    if (!items_category_describe(menu, menu->groups[slot].group, &info)) return false;
    *order = info.order;
    return info.order_known;
}

uint32_t changes_category_clash(const items_menu *menu, core_str_t name, uint32_t except_slot) {
    uint32_t best = CHANGES_MISSING;
    for (uint32_t slot = 0; slot < POS_GROUPS_CAP; slot++) {
        uint32_t group = menu->groups[slot].group;
        if (group == 0 || slot == except_slot || changes_entry_is(&menu->categories.entries[slot], POS_CATEGORY_FLAG_GONE)) continue;
        if (best != CHANGES_MISSING && group > menu->groups[best].group) continue;
        if (items_fold_equal(changes_category_name_at(menu, slot), name)) best = slot;
    }
    return best;
}
