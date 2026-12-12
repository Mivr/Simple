#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/icash/icash_parse_receipts/src/icash_parse_receipts_part.h"

enum {
    WHOLE_DIGITS_MAX = 13,
    MICRO_DIGITS_MAX = 6,
    U32_DIGITS_MAX = 10,
    MICRO_PER_CENT = 10000,
    MICRO_PER_UNIT = 10,
    CENTS_PER_WHOLE = 100,
    UNITS_PER_WHOLE = 100000,
    LOCAL_TEXT_BYTES = 19,
    DATE_BYTES = 10,
    HOURS_PER_DAY = 24,
    MINUTES_PER_HOUR = 60,
    SECONDS_PER_MINUTE = 60,
    SECONDS_PER_HOUR = 3600
};

static const uint32_t micro_scale[MICRO_DIGITS_MAX + 1] = {1000000, 100000, 10000, 1000, 100, 10, 1};

typedef struct receipts_decimal {
    bool negative;
    uint64_t whole;
    uint32_t micro;
} receipts_decimal;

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
    for (size_t index = 0; index < count; index++) value = value * 10u + (uint64_t)(text[index] - '0');
    return value;
}

static bool micro_part(core_str_t text, size_t dot, size_t *micro) {
    if (text.ptr[dot] != '.') return false;
    *micro = digits_at(text, dot + 1);
    return *micro > 0 && *micro <= MICRO_DIGITS_MAX && dot + 1 + *micro == text.len;
}

static bool decimal_read(core_str_t text, receipts_decimal *decimal) {
    size_t position = 0, whole, micro = 0;
    if (text.ptr == NULL || text.len == 0) return false;
    if (text.ptr[0] == '-') position = 1;
    whole = digits_at(text, position);
    if (whole == 0 || whole > WHOLE_DIGITS_MAX) return false;
    if (position + whole < text.len && !micro_part(text, position + whole, &micro)) return false;
    decimal->negative = position == 1;
    decimal->whole = digits_value(text.ptr + position, whole);
    decimal->micro = 0;
    if (micro > 0) decimal->micro = (uint32_t)digits_value(text.ptr + position + whole + 1, micro) * micro_scale[micro];
    return true;
}

static int64_t rounded(const receipts_decimal *decimal, uint64_t per_whole, uint32_t micro_per_unit) {
    uint64_t magnitude = decimal->whole * per_whole + decimal->micro / micro_per_unit;
    if ((decimal->micro % micro_per_unit) * 2u >= micro_per_unit) magnitude++;
    return decimal->negative ? -(int64_t)magnitude : (int64_t)magnitude;
}

bool icash_parse_receipts_cents(core_str_t text, int64_t *cents) {
    receipts_decimal decimal;
    if (!decimal_read(text, &decimal)) return false;
    *cents = rounded(&decimal, CENTS_PER_WHOLE, MICRO_PER_CENT);
    return true;
}

bool icash_parse_receipts_units(core_str_t text, int64_t *units) {
    receipts_decimal decimal;
    if (!decimal_read(text, &decimal)) return false;
    *units = rounded(&decimal, UNITS_PER_WHOLE, MICRO_PER_UNIT);
    return true;
}

bool icash_parse_receipts_digits(core_str_t text, uint32_t *value) {
    uint64_t parsed;
    if (text.ptr == NULL || text.len == 0 || text.len > U32_DIGITS_MAX || digits_at(text, 0) != text.len) return false;
    parsed = digits_value(text.ptr, text.len);
    if (parsed > UINT32_MAX) return false;
    *value = (uint32_t)parsed;
    return true;
}

bool icash_parse_receipts_text_is(core_str_t text, const char *literal) {
    return core_str_eq(text, core_str_from_cstr(literal));
}

static bool text_starts(core_str_t text, const char *literal) {
    return core_str_starts_with(text, core_str_from_cstr(literal));
}

int32_t icash_parse_receipts_clamp(int64_t value) {
    if (value > INT32_MAX) return INT32_MAX;
    if (value < INT32_MIN) return INT32_MIN;
    return (int32_t)value;
}

uint8_t icash_parse_receipts_message_class(core_str_t text) {
    if (icash_parse_receipts_text_is(text, "Session expired") ||
        icash_parse_receipts_text_is(text, "Missing value for ses")) {
        return RECEIPTS_MESSAGE_SESSION_LOST;
    }
    if (text_starts(text, "Access denied") || icash_parse_receipts_text_is(text, "Authentication Error")) {
        return RECEIPTS_MESSAGE_ACCESS_DENIED;
    }
    if (icash_parse_receipts_text_is(text, "Bad signature or nonce")) return RECEIPTS_MESSAGE_BAD_SIGNATURE;
    if (icash_parse_receipts_text_is(text, "Wrong value for OperationID")) return RECEIPTS_MESSAGE_NO_SUCH_OPERATION;
    return RECEIPTS_MESSAGE_OTHER;
}

static bool two_digits(const char *text, int32_t most, int32_t *value) {
    if (!is_digit(text[0]) || !is_digit(text[1])) return false;
    *value = (text[0] - '0') * 10 + (text[1] - '0');
    return *value <= most;
}

static bool clock_text(const char *text, int32_t *second) {
    int32_t hour, minute, seconds;
    if (text[2] != ':' || text[5] != ':') return false;
    if (!two_digits(text, HOURS_PER_DAY - 1, &hour) || !two_digits(text + 3, MINUTES_PER_HOUR - 1, &minute)) {
        return false;
    }
    if (!two_digits(text + 6, SECONDS_PER_MINUTE - 1, &seconds)) return false;
    *second = hour * SECONDS_PER_HOUR + minute * SECONDS_PER_MINUTE + seconds;
    return true;
}

bool icash_parse_receipts_local_utc(core_str_t text, int64_t *utc) {
    core_str_t day_text;
    int32_t day, second;
    if (text.ptr == NULL || text.len != LOCAL_TEXT_BYTES || text.ptr[DATE_BYTES] != ' ') return false;
    day_text.ptr = text.ptr;
    day_text.len = DATE_BYTES;
    if (!eutime_day_from_text(day_text, &day) || !clock_text(text.ptr + DATE_BYTES + 1, &second)) return false;
    *utc = eutime_local_to_utc(day, second, ICASH_PARSE_RECEIPTS_UTC_OFFSET_S);
    return true;
}

int32_t icash_parse_receipts_night(int64_t utc) {
    return eutime_night(utc, ICASH_PARSE_RECEIPTS_UTC_OFFSET_S);
}
