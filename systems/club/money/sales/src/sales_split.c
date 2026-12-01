#include "lib/fmt/eutime/eutime.h"
#include "systems/club/money/sales/src/sales_internal.h"

enum { SECONDS_PER_HOUR = 3600, LAST_HOUR = SALES_NIGHT_HOURS - 1 };

bool sales_split_register(uint8_t reg) {
    return reg == SALES_REG_DOOR || reg == SALES_REG_BAR;
}

uint32_t sales_split_row(uint8_t reg) {
    return reg == SALES_REG_DOOR ? SALES_SPLIT_DOOR : SALES_SPLIT_BAR;
}

static uint32_t part_of(const sales_kept_t *kept) {
    bool after_midnight = eutime_local_day(kept->complete_utc, CLUB_UTC_OFFSET_S) > kept->night;
    return after_midnight ? SALES_PART_AFTER_MIDNIGHT : SALES_PART_START_DAY;
}

static uint32_t hour_of(const sales_kept_t *kept) {
    int64_t elapsed = kept->complete_utc - eutime_night_start_utc(kept->night, CLUB_UTC_OFFSET_S);
    int64_t hour = elapsed / SECONDS_PER_HOUR;
    if (hour < 0) return 0;
    return hour > LAST_HOUR ? LAST_HOUR : (uint32_t)hour;
}

static void step_receipts(uint16_t *receipts, int64_t direction) {
    if (direction > 0 && *receipts < UINT16_MAX) (*receipts)++;
    if (direction < 0 && *receipts > 0) (*receipts)--;
}

static void add_wrapping(int32_t *cents, int64_t delta) {
    *cents = (int32_t)((uint32_t)*cents + (uint32_t)delta);
}

static int64_t payments_of(const sales_kept_t *kept) {
    return (int64_t)kept->cash_cents + kept->card_cents + kept->other_cents;
}

static void tally_split(sales_split_t *split, const sales_kept_t *kept, int64_t direction) {
    bool refund = kept->kind == SALES_KIND_REFUND;
    int64_t scale = refund ? -direction : direction;
    split->cash_cents += scale * kept->cash_cents;
    split->card_cents += scale * kept->card_cents;
    split->other_cents += scale * kept->other_cents;
    split->tip_cents += scale * kept->tip_cents;
    if (refund) split->refund_cents += direction * payments_of(kept);
}

static void tally_hour(sales_hour_t *hour, const sales_kept_t *kept, int64_t direction) {
    bool refund = kept->kind == SALES_KIND_REFUND;
    int64_t income = payments_of(kept) - kept->tip_cents;
    if (!refund) step_receipts(&hour->receipts, direction);
    add_wrapping(&hour->cents, (refund ? -direction : direction) * income);
}

void sales_tally_time(sales_night_t *night, const sales_kept_t *kept, int64_t direction) {
    uint32_t row;
    if (!sales_split_register(kept->reg) || kept->complete_utc <= 0) return;
    row = sales_split_row(kept->reg);
    tally_split(&night->split[row][part_of(kept)], kept, direction);
    tally_hour(&night->hours[row][hour_of(kept)], kept, direction);
}
