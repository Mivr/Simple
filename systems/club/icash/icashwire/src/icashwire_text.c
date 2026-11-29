#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/icash/icashwire/src/icashwire_internal.h"

enum {
    WHOLE_DIGITS_MAX = 13,
    MICRO_DIGITS_MAX = 6,
    U32_DIGITS_MAX = 10,
    SECONDS_PER_DAY = 86400,
    SECONDS_PER_HOUR = 3600,
    SECONDS_PER_MINUTE = 60,
    HOURS_PER_DAY = 24,
    MINUTES_PER_HOUR = 60,
    DATE_BYTES = 10,
    MICRO_PER_CENT = 10000,
    MICRO_PER_UNIT5 = 10,
    UNITS5_PER_WHOLE = 100000,
    CENTS_PER_WHOLE = 100
};

static const uint32_t micro_scale[MICRO_DIGITS_MAX + 1] = {1000000, 100000, 10000, 1000, 100, 10, 1};

static bool is_digit(char byte) {
    return byte >= '0' && byte <= '9';
}

static size_t digits_at(core_str_t text, size_t position) {
    size_t end = position;
    while (end < text.len && is_digit(text.ptr[end])) end++;
    return end - position;
}

static uint64_t digits_value(const char *text, size_t count) {
    uint64_t value = 0;
    size_t index;
    for (index = 0; index < count; index++) value = value * 10u + (uint64_t)(text[index] - '0');
    return value;
}

bool icash_decimal_read(core_str_t text, icash_decimal_t *out) {
    size_t position = 0, whole, micro = 0;
    if (text.ptr == NULL || text.len == 0 || out == NULL) return false;
    if (text.ptr[0] == '-') position = 1;
    whole = digits_at(text, position);
    if (whole == 0 || whole > WHOLE_DIGITS_MAX) return false;
    if (position + whole < text.len) {
        if (text.ptr[position + whole] != '.') return false;
        micro = digits_at(text, position + whole + 1);
        if (micro == 0 || micro > MICRO_DIGITS_MAX || position + whole + 1 + micro != text.len) return false;
    }
    out->negative = position == 1;
    out->whole = digits_value(text.ptr + position, whole);
    out->micro = micro == 0 ? 0 : (uint32_t)digits_value(text.ptr + position + whole + 1, micro) * micro_scale[micro];
    return true;
}

static int64_t rounded(const icash_decimal_t *decimal, uint64_t per_whole, uint32_t micro_per_unit) {
    uint64_t magnitude = decimal->whole * per_whole + decimal->micro / micro_per_unit;
    if ((decimal->micro % micro_per_unit) * 2u >= micro_per_unit) magnitude++;
    return decimal->negative ? -(int64_t)magnitude : (int64_t)magnitude;
}

bool icash_cents(core_str_t decimal, int64_t *cents) {
    icash_decimal_t parsed;
    if (cents == NULL || !icash_decimal_read(decimal, &parsed)) return false;
    *cents = rounded(&parsed, CENTS_PER_WHOLE, MICRO_PER_CENT);
    return true;
}

bool icash_units5(core_str_t text, int64_t *units) {
    icash_decimal_t decimal;
    if (units == NULL || !icash_decimal_read(text, &decimal)) return false;
    *units = rounded(&decimal, UNITS5_PER_WHOLE, MICRO_PER_UNIT5);
    return true;
}

bool icash_digits_u32(core_str_t text, uint32_t *value) {
    uint64_t parsed;
    if (text.ptr == NULL || text.len == 0 || text.len > U32_DIGITS_MAX || digits_at(text, 0) != text.len) return false;
    parsed = digits_value(text.ptr, text.len);
    if (parsed > UINT32_MAX) return false;
    *value = (uint32_t)parsed;
    return true;
}

bool icash_strict_id(core_str_t text, uint32_t *value) {
    uint32_t parsed;
    if (!icash_digits_u32(text, &parsed) || text.ptr[0] == '0') return false;
    *value = parsed;
    return true;
}

bool icash_next_part(core_str_t *rest, core_str_t *part) {
    core_str_t comma = {",", 1};
    core_str_t whole;
    if (rest->ptr == NULL) return false;
    whole = *rest;
    if (!core_str_split_once(whole, comma, part, rest)) {
        *part = whole;
        rest->ptr = NULL;
        rest->len = 0;
    }
    return true;
}

bool icash_text_is(core_str_t text, const char *literal) {
    return core_str_eq(text, core_str_from_cstr(literal));
}

bool icash_text_starts(core_str_t text, const char *literal) {
    return core_str_starts_with(text, core_str_from_cstr(literal));
}

int32_t icash_clamp_i32(int64_t value) {
    if (value > INT32_MAX) return INT32_MAX;
    if (value < INT32_MIN) return INT32_MIN;
    return (int32_t)value;
}

int64_t icash_add_capped(int64_t sum, int64_t value) {
    int64_t total = sum + value;
    return total > INT32_MAX ? INT32_MAX : total;
}

size_t icash_cut_text(core_str_t text, size_t cap) {
    size_t position;
    if (text.ptr == NULL || text.len <= cap) return text.ptr == NULL ? 0 : text.len;
    position = cap;
    while (position > 0 && ((unsigned char)text.ptr[position] & 0xC0u) == 0x80u) position--;
    return position;
}

bool icash_copy_cut(core_str_t text, char *dst, size_t cap, bool *cut) {
    size_t keep = icash_cut_text(text, cap);
    memset(dst, 0, cap);
    if (keep > 0) memcpy(dst, text.ptr, keep);
    *cut = keep < text.len;
    return memchr(dst, 0, keep) == NULL;
}

static bool two_digits(const char *text, int32_t max, int32_t *value) {
    if (!is_digit(text[0]) || !is_digit(text[1])) return false;
    *value = (text[0] - '0') * 10 + (text[1] - '0');
    return *value <= max;
}

static bool clock_text(const char *text, int32_t *second) {
    int32_t hour, minute, sec;
    if (text[2] != ':' || text[5] != ':') return false;
    if (!two_digits(text, HOURS_PER_DAY - 1, &hour) || !two_digits(text + 3, MINUTES_PER_HOUR - 1, &minute)) return false;
    if (!two_digits(text + 6, SECONDS_PER_MINUTE - 1, &sec)) return false;
    *second = hour * SECONDS_PER_HOUR + minute * SECONDS_PER_MINUTE + sec;
    return true;
}

bool icash_local_utc(core_str_t text, int64_t *utc) {
    core_str_t day_text;
    int32_t day, second;
    if (utc == NULL || text.ptr == NULL || text.len != ICASH_LOCAL_TEXT_BYTES || text.ptr[DATE_BYTES] != ' ') return false;
    day_text.ptr = text.ptr;
    day_text.len = DATE_BYTES;
    if (!eutime_day_from_text(day_text, &day) || !clock_text(text.ptr + DATE_BYTES + 1, &second)) return false;
    *utc = eutime_local_to_utc(day, second, CLUB_UTC_OFFSET_S);
    return true;
}

static void put_two(char *out, int64_t value) {
    out[0] = (char)('0' + value / 10);
    out[1] = (char)('0' + value % 10);
}

size_t icash_local_text(int64_t utc, char *out, size_t cap) {
    int32_t day;
    int64_t second;
    if (out == NULL || cap < ICASH_LOCAL_TEXT_BYTES || utc <= 0) return 0;
    day = eutime_local_day(utc, CLUB_UTC_OFFSET_S);
    second = utc + eutime_offset_s(utc, CLUB_UTC_OFFSET_S) - (int64_t)day * SECONDS_PER_DAY;
    if (second < 0 || second >= SECONDS_PER_DAY || eutime_day_to_text(day, out, cap) != DATE_BYTES) return 0;
    out[DATE_BYTES] = ' ';
    put_two(out + 11, second / SECONDS_PER_HOUR);
    out[13] = ':';
    put_two(out + 14, second / SECONDS_PER_MINUTE % MINUTES_PER_HOUR);
    out[16] = ':';
    put_two(out + 17, second % SECONDS_PER_MINUTE);
    return ICASH_LOCAL_TEXT_BYTES;
}
