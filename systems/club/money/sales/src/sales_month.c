#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/money/sales/src/sales_internal.h"

static bool is_month_first(int32_t day) {
    return eutime_month_first(day) != 0 && eutime_month_first(day) == day;
}

static void add_split(sales_month_t *out, const sales_split_t *split) {
    out->cash_cents += split->cash_cents;
    out->card_cents += split->card_cents;
    out->other_cents += split->other_cents;
    out->tip_cents += split->tip_cents;
    out->refund_cents += split->refund_cents;
}

static void add_night(sales_month_t *out, const sales_night_t *night, uint32_t row, int32_t month_first,
                      int32_t month_next) {
    if (night->night >= month_first) add_split(out, &night->split[row][SALES_PART_START_DAY]);
    if (night->night <= month_next - 2) add_split(out, &night->split[row][SALES_PART_AFTER_MIDNIGHT]);
    out->nights++;
}

bool sales_month_register(const sales_slice_t *s, uint8_t reg, int32_t month_first, sales_month_t *out) {
    int32_t month_next;
    uint32_t at, used, row;
    if (out != NULL) memset(out, 0, sizeof *out);
    if (s == NULL || out == NULL || !sales_split_register(reg) || !is_month_first(month_first)) return false;
    month_next = eutime_month_next(month_first);
    used = sales_nights_used(s);
    row = sales_split_row(reg);
    for (at = sales_night_lower_bound(s, month_first - 1); at < used && s->nights[at].night < month_next; at++) {
        add_night(out, &s->nights[at], row, month_first, month_next);
    }
    return true;
}

bool sales_night_hours(const sales_slice_t *s, int32_t night, uint8_t reg, sales_hour_t out[24]) {
    uint32_t at;
    if (out != NULL) memset(out, 0, sizeof(sales_hour_t) * SALES_NIGHT_HOURS);
    if (s == NULL || out == NULL || !sales_split_register(reg) || !sales_night_in_range(night)) return false;
    at = sales_night_index(s, night);
    if (at == SALES_NIGHT_ABSENT) return true;
    memcpy(out, s->nights[at].hours[sales_split_row(reg)], sizeof(sales_hour_t) * SALES_NIGHT_HOURS);
    return true;
}
