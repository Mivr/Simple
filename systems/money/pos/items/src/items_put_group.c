#include <string.h>

#include "systems/money/pos/items/src/items_glue.h"

static void refuse_group(const items_reply *reply, uint8_t reason, uint32_t group) {
    pos_rejected rejected = items_refusal(reply, reason);
    rejected.other = group;
    items_refuse(reply, &rejected);
}

static uint8_t name_problem(const pos_group *put) {
    if (put->group == 0 || items_group_is_local(put->group) || (put->flags & ~POS_FLAG_NAME_CUT) != 0) {
        return POS_REJECT_BAD_COMMAND;
    }
    if (!items_all_zero(put->reserved, sizeof put->reserved)) return POS_REJECT_BAD_COMMAND;
    return items_text_ok(put->name, POS_NAME_BYTES) ? ITEMS_ACCEPTED : POS_REJECT_BAD_NAME;
}

static bool binds(const items_category_entry *entry, const pos_group *put) {
    if (!items_entry_is(entry, POS_CATEGORY_FLAG_LOCAL) || entry->change == 0) return false;
    if (entry->kind != POS_CHANGE_ADD) return false;
    return items_fold_equal(items_text(entry->want_name, POS_NAME_BYTES), items_text(put->name, POS_NAME_BYTES));
}

static uint32_t bind_slot(const items_menu *menu, const pos_group *put) {
    uint32_t best = ITEMS_MISSING;
    if ((put->flags & POS_FLAG_NAME_CUT) != 0 || items_group_at(menu, put->group) != ITEMS_MISSING) return best;
    for (uint32_t slot = 0; slot < POS_GROUPS_CAP; slot++) {
        const items_category_entry *entry = &menu->categories.entries[slot];
        if (menu->groups[slot].group == 0 || !binds(entry, put)) continue;
        if (best == ITEMS_MISSING || entry->key < menu->categories.entries[best].key) best = slot;
    }
    return best;
}

static void emit_bind(const items_reply *reply, const pos_group *put, uint32_t slot) {
    const items_category_entry *entry = &reply->menu->categories.entries[slot];
    pos_category_applied applied;
    memset(&applied, 0, sizeof applied);
    applied.change = entry->change;
    applied.rev = entry->rev;
    applied.group = reply->menu->groups[slot].group;
    applied.pos_group = put->group;
    applied.outcome = POS_APPLIED_STILL_WAITING;
    (void)items_emit_category_applied(reply->out, &applied);
    (void)items_emit_group_set(reply->out, put);
}

static void store_name(const items_reply *reply, const pos_group *put) {
    const items_menu *menu = reply->menu;
    uint32_t slot = items_group_at(menu, put->group);
    if (slot != ITEMS_MISSING && memcmp(&menu->groups[slot], put, sizeof *put) == 0) return;
    if (slot == ITEMS_MISSING && items_group_at(menu, 0) == ITEMS_MISSING) {
        uint32_t evict = items_evictable_group(menu);
        if (evict == ITEMS_MISSING) {
            refuse_group(reply, POS_REJECT_GROUPS_FULL, put->group);
            return;
        }
        pos_group_id dropped = {.group = menu->groups[evict].group};
        (void)items_emit_group_dropped(reply->out, &dropped);
    }
    (void)items_emit_group_set(reply->out, put);
}

void items_put_group(const items_reply *reply, const pos_group *put) {
    uint8_t problem = name_problem(put);
    if (problem != ITEMS_ACCEPTED) {
        refuse_group(reply, problem, put->group);
        return;
    }
    uint32_t slot = bind_slot(reply->menu, put);
    if (slot != ITEMS_MISSING) {
        emit_bind(reply, put, slot);
        return;
    }
    slot = items_group_at(reply->menu, put->group);
    if (slot != ITEMS_MISSING && items_entry_is(&reply->menu->categories.entries[slot], POS_CATEGORY_FLAG_LISTED)) return;
    store_name(reply, put);
}
