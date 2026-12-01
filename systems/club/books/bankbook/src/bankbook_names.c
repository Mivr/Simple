#include <string.h>

#include "systems/club/books/bankbook/src/bankbook_internal.h"

enum {
    UUID_TEXT = 36,
    HEX_TEXT = 32,
    DECIMAL_DIGITS_MAX = 19,
    DECIMAL_BYTES = 8,
    DECIMAL_BASE = 10,
    HEX_BASE = 16,
    BITS_PER_BYTE = 8,
    NOT_HEX = 0xFF
};

static const char *const k_kind_words[BANKBOOK_KINDS] = {
    "unknown", "card_settlement", "fee",     "transfer_in", "transfer_out", "own_transfer", "payout", "cash_deposit",
    "cash_withdrawal", "card_payment", "tax", "salary", "interest", "refund", "other",
};

core_str_t bankbook_kind_name(uint8_t kind) {
    core_str_t empty = {NULL, 0};
    if (kind >= BANKBOOK_KINDS) return empty;
    return core_str_from_cstr(k_kind_words[kind]);
}

bool bankbook_kind_from_name(core_str_t name, uint8_t *kind) {
    uint8_t position;
    if (name.ptr == NULL || kind == NULL) return false;
    for (position = 0; position < BANKBOOK_KINDS; position++) {
        if (core_str_eq(name, core_str_from_cstr(k_kind_words[position]))) {
            *kind = position;
            return true;
        }
    }
    return false;
}

static uint8_t hex_value(char symbol) {
    if (symbol >= '0' && symbol <= '9') return (uint8_t)(symbol - '0');
    if (symbol >= 'a' && symbol <= 'f') return (uint8_t)(symbol - 'a' + DECIMAL_BASE);
    if (symbol >= 'A' && symbol <= 'F') return (uint8_t)(symbol - 'A' + DECIMAL_BASE);
    return NOT_HEX;
}

static bool from_hex(const char *text, uint8_t out[BANKBOOK_REF_BYTES]) {
    size_t position;
    for (position = 0; position < BANKBOOK_REF_BYTES; position++) {
        uint8_t high = hex_value(text[2u * position]);
        uint8_t low = hex_value(text[2u * position + 1u]);
        if (high == NOT_HEX || low == NOT_HEX) return false;
        out[position] = (uint8_t)(high * HEX_BASE + low);
    }
    return true;
}

static bool from_decimal(core_str_t text, uint8_t out[BANKBOOK_REF_BYTES]) {
    uint64_t value = 0;
    size_t position;
    if (text.len > DECIMAL_DIGITS_MAX || text.ptr[0] == '0') return false;
    for (position = 0; position < text.len; position++) {
        if (text.ptr[position] < '0' || text.ptr[position] > '9') return false;
        value = value * DECIMAL_BASE + (uint64_t)(text.ptr[position] - '0');
    }
    memset(out, 0, BANKBOOK_REF_BYTES);
    for (position = 0; position < DECIMAL_BYTES; position++) {
        out[position] = (uint8_t)(value >> (BITS_PER_BYTE * position));
    }
    return true;
}

bool bankbook_ref_from_text(core_str_t text, uint8_t out[BANKBOOK_REF_BYTES]) {
    uint8_t bytes[BANKBOOK_REF_BYTES];
    bool parsed;
    if (text.ptr == NULL || text.len == 0 || out == NULL) return false;
    if (text.len == UUID_TEXT) {
        parsed = club_id_from_uuid_text(bytes, text.ptr, text.len);
    } else if (text.len == HEX_TEXT) {
        parsed = from_hex(text.ptr, bytes);
    } else {
        parsed = from_decimal(text, bytes);
    }
    if (!parsed || bankbook_all_zero(bytes, sizeof bytes)) return false;
    memcpy(out, bytes, sizeof bytes);
    return true;
}

static size_t to_decimal(const uint8_t ref[BANKBOOK_REF_BYTES], char *out, size_t cap) {
    char digits[DECIMAL_DIGITS_MAX + 1];
    uint64_t value = 0;
    size_t count = 0, position;
    for (position = DECIMAL_BYTES; position > 0; position--) value = (value << BITS_PER_BYTE) | ref[position - 1u];
    do {
        digits[count++] = (char)('0' + value % DECIMAL_BASE);
        value /= DECIMAL_BASE;
    } while (value != 0);
    if (cap <= count) return 0;
    for (position = 0; position < count; position++) out[position] = digits[count - 1u - position];
    out[count] = '\0';
    return count;
}

size_t bankbook_ref_to_text(const uint8_t ref[BANKBOOK_REF_BYTES], char *out, size_t cap) {
    if (ref == NULL || out == NULL) return 0;
    if (bankbook_all_zero(ref + DECIMAL_BYTES, BANKBOOK_REF_BYTES - DECIMAL_BYTES)) return to_decimal(ref, out, cap);
    return club_id_to_uuid_text(ref, out, cap);
}
