#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/shared/money_sales_shared/src/money_sales_shared_part.h"

enum { SECONDS_PER_HOUR = 3600, LAST_HOUR = MONEY_SALES_SHARED_HOURS - 1 };

void money_sales_shared_count(uint32_t *counter) {
    if (*counter < UINT32_MAX) (*counter)++;
}

void money_sales_shared_add_cents(int64_t *column, int64_t delta) {
    if (delta > 0 && *column > INT64_MAX - delta) {
        *column = INT64_MAX;
    } else if (delta < 0 && *column < INT64_MIN - delta) {
        *column = INT64_MIN;
    } else {
        *column += delta;
    }
}

money_sales_shared_kept money_sales_shared_kept_of(const money_sales_receipt *receipt) {
    money_sales_shared_kept kept;
    memset(&kept, 0, sizeof kept);
    kept.receipt = receipt->receipt;
    kept.night = receipt->night;
    kept.complete_utc = receipt->status == MONEY_RECEIPT_COMPLETE ? receipt->complete_utc : 0;
    kept.cash_cents = receipt->cash_cents;
    kept.card_cents = receipt->card_cents;
    kept.other_cents = receipt->other_cents;
    kept.tip_cents = receipt->tip_cents;
    kept.reg = receipt->reg;
    kept.status = receipt->status;
    kept.kind = receipt->kind;
    return kept;
}

static void step_counter(uint32_t *counter, int64_t direction) {
    if (direction > 0) money_sales_shared_count(counter);
    if (direction < 0 && *counter > 0) (*counter)--;
}

static int64_t *register_column(money_sales_shared_night *night, uint8_t reg) {
    if (reg == MONEY_REG_DOOR) return &night->door_cents;
    if (reg == MONEY_REG_BAR) return &night->bar_cents;
    return &night->other_reg_cents;
}

static int64_t payments_of(const money_sales_shared_kept *kept) {
    return (int64_t)kept->cash_cents + kept->card_cents + kept->other_cents;
}

static int64_t sign_of(const money_sales_shared_kept *kept) {
    return kept->kind == MONEY_RECEIPT_REFUND ? -1 : 1;
}

static uint32_t part_of(const money_sales_shared_kept *kept) {
    int32_t day = eutime_local_day(kept->complete_utc, MONEY_SALES_SHARED_UTC_OFFSET_S);
    return day > kept->night ? MONEY_SALES_SHARED_PART_AFTER_MIDNIGHT : MONEY_SALES_SHARED_PART_START_DAY;
}

static uint32_t hour_of(const money_sales_shared_kept *kept) {
    int64_t start = eutime_night_start_utc(kept->night, MONEY_SALES_SHARED_UTC_OFFSET_S);
    int64_t hour;
    if (kept->complete_utc <= start) return 0;
    hour = (kept->complete_utc - start) / SECONDS_PER_HOUR;
    return hour > LAST_HOUR ? LAST_HOUR : (uint32_t)hour;
}

static void tally_split(money_sales_shared_split *split, const money_sales_shared_kept *kept, int64_t direction) {
    bool refund = kept->kind == MONEY_RECEIPT_REFUND;
    int64_t scale = refund ? -direction : direction;
    money_sales_shared_add_cents(&split->cash_cents, scale * kept->cash_cents);
    money_sales_shared_add_cents(&split->card_cents, scale * kept->card_cents);
    money_sales_shared_add_cents(&split->other_cents, scale * kept->other_cents);
    money_sales_shared_add_cents(&split->tip_cents, scale * kept->tip_cents);
    if (refund) money_sales_shared_add_cents(&split->refund_cents, direction * payments_of(kept));
}

static void tally_hour(money_sales_hour *hour, const money_sales_shared_kept *kept, int64_t direction) {
    bool refund = kept->kind == MONEY_RECEIPT_REFUND;
    int64_t income = payments_of(kept) - kept->tip_cents;
    int64_t delta = (refund ? -direction : direction) * income;
    if (!refund && direction > 0 && hour->receipts < UINT16_MAX) hour->receipts++;
    if (!refund && direction < 0 && hour->receipts > 0) hour->receipts--;
    hour->cents = (int32_t)((uint32_t)hour->cents + (uint32_t)delta);
}

static void tally_time(money_sales_shared_night *night, const money_sales_shared_kept *kept, int64_t direction) {
    uint32_t lane;
    if (!money_sales_shared_lane_valid(kept->reg) || kept->complete_utc <= 0) return;
    lane = money_sales_shared_lane_of(kept->reg);
    tally_split(&night->split[lane][part_of(kept)], kept, direction);
    tally_hour(&night->hours[lane][hour_of(kept)], kept, direction);
}

static void tally_complete(money_sales_shared_night *night, const money_sales_shared_kept *kept, int64_t direction) {
    int64_t scale = direction * sign_of(kept);
    step_counter(kept->kind == MONEY_RECEIPT_REFUND ? &night->refunds : &night->receipts, direction);
    money_sales_shared_add_cents(register_column(night, kept->reg), scale * (payments_of(kept) - kept->tip_cents));
    money_sales_shared_add_cents(&night->cash_cents, scale * kept->cash_cents);
    money_sales_shared_add_cents(&night->card_cents, scale * kept->card_cents);
    money_sales_shared_add_cents(&night->other_pay_cents, scale * kept->other_cents);
    money_sales_shared_add_cents(&night->tip_cents, scale * kept->tip_cents);
    tally_time(night, kept, direction);
}

static void tally_open(money_sales_shared_night *night, const money_sales_shared_kept *kept, int64_t direction) {
    step_counter(&night->open, direction);
    money_sales_shared_add_cents(&night->open_cents, direction * sign_of(kept) * payments_of(kept));
}

static void tally(money_sales_shared_night *night, const money_sales_shared_kept *kept, int64_t direction) {
    switch (kept->status) {
    case MONEY_RECEIPT_COMPLETE: tally_complete(night, kept, direction); break;
    case MONEY_RECEIPT_OPEN: tally_open(night, kept, direction); break;
    case MONEY_RECEIPT_VOID: step_counter(&night->voided, direction); break;
    default: break;
    }
}

void money_sales_shared_tally_add(money_sales_shared_night *night, const money_sales_shared_kept *kept) {
    tally(night, kept, 1);
}

void money_sales_shared_tally_remove(money_sales_shared_night *night, const money_sales_shared_kept *kept) {
    tally(night, kept, -1);
}
