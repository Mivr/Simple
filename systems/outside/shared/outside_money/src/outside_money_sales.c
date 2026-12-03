#include <string.h>

#include "systems/outside/shared/outside_money/src/outside_money_glue.h"
#include "systems/outside/shared/outside_money/src/outside_money_part.h"

static money_sales_receipt normalised(const money_sales_receipt *event) {
    money_sales_receipt receipt = *event;
    if (receipt.status != MONEY_RECEIPT_VOID) return receipt;
    receipt.cash_cents = 0;
    receipt.card_cents = 0;
    receipt.other_cents = 0;
    receipt.tip_cents = 0;
    return receipt;
}

static uint32_t kept_index(const outside_money_sales *sales, uint32_t receipt) {
    if (receipt == 0) return OUTSIDE_MONEY_KEPT_CAP;
    for (uint32_t slot = 0; slot < OUTSIDE_MONEY_KEPT_CAP; slot++) {
        if (sales->kept[slot].receipt == receipt) return slot;
    }
    return OUTSIDE_MONEY_KEPT_CAP;
}

static uint32_t claim_ring_slot(outside_money_sales *sales) {
    uint32_t slot = sales->kept_next % OUTSIDE_MONEY_KEPT_CAP;
    if (sales->kept[slot].receipt == 0 && sales->n_kept < OUTSIDE_MONEY_KEPT_CAP) sales->n_kept++;
    sales->kept_next = (slot + 1u) % OUTSIDE_MONEY_KEPT_CAP;
    return slot;
}

static bool room_for_night(const outside_money_sales *sales, int32_t night) {
    uint32_t used = outside_money_used(sales->n_nights, OUTSIDE_MONEY_SALES_NIGHTS_CAP);
    return used < OUTSIDE_MONEY_SALES_NIGHTS_CAP || outside_money_night_held(sales->nights, used, night);
}

void outside_money_money_on_sales_receipt_set(outside_money_money *state, const ev_head *head, const money_sales_receipt *event) {
    outside_money_sales *sales = &state->sales;
    money_sales_receipt kept = normalised(event);
    (void)head;
    if (!outside_money_receipt_valid(&kept) || !room_for_night(sales, kept.night)) {
        sales->n_rejected = outside_money_up(sales->n_rejected);
        return;
    }
    uint32_t slot = kept_index(sales, kept.receipt);
    outside_money_night_insert(sales->nights, &sales->n_nights, OUTSIDE_MONEY_SALES_NIGHTS_CAP, kept.night);
    if (slot == OUTSIDE_MONEY_KEPT_CAP) slot = claim_ring_slot(sales);
    if (kept.status != MONEY_RECEIPT_COMPLETE) kept.complete_utc = 0;
    sales->kept[slot] = kept;
}

void outside_money_money_on_sales_taken_up_to(outside_money_money *state, const ev_head *head, const money_sales_mark *event) {
    (void)head;
    if (event->up_to_utc > state->sales.taken_up_to_utc) state->sales.taken_up_to_utc = event->up_to_utc;
}

const money_sales_receipt *outside_money_receipt(const outside_money_money *state, uint32_t receipt) {
    if (state == NULL) return NULL;
    uint32_t slot = kept_index(&state->sales, receipt);
    return slot == OUTSIDE_MONEY_KEPT_CAP ? NULL : &state->sales.kept[slot];
}

static void insert_lowest(uint32_t *result, size_t *count, size_t capacity, uint32_t receipt) {
    size_t place = *count < capacity ? *count : capacity;
    if (place == capacity && receipt >= result[capacity - 1u]) return;
    if (place == capacity) place = capacity - 1u;
    while (place > 0 && result[place - 1u] > receipt) {
        result[place] = result[place - 1u];
        place--;
    }
    result[place] = receipt;
    if (*count < capacity) (*count)++;
}

size_t outside_money_open_receipts(const outside_money_money *state, uint32_t *result, size_t capacity) {
    size_t count = 0;
    if (state == NULL || result == NULL || capacity == 0) return 0;
    for (uint32_t slot = 0; slot < OUTSIDE_MONEY_KEPT_CAP; slot++) {
        const money_sales_receipt *kept = &state->sales.kept[slot];
        if (kept->receipt != 0 && kept->status == MONEY_RECEIPT_OPEN) insert_lowest(result, &count, capacity, kept->receipt);
    }
    return count;
}

int64_t outside_money_sales_taken_up_to(const outside_money_money *state) {
    return state == NULL ? 0 : state->sales.taken_up_to_utc;
}
