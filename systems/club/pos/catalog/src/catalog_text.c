#include <string.h>

#include "systems/club/pos/catalog/src/catalog_internal.h"

enum { ASCII_CASE_GAP = 0x20, CLUB_PREFIX_BYTES = 5, DECIMAL_DIGITS = 10 };

static const char pos_nothing[] = "";

static size_t utf8_length(const uint8_t *bytes, size_t left) {
    uint8_t low = 0x80, high = 0xBF;
    size_t length, index;
    if (bytes[0] < 0x80) return 1;
    if (bytes[0] >= 0xC2 && bytes[0] <= 0xDF) {
        length = 2;
    } else if (bytes[0] >= 0xE0 && bytes[0] <= 0xEF) {
        length = 3;
        if (bytes[0] == 0xE0) low = 0xA0;
        if (bytes[0] == 0xED) high = 0x9F;
    } else if (bytes[0] >= 0xF0 && bytes[0] <= 0xF4) {
        length = 4;
        if (bytes[0] == 0xF0) low = 0x90;
        if (bytes[0] == 0xF4) high = 0x8F;
    } else {
        return 0;
    }
    if (length > left || bytes[1] < low || bytes[1] > high) return 0;
    for (index = 2; index < length; index++) {
        if (bytes[index] < 0x80 || bytes[index] > 0xBF) return 0;
    }
    return length;
}

static bool utf8_ok(const uint8_t *bytes, size_t count) {
    size_t at = 0;
    while (at < count) {
        size_t length = utf8_length(bytes + at, count - at);
        if (length == 0) return false;
        at += length;
    }
    return true;
}

static size_t text_length(const char *text, size_t bytes) {
    const char *nul = memchr(text, 0, bytes);
    return nul == NULL ? bytes : (size_t)(nul - text);
}

bool pos_all_zero(const void *bytes, size_t count) {
    const uint8_t *byte = bytes;
    size_t index;
    for (index = 0; index < count; index++) {
        if (byte[index] != 0) return false;
    }
    return true;
}

bool pos_text_ok(const char *text, size_t bytes) {
    size_t length = text_length(text, bytes);
    return pos_all_zero(text + length, bytes - length) && utf8_ok((const uint8_t *)text, length);
}

bool pos_request_name_ok(const char *name) {
    size_t length, index;
    if (!pos_text_ok(name, POS_NAME_BYTES)) return false;
    length = text_length(name, POS_NAME_BYTES);
    if (length == 0 || name[0] == ' ' || name[length - 1u] == ' ') return false;
    for (index = 0; index < length; index++) {
        unsigned char byte = (unsigned char)name[index];
        if (byte < 0x20 || byte == 0x7F) return false;
    }
    return true;
}

core_str_t pos_text(const char *text, size_t bytes) {
    core_str_t view = {text, text_length(text, bytes)};
    return view;
}

core_str_t pos_empty_text(void) {
    core_str_t view = {pos_nothing, 0};
    return view;
}

static unsigned char ascii_lower(unsigned char byte) {
    return byte >= 'A' && byte <= 'Z' ? (unsigned char)(byte + ASCII_CASE_GAP) : byte;
}

static size_t fold_at(char *text, size_t bytes, size_t at) {
    unsigned char lead = (unsigned char)text[at], next;
    if (lead != 0xD0 || at + 1u >= bytes) {
        text[at] = (char)ascii_lower(lead);
        return 1;
    }
    next = (unsigned char)text[at + 1u];
    if (next >= 0x80 && next <= 0x8F) {
        text[at] = (char)0xD1;
        text[at + 1u] = (char)(next + 0x10);
    } else if (next >= 0x90 && next <= 0x9F) {
        text[at + 1u] = (char)(next + 0x20);
    } else if (next >= 0xA0 && next <= 0xAF) {
        text[at] = (char)0xD1;
        text[at + 1u] = (char)(next - 0x20);
    }
    return 2;
}

void pos_fold_case(char *text, size_t bytes) {
    size_t at = 0;
    while (at < bytes) at += fold_at(text, bytes, at);
}

static core_str_t folded_copy(core_str_t text, char *buffer) {
    core_str_t view = {buffer, text.len};
    if (text.len > 0) memcpy(buffer, text.ptr, text.len);
    pos_fold_case(buffer, text.len);
    return view;
}

bool pos_fold_equal(core_str_t left, core_str_t right) {
    char left_folded[POS_NAME_BYTES], right_folded[POS_NAME_BYTES];
    if (left.len != right.len || left.len > POS_NAME_BYTES) return false;
    return core_str_eq(folded_copy(left, left_folded), folded_copy(right, right_folded));
}

bool pos_fold_contains(core_str_t hay, core_str_t needle) {
    char hay_folded[POS_NAME_BYTES], needle_folded[POS_NAME_BYTES];
    if (hay.len > POS_NAME_BYTES || needle.len > hay.len) return false;
    return core_str_find(folded_copy(hay, hay_folded), folded_copy(needle, needle_folded)) != CORE_NPOS;
}

bool pos_inv_equal(const char *left, const char *right) {
    size_t index;
    for (index = 0; index < POS_INV_BYTES; index++) {
        if (ascii_lower((unsigned char)left[index]) != ascii_lower((unsigned char)right[index])) return false;
    }
    return true;
}

void pos_club_inv(uint32_t key, char *inv) {
    char digits[DECIMAL_DIGITS];
    size_t count = 0, index;
    memset(inv, 0, POS_INV_BYTES);
    memcpy(inv, "CLUB-", CLUB_PREFIX_BYTES);
    do {
        digits[count++] = (char)('0' + key % 10u);
        key /= 10u;
    } while (key != 0);
    for (index = 0; index < count; index++) inv[CLUB_PREFIX_BYTES + index] = digits[count - 1u - index];
}

int pos_text_order(core_str_t left, core_str_t right) {
    size_t shorter = left.len < right.len ? left.len : right.len;
    int order = shorter == 0 ? 0 : memcmp(left.ptr, right.ptr, shorter);
    if (order != 0) return order;
    if (left.len == right.len) return 0;
    return left.len < right.len ? -1 : 1;
}
