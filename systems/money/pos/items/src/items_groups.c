#include <string.h>

#include "systems/money/pos/items/src/items_part.h"

core_str_t items_group_name(const items_menu *menu, uint32_t group) {
    if (menu == NULL || group == 0) return items_empty_text();
    uint32_t slot = items_group_at(menu, group);
    if (slot == ITEMS_MISSING) return items_empty_text();
    return items_category_name_at(menu, slot);
}

uint32_t items_group_by_name(const items_menu *menu, core_str_t name) {
    uint32_t best = 0;
    for (uint32_t slot = 0; menu != NULL && slot < POS_GROUPS_CAP; slot++) {
        uint32_t group = menu->groups[slot].group;
        if (group == 0 || (best != 0 && group > best)) continue;
        if (items_entry_is(&menu->categories.entries[slot], POS_CATEGORY_FLAG_GONE)) continue;
        if (items_fold_equal(items_category_name_at(menu, slot), name)) best = group;
    }
    return best;
}

static void count_sales(const items_menu *menu, uint32_t group, items_group_info *result) {
    items_view shown;
    for (uint32_t slot = 0; slot < POS_ITEMS_CAP; slot++) {
        if (menu->items[slot].key == 0) continue;
        items_view_at(menu, slot, &shown);
        if (!items_view_has_group(&shown, group)) continue;
        result->on_sale += shown.sale == ITEMS_SALE_ON ? 1u : 0u;
        result->retired += shown.sale == ITEMS_SALE_RETIRED ? 1u : 0u;
    }
}

bool items_group_describe(const items_menu *menu, uint32_t group, items_group_info *result) {
    if (menu == NULL || group == 0 || result == NULL) return false;
    uint32_t slot = items_group_at(menu, group);
    if (slot == ITEMS_MISSING) return false;
    memset(result, 0, sizeof *result);
    result->group = group;
    result->flags = (uint8_t)(menu->groups[slot].flags & ~POS_FLAG_NAME_CUT);
    result->flags = (uint8_t)(result->flags | items_category_name_flags_at(menu, slot));
    result->name = items_category_name_at(menu, slot);
    count_sales(menu, group, result);
    uint32_t source = items_default_source(menu, group);
    if (source == ITEMS_MISSING) return true;
    result->tax_group = menu->items[source].tax_group;
    result->unit = menu->items[source].unit;
    return true;
}

static int group_order(const items_menu *menu, uint32_t left, uint32_t right) {
    uint32_t first = menu->groups[left].group, second = menu->groups[right].group;
    int order = items_text_order(items_category_name_at(menu, left), items_category_name_at(menu, right));
    if (order != 0 || first == second) return order;
    return first < second ? -1 : 1;
}

size_t items_group_list(const items_menu *menu, uint32_t *groups, size_t cap) {
    items_sorted sorted = {.menu = menu, .order = group_order, .slots = groups, .count = 0, .cap = cap};
    if (menu == NULL || groups == NULL || cap == 0) return 0;
    for (uint32_t slot = 0; slot < POS_GROUPS_CAP; slot++) {
        if (menu->groups[slot].group != 0) items_insert_sorted(&sorted, slot);
    }
    for (size_t index = 0; index < sorted.count; index++) groups[index] = menu->groups[groups[index]].group;
    return sorted.count;
}
