#include <string.h>

#include "systems/money/pos/items/src/items_part.h"

static void view_from_item(const items_item *item, items_view *out) {
    memset(out, 0, sizeof *out);
    out->key = item->key;
    out->pos_id = item->pos_id;
    out->price_cents = item->price_cents;
    out->tax_group = item->tax_group;
    out->unit = item->unit;
    memcpy(out->groups, item->groups, sizeof out->groups);
    out->n_groups = item->n_groups <= POS_ITEM_GROUPS ? item->n_groups : POS_ITEM_GROUPS;
    out->last = item->last;
    out->flags = item->flags;
    out->name = items_text(item->name, POS_NAME_BYTES);
    out->inv = items_text(item->inv, POS_INV_BYTES);
    out->reason = items_empty_text();
}

static void overlay_group(items_view *out, uint32_t group) {
    memset(out->groups, 0, sizeof out->groups);
    out->groups[0] = group;
    out->n_groups = 1;
    out->flags = (uint8_t)(out->flags & ~POS_FLAG_GROUPS_CUT);
}

static uint8_t overlay(const items_item *item, const items_change *change, items_view *out) {
    uint8_t forbid = item->forbid;
    if ((change->mask & POS_FIELD_NAME) != 0) {
        out->name = items_text(change->name, POS_NAME_BYTES);
        out->flags = (uint8_t)(out->flags & ~POS_FLAG_NAME_CUT);
    }
    if ((change->mask & POS_FIELD_PRICE) != 0) out->price_cents = change->price_cents;
    if ((change->mask & POS_FIELD_GROUP) != 0) overlay_group(out, change->group);
    if ((change->mask & POS_FIELD_SALES) != 0) forbid = change->forbid;
    if ((item->flags & POS_FLAG_LOCAL) != 0) {
        out->tax_group = change->tax_group;
        out->unit = change->unit;
    }
    return forbid;
}

static uint8_t sale_of(const items_item *item, uint8_t forbid) {
    if (item->status == POS_STATUS_DELETED) return ITEMS_SALE_DELETED;
    if ((item->flags & POS_FLAG_GONE) != 0) return ITEMS_SALE_GONE;
    return forbid != 0 ? ITEMS_SALE_RETIRED : ITEMS_SALE_ON;
}

static void sync_of(const items_change *change, items_view *out) {
    if (change == NULL) {
        bool listed = out->sale == ITEMS_SALE_ON || out->sale == ITEMS_SALE_RETIRED;
        out->sync = listed ? ITEMS_SYNC_ON_POS : ITEMS_SYNC_NONE;
        return;
    }
    out->change = change->change;
    out->sync = change->state == POS_STATE_FAILED ? ITEMS_SYNC_FAILED : ITEMS_SYNC_WAITING;
    if (out->sync == ITEMS_SYNC_FAILED) out->reason = items_text(change->reason, POS_REASON_BYTES);
}

void items_view_at(const items_menu *menu, uint32_t slot, items_view *out) {
    const items_item *item = &menu->items[slot];
    uint32_t position = items_change_at_key(menu, item->key);
    const items_change *change = position == ITEMS_MISSING ? NULL : &menu->changes[position];
    uint8_t forbid = item->forbid;
    view_from_item(item, out);
    if (change != NULL && (change->state == POS_STATE_WAITING || (item->flags & POS_FLAG_LOCAL) != 0)) {
        forbid = overlay(item, change, out);
    }
    out->sale = sale_of(item, forbid);
    sync_of(change, out);
}

bool items_view_has_group(const items_view *view, uint32_t group) {
    for (uint32_t index = 0; index < view->n_groups && index < POS_ITEM_GROUPS; index++) {
        if (view->groups[index] == group) return true;
    }
    return false;
}
