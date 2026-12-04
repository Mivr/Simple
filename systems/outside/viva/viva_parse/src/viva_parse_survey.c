#include <string.h>

#include "systems/outside/viva/viva_parse/src/viva_parse_part.h"

enum { TOP_SUCCESS, TOP_ERROR_CODE, TOP_TRANSACTIONS, TOP_ACCESS_TOKEN, TOP_EXPIRES_IN, TOP_KEYS };

static const char *const top_keys[TOP_KEYS] = {"Success", "ErrorCode", "Transactions", "access_token", "expires_in"};

static uint8_t shape_of(jpull_kind_t kind) {
    if (kind == JP_BEGIN_OBJ) return VIVA_PARSE_SHAPE_OBJECT;
    if (kind == JP_BEGIN_ARR) return VIVA_PARSE_SHAPE_ARRAY;
    return VIVA_PARSE_SHAPE_OTHER;
}

static bool count_list(viva_parse_reader *reader, viva_parse_survey *survey) {
    jpull_kind_t kind = viva_parse_next_token(reader);
    survey->first_offset = viva_parse_body_offset(reader);
    survey->count = 0;
    while (kind != JP_END_ARR) {
        if (!viva_parse_skip(reader, kind)) return false;
        if (survey->count < UINT32_MAX) survey->count++;
        kind = viva_parse_next_token(reader);
    }
    return true;
}

static void take_success(viva_parse_survey *survey, jpull_kind_t kind) {
    survey->success = VIVA_PARSE_FLAG_BAD;
    if (kind == JP_TRUE) survey->success = VIVA_PARSE_FLAG_TRUE;
    if (kind == JP_FALSE) survey->success = VIVA_PARSE_FLAG_FALSE;
}

static void take_error_code(viva_parse_survey *survey, const viva_parse_reader *reader, jpull_kind_t kind) {
    uint64_t value;
    if (kind == JP_NULL) return;
    if (viva_parse_value_u64(reader, kind, UINT32_MAX, &value)) survey->error_code = (uint32_t)value;
    else survey->error_bad = true;
}

static bool survey_member(viva_parse_reader *reader, viva_parse_survey *survey, uint8_t key) {
    jpull_kind_t kind = viva_parse_next_token(reader);
    if (key == TOP_SUCCESS) take_success(survey, kind);
    if (key == TOP_ERROR_CODE) take_error_code(survey, reader, kind);
    if (key != TOP_TRANSACTIONS) return viva_parse_skip(reader, kind);
    survey->list = shape_of(kind);
    if (kind == JP_BEGIN_ARR) return count_list(reader, survey);
    return viva_parse_skip(reader, kind);
}

static bool survey_object(viva_parse_reader *reader, viva_parse_survey *survey) {
    uint32_t seen = 0;
    for (;;) {
        jpull_kind_t kind = viva_parse_next_token(reader);
        uint8_t key;
        if (kind == JP_END_OBJ) return true;
        if (kind != JP_KEY) return false;
        key = viva_parse_key_index(&reader->tok, top_keys, TOP_KEYS);
        if (key < TOP_KEYS && (seen & (1u << key)) != 0) return false;
        if (key < TOP_KEYS) seen |= 1u << key;
        if (!survey_member(reader, survey, key)) return false;
    }
}

static bool survey_root(viva_parse_reader *reader, viva_parse_survey *survey, jpull_kind_t kind) {
    if (kind == JP_BEGIN_OBJ) return survey_object(reader, survey);
    if (kind == JP_BEGIN_ARR) return count_list(reader, survey);
    return viva_parse_skip(reader, kind);
}

bool viva_parse_survey_body(viva_parse_walker *walker, core_str_t body) {
    viva_parse_reader *reader = &walker->reader;
    viva_parse_survey *survey = &walker->survey;
    jpull_kind_t kind;
    memset(survey, 0, sizeof *survey);
    if (!viva_parse_reader_open(reader, body, 0)) return false;
    kind = viva_parse_next_token(reader);
    survey->shape = shape_of(kind);
    if (!survey_root(reader, survey, kind)) return false;
    return viva_parse_next_token(reader) == JP_END;
}
