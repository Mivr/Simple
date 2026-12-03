#include <string.h>

#include "systems/money/pos/items/src/items_part.h"

enum { ASCII_CASE_GAP = 0x20, CLUB_PREFIX_BYTES = 5, DECIMAL_DIGITS = 10 };

static const char items_nothing[] = "";

static size_t lead_length(uint8_t byte) {
    if (byte < 0x80) return 1;
    if (byte >= 0xC2 && byte <= 0xDF) return 2;
    if (byte >= 0xE0 && byte <= 0xEF) return 3;
    if (byte >= 0xF0 && byte <= 0xF4) return 4;
    return 0;
}

static bool second_ok(uint8_t lead, uint8_t second) {
    uint8_t low = lead == 0xE0 ? 0xA0 : lead == 0xF0 ? 0x90 : 0x80;
    uint8_t high = lead == 0xED ? 0x9F : lead == 0xF4 ? 0x8F : 0xBF;
    return second >= low && second <= high;
}

static size_t utf8_length(const uint8_t *bytes, size_t left) {
    size_t length = lead_length(bytes[0]);
    if (length <= 1) return length;
    if (length > left || !second_ok(bytes[0], bytes[1])) return 0;
    for (size_t index = 2; index < length; index++) {
        if (bytes[index] < 0x80 || bytes[index] > 0xBF) return 0;
    }
    return length;
}

static bool utf8_ok(const uint8_t *bytes, size_t count) {
    size_t position = 0;
    while (position < count) {
        size_t length = utf8_length(bytes + position, count - position);
        if (length == 0) return false;
        position += length;
    }
    return true;
}

static size_t text_length(const char *text, size_t bytes) {
    const char *nul = memchr(text, 0, bytes);
    return nul == NULL ? bytes : (size_t)(nul - text);
}

bool items_all_zero(const void *bytes, size_t count) {
    const uint8_t *byte = bytes;
    for (size_t index = 0; index < count; index++) {
        if (byte[index] != 0) return false;
    }
    return true;
}

bool items_text_ok(const char *text, size_t bytes) {
    if (text == NULL) return false;
    size_t length = text_length(text, bytes);
    return items_all_zero(text + length, bytes - length) && utf8_ok((const uint8_t *)text, length);
}

core_str_t items_text(const char *text, size_t bytes) {
    core_str_t view = {text, text_length(text, bytes)};
    return view;
}

core_str_t items_empty_text(void) {
    core_str_t view = {items_nothing, 0};
    return view;
}

static unsigned char ascii_lower(unsigned char byte) {
    return byte >= 'A' && byte <= 'Z' ? (unsigned char)(byte + ASCII_CASE_GAP) : byte;
}

static size_t fold_at(char *text, size_t bytes, size_t position) {
    unsigned char lead = (unsigned char)text[position], next;
    if (lead != 0xD0 || position + 1u >= bytes) {
        text[position] = (char)ascii_lower(lead);
        return 1;
    }
    next = (unsigned char)text[position + 1u];
    if (next >= 0x80 && next <= 0x8F) {
        text[position] = (char)0xD1;
        text[position + 1u] = (char)(next + 0x10);
    } else if (next >= 0x90 && next <= 0x9F) {
        text[position + 1u] = (char)(next + 0x20);
    } else if (next >= 0xA0 && next <= 0xAF) {
        text[position] = (char)0xD1;
        text[position + 1u] = (char)(next - 0x20);
    }
    return 2;
}

static core_str_t folded_copy(core_str_t text, char *buffer) {
    core_str_t view = {buffer, text.len};
    size_t position = 0;
    if (text.len > 0) memcpy(buffer, text.ptr, text.len);
    while (position < text.len) position += fold_at(buffer, text.len, position);
    return view;
}

bool items_fold_equal(core_str_t left, core_str_t right) {
    char left_folded[POS_NAME_BYTES], right_folded[POS_NAME_BYTES];
    if (left.len != right.len || left.len > POS_NAME_BYTES) return false;
    return core_str_eq(folded_copy(left, left_folded), folded_copy(right, right_folded));
}

bool items_fold_contains(core_str_t hay, core_str_t needle) {
    char hay_folded[POS_NAME_BYTES], needle_folded[POS_NAME_BYTES];
    if (hay.len > POS_NAME_BYTES || needle.len > hay.len) return false;
    return core_str_find(folded_copy(hay, hay_folded), folded_copy(needle, needle_folded)) != CORE_NPOS;
}

bool items_inv_equal(const char *left, const char *right) {
    for (size_t index = 0; index < POS_INV_BYTES; index++) {
        if (ascii_lower((unsigned char)left[index]) != ascii_lower((unsigned char)right[index])) return false;
    }
    return true;
}

void items_club_inv(uint32_t key, char *inv) {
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

int items_text_order(core_str_t left, core_str_t right) {
    size_t shorter = left.len < right.len ? left.len : right.len;
    int order = shorter == 0 ? 0 : memcmp(left.ptr, right.ptr, shorter);
    if (order != 0) return order;
    if (left.len == right.len) return 0;
    return left.len < right.len ? -1 : 1;
}
