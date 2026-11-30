#include <string.h>

#include "systems/club/viva/vivawire/src/vivawire_internal.h"

enum { TOP_SUCCESS, TOP_ERROR_CODE, TOP_TRANSACTIONS, TOP_ACCESS_TOKEN, TOP_EXPIRES_IN, TOP_KEYS };

static const char *const top_keys[TOP_KEYS] = {"Success", "ErrorCode", "Transactions", "access_token", "expires_in"};

static uint8_t shape_of(jpull_kind_t kind) {
    if (kind == JP_BEGIN_OBJ) return VIVA_SHAPE_OBJECT;
    if (kind == JP_BEGIN_ARR) return VIVA_SHAPE_ARRAY;
    return VIVA_SHAPE_OTHER;
}

static void take_success(viva_survey_t *out, jpull_kind_t kind) {
    out->success = VIVA_FLAG_BAD;
    if (kind == JP_TRUE) out->success = VIVA_FLAG_TRUE;
    if (kind == JP_FALSE) out->success = VIVA_FLAG_FALSE;
}

static void take_error_code(viva_survey_t *out, const viva_reader_t *reader, jpull_kind_t kind) {
    uint64_t value;
    if (kind == JP_NULL) return;
    if (viva_value_u64(reader, kind, UINT32_MAX, &value)) out->error_code = (uint32_t)value;
    else out->error_bad = true;
}

static bool token_byte(char byte) {
    return (unsigned char)byte >= 0x21 && (unsigned char)byte <= 0x7E;
}

static void take_token(viva_survey_t *out, const viva_reader_t *reader, jpull_kind_t kind) {
    core_str_t text;
    size_t index;
    if (!viva_value_string(reader, kind, &text) || text.len == 0 || text.len > VIVA_TOKEN_MAX_BYTES) return;
    for (index = 0; index < text.len; index++) {
        if (!token_byte(text.ptr[index])) return;
    }
    memcpy(out->token, text.ptr, text.len);
    out->token_len = (uint16_t)text.len;
}

static void take_expires(viva_survey_t *out, const viva_reader_t *reader, jpull_kind_t kind) {
    uint64_t value;
    if (!viva_value_u64(reader, kind, VIVA_TOKEN_LIFE_MAX_S, &value) || value < VIVA_TOKEN_LIFE_MIN_S) return;
    out->expires_in = (uint32_t)value;
    out->expires_ok = true;
}

static bool survey_member(viva_reader_t *reader, viva_survey_t *out, uint8_t key) {
    jpull_kind_t kind = viva_reader_next(reader);
    if (key == TOP_SUCCESS) take_success(out, kind);
    if (key == TOP_ERROR_CODE) take_error_code(out, reader, kind);
    if (key == TOP_TRANSACTIONS) out->list = shape_of(kind);
    if (key == TOP_ACCESS_TOKEN) take_token(out, reader, kind);
    if (key == TOP_EXPIRES_IN) take_expires(out, reader, kind);
    return viva_reader_skip(reader, kind);
}

static bool survey_object(viva_reader_t *reader, viva_survey_t *out) {
    uint32_t seen = 0;
    for (;;) {
        jpull_kind_t kind = viva_reader_next(reader);
        uint8_t key;
        if (kind == JP_END_OBJ) return true;
        if (kind != JP_KEY) return false;
        key = viva_key_index(&reader->tok, top_keys, TOP_KEYS);
        if (key < TOP_KEYS && (seen & (1u << key)) != 0) return false;
        if (key < TOP_KEYS) seen |= 1u << key;
        if (!survey_member(reader, out, key)) return false;
    }
}

bool viva_survey(viva_reader_t *reader, core_str_t body, char *scratch, viva_survey_t *out) {
    jpull_kind_t kind;
    memset(out, 0, sizeof *out);
    if (!viva_reader_open(reader, body, scratch)) return false;
    kind = viva_reader_next(reader);
    out->shape = shape_of(kind);
    if (kind == JP_BEGIN_OBJ) {
        if (!survey_object(reader, out)) return false;
    } else if (!viva_reader_skip(reader, kind)) {
        return false;
    }
    return viva_reader_next(reader) == JP_END;
}
