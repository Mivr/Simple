#include <string.h>

#include "systems/money/pos/changes/tests/changes_model.h"

void changes_model_push(model_outputs *out, uint16_t kind, const void *payload, uint32_t bytes) {
    model_record *record = &out->records[out->count++];
    record->kind = kind;
    record->bytes = bytes;
    memset(record->data, 0, sizeof record->data);
    memcpy(record->data, payload, bytes);
}

void model_rejection(const model_scene *scene, const pos_rejected *rejected) {
    pos_rejected copy = *rejected;
    copy.command = scene->command;
    changes_model_push(scene->out, POS_REJECTED, &copy, sizeof copy);
}

static int waiting_change(const items_menu *menu, uint32_t change) {
    int slot = change == 0 ? MODEL_NONE : model_change_slot(menu, change);
    if (slot == MODEL_NONE || menu->changes[slot].state != POS_STATE_WAITING) return MODEL_NONE;
    return model_item_slot(menu, menu->changes[slot].key) == MODEL_NONE ? MODEL_NONE : slot;
}

static unsigned id_problem(const items_menu *menu, const items_change *change, uint32_t pos_id) {
    int holder = model_pos_slot(menu, pos_id);
    int own = model_item_slot(menu, change->key);
    if (change->kind == POS_CHANGE_ADD) {
        if (pos_id == 0) return POS_REJECT_BAD_COMMAND;
        return holder != MODEL_NONE && holder != own ? POS_REJECT_ID_TAKEN : 0u;
    }
    return pos_id != 0 && pos_id != menu->items[own].pos_id ? POS_REJECT_BAD_COMMAND : 0u;
}

static unsigned done_problem(const items_menu *menu, const pos_change_done *done, int slot) {
    if (done->change == 0 || done->rev == 0 || done->reserved != 0) return POS_REJECT_BAD_COMMAND;
    if (slot == MODEL_NONE) return POS_REJECT_UNKNOWN_CHANGE;
    if (done->rev > menu->changes[slot].rev) return POS_REJECT_STALE;
    return id_problem(menu, &menu->changes[slot], done->pos_id);
}

static void failure_of(uint32_t change, uint32_t rev, pos_failure *failed) {
    static const char reason[] = "the POS answer carried a value this server does not know";
    memset(failed, 0, sizeof *failed);
    failed->change = change;
    failed->rev = rev;
    memcpy(failed->reason, reason, sizeof reason - 1u);
}

void model_change_done(const model_scene *scene, const pos_change_done *done) {
    const items_menu *menu = scene->menu;
    int slot = waiting_change(menu, done->change);
    unsigned problem = done_problem(menu, done, slot);
    pos_rejected rejected = {.reason = (uint8_t)problem, .change = done->change, .pos_id = done->pos_id};
    pos_change_applied applied = {.change = done->change, .rev = done->rev};
    pos_failure failed;
    if (problem != 0) {
        int known = done->change == 0 ? MODEL_NONE : model_change_slot(menu, done->change);
        rejected.key = known == MODEL_NONE ? 0 : menu->changes[known].key;
        model_rejection(scene, &rejected);
        if (done->reserved != 0 && slot != MODEL_NONE) {
            failure_of(menu->changes[slot].change, menu->changes[slot].rev, &failed);
            changes_model_push(scene->out, POS_CHANGE_FAILED, &failed, sizeof failed);
        }
        return;
    }
    applied.key = menu->changes[slot].key;
    applied.pos_id = menu->changes[slot].kind == POS_CHANGE_ADD ? done->pos_id : menu->items[model_item_slot(menu, applied.key)].pos_id;
    applied.outcome = done->rev == menu->changes[slot].rev ? POS_APPLIED_DONE : POS_APPLIED_STILL_WAITING;
    changes_model_push(scene->out, POS_CHANGE_APPLIED, &applied, sizeof applied);
}

void model_change_refused(const model_scene *scene, const pos_failure *refused) {
    const items_menu *menu = scene->menu;
    int slot = waiting_change(menu, refused->change);
    unsigned problem = 0;
    pos_failure failed = *refused;
    pos_rejected rejected = {.change = refused->change};
    if (refused->change == 0 || refused->rev == 0) problem = POS_REJECT_BAD_COMMAND;
    else if (slot == MODEL_NONE) problem = POS_REJECT_UNKNOWN_CHANGE;
    else if (refused->rev != menu->changes[slot].rev) problem = POS_REJECT_STALE;
    if (problem != 0) {
        int known = refused->change == 0 ? MODEL_NONE : model_change_slot(menu, refused->change);
        rejected.reason = (uint8_t)problem;
        rejected.key = known == MODEL_NONE ? 0 : menu->changes[known].key;
        model_rejection(scene, &rejected);
        return;
    }
    if (!model_valid_text(failed.reason, sizeof failed.reason)) memset(failed.reason, 0, sizeof failed.reason);
    changes_model_push(scene->out, POS_CHANGE_FAILED, &failed, sizeof failed);
}

static int waiting_category(const items_menu *menu, uint32_t change) {
    int slot = model_category_of_change(menu, change);
    return slot != MODEL_NONE && menu->categories.entries[slot].state == POS_STATE_WAITING ? slot : MODEL_NONE;
}

static unsigned category_group_problem(const items_menu *menu, const pos_category_done *done, int slot, bool *taken) {
    int holder;
    if (menu->categories.entries[slot].kind != POS_CHANGE_ADD) return done->group != 0 ? POS_REJECT_BAD_COMMAND : 0u;
    if (done->group == 0 || done->group >= POS_GROUP_LOCAL) return POS_REJECT_BAD_COMMAND;
    holder = model_group_slot(menu, done->group);
    *taken = holder != MODEL_NONE && holder != slot;
    return 0;
}

static unsigned category_done_problem(const items_menu *menu, const pos_category_done *done, int slot, bool *taken) {
    if (done->change == 0 || done->rev == 0 || done->reserved != 0) return POS_REJECT_BAD_COMMAND;
    if (slot == MODEL_NONE) return POS_REJECT_UNKNOWN_CHANGE;
    if (done->rev > menu->categories.entries[slot].rev) return POS_REJECT_STALE;
    return category_group_problem(menu, done, slot, taken);
}

static void category_applied_of(const items_menu *menu, const pos_category_done *done, int slot, model_outputs *out) {
    const items_category_entry *entry = &menu->categories.entries[slot];
    pos_category_applied applied = {.change = done->change, .rev = done->rev, .group = menu->groups[slot].group};
    applied.pos_group = entry->kind == POS_CHANGE_ADD ? done->group : applied.group;
    applied.outcome = done->rev == entry->rev ? POS_APPLIED_DONE : POS_APPLIED_STILL_WAITING;
    changes_model_push(out, POS_CATEGORY_APPLIED, &applied, sizeof applied);
}

void model_category_done(const model_scene *scene, const pos_category_done *done) {
    const items_menu *menu = scene->menu;
    int slot = waiting_category(menu, done->change);
    bool taken = false;
    unsigned problem = category_done_problem(menu, done, slot, &taken);
    pos_rejected rejected = {.reason = (uint8_t)problem, .change = done->change, .pos_id = done->group};
    pos_failure failed;
    int known = model_category_of_change(menu, done->change);
    if (problem != 0) {
        rejected.other = known == MODEL_NONE ? 0 : menu->groups[known].group;
        model_rejection(scene, &rejected);
        if (done->reserved != 0 && slot != MODEL_NONE) {
            failure_of(menu->categories.entries[slot].change, menu->categories.entries[slot].rev, &failed);
            changes_model_push(scene->out, POS_CATEGORY_FAILED, &failed, sizeof failed);
        }
        return;
    }
    if (!taken) {
        category_applied_of(menu, done, slot, scene->out);
        return;
    }
    memset(&failed, 0, sizeof failed);
    failed.change = done->change;
    failed.rev = menu->categories.entries[slot].rev;
    memcpy(failed.reason, "the POS gave it a number another category has", 45);
    changes_model_push(scene->out, POS_CATEGORY_FAILED, &failed, sizeof failed);
}

void model_category_refused(const model_scene *scene, const pos_failure *refused) {
    const items_menu *menu = scene->menu;
    int slot = waiting_category(menu, refused->change);
    pos_failure failed = *refused;
    pos_rejected rejected = {.change = refused->change};
    unsigned problem = 0;
    int known = model_category_of_change(menu, refused->change);
    if (refused->change == 0 || refused->rev == 0) problem = POS_REJECT_BAD_COMMAND;
    else if (slot == MODEL_NONE) problem = POS_REJECT_UNKNOWN_CHANGE;
    else if (refused->rev != menu->categories.entries[slot].rev) problem = POS_REJECT_STALE;
    if (problem != 0) {
        rejected.reason = (uint8_t)problem;
        rejected.other = known == MODEL_NONE ? 0 : menu->groups[known].group;
        model_rejection(scene, &rejected);
        return;
    }
    if (!model_valid_text(failed.reason, sizeof failed.reason)) memset(failed.reason, 0, sizeof failed.reason);
    changes_model_push(scene->out, POS_CATEGORY_FAILED, &failed, sizeof failed);
}
