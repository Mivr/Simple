#include <string.h>

#include "systems/money/pos/changes/src/changes_part.h"

static void refuse_group(const changes_reply *reply, uint8_t reason, uint32_t group, uint32_t pos_id) {
    pos_rejected rejected = changes_refusal(reply, reason);
    rejected.other = group;
    rejected.pos_id = pos_id;
    changes_refuse(reply, &rejected);
}

static uint8_t name_problem(const pos_group *put) {
    if (put->group == 0 || items_group_is_local(put->group) || (put->flags & ~POS_FLAG_NAME_CUT) != 0) return POS_REJECT_BAD_COMMAND;
    if (!changes_all_zero(put->reserved, sizeof put->reserved)) return POS_REJECT_BAD_COMMAND;
    return items_text_ok(put->name, POS_NAME_BYTES) ? CHANGES_ACCEPTED : POS_REJECT_BAD_NAME;
}

static bool binds(const items_category_entry *entry, const pos_group *put) {
    if (!changes_entry_is(entry, POS_CATEGORY_FLAG_LOCAL) || entry->change == 0 || entry->kind != POS_CHANGE_ADD) return false;
    return items_fold_equal(changes_text(entry->want_name, POS_NAME_BYTES), changes_text(put->name, POS_NAME_BYTES));
}

static uint32_t bind_slot(const items_menu *menu, const pos_group *put) {
    uint32_t best = CHANGES_MISSING;
    if ((put->flags & POS_FLAG_NAME_CUT) != 0 || changes_group_at(menu, put->group) != CHANGES_MISSING) return best;
    for (uint32_t slot = 0; slot < POS_GROUPS_CAP; slot++) {
        const items_category_entry *entry = &menu->categories.entries[slot];
        if (menu->groups[slot].group == 0 || !binds(entry, put)) continue;
        if (best == CHANGES_MISSING || entry->key < menu->categories.entries[best].key) best = slot;
    }
    return best;
}

static void emit_bind(const changes_reply *reply, const pos_group *put, uint32_t slot) {
    const items_category_entry *entry = &reply->menu->categories.entries[slot];
    pos_category_applied applied;
    memset(&applied, 0, sizeof applied);
    applied.change = entry->change;
    applied.rev = entry->rev;
    applied.group = reply->menu->groups[slot].group;
    applied.pos_group = put->group;
    applied.outcome = POS_APPLIED_STILL_WAITING;
    changes_put_category_applied(reply, &applied);
    changes_put_group_set(reply, put);
}

static void store_name(const changes_reply *reply, const pos_group *put) {
    const items_menu *menu = reply->menu;
    uint32_t slot = changes_group_at(menu, put->group), evict;
    if (slot != CHANGES_MISSING && memcmp(&menu->groups[slot], put, sizeof *put) == 0) return;
    if (slot == CHANGES_MISSING && changes_group_at(menu, 0) == CHANGES_MISSING) {
        evict = changes_evictable_group(menu);
        if (evict == CHANGES_MISSING) {
            refuse_group(reply, POS_REJECT_GROUPS_FULL, put->group, put->group);
            return;
        }
        changes_put_group_dropped(reply, menu->groups[evict].group);
    }
    changes_put_group_set(reply, put);
}

void changes_name_category(const changes_reply *reply, const pos_group *put) {
    uint8_t problem = name_problem(put);
    uint32_t slot;
    if (problem != CHANGES_ACCEPTED) {
        refuse_group(reply, problem, put->group, put->group);
        return;
    }
    slot = bind_slot(reply->menu, put);
    if (slot != CHANGES_MISSING) {
        emit_bind(reply, put, slot);
        return;
    }
    store_name(reply, put);
}
