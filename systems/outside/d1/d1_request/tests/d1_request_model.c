#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "systems/outside/d1/d1_request/tests/d1_request_model.h"

enum {
    SERVICE_D1 = 1,
    MISSING_MOST = 128,
    BODY_MOST = 16384,
    LAST_DAY = 84005,
    DAY_TEXT = 10,
    DECIMAL = 10,
    LIST_ROOM = 8192
};

static const int64_t ms_per_day = 86400000;
static const char hex_digits[] = "0123456789abcdef";

static void put_raw(model_request *out, const char *text, size_t len) {
    if (out->len + len > sizeof out->body) {
        out->broken = true;
        return;
    }
    memcpy(out->body + out->len, text, len);
    out->len += len;
}

static bool utf8_ok(core_str_t text) {
    size_t place = 0;
    while (place < text.len) {
        size_t step = json_utf8_seq_len((const unsigned char *)text.ptr + place, text.len - place);
        if (step == 0) return false;
        place += step;
    }
    return true;
}

static void put_escaped(model_request *out, unsigned char letter) {
    char escape[6] = {'\\', 'u', '0', '0', hex_digits[letter >> 4], hex_digits[letter & 15]};
    if (letter == '"' || letter == '\\') {
        escape[1] = (char)letter;
        put_raw(out, escape, 2);
    } else if (letter < 0x20) {
        put_raw(out, escape, sizeof escape);
    } else {
        put_raw(out, (const char *)&letter, 1);
    }
}

static void put_string(model_request *out, core_str_t text) {
    if (text.len > 0 && !utf8_ok(text)) out->broken = true;
    put_raw(out, "\"", 1);
    for (size_t place = 0; place < text.len; place++) put_escaped(out, (unsigned char)text.ptr[place]);
    put_raw(out, "\"", 1);
}

static void next_param(model_request *out) {
    if (out->params > 0) put_raw(out, ",", 1);
    out->params++;
}

void model_param_raw(model_request *out, const char *text) {
    next_param(out);
    put_raw(out, text, strlen(text));
}

void model_param_string(model_request *out, core_str_t text) {
    next_param(out);
    put_string(out, text);
}

void model_param_text(model_request *out, core_str_t text) {
    if (text.len == 0) model_param_raw(out, "null");
    else model_param_string(out, text);
}

size_t d1_request_model_uuid(const uint8_t identity[D1_ID_BYTES], char out[D1_REQUEST_UUID_TEXT_BYTES]) {
    size_t len = 0;
    for (size_t byte = 0; byte < D1_ID_BYTES; byte++) {
        if (byte == 4 || byte == 6 || byte == 8 || byte == 10) out[len++] = '-';
        out[len++] = hex_digits[identity[byte] >> 4];
        out[len++] = hex_digits[identity[byte] & 15];
    }
    return len;
}

void model_param_id(model_request *out, const uint8_t identity[D1_ID_BYTES]) {
    char text[D1_REQUEST_UUID_TEXT_BYTES];
    model_param_string(out, (core_str_t){text, d1_request_model_uuid(identity, text)});
}

static void two_digits(char *out, int64_t value) {
    out[0] = (char)('0' + value / DECIMAL % DECIMAL);
    out[1] = (char)('0' + value % DECIMAL);
}

bool model_key_text(int64_t millis, char out[D1_REQUEST_KEY_TEXT_BYTES]) {
    int64_t rest;
    if (millis < 0 || millis / ms_per_day > LAST_DAY) return false;
    if (eutime_day_to_text((int32_t)(millis / ms_per_day), out, DAY_TEXT) != DAY_TEXT) return false;
    rest = millis % ms_per_day;
    out[10] = 'T';
    two_digits(out + 11, rest / 3600000);
    out[13] = ':';
    two_digits(out + 14, rest / 60000 % 60);
    out[16] = ':';
    two_digits(out + 17, rest / 1000 % 60);
    out[19] = '.';
    out[20] = (char)('0' + rest % 1000 / 100);
    two_digits(out + 21, rest % 100);
    return true;
}

static bool all_zero(const uint8_t *bytes, size_t count) {
    for (size_t place = 0; place < count; place++) {
        if (bytes[place] != 0) return false;
    }
    return true;
}

static bool page_params(model_request *out, const outcall_go *outgoing) {
    d1_arg_page page;
    memcpy(&page, outgoing->arg, sizeof page);
    if (!all_zero(page.reserved, sizeof page.reserved)) return false;
    if (page.page == 0) model_param_string(out, (core_str_t){"", 0});
    else model_param_id(out, page.after_row);
    return true;
}

static bool changed_params(model_request *out, const outcall_go *outgoing) {
    d1_arg_changed changed;
    char key[D1_REQUEST_KEY_TEXT_BYTES];
    size_t len = 0;
    memcpy(&changed, outgoing->arg, sizeof changed);
    if (!all_zero(changed.reserved, sizeof changed.reserved)) return false;
    if (changed.from_ms > 0 && !model_key_text(changed.from_ms, key)) return false;
    if (changed.from_ms > 0) len = sizeof key;
    model_param_string(out, (core_str_t){key, len});
    model_param_string(out, (core_str_t){key, len});
    if (changed.page == 0) model_param_string(out, (core_str_t){"", 0});
    else model_param_id(out, changed.from_id);
    return true;
}

static bool missing_params(model_request *out, const outside_venue_venue *venue, const outcall_go *outgoing) {
    static uint8_t ids[MISSING_MOST][D1_ID_BYTES];
    static char list[LIST_ROOM];
    d1_arg_missing missing;
    size_t got, len = 0;
    memcpy(&missing, outgoing->arg, sizeof missing);
    if (!all_zero(missing.reserved, sizeof missing.reserved)) return false;
    got = outside_venue_record_ids(venue, missing.from_lowest != 0 ? NULL : missing.after, ids, MISSING_MOST);
    list[len++] = '[';
    for (size_t place = 0; place < got && memcmp(ids[place], missing.upto, D1_ID_BYTES) <= 0; place++) {
        if (place > 0) list[len++] = ',';
        list[len++] = '"';
        len += d1_request_model_uuid(ids[place], list + len);
        list[len++] = '"';
    }
    if (len == 1) return false;
    list[len++] = ']';
    model_param_string(out, (core_str_t){list, len});
    return true;
}

static uint64_t notes_hash(core_str_t notes) {
    uint64_t hash = 0xcbf29ce484222325u;
    for (size_t place = 0; notes.ptr != NULL && place < notes.len; place++) {
        hash ^= (uint8_t)notes.ptr[place];
        hash *= 0x100000001b3u;
    }
    return hash;
}

void model_change_arg(const outside_venue_outbound *outbound, uint8_t rounds, d1_arg_change *out) {
    const outside_venue_request *request = &outbound->request;
    memset(out, 0, sizeof *out);
    out->change = request->change;
    out->rounds = rounds;
    out->kind = request->kind;
    out->fields = request->fields;
    out->texts = request->texts;
    memcpy(out->resv, request->resv, sizeof out->resv);
    memcpy(out->table, request->table, sizeof out->table);
    out->notes_hash = notes_hash(outbound->text[RESERVATIONS_FIELD_NOTES - 1]);
    out->arrival_min = request->arrival_min;
    out->party = request->party;
}

static bool outbound_for(const outside_venue_venue *venue, const outcall_go *outgoing, outside_venue_outbound *outbound) {
    d1_arg_change wanted;
    d1_arg_change made;
    memcpy(&wanted, outgoing->arg, sizeof wanted);
    if (!all_zero(wanted.reserved, sizeof wanted.reserved)) return false;
    if (wanted.kind < RESERVATIONS_KIND_UPDATE || wanted.kind > RESERVATIONS_KIND_BOOK) return false;
    if (!outside_venue_outbound_of(venue, wanted.change, outbound)) return false;
    model_change_arg(outbound, wanted.rounds, &made);
    return memcmp(&made, &wanted, sizeof made) == 0;
}

static const char *statement_of(uint16_t operation, uint8_t kind) {
    const char *pulls[6] = {NULL, fx_sql_resv_changed, fx_sql_resv_all, fx_sql_missing, fx_sql_events, fx_sql_series};
    const char *pushes[5] = {NULL, fx_sql_update, fx_sql_cancel, fx_sql_reinstate, fx_sql_book};
    if (operation >= D1_OP_RESV_CHANGED && operation <= D1_OP_SERIES) return pulls[operation];
    if (operation == D1_OP_CHECK) return fx_sql_check;
    if (operation == D1_OP_PUSH && kind >= RESERVATIONS_KIND_UPDATE && kind <= RESERVATIONS_KIND_BOOK) return pushes[kind];
    return NULL;
}

static void open_body(model_request *out, const char *sql) {
    memset(out, 0, sizeof *out);
    put_raw(out, "{\"sql\":", strlen("{\"sql\":"));
    put_string(out, (core_str_t){sql, strlen(sql)});
    put_raw(out, ",\"params\":[", strlen(",\"params\":["));
}

static bool change_params(model_request *out, const outside_venue_venue *venue, const outcall_go *outgoing) {
    static outside_venue_outbound outbound;
    if (!outbound_for(venue, outgoing, &outbound)) return false;
    open_body(out, statement_of(outgoing->operation, outbound.request.kind));
    if (outgoing->operation == D1_OP_CHECK) {
        model_param_id(out, outbound.request.resv);
        return true;
    }
    return d1_request_model_push(out, &outbound);
}

static bool params_of(model_request *out, const outside_venue_venue *venue, const outcall_go *outgoing) {
    switch (outgoing->operation) {
    case D1_OP_RESV_CHANGED: return changed_params(out, outgoing);
    case D1_OP_RESV_MISSING: return missing_params(out, venue, outgoing);
    case D1_OP_RESV_ALL:
    case D1_OP_EVENTS:
    case D1_OP_SERIES: return page_params(out, outgoing);
    default: return change_params(out, venue, outgoing);
    }
}

bool d1_request_model_build(const outside_venue_venue *venue, const outcall_go *outgoing, model_request *out) {
    if (outgoing->service != SERVICE_D1 || outgoing->operation < D1_OP_RESV_CHANGED || outgoing->operation > D1_OP_PUSH) return false;
    if (outgoing->operation != D1_OP_CHECK && outgoing->operation != D1_OP_PUSH) open_body(out, statement_of(outgoing->operation, 0));
    if (!params_of(out, venue, outgoing)) return false;
    put_raw(out, "]}", 2);
    return !out->broken && out->len <= BODY_MOST;
}
