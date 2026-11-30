#include <string.h>

#include "systems/club/pos/catalog/src/catalog_internal.h"

static void info_of(const pos_slice_t *catalog, const pos_change_t *change, pos_change_info_t *out) {
    uint32_t slot = pos_item_at(catalog, change->key);
    memset(out, 0, sizeof *out);
    out->change = change->change;
    out->rev = change->rev;
    out->key = change->key;
    out->price_cents = change->price_cents;
    out->group = change->group;
    out->tax_group = change->tax_group;
    out->unit = change->unit;
    out->kind = change->kind;
    out->state = change->state;
    out->mask = change->mask;
    out->forbid = change->forbid;
    out->name = (change->mask & POS_FIELD_NAME) != 0 ? pos_text(change->name, POS_NAME_BYTES) : pos_empty_text();
    out->reason = pos_text(change->reason, POS_REASON_BYTES);
    out->inv = pos_empty_text();
    if (slot == POS_MISSING) return;
    out->pos_id = catalog->items[slot].pos_id;
    out->inv = pos_text(catalog->items[slot].inv, POS_INV_BYTES);
}

bool pos_change_of(const pos_slice_t *catalog, uint32_t key, pos_change_info_t *out) {
    uint32_t slot;
    if (catalog == NULL || key == 0 || out == NULL) return false;
    slot = pos_change_at_key(catalog, key);
    if (slot == POS_MISSING) return false;
    info_of(catalog, &catalog->changes[slot], out);
    return true;
}

bool pos_change_get(const pos_slice_t *catalog, uint32_t change, pos_change_info_t *out) {
    uint32_t slot;
    if (catalog == NULL || change == 0 || out == NULL) return false;
    slot = pos_change_at(catalog, change);
    if (slot == POS_MISSING) return false;
    info_of(catalog, &catalog->changes[slot], out);
    return true;
}

static uint32_t next_above(const pos_slice_t *catalog, uint32_t after, bool waiting_only) {
    uint32_t slot, best = 0;
    for (slot = 0; slot < POS_CHANGES_CAP; slot++) {
        const pos_change_t *change = &catalog->changes[slot];
        if (change->change <= after || (best != 0 && change->change > best)) continue;
        if (!waiting_only) {
            best = change->change;
        } else if (change->state == POS_STATE_WAITING && !pos_group_is_local(change->group)) {
            best = change->change;
        }
    }
    return best;
}

uint32_t pos_next_waiting(const pos_slice_t *catalog, uint32_t after) {
    if (catalog == NULL) return 0;
    return next_above(catalog, after, true);
}

size_t pos_changes(const pos_slice_t *catalog, uint32_t *changes, size_t cap) {
    size_t count = 0;
    uint32_t after = 0;
    if (catalog == NULL || changes == NULL) return 0;
    while (count < cap) {
        after = next_above(catalog, after, false);
        if (after == 0) break;
        changes[count++] = after;
    }
    return count;
}

void pos_change_counts(const pos_slice_t *catalog, uint32_t *waiting, uint32_t *failed) {
    uint32_t slot, waiting_count = 0, failed_count = 0;
    for (slot = 0; catalog != NULL && slot < POS_CHANGES_CAP; slot++) {
        if (catalog->changes[slot].change == 0) continue;
        if (catalog->changes[slot].state == POS_STATE_WAITING) waiting_count++;
        if (catalog->changes[slot].state == POS_STATE_FAILED) failed_count++;
    }
    if (waiting != NULL) *waiting = waiting_count;
    if (failed != NULL) *failed = failed_count;
}
