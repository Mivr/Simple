#include <string.h>

#include "systems/money/pos/changes/src/changes_part.h"

enum { ASCII_CASE_GAP = 0x20, CLUB_PREFIX_BYTES = 5, DECIMAL_DIGITS = 10, SPACE_BYTE = 0x20, DELETE_BYTE = 0x7F };

static size_t text_length(const char *text, size_t bytes) {
    const char *nul = memchr(text, 0, bytes);
    return nul == NULL ? bytes : (size_t)(nul - text);
}

bool changes_all_zero(const void *bytes, size_t count) {
    const uint8_t *byte = bytes;
    for (size_t index = 0; index < count; index++) {
        if (byte[index] != 0) return false;
    }
    return true;
}

core_str_t changes_text(const char *text, size_t bytes) {
    core_str_t view = {text, text_length(text, bytes)};
    return view;
}

bool changes_request_name_ok(const char *name) {
    size_t length = text_length(name, POS_NAME_BYTES);
    if (!items_text_ok(name, POS_NAME_BYTES) || length == 0) return false;
    if (name[0] == ' ' || name[length - 1u] == ' ') return false;
    for (size_t index = 0; index < length; index++) {
        unsigned char byte = (unsigned char)name[index];
        if (byte < SPACE_BYTE || byte == DELETE_BYTE) return false;
    }
    return true;
}

static unsigned char ascii_lower(unsigned char byte) {
    return byte >= 'A' && byte <= 'Z' ? (unsigned char)(byte + ASCII_CASE_GAP) : byte;
}

bool changes_inv_equal(const char *left, const char *right) {
    for (size_t index = 0; index < POS_INV_BYTES; index++) {
        if (ascii_lower((unsigned char)left[index]) != ascii_lower((unsigned char)right[index])) return false;
    }
    return true;
}

void changes_club_inv(uint32_t key, char *inv) {
    char digits[DECIMAL_DIGITS];
    size_t count = 0;
    memset(inv, 0, POS_INV_BYTES);
    memcpy(inv, "CLUB-", CLUB_PREFIX_BYTES);
    do {
        digits[count++] = (char)('0' + key % 10u);
        key /= 10u;
    } while (key != 0);
    for (size_t index = 0; index < count; index++) inv[CLUB_PREFIX_BYTES + index] = digits[count - 1u - index];
}

bool changes_price_ok(int32_t price_cents) {
    return price_cents >= 0 && price_cents <= POS_PRICE_MAX_CENTS;
}

bool changes_group_known(const items_menu *menu, uint32_t group) {
    return group != 0 && changes_group_at(menu, group) != CHANGES_MISSING;
}
