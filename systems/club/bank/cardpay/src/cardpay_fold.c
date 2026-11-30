#include <string.h>

#include "systems/club/bank/cardpay/src/cardpay_internal.h"

static void count_saturating(uint32_t *counter) {
    if (*counter < UINT32_MAX) (*counter)++;
}

static cardpay_night_t *night_or_new(cardpay_slice_t *slice, int32_t night) {
    uint32_t used = cardpay_nights_used(slice);
    uint32_t position = cardpay_night_lower_bound(slice, night);
    if (position < used && slice->nights[position].night == night) return &slice->nights[position];
    if (used >= CARDPAY_NIGHTS_CAP) return NULL;
    memmove(&slice->nights[position + 1u], &slice->nights[position],
            (size_t)(used - position) * sizeof slice->nights[0]);
    memset(&slice->nights[position], 0, sizeof slice->nights[position]);
    slice->nights[position].night = night;
    slice->n_nights = used + 1u;
    return &slice->nights[position];
}

static uint32_t claim_ring_slot(cardpay_slice_t *slice) {
    uint32_t position = slice->kept_next % CARDPAY_KEPT_CAP;
    const cardpay_sale_t *evicted = &slice->kept[position];
    bool occupied = !cardpay_id_is_zero(evicted->sale_id);
    if (occupied && evicted->night > slice->frozen_up_to_night) slice->frozen_up_to_night = evicted->night;
    if (!occupied && slice->n_kept < CARDPAY_KEPT_CAP) slice->n_kept++;
    slice->kept_next = (position + 1u) % CARDPAY_KEPT_CAP;
    return position;
}

static void withdraw_kept(cardpay_slice_t *slice, uint32_t kept_at) {
    uint32_t night_at;
    if (kept_at == CARDPAY_KEPT_ABSENT) return;
    night_at = cardpay_night_index(slice, slice->kept[kept_at].night);
    if (night_at != CARDPAY_NIGHT_ABSENT) cardpay_tally_remove(&slice->nights[night_at], &slice->kept[kept_at]);
}

static void apply_sale(cardpay_slice_t *slice, const cardpay_sale_t *sale) {
    uint32_t kept_at = cardpay_kept_index(slice, sale->sale_id);
    cardpay_night_t *night;
    withdraw_kept(slice, kept_at);
    night = night_or_new(slice, sale->night);
    if (night == NULL) return;
    cardpay_tally_add(night, sale);
    if (kept_at == CARDPAY_KEPT_ABSENT) kept_at = claim_ring_slot(slice);
    slice->kept[kept_at] = *sale;
    if (sale->ins_utc > slice->newest_utc) slice->newest_utc = sale->ins_utc;
}

static void fold_sale(cardpay_slice_t *slice, const ev_t *event) {
    cardpay_sale_t sale;
    if (!ev_get(event, cardpay_row(CARDPAY_SALE_SET), &sale, sizeof sale)) return;
    if (cardpay_sale_problem(&sale) != CARDPAY_VALID || cardpay_night_needs_room(slice, sale.night)) {
        count_saturating(&slice->n_rejected);
        return;
    }
    apply_sale(slice, &sale);
}

static void fold_taken_up_to(cardpay_slice_t *slice, const ev_t *event) {
    cardpay_taken_up_to_t mark;
    if (!ev_get(event, cardpay_row(CARDPAY_TAKEN_UP_TO), &mark, sizeof mark)) return;
    if (cardpay_mark_problem(&mark) != CARDPAY_VALID) {
        count_saturating(&slice->n_rejected);
        return;
    }
    if (mark.up_to_utc > slice->taken_up_to_utc) slice->taken_up_to_utc = mark.up_to_utc;
}

static void fold_rejected(cardpay_slice_t *slice, const ev_t *event) {
    cardpay_rejected_t rejected;
    uint32_t position;
    if (!ev_get(event, cardpay_row(CARDPAY_REJECTED), &rejected, sizeof rejected)) return;
    count_saturating(&slice->n_rejected);
    if (rejected.reason != CARDPAY_REJECT_TOO_OLD) return;
    position = cardpay_night_index(slice, rejected.night);
    if (position != CARDPAY_NIGHT_ABSENT) count_saturating(&slice->nights[position].refused);
}

void cardpay_fold(void *slice, const ev_t *event) {
    cardpay_slice_t *cardpay = slice;
    if (cardpay == NULL || event == NULL) return;
    switch (event->h.type) {
    case CARDPAY_SALE_SET: fold_sale(cardpay, event); break;
    case CARDPAY_TAKEN_UP_TO: fold_taken_up_to(cardpay, event); break;
    case CARDPAY_REJECTED: fold_rejected(cardpay, event); break;
    default: break;
    }
}
