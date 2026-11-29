#include <string.h>

#include "systems/club/pos/catalog/src/catalog_internal.h"

static bool put_item_bad(const pos_put_item_t *put) {
    uint32_t index;
    if (put->pos_id == 0 || put->n_groups > POS_ITEM_GROUPS || put->status > POS_STATUS_DELETED || put->forbid > 1) {
        return true;
    }
    if ((put->flags & ~POS_PUT_ITEM_FLAGS) != 0 || put->reserved != 0) return true;
    for (index = 0; index < POS_ITEM_GROUPS; index++) {
        if ((put->groups[index] == 0) == (index < put->n_groups)) return true;
    }
    return !pos_text_ok(put->inv, POS_INV_BYTES);
}

static bool gone_candidate(const pos_item_t *item, uint32_t above, uint32_t through) {
    unsigned state = item->flags & (POS_FLAG_PULLED | POS_FLAG_GONE | POS_FLAG_LOCAL);
    return item->key != 0 && state == POS_FLAG_PULLED && item->pos_id > above && item->pos_id <= through;
}

static uint32_t next_gone(const pos_slice_t *catalog, uint32_t above, uint32_t through) {
    uint32_t slot, best = POS_MISSING;
    for (slot = 0; slot < POS_ITEMS_CAP; slot++) {
        const pos_item_t *item = &catalog->items[slot];
        if (!gone_candidate(item, above, through)) continue;
        if (best == POS_MISSING || item->pos_id < catalog->items[best].pos_id) best = slot;
    }
    return best;
}

static void emit_gone(const pos_reply_t *reply, uint32_t above, uint32_t through, unsigned most) {
    unsigned count;
    for (count = 0; count < most; count++) {
        uint32_t slot = next_gone(reply->catalog, above, through);
        pos_key_t gone;
        if (slot == POS_MISSING) return;
        memset(&gone, 0, sizeof gone);
        gone.key = reply->catalog->items[slot].key;
        pos_emit(reply, POS_ITEM_GONE, &gone, sizeof gone);
        above = reply->catalog->items[slot].pos_id;
    }
}

static pos_item_set_t item_set_of(const pos_put_item_t *put, uint32_t key, bool outside) {
    pos_item_set_t set;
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
    return set;
}

static void emit_item_set(const pos_reply_t *reply, const pos_put_item_t *put, uint32_t key, bool outside) {
    pos_item_set_t set = item_set_of(put, key, outside);
    pos_emit(reply, POS_ITEM_SET, &set, sizeof set);
}

static unsigned differences(const pos_item_t *item, const pos_put_item_t *put) {
    unsigned differ = 0;
    bool same_groups = item->n_groups == put->n_groups && memcmp(item->groups, put->groups, sizeof item->groups) == 0;
    bool same_inv = memcmp(item->inv, put->inv, POS_INV_BYTES) == 0;
    if (item->price_cents != put->price_cents) differ |= POS_FIELD_PRICE;
    if (!same_groups || (item->flags & POS_FLAG_GROUPS_CUT) != (put->flags & POS_FLAG_GROUPS_CUT)) {
        differ |= POS_FIELD_GROUP;
    }
    if (item->forbid != put->forbid) differ |= POS_FIELD_SALES;
    if (item->tax_group != put->tax_group || item->unit != put->unit || item->status != put->status) {
        differ |= POS_FIELD_UNCOVERED;
    }
    if (!same_inv || (item->flags & POS_FLAG_INV_CUT) != (put->flags & POS_FLAG_INV_CUT)) differ |= POS_FIELD_UNCOVERED;
    return differ;
}

static bool uncovered(const pos_slice_t *catalog, uint32_t key, unsigned differ) {
    uint32_t slot = pos_change_at_key(catalog, key);
    unsigned covered = 0;
    if (slot != POS_MISSING && catalog->changes[slot].state == POS_STATE_WAITING) covered = catalog->changes[slot].mask;
    return (differ & ~covered) != 0;
}

static void put_known(const pos_reply_t *reply, const pos_put_item_t *put, uint32_t slot) {
    const pos_item_t *item = &reply->catalog->items[slot];
    unsigned differ = differences(item, put);
    bool local = (item->flags & POS_FLAG_LOCAL) != 0;
    bool pulled = (item->flags & POS_FLAG_PULLED) != 0;
    bool gone = (item->flags & POS_FLAG_GONE) != 0;
    if (!local && pulled && !gone && differ == 0) return;
    emit_item_set(reply, put, item->key, !local && pulled && uncovered(reply->catalog, item->key, differ));
}

static uint32_t bind_target(const pos_slice_t *catalog, const pos_put_item_t *put) {
    uint32_t slot;
    if ((put->flags & POS_FLAG_INV_CUT) != 0) return POS_MISSING;
    for (slot = 0; slot < POS_ITEMS_CAP; slot++) {
        const pos_item_t *item = &catalog->items[slot];
        bool local = item->key != 0 && (item->flags & POS_FLAG_LOCAL) != 0 && item->pos_id == 0;
        if (local && pos_inv_equal(item->inv, put->inv)) return slot;
    }
    return POS_MISSING;
}

static void put_bind(const pos_reply_t *reply, const pos_put_item_t *put, uint32_t slot) {
    uint32_t key = reply->catalog->items[slot].key;
    uint32_t at = pos_change_at_key(reply->catalog, key);
    pos_change_applied_t applied;
    emit_item_set(reply, put, key, false);
    if (at == POS_MISSING) return;
    memset(&applied, 0, sizeof applied);
    applied.change = reply->catalog->changes[at].change;
    applied.rev = reply->catalog->changes[at].rev;
    applied.key = key;
    applied.pos_id = put->pos_id;
    applied.outcome = POS_APPLIED_STILL_WAITING;
    pos_emit(reply, POS_CHANGE_APPLIED, &applied, sizeof applied);
}

static void refuse_put(const pos_reply_t *reply, uint32_t pos_id, uint32_t slot, uint8_t reason) {
    pos_rejected_t rejected = pos_refusal(reply, reason);
    rejected.key = slot == POS_MISSING ? 0 : reply->catalog->items[slot].key;
    rejected.pos_id = pos_id;
    pos_refuse(reply, &rejected);
}

static void put_new(const pos_reply_t *reply, const pos_put_item_t *put) {
    uint32_t key = pos_first_key(reply->catalog), evict;
    if (key == UINT32_MAX || !pos_item_room(reply->catalog, &evict)) {
        refuse_put(reply, put->pos_id, POS_MISSING, POS_REJECT_ITEMS_FULL);
        return;
    }
    if (evict != POS_MISSING) pos_emit_dropped(reply, reply->catalog->items[evict].key);
    emit_item_set(reply, put, key, false);
}

void pos_react_put_item(const pos_reply_t *reply) {
    pos_put_item_t put;
    uint32_t slot;
    if (!ev_get(reply->command, pos_type(POS_PUT_ITEM), &put, sizeof put)) return;
    slot = pos_item_at_pos_id(reply->catalog, put.pos_id);
    if (put_item_bad(&put)) {
        refuse_put(reply, put.pos_id, slot, POS_REJECT_BAD_COMMAND);
        return;
    }
    if (put.prev_pos_id < put.pos_id) emit_gone(reply, put.prev_pos_id, put.pos_id - 1u, POS_GONE_PER_PUT);
    if (slot != POS_MISSING) {
        put_known(reply, &put, slot);
        return;
    }
    slot = bind_target(reply->catalog, &put);
    if (slot != POS_MISSING) {
        put_bind(reply, &put, slot);
        return;
    }
    put_new(reply, &put);
}

static uint8_t name_problem(const pos_put_name_t *put, uint32_t slot) {
    if (put->pos_id == 0 || (put->flags & ~POS_FLAG_NAME_CUT) != 0 || !pos_all_zero(put->reserved, 3)) {
        return POS_REJECT_BAD_COMMAND;
    }
    if (!pos_text_ok(put->name, POS_NAME_BYTES)) return POS_REJECT_BAD_NAME;
    return slot == POS_MISSING ? POS_REJECT_UNKNOWN_ITEM : POS_ACCEPTED;
}

void pos_react_put_name(const pos_reply_t *reply) {
    pos_put_name_t put;
    pos_item_named_t named;
    const pos_item_t *item;
    uint32_t slot;
    uint8_t problem;
    bool outside;
    if (!ev_get(reply->command, pos_type(POS_PUT_ITEM_NAME), &put, sizeof put)) return;
    slot = pos_item_at_pos_id(reply->catalog, put.pos_id);
    problem = name_problem(&put, slot);
    if (problem != POS_ACCEPTED) {
        refuse_put(reply, put.pos_id, slot, problem);
        return;
    }
    item = &reply->catalog->items[slot];
    if (memcmp(item->name, put.name, POS_NAME_BYTES) == 0 && (item->flags & POS_FLAG_NAME_CUT) == put.flags) return;
    outside = item->name[0] != 0 && (item->flags & POS_FLAG_LOCAL) == 0 &&
              !pos_waiting_covers(reply->catalog, item->key, POS_FIELD_NAME);
    memset(&named, 0, sizeof named);
    named.key = item->key;
    named.flags = (uint8_t)(put.flags | (outside ? POS_FLAG_OUTSIDE : 0));
    memcpy(named.name, put.name, sizeof named.name);
    pos_emit(reply, POS_ITEM_NAMED, &named, sizeof named);
}

static uint8_t group_problem(const pos_slice_t *catalog, const pos_group_t *put, uint32_t *evict) {
    uint32_t slot;
    *evict = POS_MISSING;
    if (put->group == 0 || (put->flags & ~POS_FLAG_NAME_CUT) != 0 || !pos_all_zero(put->reserved, 3)) {
        return POS_REJECT_BAD_COMMAND;
    }
    if (!pos_text_ok(put->name, POS_NAME_BYTES)) return POS_REJECT_BAD_NAME;
    slot = pos_group_at(catalog, put->group);
    if (slot != POS_MISSING || pos_group_at(catalog, 0) != POS_MISSING) return POS_ACCEPTED;
    *evict = pos_evictable_group(catalog);
    return *evict == POS_MISSING ? POS_REJECT_GROUPS_FULL : POS_ACCEPTED;
}

void pos_react_put_group(const pos_reply_t *reply) {
    pos_group_t put;
    pos_group_id_t dropped;
    uint32_t slot, evict;
    uint8_t problem;
    if (!ev_get(reply->command, pos_type(POS_PUT_GROUP), &put, sizeof put)) return;
    problem = group_problem(reply->catalog, &put, &evict);
    if (problem != POS_ACCEPTED) {
        pos_rejected_t rejected = pos_refusal(reply, problem);
        rejected.other = put.group;
        pos_refuse(reply, &rejected);
        return;
    }
    slot = pos_group_at(reply->catalog, put.group);
    if (slot != POS_MISSING && memcmp(&reply->catalog->groups[slot], &put, sizeof put) == 0) return;
    if (evict != POS_MISSING) {
        memset(&dropped, 0, sizeof dropped);
        dropped.group = reply->catalog->groups[evict].group;
        pos_emit(reply, POS_GROUP_DROPPED, &dropped, sizeof dropped);
    }
    pos_emit(reply, POS_GROUP_SET, &put, sizeof put);
}

void pos_react_pull_complete(const pos_reply_t *reply) {
    pos_pull_complete_t done;
    if (!ev_get(reply->command, pos_type(POS_PULL_COMPLETE), &done, sizeof done)) return;
    if (done.count == 0) return;
    emit_gone(reply, done.last_pos_id, UINT32_MAX, POS_GONE_PER_PULL);
}
