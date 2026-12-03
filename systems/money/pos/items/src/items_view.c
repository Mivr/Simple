#include <string.h>

#include "systems/money/pos/items/src/items_part.h"

static void view_from_item(const items_item *item, items_view *result) {
    memset(result, 0, sizeof *result);
    result->key = item->key;
    result->pos_id = item->pos_id;
    result->price_cents = item->price_cents;
    result->tax_group = item->tax_group;
    result->unit = item->unit;
    memcpy(result->groups, item->groups, sizeof result->groups);
    result->n_groups = item->n_groups <= POS_ITEM_GROUPS ? item->n_groups : POS_ITEM_GROUPS;
    result->last = item->last;
    result->flags = item->flags;
    result->name = items_text(item->name, POS_NAME_BYTES);
    result->inv = items_text(item->inv, POS_INV_BYTES);
    result->reason = items_empty_text();
}

static void overlay_group(items_view *result, uint32_t group) {
    memset(result->groups, 0, sizeof result->groups);
    result->groups[0] = group;
    result->n_groups = 1;
    result->flags = (uint8_t)(result->flags & ~POS_FLAG_GROUPS_CUT);
}

static uint8_t overlay(const items_item *item, const items_change *change, items_view *result) {
    uint8_t forbid = item->forbid;
    if ((change->mask & POS_FIELD_NAME) != 0) {
        result->name = items_text(change->name, POS_NAME_BYTES);
        result->flags = (uint8_t)(result->flags & ~POS_FLAG_NAME_CUT);
    }
    if ((change->mask & POS_FIELD_PRICE) != 0) result->price_cents = change->price_cents;
    if ((change->mask & POS_FIELD_GROUP) != 0) overlay_group(result, change->group);
    if ((change->mask & POS_FIELD_SALES) != 0) forbid = change->forbid;
    if ((item->flags & POS_FLAG_LOCAL) != 0) {
        result->tax_group = change->tax_group;
        result->unit = change->unit;
    }
    return forbid;
}

static uint8_t sale_of(const items_item *item, uint8_t forbid) {
    if (item->status == POS_STATUS_DELETED) return ITEMS_SALE_DELETED;
    if ((item->flags & POS_FLAG_GONE) != 0) return ITEMS_SALE_GONE;
    return forbid != 0 ? ITEMS_SALE_RETIRED : ITEMS_SALE_ON;
}

static void sync_of(const items_change *change, items_view *result) {
    if (change == NULL) {
        bool listed = result->sale == ITEMS_SALE_ON || result->sale == ITEMS_SALE_RETIRED;
        result->sync = listed ? ITEMS_SYNC_ON_POS : ITEMS_SYNC_NONE;
        return;
    }
    result->change = change->change;
    result->sync = change->state == POS_STATE_FAILED ? ITEMS_SYNC_FAILED : ITEMS_SYNC_WAITING;
    if (result->sync == ITEMS_SYNC_FAILED) result->reason = items_text(change->reason, POS_REASON_BYTES);
}

void items_view_at(const items_menu *menu, uint32_t slot, items_view *result) {
    const items_item *item = &menu->items[slot];
    uint32_t position = items_change_at_key(menu, item->key);
    const items_change *change = position == ITEMS_MISSING ? NULL : &menu->changes[position];
    uint8_t forbid = item->forbid;
    view_from_item(item, result);
    if (change != NULL && (change->state == POS_STATE_WAITING || (item->flags & POS_FLAG_LOCAL) != 0)) {
        forbid = overlay(item, change, result);
    }
    result->sale = sale_of(item, forbid);
    sync_of(change, result);
}

bool items_view_has_group(const items_view *shown, uint32_t group) {
    for (uint32_t index = 0; index < shown->n_groups && index < POS_ITEM_GROUPS; index++) {
        if (shown->groups[index] == group) return true;
    }
    return false;
}
