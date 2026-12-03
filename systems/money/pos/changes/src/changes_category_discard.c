#include "systems/money/pos/changes/src/changes_part.h"

static uint8_t discard_problem(const items_menu *menu, const pos_request_category_discard *discard, uint32_t slot, uint32_t *key) {
    const items_category_entry *entry;
    if (discard->group == 0 || discard->reserved != 0) return POS_REJECT_BAD_COMMAND;
    if (slot == CHANGES_MISSING) return POS_REJECT_UNKNOWN_GROUP;
    entry = &menu->categories.entries[slot];
    if (!changes_entry_is(entry, POS_CATEGORY_FLAG_LOCAL) || entry->change == 0) return POS_REJECT_NOT_DISCARDABLE;
    if (entry->kind != POS_CHANGE_ADD || entry->state != POS_STATE_FAILED) return POS_REJECT_NOT_DISCARDABLE;
    *key = changes_item_key_naming(menu, discard->group);
    return *key != 0 ? POS_REJECT_CATEGORY_IN_USE : CHANGES_ACCEPTED;
}

static void discard_run(const changes_reply *reply, const pos_request_category_discard *discard, changes_answer *answer) {
    uint32_t slot = discard->group == 0 ? CHANGES_MISSING : changes_group_at(reply->menu, discard->group);
    uint32_t key = 0;
    uint8_t problem = discard_problem(reply->menu, discard, slot, &key);
    pos_rejected rejected = changes_refusal(reply, problem);
    if (problem != CHANGES_ACCEPTED) {
        rejected.other = discard->group;
        rejected.key = key;
        rejected.change = slot == CHANGES_MISSING ? 0 : reply->menu->categories.entries[slot].change;
        changes_refused(reply, &rejected, answer);
        return;
    }
    changes_put_category_dropped(reply, discard->group);
    answer->outcome = POS_OUTCOME_DROPPED;
}

void changes_request_category_discard(const changes_reply *reply, const pos_request_category_discard *discard) {
    changes_answer answer = {.group = discard->group};
    discard_run(reply, discard, &answer);
    changes_answer_categories(reply, &answer);
}
