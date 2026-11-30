#include <string.h>

#include "systems/club/viva/vivawire/src/vivawire_internal.h"

enum { UUID_TEXT_BYTES = 36, HEX_TEXT_BYTES = 32, DECIMAL_ID_MAX = 19, IBAN_HEAD = 4, IBAN_MODULUS = 97 };

static bool all_zero(const uint8_t *bytes, size_t count) {
    size_t index;
    for (index = 0; index < count; index++) {
        if (bytes[index] != 0) return false;
    }
    return true;
}

bool viva_uuid(core_str_t text, uint8_t id[CLUB_ID_BYTES]) {
    uint8_t parsed[CLUB_ID_BYTES];
    if (text.ptr == NULL || !club_id_from_uuid_text(parsed, text.ptr, text.len) || all_zero(parsed, sizeof parsed)) {
        return false;
    }
    memcpy(id, parsed, sizeof parsed);
    return true;
}

static int hex_value(char byte) {
    if (byte >= '0' && byte <= '9') return byte - '0';
    if (byte >= 'a' && byte <= 'f') return byte - 'a' + 10;
    if (byte >= 'A' && byte <= 'F') return byte - 'A' + 10;
    return -1;
}

static bool hex_id(core_str_t text, uint8_t account[CLUB_ID_BYTES]) {
    size_t index;
    for (index = 0; index < CLUB_ID_BYTES; index++) {
        int high = hex_value(text.ptr[2 * index]);
        int low = hex_value(text.ptr[2 * index + 1]);
        if (high < 0 || low < 0) return false;
        account[index] = (uint8_t)((high << 4) | low);
    }
    return true;
}

static bool decimal_id(core_str_t text, uint8_t account[CLUB_ID_BYTES]) {
    uint64_t value;
    size_t index;
    if (text.len > DECIMAL_ID_MAX || text.ptr[0] == '0' || !viva_digits_u64(text, &value)) return false;
    memset(account, 0, CLUB_ID_BYTES);
    for (index = 0; index < sizeof value; index++) account[index] = (uint8_t)(value >> (8u * index));
    return true;
}

bool viva_account_id(core_str_t text, uint8_t account[CLUB_ID_BYTES]) {
    uint8_t parsed[CLUB_ID_BYTES];
    bool fine;
    if (text.ptr == NULL || text.len == 0) return false;
    if (text.len == UUID_TEXT_BYTES) fine = club_id_from_uuid_text(parsed, text.ptr, text.len);
    else if (text.len == HEX_TEXT_BYTES) fine = hex_id(text, parsed);
    else fine = decimal_id(text, parsed);
    if (!fine || all_zero(parsed, sizeof parsed)) return false;
    memcpy(account, parsed, sizeof parsed);
    return true;
}

static bool upper(char byte) {
    return byte >= 'A' && byte <= 'Z';
}

static bool digit(char byte) {
    return byte >= '0' && byte <= '9';
}

static uint32_t mod_add(uint32_t remainder, char byte) {
    if (digit(byte)) return (remainder * 10u + (uint32_t)(byte - '0')) % IBAN_MODULUS;
    return (remainder * 100u + (uint32_t)(byte - 'A' + 10)) % IBAN_MODULUS;
}

bool viva_iban_ok(core_str_t iban) {
    uint32_t remainder = 0;
    size_t index;
    if (iban.ptr == NULL || iban.len < WALLET_IBAN_MIN || iban.len > WALLET_IBAN_MAX) return false;
    if (!upper(iban.ptr[0]) || !upper(iban.ptr[1]) || !digit(iban.ptr[2]) || !digit(iban.ptr[3])) return false;
    for (index = 0; index < iban.len; index++) {
        char byte = iban.ptr[(index + IBAN_HEAD) % iban.len];
        if (!upper(byte) && !digit(byte)) return false;
        remainder = mod_add(remainder, byte);
    }
    return remainder == 1;
}

bool viva_iban_clean(core_str_t raw, char out[WALLET_IBAN_MAX], uint8_t *len) {
    char clean[WALLET_IBAN_MAX];
    core_str_t view = {clean, 0};
    size_t index;
    if (raw.ptr == NULL || raw.len > VIVA_IBAN_RAW_MAX) return false;
    for (index = 0; index < raw.len; index++) {
        char byte = raw.ptr[index];
        if (byte == ' ') continue;
        if (view.len == WALLET_IBAN_MAX) return false;
        clean[view.len++] = byte >= 'a' && byte <= 'z' ? (char)(byte - 'a' + 'A') : byte;
    }
    if (!viva_iban_ok(view)) return false;
    memset(out, 0, WALLET_IBAN_MAX);
    memcpy(out, clean, view.len);
    *len = (uint8_t)view.len;
    return true;
}
