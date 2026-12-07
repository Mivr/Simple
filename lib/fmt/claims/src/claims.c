#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/str.h"
#include "lib/fmt/claims/claims.h"
#include "lib/fmt/jpull/jpull.h"

typedef enum { WANT_STRING = 0, WANT_INTEGER, WANT_TAG } member_want_t;

enum { LIST_DEPTH = 2, DECIMAL_BASE = 10, LAST_DIGIT = 9 };

typedef struct member_scan_t {
    core_str_t name;
    member_want_t want;
    char *out;
    size_t cap;
    core_str_t tag;
    size_t depth;
    size_t matches;
    bool awaiting_value;
    bool in_list;
    bool tag_seen;
    claims_rc_t first_value;
    size_t value_len;
    int64_t number;
} member_scan_t;

static bool request_ok(claims_segment_t segment, core_str_t name) {
    bool segment_known = segment == CLAIMS_HEADER || segment == CLAIMS_PAYLOAD;
    return segment_known && name.ptr != NULL && name.len > 0;
}

static bool scratch_ok(const void *scratch, size_t scratch_cap) {
    return scratch != NULL && scratch_cap >= CLAIMS_SCRATCH_BYTES;
}

static bool storage_ok(const void *scratch, size_t scratch_cap, const char *out, size_t cap, const size_t *len) {
    return len != NULL && out != NULL && cap > 0 && scratch_ok(scratch, scratch_cap);
}

static void note_key(member_scan_t *scan, core_str_t key) {
    if (scan->depth == 1 && core_str_eq(key, scan->name)) {
        scan->matches++;
        scan->awaiting_value = scan->matches == 1;
    }
}

static void note_string(member_scan_t *scan, const jpull_tok_t *tok) {
    if (tok->kind != JP_STRING) {
        scan->first_value = CLAIMS_E_NOT_STRING;
        return;
    }
    if (tok->text.len > scan->cap - 1) {
        scan->first_value = CLAIMS_E_TOO_SMALL;
        return;
    }
    if (tok->text.len > 0) {
        memcpy(scan->out, tok->text.ptr, tok->text.len);
    }
    scan->value_len = tok->text.len;
    scan->first_value = CLAIMS_OK;
}

static bool parse_i64(core_str_t text, int64_t *value) {
    bool negative = text.len > 0 && text.ptr[0] == '-';
    uint64_t limit = negative ? (uint64_t)INT64_MAX + 1u : (uint64_t)INT64_MAX;
    uint64_t magnitude = 0;
    size_t at = negative ? 1 : 0;
    if (at == text.len) {
        return false;
    }
    for (; at < text.len; at++) {
        uint64_t digit = (uint64_t)(uint8_t)text.ptr[at] - (uint64_t)'0';
        if (digit > LAST_DIGIT || magnitude > (limit - digit) / DECIMAL_BASE) {
            return false;
        }
        magnitude = magnitude * DECIMAL_BASE + digit;
    }
    if (!negative) {
        *value = (int64_t)magnitude;
    } else {
        *value = magnitude == limit ? INT64_MIN : -(int64_t)magnitude;
    }
    return true;
}

static void note_integer(member_scan_t *scan, const jpull_tok_t *tok) {
    bool integer = tok->kind == JP_NUMBER && parse_i64(tok->text, &scan->number);
    scan->first_value = integer ? CLAIMS_OK : CLAIMS_E_NOT_INTEGER;
}

static void note_tag_value(member_scan_t *scan, const jpull_tok_t *tok) {
    if (tok->kind == JP_STRING) {
        scan->tag_seen = core_str_eq(tok->text, scan->tag);
        scan->first_value = CLAIMS_OK;
        return;
    }
    scan->in_list = tok->kind == JP_BEGIN_ARR;
    scan->first_value = scan->in_list ? CLAIMS_OK : CLAIMS_E_NOT_STRING;
}

static void note_element(member_scan_t *scan, const jpull_tok_t *tok) {
    if (tok->kind == JP_END_ARR) {
        scan->in_list = false;
        return;
    }
    if (tok->kind != JP_STRING) {
        scan->first_value = CLAIMS_E_NOT_STRING;
        return;
    }
    if (core_str_eq(tok->text, scan->tag)) {
        scan->tag_seen = true;
    }
}

static void note_value(member_scan_t *scan, const jpull_tok_t *tok) {
    scan->awaiting_value = false;
    if (scan->want == WANT_INTEGER) {
        note_integer(scan, tok);
        return;
    }
    if (scan->want == WANT_TAG) {
        note_tag_value(scan, tok);
        return;
    }
    note_string(scan, tok);
}

static size_t depth_after(size_t depth, jpull_kind_t kind) {
    if (kind == JP_BEGIN_OBJ || kind == JP_BEGIN_ARR) {
        return depth + 1;
    }
    return kind == JP_END_OBJ || kind == JP_END_ARR ? depth - 1 : depth;
}

static bool take(member_scan_t *scan, const jpull_tok_t *tok) {
    if (scan->depth == 0 && tok->kind != JP_BEGIN_OBJ) {
        return false;
    }
    if (scan->in_list && scan->depth == LIST_DEPTH) {
        note_element(scan, tok);
    } else if (tok->kind == JP_KEY) {
        note_key(scan, tok->text);
        return true;
    } else if (scan->awaiting_value) {
        note_value(scan, tok);
    }
    scan->depth = depth_after(scan->depth, tok->kind);
    return true;
}

static claims_rc_t verdict(const member_scan_t *scan) {
    if (scan->matches > 1) {
        return CLAIMS_E_TWICE;
    }
    return scan->matches == 0 ? CLAIMS_E_MISSING : scan->first_value;
}

static bool parser_ready(jpull_t *parser, core_str_t json, void *string_scratch) {
    jpull_limits_t limits = jpull_limits_default();
    return jpull_init(parser, string_scratch, CLAIMS_SEGMENT_MAX, &limits) && jpull_feed(parser, json, true);
}

static claims_rc_t scan_object(core_str_t json, void *string_scratch, member_scan_t *scan) {
    jpull_t parser;
    if (!parser_ready(&parser, json, string_scratch)) {
        return CLAIMS_E_JSON;
    }
    for (size_t step = 0; step <= json.len; step++) {
        jpull_tok_t tok;
        jpull_kind_t kind = jpull_next(&parser, &tok);
        if (kind == JP_END) {
            return verdict(scan);
        }
        if (kind == JP_ERROR || kind == JP_NEED_MORE || !take(scan, &tok)) {
            return CLAIMS_E_JSON;
        }
    }
    return CLAIMS_E_JSON;
}

static claims_rc_t decode_segment(core_str_t token, claims_segment_t segment, uint8_t *scratch, size_t *json_len) {
    claims_parts_t parts;
    claims_rc_t rc = claims_split(token, &parts);
    if (rc != CLAIMS_OK) {
        return rc;
    }
    return claims_decode(segment == CLAIMS_HEADER ? parts.header : parts.payload, scratch, CLAIMS_SEGMENT_MAX,
                         json_len);
}

static claims_rc_t find_member(core_str_t token, claims_segment_t segment, uint8_t *scratch, member_scan_t *scan) {
    size_t json_len = 0;
    claims_rc_t rc = decode_segment(token, segment, scratch, &json_len);
    if (rc != CLAIMS_OK) {
        return rc;
    }
    return scan_object((core_str_t){(const char *)scratch, json_len}, scratch + CLAIMS_SEGMENT_MAX, scan);
}

claims_rc_t claims_string(core_str_t token, claims_segment_t segment, core_str_t name, void *scratch,
                          size_t scratch_cap, char *out, size_t cap, size_t *len) {
    member_scan_t scan = {.name = name, .want = WANT_STRING, .out = out, .cap = cap, .first_value = CLAIMS_E_MISSING};
    claims_rc_t rc;
    if (len != NULL) {
        *len = 0;
    }
    if (!storage_ok(scratch, scratch_cap, out, cap, len) || !request_ok(segment, name)) {
        return CLAIMS_E_ARG;
    }
    rc = find_member(token, segment, scratch, &scan);
    if (rc != CLAIMS_OK) {
        out[0] = 0;
        return rc;
    }
    out[scan.value_len] = 0;
    *len = scan.value_len;
    return CLAIMS_OK;
}

claims_rc_t claims_i64(core_str_t token, claims_segment_t segment, core_str_t name, void *scratch,
                       size_t scratch_cap, int64_t *out) {
    member_scan_t scan = {.name = name, .want = WANT_INTEGER, .first_value = CLAIMS_E_MISSING};
    claims_rc_t rc;
    if (out != NULL) {
        *out = 0;
    }
    if (out == NULL || !scratch_ok(scratch, scratch_cap) || !request_ok(segment, name)) {
        return CLAIMS_E_ARG;
    }
    rc = find_member(token, segment, scratch, &scan);
    if (rc == CLAIMS_OK) {
        *out = scan.number;
    }
    return rc;
}

claims_rc_t claims_has_string(core_str_t token, claims_segment_t segment, core_str_t name, core_str_t value,
                              void *scratch, size_t scratch_cap, bool *found) {
    member_scan_t scan = {.name = name, .want = WANT_TAG, .tag = value, .first_value = CLAIMS_E_MISSING};
    claims_rc_t rc;
    if (found != NULL) {
        *found = false;
    }
    if (found == NULL || !scratch_ok(scratch, scratch_cap) || !request_ok(segment, name)) {
        return CLAIMS_E_ARG;
    }
    if (value.ptr == NULL && value.len > 0) {
        return CLAIMS_E_ARG;
    }
    rc = find_member(token, segment, scratch, &scan);
    if (rc == CLAIMS_OK) {
        *found = scan.tag_seen;
    }
    return rc;
}
