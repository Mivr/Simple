#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/money/sales/sales.h"
#include "tools/convert/money/src/money_convert_internal.h"

static const char SELECTOR[] = "money.sales_shared";
static const char NO_PART[] = "sales_shared";

_Static_assert(sizeof(sales_figures) == MONEY_FIGURES_BYTES + MONEY_FIGURE_HOURS * MONEY_HOUR_BYTES,
               "the figures are the fixed part and its hours");

static const money_sales_shared_sales *sales_part(const evreplay *replay) {
    uint32_t bytes = 0;
    uint16_t selector = evreplay_selector(replay, MONEY_CONVERT_SYSTEM, SELECTOR);
    const void *state;
    if (selector == EVPLAN_NONE) return NULL;
    state = evreplay_state(replay, MONEY_CONVERT_SYSTEM, selector, &bytes);
    return bytes == sizeof(money_sales_shared_sales) ? state : NULL;
}

static convert_rc write_night(money_convert *money, const money_sales_shared_sales *part, uint32_t index, convert *frame) {
    sales_figures figures;
    int32_t night = (int32_t)index + MONEY_NIGHT_MIN;
    money_convert_out out = {MONEY_SALES_NIGHT_FIGURES, sizeof figures, CONVERT_TIME_EXACT, 0, 0};
    if (!sales_night_figures_of(part, night, &figures)) return CONVERT_OK;
    out.when = money->nights.time_us[index];
    memcpy(money->payload, &figures, sizeof figures);
    return money_convert_emit(money, frame, &out);
}

convert_rc money_convert_figures(void *context, const evreplay *replay, convert *frame) {
    money_convert *money = context;
    const money_sales_shared_sales *part;
    convert_rc result = CONVERT_OK;
    if (money->nights.count == 0) return CONVERT_OK;
    part = sales_part(replay);
    if (part == NULL) return money_convert_stop(frame, MONEY_SALES_NIGHT_FIGURES, NO_PART, money->nights.count);
    for (uint32_t index = 0; index < MONEY_CONVERT_NIGHTS && result == CONVERT_OK; index++) {
        if (money->nights.touched[index] != 0) result = write_night(money, part, index, frame);
    }
    return result;
}
