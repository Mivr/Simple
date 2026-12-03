#include <string.h>

#include "systems/outside/shared/outside_money/src/outside_money_part.h"

bool outside_money_group_is_local(uint32_t group) {
    return group >= POS_GROUP_LOCAL;
}

uint32_t outside_money_next_waiting(const outside_money_money *state, uint32_t after) {
    uint32_t best = 0;
    if (state == NULL) return 0;
    for (uint32_t slot = 0; slot < POS_CHANGES_CAP; slot++) {
        const outside_money_change *change = &state->pos.changes[slot];
        if (change->change <= after || (best != 0 && change->change > best)) continue;
        if (change->state == POS_STATE_WAITING && !outside_money_group_is_local(change->group)) best = change->change;
    }
    return best;
}

static void info_of(const outside_money_pos *pos, const outside_money_change *change, outside_money_change_info *result) {
    uint32_t slot = outside_money_item_at(pos, change->key);
    memset(result, 0, sizeof *result);
    result->change = change->change;
    result->rev = change->rev;
    result->key = change->key;
    result->price_cents = change->price_cents;
    result->group = change->group;
    result->tax_group = change->tax_group;
    result->unit = change->unit;
    result->kind = change->kind;
    result->state = change->state;
    result->mask = change->mask;
    result->forbid = change->forbid;
    result->name = (change->mask & POS_FIELD_NAME) != 0 ? outside_money_text(change->name, POS_NAME_BYTES) : outside_money_empty_text();
    result->reason = outside_money_text(change->reason, POS_REASON_BYTES);
    result->inv = slot == OUTSIDE_MONEY_MISSING ? outside_money_empty_text() : outside_money_text(pos->items[slot].inv, POS_INV_BYTES);
    result->pos_id = slot == OUTSIDE_MONEY_MISSING ? 0 : pos->items[slot].pos_id;
}

bool outside_money_change_get(const outside_money_money *state, uint32_t change, outside_money_change_info *result) {
    if (state == NULL || change == 0 || result == NULL) return false;
    uint32_t slot = outside_money_change_at(&state->pos, change);
    if (slot == OUTSIDE_MONEY_MISSING) return false;
    info_of(&state->pos, &state->pos.changes[slot], result);
    return true;
}

void outside_money_change_counts(const outside_money_money *state, uint32_t *waiting, uint32_t *failed) {
    uint32_t waiting_count = 0, failed_count = 0;
    for (uint32_t slot = 0; state != NULL && slot < POS_CHANGES_CAP; slot++) {
        const outside_money_change *change = &state->pos.changes[slot];
        if (change->change == 0) continue;
        waiting_count += change->state == POS_STATE_WAITING ? 1u : 0u;
        failed_count += change->state == POS_STATE_FAILED ? 1u : 0u;
    }
    if (waiting != NULL) *waiting = waiting_count;
    if (failed != NULL) *failed = failed_count;
}
