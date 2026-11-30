#include "systems/club/bank/cardpay/src/cardpay_internal.h"

static void count_step(uint32_t *counter, int64_t direction) {
    if (direction > 0 && *counter < UINT32_MAX) (*counter)++;
    if (direction < 0 && *counter > 0) (*counter)--;
}

static void tally_till(cardpay_night_t *night, const cardpay_sale_t *sale, int64_t direction) {
    count_step(&night->sales, direction);
    night->amount_cents += direction * sale->amount_cents;
    night->tip_cents += direction * sale->tip_cents;
    night->commission_cents += direction * sale->commission_cents;
}

static void tally_other_source(cardpay_night_t *night, const cardpay_sale_t *sale, int64_t direction) {
    count_step(&night->other_sales, direction);
    night->other_cents += direction * sale->amount_cents;
    night->commission_cents += direction * sale->commission_cents;
}

static void tally_not_counted(cardpay_night_t *night, const cardpay_sale_t *sale, int64_t direction) {
    count_step(&night->not_counted, direction);
    night->not_counted_cents += direction * sale->amount_cents;
}

static void tally(cardpay_night_t *night, const cardpay_sale_t *sale, int64_t direction) {
    if (!cardpay_counted(sale)) {
        tally_not_counted(night, sale, direction);
    } else if ((sale->flags & CARDPAY_FLAG_TILL) != 0) {
        tally_till(night, sale, direction);
    } else {
        tally_other_source(night, sale, direction);
    }
}

void cardpay_tally_add(cardpay_night_t *night, const cardpay_sale_t *sale) {
    tally(night, sale, 1);
}

void cardpay_tally_remove(cardpay_night_t *night, const cardpay_sale_t *sale) {
    tally(night, sale, -1);
}
