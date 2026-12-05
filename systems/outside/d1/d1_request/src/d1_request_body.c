#include <string.h>

#include "systems/outside/d1/d1_request/src/d1_request_rules.h"

static const size_t token_grows = D1_REQUEST_TOKEN_TEXT_BYTES;

static core_str_t literal(const char *text) { return core_str_from_cstr(text); }

void d1_request_param_id(json_writer_t *writer, const uint8_t identity[D1_ID_BYTES]) {
    char text[D1_REQUEST_UUID_ROOM];
    size_t len = d1_request_uuid_text(identity, text);
    json_w_string(writer, (core_str_t){text, len});
}

void d1_request_param_text(json_writer_t *writer, core_str_t text) {
    if (text.len == 0) {
        json_w_null(writer);
    } else {
        json_w_string(writer, text);
    }
}

void d1_request_body_open(d1_request_work *work, core_str_t sql) {
    json_writer_t *writer = &work->writer;
    (void)json_w_init(writer, &work->json);
    json_w_begin_object(writer);
    json_w_key(writer, literal("sql"));
    json_w_string(writer, sql);
    json_w_key(writer, literal("params"));
    json_w_begin_array(writer);
}

bool d1_request_body_close(d1_request_work *work) {
    json_w_end_array(&work->writer);
    json_w_end_object(&work->writer);
    return json_w_ok(&work->writer) && json_w_done(&work->writer);
}

static void after_param(json_writer_t *writer, const d1_arg_page *page) {
    if (page->page == 0) {
        json_w_string(writer, literal(""));
    } else {
        d1_request_param_id(writer, page->after_row);
    }
}

static bool page_body(d1_request_work *work, const outcall_go *event) {
    d1_arg_page page;
    memcpy(&page, event->arg, sizeof page);
    d1_request_body_open(work, d1_request_statement(event->operation, 0));
    after_param(&work->writer, &page);
    return d1_request_body_close(work);
}

static bool changed_body(d1_request_work *work, const outcall_go *event) {
    char key[D1_REQUEST_KEY_TEXT_BYTES];
    size_t len = 0;
    d1_arg_changed changed;
    memcpy(&changed, event->arg, sizeof changed);
    if (changed.from_ms > 0 && (len = d1_request_key_text(changed.from_ms, key)) == 0) return false;
    d1_request_body_open(work, d1_request_statement(event->operation, 0));
    json_w_string(&work->writer, (core_str_t){key, len});
    json_w_string(&work->writer, (core_str_t){key, len});
    if (changed.page == 0) {
        json_w_string(&work->writer, literal(""));
    } else {
        d1_request_param_id(&work->writer, changed.from_id);
    }
    return d1_request_body_close(work);
}

static bool missing_body(d1_request_work *work, const outside_venue_venue *venue, const outcall_go *event) {
    d1_arg_missing missing;
    memcpy(&missing, event->arg, sizeof missing);
    if (!d1_request_missing_list(work, venue, &missing)) return false;
    d1_request_body_open(work, d1_request_statement(event->operation, 0));
    json_w_string(&work->writer, core_buf_str(&work->list));
    return d1_request_body_close(work);
}

static bool change_body(d1_request_work *work, const outside_venue_venue *venue, const outcall_go *event) {
    if (!d1_request_change_of(venue, event->arg, &work->change)) return false;
    memcpy(&work->arg, event->arg, sizeof work->arg);
    d1_request_body_open(work, d1_request_statement(event->operation, work->arg.kind));
    if (event->operation == D1_OP_CHECK) {
        d1_request_param_id(&work->writer, work->change.request.resv);
    } else if (!d1_request_push_params(work)) {
        return false;
    }
    return d1_request_body_close(work);
}

static bool body_of(d1_request_work *work, const outside_venue_venue *venue, const outcall_go *event) {
    switch (event->operation) {
    case D1_OP_RESV_CHANGED: return changed_body(work, event);
    case D1_OP_RESV_MISSING: return missing_body(work, venue, event);
    case D1_OP_CHECK:
    case D1_OP_PUSH: return change_body(work, venue, event);
    default: return page_body(work, event);
    }
}

bool d1_request_body_write(d1_request_work *work, const outside_venue_venue *venue, const outcall_go *event) {
    size_t grows;
    if (!core_buf_init(&work->json, work->json_room, sizeof work->json_room)) return false;
    if (!core_buf_init(&work->list, work->list_room, sizeof work->list_room)) return false;
    work->token_at = D1_REQUEST_NO_TOKEN;
    if (!body_of(work, venue, event) || core_buf_overflow(&work->json)) return false;
    grows = work->token_at != D1_REQUEST_NO_TOKEN ? token_grows : 0;
    return core_buf_len(&work->json) + grows <= CRED_BODY_MAX;
}

static size_t ids_kept(const d1_request_work *work, size_t got, const uint8_t upto[D1_ID_BYTES]) {
    for (size_t place = 0; place < got; place++) {
        if (memcmp(work->ids[place], upto, D1_ID_BYTES) > 0) return place;
    }
    return got;
}

bool d1_request_missing_list(d1_request_work *work, const outside_venue_venue *venue, const d1_arg_missing *arg) {
    char text[D1_REQUEST_UUID_ROOM];
    const uint8_t *after = arg->from_lowest != 0 ? NULL : arg->after;
    size_t got = outside_venue_record_ids(venue, after, work->ids, D1_REQUEST_MISSING_PAGE);
    size_t kept = ids_kept(work, got < D1_REQUEST_MISSING_PAGE ? got : D1_REQUEST_MISSING_PAGE, arg->upto);
    core_buf_put_char(&work->list, '[');
    for (size_t place = 0; place < kept; place++) {
        if (place > 0) core_buf_put_char(&work->list, ',');
        core_buf_put_char(&work->list, '"');
        core_buf_put(&work->list, text, d1_request_uuid_text(work->ids[place], text));
        core_buf_put_char(&work->list, '"');
    }
    core_buf_put_char(&work->list, ']');
    return kept > 0 && !core_buf_overflow(&work->list);
}
