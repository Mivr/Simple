#include <string.h>

#include "systems/money/books/rules/src/rules_part.h"

enum {
    RULES_FOLDED_BYTES = 2,
    RULES_CYRILLIC_LEAD = 0xD0,
    RULES_CYRILLIC_NEXT = 0xD1,
    RULES_CAPITAL_FIRST = 0x90,
    RULES_CAPITAL_MIDDLE = 0xA0,
    RULES_CAPITAL_LAST = 0xAF,
    RULES_CASE_STEP = 0x20
};

static const char *const rules_fee_words[] = {"fee", "\xD1\x82\xD0\xB0\xD0\xBA\xD1\x81\xD0\xB0",
                                              "\xD0\xBA\xD0\xBE\xD0\xBC\xD0\xB8\xD1\x81\xD0\xB8\xD0\xBE\xD0\xBD"};

static unsigned char rules_lower(unsigned char byte) {
    return byte >= 'A' && byte <= 'Z' ? (unsigned char)(byte + RULES_CASE_STEP) : byte;
}

static size_t rules_fold_at(core_str_t text, size_t place, unsigned char folded[RULES_FOLDED_BYTES]) {
    unsigned char byte = (unsigned char)text.ptr[place], second;
    folded[0] = rules_lower(byte);
    folded[1] = 0;
    if (byte != RULES_CYRILLIC_LEAD || place + 1u >= text.len) return 1;
    second = (unsigned char)text.ptr[place + 1u];
    folded[1] = second;
    if (second >= RULES_CAPITAL_FIRST && second < RULES_CAPITAL_MIDDLE) folded[1] = (unsigned char)(second + RULES_CASE_STEP);
    if (second >= RULES_CAPITAL_MIDDLE && second <= RULES_CAPITAL_LAST) {
        folded[0] = RULES_CYRILLIC_NEXT;
        folded[1] = (unsigned char)(second - RULES_CASE_STEP);
    }
    return RULES_FOLDED_BYTES;
}

static bool rules_folded_at(core_str_t text, size_t place, core_str_t needle) {
    unsigned char folded[RULES_FOLDED_BYTES];
    size_t matched = 0;
    while (matched < needle.len) {
        size_t step;
        if (place >= text.len) return false;
        step = rules_fold_at(text, place, folded);
        for (size_t byte = 0; byte < step; byte++) {
            if (matched >= needle.len || folded[byte] != (unsigned char)needle.ptr[matched]) return false;
            matched++;
        }
        place += step;
    }
    return true;
}

bool rules_names_a_fee(core_str_t reference) {
    if (reference.ptr == NULL) return false;
    for (size_t word = 0; word < sizeof rules_fee_words / sizeof rules_fee_words[0]; word++) {
        core_str_t needle = core_str_from_cstr(rules_fee_words[word]);
        for (size_t place = 0; place < reference.len; place++) {
            if (rules_folded_at(reference, place, needle)) return true;
        }
    }
    return false;
}

static size_t rules_digits_of(core_str_t number, char *digits) {
    size_t written = 0;
    for (size_t position = 0; position < number.len; position++) {
        if (number.ptr[position] < '0' || number.ptr[position] > '9') continue;
        if (written == RULES_NUMBER_DIGITS_MAX) return 0;
        digits[written++] = number.ptr[position];
    }
    return written;
}

bool rules_number_in(core_str_t number, core_str_t reference) {
    char digits[RULES_NUMBER_DIGITS_MAX];
    size_t length;
    if (number.ptr == NULL || reference.ptr == NULL) return false;
    length = rules_digits_of(number, digits);
    for (size_t place = 0; length > 0 && place + length <= reference.len; place++) {
        if (memcmp(reference.ptr + place, digits, length) == 0) return true;
    }
    return false;
}
