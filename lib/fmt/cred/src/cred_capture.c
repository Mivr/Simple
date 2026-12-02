#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/cred/src/cred_internal.h"
#include "lib/fmt/jpull/jpull.h"

enum { ESCAPE_BYTES = 6, ESCAPE_DIGITS_FROM = 2, FIRST_VISIBLE = 0x21, LAST_VISIBLE = 0x7E, NO_RULE = CRED_RULES };

typedef enum { KEY_DIFFERENT, KEY_PLAIN, KEY_ESCAPED } cred_key_match;

typedef struct {
    jpull_t parser;
    core_str_t body;
    cred_captured *captured;
    uint64_t depth;
} cred_scan;

static bool rule_known(const cred_captured *captured, core_str_t name) {
    for (uint8_t index = 0; index < captured->count; index++) {
        if (core_str_eq(captured->names[index], name)) {
            return true;
        }
    }
    return false;
}

static cred_rc read_rule(core_str_t rules, uint64_t offset, cred_captured *captured) {
    cred_segment segment;
    core_str_t name;
    if (!cred_read_segment(rules, offset, &segment) || segment.kind != CRED_TAKEN) {
        return CRED_MALFORMED;
    }
    if (cred_segment_rc(rules, offset, segment) != CRED_OK || captured->count >= CRED_RULES) {
        return CRED_MALFORMED;
    }
    name = cred_payload(rules, offset, segment);
    if (rule_known(captured, name)) {
        return CRED_MALFORMED;
    }
    captured->names[captured->count] = name;
    captured->count++;
    return CRED_OK;
}

static cred_rc read_rules(core_str_t rules, cred_captured *captured) {
    uint64_t offset = 0;
    if (rules.ptr == NULL || rules.len == 0) {
        return CRED_MALFORMED;
    }
    while (offset < rules.len) {
        cred_rc verdict = read_rule(rules, offset, captured);
        if (verdict != CRED_OK) {
            return verdict;
        }
        offset += CRED_HEADER_BYTES + captured->names[captured->count - 1].len;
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

static cred_key_match key_match(core_str_t body, uint64_t offset, core_str_t name) {
    uint64_t matched = 0;
    bool escaped = false;
    while (offset < body.len && body.ptr[offset] != '"') {
        uint64_t used = unit_bytes(body, offset, name, matched);
        if (used == 0) {
            return KEY_DIFFERENT;
        }
        escaped = escaped || used > 1;
        offset += used;
        matched++;
    }
    if (offset >= body.len || matched != name.len) {
        return KEY_DIFFERENT;
    }
    return escaped ? KEY_ESCAPED : KEY_PLAIN;
}

static uint8_t find_rule(const cred_scan *scan, uint64_t quote, bool *escaped) {
    for (uint8_t index = 0; index < scan->captured->count; index++) {
        cred_key_match match = key_match(scan->body, quote + 1, scan->captured->names[index]);
        if (match != KEY_DIFFERENT) {
            *escaped = match == KEY_ESCAPED;
            return index;
        }
    }
    return NO_RULE;
}

static cred_rc take_value(const cred_scan *scan, uint64_t quote, core_str_t *value) {
    uint64_t first = quote + 1;
    uint64_t offset = first;
    while (offset < scan->body.len && scan->body.ptr[offset] != '"') {
        unsigned char symbol = (unsigned char)scan->body.ptr[offset];
        if (symbol == '\\' || symbol < FIRST_VISIBLE || symbol > LAST_VISIBLE) {
            return CRED_MALFORMED;
        }
        offset++;
    }
    if (offset >= scan->body.len || offset == first) {
        return CRED_MALFORMED;
    }
    if (offset - first > CRED_OUT_MAX) {
        return CRED_TOO_LONG;
    }
    value->ptr = scan->body.ptr + first;
    value->len = offset - first;
    return CRED_OK;
}

static cred_rc take_member(cred_scan *scan, uint64_t quote) {
    jpull_tok_t token;
    bool escaped = false;
    uint8_t rule = find_rule(scan, quote, &escaped);
    if (rule == NO_RULE) {
        return CRED_OK;
    }
    if (escaped) {
        return CRED_MALFORMED;
    }
    if (scan->captured->values[rule].ptr != NULL) {
        return CRED_TWICE;
    }
    if (jpull_next(&scan->parser, &token) != JP_STRING) {
        return CRED_MALFORMED;
    }
    return take_value(scan, token.offset, &scan->captured->values[rule]);
}

static cred_rc take_token(cred_scan *scan, jpull_kind_t kind, const jpull_tok_t *token) {
    if (kind == JP_BEGIN_OBJ || kind == JP_BEGIN_ARR) {
        scan->depth++;
    } else if (kind == JP_END_OBJ || kind == JP_END_ARR) {
        scan->depth--;
    } else if (kind == JP_KEY && scan->depth == 1) {
        return take_member(scan, token->offset);
    }
    return CRED_OK;
}

static cred_rc walk_members(cred_scan *scan) {
    jpull_tok_t token;
    jpull_kind_t kind = jpull_next(&scan->parser, &token);
    if (kind != JP_BEGIN_OBJ) {
        return CRED_MALFORMED;
    }
    scan->depth = 1;
    for (kind = jpull_next(&scan->parser, &token); kind != JP_END; kind = jpull_next(&scan->parser, &token)) {
        cred_rc verdict;
        if (kind == JP_ERROR || kind == JP_NEED_MORE) {
            return CRED_MALFORMED;
        }
        verdict = take_token(scan, kind, &token);
        if (verdict != CRED_OK) {
            return verdict;
        }
    }
    return CRED_OK;
}

static cred_rc scan_body(core_str_t body, cred_captured *captured) {
    cred_scan scan;
    jpull_limits_t limits = jpull_limits_default();
    cred_rc verdict;
    memset(&scan, 0, sizeof scan);
    scan.body = body;
    scan.captured = captured;
    limits.skip_overlong = true;
    if (body.ptr == NULL || !jpull_init(&scan.parser, NULL, 0, &limits) || !jpull_feed(&scan.parser, body, true)) {
        return CRED_MALFORMED;
    }
    verdict = walk_members(&scan);
    for (uint8_t index = 0; verdict == CRED_OK && index < captured->count; index++) {
        if (captured->values[index].ptr == NULL) {
            verdict = CRED_NOT_FOUND;
        }
    }
    return verdict;
}

cred_rc cred_capture(core_str_t rules, core_str_t body, cred_captured *captured) {
    cred_rc verdict;
    if (captured == NULL) {
        return CRED_MALFORMED;
    }
    memset(captured, 0, sizeof *captured);
    verdict = read_rules(rules, captured);
    if (verdict == CRED_OK) {
        verdict = scan_body(body, captured);
    }
    if (verdict != CRED_OK) {
        memset(captured, 0, sizeof *captured);
    }
    return verdict;
}
