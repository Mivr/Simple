#include "lib/view/words/words.h"

#include "lib/fmt/eutime/eutime.h"

enum { SECONDS_DAY = 86400, SECONDS_HOUR = 3600, SECONDS_MINUTE = 60, MINUTES_HOUR = 60, DECIMAL = 10 };

static const int64_t words_days_shown = (int64_t)WORDS_LAST_DAY + 1;

static int64_t words_held(int64_t value, int64_t first, int64_t last) {
    if (value < first) return first;
    return value > last ? last : value;
}

static int32_t words_shown_day(int64_t day) {
    return (int32_t)words_held(day, WORDS_FIRST_DAY, WORDS_LAST_DAY);
}

static void words_two_digits(char *place, int64_t value) {
    place[0] = (char)('0' + value / DECIMAL % DECIMAL);
    place[1] = (char)('0' + value % DECIMAL);
}

static void words_clock_of(char *place, int64_t local) {
    int64_t second = (local % SECONDS_DAY + SECONDS_DAY) % SECONDS_DAY;
    words_two_digits(place, second / SECONDS_HOUR);
    place[2] = ':';
    words_two_digits(place + 3, second % SECONDS_HOUR / SECONDS_MINUTE);
}

size_t words_date_text(int64_t day, char *place, size_t capacity) {
    if (place == NULL || capacity < WORDS_DATE_BYTES) return 0;
    return eutime_day_to_text(words_shown_day(day), place, capacity);
}

size_t words_month_text(int64_t day, char *place, size_t capacity) {
    if (place == NULL || capacity < WORDS_MONTH_BYTES) return 0;
    return eutime_month_to_text(eutime_month_first(words_shown_day(day)), place, capacity);
}

static int64_t words_base(int32_t base_offset_s) {
    return words_held(base_offset_s, -WORDS_BASE_LIMIT_S, WORDS_BASE_LIMIT_S);
}

size_t words_time_text(int64_t utc, int32_t base_offset_s, char *place, size_t capacity) {
    int64_t base = words_base(base_offset_s);
    int64_t held = words_held(utc, base < 0 ? -base : 0, words_days_shown * SECONDS_DAY - 1 - base);
    int64_t local = held + eutime_offset_s(held, (int32_t)base);
    if (place == NULL || capacity < WORDS_TIME_BYTES) return 0;
    if (eutime_day_to_text(words_shown_day(local / SECONDS_DAY), place, capacity) == 0) return 0;
    place[WORDS_DATE_BYTES] = ' ';
    words_clock_of(place + WORDS_DATE_BYTES + 1, local);
    return WORDS_TIME_BYTES;
}

size_t words_clock_text(int64_t utc, int32_t base_offset_s, char *place, size_t capacity) {
    int64_t held = words_held(utc, 0, words_days_shown * SECONDS_DAY - 1);
    if (place == NULL || capacity < WORDS_CLOCK_BYTES) return 0;
    words_clock_of(place, held + eutime_offset_s(held, (int32_t)words_base(base_offset_s)));
    return WORDS_CLOCK_BYTES;
}

void words_put_hours_minutes(rows *builder, uint8_t key, int64_t minutes) {
    uint64_t size = minutes < 0 ? (uint64_t)0 - (uint64_t)minutes : (uint64_t)minutes;
    char digits[2];
    words_two_digits(digits, (int64_t)(size % MINUTES_HOUR));
    if (minutes < 0) rows_literal(builder, "-");
    rows_unsigned(builder, key, size / MINUTES_HOUR);
    rows_literal(builder, ":");
    rows_text(builder, key, (core_str_t){digits, sizeof digits});
}

void words_put_date(rows *builder, uint8_t key, int64_t day) {
    char shown[WORDS_DATE_BYTES];
    rows_text(builder, key, (core_str_t){shown, words_date_text(day, shown, sizeof shown)});
}

void words_put_month(rows *builder, uint8_t key, int64_t day) {
    char shown[WORDS_MONTH_BYTES];
    rows_text(builder, key, (core_str_t){shown, words_month_text(day, shown, sizeof shown)});
}

void words_put_time(rows *builder, uint8_t key, int64_t utc, int32_t base_offset_s) {
    char shown[WORDS_TIME_BYTES];
    rows_text(builder, key, (core_str_t){shown, words_time_text(utc, base_offset_s, shown, sizeof shown)});
}

void words_put_clock(rows *builder, uint8_t key, int64_t utc, int32_t base_offset_s) {
    char shown[WORDS_CLOCK_BYTES];
    rows_text(builder, key, (core_str_t){shown, words_clock_text(utc, base_offset_s, shown, sizeof shown)});
}
