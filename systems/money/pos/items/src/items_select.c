#include <string.h>

#include "systems/money/pos/items/src/items_part.h"

bool items_menu_read(const items_menu *menu) {
    for (uint32_t slot = 0; menu != NULL && slot < POS_ITEMS_CAP; slot++) {
        if (menu->items[slot].key != 0 && (menu->items[slot].flags & POS_FLAG_PULLED) != 0) return true;
    }
    return false;
}

uint32_t items_key_of_pos_id(const items_menu *menu, uint32_t pos_id) {
    if (menu == NULL) return 0;
    uint32_t slot = items_item_at_pos_id(menu, pos_id);
    return slot == ITEMS_MISSING ? 0 : menu->items[slot].key;
}

bool items_item_view(const items_menu *menu, uint32_t key, items_view *result) {
    if (menu == NULL || key == 0 || result == NULL) return false;
    uint32_t slot = items_item_at(menu, key);
    if (slot == ITEMS_MISSING) return false;
    items_view_at(menu, slot, result);
    return true;
}

static bool listed(const items_view *shown, const items_query *query) {
    if (query == NULL) return shown->sale == ITEMS_SALE_ON;
    if (!query->include_retired && shown->sale != ITEMS_SALE_ON) return false;
    if (query->group != 0 && !items_view_has_group(shown, query->group)) return false;
    return query->search.len == 0 || items_fold_contains(shown->name, query->search);
}

static int item_order(const items_menu *menu, uint32_t left, uint32_t right) {
    items_view first, second;
    items_view_at(menu, left, &first);
    items_view_at(menu, right, &second);
    if ((first.n_groups == 0) != (second.n_groups == 0)) return first.n_groups == 0 ? 1 : -1;
    int order = 0;
    if (first.n_groups != 0) {
        order = items_text_order(items_group_name(menu, first.groups[0]), items_group_name(menu, second.groups[0]));
    }
    if (order == 0) order = items_text_order(first.name, second.name);
    if (order != 0 || first.key == second.key) return order;
    return first.key < second.key ? -1 : 1;
}

size_t items_list(const items_menu *menu, const items_query *query, uint32_t *keys, size_t cap) {
    items_sorted sorted = {.menu = menu, .order = item_order, .slots = keys, .count = 0, .cap = cap};
    items_view shown;
    if (menu == NULL || keys == NULL || cap == 0) return 0;
    for (uint32_t slot = 0; slot < POS_ITEMS_CAP; slot++) {
        if (menu->items[slot].key == 0) continue;
        items_view_at(menu, slot, &shown);
        if (listed(&shown, query)) items_insert_sorted(&sorted, slot);
    }
    for (size_t index = 0; index < sorted.count; index++) keys[index] = menu->items[keys[index]].key;
    return sorted.count;
}

void items_insert_sorted(items_sorted *sorted, uint32_t slot) {
    size_t low = 0, high = sorted->count;
    while (low < high) {
        size_t middle = low + (high - low) / 2u;
        if (sorted->order(sorted->menu, sorted->slots[middle], slot) < 0) {
            low = middle + 1u;
        } else {
            high = middle;
        }
    }
    if (low >= sorted->cap) return;
    if (sorted->count == sorted->cap) sorted->count--;
    memmove(&sorted->slots[low + 1u], &sorted->slots[low], (sorted->count - low) * sizeof sorted->slots[0]);
    sorted->slots[low] = slot;
    sorted->count++;
}
