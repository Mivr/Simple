#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/money/view_money/src/view_money_glue.h"

enum {
    SECONDS_PER_DAY = 86400,
    SECONDS_PER_HOUR = 3600,
    SECONDS_PER_MINUTE = 60,
    LAST_DAY = 84005,
    TIME_BYTES = 16,
    SCALE_LIMIT_BITS = 53,
    WEEKDAY_SHORT = 3
};

static const char *const weekday_names[7] = {"Thursday", "Friday", "Saturday", "Sunday",
                                             "Monday",   "Tuesday", "Wednesday"};

int64_t view_money_seconds_of(int64_t time_us) {
    const int64_t microseconds = 1000000;
    if (time_us == INT64_MIN) return 0;
    return time_us / microseconds;
}

int64_t view_money_add(int64_t left, int64_t right) {
    if (right > 0 && left > INT64_MAX - right) return INT64_MAX;
    if (right < 0 && left < INT64_MIN - right) return INT64_MIN;
    return left + right;
}

int64_t view_money_subtract(int64_t left, int64_t right) {
    if (right < 0 && left > INT64_MAX + right) return INT64_MAX;
    if (right > 0 && left < INT64_MIN + right) return INT64_MIN;
    return left - right;
}

void view_money_put_cents(rows *builder, int64_t cents) {
    rows_cents(builder, VIEW_MONEY_KEY_AMOUNT, cents);
}

void view_money_put_signed_cents(rows *builder, int64_t cents) {
    if (cents >= 0) rows_literal(builder, "+");
    rows_cents(builder, VIEW_MONEY_KEY_AMOUNT, cents);
}

static uint64_t magnitude(int64_t value) {
    return value < 0 ? (uint64_t)0 - (uint64_t)value : (uint64_t)value;
}

static uint64_t rounded_tenths(uint64_t part, uint64_t whole) {
    uint64_t quotient;
    uint64_t rest;
    uint64_t tenths;
    while (whole >> SCALE_LIMIT_BITS != 0u) {
        part >>= 1;
        whole >>= 1;
    }
    quotient = part / whole;
    rest = part % whole;
    if (quotient >= UINT64_MAX / 1000u - 1u) return UINT64_MAX / 100u;
    tenths = quotient * 1000u + (rest * 1000u) / whole;
    if (((rest * 1000u) % whole) * 2u >= whole) tenths++;
    return tenths;
}

void view_money_put_percent(rows *builder, int64_t difference, int64_t expected) {
    uint64_t tenths;
    if (expected <= 0) {
        rows_literal(builder, "n/a");
        return;
    }
    tenths = rounded_tenths(magnitude(difference), (uint64_t)expected);
    rows_literal(builder, difference < 0 ? "-" : "+");
    rows_unsigned(builder, VIEW_MONEY_KEY_PERCENT, tenths / 10u);
    rows_literal(builder, ".");
    rows_unsigned(builder, VIEW_MONEY_KEY_PERCENT, tenths % 10u);
    rows_literal(builder, "%");
}

void view_money_put_count(rows *builder, uint64_t count, const char *one, const char *many) {
    rows_unsigned(builder, VIEW_MONEY_KEY_COUNT, count);
    rows_literal(builder, " ");
    rows_literal(builder, count == 1u ? one : many);
}

static int32_t clamped_day(int32_t night) {
    if (night < 0) return 0;
    return night > LAST_DAY ? LAST_DAY : night;
}

void view_money_put_date(rows *builder, int32_t night) {
    char shown[EUTIME_DAY_TEXT_BYTES];
    size_t length = eutime_day_to_text(clamped_day(night), shown, sizeof shown);
    rows_text(builder, VIEW_MONEY_KEY_DATE, (core_str_t){shown, length});
}

void view_money_put_weekday(rows *builder, int32_t night, bool full_name) {
    const char *name = weekday_names[(clamped_day(night) % 7 + 7) % 7];
    rows_text(builder, VIEW_MONEY_KEY_WEEKDAY, (core_str_t){name, full_name ? strlen(name) : WEEKDAY_SHORT});
}

static void put_two_digits(char *place, int64_t value) {
    place[0] = (char)('0' + (value / 10) % 10);
    place[1] = (char)('0' + value % 10);
}

void view_money_put_local_time(rows *builder, int64_t utc) {
    int64_t last = (int64_t)LAST_DAY * SECONDS_PER_DAY;
    int64_t clamped = utc < 0 ? 0 : (utc > last ? last : utc);
    int32_t day = eutime_local_day(clamped, MONEY_VENUE_UTC_OFFSET_S);
    int64_t second = clamped + eutime_offset_s(clamped, MONEY_VENUE_UTC_OFFSET_S) - (int64_t)day * SECONDS_PER_DAY;
    char shown[TIME_BYTES];
    size_t length = eutime_day_to_text(day, shown, EUTIME_DAY_TEXT_BYTES);
    shown[length] = ' ';
    put_two_digits(shown + length + 1, second / SECONDS_PER_HOUR);
    shown[length + 3] = ':';
    put_two_digits(shown + length + 4, (second % SECONDS_PER_HOUR) / SECONDS_PER_MINUTE);
    rows_text(builder, VIEW_MONEY_KEY_TIME, (core_str_t){shown, length + 6});
}

void view_money_put_uuid(rows *builder, const uint8_t identity[16]) {
    static const char digits[] = "0123456789abcdef";
    char shown[VIEW_MONEY_UUID_BYTES];
    size_t length = 0;
    for (size_t index = 0; index < 16; index++) {
        if (index == 4 || index == 6 || index == 8 || index == 10) shown[length++] = '-';
        shown[length++] = digits[identity[index] >> 4];
        shown[length++] = digits[identity[index] & 15u];
    }
    rows_text(builder, VIEW_MONEY_KEY_ID, (core_str_t){shown, length});
}

void view_money_put_event_name(rows *builder, const money_venue_event *event) {
    size_t length = 0;
    while (length < VIEW_MONEY_NAME_BYTES && event->name[length] != '\0') length++;
    if (length == 0) {
        rows_literal(builder, "(no name)");
        return;
    }
    rows_text(builder, VIEW_MONEY_KEY_NAME, (core_str_t){event->name, length});
}
