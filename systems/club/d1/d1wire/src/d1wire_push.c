#include <string.h>

#include "systems/club/d1/d1wire/src/d1wire_internal.h"

enum { IDS_CHUNK = 8, PLACEHOLDER_ROOM = 64 };

static const char placeholder_head[] = "manual+";
static const char placeholder_tail[] = "@booking.invalid";
static const char manual_phone[] = "manual";

static core_str_t table_text(const char table[RESV_TABLE_BYTES]) {
    size_t len = 0;
    while (len < RESV_TABLE_BYTES && table[len] != '\0') len++;
    return (core_str_t){table, len};
}

static core_str_t outbound_text(const resv_outbound_t *outbound, uint8_t field) {
    return outbound->text[field - 1];
}

static void flag_param(json_writer_t *writer, bool set) { json_w_i64(writer, set ? 1 : 0); }

static bool clock_param(json_writer_t *writer, uint16_t minutes) {
    char clock[D1_CLOCK_TEXT_BYTES];
    if (!d1_clock_text(minutes, clock)) return false;
    json_w_string(writer, (core_str_t){clock, sizeof clock});
    return true;
}

static bool update_params(json_writer_t *writer, const resv_outbound_t *outbound) {
    const resv_request_t *request = &outbound->request;
    bool arrival = (request->fields & RESV_F_ARRIVAL) != 0;
    flag_param(writer, (request->fields & RESV_F_TABLE) != 0);
    if ((request->fields & RESV_F_TABLE) != 0) json_w_string(writer, table_text(request->table));
    else json_w_null(writer);
    flag_param(writer, (request->fields & RESV_F_PARTY) != 0);
    if ((request->fields & RESV_F_PARTY) != 0) json_w_u64(writer, request->party);
    else json_w_null(writer);
    flag_param(writer, arrival);
    if (arrival && !clock_param(writer, request->arrival_min)) return false;
    if (!arrival) json_w_null(writer);
    flag_param(writer, (request->fields & RESV_F_NOTES) != 0);
    if ((request->fields & RESV_F_NOTES) != 0) d1_param_text(writer, outbound_text(outbound, RESV_TEXT_NOTES));
    else json_w_null(writer);
    d1_param_id(writer, request->resv);
    return true;
}

static bool cancel_params(json_writer_t *writer, const resv_outbound_t *outbound) {
    char pos[D1_UTC_TEXT_BYTES];
    if (d1_utc_text(outbound->request.at_utc, pos) != sizeof pos) return false;
    json_w_string(writer, (core_str_t){pos, sizeof pos});
    d1_param_text(writer, outbound_text(outbound, RESV_TEXT_REASON));
    d1_param_id(writer, outbound->request.resv);
    return true;
}

static void email_params(json_writer_t *writer, const resv_outbound_t *outbound) {
    char placeholder[PLACEHOLDER_ROOM], normalized[RESV_EMAIL_MAX], uuid[D1_UUID_ROOM];
    core_buf_t made;
    core_str_t email = outbound_text(outbound, RESV_TEXT_EMAIL);
    size_t len;
    if (email.len > 0) {
        len = d1wire_normalized_email(email, normalized, sizeof normalized);
        json_w_string(writer, email);
        json_w_string(writer, (core_str_t){normalized, len});
        return;
    }
    (void)core_buf_init(&made, placeholder, sizeof placeholder);
    core_buf_put_str(&made, core_str_from_cstr(placeholder_head));
    core_buf_put(&made, uuid, club_id_to_uuid_text(outbound->request.resv, uuid, sizeof uuid));
    core_buf_put_str(&made, core_str_from_cstr(placeholder_tail));
    json_w_string(writer, core_buf_str(&made));
    json_w_string(writer, core_buf_str(&made));
}

static bool token_param(json_writer_t *writer, const d1_config_t *config, const uint8_t resv[D1_ID_BYTES]) {
    char token[D1_TOKEN_TEXT_BYTES];
    volatile char *wipe = token;
    if (!d1wire_manage_token(config->manage_key, resv, token)) return false;
    json_w_string(writer, (core_str_t){token, sizeof token});
    for (size_t pos = 0; pos < sizeof token; pos++) wipe[pos] = '\0';
    return true;
}

static bool book_params(json_writer_t *writer, const d1_config_t *config, const resv_outbound_t *outbound) {
    const resv_request_t *request = &outbound->request;
    core_str_t phone = outbound_text(outbound, RESV_TEXT_PHONE);
    d1_param_id(writer, request->resv);
    d1_param_id(writer, request->event);
    json_w_string(writer, table_text(request->table));
    json_w_u64(writer, request->party);
    if (!clock_param(writer, request->arrival_min)) return false;
    json_w_string(writer, outbound_text(outbound, RESV_TEXT_NAME));
    json_w_string(writer, phone.len > 0 ? phone : core_str_from_cstr(manual_phone));
    email_params(writer, outbound);
    if (!token_param(writer, config, request->resv)) return false;
    json_w_string(writer, (core_str_t){request->lang, sizeof request->lang});
    d1_param_text(writer, outbound_text(outbound, RESV_TEXT_NOTES));
    return true;
}

bool d1_push_params(json_writer_t *writer, const d1_config_t *config, const resv_outbound_t *outbound) {
    switch (outbound->request.kind) {
    case RESV_UPDATE: return update_params(writer, outbound);
    case RESV_CANCEL: return cancel_params(writer, outbound);
    case RESV_REINSTATE: d1_param_id(writer, outbound->request.resv); return true;
    case RESV_BOOK: return book_params(writer, config, outbound);
    default: return false;
    }
}

bool d1_outbound_for(const club_slices_t *slices, const d1_arg_change_t *arg, resv_outbound_t *outbound) {
    const resv_slice_t *core;
    const resv_texts_t *texts;
    d1_arg_change_t made;
    if (slices->slice == NULL) return false;
    core = slices->slice(slices->ctx, RESV_SLICE_CORE);
    texts = slices->slice(slices->ctx, RESV_SLICE_TEXTS);
    if (core == NULL || texts == NULL || !resv_outbound(core, texts, arg->change, outbound)) return false;
    return d1wire_change_arg(outbound, arg->rounds, &made) && memcmp(&made, arg, sizeof made) == 0;
}

static size_t put_chunk(uint8_t (*chunk)[D1_ID_BYTES], size_t got, const uint8_t upto[D1_ID_BYTES],
                        core_buf_t *scratch, size_t before) {
    char text[D1_UUID_ROOM];
    for (size_t pos = 0; pos < got; pos++) {
        if (memcmp(chunk[pos], upto, D1_ID_BYTES) > 0) return pos;
        if (before + pos > 0) core_buf_put_char(scratch, ',');
        core_buf_put_char(scratch, '"');
        core_buf_put(scratch, text, club_id_to_uuid_text(chunk[pos], text, sizeof text));
        core_buf_put_char(scratch, '"');
    }
    return got;
}

static size_t put_ids(const resv_slice_t *core, const d1_arg_missing_t *arg, core_buf_t *scratch) {
    uint8_t chunk[IDS_CHUNK][D1_ID_BYTES], cursor[D1_ID_BYTES];
    const uint8_t *after = arg->from_lowest ? NULL : arg->after;
    size_t total = 0;
    while (total < D1_MISSING_PAGE) {
        size_t want = D1_MISSING_PAGE - total < IDS_CHUNK ? D1_MISSING_PAGE - total : IDS_CHUNK;
        size_t got = resv_record_ids(core, after, chunk, want);
        size_t kept = put_chunk(chunk, got, arg->upto, scratch, total);
        total += kept;
        if (got < want || kept < got) break;
        memcpy(cursor, chunk[got - 1], sizeof cursor);
        after = cursor;
    }
    return total;
}

bool d1_missing_list(const club_slices_t *slices, const d1_arg_missing_t *arg, core_buf_t *scratch, core_str_t *list) {
    const resv_slice_t *core = slices->slice == NULL ? NULL : slices->slice(slices->ctx, RESV_SLICE_CORE);
    size_t start = scratch->len, ids;
    if (core == NULL) return false;
    core_buf_put_char(scratch, '[');
    ids = put_ids(core, arg, scratch);
    core_buf_put_char(scratch, ']');
    *list = (core_str_t){scratch->data + start, scratch->len - start};
    return ids > 0 && !core_buf_overflow(scratch);
}
