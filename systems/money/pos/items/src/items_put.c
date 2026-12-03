#include <string.h>

#include "systems/money/pos/items/src/items_glue.h"

static bool groups_bad(const pos_put_item *put) {
    for (uint32_t index = 0; index < POS_ITEM_GROUPS; index++) {
        if ((put->groups[index] == 0) == (index < put->n_groups)) return true;
        if (items_group_is_local(put->groups[index])) return true;
    }
    return false;
}

static bool put_item_bad(const pos_put_item *put) {
    if (put->pos_id == 0 || put->n_groups > POS_ITEM_GROUPS || put->status > POS_STATUS_DELETED || put->forbid > 1) {
        return true;
    }
    if ((put->flags & ~ITEMS_PUT_FLAGS) != 0 || put->reserved != 0 || groups_bad(put)) return true;
    return !items_text_ok(put->inv, POS_INV_BYTES);
}

static void emit_item_set(const items_reply *reply, const pos_put_item *put, uint32_t key, bool outside) {
    pos_item_set set;
    memset(&set, 0, sizeof set);
    set.key = key;
    set.pos_id = put->pos_id;
    set.price_cents = put->price_cents;
    set.tax_group = put->tax_group;
    set.unit = put->unit;
    memcpy(set.groups, put->groups, sizeof set.groups);
    set.n_groups = put->n_groups;
    set.status = put->status;
    set.forbid = put->forbid;
    set.flags = (uint8_t)(put->flags | (outside ? POS_FLAG_OUTSIDE : 0));
    memcpy(set.inv, put->inv, sizeof set.inv);
    (void)items_emit_item_set(reply->out, &set);
}

static bool same_groups(const items_item *item, const pos_put_item *put) {
    bool same = item->n_groups == put->n_groups && memcmp(item->groups, put->groups, sizeof item->groups) == 0;
    return same && (item->flags & POS_FLAG_GROUPS_CUT) == (put->flags & POS_FLAG_GROUPS_CUT);
}

static bool same_uncovered(const items_item *item, const pos_put_item *put) {
    bool same_inv = memcmp(item->inv, put->inv, POS_INV_BYTES) == 0;
    same_inv = same_inv && (item->flags & POS_FLAG_INV_CUT) == (put->flags & POS_FLAG_INV_CUT);
    return same_inv && item->tax_group == put->tax_group && item->unit == put->unit && item->status == put->status;
}

static unsigned differences(const items_item *item, const pos_put_item *put) {
    unsigned differ = 0;
    if (item->price_cents != put->price_cents) differ |= POS_FIELD_PRICE;
    if (!same_groups(item, put)) differ |= POS_FIELD_GROUP;
    if (item->forbid != put->forbid) differ |= POS_FIELD_SALES;
    if (!same_uncovered(item, put)) differ |= ITEMS_FIELD_UNCOVERED;
    return differ;
}

static bool uncovered(const items_menu *menu, uint32_t key, unsigned differ) {
    uint32_t slot = items_change_at_key(menu, key);
    unsigned covered = 0;
    if (slot != ITEMS_MISSING && menu->changes[slot].state == POS_STATE_WAITING) covered = menu->changes[slot].mask;
    return (differ & ~covered) != 0;
}

static void put_known(const items_reply *reply, const pos_put_item *put, uint32_t slot) {
    const items_item *item = &reply->menu->items[slot];
    unsigned differ = differences(item, put);
    bool local = (item->flags & POS_FLAG_LOCAL) != 0;
    bool pulled = (item->flags & POS_FLAG_PULLED) != 0;
    bool gone = (item->flags & POS_FLAG_GONE) != 0;
    if (!local && pulled && !gone && differ == 0) return;
    emit_item_set(reply, put, item->key, !local && pulled && uncovered(reply->menu, item->key, differ));
}

static uint32_t bind_target(const items_menu *menu, const pos_put_item *put) {
    if ((put->flags & POS_FLAG_INV_CUT) != 0) return ITEMS_MISSING;
    for (uint32_t slot = 0; slot < POS_ITEMS_CAP; slot++) {
        const items_item *item = &menu->items[slot];
        bool local = item->key != 0 && (item->flags & POS_FLAG_LOCAL) != 0 && item->pos_id == 0;
        if (local && items_inv_equal(item->inv, put->inv)) return slot;
    }
    return ITEMS_MISSING;
}

static void put_bind(const items_reply *reply, const pos_put_item *put, uint32_t slot) {
    uint32_t key = reply->menu->items[slot].key;
    uint32_t position = items_change_at_key(reply->menu, key);
    emit_item_set(reply, put, key, false);
    if (position == ITEMS_MISSING) return;
    pos_change_applied applied;
    memset(&applied, 0, sizeof applied);
    applied.change = reply->menu->changes[position].change;
    applied.rev = reply->menu->changes[position].rev;
    applied.key = key;
    applied.pos_id = put->pos_id;
    applied.outcome = POS_APPLIED_STILL_WAITING;
    (void)items_emit_change_applied(reply->out, &applied);
}

static void refuse_put(const items_reply *reply, uint32_t pos_id, uint32_t slot, uint8_t reason) {
    pos_rejected rejected = items_refusal(reply, reason);
    rejected.key = slot == ITEMS_MISSING ? 0 : reply->menu->items[slot].key;
    rejected.pos_id = pos_id;
    items_refuse(reply, &rejected);
}

static void put_new(const items_reply *reply, const pos_put_item *put) {
    uint32_t key = items_first_key(reply->menu), evict;
    if (key == UINT32_MAX || !items_item_room(reply->menu, &evict)) {
        refuse_put(reply, put->pos_id, ITEMS_MISSING, POS_REJECT_ITEMS_FULL);
        return;
    }
    if (evict != ITEMS_MISSING) {
        pos_key dropped = {.key = reply->menu->items[evict].key};
        (void)items_emit_item_dropped(reply->out, &dropped);
    }
    emit_item_set(reply, put, key, false);
}

void items_put_item(const items_reply *reply, const pos_put_item *put) {
    uint32_t slot = items_item_at_pos_id(reply->menu, put->pos_id);
    if (put_item_bad(put)) {
        refuse_put(reply, put->pos_id, slot, POS_REJECT_BAD_COMMAND);
        return;
    }
    if (put->prev_pos_id < put->pos_id) items_emit_gone_run(reply, put->prev_pos_id, put->pos_id - 1u, ITEMS_GONE_PER_PUT);
    if (slot != ITEMS_MISSING) {
        put_known(reply, put, slot);
        return;
    }
    slot = bind_target(reply->menu, put);
    if (slot != ITEMS_MISSING) {
        put_bind(reply, put, slot);
        return;
    }
    put_new(reply, put);
}

void items_put_name(const items_reply *reply, const pos_put_name *put) {
    uint32_t slot = items_item_at_pos_id(reply->menu, put->pos_id);
    uint8_t problem = ITEMS_ACCEPTED;
    if (put->pos_id == 0 || (put->flags & ~POS_FLAG_NAME_CUT) != 0 || !items_all_zero(put->reserved, 3)) {
        problem = POS_REJECT_BAD_COMMAND;
    } else if (!items_text_ok(put->name, POS_NAME_BYTES)) {
        problem = POS_REJECT_BAD_NAME;
    } else if (slot == ITEMS_MISSING) {
        problem = POS_REJECT_UNKNOWN_ITEM;
    }
    if (problem != ITEMS_ACCEPTED) {
        refuse_put(reply, put->pos_id, slot, problem);
        return;
    }
    items_name_known(reply, put, &reply->menu->items[slot]);
}
