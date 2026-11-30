#include <string.h>

#include "systems/club/pos/catalog/src/catalog_internal.h"

bool pos_menu_read(const pos_slice_t *catalog) {
    uint32_t slot;
    if (catalog == NULL) return false;
    for (slot = 0; slot < POS_ITEMS_CAP; slot++) {
        if (catalog->items[slot].key != 0 && (catalog->items[slot].flags & POS_FLAG_PULLED) != 0) return true;
    }
    return false;
}

uint32_t pos_key_of_pos_id(const pos_slice_t *catalog, uint32_t pos_id) {
    uint32_t slot;
    if (catalog == NULL || pos_id == 0) return 0;
    slot = pos_item_at_pos_id(catalog, pos_id);
    return slot == POS_MISSING ? 0 : catalog->items[slot].key;
}

bool pos_view(const pos_slice_t *catalog, uint32_t key, pos_view_t *out) {
    uint32_t slot;
    if (catalog == NULL || key == 0 || out == NULL) return false;
    slot = pos_item_at(catalog, key);
    if (slot == POS_MISSING) return false;
    pos_view_at(catalog, slot, out);
    return true;
}

static bool listed(const pos_view_t *view, const pos_query_t *query) {
    if (query == NULL) return view->sale == POS_SALE_ON;
    if (!query->include_retired && view->sale != POS_SALE_ON) return false;
    if (query->group != 0 && !pos_view_has_group(view, query->group)) return false;
    return query->search.len == 0 || pos_fold_contains(view->name, query->search);
}

static int item_order(const pos_slice_t *catalog, uint32_t left, uint32_t right) {
    pos_view_t first, second;
    int order;
    pos_view_at(catalog, left, &first);
    pos_view_at(catalog, right, &second);
    if ((first.n_groups == 0) != (second.n_groups == 0)) return first.n_groups == 0 ? 1 : -1;
    if (first.n_groups != 0) {
        order = pos_text_order(pos_group_name(catalog, first.groups[0]), pos_group_name(catalog, second.groups[0]));
        if (order != 0) return order;
    }
    order = pos_text_order(first.name, second.name);
    if (order != 0) return order;
    if (first.key == second.key) return 0;
    return first.key < second.key ? -1 : 1;
}

size_t pos_list(const pos_slice_t *catalog, const pos_query_t *query, uint32_t *keys, size_t cap) {
    size_t count = 0, index;
    uint32_t slot;
    pos_view_t view;
    if (catalog == NULL || keys == NULL || cap == 0) return 0;
    for (slot = 0; slot < POS_ITEMS_CAP; slot++) {
        if (catalog->items[slot].key == 0) continue;
        pos_view_at(catalog, slot, &view);
        if (listed(&view, query)) count = pos_insert_sorted(catalog, item_order, keys, count, cap, slot);
    }
    for (index = 0; index < count; index++) keys[index] = catalog->items[keys[index]].key;
    return count;
}

core_str_t pos_group_name(const pos_slice_t *catalog, uint32_t group) {
    uint32_t slot;
    if (catalog == NULL || group == 0) return pos_empty_text();
    slot = pos_group_at(catalog, group);
    if (slot == POS_MISSING) return pos_empty_text();
    return pos_category_name_at(catalog, slot);
}

uint32_t pos_group_by_name(const pos_slice_t *catalog, core_str_t name) {
    uint32_t slot, best = 0;
    if (catalog == NULL) return 0;
    for (slot = 0; slot < POS_GROUPS_CAP; slot++) {
        uint32_t group = catalog->groups[slot].group;
        if (group == 0 || (best != 0 && group > best)) continue;
        if (pos_entry_is(pos_entry(catalog, slot), POS_CATEGORY_FLAG_GONE)) continue;
        if (pos_fold_equal(pos_category_name_at(catalog, slot), name)) best = group;
    }
    return best;
}

static void count_sales(const pos_slice_t *catalog, uint32_t group, pos_group_info_t *out) {
    uint32_t slot;
    pos_view_t view;
    for (slot = 0; slot < POS_ITEMS_CAP; slot++) {
        if (catalog->items[slot].key == 0) continue;
        pos_view_at(catalog, slot, &view);
        if (!pos_view_has_group(&view, group)) continue;
        if (view.sale == POS_SALE_ON) out->on_sale++;
        if (view.sale == POS_SALE_RETIRED) out->retired++;
    }
}

bool pos_group_info(const pos_slice_t *catalog, uint32_t group, pos_group_info_t *out) {
    uint32_t slot, source;
    if (catalog == NULL || group == 0 || out == NULL) return false;
    slot = pos_group_at(catalog, group);
    if (slot == POS_MISSING) return false;
    memset(out, 0, sizeof *out);
    out->group = group;
    out->flags = (uint8_t)(catalog->groups[slot].flags & ~POS_FLAG_NAME_CUT);
    out->flags = (uint8_t)(out->flags | pos_category_name_flags_at(catalog, slot));
    out->name = pos_category_name_at(catalog, slot);
    count_sales(catalog, group, out);
    source = pos_default_source(catalog, group);
    if (source != POS_MISSING) {
        out->tax_group = catalog->items[source].tax_group;
        out->unit = catalog->items[source].unit;
    }
    return true;
}

static int group_order(const pos_slice_t *catalog, uint32_t left, uint32_t right) {
    uint32_t first = catalog->groups[left].group, second = catalog->groups[right].group;
    int order = pos_text_order(pos_category_name_at(catalog, left), pos_category_name_at(catalog, right));
    if (order != 0) return order;
    if (first == second) return 0;
    return first < second ? -1 : 1;
}

size_t pos_group_list(const pos_slice_t *catalog, uint32_t *groups, size_t cap) {
    size_t count = 0, index;
    uint32_t slot;
    if (catalog == NULL || groups == NULL || cap == 0) return 0;
    for (slot = 0; slot < POS_GROUPS_CAP; slot++) {
        if (catalog->groups[slot].group != 0) count = pos_insert_sorted(catalog, group_order, groups, count, cap, slot);
    }
    for (index = 0; index < count; index++) groups[index] = catalog->groups[groups[index]].group;
    return count;
}
