#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/contracts/src/contracts_glue.h"

enum {
    NIGHT_STARTS_S = 79200,
    NIGHT_ENDS_S = 21600,
    NIGHT_CONVERT_MINUTES = 240,
    NIGHT_DIVISOR = 7,
    MONTHS_PER_YEAR = 12,
    SATURDAY = 5
};

static int64_t overlap_seconds(int64_t start_utc, int64_t end_utc, int64_t from_utc, int64_t to_utc) {
    int64_t low = start_utc > from_utc ? start_utc : from_utc;
    int64_t high = end_utc < to_utc ? end_utc : to_utc;
    return high > low ? high - low : 0;
}

static int64_t night_seconds(int64_t start_utc, int64_t end_utc) {
    int32_t first = eutime_local_day(start_utc, CONTRACTS_UTC_OFFSET_S) - 1;
    int32_t last = eutime_local_day(end_utc, CONTRACTS_UTC_OFFSET_S);
    int64_t total = 0;
    for (int32_t day = first; day <= last; day++) {
        int64_t from_utc = eutime_local_to_utc(day, NIGHT_STARTS_S, CONTRACTS_UTC_OFFSET_S);
        int64_t to_utc = eutime_local_to_utc(day + 1, NIGHT_ENDS_S, CONTRACTS_UTC_OFFSET_S);
        total += overlap_seconds(start_utc, end_utc, from_utc, to_utc);
    }
    return total;
}

static bool length_ok(int64_t start_utc, int64_t end_utc) {
    if (end_utc <= start_utc || start_utc < 0) return false;
    return end_utc - start_utc <= (int64_t)CONTRACTS_SHIFT_MAX_MINUTES * CONTRACTS_MINUTE_S;
}

bool contracts_shift_minutes(int64_t start_utc, int64_t end_utc, uint8_t break_minutes, contracts_minutes *result) {
    int32_t length;
    if (result == NULL) return false;
    memset(result, 0, sizeof *result);
    if (!length_ok(start_utc, end_utc) || break_minutes > STAFF_BREAK_MAX) return false;
    length = (int32_t)((end_utc - start_utc) / CONTRACTS_MINUTE_S);
    result->worked = length > CONTRACTS_BREAK_AFTER_MINUTES ? length - break_minutes : length;
    result->night = (int32_t)(night_seconds(start_utc, end_utc) / CONTRACTS_MINUTE_S);
    if (result->night > result->worked) result->night = result->worked;
    result->converted = result->worked;
    if (result->night >= NIGHT_CONVERT_MINUTES) result->converted += (result->night + NIGHT_DIVISOR / 2) / NIGHT_DIVISOR;
    return true;
}

static bool working_day(int32_t day) {
    return eutime_weekday(day) < SATURDAY && !contracts_public_holiday(day);
}

int32_t contracts_norm_minutes(const staff_contract *contract, int32_t from_day, int32_t to_day) {
    int32_t first;
    int32_t last;
    int32_t days = 0;
    if (contract == NULL || !contracts_day_ok(from_day) || !contracts_day_ok(to_day)) return 0;
    first = from_day > contract->start_day ? from_day : contract->start_day;
    last = to_day < contracts_last_day(contract) ? to_day : contracts_last_day(contract);
    for (int32_t day = first; day <= last; day++) {
        if (working_day(day)) days++;
    }
    return days * (int32_t)contract->daily_minutes;
}

static int32_t month_index(int32_t day) {
    int32_t year;
    int32_t month;
    int32_t day_of_month;
    contracts_civil_of(day, &year, &month, &day_of_month);
    return year * MONTHS_PER_YEAR + month - 1;
}

static int32_t first_of_month_index(int32_t index) {
    return contracts_civil_day(index / MONTHS_PER_YEAR, index % MONTHS_PER_YEAR + 1, 1);
}

static void summarised_period(const staff_contract *contract, int32_t day, contracts_range *result) {
    int32_t start = month_index(contract->period_start_day);
    int32_t step = contract->reference_months;
    int32_t first = start + (month_index(day) - start) / step * step;
    result->from_day = first_of_month_index(first);
    result->to_day = first_of_month_index(first + step) - 1;
}

bool contracts_period(const staff_contract *contract, int32_t day, contracts_range *result) {
    if (contract == NULL || result == NULL || !contracts_day_ok(day)) return false;
    if (contracts_summarised_on(contract, day)) {
        summarised_period(contract, day, result);
        return true;
    }
    result->from_day = eutime_week_monday(day);
    result->to_day = result->from_day + CONTRACTS_WEEK_DAYS - 1;
    return true;
}
