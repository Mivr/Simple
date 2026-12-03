#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/books/bankbook/src/bankbook_part.h"

enum {
    BANKBOOK_UUID_TEXT = 36,
    BANKBOOK_HEX_TEXT = 32,
    BANKBOOK_DECIMAL_DIGITS_MAX = 19,
    BANKBOOK_DECIMAL_BYTES = 8,
    BANKBOOK_DECIMAL_BASE = 10,
    BANKBOOK_HEX_BASE = 16,
    BANKBOOK_BITS_PER_BYTE = 8,
    BANKBOOK_NOT_HEX = 0xFF
};

static const char *const bankbook_kind_words[BANKBOOK_KINDS] = {
    "unknown",         "card_settlement", "fee", "transfer_in", "transfer_out", "own_transfer", "payout",
    "cash_deposit",    "cash_withdrawal", "card_payment", "tax", "salary",      "interest",     "refund", "other",
};

static const uint8_t bankbook_uuid_at[BOOKS_REF_BYTES] = {0, 2, 4, 6, 9, 11, 14, 16, 19, 21, 24, 26, 28, 30, 32, 34};
static const uint8_t bankbook_dash_at[] = {8, 13, 18, 23};
static const char bankbook_hex_digits[] = "0123456789abcdef";

core_str_t bankbook_kind_name(uint8_t kind) {
    core_str_t empty = {NULL, 0};
    if (kind >= BANKBOOK_KINDS) return empty;
    return core_str_from_cstr(bankbook_kind_words[kind]);
}

bool bankbook_kind_from_name(core_str_t name, uint8_t *kind) {
    if (name.ptr == NULL || kind == NULL) return false;
    for (uint8_t place = 0; place < BANKBOOK_KINDS; place++) {
        if (core_str_eq(name, core_str_from_cstr(bankbook_kind_words[place]))) {
            *kind = place;
            return true;
        }
    }
    return false;
}

static uint8_t bankbook_hex_value(char symbol) {
    if (symbol >= '0' && symbol <= '9') return (uint8_t)(symbol - '0');
    if (symbol >= 'a' && symbol <= 'f') return (uint8_t)(symbol - 'a' + BANKBOOK_DECIMAL_BASE);
    if (symbol >= 'A' && symbol <= 'F') return (uint8_t)(symbol - 'A' + BANKBOOK_DECIMAL_BASE);
    return BANKBOOK_NOT_HEX;
}

static bool bankbook_hex_pairs(const char *text, const uint8_t *places, uint8_t *out) {
    for (size_t place = 0; place < BOOKS_REF_BYTES; place++) {
        uint8_t high = bankbook_hex_value(text[places[place]]);
        uint8_t low = bankbook_hex_value(text[places[place] + 1u]);
        if (high == BANKBOOK_NOT_HEX || low == BANKBOOK_NOT_HEX) return false;
        out[place] = (uint8_t)(high * BANKBOOK_HEX_BASE + low);
    }
    return true;
}

static bool bankbook_from_uuid(const char *text, uint8_t *out) {
    for (size_t place = 0; place < sizeof bankbook_dash_at; place++) {
        if (text[bankbook_dash_at[place]] != '-') return false;
    }
    return bankbook_hex_pairs(text, bankbook_uuid_at, out);
}

static bool bankbook_from_hex(const char *text, uint8_t *out) {
    uint8_t places[BOOKS_REF_BYTES];
    for (uint8_t place = 0; place < BOOKS_REF_BYTES; place++) places[place] = (uint8_t)(2u * place);
    return bankbook_hex_pairs(text, places, out);
}

static bool bankbook_from_decimal(core_str_t text, uint8_t *out) {
    uint64_t value = 0;
    if (text.len > BANKBOOK_DECIMAL_DIGITS_MAX || text.ptr[0] == '0') return false;
    for (size_t place = 0; place < text.len; place++) {
        if (text.ptr[place] < '0' || text.ptr[place] > '9') return false;
        value = value * BANKBOOK_DECIMAL_BASE + (uint64_t)(text.ptr[place] - '0');
    }
    memset(out, 0, BOOKS_REF_BYTES);
    for (size_t place = 0; place < BANKBOOK_DECIMAL_BYTES; place++) {
        out[place] = (uint8_t)(value >> (BANKBOOK_BITS_PER_BYTE * place));
    }
    return true;
}

bool bankbook_ref_from_text(core_str_t text, uint8_t *out) {
    uint8_t bytes[BOOKS_REF_BYTES];
    bool parsed;
    if (text.ptr == NULL || text.len == 0u || out == NULL) return false;
    if (text.len == BANKBOOK_UUID_TEXT) {
        parsed = bankbook_from_uuid(text.ptr, bytes);
    } else if (text.len == BANKBOOK_HEX_TEXT) {
        parsed = bankbook_from_hex(text.ptr, bytes);
    } else {
        parsed = bankbook_from_decimal(text, bytes);
    }
    if (!parsed || bankbook_all_zero(bytes, sizeof bytes)) return false;
    memcpy(out, bytes, sizeof bytes);
    return true;
}

static size_t bankbook_to_decimal(const uint8_t *ref, char *out, size_t cap) {
    char digits[BANKBOOK_DECIMAL_DIGITS_MAX + 2];
    uint64_t value = 0;
    size_t count = 0;
    for (size_t place = BANKBOOK_DECIMAL_BYTES; place > 0u; place--) {
        value = (value << BANKBOOK_BITS_PER_BYTE) | ref[place - 1u];
    }
    do {
        digits[count++] = (char)('0' + value % BANKBOOK_DECIMAL_BASE);
        value /= BANKBOOK_DECIMAL_BASE;
    } while (value != 0u);
    if (cap <= count) return 0;
    for (size_t place = 0; place < count; place++) out[place] = digits[count - 1u - place];
    out[count] = '\0';
    return count;
}

static size_t bankbook_to_uuid(const uint8_t *ref, char *out, size_t cap) {
    if (cap <= BANKBOOK_UUID_TEXT) return 0;
    for (size_t place = 0; place < sizeof bankbook_dash_at; place++) out[bankbook_dash_at[place]] = '-';
    for (size_t place = 0; place < BOOKS_REF_BYTES; place++) {
        out[bankbook_uuid_at[place]] = bankbook_hex_digits[ref[place] >> 4];
        out[bankbook_uuid_at[place] + 1u] = bankbook_hex_digits[ref[place] & 0x0Fu];
    }
    out[BANKBOOK_UUID_TEXT] = '\0';
    return BANKBOOK_UUID_TEXT;
}

size_t bankbook_ref_to_text(const uint8_t *ref, char *out, size_t cap) {
    if (ref == NULL || out == NULL) return 0;
    if (bankbook_all_zero(ref + BANKBOOK_DECIMAL_BYTES, BOOKS_REF_BYTES - BANKBOOK_DECIMAL_BYTES)) {
        return bankbook_to_decimal(ref, out, cap);
    }
    return bankbook_to_uuid(ref, out, cap);
}
