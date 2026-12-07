#include <string.h>

#include "lib/base/core/buf.h"
#include "systems/outside/d1/d1_parse/tests/d1_parse_bench.h"

enum { POOL_ROOM = 1048576, UUID_TEXT = 36, HEX_DIGITS = 32 };

const char fx_brand_one[] = "5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5";
const char fx_brand_two[] = "6d2e3f4a-5b6c-4d7e-9f80-a1b2c3d4e5f6";
const char fx_event_one[] = "a1a2a3a4-b1b2-4c1c-8d1d-e1e2e3e4e5e1";
const char fx_event_two[] = "a1a2a3a4-b1b2-4c1c-8d1d-e1e2e3e4e5e2";
const char fx_resv_one[] = "c0c1c2c3-d0d1-4e0e-9f0f-a0a1a2a3a401";
const char fx_resv_two[] = "c0c1c2c3-d0d1-4e0e-9f0f-a0a1a2a3a402";

static const char *const column_names[FX_COLS] = {
    "id",    "event", "tbl",    "party", "arrival", "status", "cancelled", "created", "updated", "lang",     "name", "phone",
    "email", "notes", "reason", "k",     "starts",  "ends",   "brand",     "series",  "extra",   "sold_out", "kind"};

static char doc_room[BENCH_DOC_ROOM];
static core_buf_t doc;
static size_t rows_written;
static char pool[POOL_ROOM];
static size_t pool_used;

void d1_parse_fx_reset(void) { pool_used = 0; }

static int hex_value(char digit) {
    if (digit >= '0' && digit <= '9') return digit - '0';
    if (digit >= 'a' && digit <= 'f') return digit - 'a' + 10;
    return 0;
}

void fx_id(const char *uuid, uint8_t ident[16]) {
    size_t place = 0;
    memset(ident, 0, 16);
    for (size_t index = 0; uuid[index] != '\0' && place < HEX_DIGITS; index++) {
        if (uuid[index] == '-') continue;
        ident[place / 2] = (uint8_t)(ident[place / 2] | hex_value(uuid[index]) << (place % 2 == 0 ? 4 : 0));
        place++;
    }
}

core_str_t fx_text(const char *text) { return core_str_from_cstr(text); }

void fx_doc_start(void) {
    (void)core_buf_init(&doc, doc_room, sizeof doc_room);
    rows_written = 0;
}

void d1_parse_fx_put(const char *text) { core_buf_put_str(&doc, fx_text(text)); }

void fx_put_row(const fx_row *row) {
    bool first = true;
    if (rows_written++ > 0) d1_parse_fx_put(",");
    d1_parse_fx_put("{");
    for (size_t column = 0; column < FX_COLS; column++) {
        if (row->value[column] == NULL) continue;
        d1_parse_fx_put(first ? "\"" : ",\"");
        d1_parse_fx_put(column_names[column]);
        d1_parse_fx_put("\":");
        d1_parse_fx_put(row->value[column]);
        first = false;
    }
    if (row->tail != NULL) d1_parse_fx_put(row->tail);
    d1_parse_fx_put("}");
}

void fx_open_rows(void) { d1_parse_fx_put("{\"result\":[{\"results\":["); }

void fx_close_rows(const char *result_tail, const char *top_tail) {
    d1_parse_fx_put("]");
    d1_parse_fx_put(result_tail != NULL ? result_tail : ",\"success\":true,\"meta\":{\"changes\":0}");
    d1_parse_fx_put("}]");
    d1_parse_fx_put(top_tail != NULL ? top_tail : ",\"errors\":[],\"messages\":[],\"success\":true");
    d1_parse_fx_put("}");
}

core_str_t d1_parse_fx_doc(void) { return core_buf_str(&doc); }

core_str_t fx_answer(const fx_row *rows, size_t count) {
    fx_doc_start();
    fx_open_rows();
    for (size_t index = 0; index < count; index++) fx_put_row(&rows[index]);
    fx_close_rows(NULL, NULL);
    return d1_parse_fx_doc();
}

static char *pool_take(size_t count) {
    char *place;
    if (pool_used + count + 1 > sizeof pool) return NULL;
    place = pool + pool_used;
    pool_used += count + 1;
    place[count] = '\0';
    return place;
}

const char *fx_quoted(const char *text) {
    size_t length = strlen(text);
    char *place = pool_take(length + 2);
    if (place == NULL) return "\"\"";
    place[0] = '"';
    memcpy(place + 1, text, length);
    place[length + 1] = '"';
    return place;
}

const char *fx_repeat(const char *unit, size_t times) {
    size_t length = strlen(unit);
    char *place = pool_take(length * times);
    if (place == NULL) return "";
    for (size_t count = 0; count < times; count++) memcpy(place + count * length, unit, length);
    return place;
}

fx_row fx_resv_row(const char *id_json) {
    fx_row row;
    memset(&row, 0, sizeof row);
    row.value[FX_COL_ID] = id_json;
    row.value[FX_COL_EVENT] = fx_quoted(fx_event_one);
    row.value[FX_COL_TBL] = "\"K7\"";
    row.value[FX_COL_PARTY] = "3";
    row.value[FX_COL_ARRIVAL] = "\"22:15\"";
    row.value[FX_COL_STATUS] = "\"active\"";
    row.value[FX_COL_CANCELLED] = "null";
    row.value[FX_COL_CREATED] = "\"2027-01-14T09:00:00Z\"";
    row.value[FX_COL_UPDATED] = "\"2027-01-14T09:07:00.500Z\"";
    row.value[FX_COL_LANG] = "\"en\"";
    row.value[FX_COL_NAME] = "\"Тодор Измислен\"";
    row.value[FX_COL_PHONE] = "\"+000 111 222 333\"";
    row.value[FX_COL_EMAIL] = "\"todor@guest.example\"";
    row.value[FX_COL_NOTES] = "\"Маса до прозореца\"";
    row.value[FX_COL_REASON] = "null";
    return row;
}

fx_row fx_changed_row(const char *id_json, const char *key_json) {
    fx_row row = fx_resv_row(id_json);
    row.value[FX_COL_KEY] = key_json;
    return row;
}

fx_row fx_event_row(const char *id_json) {
    fx_row row;
    memset(&row, 0, sizeof row);
    row.value[FX_COL_ID] = id_json;
    row.value[FX_COL_STARTS] = "\"2027-01-16T19:30:00+00:00\"";
    row.value[FX_COL_ENDS] = "\"2027-01-17T01:30:00+00:00\"";
    row.value[FX_COL_BRAND] = fx_quoted(fx_brand_one);
    row.value[FX_COL_STATUS] = "\"published\"";
    row.value[FX_COL_NAME] = "\"Северна вечер / North Evening\"";
    row.value[FX_COL_SERIES] = "null";
    row.value[FX_COL_EXTRA] = "null";
    row.value[FX_COL_SOLD_OUT] = "0";
    row.value[FX_COL_KIND] = "\"party\"";
    return row;
}

fx_row fx_series_row(const char *id_json, const char *name_json) {
    fx_row row;
    memset(&row, 0, sizeof row);
    row.value[FX_COL_ID] = id_json;
    row.value[FX_COL_NAME] = name_json;
    return row;
}

bool d1_parse_fx_contains(const void *bytes, size_t count, const char *needle) {
    const uint8_t *hay = bytes;
    size_t length = strlen(needle);
    for (size_t place = 0; length > 0 && place + length <= count; place++) {
        if (memcmp(hay + place, needle, length) == 0) return true;
    }
    return false;
}

const char *fx_numbered_id(const char *prefix, size_t number) {
    char *place = pool_take(UUID_TEXT);
    size_t length = strlen(prefix);
    if (place == NULL || length > HEX_DIGITS) return "";
    memcpy(place, prefix, length);
    for (size_t digit = 0; digit < 4; digit++) {
        place[UUID_TEXT - 1 - digit] = (char)('0' + number % 10);
        number /= 10;
    }
    memset(place + length, '0', UUID_TEXT - 4 - length);
    return place;
}
