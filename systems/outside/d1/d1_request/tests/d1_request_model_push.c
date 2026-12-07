#include <string.h>

#include "lib/fmt/hmac/hmac.h"
#include "systems/outside/d1/d1_request/tests/d1_request_model.h"

enum {
    CLOCK_MOST = 1799,
    UTC_TEXT = 20,
    KEY_SECONDS = 19,
    NUMBER_ROOM = 24,
    EMAIL_ROOM = 128,
    PLACEHOLDER_ROOM = 64,
    MAC_BYTES = 32,
    TOKEN_RAW = 18,
    TOKEN_TEXT = 24,
    DECIMAL = 10
};

static const char base64url[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

static core_str_t text_of(const outside_venue_outbound *outbound, uint8_t field) {
    core_str_t text = outbound->text[field - 1];
    return text.ptr == NULL ? (core_str_t){"", 0} : text;
}

static core_str_t table_of(const char table[RESERVATIONS_TABLE_BYTES]) {
    size_t len = 0;
    while (len < RESERVATIONS_TABLE_BYTES && table[len] != '\0') len++;
    return (core_str_t){table, len};
}

static void param_number(model_request *out, uint64_t value) {
    char room[NUMBER_ROOM];
    size_t place = sizeof room - 1;
    room[place] = '\0';
    do {
        room[--place] = (char)('0' + value % DECIMAL);
        value /= DECIMAL;
    } while (value > 0);
    model_param_raw(out, room + place);
}

static bool param_clock(model_request *out, uint16_t minutes) {
    char clock[6] = {0};
    if (minutes > CLOCK_MOST) return false;
    clock[0] = (char)('0' + minutes / 60 / DECIMAL);
    clock[1] = (char)('0' + minutes / 60 % DECIMAL);
    clock[2] = ':';
    clock[3] = (char)('0' + minutes % 60 / DECIMAL);
    clock[4] = (char)('0' + minutes % 60 % DECIMAL);
    model_param_string(out, (core_str_t){clock, 5});
    return true;
}

static void flagged(model_request *out, bool set) { model_param_raw(out, set ? "1" : "0"); }

static bool update_params(model_request *out, const outside_venue_outbound *outbound) {
    const outside_venue_request *request = &outbound->request;
    flagged(out, (request->fields & RESERVATIONS_CHANGE_TABLE) != 0);
    if ((request->fields & RESERVATIONS_CHANGE_TABLE) != 0) model_param_string(out, table_of(request->table));
    else model_param_raw(out, "null");
    flagged(out, (request->fields & RESERVATIONS_CHANGE_PARTY) != 0);
    if ((request->fields & RESERVATIONS_CHANGE_PARTY) != 0) param_number(out, request->party);
    else model_param_raw(out, "null");
    flagged(out, (request->fields & RESERVATIONS_CHANGE_ARRIVAL) != 0);
    if ((request->fields & RESERVATIONS_CHANGE_ARRIVAL) == 0) model_param_raw(out, "null");
    else if (!param_clock(out, request->arrival_min)) return false;
    flagged(out, (request->fields & RESERVATIONS_CHANGE_NOTES) != 0);
    if ((request->fields & RESERVATIONS_CHANGE_NOTES) != 0) model_param_text(out, text_of(outbound, RESERVATIONS_FIELD_NOTES));
    else model_param_raw(out, "null");
    model_param_id(out, request->resv);
    return true;
}

static bool cancel_params(model_request *out, const outside_venue_outbound *outbound) {
    char key[D1_REQUEST_KEY_TEXT_BYTES];
    int64_t at_utc = outbound->request.at_utc;
    if (at_utc < 0 || at_utc > INT64_MAX / 1000 || !model_key_text(at_utc * 1000, key)) return false;
    key[KEY_SECONDS] = 'Z';
    model_param_string(out, (core_str_t){key, UTC_TEXT});
    model_param_text(out, text_of(outbound, RESERVATIONS_FIELD_REASON));
    model_param_id(out, outbound->request.resv);
    return true;
}

static char lower(char letter) { return letter >= 'A' && letter <= 'Z' ? (char)(letter - 'A' + 'a') : letter; }

static bool is_space(char letter) { return letter == ' ' || (letter >= '\t' && letter <= '\r'); }

static core_str_t trimmed(core_str_t text) {
    while (text.len > 0 && is_space(text.ptr[0])) text = (core_str_t){text.ptr + 1, text.len - 1};
    while (text.len > 0 && is_space(text.ptr[text.len - 1])) text.len--;
    return text;
}

static bool same_lower(core_str_t text, const char *literal) {
    if (text.len != strlen(literal)) return false;
    for (size_t place = 0; place < text.len; place++) {
        if (lower(text.ptr[place]) != literal[place]) return false;
    }
    return true;
}

static size_t lowered(core_str_t part, bool drop_dots, char *out, size_t len) {
    for (size_t place = 0; place < part.len; place++) {
        if (drop_dots && part.ptr[place] == '.') continue;
        if (len == EMAIL_ROOM) return EMAIL_ROOM + 1;
        out[len++] = lower(part.ptr[place]);
    }
    return len;
}

static size_t single_at(core_str_t text) {
    size_t found = text.len;
    for (size_t place = 0; place < text.len; place++) {
        if (text.ptr[place] != '@') continue;
        if (found != text.len) return text.len;
        found = place;
    }
    return found;
}

static size_t normalized(core_str_t email, char out[EMAIL_ROOM]) {
    core_str_t text = trimmed(email);
    size_t sign = single_at(text), plus = 0, len;
    core_str_t local;
    core_str_t domain;
    if (sign == text.len || sign == 0 || sign + 1 >= text.len) return lowered(text, false, out, 0);
    local = (core_str_t){text.ptr, sign};
    domain = (core_str_t){text.ptr + sign + 1, text.len - sign - 1};
    while (plus < local.len && local.ptr[plus] != '+') plus++;
    local.len = plus;
    len = lowered(local, same_lower(domain, "gmail.com") || same_lower(domain, "googlemail.com"), out, 0);
    if (len >= EMAIL_ROOM) return EMAIL_ROOM + 1;
    out[len++] = '@';
    return lowered(domain, false, out, len);
}

static void email_params(model_request *out, const outside_venue_outbound *outbound) {
    char room[PLACEHOLDER_ROOM];
    char made[EMAIL_ROOM];
    core_str_t email = text_of(outbound, RESERVATIONS_FIELD_EMAIL);
    size_t len;
    if (email.len > 0) {
        len = normalized(email, made);
        model_param_string(out, email);
        model_param_string(out, (core_str_t){made, len > EMAIL_ROOM ? 0 : len});
        return;
    }
    memcpy(room, "manual+", 7);
    len = 7 + d1_request_model_uuid(outbound->request.resv, room + 7);
    memcpy(room + len, "@booking.invalid", 16);
    model_param_string(out, (core_str_t){room, len + 16});
    model_param_string(out, (core_str_t){room, len + 16});
}

static void token_param(model_request *out, const uint8_t resv[D1_ID_BYTES]) {
    uint8_t key[MAC_BYTES];
    uint8_t mac[MAC_BYTES];
    char uuid[D1_REQUEST_UUID_TEXT_BYTES];
    char token[TOKEN_TEXT];
    size_t len = d1_request_model_uuid(resv, uuid);
    if (!hmac_hex_decode(fx_manage_key, strlen(fx_manage_key), key) ||
        !hmac_sha256(key, sizeof key, (const uint8_t *)uuid, len, mac)) {
        out->broken = true;
        return;
    }
    for (size_t group = 0; group < TOKEN_RAW / 3; group++) {
        uint32_t bits = (uint32_t)mac[group * 3] << 16 | (uint32_t)mac[group * 3 + 1] << 8 | mac[group * 3 + 2];
        for (size_t letter = 0; letter < 4; letter++) token[group * 4 + letter] = base64url[bits >> (18 - 6 * letter) & 63];
    }
    model_param_string(out, (core_str_t){token, sizeof token});
}

static bool book_params(model_request *out, const outside_venue_outbound *outbound) {
    const outside_venue_request *request = &outbound->request;
    core_str_t phone = text_of(outbound, RESERVATIONS_FIELD_PHONE);
    model_param_id(out, request->resv);
    model_param_id(out, request->event);
    model_param_string(out, table_of(request->table));
    param_number(out, request->party);
    if (!param_clock(out, request->arrival_min)) return false;
    model_param_string(out, text_of(outbound, RESERVATIONS_FIELD_NAME));
    model_param_string(out, phone.len > 0 ? phone : (core_str_t){"manual", 6});
    email_params(out, outbound);
    token_param(out, request->resv);
    model_param_string(out, (core_str_t){request->lang, sizeof request->lang});
    model_param_text(out, text_of(outbound, RESERVATIONS_FIELD_NOTES));
    return true;
}

bool d1_request_model_push(model_request *out, const outside_venue_outbound *outbound) {
    switch (outbound->request.kind) {
    case RESERVATIONS_KIND_UPDATE: return update_params(out, outbound);
    case RESERVATIONS_KIND_CANCEL: return cancel_params(out, outbound);
    case RESERVATIONS_KIND_REINSTATE: model_param_id(out, outbound->request.resv); return true;
    case RESERVATIONS_KIND_BOOK: return book_params(out, outbound);
    default: return false;
    }
}
