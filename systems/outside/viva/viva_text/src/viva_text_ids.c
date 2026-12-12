#include <string.h>

#include "lib/view/argtext/argtext.h"
#include "systems/outside/viva/viva_text/viva_text.h"

enum { UUID_TEXT = 36, HEX_TEXT = 32, NUMBER_BYTES = 8, NOT_HEX = 16, HEX_BASE = 16, HEX_SYMBOLS = 22, BYTE_MASK = 0xFF, BYTE_BITS = 8 };

static const char hex_symbols[HEX_SYMBOLS + 1] = "0123456789abcdefABCDEF";
static const uint8_t hex_values[HEX_SYMBOLS] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 10, 11, 12, 13, 14, 15};

static const uint8_t uuid_pair_at[VIVA_TEXT_ID_BYTES] = {0, 2, 4, 6, 9, 11, 14, 16, 19, 21, 24, 26, 28, 30, 32, 34};
static const uint8_t uuid_dash_at[] = {8, 13, 18, 23};

static uint8_t hex_value(char symbol) {
    for (uint8_t place = 0; place < HEX_SYMBOLS; place++) {
        if (hex_symbols[place] == symbol) return hex_values[place];
    }
    return NOT_HEX;
}

static bool hex_pair(const char *text, uint8_t *byte) {
    uint8_t high = hex_value(text[0]), low = hex_value(text[1]);
    if (high == NOT_HEX || low == NOT_HEX) return false;
    *byte = high * HEX_BASE + low;
    return true;
}

static bool all_zero(const uint8_t *bytes, size_t count) {
    for (size_t place = 0; place < count; place++) {
        if (bytes[place] != 0) return false;
    }
    return true;
}

static bool uuid_bytes(core_str_t text, uint8_t ident[VIVA_TEXT_ID_BYTES]) {
    if (text.len != UUID_TEXT) return false;
    for (size_t place = 0; place < sizeof uuid_dash_at; place++) {
        if (text.ptr[uuid_dash_at[place]] != '-') return false;
    }
    for (size_t place = 0; place < VIVA_TEXT_ID_BYTES; place++) {
        if (!hex_pair(text.ptr + uuid_pair_at[place], &ident[place])) return false;
    }
    return true;
}

static bool hex_bytes(core_str_t text, uint8_t ident[VIVA_TEXT_ID_BYTES]) {
    for (size_t place = 0; place < VIVA_TEXT_ID_BYTES; place++) {
        if (!hex_pair(text.ptr + 2u * place, &ident[place])) return false;
    }
    return true;
}

static void decimal_bytes(core_str_t text, uint8_t ident[VIVA_TEXT_ID_BYTES]) {
    uint64_t value = 0;
    (void)viva_text_digits_u64(text, &value);
    memset(ident, 0, VIVA_TEXT_ID_BYTES);
    for (size_t place = 0; place < NUMBER_BYTES; place++) {
        ident[place] = value & BYTE_MASK;
        value >>= BYTE_BITS;
    }
}

bool viva_text_uuid(core_str_t text, uint8_t ident[VIVA_TEXT_ID_BYTES]) {
    uint8_t parsed[VIVA_TEXT_ID_BYTES];
    if (text.ptr == NULL || !uuid_bytes(text, parsed) || all_zero(parsed, sizeof parsed)) return false;
    memcpy(ident, parsed, sizeof parsed);
    return true;
}

bool viva_text_account_id(core_str_t text, uint8_t account[VIVA_TEXT_ID_BYTES]) {
    uint8_t parsed[VIVA_TEXT_ID_BYTES];
    if (!argtext_wallet_id_valid(text)) return false;
    if (text.len == UUID_TEXT) {
        if (!uuid_bytes(text, parsed)) return false;
    } else if (text.len == HEX_TEXT) {
        if (!hex_bytes(text, parsed)) return false;
    } else {
        decimal_bytes(text, parsed);
    }
    if (all_zero(parsed, sizeof parsed)) return false;
    memcpy(account, parsed, sizeof parsed);
    return true;
}
