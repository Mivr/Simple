#include <string.h>

#include "systems/outside/icash/icash_parse_menu/src/icash_parse_menu_part.h"

enum {
    WHOLE_DIGITS_MAX = 13,
    MICRO_DIGITS_MAX = 6,
    U32_DIGITS_MAX = 10,
    MICRO_PER_CENT = 10000,
    CENTS_PER_WHOLE = 100,
    CONTROL_LAST = 0x1F,
    DELETE_BYTE = 0x7F
};

static const uint32_t micro_scale[MICRO_DIGITS_MAX + 1] = {1000000, 100000, 10000, 1000, 100, 10, 1};

typedef struct menu_decimal {
    bool negative;
    uint64_t whole;
    uint32_t micro;
} menu_decimal;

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

static bool decimal_read(core_str_t text, menu_decimal *decimal) {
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

bool icash_parse_menu_cents(core_str_t text, int64_t *cents) {
    menu_decimal decimal;
    uint64_t magnitude;
    if (!decimal_read(text, &decimal)) return false;
    magnitude = decimal.whole * CENTS_PER_WHOLE + decimal.micro / MICRO_PER_CENT;
    if ((decimal.micro % MICRO_PER_CENT) * 2u >= MICRO_PER_CENT) magnitude++;
    *cents = decimal.negative ? -(int64_t)magnitude : (int64_t)magnitude;
    return true;
}

bool icash_parse_menu_digits(core_str_t text, uint32_t *value) {
    uint64_t parsed;
    if (text.ptr == NULL || text.len == 0 || text.len > U32_DIGITS_MAX || digits_at(text, 0) != text.len) return false;
    parsed = digits_value(text.ptr, text.len);
    if (parsed > UINT32_MAX) return false;
    *value = (uint32_t)parsed;
    return true;
}

bool icash_parse_menu_next_part(core_str_t *rest, core_str_t *part) {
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

bool icash_parse_menu_text_is(core_str_t text, const char *literal) {
    return core_str_eq(text, core_str_from_cstr(literal));
}

static bool text_starts(core_str_t text, const char *literal) {
    return core_str_starts_with(text, core_str_from_cstr(literal));
}

int32_t icash_parse_menu_clamp(int64_t value) {
    if (value > INT32_MAX) return INT32_MAX;
    if (value < INT32_MIN) return INT32_MIN;
    return (int32_t)value;
}

size_t icash_parse_menu_cut(core_str_t text, size_t cap) {
    size_t position;
    if (text.ptr == NULL) return 0;
    if (text.len <= cap) return text.len;
    position = cap;
    while (position > 0 && ((unsigned char)text.ptr[position] & 0xC0u) == 0x80u) position--;
    return position;
}

bool icash_parse_menu_copy_cut(core_str_t text, char *target, size_t cap, bool *cut) {
    size_t keep = icash_parse_menu_cut(text, cap);
    memset(target, 0, cap);
    if (keep > 0) memcpy(target, text.ptr, keep);
    *cut = keep < text.len;
    return memchr(target, 0, keep) == NULL;
}

uint8_t icash_parse_menu_message_class(core_str_t text) {
    if (icash_parse_menu_text_is(text, "Session expired") || icash_parse_menu_text_is(text, "Missing value for ses")) {
        return MENU_MESSAGE_SESSION_LOST;
    }
    if (text_starts(text, "Access denied") || icash_parse_menu_text_is(text, "Authentication Error")) {
        return MENU_MESSAGE_ACCESS_DENIED;
    }
    if (icash_parse_menu_text_is(text, "Bad signature or nonce")) return MENU_MESSAGE_BAD_SIGNATURE;
    if (text_starts(text, "sort must be in list")) return MENU_MESSAGE_SORT_REFUSED;
    return MENU_MESSAGE_OTHER;
}

uint8_t icash_parse_menu_reason(core_str_t text, char reason[ICASH_REASON_BYTES]) {
    size_t keep = icash_parse_menu_cut(text, ICASH_REASON_BYTES);
    memset(reason, 0, ICASH_REASON_BYTES);
    for (size_t index = 0; index < keep; index++) {
        unsigned char byte = (unsigned char)text.ptr[index];
        reason[index] = byte <= CONTROL_LAST || byte == DELETE_BYTE ? ' ' : (char)byte;
    }
    return (uint8_t)keep;
}
