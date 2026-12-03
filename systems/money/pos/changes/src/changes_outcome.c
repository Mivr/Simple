#include <string.h>

#include "systems/money/pos/changes/src/changes_part.h"

static const items_change *waiting_change(const items_menu *menu, uint32_t change) {
    uint32_t slot = change == 0 ? CHANGES_MISSING : changes_change_at(menu, change);
    if (slot == CHANGES_MISSING || menu->changes[slot].state != POS_STATE_WAITING) return NULL;
    if (changes_item_at(menu, menu->changes[slot].key) == CHANGES_MISSING) return NULL;
    return &menu->changes[slot];
}

static void refuse_outcome(const changes_reply *reply, uint8_t reason, uint32_t change, uint32_t pos_id) {
    pos_rejected rejected = changes_refusal(reply, reason);
    uint32_t slot = change == 0 ? CHANGES_MISSING : changes_change_at(reply->menu, change);
    rejected.change = change;
    rejected.pos_id = pos_id;
    if (slot != CHANGES_MISSING) rejected.key = reply->menu->changes[slot].key;
    changes_refuse(reply, &rejected);
}

static uint8_t pos_id_problem(const items_menu *menu, const items_change *change, uint32_t pos_id) {
    uint32_t holder = changes_item_at_pos_id(menu, pos_id);
    uint32_t item = changes_item_at(menu, change->key);
    if (change->kind == POS_CHANGE_ADD) {
        if (pos_id == 0) return POS_REJECT_BAD_COMMAND;
        if (holder != CHANGES_MISSING && holder != item) return POS_REJECT_ID_TAKEN;
        return CHANGES_ACCEPTED;
    }
    if (pos_id != 0 && pos_id != menu->items[item].pos_id) return POS_REJECT_BAD_COMMAND;
    return CHANGES_ACCEPTED;
}

static uint8_t done_problem(const items_menu *menu, const pos_change_done *done) {
    const items_change *change;
    if (done->change == 0 || done->rev == 0 || done->reserved != 0) return POS_REJECT_BAD_COMMAND;
    change = waiting_change(menu, done->change);
    if (change == NULL) return POS_REJECT_UNKNOWN_CHANGE;
    if (done->rev > change->rev) return POS_REJECT_STALE;
    return pos_id_problem(menu, change, done->pos_id);
}

static void end_unknown(const changes_reply *reply, uint32_t change) {
    const items_change *waiting = waiting_change(reply->menu, change);
    pos_failure failed;
    if (waiting == NULL) return;
    memset(&failed, 0, sizeof failed);
    failed.change = waiting->change;
    failed.rev = waiting->rev;
    memcpy(failed.reason, changes_reason_unknown_value, sizeof failed.reason);
    changes_put_change_failed(reply, &failed);
}

static void emit_applied(const changes_reply *reply, const pos_change_done *done) {
    const items_change *change = waiting_change(reply->menu, done->change);
    const items_item *item = &reply->menu->items[changes_item_at(reply->menu, change->key)];
    pos_change_applied applied;
    memset(&applied, 0, sizeof applied);
    applied.change = done->change;
    applied.rev = done->rev;
    applied.key = change->key;
    applied.pos_id = change->kind == POS_CHANGE_ADD ? done->pos_id : item->pos_id;
    applied.outcome = done->rev == change->rev ? POS_APPLIED_DONE : POS_APPLIED_STILL_WAITING;
    changes_put_change_applied(reply, &applied);
}

void changes_change_done(const changes_reply *reply, const pos_change_done *done) {
    uint8_t problem = done_problem(reply->menu, done);
    if (problem != CHANGES_ACCEPTED) {
        refuse_outcome(reply, problem, done->change, done->pos_id);
        if (done->reserved != 0) end_unknown(reply, done->change);
        return;
    }
    emit_applied(reply, done);
}

static uint8_t refused_problem(const items_menu *menu, const pos_failure *refused) {
    const items_change *change;
    if (refused->change == 0 || refused->rev == 0) return POS_REJECT_BAD_COMMAND;
    change = waiting_change(menu, refused->change);
    if (change == NULL) return POS_REJECT_UNKNOWN_CHANGE;
    return refused->rev == change->rev ? CHANGES_ACCEPTED : POS_REJECT_STALE;
}

void changes_change_refused(const changes_reply *reply, const pos_failure *refused) {
    pos_failure failed = *refused;
    uint8_t problem = refused_problem(reply->menu, refused);
    if (problem != CHANGES_ACCEPTED) {
        refuse_outcome(reply, problem, refused->change, 0);
        return;
    }
    if (!items_text_ok(failed.reason, POS_REASON_BYTES)) memset(failed.reason, 0, sizeof failed.reason);
    changes_put_change_failed(reply, &failed);
}
