#include <string.h>

#include "systems/money/pos/changes/src/changes_part.h"

static const char changes_reason_extras[] = "it now has POS settings a change from here would erase";
static const char changes_reason_cut[] = "its POS name is too long to send back; give a new name too";

static void refuse_group(const changes_reply *reply, uint8_t reason, uint32_t group) {
    pos_rejected rejected = changes_refusal(reply, reason);
    rejected.other = group;
    rejected.pos_id = group;
    changes_refuse(reply, &rejected);
}

static bool put_bad(const pos_put_category *put) {
    if (put->group == 0 || items_group_is_local(put->group) || items_group_is_local(put->prev_group)) return true;
    if (items_group_is_local(put->stand) || (put->flags & ~CHANGES_PUT_CATEGORY_FLAGS) != 0) return true;
    if (!changes_all_zero(put->reserved, sizeof put->reserved)) return true;
    if (!items_text_ok(put->stand_name, POS_STAND_BYTES)) return true;
    return put->stand == 0 && put->stand_name[0] != 0;
}

static bool gone_candidate(const items_menu *menu, uint32_t slot, uint32_t above, uint32_t through) {
    uint32_t group = menu->groups[slot].group;
    unsigned flags = menu->categories.entries[slot].flags;
    if (group == 0 || items_group_is_local(group)) return false;
    if ((flags & (POS_CATEGORY_FLAG_LOCAL | POS_CATEGORY_FLAG_GONE)) != 0) return false;
    return group > above && group <= through;
}

static uint32_t next_gone(const items_menu *menu, uint32_t above, uint32_t through) {
    uint32_t best = CHANGES_MISSING;
    for (uint32_t slot = 0; slot < POS_GROUPS_CAP; slot++) {
        if (!gone_candidate(menu, slot, above, through)) continue;
        if (best == CHANGES_MISSING || menu->groups[slot].group < menu->groups[best].group) best = slot;
    }
    return best;
}

static void emit_gone(const changes_reply *reply, uint32_t above, uint32_t through, unsigned most) {
    for (unsigned count = 0; count < most; count++) {
        uint32_t slot = next_gone(reply->menu, above, through);
        if (slot == CHANGES_MISSING) return;
        above = reply->menu->groups[slot].group;
        changes_put_category_gone(reply, above);
    }
}

static bool listing_differs(const items_category_entry *entry, const pos_put_category *put) {
    unsigned state = entry->flags & (POS_CATEGORY_FLAG_LISTED | POS_CATEGORY_FLAG_GONE);
    if (state != POS_CATEGORY_FLAG_LISTED || entry->order != put->order || entry->stand != put->stand) return true;
    if ((entry->flags & CHANGES_PUT_CATEGORY_FLAGS) != put->flags) return true;
    return memcmp(entry->stand_name, put->stand_name, POS_STAND_BYTES) != 0;
}

static void emit_listing(const changes_reply *reply, const pos_put_category *put) {
    pos_category_set set = {.group = put->group, .order = put->order, .stand = put->stand, .flags = put->flags};
    memcpy(set.stand_name, put->stand_name, sizeof set.stand_name);
    changes_put_category_set(reply, &set);
}

static const char *blocked_reason(const items_menu *menu, uint32_t slot, const pos_put_category *put) {
    const items_category_entry *entry = &menu->categories.entries[slot];
    if (entry->change == 0 || entry->state != POS_STATE_WAITING || entry->kind != POS_CHANGE_UPDATE) return NULL;
    if ((put->flags & POS_CATEGORY_FLAG_EXTRAS) != 0) return changes_reason_extras;
    if ((menu->groups[slot].flags & POS_FLAG_NAME_CUT) == 0) return NULL;
    return (entry->mask & POS_CATEGORY_FIELD_NAME) == 0 ? changes_reason_cut : NULL;
}

void changes_list_category(const changes_reply *reply, const pos_put_category *put) {
    const char *blocked;
    uint32_t slot;
    if (put_bad(put)) {
        refuse_group(reply, POS_REJECT_BAD_COMMAND, put->group);
        return;
    }
    if (put->prev_group < put->group) emit_gone(reply, put->prev_group, put->group - 1u, CHANGES_GONE_PER_PUT);
    slot = changes_group_at(reply->menu, put->group);
    if (slot == CHANGES_MISSING) {
        refuse_group(reply, POS_REJECT_UNKNOWN_GROUP, put->group);
        return;
    }
    if (listing_differs(&reply->menu->categories.entries[slot], put)) emit_listing(reply, put);
    blocked = blocked_reason(reply->menu, slot, put);
    if (blocked == NULL) return;
    changes_put_category_failed(reply, reply->menu->categories.entries[slot].change, reply->menu->categories.entries[slot].rev, blocked);
}

void changes_categories_complete(const changes_reply *reply, const pos_categories_complete *done) {
    if (done->count == 0) return;
    emit_gone(reply, done->last_group, UINT32_MAX, CHANGES_GONE_PER_PULL);
}
