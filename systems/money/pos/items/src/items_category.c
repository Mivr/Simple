#include <string.h>

#include "systems/money/pos/items/src/items_part.h"

static bool waiting_with(const items_category_entry *entry, unsigned field) {
    return entry->change != 0 && entry->state == POS_STATE_WAITING && (entry->mask & field) != 0;
}

static bool name_overlaid(const items_category_entry *entry) {
    return waiting_with(entry, POS_CATEGORY_FIELD_NAME) || items_entry_is(entry, POS_CATEGORY_FLAG_LOCAL);
}

core_str_t items_category_name_at(const items_menu *menu, uint32_t slot) {
    const items_category_entry *entry = &menu->categories.entries[slot];
    if (name_overlaid(entry)) return items_text(entry->want_name, POS_NAME_BYTES);
    return items_text(menu->groups[slot].name, POS_NAME_BYTES);
}

uint8_t items_category_name_flags_at(const items_menu *menu, uint32_t slot) {
    if (name_overlaid(&menu->categories.entries[slot])) return 0;
    return (uint8_t)(menu->groups[slot].flags & POS_FLAG_NAME_CUT);
}

int32_t items_category_order_at(const items_menu *menu, uint32_t slot, bool *known) {
    const items_category_entry *entry = &menu->categories.entries[slot];
    bool local = items_entry_is(entry, POS_CATEGORY_FLAG_LOCAL);
    if (waiting_with(entry, POS_CATEGORY_FIELD_ORDER) || (local && (entry->mask & POS_CATEGORY_FIELD_ORDER) != 0)) {
        *known = true;
        return entry->want_order;
    }
    *known = local || items_entry_is(entry, POS_CATEGORY_FLAG_LISTED);
    return local ? 0 : entry->order;
}

uint32_t items_category_at_change(const items_menu *menu, uint32_t change) {
    if (change == 0) return ITEMS_MISSING;
    for (uint32_t slot = 0; slot < POS_GROUPS_CAP; slot++) {
        if (menu->groups[slot].group != 0 && menu->categories.entries[slot].change == change) return slot;
    }
    return ITEMS_MISSING;
}

static uint8_t category_sync(const items_category_entry *entry) {
    if (entry->change != 0 && entry->state == POS_STATE_WAITING) return ITEMS_SYNC_WAITING;
    if (entry->change != 0 && entry->state == POS_STATE_FAILED) return ITEMS_SYNC_FAILED;
    unsigned listing = entry->flags & (POS_CATEGORY_FLAG_LISTED | POS_CATEGORY_FLAG_GONE);
    return entry->change == 0 && listing == POS_CATEGORY_FLAG_LISTED ? ITEMS_SYNC_ON_POS : ITEMS_SYNC_NONE;
}

static void count_items(const items_menu *menu, uint32_t group, items_category_info *result) {
    items_view shown;
    for (uint32_t slot = 0; slot < POS_ITEMS_CAP; slot++) {
        if (menu->items[slot].key == 0 || (menu->items[slot].flags & POS_FLAG_GONE) != 0) continue;
        items_view_at(menu, slot, &shown);
        if (!items_view_has_group(&shown, group)) continue;
        result->on_sale += shown.sale == ITEMS_SALE_ON ? 1u : 0u;
        result->retired += shown.sale == ITEMS_SALE_RETIRED ? 1u : 0u;
        result->deleted += shown.sale == ITEMS_SALE_DELETED ? 1u : 0u;
    }
    result->empty = result->on_sale == 0 && result->retired == 0 && result->deleted == 0;
}

static void describe_change(const items_category_entry *entry, items_category_info *result) {
    result->key = entry->key;
    result->flags = entry->flags;
    result->change = entry->change;
    result->rev = entry->rev;
    result->kind = entry->kind;
    result->state = entry->state;
    result->mask = entry->mask;
    result->sync = category_sync(entry);
    result->reason = result->sync == ITEMS_SYNC_FAILED ? items_text(entry->reason, POS_REASON_BYTES) : items_empty_text();
}

static void describe_listing(const items_menu *menu, uint32_t slot, items_category_info *result) {
    const items_category_entry *entry = &menu->categories.entries[slot];
    result->name = items_category_name_at(menu, slot);
    result->name_flags = items_category_name_flags_at(menu, slot);
    result->order = items_category_order_at(menu, slot, &result->order_known);
    result->stand_name = items_empty_text();
    if (!items_entry_is(entry, POS_CATEGORY_FLAG_LISTED)) return;
    result->stand = entry->stand;
    result->stand_name = items_text(entry->stand_name, POS_STAND_BYTES);
}

bool items_category_describe(const items_menu *menu, uint32_t group, items_category_info *result) {
    if (menu == NULL || group == 0 || result == NULL) return false;
    uint32_t slot = items_group_at(menu, group);
    if (slot == ITEMS_MISSING) return false;
    memset(result, 0, sizeof *result);
    result->group = group;
    describe_change(&menu->categories.entries[slot], result);
    describe_listing(menu, slot, result);
    count_items(menu, group, result);
    uint32_t source = items_group_is_local(group) ? ITEMS_MISSING : items_default_source(menu, group);
    if (source == ITEMS_MISSING) return true;
    result->tax_group = menu->items[source].tax_group;
    result->unit = menu->items[source].unit;
    return true;
}

uint32_t items_category_of_key(const items_menu *menu, uint32_t key) {
    if (menu == NULL || key == 0) return 0;
    for (uint32_t slot = 0; slot < POS_GROUPS_CAP; slot++) {
        uint32_t group = menu->groups[slot].group;
        if (group != 0 && menu->categories.entries[slot].key == key) return group;
    }
    return 0;
}

void items_category_change_counts(const items_menu *menu, uint32_t *waiting, uint32_t *failed) {
    uint32_t waiting_count = 0, failed_count = 0;
    for (uint32_t slot = 0; menu != NULL && slot < POS_GROUPS_CAP; slot++) {
        const items_category_entry *entry = &menu->categories.entries[slot];
        if (menu->groups[slot].group == 0 || entry->change == 0) continue;
        waiting_count += entry->state == POS_STATE_WAITING ? 1u : 0u;
        failed_count += entry->state == POS_STATE_FAILED ? 1u : 0u;
    }
    if (waiting != NULL) *waiting = waiting_count;
    if (failed != NULL) *failed = failed_count;
}
