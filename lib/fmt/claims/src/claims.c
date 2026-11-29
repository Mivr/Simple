#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/str.h"
#include "lib/fmt/claims/claims.h"
#include "lib/fmt/jpull/jpull.h"

typedef struct {
    core_str_t name;
    char *out;
    size_t cap;
    size_t depth;
    size_t matches;
    bool awaiting_value;
    claims_rc_t first_value;
    size_t value_len;
} member_scan_t;

static bool request_ok(claims_segment_t segment, core_str_t name) {
    bool segment_known = segment == CLAIMS_HEADER || segment == CLAIMS_PAYLOAD;
    return segment_known && name.ptr != NULL && name.len > 0;
}

static bool storage_ok(const void *scratch, size_t scratch_cap, const char *out, size_t cap, const size_t *len) {
    return len != NULL && out != NULL && scratch != NULL && cap > 0 && scratch_cap >= CLAIMS_SCRATCH_BYTES;
}

static void note_key(member_scan_t *scan, core_str_t key) {
    if (scan->depth == 1 && core_str_eq(key, scan->name)) {
        scan->matches++;
        scan->awaiting_value = scan->matches == 1;
    }
}

static void note_value(member_scan_t *scan, const jpull_tok_t *tok) {
    scan->awaiting_value = false;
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
    if (tok->kind == JP_KEY) {
        note_key(scan, tok->text);
        return true;
    }
    if (scan->awaiting_value) {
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

static claims_rc_t scan_object(core_str_t json, void *string_scratch, member_scan_t *scan) {
    jpull_t parser;
    jpull_tok_t tok;
    jpull_limits_t limits = jpull_limits_default();
    if (!jpull_init(&parser, string_scratch, CLAIMS_SEGMENT_MAX, &limits) || !jpull_feed(&parser, json, true)) {
        return CLAIMS_E_JSON;
    }
    for (size_t step = 0; step <= json.len; step++) {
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

static claims_rc_t find_member(core_str_t token, claims_segment_t segment, uint8_t *scratch, member_scan_t *scan) {
    claims_parts_t parts;
    size_t json_len = 0;
    claims_rc_t rc = claims_split(token, &parts);
    if (rc != CLAIMS_OK) {
        return rc;
    }
    rc = claims_decode(segment == CLAIMS_HEADER ? parts.header : parts.payload, scratch, CLAIMS_SEGMENT_MAX,
                       &json_len);
    if (rc != CLAIMS_OK) {
        return rc;
    }
    return scan_object((core_str_t){(const char *)scratch, json_len}, scratch + CLAIMS_SEGMENT_MAX, scan);
}

claims_rc_t claims_string(core_str_t token, claims_segment_t segment, core_str_t name, void *scratch,
                          size_t scratch_cap, char *out, size_t cap, size_t *len) {
    member_scan_t scan = {name, out, cap, 0, 0, false, CLAIMS_E_MISSING, 0};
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
