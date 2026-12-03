#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/shared/money_sales_shared/src/money_sales_shared_part.h"

static bool is_month_first(int32_t day) {
    return eutime_month_first(day) != 0 && eutime_month_first(day) == day;
}

static void add_split(money_sales_shared_month *total, const money_sales_shared_split *split) {
    money_sales_shared_add_cents(&total->cash_cents, split->cash_cents);
    money_sales_shared_add_cents(&total->card_cents, split->card_cents);
    money_sales_shared_add_cents(&total->other_cents, split->other_cents);
    money_sales_shared_add_cents(&total->tip_cents, split->tip_cents);
    money_sales_shared_add_cents(&total->refund_cents, split->refund_cents);
}

static void add_night(money_sales_shared_month *total, const money_sales_shared_night *night, uint32_t lane,
                      const money_sales_shared_range *month) {
    if (night->night >= month->first_night) add_split(total, &night->split[lane][MONEY_SALES_SHARED_PART_START_DAY]);
    if (night->night <= month->last_night - 1) add_split(total, &night->split[lane][MONEY_SALES_SHARED_PART_AFTER_MIDNIGHT]);
    if (total->nights < UINT32_MAX) total->nights++;
}

bool money_sales_shared_month_register(const money_sales_shared_sales *state, uint8_t lane_register, int32_t month_first,
                                       money_sales_shared_month *total) {
    money_sales_shared_range month;
    uint32_t used;
    if (total != NULL) memset(total, 0, sizeof *total);
    if (state == NULL || total == NULL || !money_sales_shared_lane_valid(lane_register) || !is_month_first(month_first)) {
        return false;
    }
    month = (money_sales_shared_range){.first_night = month_first, .last_night = eutime_month_next(month_first) - 1};
    used = money_sales_shared_nights_used(state);
    for (uint32_t position = money_sales_shared_night_lower(state, month_first - 1);
         position < used && state->nights[position].night <= month.last_night; position++) {
        add_night(total, &state->nights[position], money_sales_shared_lane_of(lane_register), &month);
    }
    return true;
}

bool money_sales_shared_night_hours(const money_sales_shared_sales *state, int32_t night, uint8_t lane_register,
                                    money_sales_hour total[MONEY_SALES_SHARED_HOURS]) {
    uint32_t position;
    if (total != NULL) memset(total, 0, sizeof(money_sales_hour) * MONEY_SALES_SHARED_HOURS);
    if (state == NULL || total == NULL || !money_sales_shared_lane_valid(lane_register)) return false;
    if (!money_sales_shared_night_valid(night)) return false;
    position = money_sales_shared_night_index(state, night);
    if (position == MONEY_SALES_SHARED_NIGHT_ABSENT) return true;
    memcpy(total, state->nights[position].hours[money_sales_shared_lane_of(lane_register)],
           sizeof(money_sales_hour) * MONEY_SALES_SHARED_HOURS);
    return true;
}
