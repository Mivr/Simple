#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/d1/d1_parse/src/d1_parse_rules.h"

enum {
    UUID_TEXT_BYTES = 36,
    NOT_HEX = 16,
    DAY_TEXT_BYTES = 10,
    MONTH_DAY_AT = 5,
    MONTH_DAY_BYTES = 5,
    CONTINUATION_MASK = 0xC0,
    CONTINUATION_BITS = 0x80,
    LOWER_CASE_STEP = 'a' - 'A'
};

static const uint8_t text_at[D1_ID_BYTES] = {0, 2, 4, 6, 9, 11, 14, 16, 19, 21, 24, 26, 28, 30, 32, 34};
static const uint8_t dash_at[] = {8, 13, 18, 23};
static const uint64_t fnv_basis = 0xcbf29ce484222325u;
static const uint64_t fnv_prime = 0x100000001b3u;

static uint8_t hex_value(char digit) {
    if (digit >= '0' && digit <= '9') return (uint8_t)(digit - '0');
    if (digit >= 'a' && digit <= 'f') return (uint8_t)(digit - 'a' + 10);
    return NOT_HEX;
}

bool d1_parse_uuid(core_str_t text, uint8_t ident[D1_ID_BYTES]) {
    uint8_t parsed[D1_ID_BYTES];
    if (text.ptr == NULL || text.len != UUID_TEXT_BYTES) return false;
    for (size_t index = 0; index < sizeof dash_at; index++) {
        if (text.ptr[dash_at[index]] != '-') return false;
    }
    for (size_t index = 0; index < D1_ID_BYTES; index++) {
        uint8_t high = hex_value(text.ptr[text_at[index]]);
        uint8_t low = hex_value(text.ptr[text_at[index] + 1u]);
        if (high == NOT_HEX || low == NOT_HEX) return false;
        parsed[index] = (uint8_t)(high << 4 | low);
    }
    memcpy(ident, parsed, sizeof parsed);
    return true;
}

bool d1_parse_all_zero(const uint8_t *bytes, size_t count) {
    for (size_t index = 0; index < count; index++) {
        if (bytes[index] != 0) return false;
    }
    return true;
}

uint64_t d1_parse_notes_hash(core_str_t notes) {
    uint64_t hash = fnv_basis;
    if (notes.ptr == NULL) return hash;
    for (size_t index = 0; index < notes.len; index++) {
        hash ^= (uint8_t)notes.ptr[index];
        hash *= fnv_prime;
    }
    return hash;
}

core_str_t d1_parse_cut(core_str_t text, size_t most) {
    size_t cut = most;
    if (text.len <= most) return text;
    while (cut > 0 && ((uint8_t)text.ptr[cut] & CONTINUATION_MASK) == CONTINUATION_BITS) cut--;
    return (core_str_t){text.ptr, cut};
}

static bool is_space(uint8_t byte) { return byte == ' ' || (byte >= '\t' && byte <= '\r'); }

static char slug_char(uint8_t byte) {
    if (byte >= 'A' && byte <= 'Z') return (char)(byte + LOWER_CASE_STEP);
    if ((byte >= 'a' && byte <= 'z') || (byte >= '0' && byte <= '9')) return (char)byte;
    if (byte == '-' || is_space(byte)) return '-';
    return '\0';
}

size_t d1_parse_slug_body(core_str_t name, char body[D1_PARSE_SLUG_BODY], bool *fits) {
    size_t len = 0;
    *fits = true;
    for (size_t index = 0; index < name.len; index++) {
        char next = slug_char((uint8_t)name.ptr[index]);
        if (next == '\0' || (next == '-' && len > 0 && body[len - 1] == '-')) continue;
        if (len == D1_PARSE_SLUG_BODY) {
            *fits = false;
            return 0;
        }
        body[len++] = next;
    }
    return len;
}

size_t d1_parse_slug_join(const d1_parse_row *row, int32_t local_day, char out[D1_PARSE_NAME_MAX]) {
    char day[DAY_TEXT_BYTES];
    size_t len = row->slug_len;
    memset(out, 0, D1_PARSE_NAME_MAX);
    if (!row->slug_fits || len > D1_PARSE_SLUG_BODY) return 0;
    if (eutime_day_to_text(local_day, day, sizeof day) != DAY_TEXT_BYTES) return 0;
    memcpy(out, row->slug_body, len);
    out[len] = '-';
    memcpy(out + len + 1, day + MONTH_DAY_AT, MONTH_DAY_BYTES);
    return len + D1_PARSE_SLUG_SUFFIX;
}
