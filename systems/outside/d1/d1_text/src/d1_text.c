#include <string.h>

#include "systems/outside/d1/d1_text/d1_text.h"

enum { UUID_TEXT_BYTES = 36, NOT_HEX = 16, HEX_BASE = 16, HEX_SYMBOLS = 16, CONTINUATION_MASK = 0xC0, CONTINUATION_BITS = 0x80 };

static const char hex_symbols[HEX_SYMBOLS + 1] = "0123456789abcdef";
static const uint8_t text_at[D1_TEXT_ID_BYTES] = {0, 2, 4, 6, 9, 11, 14, 16, 19, 21, 24, 26, 28, 30, 32, 34};
static const uint8_t dash_at[] = {8, 13, 18, 23};
static const uint64_t fnv_basis = 0xcbf29ce484222325u;
static const uint64_t fnv_prime = 0x100000001b3u;

static uint8_t hex_value(char symbol) {
    for (uint8_t place = 0; place < HEX_SYMBOLS; place++) {
        if (hex_symbols[place] == symbol) return place;
    }
    return NOT_HEX;
}

static bool hex_pair(const char *text, uint8_t *byte) {
    uint8_t high = hex_value(text[0]), low = hex_value(text[1]);
    if (high == NOT_HEX || low == NOT_HEX) return false;
    *byte = high * HEX_BASE + low;
    return true;
}

bool d1_text_uuid(core_str_t text, uint8_t ident[D1_TEXT_ID_BYTES]) {
    uint8_t parsed[D1_TEXT_ID_BYTES];
    if (text.ptr == NULL || text.len != UUID_TEXT_BYTES) return false;
    for (size_t place = 0; place < sizeof dash_at; place++) {
        if (text.ptr[dash_at[place]] != '-') return false;
    }
    for (size_t place = 0; place < D1_TEXT_ID_BYTES; place++) {
        if (!hex_pair(text.ptr + text_at[place], &parsed[place])) return false;
    }
    memcpy(ident, parsed, sizeof parsed);
    return true;
}

bool d1_text_all_zero(const uint8_t *bytes, size_t count) {
    for (size_t place = 0; place < count; place++) {
        if (bytes[place] != 0) return false;
    }
    return true;
}

uint64_t d1_text_notes_hash(core_str_t notes) {
    uint64_t hash = fnv_basis;
    if (notes.ptr == NULL) return hash;
    for (size_t place = 0; place < notes.len; place++) {
        hash ^= (uint8_t)notes.ptr[place];
        hash *= fnv_prime;
    }
    return hash;
}

core_str_t d1_text_cut(core_str_t text, size_t most) {
    size_t cut = most;
    if (text.len <= most) return text;
    while (cut > 0 && ((uint8_t)text.ptr[cut] & CONTINUATION_MASK) == CONTINUATION_BITS) cut--;
    return (core_str_t){text.ptr, cut};
}
