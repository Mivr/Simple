#include <string.h>

#include "systems/outside/d1/d1_request/src/d1_request_rules.h"

enum { PLACEHOLDER_ROOM = 64, PLACEHOLDER_BYTES = 2 };

static const char placeholder_head[] = "manual+";
static const char placeholder_tail[] = "@booking.invalid";
static const char manual_phone[] = "manual";

static void flag_param(json_writer_t *writer, bool set) { json_w_i64(writer, set ? 1 : 0); }

static bool clock_param(json_writer_t *writer, uint16_t minutes) {
    char clock[D1_REQUEST_CLOCK_TEXT_BYTES];
    if (!d1_request_clock_text(minutes, clock)) return false;
    json_w_string(writer, (core_str_t){clock, sizeof clock});
    return true;
}

static void table_or_null(json_writer_t *writer, const outside_venue_request *request) {
    flag_param(writer, (request->fields & RESERVATIONS_CHANGE_TABLE) != 0);
    if ((request->fields & RESERVATIONS_CHANGE_TABLE) != 0) json_w_string(writer, d1_request_table_text(request->table));
    else json_w_null(writer);
    flag_param(writer, (request->fields & RESERVATIONS_CHANGE_PARTY) != 0);
    if ((request->fields & RESERVATIONS_CHANGE_PARTY) != 0) json_w_u64(writer, request->party);
    else json_w_null(writer);
}

static bool update_params(json_writer_t *writer, const outside_venue_outbound *change) {
    const outside_venue_request *request = &change->request;
    bool arrival = (request->fields & RESERVATIONS_CHANGE_ARRIVAL) != 0;
    bool notes = (request->fields & RESERVATIONS_CHANGE_NOTES) != 0;
    table_or_null(writer, request);
    flag_param(writer, arrival);
    if (arrival && !clock_param(writer, request->arrival_min)) return false;
    if (!arrival) json_w_null(writer);
    flag_param(writer, notes);
    if (notes) d1_request_param_text(writer, d1_request_text_of(change, RESERVATIONS_FIELD_NOTES));
    else json_w_null(writer);
    d1_request_param_id(writer, request->resv);
    return true;
}

static bool cancel_params(json_writer_t *writer, const outside_venue_outbound *change) {
    char stamp[D1_REQUEST_UTC_TEXT_BYTES];
    if (d1_request_utc_text(change->request.at_utc, stamp) != sizeof stamp) return false;
    json_w_string(writer, (core_str_t){stamp, sizeof stamp});
    d1_request_param_text(writer, d1_request_text_of(change, RESERVATIONS_FIELD_REASON));
    d1_request_param_id(writer, change->request.resv);
    return true;
}

static void placeholder_params(json_writer_t *writer, const uint8_t resv[D1_ID_BYTES]) {
    char room[PLACEHOLDER_ROOM];
    char uuid[D1_REQUEST_UUID_ROOM];
    core_buf_t made;
    (void)core_buf_init(&made, room, sizeof room);
    core_buf_put_str(&made, core_str_from_cstr(placeholder_head));
    core_buf_put(&made, uuid, d1_request_uuid_text(resv, uuid));
    core_buf_put_str(&made, core_str_from_cstr(placeholder_tail));
    json_w_string(writer, core_buf_str(&made));
    json_w_string(writer, core_buf_str(&made));
}

static void email_params(json_writer_t *writer, const outside_venue_outbound *change) {
    char normalized[RESERVATIONS_EMAIL_MAX];
    core_str_t email = d1_request_text_of(change, RESERVATIONS_FIELD_EMAIL);
    size_t len;
    if (email.len == 0) {
        placeholder_params(writer, change->request.resv);
        return;
    }
    len = d1_request_normalized_email(email, normalized, sizeof normalized);
    json_w_string(writer, email);
    json_w_string(writer, (core_str_t){normalized, len});
}

static void token_placeholder(d1_request_work *work) {
    json_w_string(&work->writer, core_str_from_cstr(""));
    work->token_at = core_buf_len(&work->json) - PLACEHOLDER_BYTES;
}

static bool book_params(d1_request_work *work) {
    json_writer_t *writer = &work->writer;
    const outside_venue_outbound *change = &work->change;
    const outside_venue_request *request = &change->request;
    core_str_t phone = d1_request_text_of(change, RESERVATIONS_FIELD_PHONE);
    d1_request_param_id(writer, request->resv);
    d1_request_param_id(writer, request->event);
    json_w_string(writer, d1_request_table_text(request->table));
    json_w_u64(writer, request->party);
    if (!clock_param(writer, request->arrival_min)) return false;
    json_w_string(writer, d1_request_text_of(change, RESERVATIONS_FIELD_NAME));
    json_w_string(writer, phone.len > 0 ? phone : core_str_from_cstr(manual_phone));
    email_params(writer, change);
    token_placeholder(work);
    json_w_string(writer, (core_str_t){request->lang, sizeof request->lang});
    d1_request_param_text(writer, d1_request_text_of(change, RESERVATIONS_FIELD_NOTES));
    return json_w_ok(writer);
}

bool d1_request_push_params(d1_request_work *work) {
    json_writer_t *writer = &work->writer;
    switch (work->change.request.kind) {
    case RESERVATIONS_KIND_UPDATE: return update_params(writer, &work->change);
    case RESERVATIONS_KIND_CANCEL: return cancel_params(writer, &work->change);
    case RESERVATIONS_KIND_REINSTATE: d1_request_param_id(writer, work->change.request.resv); return true;
    case RESERVATIONS_KIND_BOOK: return book_params(work);
    default: return false;
    }
}
