#include <string.h>

#include "systems/club/pos/catalog/src/catalog_internal.h"

static const char pos_reason_extras[] = "it now has POS settings a change from here would erase";
static const char pos_reason_cut[] = "its POS name is too long to send back; give a new name too";

static void refuse_group(const pos_reply_t *reply, uint8_t reason, uint32_t group, uint32_t pos_id) {
    pos_rejected_t rejected = pos_refusal(reply, reason);
    rejected.other = group;
    rejected.pos_id = pos_id;
    pos_refuse(reply, &rejected);
}

static uint8_t name_problem(const pos_group_t *put) {
    if (put->group == 0 || pos_group_is_local(put->group) || (put->flags & ~POS_FLAG_NAME_CUT) != 0) {
        return POS_REJECT_BAD_COMMAND;
    }
    if (!pos_all_zero(put->reserved, sizeof put->reserved)) return POS_REJECT_BAD_COMMAND;
    return pos_text_ok(put->name, POS_NAME_BYTES) ? POS_ACCEPTED : POS_REJECT_BAD_NAME;
}

static bool binds(const pos_category_t *entry, const pos_group_t *put) {
    if (!pos_entry_is(entry, POS_CATEGORY_FLAG_LOCAL) || entry->change == 0) return false;
    if (entry->kind != POS_CHANGE_ADD) return false;
    return pos_fold_equal(pos_text(entry->want_name, POS_NAME_BYTES), pos_text(put->name, POS_NAME_BYTES));
}

static uint32_t bind_slot(const pos_slice_t *catalog, const pos_group_t *put) {
    uint32_t slot, best = POS_MISSING;
    if ((put->flags & POS_FLAG_NAME_CUT) != 0 || pos_group_at(catalog, put->group) != POS_MISSING) return POS_MISSING;
    for (slot = 0; slot < POS_GROUPS_CAP; slot++) {
        const pos_category_t *entry = pos_entry(catalog, slot);
        if (catalog->groups[slot].group == 0 || !binds(entry, put)) continue;
        if (best == POS_MISSING || entry->key < pos_entry(catalog, best)->key) best = slot;
    }
    return best;
}

static void emit_bind(const pos_reply_t *reply, const pos_group_t *put, uint32_t slot) {
    const pos_category_t *entry = pos_entry(reply->catalog, slot);
    pos_category_applied_t applied;
    memset(&applied, 0, sizeof applied);
    applied.change = entry->change;
    applied.rev = entry->rev;
    applied.group = reply->catalog->groups[slot].group;
    applied.pos_group = put->group;
    applied.outcome = POS_APPLIED_STILL_WAITING;
    pos_emit(reply, POS_CATEGORY_APPLIED, &applied, sizeof applied);
    pos_emit(reply, POS_GROUP_SET, put, sizeof *put);
}

static void store_name(const pos_reply_t *reply, const pos_group_t *put, uint32_t pos_id) {
    const pos_slice_t *catalog = reply->catalog;
    uint32_t slot = pos_group_at(catalog, put->group), evict;
    if (slot != POS_MISSING && memcmp(&catalog->groups[slot], put, sizeof *put) == 0) return;
    if (slot == POS_MISSING && pos_group_at(catalog, 0) == POS_MISSING) {
        evict = pos_evictable_group(catalog);
        if (evict == POS_MISSING) {
            refuse_group(reply, POS_REJECT_GROUPS_FULL, put->group, pos_id);
            return;
        }
        pos_emit_group_dropped(reply, catalog->groups[evict].group);
    }
    pos_emit(reply, POS_GROUP_SET, put, sizeof *put);
}

static void react_group_name(const pos_reply_t *reply, uint16_t type, bool from_list) {
    pos_group_t put;
    uint32_t slot, pos_id;
    uint8_t problem;
    if (!ev_get(reply->command, pos_type(type), &put, sizeof put)) return;
    pos_id = from_list ? put.group : 0;
    problem = name_problem(&put);
    if (problem != POS_ACCEPTED) {
        refuse_group(reply, problem, put.group, pos_id);
        return;
    }
    slot = bind_slot(reply->catalog, &put);
    if (slot != POS_MISSING) {
        emit_bind(reply, &put, slot);
        return;
    }
    slot = pos_group_at(reply->catalog, put.group);
    if (!from_list && slot != POS_MISSING && pos_entry_is(pos_entry(reply->catalog, slot), POS_CATEGORY_FLAG_LISTED)) {
        return;
    }
    store_name(reply, &put, pos_id);
}

void pos_react_put_group(const pos_reply_t *reply) {
    react_group_name(reply, POS_PUT_GROUP, false);
}

void pos_react_put_category_name(const pos_reply_t *reply) {
    react_group_name(reply, POS_PUT_CATEGORY_NAME, true);
}

static bool put_category_bad(const pos_put_category_t *put) {
    if (put->group == 0 || pos_group_is_local(put->group) || pos_group_is_local(put->prev_group)) return true;
    if (pos_group_is_local(put->stand) || (put->flags & ~POS_PUT_CATEGORY_FLAGS) != 0) return true;
    if (!pos_all_zero(put->reserved, sizeof put->reserved)) return true;
    if (!pos_text_ok(put->stand_name, POS_STAND_BYTES)) return true;
    return put->stand == 0 && put->stand_name[0] != 0;
}

static bool gone_candidate(const pos_slice_t *catalog, uint32_t slot, uint32_t above, uint32_t through) {
    uint32_t group = catalog->groups[slot].group;
    unsigned flags = pos_entry(catalog, slot)->flags;
    if (group == 0 || pos_group_is_local(group)) return false;
    if ((flags & (POS_CATEGORY_FLAG_LOCAL | POS_CATEGORY_FLAG_GONE)) != 0) return false;
    return group > above && group <= through;
}

static uint32_t next_gone(const pos_slice_t *catalog, uint32_t above, uint32_t through) {
    uint32_t slot, best = POS_MISSING;
    for (slot = 0; slot < POS_GROUPS_CAP; slot++) {
        if (!gone_candidate(catalog, slot, above, through)) continue;
        if (best == POS_MISSING || catalog->groups[slot].group < catalog->groups[best].group) best = slot;
    }
    return best;
}

static void emit_gone(const pos_reply_t *reply, uint32_t above, uint32_t through, unsigned most) {
    unsigned count;
    for (count = 0; count < most; count++) {
        uint32_t slot = next_gone(reply->catalog, above, through);
        pos_group_id_t gone;
        if (slot == POS_MISSING) return;
        memset(&gone, 0, sizeof gone);
        gone.group = reply->catalog->groups[slot].group;
        pos_emit(reply, POS_CATEGORY_GONE, &gone, sizeof gone);
        above = gone.group;
    }
}

static bool listing_differs(const pos_category_t *entry, const pos_put_category_t *put) {
    unsigned state = entry->flags & (POS_CATEGORY_FLAG_LISTED | POS_CATEGORY_FLAG_GONE);
    if (state != POS_CATEGORY_FLAG_LISTED || entry->order != put->order || entry->stand != put->stand) return true;
    if ((entry->flags & POS_PUT_CATEGORY_FLAGS) != put->flags) return true;
    return memcmp(entry->stand_name, put->stand_name, POS_STAND_BYTES) != 0;
}

static void emit_category_set(const pos_reply_t *reply, const pos_put_category_t *put) {
    pos_category_set_t set;
    memset(&set, 0, sizeof set);
    set.group = put->group;
    set.order = put->order;
    set.stand = put->stand;
    set.flags = put->flags;
    memcpy(set.stand_name, put->stand_name, sizeof set.stand_name);
    pos_emit(reply, POS_CATEGORY_SET, &set, sizeof set);
}

static const char *blocked_reason(const pos_slice_t *catalog, uint32_t slot, const pos_put_category_t *put) {
    const pos_category_t *entry = pos_entry(catalog, slot);
    if (entry->change == 0 || entry->state != POS_STATE_WAITING || entry->kind != POS_CHANGE_UPDATE) return NULL;
    if ((put->flags & POS_CATEGORY_FLAG_EXTRAS) != 0) return pos_reason_extras;
    if ((catalog->groups[slot].flags & POS_FLAG_NAME_CUT) == 0) return NULL;
    return (entry->mask & POS_CATEGORY_FIELD_NAME) == 0 ? pos_reason_cut : NULL;
}

void pos_react_put_category(const pos_reply_t *reply) {
    pos_put_category_t put;
    const char *blocked;
    uint32_t slot;
    if (!ev_get(reply->command, pos_type(POS_PUT_CATEGORY), &put, sizeof put)) return;
    if (put_category_bad(&put)) {
        refuse_group(reply, POS_REJECT_BAD_COMMAND, put.group, put.group);
        return;
    }
    if (put.prev_group < put.group) emit_gone(reply, put.prev_group, put.group - 1u, POS_CATEGORY_GONE_PER_PUT);
    slot = pos_group_at(reply->catalog, put.group);
    if (slot == POS_MISSING) {
        refuse_group(reply, POS_REJECT_UNKNOWN_GROUP, put.group, put.group);
        return;
    }
    if (listing_differs(pos_entry(reply->catalog, slot), &put)) emit_category_set(reply, &put);
    blocked = blocked_reason(reply->catalog, slot, &put);
    if (blocked == NULL) return;
    pos_emit_category_failed(reply, pos_entry(reply->catalog, slot)->change, pos_entry(reply->catalog, slot)->rev,
                             blocked);
}

void pos_react_categories_complete(const pos_reply_t *reply) {
    pos_categories_complete_t done;
    if (!ev_get(reply->command, pos_type(POS_CATEGORIES_COMPLETE), &done, sizeof done)) return;
    if (done.count == 0) return;
    emit_gone(reply, done.last_group, UINT32_MAX, POS_CATEGORY_GONE_PER_PULL);
}
