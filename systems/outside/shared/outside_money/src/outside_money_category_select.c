#include <string.h>

#include "systems/outside/shared/outside_money/src/outside_money_part.h"

enum { LISTING_FLAGS = POS_CATEGORY_FLAG_LISTED | POS_CATEGORY_FLAG_GONE | POS_CATEGORY_FLAG_EXTRAS };

static bool update_pushable(const outside_money_pos *pos, uint32_t slot) {
    const outside_money_category *entry = &pos->categories[slot];
    if ((entry->flags & LISTING_FLAGS) != POS_CATEGORY_FLAG_LISTED) return false;
    return (entry->mask & POS_CATEGORY_FIELD_NAME) != 0 || (pos->groups[slot].flags & POS_FLAG_NAME_CUT) == 0;
}

static bool pushable(const outside_money_pos *pos, uint32_t slot) {
    const outside_money_category *entry = &pos->categories[slot];
    if (entry->change == 0 || entry->state != POS_STATE_WAITING) return false;
    if (entry->kind == POS_CHANGE_ADD) return true;
    return entry->kind == POS_CHANGE_UPDATE && update_pushable(pos, slot);
}

uint32_t outside_money_category_next_waiting(const outside_money_money *state, uint32_t after) {
    uint32_t best = 0;
    if (state == NULL) return 0;
    for (uint32_t slot = 0; slot < POS_GROUPS_CAP; slot++) {
        uint32_t change = state->pos.categories[slot].change;
        if (state->pos.groups[slot].group == 0 || change <= after || (best != 0 && change > best)) continue;
        if (pushable(&state->pos, slot)) best = change;
    }
    return best;
}

static void describe_push(const outside_money_pos *pos, uint32_t slot, outside_money_push *out) {
    const outside_money_category *entry = &pos->categories[slot];
    bool name = (entry->mask & POS_CATEGORY_FIELD_NAME) != 0, order = (entry->mask & POS_CATEGORY_FIELD_ORDER) != 0;
    out->change = entry->change;
    out->rev = entry->rev;
    out->kind = entry->kind;
    out->state = entry->state;
    out->mask = entry->mask;
    out->group = entry->kind == POS_CHANGE_ADD ? 0 : pos->groups[slot].group;
    out->name = outside_money_text(name ? entry->want_name : pos->groups[slot].name, POS_NAME_BYTES);
    out->order = order ? (int32_t)entry->want_order : entry->order;
    out->send_order = entry->kind == POS_CHANGE_UPDATE || (entry->kind == POS_CHANGE_ADD && order);
    out->pushable = pushable(pos, slot);
}

bool outside_money_category_push(const outside_money_money *state, uint32_t change, outside_money_push *out) {
    if (state == NULL || change == 0 || out == NULL) return false;
    uint32_t slot = outside_money_category_at_change(&state->pos, change);
    if (slot == OUTSIDE_MONEY_MISSING) return false;
    memset(out, 0, sizeof *out);
    describe_push(&state->pos, slot, out);
    return true;
}

void outside_money_category_change_counts(const outside_money_money *state, uint32_t *waiting, uint32_t *failed) {
    uint32_t waiting_count = 0, failed_count = 0;
    for (uint32_t slot = 0; state != NULL && slot < POS_GROUPS_CAP; slot++) {
        const outside_money_category *entry = &state->pos.categories[slot];
        if (state->pos.groups[slot].group == 0 || entry->change == 0) continue;
        waiting_count += entry->state == POS_STATE_WAITING ? 1u : 0u;
        failed_count += entry->state == POS_STATE_FAILED ? 1u : 0u;
    }
    if (waiting != NULL) *waiting = waiting_count;
    if (failed != NULL) *failed = failed_count;
}
