#include <string.h>

#include "systems/outside/icash/icash_parse_receipts/src/icash_parse_receipts_part.h"

enum { TOP_STATUS, TOP_MESSAGE, TOP_DATA, TOP_KEYS };

enum { DATA_LIST, DATA_TOTAL, DATA_SALE_ITEM_ID, DATA_SESSION_ID, DATA_GROUP_ID, DATA_MODE, DATA_KEYS };

static const char *const top_keys[TOP_KEYS] = {"status", "error_message", "data"};

static const char *const data_keys[DATA_KEYS] = {"Data",       "TotalRecords",    "SaleItemID",
                                                 "session_id", "SaleItemGroupID", "mode"};

static void take_message(receipts_survey *survey, const receipts_reader *reader, jpull_kind_t kind) {
    core_str_t text;
    if (icash_parse_receipts_value_string(reader, kind, &text)) {
        survey->message = icash_parse_receipts_message_class(text);
    }
}

static void take_status(receipts_survey *survey, const receipts_reader *reader, jpull_kind_t kind) {
    core_str_t text = reader->token.text;
    survey->status = RECEIPTS_STATUS_BAD;
    if ((kind != JP_NUMBER && kind != JP_STRING) || reader->token.overlong) return;
    if (icash_parse_receipts_text_is(text, "0")) survey->status = RECEIPTS_STATUS_ZERO;
    if (icash_parse_receipts_text_is(text, "1")) survey->status = RECEIPTS_STATUS_ONE;
}

static uint8_t shape_of(jpull_kind_t kind) {
    if (kind == JP_BEGIN_OBJ) return RECEIPTS_SHAPE_OBJECT;
    if (kind == JP_BEGIN_ARR) return RECEIPTS_SHAPE_ARRAY;
    return RECEIPTS_SHAPE_OTHER;
}

static void take_data_member(receipts_survey *survey, const receipts_reader *reader, uint8_t key, jpull_kind_t kind) {
    if (key == DATA_LIST) survey->list = shape_of(kind);
    if (key == DATA_TOTAL && kind != JP_NULL) {
        survey->total_ok = icash_parse_receipts_value_u32(reader, kind, true, &survey->total) ? 1 : 0;
    }
}

static bool seen_once(uint32_t *seen, uint8_t key, uint8_t count) {
    if (key >= count) return true;
    if ((*seen & (1u << key)) != 0) return false;
    *seen |= 1u << key;
    return true;
}

static bool survey_data(receipts_reader *reader, receipts_survey *survey) {
    uint32_t seen = 0;
    for (;;) {
        jpull_kind_t kind = icash_parse_receipts_reader_next(reader);
        uint8_t key;
        if (kind == JP_END_OBJ) return true;
        if (kind != JP_KEY) return false;
        key = icash_parse_receipts_key_index(&reader->token, data_keys, DATA_KEYS);
        if (!seen_once(&seen, key, DATA_KEYS)) return false;
        kind = icash_parse_receipts_reader_next(reader);
        if (key < DATA_KEYS) take_data_member(survey, reader, key, kind);
        if (!icash_parse_receipts_reader_skip(reader, kind)) return false;
    }
}

static bool survey_member(receipts_reader *reader, receipts_survey *survey, uint8_t key) {
    jpull_kind_t kind = icash_parse_receipts_reader_next(reader);
    if (key == TOP_STATUS) take_status(survey, reader, kind);
    if (key == TOP_MESSAGE) take_message(survey, reader, kind);
    if (key == TOP_DATA) survey->data = shape_of(kind);
    if (key == TOP_DATA && kind == JP_BEGIN_OBJ) return survey_data(reader, survey);
    return icash_parse_receipts_reader_skip(reader, kind);
}

static bool survey_top(receipts_reader *reader, receipts_survey *survey) {
    uint32_t seen = 0;
    if (icash_parse_receipts_reader_next(reader) != JP_BEGIN_OBJ) return false;
    for (;;) {
        jpull_kind_t kind = icash_parse_receipts_reader_next(reader);
        uint8_t key;
        if (kind == JP_END_OBJ) return icash_parse_receipts_reader_next(reader) == JP_END;
        if (kind != JP_KEY) return false;
        key = icash_parse_receipts_key_index(&reader->token, top_keys, TOP_KEYS);
        if (!seen_once(&seen, key, TOP_KEYS)) return false;
        if (!survey_member(reader, survey, key)) return false;
    }
}

bool icash_parse_receipts_survey(receipts_reader *reader, core_str_t body, receipts_survey *survey) {
    memset(survey, 0, sizeof *survey);
    if (!icash_parse_receipts_reader_open(reader, body)) return false;
    return survey_top(reader, survey);
}
