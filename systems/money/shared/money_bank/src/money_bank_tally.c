#include <stdint.h>

#include "systems/money/shared/money_bank/src/money_bank_part.h"

static void step_count(uint32_t *counter, int64_t direction) {
    if (direction > 0 && *counter < UINT32_MAX) (*counter)++;
    if (direction < 0 && *counter > 0) (*counter)--;
}

static void step_total(int64_t *total, int64_t delta) {
    if (delta > 0 && *total > INT64_MAX - delta) *total = INT64_MAX;
    else if (delta < 0 && *total < INT64_MIN - delta) *total = INT64_MIN;
    else *total += delta;
}

static void tally_till(money_bank_night *night, const bank_cardpay_sale *sale, int64_t direction) {
    step_count(&night->sales, direction);
    step_total(&night->amount_cents, direction * sale->amount_cents);
    step_total(&night->tip_cents, direction * sale->tip_cents);
    step_total(&night->commission_cents, direction * sale->commission_cents);
}

static void tally_other_source(money_bank_night *night, const bank_cardpay_sale *sale, int64_t direction) {
    step_count(&night->other_sales, direction);
    step_total(&night->other_cents, direction * sale->amount_cents);
    step_total(&night->commission_cents, direction * sale->commission_cents);
}

static void tally_not_counted(money_bank_night *night, const bank_cardpay_sale *sale, int64_t direction) {
    step_count(&night->not_counted, direction);
    step_total(&night->not_counted_cents, direction * sale->amount_cents);
}

static void tally(money_bank_night *night, const bank_cardpay_sale *sale, int64_t direction) {
    if (!money_bank_sale_counted(sale)) tally_not_counted(night, sale, direction);
    else if ((sale->flags & BANK_SALE_TILL) != 0) tally_till(night, sale, direction);
    else tally_other_source(night, sale, direction);
}

void money_bank_tally_add(money_bank_night *night, const bank_cardpay_sale *sale) {
    tally(night, sale, 1);
}

void money_bank_tally_remove(money_bank_night *night, const bank_cardpay_sale *sale) {
    tally(night, sale, -1);
}
