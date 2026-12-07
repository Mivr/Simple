#include <string.h>

#include "lib/fmt/cred/src/cred_scan.h"
#include "lib/fmt/jutf8/jutf8.h"

enum {
    DIGITS_MAX = 20,
    FIRST_VISIBLE = 0x21,
    LAST_VISIBLE = 0x7E,
    ESCAPE_BYTES = 6,
    PAIR_BYTES = 12,
    LEAD_FOUR = 0xF0,
    LEAD_THREE = 0xE0,
    LEAD_TWO = 0xC0,
    SEEN_TWICE = 2,
    LAST_DIGIT = 9,
    DECIMAL_BASE = 10,
    ESCAPE_FIRST_HEX_AT = 2,
    ESCAPE_SECOND_HEX_AT = 3
};

typedef struct cred_plain_result {
    uint8_t state;
    uint64_t number;
    core_str_t text;
} cred_plain_result;

static bool visible_only(core_str_t text) {
    for (uint64_t index = 0; index < text.len; index++) {
        unsigned char symbol = (unsigned char)text.ptr[index];
        if (symbol == '\\' || symbol < FIRST_VISIBLE || symbol > LAST_VISIBLE) {
            return false;
        }
    }
    return text.len > 0;
}

static cred_rc secret_rc(core_str_t body, const cred_sighting *sighting) {
    core_str_t text;
    if (sighting->escaped) {
        return CRED_MALFORMED;
    }
    if (sighting->seen >= SEEN_TWICE || sighting->parents >= SEEN_TWICE) {
        return CRED_TWICE;
    }
    if (sighting->seen == 0) {
        return CRED_NOT_FOUND;
    }
    if (sighting->type[0] != CRED_VALUE_STRING) {
        return CRED_MALFORMED;
    }
    text = cred_sight_text(body, sighting, 0);
    if (!visible_only(text)) {
        return CRED_MALFORMED;
    }
    return text.len > CRED_VALUE_MAX ? CRED_TOO_LONG : CRED_OK;
}

cred_rc cred_judge_secrets(core_str_t body, const cred_ruleset *set, cred_captured *captured) {
    for (uint8_t index = 0; index < set->count; index++) {
        cred_rc verdict = set->rules[index].kind == CRED_TAKEN ? secret_rc(body, &set->sightings[index]) : CRED_OK;
        if (verdict != CRED_OK) {
            return verdict;
        }
    }
    for (uint8_t index = 0; index < set->count; index++) {
        if (set->rules[index].kind == CRED_TAKEN) {
            captured->names[captured->count] = set->rules[index].name;
            captured->values[captured->count] = cred_sight_text(body, &set->sightings[index], 0);
            captured->count++;
        }
    }
    return CRED_OK;
}

static bool sighting_holds(core_str_t body, const cred_sighting *sighting, const cred_piece *piece, core_str_t full) {
    for (uint8_t which = 0; which < sighting->seen; which++) {
        core_str_t secret = cred_sight_text(body, sighting, which);
        if (secret.len > CRED_VALUE_MAX) {
            return true;
        }
        if (secret.len == 0) {
            continue;
        }
        if (cred_piece_holds(piece, full, secret)) {
            return true;
        }
    }
    return false;
}

bool cred_holds_secret(core_str_t body, const cred_ruleset *set, core_str_t full, core_str_t returned) {
    cred_piece piece;
    bool holds = !cred_piece_read(&piece, returned);
    for (uint8_t index = 0; index < set->count && !holds; index++) {
        const cred_sighting *sighting = &set->sightings[index];
        if (set->rules[index].kind == CRED_TAKEN) {
            holds = sighting->seen > CRED_SIGHTS || sighting_holds(body, sighting, &piece, full);
        }
    }
    cred_wipe(&piece, sizeof piece);
    return holds;
}

static bool digits_value(core_str_t text, uint64_t *value) {
    uint64_t parsed = 0;
    if (text.len == 0 || text.len > DIGITS_MAX) {
        return false;
    }
    for (uint64_t index = 0; index < text.len; index++) {
        uint64_t digit = (uint64_t)(unsigned char)text.ptr[index] - '0';
        if (digit > LAST_DIGIT || parsed > (UINT64_MAX - digit) / DECIMAL_BASE) {
            return false;
        }
        parsed = parsed * DECIMAL_BASE + digit;
    }
    *value = parsed;
    return true;
}

static uint64_t escape_unit(core_str_t text, uint64_t offset) {
    bool unicode = text.len - offset >= ESCAPE_BYTES && text.ptr[offset + 1] == 'u';
    bool high = unicode && (text.ptr[offset + ESCAPE_FIRST_HEX_AT] == 'd' || text.ptr[offset + ESCAPE_FIRST_HEX_AT] == 'D') &&
                strchr("89abAB", text.ptr[offset + ESCAPE_SECOND_HEX_AT]) != NULL && text.ptr[offset + ESCAPE_SECOND_HEX_AT] != '\0';
    if (!unicode) {
        return CRED_SHORT_ESCAPE_BYTES;
    }
    return high ? PAIR_BYTES : ESCAPE_BYTES;
}

static uint64_t unit_of(core_str_t text, uint64_t offset) {
    unsigned char lead = (unsigned char)text.ptr[offset];
    uint64_t unit = 1;
    if (lead == '\\') {
        unit = escape_unit(text, offset);
    } else if (lead >= LEAD_FOUR) {
        unit = UTF8_MAX_LENGTH;
    } else if (lead >= LEAD_THREE) {
        unit = UTF8_BMP_MAX_LENGTH;
    } else if (lead >= LEAD_TWO) {
        unit = UTF8_MULTIBYTE_MIN_LENGTH;
    }
    return unit < text.len - offset ? unit : text.len - offset;
}

static uint64_t kept_bytes(core_str_t text, bool string, uint64_t most) {
    uint64_t offset = 0;
    while (offset < text.len) {
        uint64_t unit = string ? unit_of(text, offset) : 1;
        if (unit > most - offset) {
            break;
        }
        offset += unit;
    }
    return offset;
}

static cred_plain_result judge_text(core_str_t body, const cred_ruleset *set, uint8_t index, core_str_t full) {
    const cred_sighting *sighting = &set->sightings[index];
    uint64_t most = set->rules[index].most;
    cred_plain_result result = {CRED_PLAIN_GIVEN, 0, full};
    if (full.len > most) {
        result.state = CRED_PLAIN_CUT;
        result.text.len = kept_bytes(full, sighting->type[0] == CRED_VALUE_STRING, most);
    }
    if (cred_holds_secret(body, set, full, result.text)) {
        result = (cred_plain_result){CRED_PLAIN_REFUSED, 0, {NULL, 0}};
    }
    return result;
}

static cred_plain_result judge_number(core_str_t body, const cred_ruleset *set, uint8_t index, core_str_t full) {
    cred_plain_result result = {CRED_PLAIN_REFUSED, 0, {NULL, 0}};
    uint64_t value = 0;
    if (!digits_value(full, &value) || value > set->rules[index].most || cred_holds_secret(body, set, full, full)) {
        return result;
    }
    result.state = CRED_PLAIN_GIVEN;
    result.number = value;
    return result;
}

static cred_plain_result judge_plain(core_str_t body, const cred_ruleset *set, uint8_t index) {
    const cred_sighting *sighting = &set->sightings[index];
    cred_plain_result result = {CRED_PLAIN_ABSENT, 0, {NULL, 0}};
    if (sighting->seen == 0 && sighting->parents < SEEN_TWICE) {
        return result;
    }
    result.state = CRED_PLAIN_REFUSED;
    if (sighting->seen >= SEEN_TWICE || sighting->parents >= SEEN_TWICE || sighting->escaped || sighting->type[0] == CRED_VALUE_OTHER) {
        return result;
    }
    if (set->rules[index].kind == CRED_PLAIN_NUMBER) {
        return judge_number(body, set, index, cred_sight_text(body, sighting, 0));
    }
    return judge_text(body, set, index, cred_sight_text(body, sighting, 0));
}

void cred_judge_plains(core_str_t body, const cred_ruleset *set, cred_captured *captured) {
    uint8_t slot = 0;
    for (uint8_t index = 0; index < set->count; index++) {
        cred_plain_result result;
        if (set->rules[index].kind == CRED_TAKEN) {
            continue;
        }
        result = judge_plain(body, set, index);
        captured->plain_state[slot] = result.state;
        captured->plain_number[slot] = result.number;
        captured->plain_text[slot] = result.text;
        slot++;
    }
}
