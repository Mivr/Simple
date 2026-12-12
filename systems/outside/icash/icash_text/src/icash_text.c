#include <string.h>

#include "systems/outside/icash/icash_text/icash_text.h"

enum {
    WHOLE_DIGITS_MAX = 13,
    MICRO_DIGITS_MAX = 6,
    U32_DIGITS_MAX = 10,
    MICRO_PER_CENT = 10000,
    CENTS_PER_WHOLE = 100,
    DECIMAL_BASE = 10,
    NOT_DIGIT = 10,
    CONTINUATION_MASK = 0xC0,
    CONTINUATION_BITS = 0x80
};

static const char decimal_digits[] = "0123456789";
static const uint64_t micro_scale[MICRO_DIGITS_MAX + 1] = {1000000, 100000, 10000, 1000, 100, 10, 1};

typedef struct icash_decimal {
    bool negative;
    uint64_t whole;
    uint64_t micro;
} icash_decimal;

static uint8_t digit_value(char byte) {
    for (uint8_t value = 0; value < DECIMAL_BASE; value++) {
        if (decimal_digits[value] == byte) return value;
    }
    return NOT_DIGIT;
}

static size_t digits_at(core_str_t text, size_t position) {
    size_t end = position;
    while (end < text.len && digit_value(text.ptr[end]) != NOT_DIGIT) end++;
    return end - position;
}

static uint64_t digits_value(const char *text, size_t count) {
    uint64_t value = 0;
    for (size_t place = 0; place < count; place++) value = value * DECIMAL_BASE + digit_value(text[place]);
    return value;
}

static bool micro_part(core_str_t text, size_t dot, size_t *micro) {
    if (text.ptr[dot] != '.') return false;
    *micro = digits_at(text, dot + 1);
    return *micro > 0 && *micro <= MICRO_DIGITS_MAX && dot + 1 + *micro == text.len;
}

static bool decimal_read(core_str_t text, icash_decimal *decimal) {
    size_t position = 0, whole, micro = 0;
    if (text.ptr == NULL || text.len == 0) return false;
    if (text.ptr[0] == '-') position = 1;
    whole = digits_at(text, position);
    if (whole == 0 || whole > WHOLE_DIGITS_MAX) return false;
    if (position + whole < text.len && !micro_part(text, position + whole, &micro)) return false;
    decimal->negative = position == 1;
    decimal->whole = digits_value(text.ptr + position, whole);
    decimal->micro = 0;
    if (micro > 0) decimal->micro = digits_value(text.ptr + position + whole + 1, micro) * micro_scale[micro];
    return true;
}

bool icash_text_cents(core_str_t text, int64_t *cents) {
    icash_decimal decimal;
    uint64_t magnitude;
    if (!decimal_read(text, &decimal)) return false;
    magnitude = decimal.whole * CENTS_PER_WHOLE + decimal.micro / MICRO_PER_CENT;
    if ((decimal.micro % MICRO_PER_CENT) * 2u >= MICRO_PER_CENT) magnitude++;
    *cents = decimal.negative ? -(int64_t)magnitude : (int64_t)magnitude;
    return true;
}

bool icash_text_digits(core_str_t text, uint32_t *value) {
    uint32_t parsed = 0;
    if (text.ptr == NULL || text.len == 0 || text.len > U32_DIGITS_MAX || digits_at(text, 0) != text.len) return false;
    for (size_t place = 0; place < text.len; place++) {
        uint32_t digit = digit_value(text.ptr[place]);
        if (parsed > (UINT32_MAX - digit) / DECIMAL_BASE) return false;
        parsed = parsed * DECIMAL_BASE + digit;
    }
    *value = parsed;
    return true;
}

bool icash_text_next_part(core_str_t *rest, core_str_t *part) {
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

size_t icash_text_cut(core_str_t text, size_t cap) {
    size_t position;
    if (text.ptr == NULL) return 0;
    if (text.len <= cap) return text.len;
    position = cap;
    while (position > 0 && ((uint8_t)text.ptr[position] & CONTINUATION_MASK) == CONTINUATION_BITS) position--;
    return position;
}

bool icash_text_copy_cut(core_str_t text, char *target, size_t cap, bool *cut) {
    size_t keep = icash_text_cut(text, cap);
    memset(target, 0, cap);
    if (keep > 0) memcpy(target, text.ptr, keep);
    *cut = keep < text.len;
    return memchr(target, 0, keep) == NULL;
}
