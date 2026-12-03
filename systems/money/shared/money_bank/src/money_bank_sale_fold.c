#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/shared/money_bank/src/money_bank_glue.h"
#include "systems/money/shared/money_bank/src/money_bank_part.h"

static money_bank_night *night_or_new(money_bank_bank *state, int32_t night) {
    uint32_t used = money_bank_nights_used(state);
    uint32_t position = money_bank_night_lower(state, night);
    if (position < used && state->night[position].night == night) return &state->night[position];
    if (used >= MONEY_BANK_NIGHTS_CAP) return NULL;
    memmove(&state->night[position + 1u], &state->night[position], (size_t)(used - position) * sizeof state->night[0]);
    memset(&state->night[position], 0, sizeof state->night[position]);
    state->night[position].night = night;
    state->n_nights = used + 1u;
    return &state->night[position];
}

static uint32_t claim_ring_slot(money_bank_bank *state) {
    uint32_t position = state->kept_next % MONEY_BANK_KEPT_CAP;
    const bank_cardpay_sale *evicted = &state->kept[position];
    bool occupied = !money_bank_id_is_zero(evicted->sale_id);
    if (occupied && evicted->night > state->frozen_up_to_night) state->frozen_up_to_night = evicted->night;
    if (!occupied && state->n_kept < MONEY_BANK_KEPT_CAP) state->n_kept++;
    state->kept_next = (position + 1u) % MONEY_BANK_KEPT_CAP;
    return position;
}

static void withdraw_kept(money_bank_bank *state, uint32_t kept_at) {
    uint32_t night_at;
    if (kept_at == MONEY_BANK_KEPT_ABSENT) return;
    night_at = money_bank_night_index(state, state->kept[kept_at].night);
    if (night_at != MONEY_BANK_NIGHT_ABSENT) money_bank_tally_remove(&state->night[night_at], &state->kept[kept_at]);
}

static void apply_sale(money_bank_bank *state, const bank_cardpay_sale *sale) {
    uint32_t kept_at = money_bank_kept_index(state, sale->sale_id);
    money_bank_night *night;
    withdraw_kept(state, kept_at);
    night = night_or_new(state, sale->night);
    if (night == NULL) return;
    money_bank_tally_add(night, sale);
    if (kept_at == MONEY_BANK_KEPT_ABSENT) kept_at = claim_ring_slot(state);
    state->kept[kept_at] = *sale;
    if (sale->ins_utc > state->newest_utc) state->newest_utc = sale->ins_utc;
}

bool money_bank_night_needs_room(const money_bank_bank *state, int32_t night) {
    if (state == NULL) return false;
    return money_bank_night_index(state, night) == MONEY_BANK_NIGHT_ABSENT &&
           money_bank_nights_used(state) >= MONEY_BANK_NIGHTS_CAP;
}

void money_bank_bank_on_sale_set(money_bank_bank *state, const ev_head *head, const bank_cardpay_sale *event) {
    (void)head;
    if (!money_bank_sale_valid(event) || money_bank_night_needs_room(state, event->night)) {
        money_bank_count(&state->n_rejected);
        return;
    }
    apply_sale(state, event);
}

void money_bank_bank_on_taken_up_to(money_bank_bank *state, const ev_head *head, const bank_cardpay_mark *event) {
    (void)head;
    if (!money_bank_mark_valid(event)) {
        money_bank_count(&state->n_rejected);
        return;
    }
    if (event->up_to_utc > state->taken_up_to_utc) state->taken_up_to_utc = event->up_to_utc;
}

void money_bank_bank_on_cardpay_rejected(money_bank_bank *state, const ev_head *head, const bank_cardpay_rejected *event) {
    uint32_t position;
    (void)head;
    money_bank_count(&state->n_rejected);
    if (event->reason != BANK_CARDPAY_REJECT_TOO_OLD) return;
    position = money_bank_night_index(state, event->night);
    if (position != MONEY_BANK_NIGHT_ABSENT) money_bank_count(&state->night[position].refused);
}
