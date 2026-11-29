#include <string.h>

#include "systems/club/d1/joint/tests/d1joint.h"

enum { ORDER_KEY = DJ_TIME_ROOM + DJ_UUID_ROOM, LIST_BYTES = 65536 };

typedef struct {
    char key[ORDER_KEY];
    size_t index;
} ordered_t;

static ordered_t g_order[DJ_ROWS_CAP];
static _Alignas(16) unsigned char g_list[LIST_BYTES];

static size_t add_ordered(size_t count, const char *key, size_t index) {
    ordered_t item;
    size_t slot = count;
    memset(&item, 0, sizeof item);
    memcpy(item.key, key, strlen(key) < ORDER_KEY - 1 ? strlen(key) : ORDER_KEY - 1);
    item.index = index;
    while (slot > 0 && strcmp(g_order[slot - 1].key, item.key) > 0) {
        g_order[slot] = g_order[slot - 1];
        slot--;
    }
    g_order[slot] = item;
    return count + 1;
}

static int compare(const char *text, core_str_t param) {
    size_t len = strlen(text);
    size_t least = len < param.len ? len : param.len;
    int order = least == 0 ? 0 : memcmp(text, param.ptr, least);
    if (order != 0) return order;
    return len == param.len ? 0 : (len < param.len ? -1 : 1);
}

static bool one_text(const json_value_t *params, core_str_t *after) {
    return json_len(params) == 1 && dj_param_text(params, 0, after);
}

static bool changed_candidate(const dj_row_t *row, const core_str_t bound[3], char key[ORDER_KEY]) {
    char ident[DJ_UUID_ROOM];
    size_t key_len = dj_key_text(row->updated_ms, key);
    key[key_len] = '\0';
    (void)dj_id_text(row->ident, ident);
    if (!(compare(key, bound[0]) > 0 || (compare(key, bound[1]) == 0 && compare(ident, bound[2]) > 0))) return false;
    memcpy(key + key_len, ident, DJ_UUID_ROOM);
    return true;
}

static bool serve_changed(const json_value_t *params, json_writer_t *writer) {
    core_str_t bound[3];
    char key[ORDER_KEY];
    size_t count = 0;
    if (json_len(params) != 3) return false;
    for (size_t index = 0; index < 3; index++) {
        if (!dj_param_text(params, index, &bound[index])) return false;
    }
    for (size_t index = 0; index < dj_site.n_rows; index++) {
        if (!dj_site.rows[index].gone && changed_candidate(&dj_site.rows[index], bound, key)) {
            count = add_ordered(count, key, index);
        }
    }
    for (size_t index = 0; index < count && index < D1_RESV_PAGE; index++) {
        dj_write_row(writer, &dj_site.rows[g_order[index].index], true);
    }
    return true;
}

static size_t rows_after(core_str_t after) {
    char ident[DJ_UUID_ROOM];
    size_t count = 0;
    for (size_t index = 0; index < dj_site.n_rows; index++) {
        (void)dj_id_text(dj_site.rows[index].ident, ident);
        if (!dj_site.rows[index].gone && compare(ident, after) > 0) count = add_ordered(count, ident, index);
    }
    return count;
}

static bool serve_all(const json_value_t *params, json_writer_t *writer, bool exact) {
    core_str_t after;
    char ident[DJ_UUID_ROOM];
    size_t count;
    if (!one_text(params, &after)) return false;
    if (exact) {
        for (size_t index = 0; index < dj_site.n_rows; index++) {
            (void)dj_id_text(dj_site.rows[index].ident, ident);
            if (!dj_site.rows[index].gone && compare(ident, after) == 0)
                dj_write_row(writer, &dj_site.rows[index], false);
        }
        return true;
    }
    count = rows_after(after);
    for (size_t index = 0; index < count && index < D1_RESV_PAGE; index++) {
        dj_write_row(writer, &dj_site.rows[g_order[index].index], false);
    }
    return true;
}

static bool known_row(core_str_t id_text) {
    char ident[DJ_UUID_ROOM];
    for (size_t index = 0; index < dj_site.n_rows; index++) {
        (void)dj_id_text(dj_site.rows[index].ident, ident);
        if (!dj_site.rows[index].gone && compare(ident, id_text) == 0) return true;
    }
    return false;
}

static bool serve_missing(const json_value_t *params, json_writer_t *writer) {
    core_arena_t arena;
    const json_value_t *list = NULL;
    core_str_t text, value;
    if (!one_text(params, &text) || !core_arena_init(&arena, g_list, sizeof g_list)) return false;
    if (json_parse(&arena, text, NULL, &list, NULL) != JSON_OK || json_type(list) != JSON_ARRAY) return false;
    for (size_t index = 0; index < json_len(list); index++) {
        if (!json_get_str(json_at(list, index), &value)) return false;
        if (known_row(value)) continue;
        json_w_begin_object(writer);
        json_w_key(writer, core_str_from_cstr("id"));
        json_w_string(writer, value);
        json_w_end_object(writer);
    }
    return true;
}

static bool serve_series(const json_value_t *params, json_writer_t *writer) {
    core_str_t after;
    char ident[DJ_UUID_ROOM];
    size_t count = 0;
    if (!one_text(params, &after)) return false;
    for (size_t index = 0; index < dj_site.n_series; index++) {
        (void)dj_id_text(dj_site.series[index].ident, ident);
        if (compare(ident, after) > 0) count = add_ordered(count, ident, index);
    }
    for (size_t index = 0; index < count && index < D1_SERIES_PAGE; index++) {
        dj_write_series(writer, &dj_site.series[g_order[index].index]);
    }
    return true;
}

static bool serve_events(const json_value_t *params, json_writer_t *writer) {
    core_str_t after;
    char ident[DJ_UUID_ROOM];
    size_t count = 0;
    if (!one_text(params, &after)) return false;
    for (size_t index = 0; index < dj_site.n_events; index++) {
        (void)dj_id_text(dj_site.events[index].ident, ident);
        if (!dj_site.events[index].gone && compare(ident, after) > 0) count = add_ordered(count, ident, index);
    }
    for (size_t index = 0; index < count && index < D1_EVENTS_PAGE; index++) {
        dj_write_event(writer, &dj_site.events[g_order[index].index]);
    }
    return true;
}

bool dj_serve_pull(dj_sql_t sql, const json_value_t *params, json_writer_t *writer) {
    switch (sql) {
        case DJ_SQL_CHANGED:
            return serve_changed(params, writer);
        case DJ_SQL_ALL:
            return serve_all(params, writer, false);
        case DJ_SQL_CHECK:
            return serve_all(params, writer, true);
        case DJ_SQL_MISSING:
            return serve_missing(params, writer);
        case DJ_SQL_SERIES:
            return serve_series(params, writer);
        case DJ_SQL_EVENTS:
            return serve_events(params, writer);
        default:
            return false;
    }
}
