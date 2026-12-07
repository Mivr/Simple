#include "tools/loggen/src/loggen_internal.h"

enum { DAY_END_TICKS = 600, DAY_MID_TICKS = 5, DAY_UNIT_COUNT = 10 };

static const loggen_unit_fn day_units[DAY_UNIT_COUNT] = {
    loggen_unit_people,   loggen_unit_cash,   loggen_unit_reservations, loggen_unit_feedback, loggen_unit_money,
    loggen_unit_invoices, loggen_unit_books,  loggen_unit_monthend,     loggen_unit_shop,     loggen_unit_staff,
};

static bool unit_selected(const loggen_t *gen, uint32_t unit) {
    return gen->config.stages == LOGGEN_ALL_STAGES || ((gen->config.stages >> unit) & 1u) != 0;
}

void loggen_day_units(loggen_t *gen, uint32_t day) {
    loggen_at(gen, LOGGEN_START_CLOCK + (int64_t)day * LOGGEN_DAY_SECONDS);
    for (uint32_t unit = 0; unit < DAY_UNIT_COUNT; unit++) {
        if (unit_selected(gen, unit)) {
            day_units[unit](gen, day);
        }
    }
    loggen_ticks(gen, DAY_END_TICKS);
}
