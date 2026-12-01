#include "systems/club/staff/contracts/src/contracts_internal.h"

enum {
    DAYS_FROM_YEAR_ZERO_TO_1970 = 719468,
    DAYS_PER_ERA = 146097,
    YEARS_PER_ERA = 400,
    DAYS_PER_YEAR = 365,
    MONTH_SHIFT_SPRING = 3,
    MONTH_SHIFT_WINTER = 9,
    MONTH_CYCLE_DAYS = 153,
    MONTH_CYCLE_MONTHS = 5,
    LEAP_EVERY = 4,
    CENTURY_YEARS = 100,
    ERA_LAST_DOE = 146096,
    FOUR_YEAR_DAYS = 1460,
    CENTURY_DAYS = 36524,
    LAST_SHIFTED_MONTH = 10,
    FEBRUARY = 2
};

int32_t contracts_civil_day(int32_t year, int32_t month, int32_t day_of_month) {
    int32_t shifted_year = month <= FEBRUARY ? year - 1 : year;
    int32_t era = shifted_year / YEARS_PER_ERA;
    int32_t year_of_era = shifted_year - era * YEARS_PER_ERA;
    int32_t shifted_month = month > FEBRUARY ? month - MONTH_SHIFT_SPRING : month + MONTH_SHIFT_WINTER;
    int32_t day_of_year = (MONTH_CYCLE_DAYS * shifted_month + 2) / MONTH_CYCLE_MONTHS + day_of_month - 1;
    int32_t day_of_era = year_of_era * DAYS_PER_YEAR + year_of_era / LEAP_EVERY - year_of_era / CENTURY_YEARS +
                         day_of_year;
    return era * DAYS_PER_ERA + day_of_era - DAYS_FROM_YEAR_ZERO_TO_1970;
}

void contracts_civil_of(int32_t day, int32_t *year, int32_t *month, int32_t *day_of_month) {
    int32_t shifted = day + DAYS_FROM_YEAR_ZERO_TO_1970;
    int32_t era = shifted / DAYS_PER_ERA;
    int32_t day_of_era = shifted - era * DAYS_PER_ERA;
    int32_t year_of_era = (day_of_era - day_of_era / FOUR_YEAR_DAYS + day_of_era / CENTURY_DAYS -
                           day_of_era / ERA_LAST_DOE) /
                          DAYS_PER_YEAR;
    int32_t day_of_year = day_of_era - (DAYS_PER_YEAR * year_of_era + year_of_era / LEAP_EVERY -
                                        year_of_era / CENTURY_YEARS);
    int32_t shifted_month = (MONTH_CYCLE_MONTHS * day_of_year + 2) / MONTH_CYCLE_DAYS;
    *day_of_month = day_of_year - (MONTH_CYCLE_DAYS * shifted_month + 2) / MONTH_CYCLE_MONTHS + 1;
    *month = shifted_month < LAST_SHIFTED_MONTH ? shifted_month + MONTH_SHIFT_SPRING
                                                 : shifted_month - MONTH_SHIFT_WINTER;
    *year = year_of_era + era * YEARS_PER_ERA + (*month <= FEBRUARY ? 1 : 0);
}
