#include <string.h>

#include "systems/club/money/sales/src/sales_internal.h"

static void count_saturating(uint32_t *counter) {
    if (*counter < UINT32_MAX) (*counter)++;
}

static bool room_for_night(const sales_slice_t *slice, int32_t night) {
    return sales_night_index(slice, night) != SALES_NIGHT_ABSENT || sales_nights_used(slice) < SALES_NIGHTS_CAP;
}

static sales_night_t *night_or_new(sales_slice_t *slice, int32_t night) {
    uint32_t used = sales_nights_used(slice);
    uint32_t at = sales_night_lower_bound(slice, night);
    if (at < used && slice->nights[at].night == night) return &slice->nights[at];
    if (used >= SALES_NIGHTS_CAP) return NULL;
    memmove(&slice->nights[at + 1u], &slice->nights[at], (size_t)(used - at) * sizeof slice->nights[0]);
    memset(&slice->nights[at], 0, sizeof slice->nights[at]);
    slice->nights[at].night = night;
    slice->n_nights = used + 1u;
    return &slice->nights[at];
}

static void forget_totals(sales_night_t *night) {
    night->bar_cents = 0;
    night->door_cents = 0;
    night->totals_dropped = 1;
}

static uint32_t claim_ring_slot(sales_slice_t *slice) {
    uint32_t at = slice->kept_next % SALES_KEPT_CAP;
    const sales_kept_t *evicted = &slice->kept[at];
    if (evicted->receipt != 0 && evicted->night > slice->frozen_up_to_night) {
        slice->frozen_up_to_night = evicted->night;
    }
    if (evicted->receipt == 0 && slice->n_kept < SALES_KEPT_CAP) slice->n_kept++;
    slice->kept_next = (at + 1u) % SALES_KEPT_CAP;
    return at;
}

static void withdraw_kept(sales_slice_t *slice, uint32_t kept_at) {
    uint32_t night_at;
    if (kept_at == SALES_KEPT_ABSENT) return;
    night_at = sales_night_index(slice, slice->kept[kept_at].night);
    if (night_at != SALES_NIGHT_ABSENT) sales_tally_remove(&slice->nights[night_at], &slice->kept[kept_at]);
}

static void apply_receipt(sales_slice_t *slice, const sales_receipt_t *receipt) {
    sales_kept_t kept = sales_kept_of(receipt);
    uint32_t kept_at = sales_kept_index(slice, receipt->receipt);
    sales_night_t *night;
    withdraw_kept(slice, kept_at);
    night = night_or_new(slice, receipt->night);
    if (night == NULL) return;
    if (night->source == SALES_SOURCE_TOTALS) forget_totals(night);
    night->source = SALES_SOURCE_RECEIPTS;
    sales_tally_add(night, &kept);
    if (kept_at == SALES_KEPT_ABSENT) kept_at = claim_ring_slot(slice);
    slice->kept[kept_at] = kept;
}

static void fold_receipt(sales_slice_t *slice, const ev_t *event) {
    sales_receipt_t receipt;
    if (!ev_get(event, sales_row(SALES_RECEIPT_SET), &receipt, sizeof receipt)) return;
    sales_normalise(&receipt);
    if (sales_receipt_problem(&receipt) != SALES_VALID || !room_for_night(slice, receipt.night)) {
        count_saturating(&slice->n_rejected);
        return;
    }
    apply_receipt(slice, &receipt);
}

static void fold_totals_set(sales_slice_t *slice, const ev_t *event) {
    sales_night_totals_t totals;
    sales_night_t *night;
    if (!ev_get(event, sales_row(SALES_NIGHT_TOTALS_SET), &totals, sizeof totals)) return;
    night = sales_totals_problem(&totals) == SALES_VALID ? night_or_new(slice, totals.night) : NULL;
    if (night == NULL || night->source == SALES_SOURCE_RECEIPTS) {
        count_saturating(&slice->n_rejected);
        return;
    }
    night->source = SALES_SOURCE_TOTALS;
    night->bar_cents = totals.bar_cents;
    night->door_cents = totals.door_cents;
}

static void fold_totals_dropped(sales_slice_t *slice, const ev_t *event) {
    sales_night_totals_t totals;
    uint32_t at;
    if (!ev_get(event, sales_row(SALES_NIGHT_TOTALS_DROPPED), &totals, sizeof totals)) return;
    at = sales_night_index(slice, totals.night);
    if (at == SALES_NIGHT_ABSENT || slice->nights[at].source != SALES_SOURCE_TOTALS) return;
    forget_totals(&slice->nights[at]);
    slice->nights[at].source = SALES_SOURCE_NONE;
}

static void fold_taken_up_to(sales_slice_t *slice, const ev_t *event) {
    sales_taken_up_to_t mark;
    if (!ev_get(event, sales_row(SALES_TAKEN_UP_TO), &mark, sizeof mark)) return;
    if (mark.up_to_utc > slice->taken_up_to_utc) slice->taken_up_to_utc = mark.up_to_utc;
}

static void fold_rejected(sales_slice_t *slice, const ev_t *event) {
    sales_rejected_t rejected;
    uint32_t at;
    if (!ev_get(event, sales_row(SALES_REJECTED), &rejected, sizeof rejected)) return;
    count_saturating(&slice->n_rejected);
    if (rejected.reason != SALES_REJECT_TOO_OLD) return;
    at = sales_night_index(slice, rejected.night);
    if (at != SALES_NIGHT_ABSENT) count_saturating(&slice->nights[at].refused);
}

void sales_fold(void *slice, const ev_t *e) {
    sales_slice_t *sales = slice;
    if (sales == NULL || e == NULL) return;
    switch (e->h.type) {
    case SALES_RECEIPT_SET: fold_receipt(sales, e); break;
    case SALES_NIGHT_TOTALS_SET: fold_totals_set(sales, e); break;
    case SALES_NIGHT_TOTALS_DROPPED: fold_totals_dropped(sales, e); break;
    case SALES_TAKEN_UP_TO: fold_taken_up_to(sales, e); break;
    case SALES_REJECTED: fold_rejected(sales, e); break;
    default: break;
    }
}
