#include "lib/view/argpick/src/argpick_internal.h"

enum { DECIMAL_BASE = 10, CENT_DIGITS = 2, CENTS_PER_UNIT = 100, RATE_TEXT_MIN = 4, RATE_TEXT_MAX = 5 };

static bool decimal_digit(char symbol) {
    return symbol >= '0' && symbol <= '9';
}

bool argpick_all_digits(core_str_t text) {
    for (size_t index = 0; index < text.len; index++) {
        if (!decimal_digit(text.ptr[index])) return false;
    }
    return text.len > 0;
}

bool argpick_digits(core_str_t text, size_t most, uint64_t limit, uint64_t *number) {
    uint64_t read = 0;
    if (text.len == 0 || text.len > most) return false;
    for (size_t index = 0; index < text.len; index++) {
        uint64_t digit = 0;
        if (!decimal_digit(text.ptr[index])) return false;
        digit = (uint64_t)(text.ptr[index] - '0');
        if (read > (limit - digit) / DECIMAL_BASE) return false;
        read = read * DECIMAL_BASE + digit;
    }
    *number = read;
    return true;
}

bool argpick_whole(const json_value_t *member, size_t most, uint64_t *number) {
    core_str_t text = {NULL, 0};
    if (!json_number_text(member, &text)) return false;
    return argpick_digits(text, most, UINT64_MAX, number);
}

static size_t leading_digits(core_str_t text, size_t from, size_t most) {
    size_t index = from;
    while (index < text.len && index - from < most && decimal_digit(text.ptr[index])) index++;
    return index - from;
}

static bool fraction_cents(core_str_t text, size_t whole, size_t *used, uint64_t *fraction) {
    size_t decimals = 0;
    *used = whole;
    if (whole >= text.len || text.ptr[whole] != '.') return true;
    decimals = leading_digits(text, whole + 1u, CENT_DIGITS + 1u);
    if (decimals == 0 || decimals > CENT_DIGITS) return false;
    if (!argpick_digits((core_str_t){text.ptr + whole + 1u, decimals}, CENT_DIGITS, UINT64_MAX, fraction)) return false;
    if (decimals == 1) *fraction *= DECIMAL_BASE;
    *used = whole + 1u + decimals;
    return true;
}

static bool unsigned_cents(core_str_t text, uint64_t *cents) {
    uint64_t units = 0, fraction = 0;
    size_t whole = leading_digits(text, 0, ARGPICK_UNIT_DIGITS + 1u), used = 0;
    if (whole == 0 || whole > ARGPICK_UNIT_DIGITS) return false;
    if (!argpick_digits((core_str_t){text.ptr, whole}, ARGPICK_UNIT_DIGITS, UINT64_MAX, &units)) return false;
    if (!fraction_cents(text, whole, &used, &fraction) || used != text.len) return false;
    *cents = units * CENTS_PER_UNIT + fraction;
    return true;
}

bool argpick_cents(const json_value_t *member, int64_t *cents) {
    core_str_t text = {NULL, 0};
    uint64_t size = 0;
    bool negative = false;
    if (!json_number_text(member, &text) || text.len == 0) return false;
    negative = text.ptr[0] == '-';
    if (negative) text = (core_str_t){text.ptr + 1, text.len - 1u};
    if (!unsigned_cents(text, &size)) return false;
    *cents = negative ? -(int64_t)size : (int64_t)size;
    return true;
}

bool argpick_rate(const json_value_t *member, int64_t *hundredths) {
    core_str_t text = {NULL, 0};
    uint64_t whole = 0, fraction = 0;
    size_t point = 0;
    if (!json_get_str(member, &text) || text.len < RATE_TEXT_MIN || text.len > RATE_TEXT_MAX) return false;
    point = text.len - CENT_DIGITS - 1u;
    if (text.ptr[point] != '.') return false;
    if (!argpick_digits((core_str_t){text.ptr, point}, CENT_DIGITS, UINT64_MAX, &whole)) return false;
    if (!argpick_digits((core_str_t){text.ptr + point + 1u, CENT_DIGITS}, CENT_DIGITS, UINT64_MAX, &fraction)) {
        return false;
    }
    if (whole * CENTS_PER_UNIT + fraction > ARGPICK_RATE_MOST) return false;
    *hundredths = (int64_t)(whole * CENTS_PER_UNIT + fraction);
    return true;
}
