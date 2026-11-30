#include <string.h>

#include "systems/club/viva/vivawire/src/vivawire_internal.h"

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

bool viva_account_id(core_str_t text, uint8_t account[CLUB_ID_BYTES]) {
    uint8_t parsed[CLUB_ID_BYTES];
    if (!wallet_id_from_text(text, parsed) || all_zero(parsed, sizeof parsed)) return false;
    memcpy(account, parsed, sizeof parsed);
    return true;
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
    if (!wallet_iban_ok(view)) return false;
    memset(out, 0, WALLET_IBAN_MAX);
    memcpy(out, clean, view.len);
    *len = (uint8_t)view.len;
    return true;
}
