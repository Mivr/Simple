#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/d1/d1wire/src/d1wire_internal.h"

enum {
    DAY_BYTES = 10,
    CLOCK_AT = 11,
    SECONDS_END = 19,
    KEY_BYTES = 23,
    FRACTION_MAX = 6,
    MS_DIGITS = 3,
    HOUR_MAX = 23,
    MINUTE_MAX = 59,
    ARRIVAL_BYTES = 5,
    S_PER_HOUR = 3600,
    S_PER_MIN = 60,
    MIN_PER_HOUR = 60,
    MS_PER_S = 1000,
    DECIMAL = 10,
    HUNDRED = 100,
    LAST_DAY = 84005
};

static const int64_t ms_per_day = 86400000;
static const int64_t s_per_day = 86400;
static const char utc_zone[] = "+00:00";

static bool is_digit(char byte) { return byte >= '0' && byte <= '9'; }

static int digit_value(char byte) { return byte - '0'; }

static bool two_digits(const char *text, int max, int *value) {
    if (!is_digit(text[0]) || !is_digit(text[1])) return false;
    *value = digit_value(text[0]) * DECIMAL + digit_value(text[1]);
    return *value <= max;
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

bool d1wire_time_ms(core_str_t text, int64_t *millis) {
    int64_t whole, part;
    size_t used;
    core_str_t rest;
    if (millis == NULL || !day_clock_ms(text, &whole)) return false;
    rest = (core_str_t){text.ptr + SECONDS_END, text.len - SECONDS_END};
    if (!fraction_ms(rest, &used, &part)) return false;
    if (!zone_is_utc((core_str_t){rest.ptr + used, rest.len - used})) return false;
    *millis = whole + part;
    return true;
}

bool d1wire_key_ms(core_str_t text, int64_t *millis) {
    int64_t whole, part;
    size_t used;
    if (millis == NULL || text.len != KEY_BYTES || !day_clock_ms(text, &whole)) return false;
    if (!fraction_ms((core_str_t){text.ptr + SECONDS_END, KEY_BYTES - SECONDS_END}, &used, &part)) return false;
    if (used != KEY_BYTES - SECONDS_END) return false;
    *millis = whole + part;
    return true;
}

static void put_two(char *out, int64_t value) {
    out[0] = (char)('0' + value / DECIMAL);
    out[1] = (char)('0' + value % DECIMAL);
}

static void put_clock(char *out, int64_t second_of_day) {
    put_two(out, second_of_day / S_PER_HOUR);
    out[2] = ':';
    put_two(out + 3, second_of_day / S_PER_MIN % MIN_PER_HOUR);
    out[5] = ':';
    put_two(out + 6, second_of_day % S_PER_MIN);
}

size_t d1wire_key_text(int64_t millis, char out[D1_KEY_TEXT_BYTES]) {
    int64_t day, rest;
    if (out == NULL || millis < 0 || millis >= (LAST_DAY + 1) * ms_per_day) return 0;
    day = millis / ms_per_day;
    rest = millis % ms_per_day;
    if (eutime_day_to_text((int32_t)day, out, DAY_BYTES) != DAY_BYTES) return 0;
    out[DAY_BYTES] = 'T';
    put_clock(out + CLOCK_AT, rest / MS_PER_S);
    out[SECONDS_END] = '.';
    out[SECONDS_END + 1] = (char)('0' + rest % MS_PER_S / HUNDRED);
    put_two(out + SECONDS_END + 2, rest % HUNDRED);
    return KEY_BYTES;
}

size_t d1_utc_text(int64_t utc, char out[D1_UTC_TEXT_BYTES]) {
    char key[D1_KEY_TEXT_BYTES];
    if (utc < 0 || utc >= (LAST_DAY + 1) * s_per_day) return 0;
    if (d1wire_key_text(utc * MS_PER_S, key) != KEY_BYTES) return 0;
    memcpy(out, key, SECONDS_END);
    out[SECONDS_END] = 'Z';
    return D1_UTC_TEXT_BYTES;
}

bool d1_clock_text(uint16_t minutes, char out[D1_CLOCK_TEXT_BYTES]) {
    if (minutes > RESV_ARRIVAL_MIRROR_MAX) return false;
    put_two(out, minutes / MIN_PER_HOUR);
    out[2] = ':';
    put_two(out + 3, minutes % MIN_PER_HOUR);
    return true;
}

bool d1wire_arrival(core_str_t text, uint16_t *minutes) {
    const char *pos = text.ptr;
    if (minutes == NULL || pos == NULL || text.len != ARRIVAL_BYTES || pos[2] != ':') return false;
    if (pos[0] < '0' || pos[0] > '2' || !is_digit(pos[1]) || pos[3] < '0' || pos[3] > '5' || !is_digit(pos[4])) {
        return false;
    }
    *minutes = (uint16_t)((digit_value(pos[0]) * DECIMAL + digit_value(pos[1])) * MIN_PER_HOUR +
                          digit_value(pos[3]) * DECIMAL + digit_value(pos[4]));
    return true;
}
