#include <string.h>

#include "systems/club/icash/icashwire/src/icashwire_internal.h"

enum { TOP_STATUS, TOP_MESSAGE, TOP_DATA, TOP_KEYS };

enum { DATA_LIST, DATA_TOTAL, DATA_SALE_ITEM_ID, DATA_SESSION_ID, DATA_GROUP_ID, DATA_MODE, DATA_KEYS };

static const char *const top_keys[TOP_KEYS] = {"status", "error_message", "data"};

static const char *const data_keys[DATA_KEYS] = {"Data",       "TotalRecords",    "SaleItemID",
                                                 "session_id", "SaleItemGroupID", "mode"};

uint8_t icash_message_class(core_str_t text) {
    if (icash_text_is(text, "Session expired") || icash_text_is(text, "Missing value for ses")) {
        return ICASH_MESSAGE_SESSION_LOST;
    }
    if (icash_text_starts(text, "Access denied") || icash_text_is(text, "Authentication Error")) {
        return ICASH_MESSAGE_ACCESS_DENIED;
    }
    if (icash_text_is(text, "Bad signature or nonce")) return ICASH_MESSAGE_BAD_SIGNATURE;
    if (icash_text_starts(text, "sort must be in list")) return ICASH_MESSAGE_SORT_REFUSED;
    return ICASH_MESSAGE_OTHER;
}

static void take_message(icash_survey_t *out, const icash_reader_t *reader, jpull_kind_t kind) {
    core_str_t text;
    size_t keep, index;
    if (!icash_value_string(reader, kind, &text)) return;
    out->message = icash_message_class(text);
    keep = icash_cut_text(text, ICASH_REASON_BYTES);
    for (index = 0; index < keep; index++) {
        unsigned char byte = (unsigned char)text.ptr[index];
        out->reason[index] = byte < 0x20 || byte == 0x7F ? ' ' : (char)byte;
    }
    out->reason_len = (uint8_t)keep;
}

static void take_status(icash_survey_t *out, const icash_reader_t *reader, jpull_kind_t kind) {
    core_str_t text = reader->tok.text;
    out->status = ICASH_TOP_STATUS_BAD;
    if ((kind != JP_NUMBER && kind != JP_STRING) || reader->tok.overlong) return;
    if (icash_text_is(text, "0")) out->status = ICASH_TOP_STATUS_ZERO;
    if (icash_text_is(text, "1")) out->status = ICASH_TOP_STATUS_ONE;
}

static bool ses_char(char byte) {
    return (byte >= '0' && byte <= '9') || (byte >= 'A' && byte <= 'Z') || (byte >= 'a' && byte <= 'z');
}

static void take_session_id(icash_survey_t *out, const icash_reader_t *reader, jpull_kind_t kind) {
    core_str_t text;
    size_t index;
    if (!icash_value_string(reader, kind, &text) || text.len == 0 || text.len > ICASH_SES_BYTES) return;
    for (index = 0; index < text.len; index++) {
        if (!ses_char(text.ptr[index])) return;
    }
    memcpy(out->ses, text.ptr, text.len);
    out->ses_len = (uint8_t)text.len;
}

static uint8_t shape_of(jpull_kind_t kind) {
    if (kind == JP_BEGIN_OBJ) return ICASH_SHAPE_OBJECT;
    if (kind == JP_BEGIN_ARR) return ICASH_SHAPE_ARRAY;
    return ICASH_SHAPE_OTHER;
}

static void take_group_id(icash_survey_t *out, const icash_reader_t *reader, jpull_kind_t kind) {
    uint32_t value;
    if (icash_value_u32(reader, kind, false, &value) && value <= ICASH_GROUP_ID_MAX) out->group_id = value;
}

static void take_mode(icash_survey_t *out, const icash_reader_t *reader, jpull_kind_t kind) {
    core_str_t text;
    out->mode = ICASH_MODE_OTHER;
    if (!icash_value_string(reader, kind, &text)) return;
    if (icash_text_is(text, "created")) out->mode = ICASH_MODE_CREATED;
    if (icash_text_is(text, "updated")) out->mode = ICASH_MODE_UPDATED;
}

static void take_data_member(icash_survey_t *out, const icash_reader_t *reader, uint8_t key, jpull_kind_t kind) {
    uint32_t value;
    if (key == DATA_LIST) out->list = shape_of(kind);
    if (key == DATA_TOTAL && kind != JP_NULL) out->total_ok = icash_value_u32(reader, kind, true, &out->total);
    if (key == DATA_SALE_ITEM_ID && icash_value_u32(reader, kind, false, &value)) out->sale_item_id = value;
    if (key == DATA_SESSION_ID) take_session_id(out, reader, kind);
    if (key == DATA_GROUP_ID) take_group_id(out, reader, kind);
    if (key == DATA_MODE) take_mode(out, reader, kind);
}

static bool survey_data(icash_reader_t *reader, icash_survey_t *out) {
    uint32_t seen = 0;
    for (;;) {
        jpull_kind_t kind = icash_reader_next(reader);
        uint8_t key;
        if (kind == JP_END_OBJ) return true;
        if (kind != JP_KEY) return false;
        key = icash_key_index(&reader->tok, data_keys, DATA_KEYS);
        if (key < DATA_KEYS && (seen & (1u << key)) != 0) return false;
        if (key < DATA_KEYS) seen |= 1u << key;
        kind = icash_reader_next(reader);
        if (key < DATA_KEYS) take_data_member(out, reader, key, kind);
        if (!icash_reader_skip(reader, kind)) return false;
    }
}

static bool survey_member(icash_reader_t *reader, icash_survey_t *out, uint8_t key) {
    jpull_kind_t kind = icash_reader_next(reader);
    if (key == TOP_STATUS) take_status(out, reader, kind);
    if (key == TOP_MESSAGE) take_message(out, reader, kind);
    if (key == TOP_DATA) out->data = shape_of(kind);
    if (key == TOP_DATA && kind == JP_BEGIN_OBJ) return survey_data(reader, out);
    return icash_reader_skip(reader, kind);
}

static bool survey_top(icash_reader_t *reader, icash_survey_t *out) {
    uint32_t seen = 0;
    if (icash_reader_next(reader) != JP_BEGIN_OBJ) return false;
    for (;;) {
        jpull_kind_t kind = icash_reader_next(reader);
        uint8_t key;
        if (kind == JP_END_OBJ) return icash_reader_next(reader) == JP_END;
        if (kind != JP_KEY) return false;
        key = icash_key_index(&reader->tok, top_keys, TOP_KEYS);
        if (key < TOP_KEYS && (seen & (1u << key)) != 0) return false;
        if (key < TOP_KEYS) seen |= 1u << key;
        if (!survey_member(reader, out, key)) return false;
    }
}

bool icash_survey(icash_reader_t *reader, core_str_t body, char *scratch, icash_survey_t *out) {
    memset(out, 0, sizeof *out);
    if (!icash_reader_open(reader, body, scratch)) return false;
    return survey_top(reader, out);
}
