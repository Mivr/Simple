#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/d1/d1_text/d1_text.h"

enum {
    DAY_BYTES = 10, CLOCK_AT = 11, SECONDS_END = 19, KEY_BYTES = 23, FRACTION_MAX = 6, MS_DIGITS = 3, HOUR_MAX = 23,
    MINUTE_MAX = 59, ARRIVAL_BYTES = 5, S_PER_HOUR = 3600, S_PER_MIN = 60, MIN_PER_HOUR = 60, MS_PER_S = 1000,
    DECIMAL = 10, HUNDRED = 100, NOT_DIGIT = 10, ARRIVAL_HOUR_MAX = 2, ARRIVAL_MINUTE_MAX = 5
};

static const int64_t ms_per_day = 86400000;
static const char utc_zone[] = "+00:00";
static const char decimal_digits[DECIMAL + 1] = "0123456789";

static uint8_t digit_value(char byte) {
    for (uint8_t place = 0; place < DECIMAL; place++) {
        if (decimal_digits[place] == byte) return place;
    }
    return NOT_DIGIT;
}

static bool is_digit(char byte) { return digit_value(byte) != NOT_DIGIT; }

static bool two_digits(const char *text, int most, int *value) {
    if (!is_digit(text[0]) || !is_digit(text[1])) return false;
    *value = digit_value(text[0]) * DECIMAL + digit_value(text[1]);
    return *value <= most;
}

static bool clock_ms(const char *text, int64_t *millis) {
    int hour, minute, second;
    if (text[2] != ':' || text[5] != ':') return false;
    if (!two_digits(text, HOUR_MAX, &hour) || !two_digits(text + 3, MINUTE_MAX, &minute)) return false;
    if (!two_digits(text + 6, MINUTE_MAX, &second)) return false;
    *millis = ((int64_t)hour * S_PER_HOUR + (int64_t)minute * S_PER_MIN + second) * MS_PER_S;
    return true;
}

static bool day_clock_ms(core_str_t text, int64_t *millis) {
    int32_t day;
    int64_t clock;
    if (text.ptr == NULL || text.len < SECONDS_END || text.ptr[DAY_BYTES] != 'T') return false;
    if (!eutime_day_from_text((core_str_t){text.ptr, DAY_BYTES}, &day)) return false;
    if (!clock_ms(text.ptr + CLOCK_AT, &clock)) return false;
    *millis = (int64_t)day * ms_per_day + clock;
    return true;
}

static bool fraction_ms(core_str_t rest, size_t *used, int64_t *millis) {
    size_t digits = 0;
    int64_t value = 0, scale = HUNDRED;
    *used = 0;
    *millis = 0;
    if (rest.len == 0 || rest.ptr[0] != '.') return true;
    while (1 + digits < rest.len && is_digit(rest.ptr[1 + digits])) {
        if (digits < MS_DIGITS) value += digit_value(rest.ptr[1 + digits]) * scale;
        scale /= DECIMAL;
        digits++;
    }
    if (digits == 0 || digits > FRACTION_MAX) return false;
    *used = 1 + digits;
    *millis = value;
    return true;
}

static bool zone_is_utc(core_str_t zone) {
    if (zone.len == 1) return zone.ptr[0] == 'Z';
    return zone.len == sizeof utc_zone - 1 && memcmp(zone.ptr, utc_zone, zone.len) == 0;
}

bool d1_text_time_ms(core_str_t text, int64_t *millis) {
    int64_t whole, part;
    size_t used;
    core_str_t rest;
    if (!day_clock_ms(text, &whole)) return false;
    rest = (core_str_t){text.ptr + SECONDS_END, text.len - SECONDS_END};
    if (!fraction_ms(rest, &used, &part)) return false;
    if (!zone_is_utc((core_str_t){rest.ptr + used, rest.len - used})) return false;
    *millis = whole + part;
    return true;
}

bool d1_text_key_ms(core_str_t text, int64_t *millis) {
    int64_t whole, part;
    size_t used;
    if (text.len != KEY_BYTES || !day_clock_ms(text, &whole)) return false;
    if (!fraction_ms((core_str_t){text.ptr + SECONDS_END, KEY_BYTES - SECONDS_END}, &used, &part)) return false;
    if (used != KEY_BYTES - SECONDS_END) return false;
    *millis = whole + part;
    return true;
}

bool d1_text_arrival(core_str_t text, uint16_t *minutes) {
    const char *place = text.ptr;
    uint16_t hours, rest;
    if (place == NULL || text.len != ARRIVAL_BYTES || place[2] != ':') return false;
    if (digit_value(place[0]) > ARRIVAL_HOUR_MAX || !is_digit(place[1]) || digit_value(place[3]) > ARRIVAL_MINUTE_MAX ||
        !is_digit(place[4])) {
        return false;
    }
    hours = digit_value(place[0]) * DECIMAL + digit_value(place[1]);
    rest = digit_value(place[3]) * DECIMAL + digit_value(place[4]);
    *minutes = hours * MIN_PER_HOUR + rest;
    return true;
}
