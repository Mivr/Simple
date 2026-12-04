#include <string.h>

#include "systems/outside/icash/icash_parse_menu/src/icash_parse_menu_part.h"

enum { TOP_STATUS, TOP_MESSAGE, TOP_DATA, TOP_KEYS };

enum { DATA_LIST, DATA_TOTAL, DATA_SALE_ITEM_ID, DATA_SESSION_ID, DATA_GROUP_ID, DATA_MODE, DATA_KEYS };

static const char *const top_keys[TOP_KEYS] = {"status", "error_message", "data"};

static const char *const data_keys[DATA_KEYS] = {"Data",       "TotalRecords",    "SaleItemID",
                                                 "session_id", "SaleItemGroupID", "mode"};

static void take_message(menu_survey *survey, const menu_reader *reader, jpull_kind_t kind) {
    core_str_t text;
    if (!icash_parse_menu_value_string(reader, kind, &text)) return;
    survey->message = icash_parse_menu_message_class(text);
    survey->reason_len = icash_parse_menu_reason(text, survey->reason);
}

static void take_status(menu_survey *survey, const menu_reader *reader, jpull_kind_t kind) {
    core_str_t text = reader->token.text;
    survey->status = MENU_STATUS_BAD;
    if ((kind != JP_NUMBER && kind != JP_STRING) || reader->token.overlong) return;
    if (icash_parse_menu_text_is(text, "0")) survey->status = MENU_STATUS_ZERO;
    if (icash_parse_menu_text_is(text, "1")) survey->status = MENU_STATUS_ONE;
}

static uint8_t shape_of(jpull_kind_t kind) {
    if (kind == JP_BEGIN_OBJ) return MENU_SHAPE_OBJECT;
    if (kind == JP_BEGIN_ARR) return MENU_SHAPE_ARRAY;
    return MENU_SHAPE_OTHER;
}

static void take_group_id(menu_survey *survey, const menu_reader *reader, jpull_kind_t kind) {
    uint32_t value;
    if (icash_parse_menu_value_u32(reader, kind, false, &value) && value <= ICASH_PARSE_MENU_GROUP_ID_MAX) {
        survey->group_id = value;
    }
}

static void take_mode(menu_survey *survey, const menu_reader *reader, jpull_kind_t kind) {
    core_str_t text;
    survey->mode = MENU_MODE_OTHER;
    if (!icash_parse_menu_value_string(reader, kind, &text)) return;
    if (icash_parse_menu_text_is(text, "created")) survey->mode = MENU_MODE_CREATED;
    if (icash_parse_menu_text_is(text, "updated")) survey->mode = MENU_MODE_UPDATED;
}

static void take_data_member(menu_survey *survey, const menu_reader *reader, uint8_t key, jpull_kind_t kind) {
    uint32_t value;
    if (key == DATA_LIST) survey->list = shape_of(kind);
    if (key == DATA_TOTAL && kind != JP_NULL) {
        survey->total_ok = icash_parse_menu_value_u32(reader, kind, true, &survey->total);
    }
    if (key == DATA_SALE_ITEM_ID && icash_parse_menu_value_u32(reader, kind, false, &value)) survey->sale_item_id = value;
    if (key == DATA_GROUP_ID) take_group_id(survey, reader, kind);
    if (key == DATA_MODE) take_mode(survey, reader, kind);
}

static bool seen_once(uint32_t *seen, uint8_t key, uint8_t count) {
    if (key >= count) return true;
    if ((*seen & (1u << key)) != 0) return false;
    *seen |= 1u << key;
    return true;
}

static bool survey_data(menu_reader *reader, menu_survey *survey) {
    uint32_t seen = 0;
    for (;;) {
        jpull_kind_t kind = icash_parse_menu_reader_next(reader);
        uint8_t key;
        if (kind == JP_END_OBJ) return true;
        if (kind != JP_KEY) return false;
        key = icash_parse_menu_key_index(&reader->token, data_keys, DATA_KEYS);
        if (!seen_once(&seen, key, DATA_KEYS)) return false;
        kind = icash_parse_menu_reader_next(reader);
        if (key < DATA_KEYS) take_data_member(survey, reader, key, kind);
        if (!icash_parse_menu_reader_skip(reader, kind)) return false;
    }
}

static bool survey_member(menu_reader *reader, menu_survey *survey, uint8_t key) {
    jpull_kind_t kind = icash_parse_menu_reader_next(reader);
    if (key == TOP_STATUS) take_status(survey, reader, kind);
    if (key == TOP_MESSAGE) take_message(survey, reader, kind);
    if (key == TOP_DATA) survey->data = shape_of(kind);
    if (key == TOP_DATA && kind == JP_BEGIN_OBJ) return survey_data(reader, survey);
    return icash_parse_menu_reader_skip(reader, kind);
}

static bool survey_top(menu_reader *reader, menu_survey *survey) {
    uint32_t seen = 0;
    if (icash_parse_menu_reader_next(reader) != JP_BEGIN_OBJ) return false;
    for (;;) {
        jpull_kind_t kind = icash_parse_menu_reader_next(reader);
        uint8_t key;
        if (kind == JP_END_OBJ) return icash_parse_menu_reader_next(reader) == JP_END;
        if (kind != JP_KEY) return false;
        key = icash_parse_menu_key_index(&reader->token, top_keys, TOP_KEYS);
        if (!seen_once(&seen, key, TOP_KEYS)) return false;
        if (!survey_member(reader, survey, key)) return false;
    }
}

bool icash_parse_menu_survey(menu_reader *reader, core_str_t body, menu_survey *survey) {
    memset(survey, 0, sizeof *survey);
    if (!icash_parse_menu_reader_open(reader, body)) return false;
    return survey_top(reader, survey);
}
