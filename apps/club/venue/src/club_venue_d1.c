#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/venue/src/club_venue_part.h"
#include "lib/ds/textparts/textparts.h"

enum { UUID_TEXT_BYTES = 36, URL_AT = UUID_TEXT_BYTES + 1, NIBBLES = 16, CONTROL_LAST = 0x1F, DELETE_BYTE = 0x7F };

static const uint8_t dash_places[] = {8, 13, 18, 23};
static const uint8_t byte_places[D1_ID_BYTES] = {0, 2, 4, 6, 9, 11, 14, 16, 19, 21, 24, 26, 28, 30, 32, 34};
static const uint8_t high_nibbles[NIBBLES] = {0x00, 0x10, 0x20, 0x30, 0x40, 0x50, 0x60, 0x70,
                                              0x80, 0x90, 0xa0, 0xb0, 0xc0, 0xd0, 0xe0, 0xf0};
static const char lower_digits[] = "0123456789abcdef";

static bool nibble_of(char letter, uint8_t *nibble) {
    for (uint8_t value = 0; value < NIBBLES; value++) {
        if (lower_digits[value] != letter) continue;
        *nibble = value;
        return true;
    }
    return false;
}

static bool uuid_lower(const char *text, uint8_t ident[D1_ID_BYTES]) {
    uint8_t parsed[D1_ID_BYTES];
    for (size_t index = 0; index < sizeof dash_places; index++) {
        if (text[dash_places[index]] != '-') return false;
    }
    for (size_t index = 0; index < D1_ID_BYTES; index++) {
        uint8_t high = 0;
        uint8_t low = 0;
        if (!nibble_of(text[byte_places[index]], &high) || !nibble_of(text[byte_places[index] + 1u], &low)) return false;
        parsed[index] = high_nibbles[high] | low;
    }
    memcpy(ident, parsed, sizeof parsed);
    return true;
}

static bool address_ok(core_str_t url) {
    if (url.len < 1 || url.len > D1_BRAND_URL_MAX) return false;
    for (size_t index = 0; index < url.len; index++) {
        if ((unsigned char)url.ptr[index] < '!' || (unsigned char)url.ptr[index] > '~') return false;
    }
    return true;
}

static bool name_ok(core_str_t name) {
    if (name.len > D1_BRAND_NAME_MAX) return false;
    for (size_t index = 0; index < name.len; index++) {
        unsigned char byte = (unsigned char)name.ptr[index];
        if (byte <= CONTROL_LAST || byte == DELETE_BYTE) return false;
    }
    return textparts_count(name) > 0;
}

static club_venue_rule brand_parse(core_str_t value, uint8_t slot, d1_brand_row *row) {
    core_str_t rest;
    core_str_t url;
    core_str_t name;
    if (value.len <= URL_AT || value.ptr[UUID_TEXT_BYTES] != ' ') return VENUE_NOT_A_BRAND;
    if (!uuid_lower(value.ptr, row->outside)) return VENUE_NOT_AN_OUTSIDE_ID;
    rest = (core_str_t){value.ptr + URL_AT, value.len - URL_AT};
    if (!core_str_split_once(rest, (core_str_t){" ", 1}, &url, &name)) return VENUE_NOT_A_BRAND;
    if (!address_ok(url)) return VENUE_NOT_AN_ADDRESS;
    if (!name_ok(name)) return VENUE_NOT_A_NAME;
    row->brand = slot;
    row->name_bytes = club_venue_length(name.len);
    row->url_bytes = club_venue_length(url.len);
    memcpy(row->name, name.ptr, name.len);
    memcpy(row->url, url.ptr, url.len);
    return VENUE_OK;
}

static bool seen_before(const club_venue_brands *brands, const uint8_t outside[D1_ID_BYTES]) {
    for (uint8_t index = 0; index < brands->fixed.count && index < CLUB_VENUE_BRAND_KEYS; index++) {
        if (memcmp(brands->rows[index].outside, outside, D1_ID_BYTES) == 0) return true;
    }
    return false;
}

static club_venue_rule one_brand(core_str_t value, uint8_t slot, club_venue_brands *brands) {
    d1_brand_row *row = &brands->rows[brands->fixed.count];
    club_venue_rule rule = brand_parse(value, slot, row);
    if (rule != VENUE_OK) return rule;
    if (seen_before(brands, row->outside)) return VENUE_SAME_BRAND;
    brands->fixed.count++;
    return VENUE_OK;
}

club_venue_refusal club_venue_brands_parse(const core_str_t values[CLUB_VENUE_BRAND_KEYS], club_venue_brands *brands) {
    club_venue_key key = VENUE_KEY_BRAND_FIRST;
    memset(brands, 0, sizeof *brands);
    for (uint8_t slot = 1; slot <= CLUB_VENUE_BRAND_KEYS; slot++) {
        club_venue_rule rule = VENUE_OK;
        if (club_venue_present(values[slot - 1u])) rule = one_brand(values[slot - 1u], slot, brands);
        if (rule != VENUE_OK) {
            memset(brands, 0, sizeof *brands);
            return (club_venue_refusal){.rule = rule, .key = key};
        }
        key++;
    }
    return (club_venue_refusal){.rule = VENUE_OK, .key = VENUE_KEY_DOOR};
}
