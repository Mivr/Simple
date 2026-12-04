#include <string.h>

#include "lib/view/argcode/argcode.h"
#include "lib/view/argtext/argtext.h"
#include "systems/outside/viva/viva_parse/src/viva_parse_part.h"

enum { UUID_TEXT = 36, HEX_TEXT = 32, NUMBER_BYTES = 8, NOT_HEX = 16 };

static const uint8_t uuid_pair_at[VIVA_PARSE_ID_BYTES] = {0, 2, 4, 6, 9, 11, 14, 16, 19, 21, 24, 26, 28, 30, 32, 34};
static const uint8_t uuid_dash_at[] = {8, 13, 18, 23};

static uint8_t hex_value(char symbol) {
    if (symbol >= '0' && symbol <= '9') return (uint8_t)(symbol - '0');
    if (symbol >= 'a' && symbol <= 'f') return (uint8_t)(symbol - 'a' + 10);
    if (symbol >= 'A' && symbol <= 'F') return (uint8_t)(symbol - 'A' + 10);
    return NOT_HEX;
}

static bool hex_pair(const char *text, uint8_t *byte) {
    uint8_t high = hex_value(text[0]), low = hex_value(text[1]);
    if (high == NOT_HEX || low == NOT_HEX) return false;
    *byte = (uint8_t)((high << 4) | low);
    return true;
}

static bool all_zero(const uint8_t *bytes, size_t count) {
    for (size_t place = 0; place < count; place++) {
        if (bytes[place] != 0) return false;
    }
    return true;
}

static bool uuid_bytes(core_str_t text, uint8_t ident[VIVA_PARSE_ID_BYTES]) {
    if (text.len != UUID_TEXT) return false;
    for (size_t place = 0; place < sizeof uuid_dash_at; place++) {
        if (text.ptr[uuid_dash_at[place]] != '-') return false;
    }
    for (size_t place = 0; place < VIVA_PARSE_ID_BYTES; place++) {
        if (!hex_pair(text.ptr + uuid_pair_at[place], &ident[place])) return false;
    }
    return true;
}

static bool hex_bytes(core_str_t text, uint8_t ident[VIVA_PARSE_ID_BYTES]) {
    for (size_t place = 0; place < VIVA_PARSE_ID_BYTES; place++) {
        if (!hex_pair(text.ptr + 2u * place, &ident[place])) return false;
    }
    return true;
}

static void decimal_bytes(core_str_t text, uint8_t ident[VIVA_PARSE_ID_BYTES]) {
    uint64_t value = 0;
    for (size_t place = 0; place < text.len; place++) value = value * 10u + (uint64_t)(text.ptr[place] - '0');
    memset(ident, 0, VIVA_PARSE_ID_BYTES);
    for (size_t place = 0; place < NUMBER_BYTES; place++) ident[place] = (uint8_t)(value >> (8u * place));
}

bool viva_parse_uuid(core_str_t text, uint8_t ident[VIVA_PARSE_ID_BYTES]) {
    uint8_t parsed[VIVA_PARSE_ID_BYTES];
    if (text.ptr == NULL || !uuid_bytes(text, parsed) || all_zero(parsed, sizeof parsed)) return false;
    memcpy(ident, parsed, sizeof parsed);
    return true;
}

bool viva_parse_account_id(core_str_t text, uint8_t account[VIVA_PARSE_ID_BYTES]) {
    uint8_t parsed[VIVA_PARSE_ID_BYTES];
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

bool viva_parse_iban_clean(core_str_t raw, char out[BANK_IBAN_MAX], uint8_t *length) {
    char clean[BANK_IBAN_MAX];
    size_t kept = 0;
    if (raw.ptr == NULL || raw.len > VIVA_PARSE_IBAN_RAW_MAX) return false;
    for (size_t place = 0; place < raw.len; place++) {
        char byte = raw.ptr[place];
        if (byte == ' ') continue;
        if (kept == BANK_IBAN_MAX) return false;
        clean[kept++] = byte >= 'a' && byte <= 'z' ? (char)(byte - 'a' + 'A') : byte;
    }
    if (!argcode_iban_valid((core_str_t){clean, kept})) return false;
    memset(out, 0, BANK_IBAN_MAX);
    memcpy(out, clean, kept);
    *length = (uint8_t)kept;
    return true;
}
