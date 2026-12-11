#include <limits.h>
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
    const char *end = name == NULL ? NULL : memchr(name, '\0', EV_MAX_NAME_BYTES + 1u);
    if (name == NULL) return 0;
    return end == NULL ? EV_MAX_NAME_BYTES + 1u : (size_t)(end - name);
}

enum { NAME_BAD, NAME_LOWER, NAME_REST, NAME_DOT };

static const uint8_t NAME_CLASS[UCHAR_MAX + 1] = {
    ['.'] = NAME_DOT,   ['_'] = NAME_REST,  ['0'] = NAME_REST,  ['1'] = NAME_REST,  ['2'] = NAME_REST,  ['3'] = NAME_REST,
    ['4'] = NAME_REST,  ['5'] = NAME_REST,  ['6'] = NAME_REST,  ['7'] = NAME_REST,  ['8'] = NAME_REST,  ['9'] = NAME_REST,
    ['a'] = NAME_LOWER, ['b'] = NAME_LOWER, ['c'] = NAME_LOWER, ['d'] = NAME_LOWER, ['e'] = NAME_LOWER, ['f'] = NAME_LOWER,
    ['g'] = NAME_LOWER, ['h'] = NAME_LOWER, ['i'] = NAME_LOWER, ['j'] = NAME_LOWER, ['k'] = NAME_LOWER, ['l'] = NAME_LOWER,
    ['m'] = NAME_LOWER, ['n'] = NAME_LOWER, ['o'] = NAME_LOWER, ['p'] = NAME_LOWER, ['q'] = NAME_LOWER, ['r'] = NAME_LOWER,
    ['s'] = NAME_LOWER, ['t'] = NAME_LOWER, ['u'] = NAME_LOWER, ['v'] = NAME_LOWER, ['w'] = NAME_LOWER, ['x'] = NAME_LOWER,
    ['y'] = NAME_LOWER, ['z'] = NAME_LOWER,
};

static bool class_follows(uint8_t before, uint8_t now) {
    return before == NAME_DOT ? now == NAME_LOWER : now != NAME_BAD;
}

uint32_t evcat_name_words(const char *name) {
    size_t bytes = evcat_name_bytes(name);
    uint32_t words = 1;
    uint8_t before = NAME_DOT;
    if (bytes == 0 || bytes > EV_MAX_NAME_BYTES || name[bytes - 1u] == '.') return 0;
    for (size_t position = 0; position < bytes; position++) {
        uint8_t now = NAME_CLASS[(unsigned char)name[position]];
        if (!class_follows(before, now)) return 0;
        words += now == NAME_DOT;
        before = now;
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
    size_t bytes;
    if (left == NULL || right == NULL || left[0] != right[0]) return false;
    bytes = evcat_name_bytes(left);
    return bytes == evcat_name_bytes(right) && memcmp(left, right, bytes) == 0;
}
