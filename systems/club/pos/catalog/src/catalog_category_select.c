#include <string.h>

#include "systems/club/pos/catalog/src/catalog_internal.h"

bool pos_group_is_local(uint32_t group) {
    return group >= POS_GROUP_LOCAL;
}

static uint8_t category_sync(const pos_category_t *entry) {
    if (entry->change != 0 && entry->state == POS_STATE_WAITING) return POS_SYNC_WAITING;
    if (entry->change != 0 && entry->state == POS_STATE_FAILED) return POS_SYNC_FAILED;
    if (entry->change == 0 && (entry->flags & (POS_CATEGORY_FLAG_LISTED | POS_CATEGORY_FLAG_GONE)) ==
                                  POS_CATEGORY_FLAG_LISTED) {
        return POS_SYNC_ON_POS;
    }
    return POS_SYNC_NONE;
}

static void count_items(const pos_slice_t *catalog, uint32_t group, pos_category_info_t *out) {
    uint32_t slot;
    pos_view_t view;
    for (slot = 0; slot < POS_ITEMS_CAP; slot++) {
        if (catalog->items[slot].key == 0 || (catalog->items[slot].flags & POS_FLAG_GONE) != 0) continue;
        pos_view_at(catalog, slot, &view);
        if (!pos_view_has_group(&view, group)) continue;
        if (view.sale == POS_SALE_ON) out->on_sale++;
        if (view.sale == POS_SALE_RETIRED) out->retired++;
        if (view.sale == POS_SALE_DELETED) out->deleted++;
    }
    out->empty = out->on_sale == 0 && out->retired == 0 && out->deleted == 0;
}

static void describe_change(const pos_category_t *entry, pos_category_info_t *out) {
    out->key = entry->key;
    out->flags = entry->flags;
    out->change = entry->change;
    out->rev = entry->rev;
    out->kind = entry->kind;
    out->state = entry->state;
    out->mask = entry->mask;
    out->sync = category_sync(entry);
    out->reason = out->sync == POS_SYNC_FAILED ? pos_text(entry->reason, POS_REASON_BYTES) : pos_empty_text();
}

static void describe_defaults(const pos_slice_t *catalog, uint32_t group, pos_category_info_t *out) {
    uint32_t source;
    if (pos_group_is_local(group)) return;
    source = pos_default_source(catalog, group);
    if (source == POS_MISSING) return;
    out->tax_group = catalog->items[source].tax_group;
    out->unit = catalog->items[source].unit;
}

bool pos_category(const pos_slice_t *catalog, uint32_t group, pos_category_info_t *out) {
    const pos_category_t *entry;
    uint32_t slot;
    if (catalog == NULL || group == 0 || out == NULL) return false;
    slot = pos_group_at(catalog, group);
    if (slot == POS_MISSING) return false;
    entry = pos_entry(catalog, slot);
    memset(out, 0, sizeof *out);
    out->group = group;
    describe_change(entry, out);
    out->name = pos_category_name_at(catalog, slot);
    out->name_flags = pos_category_name_flags_at(catalog, slot);
    out->order = pos_category_order_at(catalog, slot, &out->order_known);
    out->stand_name = pos_empty_text();
    if (pos_entry_is(entry, POS_CATEGORY_FLAG_LISTED)) {
        out->stand = entry->stand;
        out->stand_name = pos_text(entry->stand_name, POS_STAND_BYTES);
    }
    count_items(catalog, group, out);
    describe_defaults(catalog, group, out);
    return true;
}

uint32_t pos_category_of_key(const pos_slice_t *catalog, uint32_t key) {
    uint32_t slot;
    if (catalog == NULL || key == 0) return 0;
    for (slot = 0; slot < POS_GROUPS_CAP; slot++) {
        uint32_t group = catalog->groups[slot].group;
        if (group != 0 && pos_entry(catalog, slot)->key == key) return group;
    }
    return 0;
}

static void describe_push(const pos_slice_t *catalog, uint32_t slot, pos_category_push_t *out) {
    const pos_category_t *entry = pos_entry(catalog, slot);
    bool name = (entry->mask & POS_CATEGORY_FIELD_NAME) != 0, order = (entry->mask & POS_CATEGORY_FIELD_ORDER) != 0;
    out->change = entry->change;
    out->rev = entry->rev;
    out->kind = entry->kind;
    out->state = entry->state;
    out->mask = entry->mask;
    out->group = entry->kind == POS_CHANGE_ADD ? 0 : catalog->groups[slot].group;
    out->name = pos_text(name ? entry->want_name : catalog->groups[slot].name, POS_NAME_BYTES);
    out->order = order ? (int32_t)entry->want_order : entry->order;
    out->send_order = entry->kind == POS_CHANGE_UPDATE || (entry->kind == POS_CHANGE_ADD && order);
    out->pushable = pos_category_pushable(catalog, slot);
}

bool pos_category_push(const pos_slice_t *catalog, uint32_t change, pos_category_push_t *out) {
    uint32_t slot;
    if (catalog == NULL || change == 0 || out == NULL) return false;
    slot = pos_category_at_change(catalog, change);
    if (slot == POS_MISSING) return false;
    memset(out, 0, sizeof *out);
    describe_push(catalog, slot, out);
    return true;
}

uint32_t pos_category_next_waiting(const pos_slice_t *catalog, uint32_t after) {
    uint32_t slot, best = 0;
    if (catalog == NULL) return 0;
    for (slot = 0; slot < POS_GROUPS_CAP; slot++) {
        uint32_t change = pos_entry(catalog, slot)->change;
        if (catalog->groups[slot].group == 0 || change <= after || (best != 0 && change > best)) continue;
        if (pos_category_pushable(catalog, slot)) best = change;
    }
    return best;
}

void pos_category_change_counts(const pos_slice_t *catalog, uint32_t *waiting, uint32_t *failed) {
    uint32_t slot, waiting_count = 0, failed_count = 0;
    for (slot = 0; catalog != NULL && slot < POS_GROUPS_CAP; slot++) {
        const pos_category_t *entry = pos_entry(catalog, slot);
        if (catalog->groups[slot].group == 0 || entry->change == 0) continue;
        if (entry->state == POS_STATE_WAITING) waiting_count++;
        if (entry->state == POS_STATE_FAILED) failed_count++;
    }
    if (waiting != NULL) *waiting = waiting_count;
    if (failed != NULL) *failed = failed_count;
}
