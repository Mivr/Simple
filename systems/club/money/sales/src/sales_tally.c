#include "systems/club/money/sales/src/sales_internal.h"

static void count_step(uint32_t *counter, int64_t direction) {
    if (direction > 0 && *counter < UINT32_MAX) (*counter)++;
    if (direction < 0 && *counter > 0) (*counter)--;
}

static int64_t *register_column(sales_night_t *night, uint8_t reg) {
    if (reg == SALES_REG_DOOR) return &night->door_cents;
    if (reg == SALES_REG_BAR) return &night->bar_cents;
    return &night->other_reg_cents;
}

static int64_t payments_of(const sales_kept_t *kept) {
    return (int64_t)kept->cash_cents + kept->card_cents + kept->other_cents;
}

static int64_t sign_of(const sales_kept_t *kept) {
    return kept->kind == SALES_KIND_REFUND ? -1 : 1;
}

static void tally_complete(sales_night_t *night, const sales_kept_t *kept, int64_t direction) {
    int64_t scale = direction * sign_of(kept);
    count_step(kept->kind == SALES_KIND_REFUND ? &night->refunds : &night->receipts, direction);
    *register_column(night, kept->reg) += scale * (payments_of(kept) - kept->tip_cents);
    night->cash_cents += scale * kept->cash_cents;
    night->card_cents += scale * kept->card_cents;
    night->other_pay_cents += scale * kept->other_cents;
    night->tip_cents += scale * kept->tip_cents;
    sales_tally_time(night, kept, direction);
}

static void tally_open(sales_night_t *night, const sales_kept_t *kept, int64_t direction) {
    count_step(&night->open, direction);
    night->open_cents += direction * sign_of(kept) * payments_of(kept);
}

static void tally(sales_night_t *night, const sales_kept_t *kept, int64_t direction) {
    switch (kept->status) {
    case SALES_STATUS_COMPLETE: tally_complete(night, kept, direction); break;
    case SALES_STATUS_OPEN: tally_open(night, kept, direction); break;
    case SALES_STATUS_VOID: count_step(&night->voided, direction); break;
    default: break;
    }
}

void sales_tally_add(sales_night_t *night, const sales_kept_t *kept) {
    tally(night, kept, 1);
}

void sales_tally_remove(sales_night_t *night, const sales_kept_t *kept) {
    tally(night, kept, -1);
}
