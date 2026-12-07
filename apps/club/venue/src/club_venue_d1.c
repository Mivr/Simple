#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/venue/club_venue.h"
#include "lib/ds/textparts/textparts.h"

enum {
    UUID_TEXT_BYTES = 36,
    URL_AT = UUID_TEXT_BYTES + 1,
    NIBBLE_BITS = 4,
    NIBBLE_MOST = 15,
    HEX_LETTER_BASE = 10,
    CONTROL_LAST = 0x1F,
    DELETE_BYTE = 0x7F,
    NOT_HEX = 0xFF
};

static const uint8_t dash_places[] = {8, 13, 18, 23};

static bool dash_place(size_t position) {
    for (size_t index = 0; index < sizeof dash_places; index++) {
        if (dash_places[index] == position) return true;
    }
    return false;
}

static uint8_t lower_nibble(char letter) {
    if (letter >= '0' && letter <= '9') return (uint8_t)(letter - '0');
    if (letter >= 'a' && letter <= 'f') return (uint8_t)(letter - 'a' + HEX_LETTER_BASE);
    return NOT_HEX;
}

static bool uuid_lower(const char *text, uint8_t ident[D1_ID_BYTES]) {
    uint8_t parsed[D1_ID_BYTES];
    uint32_t nibbles = 0;
    memset(parsed, 0, sizeof parsed);
    for (size_t position = 0; position < UUID_TEXT_BYTES; position++) {
        uint8_t value = lower_nibble(text[position]);
        if (dash_place(position) != (text[position] == '-')) return false;
        if (dash_place(position)) continue;
        if (value > NIBBLE_MOST) return false;
        parsed[nibbles / 2u] = (uint8_t)(parsed[nibbles / 2u] | value << (nibbles % 2u == 0 ? NIBBLE_BITS : 0));
        nibbles++;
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

static uint8_t brand_parse(core_str_t value, uint8_t slot, d1_brand_row *row) {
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
    row->name_bytes = (uint8_t)name.len;
    row->url_bytes = (uint8_t)url.len;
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

static uint8_t one_brand(core_str_t value, uint8_t slot, club_venue_brands *brands) {
    d1_brand_row *row = &brands->rows[brands->fixed.count];
    uint8_t rule = brand_parse(value, slot, row);
    if (rule != VENUE_OK) return rule;
    if (seen_before(brands, row->outside)) return VENUE_SAME_BRAND;
    brands->fixed.count = (uint8_t)(brands->fixed.count + 1u);
    return VENUE_OK;
}

club_venue_refusal club_venue_brands_parse(const core_str_t values[CLUB_VENUE_BRAND_KEYS], club_venue_brands *brands) {
    memset(brands, 0, sizeof *brands);
    for (uint8_t slot = 0; slot < CLUB_VENUE_BRAND_KEYS; slot++) {
        uint8_t rule;
        if (!club_venue_present(values[slot])) continue;
        rule = one_brand(values[slot], (uint8_t)(slot + 1u), brands);
        if (rule == VENUE_OK) continue;
        memset(brands, 0, sizeof *brands);
        return (club_venue_refusal){.rule = rule, .key = (uint8_t)(VENUE_KEY_BRAND_FIRST + slot)};
    }
    return (club_venue_refusal){.rule = VENUE_OK, .key = 0};
}
