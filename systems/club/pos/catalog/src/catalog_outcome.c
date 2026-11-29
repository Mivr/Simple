#include <string.h>

#include "systems/club/pos/catalog/src/catalog_internal.h"

static const pos_change_t *waiting_change(const pos_slice_t *catalog, uint32_t change) {
    uint32_t slot = change == 0 ? POS_MISSING : pos_change_at(catalog, change);
    if (slot == POS_MISSING || catalog->changes[slot].state != POS_STATE_WAITING) return NULL;
    if (pos_item_at(catalog, catalog->changes[slot].key) == POS_MISSING) return NULL;
    return &catalog->changes[slot];
}

static void refuse_outcome(const pos_reply_t *reply, uint8_t reason, uint32_t change, uint32_t pos_id) {
    pos_rejected_t rejected = pos_refusal(reply, reason);
    uint32_t slot = change == 0 ? POS_MISSING : pos_change_at(reply->catalog, change);
    rejected.change = change;
    rejected.pos_id = pos_id;
    if (slot != POS_MISSING) rejected.key = reply->catalog->changes[slot].key;
    pos_refuse(reply, &rejected);
}

static uint8_t pos_id_problem(const pos_slice_t *catalog, const pos_change_t *change, uint32_t pos_id) {
    uint32_t holder = pos_item_at_pos_id(catalog, pos_id);
    uint32_t item = pos_item_at(catalog, change->key);
    if (change->kind == POS_CHANGE_ADD) {
        if (pos_id == 0) return POS_REJECT_BAD_COMMAND;
        if (holder != POS_MISSING && holder != item) return POS_REJECT_ID_TAKEN;
        return POS_ACCEPTED;
    }
    if (pos_id != 0 && pos_id != catalog->items[item].pos_id) return POS_REJECT_BAD_COMMAND;
    return POS_ACCEPTED;
}

static uint8_t done_problem(const pos_slice_t *catalog, const pos_change_done_t *done) {
    const pos_change_t *change;
    if (done->change == 0 || done->rev == 0 || done->reserved != 0) return POS_REJECT_BAD_COMMAND;
    change = waiting_change(catalog, done->change);
    if (change == NULL) return POS_REJECT_UNKNOWN_CHANGE;
    if (done->rev > change->rev) return POS_REJECT_STALE;
    return pos_id_problem(catalog, change, done->pos_id);
}

void pos_react_change_done(const pos_reply_t *reply) {
    pos_change_done_t done;
    pos_change_applied_t applied;
    const pos_change_t *change;
    const pos_item_t *item;
    uint8_t problem;
    if (!ev_get(reply->command, pos_type(POS_CHANGE_DONE), &done, sizeof done)) return;
    problem = done_problem(reply->catalog, &done);
    if (problem != POS_ACCEPTED) {
        refuse_outcome(reply, problem, done.change, done.pos_id);
        return;
    }
    change = waiting_change(reply->catalog, done.change);
    item = &reply->catalog->items[pos_item_at(reply->catalog, change->key)];
    memset(&applied, 0, sizeof applied);
    applied.change = done.change;
    applied.rev = done.rev;
    applied.key = change->key;
    applied.pos_id = change->kind == POS_CHANGE_ADD ? done.pos_id : item->pos_id;
    applied.outcome = done.rev == change->rev ? POS_APPLIED_DONE : POS_APPLIED_STILL_WAITING;
    pos_emit(reply, POS_CHANGE_APPLIED, &applied, sizeof applied);
}

static uint8_t refused_problem(const pos_slice_t *catalog, const pos_failure_t *refused) {
    const pos_change_t *change;
    if (refused->change == 0 || refused->rev == 0) return POS_REJECT_BAD_COMMAND;
    change = waiting_change(catalog, refused->change);
    if (change == NULL) return POS_REJECT_UNKNOWN_CHANGE;
    return refused->rev == change->rev ? POS_ACCEPTED : POS_REJECT_STALE;
}

void pos_react_change_refused(const pos_reply_t *reply) {
    pos_failure_t refused;
    uint8_t problem;
    if (!ev_get(reply->command, pos_type(POS_CHANGE_REFUSED), &refused, sizeof refused)) return;
    problem = refused_problem(reply->catalog, &refused);
    if (problem != POS_ACCEPTED) {
        refuse_outcome(reply, problem, refused.change, 0);
        return;
    }
    if (!pos_text_ok(refused.reason, POS_REASON_BYTES)) memset(refused.reason, 0, sizeof refused.reason);
    pos_emit(reply, POS_CHANGE_FAILED, &refused, sizeof refused);
}
