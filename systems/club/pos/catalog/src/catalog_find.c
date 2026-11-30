#include <string.h>

#include "systems/club/pos/catalog/src/catalog_internal.h"

uint32_t pos_item_at(const pos_slice_t *catalog, uint32_t key) {
    uint32_t slot;
    for (slot = 0; slot < POS_ITEMS_CAP; slot++) {
        if (catalog->items[slot].key == key) return slot;
    }
    return POS_MISSING;
}

uint32_t pos_item_at_pos_id(const pos_slice_t *catalog, uint32_t pos_id) {
    uint32_t slot;
    if (pos_id == 0) return POS_MISSING;
    for (slot = 0; slot < POS_ITEMS_CAP; slot++) {
        if (catalog->items[slot].key != 0 && catalog->items[slot].pos_id == pos_id) return slot;
    }
    return POS_MISSING;
}

uint32_t pos_change_at(const pos_slice_t *catalog, uint32_t change) {
    uint32_t slot;
    for (slot = 0; slot < POS_CHANGES_CAP; slot++) {
        if (catalog->changes[slot].change == change) return slot;
    }
    return POS_MISSING;
}

uint32_t pos_change_at_key(const pos_slice_t *catalog, uint32_t key) {
    uint32_t slot;
    if (key == 0) return POS_MISSING;
    for (slot = 0; slot < POS_CHANGES_CAP; slot++) {
        if (catalog->changes[slot].change != 0 && catalog->changes[slot].key == key) return slot;
    }
    return POS_MISSING;
}

uint32_t pos_group_at(const pos_slice_t *catalog, uint32_t group) {
    uint32_t slot;
    for (slot = 0; slot < POS_GROUPS_CAP; slot++) {
        if (catalog->groups[slot].group == group) return slot;
    }
    return POS_MISSING;
}

bool pos_price_ok(int32_t price_cents) {
    return price_cents >= 0 && price_cents <= POS_PRICE_MAX_CENTS;
}

bool pos_group_known(const pos_slice_t *catalog, uint32_t group) {
    return group != 0 && pos_group_at(catalog, group) != POS_MISSING;
}

uint32_t pos_first_key(const pos_slice_t *catalog) {
    return catalog->next_key == 0 ? 1u : catalog->next_key;
}

uint32_t pos_first_change(const pos_slice_t *catalog) {
    return catalog->next_change == 0 ? 1u : catalog->next_change;
}

static uint32_t lowest_gone(const pos_slice_t *catalog) {
    uint32_t slot, best = POS_MISSING;
    for (slot = 0; slot < POS_ITEMS_CAP; slot++) {
        const pos_item_t *item = &catalog->items[slot];
        if (item->key == 0 || (item->flags & POS_FLAG_GONE) == 0) continue;
        if (best == POS_MISSING || item->key < catalog->items[best].key) best = slot;
    }
    return best;
}

bool pos_item_room(const pos_slice_t *catalog, uint32_t *evict) {
    *evict = POS_MISSING;
    if (pos_item_at(catalog, 0) != POS_MISSING) return true;
    *evict = lowest_gone(catalog);
    return *evict != POS_MISSING;
}

bool pos_change_room(const pos_slice_t *catalog) {
    return pos_change_at(catalog, 0) != POS_MISSING && pos_first_change(catalog) < UINT32_MAX;
}

bool pos_item_has_group(const pos_item_t *item, uint32_t group) {
    uint32_t index;
    for (index = 0; index < item->n_groups && index < POS_ITEM_GROUPS; index++) {
        if (item->groups[index] == group) return true;
    }
    return false;
}

static bool group_referenced(const pos_slice_t *catalog, uint32_t group) {
    uint32_t slot;
    for (slot = 0; slot < POS_ITEMS_CAP; slot++) {
        if (catalog->items[slot].key != 0 && pos_item_has_group(&catalog->items[slot], group)) return true;
    }
    for (slot = 0; slot < POS_CHANGES_CAP; slot++) {
        if (catalog->changes[slot].change != 0 && catalog->changes[slot].group == group) return true;
    }
    return false;
}

static bool evictable(const pos_slice_t *catalog, uint32_t slot) {
    const pos_category_t *entry = &catalog->categories.entries[slot];
    uint32_t group = catalog->groups[slot].group;
    if (group == 0 || entry->change != 0 || (entry->flags & POS_CATEGORY_FLAG_LOCAL) != 0) return false;
    return !group_referenced(catalog, group);
}

static bool evicted_first(const pos_slice_t *catalog, uint32_t slot, uint32_t best) {
    bool gone, best_gone;
    if (best == POS_MISSING) return true;
    gone = (catalog->categories.entries[slot].flags & POS_CATEGORY_FLAG_GONE) != 0;
    best_gone = (catalog->categories.entries[best].flags & POS_CATEGORY_FLAG_GONE) != 0;
    if (gone != best_gone) return gone;
    return catalog->groups[slot].group < catalog->groups[best].group;
}

uint32_t pos_evictable_group(const pos_slice_t *catalog) {
    uint32_t slot, best = POS_MISSING;
    for (slot = 0; slot < POS_GROUPS_CAP; slot++) {
        if (evictable(catalog, slot) && evicted_first(catalog, slot, best)) best = slot;
    }
    return best;
}

uint32_t pos_item_key_naming(const pos_slice_t *catalog, uint32_t group) {
    uint32_t slot, best = 0;
    for (slot = 0; slot < POS_CHANGES_CAP; slot++) {
        const pos_change_t *change = &catalog->changes[slot];
        if (change->change == 0 || change->group != group) continue;
        if (best == 0 || change->key < best) best = change->key;
    }
    return best;
}

static bool on_pos(const pos_item_t *item) {
    return item->key != 0 && item->pos_id != 0 && (item->flags & POS_FLAG_LOCAL) == 0;
}

static bool default_candidate(const pos_item_t *item, uint32_t group) {
    return on_pos(item) && (item->flags & POS_FLAG_GONE) == 0 && item->status == POS_STATUS_NORMAL &&
           pos_item_has_group(item, group);
}

uint32_t pos_default_source(const pos_slice_t *catalog, uint32_t group) {
    uint32_t best[2] = {POS_MISSING, POS_MISSING};
    uint32_t slot;
    for (slot = 0; slot < POS_ITEMS_CAP; slot++) {
        const pos_item_t *item = &catalog->items[slot];
        size_t forbidden = item->forbid != 0 ? 1u : 0u;
        if (!default_candidate(item, group)) continue;
        if (best[forbidden] == POS_MISSING || item->pos_id > catalog->items[best[forbidden]].pos_id) {
            best[forbidden] = slot;
        }
    }
    return best[0] != POS_MISSING ? best[0] : best[1];
}

bool pos_tax_group_in_use(const pos_slice_t *catalog, uint32_t tax_group) {
    uint32_t slot;
    for (slot = 0; slot < POS_ITEMS_CAP; slot++) {
        if (on_pos(&catalog->items[slot]) && catalog->items[slot].tax_group == tax_group) return true;
    }
    return false;
}

bool pos_unit_in_use(const pos_slice_t *catalog, uint32_t unit) {
    uint32_t slot;
    for (slot = 0; slot < POS_ITEMS_CAP; slot++) {
        if (on_pos(&catalog->items[slot]) && catalog->items[slot].unit == unit) return true;
    }
    return false;
}

bool pos_waiting_covers(const pos_slice_t *catalog, uint32_t key, unsigned field) {
    uint32_t slot = pos_change_at_key(catalog, key);
    if (slot == POS_MISSING) return false;
    return catalog->changes[slot].state == POS_STATE_WAITING && (catalog->changes[slot].mask & field) != 0;
}

size_t pos_insert_sorted(const pos_slice_t *catalog, pos_order_t order, uint32_t *slots, size_t count, size_t cap,
                         uint32_t slot) {
    size_t low = 0, high = count;
    while (low < high) {
        size_t middle = low + (high - low) / 2u;
        if (order(catalog, slots[middle], slot) < 0) {
            low = middle + 1u;
        } else {
            high = middle;
        }
    }
    if (low >= cap) return count;
    if (count == cap) count--;
    memmove(&slots[low + 1u], &slots[low], (count - low) * sizeof slots[0]);
    slots[low] = slot;
    return count + 1u;
}
