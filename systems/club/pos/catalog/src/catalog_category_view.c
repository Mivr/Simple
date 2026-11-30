#include <string.h>

#include "systems/club/pos/catalog/src/catalog_internal.h"

const pos_category_t *pos_entry(const pos_slice_t *catalog, uint32_t slot) {
    return &catalog->categories.entries[slot];
}

bool pos_entry_is(const pos_category_t *entry, unsigned flag) {
    return (entry->flags & flag) != 0;
}

static bool waiting_with(const pos_category_t *entry, unsigned field) {
    return entry->change != 0 && entry->state == POS_STATE_WAITING && (entry->mask & field) != 0;
}

static bool name_overlaid(const pos_category_t *entry) {
    return waiting_with(entry, POS_CATEGORY_FIELD_NAME) || pos_entry_is(entry, POS_CATEGORY_FLAG_LOCAL);
}

core_str_t pos_category_name_at(const pos_slice_t *catalog, uint32_t slot) {
    const pos_category_t *entry = pos_entry(catalog, slot);
    if (name_overlaid(entry)) return pos_text(entry->want_name, POS_NAME_BYTES);
    return pos_text(catalog->groups[slot].name, POS_NAME_BYTES);
}

uint8_t pos_category_name_flags_at(const pos_slice_t *catalog, uint32_t slot) {
    if (name_overlaid(pos_entry(catalog, slot))) return 0;
    return (uint8_t)(catalog->groups[slot].flags & POS_FLAG_NAME_CUT);
}

int32_t pos_category_order_at(const pos_slice_t *catalog, uint32_t slot, bool *known) {
    const pos_category_t *entry = pos_entry(catalog, slot);
    bool local = pos_entry_is(entry, POS_CATEGORY_FLAG_LOCAL);
    if (waiting_with(entry, POS_CATEGORY_FIELD_ORDER) || (local && (entry->mask & POS_CATEGORY_FIELD_ORDER) != 0)) {
        *known = true;
        return entry->want_order;
    }
    if (local) {
        *known = true;
        return 0;
    }
    *known = pos_entry_is(entry, POS_CATEGORY_FLAG_LISTED);
    return entry->order;
}

uint32_t pos_category_at_change(const pos_slice_t *catalog, uint32_t change) {
    uint32_t slot;
    if (change == 0) return POS_MISSING;
    for (slot = 0; slot < POS_GROUPS_CAP; slot++) {
        if (catalog->groups[slot].group != 0 && catalog->categories.entries[slot].change == change) return slot;
    }
    return POS_MISSING;
}

uint32_t pos_category_clash(const pos_slice_t *catalog, core_str_t name, uint32_t except_slot) {
    uint32_t slot, best = POS_MISSING;
    for (slot = 0; slot < POS_GROUPS_CAP; slot++) {
        uint32_t group = catalog->groups[slot].group;
        if (group == 0 || slot == except_slot || pos_entry_is(pos_entry(catalog, slot), POS_CATEGORY_FLAG_GONE)) {
            continue;
        }
        if (best != POS_MISSING && group > catalog->groups[best].group) continue;
        if (pos_fold_equal(pos_category_name_at(catalog, slot), name)) best = slot;
    }
    return best;
}

bool pos_category_gone(const pos_slice_t *catalog, uint32_t group) {
    uint32_t slot = group == 0 ? POS_MISSING : pos_group_at(catalog, group);
    return slot != POS_MISSING && pos_entry_is(pos_entry(catalog, slot), POS_CATEGORY_FLAG_GONE);
}

static bool update_pushable(const pos_slice_t *catalog, uint32_t slot) {
    const pos_category_t *entry = pos_entry(catalog, slot);
    unsigned state = entry->flags & (POS_CATEGORY_FLAG_LISTED | POS_CATEGORY_FLAG_GONE | POS_CATEGORY_FLAG_EXTRAS);
    if (state != POS_CATEGORY_FLAG_LISTED) return false;
    return (entry->mask & POS_CATEGORY_FIELD_NAME) != 0 || (catalog->groups[slot].flags & POS_FLAG_NAME_CUT) == 0;
}

bool pos_category_pushable(const pos_slice_t *catalog, uint32_t slot) {
    const pos_category_t *entry = pos_entry(catalog, slot);
    if (entry->change == 0 || entry->state != POS_STATE_WAITING) return false;
    if (entry->kind == POS_CHANGE_ADD) return true;
    return entry->kind == POS_CHANGE_UPDATE && update_pushable(catalog, slot);
}
