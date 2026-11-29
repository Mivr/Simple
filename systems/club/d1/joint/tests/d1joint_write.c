#include <string.h>

#include "systems/club/d1/joint/tests/d1joint.h"

enum { MILLIS = 1000, UPDATE_PARAMS = 9, BOOK_PARAMS = 12, TOKEN_CHARS = 24 };

static const char k_bad_binding[] = "D1_TYPE_ERROR: Type 'object' not supported for value";
static const char k_id_taken[] = "UNIQUE constraint failed: reservations.id: SQLITE_CONSTRAINT";
static const char k_table_taken[] =
    "UNIQUE constraint failed: reservations.event_id, reservations.table_id: SQLITE_CONSTRAINT";
static const char k_no_event[] = "FOREIGN KEY constraint failed: SQLITE_CONSTRAINT";
static const char k_bad_token[] = "CHECK constraint failed: length(manage_token) = 24: SQLITE_CONSTRAINT";

static bool copy_text(char *out, size_t cap, core_str_t text) {
    if (text.len >= cap) return false;
    memset(out, 0, cap);
    if (text.len > 0) memcpy(out, text.ptr, text.len);
    return true;
}

static dj_row_t *row_named(const json_value_t *params, size_t index) {
    core_str_t text;
    uint8_t ident[16];
    if (!dj_param_text(params, index, &text) || !club_id_from_uuid_text(ident, text.ptr, text.len)) return NULL;
    return dj_row_by_id(ident);
}

static void touch(dj_row_t *row) {
    row->updated_ms = dj_site.now_utc * MILLIS;
    row->updated_precise = false;
}

static bool update_values(const json_value_t *params, const int64_t flag[4], dj_row_t *row) {
    core_str_t text;
    if (flag[0] == 1 && (!dj_param_text(params, 1, &text) || !copy_text(row->table, sizeof row->table, text))) {
        return false;
    }
    if (flag[1] == 1 && !dj_param_int(params, 3, &row->party)) return false;
    if (flag[2] == 1 && (!dj_param_text(params, 5, &text) || !copy_text(row->arrival, sizeof row->arrival, text))) {
        return false;
    }
    if (flag[3] == 1 && dj_param_null(params, 7)) row->text[RESV_TEXT_NOTES - 1][0] = '\0';
    if (flag[3] == 1 && !dj_param_null(params, 7)) {
        if (!dj_param_text(params, 7, &text) || !copy_text(row->text[RESV_TEXT_NOTES - 1], DJ_TEXT_BYTES, text)) {
            return false;
        }
    }
    return true;
}

static const char *serve_update(const json_value_t *params, int64_t *changes) {
    static dj_row_t copy;
    int64_t flag[4];
    dj_row_t *row;
    if (json_len(params) != UPDATE_PARAMS) return k_bad_binding;
    for (size_t field = 0; field < 4; field++) {
        int64_t value = 0;
        if (!dj_param_int(params, field * 2, &value) || (value != 0 && value != 1)) return k_bad_binding;
        if (value == 0 && !dj_param_null(params, field * 2 + 1)) return k_bad_binding;
        flag[field] = value;
    }
    row = row_named(params, 8);
    if (row == NULL || row->cancelled) return NULL;
    copy = *row;
    if (!update_values(params, flag, &copy)) return k_bad_binding;
    *row = copy;
    touch(row);
    *changes = 1;
    return NULL;
}

static const char *serve_cancel(const json_value_t *params, int64_t *changes) {
    core_str_t stamp, reason = {NULL, 0};
    int64_t at_ms;
    dj_row_t *row;
    if (json_len(params) != 3 || !dj_param_text(params, 0, &stamp) || !dj_parse_seconds(stamp, &at_ms))
        return k_bad_binding;
    if (!dj_param_null(params, 1) && !dj_param_text(params, 1, &reason)) return k_bad_binding;
    row = row_named(params, 2);
    if (row == NULL || row->cancelled) return NULL;
    if (!copy_text(row->text[RESV_TEXT_REASON - 1], DJ_TEXT_BYTES, reason)) return k_bad_binding;
    row->cancelled = true;
    row->cancelled_ms = at_ms;
    touch(row);
    *changes = 1;
    return NULL;
}

static const char *serve_reinstate(const json_value_t *params, int64_t *changes) {
    dj_row_t *row;
    if (json_len(params) != 1) return k_bad_binding;
    row = row_named(params, 0);
    if (row == NULL || !row->cancelled) return NULL;
    row->cancelled = false;
    row->cancelled_ms = 0;
    row->text[RESV_TEXT_REASON - 1][0] = '\0';
    touch(row);
    *changes = 1;
    return NULL;
}

static bool token_ok(core_str_t token) {
    if (token.len != TOKEN_CHARS) return false;
    for (size_t pos = 0; pos < token.len; pos++) {
        char glyph = token.ptr[pos];
        bool letter =
            (glyph >= 'A' && glyph <= 'Z') || (glyph >= 'a' && glyph <= 'z') || (glyph >= '0' && glyph <= '9');
        if (!letter && glyph != '-' && glyph != '_') return false;
    }
    return true;
}

static bool event_live(const uint8_t ident[16]) {
    for (size_t index = 0; index < dj_site.n_events; index++) {
        if (!dj_site.events[index].gone && memcmp(dj_site.events[index].ident, ident, 16) == 0) return true;
    }
    return false;
}

static bool table_taken(const uint8_t event[16], const char *table) {
    for (size_t index = 0; index < dj_site.n_rows; index++) {
        const dj_row_t *row = &dj_site.rows[index];
        if (!row->gone && !row->cancelled && memcmp(row->event, event, 16) == 0 && strcmp(row->table, table) == 0) {
            return true;
        }
    }
    return false;
}

static bool book_texts(const json_value_t *params, dj_row_t *row) {
    static const size_t fields[] = {RESV_TEXT_NAME, RESV_TEXT_PHONE, RESV_TEXT_EMAIL};
    core_str_t text;
    for (size_t index = 0; index < 3; index++) {
        if (!dj_param_text(params, 5 + index, &text) || !copy_text(row->text[fields[index] - 1], DJ_TEXT_BYTES, text)) {
            return false;
        }
    }
    if (!dj_param_text(params, 8, &text) || !copy_text(row->normalized, sizeof row->normalized, text)) return false;
    if (!dj_param_text(params, 10, &text) || !copy_text(row->lang, sizeof row->lang, text)) return false;
    if (dj_param_null(params, 11)) return true;
    return dj_param_text(params, 11, &text) && copy_text(row->text[RESV_TEXT_NOTES - 1], DJ_TEXT_BYTES, text);
}

static bool book_core(const json_value_t *params, dj_row_t *row) {
    core_str_t text;
    if (!dj_param_text(params, 0, &text) || !club_id_from_uuid_text(row->ident, text.ptr, text.len)) return false;
    if (!dj_param_text(params, 1, &text) || !club_id_from_uuid_text(row->event, text.ptr, text.len)) return false;
    if (!dj_param_text(params, 2, &text) || !copy_text(row->table, sizeof row->table, text)) return false;
    if (!dj_param_int(params, 3, &row->party)) return false;
    if (!dj_param_text(params, 4, &text) || !copy_text(row->arrival, sizeof row->arrival, text)) return false;
    if (!dj_param_text(params, 9, &text) || !copy_text(row->token, sizeof row->token, text)) return false;
    return book_texts(params, row);
}

static const char *serve_book(const json_value_t *params, int64_t *changes) {
    static dj_row_t made;
    memset(&made, 0, sizeof made);
    if (json_len(params) != BOOK_PARAMS || dj_site.n_rows >= DJ_ROWS_CAP || !book_core(params, &made)) {
        return k_bad_binding;
    }
    if (dj_row_by_id(made.ident) != NULL) return k_id_taken;
    if (!event_live(made.event)) return k_no_event;
    if (table_taken(made.event, made.table)) return k_table_taken;
    if (!token_ok(core_str_from_cstr(made.token))) return k_bad_token;
    made.created_ms = dj_site.now_utc * MILLIS;
    touch(&made);
    dj_site.rows[dj_site.n_rows++] = made;
    *changes = 1;
    return NULL;
}

const char *dj_serve_write(dj_sql_t sql, const json_value_t *params, int64_t *changes) {
    *changes = 0;
    switch (sql) {
        case DJ_SQL_UPDATE:
            return serve_update(params, changes);
        case DJ_SQL_CANCEL:
            return serve_cancel(params, changes);
        case DJ_SQL_REINSTATE:
            return serve_reinstate(params, changes);
        case DJ_SQL_BOOK:
            return serve_book(params, changes);
        default:
            return k_bad_binding;
    }
}
