#include <string.h>

#include "systems/club/pos/catalog/src/catalog_internal.h"

static void view_from_item(const pos_item_t *item, pos_view_t *out) {
    memset(out, 0, sizeof *out);
    out->key = item->key;
    out->pos_id = item->pos_id;
    out->price_cents = item->price_cents;
    out->tax_group = item->tax_group;
    out->unit = item->unit;
    memcpy(out->groups, item->groups, sizeof out->groups);
    out->n_groups = item->n_groups;
    out->last = item->last;
    out->flags = item->flags;
    out->name = pos_text(item->name, POS_NAME_BYTES);
    out->inv = pos_text(item->inv, POS_INV_BYTES);
    out->reason = pos_empty_text();
}

static uint8_t overlay(const pos_item_t *item, const pos_change_t *change, pos_view_t *out) {
    uint8_t forbid = item->forbid;
    if ((change->mask & POS_FIELD_NAME) != 0) {
        out->name = pos_text(change->name, POS_NAME_BYTES);
        out->flags = (uint8_t)(out->flags & ~POS_FLAG_NAME_CUT);
    }
    if ((change->mask & POS_FIELD_PRICE) != 0) out->price_cents = change->price_cents;
    if ((change->mask & POS_FIELD_GROUP) != 0) {
        memset(out->groups, 0, sizeof out->groups);
        out->groups[0] = change->group;
        out->n_groups = 1;
        out->flags = (uint8_t)(out->flags & ~POS_FLAG_GROUPS_CUT);
    }
    if ((change->mask & POS_FIELD_SALES) != 0) forbid = change->forbid;
    if ((item->flags & POS_FLAG_LOCAL) != 0) {
        out->tax_group = change->tax_group;
        out->unit = change->unit;
    }
    return forbid;
}

static uint8_t sale_of(const pos_item_t *item, uint8_t forbid) {
    if (item->status == POS_STATUS_DELETED) return POS_SALE_DELETED;
    if ((item->flags & POS_FLAG_GONE) != 0) return POS_SALE_GONE;
    return forbid != 0 ? POS_SALE_RETIRED : POS_SALE_ON;
}

static void sync_of(const pos_change_t *change, pos_view_t *out) {
    if (change == NULL) {
        bool listed = out->sale == POS_SALE_ON || out->sale == POS_SALE_RETIRED;
        out->sync = listed ? POS_SYNC_ON_POS : POS_SYNC_NONE;
        return;
    }
    out->change = change->change;
    if (change->state == POS_STATE_FAILED) {
        out->sync = POS_SYNC_FAILED;
        out->reason = pos_text(change->reason, POS_REASON_BYTES);
    } else {
        out->sync = POS_SYNC_WAITING;
    }
}

void pos_view_of(const pos_item_t *item, const pos_change_t *change, pos_view_t *out) {
    uint8_t forbid = item->forbid;
    view_from_item(item, out);
    if (change != NULL && (change->state == POS_STATE_WAITING || (item->flags & POS_FLAG_LOCAL) != 0)) {
        forbid = overlay(item, change, out);
    }
    out->sale = sale_of(item, forbid);
    sync_of(change, out);
}

void pos_view_at(const pos_slice_t *catalog, uint32_t slot, pos_view_t *out) {
    const pos_item_t *item = &catalog->items[slot];
    uint32_t at = pos_change_at_key(catalog, item->key);
    pos_view_of(item, at == POS_MISSING ? NULL : &catalog->changes[at], out);
}

bool pos_view_has_group(const pos_view_t *view, uint32_t group) {
    uint32_t index;
    for (index = 0; index < view->n_groups && index < POS_ITEM_GROUPS; index++) {
        if (view->groups[index] == group) return true;
    }
    return false;
}

static bool groups_meet(const pos_view_t *left, const pos_view_t *right) {
    uint32_t index;
    for (index = 0; index < left->n_groups && index < POS_ITEM_GROUPS; index++) {
        if (pos_view_has_group(right, left->groups[index])) return true;
    }
    return false;
}

uint32_t pos_clash(const pos_slice_t *catalog, const pos_view_t *wanted) {
    uint32_t slot, best = 0;
    pos_view_t view;
    for (slot = 0; slot < POS_ITEMS_CAP; slot++) {
        uint32_t key = catalog->items[slot].key;
        if (key == 0 || key == wanted->key || (best != 0 && key > best)) continue;
        pos_view_at(catalog, slot, &view);
        if (view.sale != POS_SALE_ON || !groups_meet(&view, wanted)) continue;
        if (pos_fold_equal(view.name, wanted->name)) best = key;
    }
    return best;
}
