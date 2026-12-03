#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/shared/money_sales_shared/src/money_sales_shared_glue.h"
#include "systems/money/shared/money_sales_shared/src/money_sales_shared_part.h"

static bool room_for_night(const money_sales_shared_sales *state, int32_t night) {
    if (money_sales_shared_night_index(state, night) != MONEY_SALES_SHARED_NIGHT_ABSENT) return true;
    return money_sales_shared_nights_used(state) < MONEY_SALES_SHARED_NIGHTS_CAP;
}

static money_sales_shared_night *night_or_new(money_sales_shared_sales *state, int32_t night) {
    uint32_t used = money_sales_shared_nights_used(state);
    uint32_t position = money_sales_shared_night_lower(state, night);
    money_sales_shared_night *nights = state->nights;
    if (position < used && nights[position].night == night) return &nights[position];
    if (used >= MONEY_SALES_SHARED_NIGHTS_CAP) return NULL;
    memmove(&nights[position + 1u], &nights[position], (size_t)(used - position) * sizeof nights[0]);
    memset(&nights[position], 0, sizeof nights[0]);
    nights[position].night = night;
    state->n_nights = used + 1u;
    return &nights[position];
}

static void forget_totals(money_sales_shared_night *night) {
    night->bar_cents = 0;
    night->door_cents = 0;
    night->totals_dropped = 1;
}

static uint32_t claim_ring_slot(money_sales_shared_sales *state) {
    uint32_t slot = state->kept_next % MONEY_SALES_SHARED_KEPT_CAP;
    const money_sales_shared_kept *evicted = &state->kept[slot];
    if (evicted->receipt != 0 && evicted->night > state->frozen_up_to_night) state->frozen_up_to_night = evicted->night;
    if (evicted->receipt == 0 && state->n_kept < MONEY_SALES_SHARED_KEPT_CAP) state->n_kept++;
    state->kept_next = (slot + 1u) % MONEY_SALES_SHARED_KEPT_CAP;
    return slot;
}

static void withdraw_kept(money_sales_shared_sales *state, uint32_t kept_slot) {
    uint32_t position;
    if (kept_slot == MONEY_SALES_SHARED_KEPT_ABSENT) return;
    position = money_sales_shared_night_index(state, state->kept[kept_slot].night);
    if (position != MONEY_SALES_SHARED_NIGHT_ABSENT) {
        money_sales_shared_tally_remove(&state->nights[position], &state->kept[kept_slot]);
    }
}

static void apply_receipt(money_sales_shared_sales *state, const money_sales_receipt *receipt) {
    money_sales_shared_kept kept = money_sales_shared_kept_of(receipt);
    uint32_t kept_slot = money_sales_shared_kept_index(state, receipt->receipt);
    money_sales_shared_night *night;
    withdraw_kept(state, kept_slot);
    night = night_or_new(state, receipt->night);
    if (night == NULL) return;
    if (night->source == MONEY_SOURCE_TOTALS) forget_totals(night);
    night->source = MONEY_SOURCE_RECEIPTS;
    money_sales_shared_tally_add(night, &kept);
    if (kept_slot == MONEY_SALES_SHARED_KEPT_ABSENT) kept_slot = claim_ring_slot(state);
    state->kept[kept_slot] = kept;
}

void money_sales_shared_sales_on_receipt_set(money_sales_shared_sales *state, const ev_head *head,
                                             const money_sales_receipt *event) {
    money_sales_receipt receipt = *event;
    (void)head;
    money_sales_shared_normalise(&receipt);
    if (!money_sales_shared_receipt_valid(&receipt) || !room_for_night(state, receipt.night)) {
        money_sales_shared_count(&state->n_rejected);
        return;
    }
    apply_receipt(state, &receipt);
}

void money_sales_shared_sales_on_night_totals_set(money_sales_shared_sales *state, const ev_head *head,
                                                  const money_sales_night_totals *event) {
    money_sales_shared_night *night = money_sales_shared_totals_valid(event) ? night_or_new(state, event->night) : NULL;
    (void)head;
    if (night == NULL || night->source == MONEY_SOURCE_RECEIPTS) {
        money_sales_shared_count(&state->n_rejected);
        return;
    }
    night->source = MONEY_SOURCE_TOTALS;
    night->bar_cents = event->bar_cents;
    night->door_cents = event->door_cents;
}

void money_sales_shared_sales_on_night_totals_dropped(money_sales_shared_sales *state, const ev_head *head,
                                                      const money_sales_night_totals *event) {
    uint32_t position = money_sales_shared_night_index(state, event->night);
    (void)head;
    if (position == MONEY_SALES_SHARED_NIGHT_ABSENT || state->nights[position].source != MONEY_SOURCE_TOTALS) return;
    forget_totals(&state->nights[position]);
    state->nights[position].source = MONEY_SOURCE_NONE;
}

void money_sales_shared_sales_on_taken_up_to(money_sales_shared_sales *state, const ev_head *head,
                                             const money_sales_mark *event) {
    (void)head;
    if (event->up_to_utc > state->taken_up_to_utc) state->taken_up_to_utc = event->up_to_utc;
}

void money_sales_shared_sales_on_rejected(money_sales_shared_sales *state, const ev_head *head,
                                          const money_sales_rejected *event) {
    uint32_t position;
    (void)head;
    money_sales_shared_count(&state->n_rejected);
    if (event->reason != MONEY_SALES_SHARED_REJECT_TOO_OLD) return;
    position = money_sales_shared_night_index(state, event->night);
    if (position != MONEY_SALES_SHARED_NIGHT_ABSENT) money_sales_shared_count(&state->nights[position].refused);
}
