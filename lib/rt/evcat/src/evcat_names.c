#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evcat/src/evcat_internal.h"

static const uint8_t SCALAR_BYTES[] = {0, 1, 2, 4, 8, 1, 2, 4, 8, 1};

static const char *const SCALAR_NAMES[] = {"", "u8", "u16", "u32", "u64", "i8", "i16", "i32", "i64", "char"};

static bool scalar_known(ev_scalar scalar) {
    return (uint32_t)scalar >= EV_U8 && (uint32_t)scalar <= EV_CHAR;
}

uint32_t evcat_scalar_bytes(ev_scalar scalar) {
    if (!scalar_known(scalar)) return 0;
    return SCALAR_BYTES[scalar];
}

bool evcat_scalar_signed(ev_scalar scalar) {
    return scalar == EV_I8 || scalar == EV_I16 || scalar == EV_I32 || scalar == EV_I64;
}

const char *evcat_scalar_name(ev_scalar scalar) {
    if (!scalar_known(scalar)) return "";
    return SCALAR_NAMES[scalar];
}

size_t evcat_name_bytes(const char *name) {
    size_t bytes = 0;
    if (name == NULL) return 0;
    while (bytes <= EV_MAX_NAME_BYTES && name[bytes] != '\0') bytes++;
    return bytes;
}

static bool word_start(char letter) {
    return letter >= 'a' && letter <= 'z';
}

static bool word_rest(char letter) {
    return word_start(letter) || (letter >= '0' && letter <= '9') || letter == '_';
}

static bool name_letter_fits(const char *name, size_t position) {
    if (position == 0 || name[position - 1] == '.') return word_start(name[position]);
    if (name[position] == '.') return true;
    return word_rest(name[position]);
}

uint32_t evcat_name_words(const char *name) {
    size_t bytes = evcat_name_bytes(name);
    uint32_t words = 1;
    if (bytes == 0 || bytes > EV_MAX_NAME_BYTES || name[bytes - 1] == '.') return 0;
    for (size_t position = 0; position < bytes; position++) {
        if (!name_letter_fits(name, position)) return 0;
        if (name[position] == '.') words++;
    }
    return words;
}

size_t evcat_first_word_bytes(const char *name) {
    size_t bytes = 0;
    if (name == NULL) return 0;
    while (bytes <= EV_MAX_NAME_BYTES && name[bytes] != '\0' && name[bytes] != '.') bytes++;
    return bytes;
}

bool evcat_same_name(const char *left, const char *right) {
    size_t bytes = evcat_name_bytes(left);
    if (left == NULL || right == NULL || bytes != evcat_name_bytes(right)) return false;
    return memcmp(left, right, bytes) == 0;
}
