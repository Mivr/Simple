#include <string.h>

#include "systems/club/pos/catalog/src/catalog_internal.h"

static const char pos_reason_taken[] = "the POS gave it a number another category has";

static uint32_t waiting_slot(const pos_slice_t *catalog, uint32_t change) {
    uint32_t slot = pos_category_at_change(catalog, change);
    if (slot == POS_MISSING || pos_entry(catalog, slot)->state != POS_STATE_WAITING) return POS_MISSING;
    return slot;
}

static void refuse_outcome(const pos_reply_t *reply, uint8_t reason, uint32_t change, uint32_t pos_id) {
    pos_rejected_t rejected = pos_refusal(reply, reason);
    uint32_t slot = pos_category_at_change(reply->catalog, change);
    rejected.change = change;
    rejected.pos_id = pos_id;
    if (slot != POS_MISSING) rejected.other = reply->catalog->groups[slot].group;
    pos_refuse(reply, &rejected);
}

static uint8_t done_problem(const pos_slice_t *catalog, const pos_category_done_t *done, uint32_t slot) {
    if (done->change == 0 || done->rev == 0 || done->reserved != 0) return POS_REJECT_BAD_COMMAND;
    if (slot == POS_MISSING) return POS_REJECT_UNKNOWN_CHANGE;
    return done->rev > pos_entry(catalog, slot)->rev ? POS_REJECT_STALE : POS_ACCEPTED;
}

static uint8_t group_problem(const pos_slice_t *catalog, const pos_category_done_t *done, uint32_t slot,
                             bool *taken) {
    uint32_t holder;
    if (pos_entry(catalog, slot)->kind != POS_CHANGE_ADD) {
        return done->group != 0 ? POS_REJECT_BAD_COMMAND : POS_ACCEPTED;
    }
    if (done->group == 0 || pos_group_is_local(done->group)) return POS_REJECT_BAD_COMMAND;
    holder = pos_group_at(catalog, done->group);
    *taken = holder != POS_MISSING && holder != slot;
    return POS_ACCEPTED;
}

static void emit_applied(const pos_reply_t *reply, const pos_category_done_t *done, uint32_t slot) {
    const pos_category_t *entry = pos_entry(reply->catalog, slot);
    uint32_t ref = reply->catalog->groups[slot].group;
    pos_category_applied_t applied;
    memset(&applied, 0, sizeof applied);
    applied.change = done->change;
    applied.rev = done->rev;
    applied.group = ref;
    applied.pos_group = entry->kind == POS_CHANGE_ADD ? done->group : ref;
    applied.outcome = done->rev == entry->rev ? POS_APPLIED_DONE : POS_APPLIED_STILL_WAITING;
    pos_emit(reply, POS_CATEGORY_APPLIED, &applied, sizeof applied);
}

void pos_react_category_done(const pos_reply_t *reply) {
    pos_category_done_t done;
    const pos_category_t *entry;
    uint32_t slot;
    uint8_t problem;
    bool taken = false;
    if (!ev_get(reply->command, pos_type(POS_CATEGORY_DONE), &done, sizeof done)) return;
    slot = waiting_slot(reply->catalog, done.change);
    problem = done_problem(reply->catalog, &done, slot);
    if (problem == POS_ACCEPTED) problem = group_problem(reply->catalog, &done, slot, &taken);
    if (problem != POS_ACCEPTED) {
        refuse_outcome(reply, problem, done.change, done.group);
        return;
    }
    entry = pos_entry(reply->catalog, slot);
    if (taken) {
        pos_emit_category_failed(reply, entry->change, entry->rev, pos_reason_taken);
        return;
    }
    emit_applied(reply, &done, slot);
}

static uint8_t refused_problem(const pos_slice_t *catalog, const pos_failure_t *refused, uint32_t slot) {
    if (refused->change == 0 || refused->rev == 0) return POS_REJECT_BAD_COMMAND;
    if (slot == POS_MISSING) return POS_REJECT_UNKNOWN_CHANGE;
    return refused->rev == pos_entry(catalog, slot)->rev ? POS_ACCEPTED : POS_REJECT_STALE;
}

void pos_react_category_refused(const pos_reply_t *reply) {
    pos_failure_t refused;
    uint32_t slot;
    uint8_t problem;
    if (!ev_get(reply->command, pos_type(POS_CATEGORY_REFUSED), &refused, sizeof refused)) return;
    slot = waiting_slot(reply->catalog, refused.change);
    problem = refused_problem(reply->catalog, &refused, slot);
    if (problem != POS_ACCEPTED) {
        refuse_outcome(reply, problem, refused.change, 0);
        return;
    }
    if (!pos_text_ok(refused.reason, POS_REASON_BYTES)) memset(refused.reason, 0, sizeof refused.reason);
    pos_emit(reply, POS_CATEGORY_FAILED, &refused, sizeof refused);
}
