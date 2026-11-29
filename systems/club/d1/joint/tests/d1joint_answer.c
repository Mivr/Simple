#include <string.h>

#include "systems/club/d1/joint/tests/d1joint.h"

static const char *const k_statuses[] = {"draft", "published", "completed", "cancelled", "hidden"};
static const char *const k_kinds[] = {"", "party", "social", "education"};

static core_str_t text_of(const char *text) { return core_str_from_cstr(text); }

static void key(json_writer_t *writer, const char *name) {
    if (name != NULL) json_w_key(writer, text_of(name));
}

static void text_or_null(json_writer_t *writer, const char *name, const char *text) {
    key(writer, name);
    if (text[0] == '\0') {
        json_w_null(writer);
    } else {
        json_w_string(writer, text_of(text));
    }
}

static void id_value(json_writer_t *writer, const char *name, const uint8_t ident[16]) {
    char text[DJ_UUID_ROOM];
    key(writer, name);
    json_w_string(writer, (core_str_t){text, dj_id_text(ident, text)});
}

static void time_value(json_writer_t *writer, const char *name, int64_t millis, bool precise, uint8_t zone) {
    char text[DJ_TIME_ROOM];
    key(writer, name);
    json_w_string(writer, (core_str_t){text, dj_time_text(millis, precise, zone, text)});
}

void dj_answer_open(json_writer_t *writer, core_buf_t *out) {
    (void)json_w_init(writer, out);
    json_w_begin_object(writer);
    key(writer, "result");
    json_w_begin_array(writer);
    json_w_begin_object(writer);
    key(writer, "results");
    json_w_begin_array(writer);
}

bool dj_answer_close(json_writer_t *writer, int64_t changes) {
    json_w_end_array(writer);
    key(writer, "success");
    json_w_bool(writer, true);
    key(writer, "meta");
    json_w_begin_object(writer);
    key(writer, "changes");
    json_w_i64(writer, changes);
    key(writer, "served_by");
    json_w_string(writer, text_of("joint-fake"));
    json_w_end_object(writer);
    json_w_end_object(writer);
    json_w_end_array(writer);
    key(writer, "errors");
    json_w_begin_array(writer);
    json_w_end_array(writer);
    key(writer, "success");
    json_w_bool(writer, true);
    json_w_end_object(writer);
    return json_w_ok(writer) && json_w_done(writer);
}

void dj_answer_error(core_buf_t *out, int64_t code, const char *message) {
    json_writer_t writer;
    (void)json_w_init(&writer, out);
    json_w_begin_object(&writer);
    key(&writer, "result");
    json_w_begin_array(&writer);
    json_w_end_array(&writer);
    key(&writer, "success");
    json_w_bool(&writer, false);
    key(&writer, "errors");
    json_w_begin_array(&writer);
    json_w_begin_object(&writer);
    key(&writer, "code");
    json_w_i64(&writer, code);
    key(&writer, "message");
    json_w_string(&writer, text_of(message));
    json_w_end_object(&writer);
    json_w_end_array(&writer);
    json_w_end_object(&writer);
}

static void row_core(json_writer_t *writer, const dj_row_t *row) {
    id_value(writer, "id", row->ident);
    id_value(writer, "event", row->event);
    text_or_null(writer, "tbl", row->table);
    key(writer, "party");
    json_w_i64(writer, row->party);
    text_or_null(writer, "arrival", row->arrival);
    text_or_null(writer, "status", row->cancelled ? "cancelled" : "active");
    key(writer, "cancelled");
    if (row->cancelled_ms > 0) {
        time_value(writer, NULL, row->cancelled_ms, false, DJ_ZONE_Z);
    } else {
        json_w_null(writer);
    }
}

void dj_write_row(json_writer_t *writer, const dj_row_t *row, bool with_key) {
    static const char *const names[RESV_TEXT_FIELDS] = {"name", "phone", "email", "notes", "reason"};
    char key_text[DJ_TIME_ROOM];
    json_w_begin_object(writer);
    if (with_key) {
        key(writer, "k");
        json_w_string(writer, (core_str_t){key_text, dj_key_text(row->updated_ms, key_text)});
    }
    row_core(writer, row);
    time_value(writer, "created", row->created_ms, row->created_precise, DJ_ZONE_Z);
    time_value(writer, "updated", row->updated_ms, row->updated_precise, DJ_ZONE_Z);
    text_or_null(writer, "lang", row->lang);
    for (size_t field = 0; field < RESV_TEXT_FIELDS; field++) text_or_null(writer, names[field], row->text[field]);
    json_w_end_object(writer);
}

static void event_series(json_writer_t *writer, const dj_event_t *event) {
    const dj_series_t *series = event->series < 0 ? NULL : &dj_site.series[event->series];
    key(writer, "series");
    if (series == NULL) {
        json_w_null(writer);
    } else {
        id_value(writer, NULL, series->ident);
    }
    text_or_null(writer, "kind", series == NULL ? "" : k_kinds[series->kind]);
}

void dj_write_event(json_writer_t *writer, const dj_event_t *event) {
    uint8_t brand[16];
    json_w_begin_object(writer);
    id_value(writer, "id", event->ident);
    time_value(writer, "starts", event->start_utc * 1000, false, DJ_ZONE_OFFSET);
    time_value(writer, "ends", event->end_utc * 1000, false, DJ_ZONE_OFFSET);
    dj_brand_id(event->brand, brand);
    id_value(writer, "brand", brand);
    text_or_null(writer, "status", k_statuses[event->status]);
    text_or_null(writer, "name", event->name);
    event_series(writer, event);
    key(writer, "extra");
    if (event->extra == 0) {
        json_w_null(writer);
    } else {
        dj_brand_id(event->extra, brand);
        id_value(writer, NULL, brand);
    }
    key(writer, "sold_out");
    if (event->sold_out != 0)
        json_w_i64(writer, 1);
    else
        json_w_null(writer);
    json_w_end_object(writer);
}

void dj_write_series(json_writer_t *writer, const dj_series_t *series) {
    json_w_begin_object(writer);
    id_value(writer, "id", series->ident);
    text_or_null(writer, "name", series->name);
    json_w_end_object(writer);
}
