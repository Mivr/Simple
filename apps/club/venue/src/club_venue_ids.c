#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/venue/src/club_venue_part.h"

enum { DECIMAL_BASE = 10 };

static const char *const key_names[VENUE_KEYS] = {
    "ICASH_DOOR_REGISTERS", "ICASH_BAR_REGISTERS", "ICASH_CASH_PAY_TYPES", "ICASH_CARD_PAY_TYPES", "ICASH_TIP_ITEMS",
    "VIVA_TILL_TERMINALS",  "VIVA_SALES_FROM",     "D1_BRAND_1",           "D1_BRAND_2",           "D1_BRAND_3",
    "D1_BRAND_4",           "D1_BRAND_5",          "D1_BRAND_6",           "D1_BRAND_7",           "D1_BRAND_8"};

static const char *const rule_texts[VENUE_RULES] = {
    "is valid",
    "is not a comma list of whole numbers 1 to 4294967295 without leading zeros",
    "lists more than its limit (8 ids, 4 tip items or 16 terminals)",
    "repeats an id",
    "shares an id with ICASH_DOOR_REGISTERS",
    "shares an id with ICASH_CASH_PAY_TYPES",
    "is not a comma list of items of 1 to 20 printable bytes",
    "is missing while other iCash map keys are set",
    "is not a day YYYY-MM-DD",
    "is not '<outside id> <address> <name>'",
    "does not start with a lowercase canonical uuid",
    "has an address that is not 1 to 40 printable bytes",
    "has a name that is not 1 to 28 bytes of UTF-8 text without control bytes",
    "repeats the outside id of an earlier brand"};


const char *club_venue_key_name(uint32_t key) { return key < VENUE_KEYS ? key_names[key] : "an unknown key"; }

const char *club_venue_rule_text(uint32_t rule) { return rule < VENUE_RULES ? rule_texts[rule] : "breaks an unknown rule"; }

bool club_venue_present(core_str_t value) { return value.ptr != NULL && value.len > 0; }

uint8_t club_venue_length(size_t length) {
    uint8_t counted = 0;
    while (counted < length && counted < UINT8_MAX) counted++;
    return counted;
}

static bool next_part(core_str_t *rest, core_str_t *part) {
    core_str_t whole = *rest;
    if (rest->ptr == NULL) return false;
    if (!core_str_split_once(whole, (core_str_t){",", 1}, part, rest)) {
        *part = whole;
        *rest = (core_str_t){NULL, 0};
    }
    return true;
}

static bool strict_id(core_str_t part, uint32_t *value) {
    uint32_t parsed = 0;
    if (part.len == 0 || part.ptr[0] == '0') return false;
    for (size_t index = 0; index < part.len; index++) {
        unsigned char byte = (unsigned char)part.ptr[index];
        uint32_t digit = (uint32_t)byte - (uint32_t)'0';
        if (byte < '0' || byte > '9' || parsed > (UINT32_MAX - digit) / DECIMAL_BASE) return false;
        parsed = parsed * DECIMAL_BASE + digit;
    }
    *value = parsed;
    return true;
}

static bool held(const uint32_t *ids, uint8_t count, uint32_t value) {
    for (uint8_t index = 0; index < count; index++) {
        if (ids[index] == value) return true;
    }
    return false;
}

club_venue_rule club_venue_ids(core_str_t text, uint32_t *ids, uint8_t most, uint8_t *count) {
    core_str_t rest = text;
    core_str_t part;
    uint32_t value = 0;
    *count = 0;
    while (next_part(&rest, &part)) {
        if (*count >= most) return VENUE_TOO_MANY;
        if (!strict_id(part, &value)) return VENUE_NOT_IDS;
        if (held(ids, *count, value)) return VENUE_REPEATED;
        ids[*count] = value;
        (*count)++;
    }
    return VENUE_OK;
}

static bool printable(core_str_t part) {
    for (size_t index = 0; index < part.len; index++) {
        if ((unsigned char)part.ptr[index] < '!' || (unsigned char)part.ptr[index] > '~') return false;
    }
    return true;
}

club_venue_rule club_venue_tip_parts(core_str_t text, icash_tills_set *tills) {
    core_str_t rest = text;
    core_str_t part;
    while (next_part(&rest, &part)) {
        if (tills->tip_count >= ICASH_TILLS_TIPS) return VENUE_TOO_MANY;
        if (part.len == 0 || part.len > ICASH_TILLS_TIP_BYTES || !printable(part)) return VENUE_NOT_TIPS;
        memcpy(tills->tip + (size_t)tills->tip_count * ICASH_TILLS_TIP_BYTES, part.ptr, part.len);
        tills->tip_bytes[tills->tip_count] = club_venue_length(part.len);
        tills->tip_count++;
    }
    return VENUE_OK;
}
