#include <string.h>

#include "systems/club/money/sales/src/sales_internal.h"

uint32_t sales_nights_used(const sales_slice_t *slice) {
    return slice->n_nights < SALES_NIGHTS_CAP ? slice->n_nights : SALES_NIGHTS_CAP;
}

uint32_t sales_night_lower_bound(const sales_slice_t *slice, int32_t night) {
    uint32_t low = 0, high = sales_nights_used(slice);
    while (low < high) {
        uint32_t middle = low + (high - low) / 2u;
        if (slice->nights[middle].night < night) {
            low = middle + 1u;
        } else {
            high = middle;
        }
    }
    return low;
}

uint32_t sales_night_index(const sales_slice_t *slice, int32_t night) {
    uint32_t at = sales_night_lower_bound(slice, night);
    if (at < sales_nights_used(slice) && slice->nights[at].night == night) return at;
    return SALES_NIGHT_ABSENT;
}

uint32_t sales_kept_index(const sales_slice_t *slice, uint32_t receipt) {
    uint32_t at;
    if (receipt == 0) return SALES_KEPT_ABSENT;
    for (at = 0; at < SALES_KEPT_CAP; at++) {
        if (slice->kept[at].receipt == receipt) return at;
    }
    return SALES_KEPT_ABSENT;
}

sales_kept_t sales_kept_of(const sales_receipt_t *receipt) {
    sales_kept_t kept;
    memset(&kept, 0, sizeof kept);
    kept.receipt = receipt->receipt;
    kept.night = receipt->night;
    kept.complete_utc = receipt->status == SALES_STATUS_COMPLETE ? receipt->complete_utc : 0;
    kept.cash_cents = receipt->cash_cents;
    kept.card_cents = receipt->card_cents;
    kept.other_cents = receipt->other_cents;
    kept.tip_cents = receipt->tip_cents;
    kept.reg = receipt->reg;
    kept.status = receipt->status;
    kept.kind = receipt->kind;
    return kept;
}

bool sales_kept_matches(const sales_kept_t *kept, const sales_receipt_t *receipt) {
    sales_kept_t delivered = sales_kept_of(receipt);
    delivered.complete_utc = kept->complete_utc;
    return memcmp(kept, &delivered, sizeof delivered) == 0;
}
