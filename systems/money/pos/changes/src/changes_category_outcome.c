#include <string.h>

#include "systems/money/pos/changes/src/changes_part.h"

static const char changes_reason_taken[] = "the POS gave it a number another category has";

static uint32_t waiting_slot(const items_menu *menu, uint32_t change) {
    uint32_t slot = changes_category_at_change(menu, change);
    if (slot == CHANGES_MISSING || menu->categories.entries[slot].state != POS_STATE_WAITING) return CHANGES_MISSING;
    return slot;
}

static void refuse_outcome(const changes_reply *reply, uint8_t reason, uint32_t change, uint32_t pos_id) {
    pos_rejected rejected = changes_refusal(reply, reason);
    uint32_t slot = changes_category_at_change(reply->menu, change);
    rejected.change = change;
    rejected.pos_id = pos_id;
    if (slot != CHANGES_MISSING) rejected.other = reply->menu->groups[slot].group;
    changes_refuse(reply, &rejected);
}

static uint8_t done_problem(const items_menu *menu, const pos_category_done *done, uint32_t slot) {
    if (done->change == 0 || done->rev == 0 || done->reserved != 0) return POS_REJECT_BAD_COMMAND;
    if (slot == CHANGES_MISSING) return POS_REJECT_UNKNOWN_CHANGE;
    return done->rev > menu->categories.entries[slot].rev ? POS_REJECT_STALE : CHANGES_ACCEPTED;
}

static uint8_t group_problem(const items_menu *menu, const pos_category_done *done, uint32_t slot, bool *taken) {
    uint32_t holder;
    if (menu->categories.entries[slot].kind != POS_CHANGE_ADD) return done->group != 0 ? POS_REJECT_BAD_COMMAND : CHANGES_ACCEPTED;
    if (done->group == 0 || items_group_is_local(done->group)) return POS_REJECT_BAD_COMMAND;
    holder = changes_group_at(menu, done->group);
    *taken = holder != CHANGES_MISSING && holder != slot;
    return CHANGES_ACCEPTED;
}

static void emit_applied(const changes_reply *reply, const pos_category_done *done, uint32_t slot) {
    const items_category_entry *entry = &reply->menu->categories.entries[slot];
    uint32_t ref = reply->menu->groups[slot].group;
    pos_category_applied applied;
    memset(&applied, 0, sizeof applied);
    applied.change = done->change;
    applied.rev = done->rev;
    applied.group = ref;
    applied.pos_group = entry->kind == POS_CHANGE_ADD ? done->group : ref;
    applied.outcome = done->rev == entry->rev ? POS_APPLIED_DONE : POS_APPLIED_STILL_WAITING;
    changes_put_category_applied(reply, &applied);
}

static void end_unknown(const changes_reply *reply, uint32_t slot) {
    if (slot == CHANGES_MISSING) return;
    changes_put_category_failed(reply, reply->menu->categories.entries[slot].change, reply->menu->categories.entries[slot].rev,
                                 changes_reason_unknown_value);
}

void changes_category_done(const changes_reply *reply, const pos_category_done *done) {
    uint32_t slot = waiting_slot(reply->menu, done->change);
    bool taken = false;
    uint8_t problem = done_problem(reply->menu, done, slot);
    if (problem == CHANGES_ACCEPTED) problem = group_problem(reply->menu, done, slot, &taken);
    if (problem != CHANGES_ACCEPTED) {
        refuse_outcome(reply, problem, done->change, done->group);
        if (done->reserved != 0) end_unknown(reply, slot);
        return;
    }
    if (taken) {
        changes_put_category_failed(reply, done->change, reply->menu->categories.entries[slot].rev, changes_reason_taken);
        return;
    }
    emit_applied(reply, done, slot);
}

static uint8_t refused_problem(const items_menu *menu, const pos_failure *refused, uint32_t slot) {
    if (refused->change == 0 || refused->rev == 0) return POS_REJECT_BAD_COMMAND;
    if (slot == CHANGES_MISSING) return POS_REJECT_UNKNOWN_CHANGE;
    return refused->rev == menu->categories.entries[slot].rev ? CHANGES_ACCEPTED : POS_REJECT_STALE;
}

void changes_category_refused(const changes_reply *reply, const pos_failure *refused) {
    pos_failure failed = *refused;
    uint32_t slot = waiting_slot(reply->menu, refused->change);
    uint8_t problem = refused_problem(reply->menu, refused, slot);
    if (problem != CHANGES_ACCEPTED) {
        refuse_outcome(reply, problem, refused->change, 0);
        return;
    }
    if (!items_text_ok(failed.reason, POS_REASON_BYTES)) memset(failed.reason, 0, sizeof failed.reason);
    changes_put_category_failure(reply, &failed);
}
