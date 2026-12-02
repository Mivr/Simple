#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/cred/src/cred_scan.h"

enum { ESCAPE_BYTES = 6, ESCAPE_DIGITS_FROM = 2 };

static bool name_known(const cred_ruleset *set, core_str_t name) {
    for (uint8_t index = 0; index < set->count; index++) {
        if (core_str_eq(set->rules[index].name, name)) {
            return true;
        }
    }
    return false;
}

static cred_rc add_rule(cred_ruleset *set, const cred_rule *rule) {
    bool secret = rule->kind == CRED_TAKEN;
    if (name_known(set, rule->name) || (secret && set->secrets >= CRED_RULES)) {
        return CRED_MALFORMED;
    }
    if (!secret && set->plains >= CRED_PLAIN_MAX) {
        return CRED_MALFORMED;
    }
    set->rules[set->count] = *rule;
    set->count++;
    set->secrets += secret ? 1 : 0;
    set->plains += secret ? 0 : 1;
    return CRED_OK;
}

cred_rc cred_rules_read(core_str_t rules, cred_ruleset *set) {
    uint64_t offset = 0;
    memset(set, 0, sizeof *set);
    if (rules.ptr == NULL || rules.len == 0) {
        return CRED_MALFORMED;
    }
    while (offset < rules.len) {
        cred_rule rule;
        cred_segment segment;
        if (!cred_read_rule(rules, offset, &rule) || add_rule(set, &rule) != CRED_OK) {
            return CRED_MALFORMED;
        }
        (void)cred_read_segment(rules, offset, &segment);
        offset += CRED_HEADER_BYTES + segment.bytes;
    }
    return CRED_OK;
}

static bool escape_equals(core_str_t body, uint64_t offset, char wanted) {
    unsigned value = 0;
    if (body.len - offset < ESCAPE_BYTES || body.ptr[offset + 1] != 'u') {
        return false;
    }
    for (uint64_t index = ESCAPE_DIGITS_FROM; index < ESCAPE_BYTES; index++) {
        int digit = core_parse_hex_nibble(body.ptr[offset + index]);
        if (digit < 0) {
            return false;
        }
        value = value * 16 + (unsigned)digit;
    }
    return value == (unsigned char)wanted;
}

static uint64_t unit_bytes(core_str_t body, uint64_t offset, core_str_t name, uint64_t matched) {
    if (matched >= name.len) {
        return 0;
    }
    if (body.ptr[offset] != '\\') {
        return body.ptr[offset] == name.ptr[matched] ? 1 : 0;
    }
    return escape_equals(body, offset, name.ptr[matched]) ? ESCAPE_BYTES : 0;
}

cred_key_match cred_key_compare(core_str_t body, uint64_t offset, core_str_t name) {
    uint64_t matched = 0;
    bool escaped = false;
    while (offset < body.len && body.ptr[offset] != '"') {
        uint64_t used = unit_bytes(body, offset, name, matched);
        if (used == 0) {
            return CRED_KEY_DIFFERENT;
        }
        escaped = escaped || used > 1;
        offset += used;
        matched++;
    }
    if (offset >= body.len || matched != name.len) {
        return CRED_KEY_DIFFERENT;
    }
    return escaped ? CRED_KEY_ESCAPED : CRED_KEY_PLAIN;
}

core_str_t cred_sight_text(core_str_t body, const cred_sighting *sighting, uint8_t which) {
    core_str_t text = {body.ptr + sighting->start[which], sighting->bytes[which]};
    return text;
}

static void set_plain_names(const cred_ruleset *set, cred_captured *captured) {
    for (uint8_t index = 0; index < set->count; index++) {
        if (set->rules[index].kind != CRED_TAKEN) {
            captured->plain_names[captured->plain_count] = set->rules[index].name;
            captured->plain_count++;
        }
    }
}

cred_rc cred_capture(core_str_t rules, core_str_t body, cred_captured *captured) {
    cred_ruleset set;
    cred_rc verdict;
    if (captured == NULL) {
        return CRED_MALFORMED;
    }
    memset(captured, 0, sizeof *captured);
    if (cred_rules_read(rules, &set) != CRED_OK) {
        return CRED_MALFORMED;
    }
    set_plain_names(&set, captured);
    verdict = cred_scan_body(body, &set);
    if (verdict != CRED_OK) {
        return verdict;
    }
    cred_judge_plains(body, &set, captured);
    return cred_judge_secrets(body, &set, captured);
}
