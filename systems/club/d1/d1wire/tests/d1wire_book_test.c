#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/club/d1/d1wire/tests/d1fx.h"

enum { BODY_ROOM = 16384, JDOM_ROOM = 262144, ARRIVAL_EIGHT = 1200, PARTY_TWO = 2 };

static const int64_t at_utc = 1796497200;
static const char injected_name[] = "Robert'); DROP TABLE reservations;--";
static const char injected_phone[] = "'; DELETE FROM event; --";
static const char injected_email[] = "x\"; DROP TABLE event; --@example.com";
static const char injected_notes[] = "\"); UPDATE reservations SET status = 'cancelled' WHERE 1=1; --\\";
static const char injected_table[] = "B'3;--\"";

static char g_body[BODY_ROOM];
static _Alignas(64) uint8_t g_jdom[JDOM_ROOM];

static club_net_wanted_t change_wanted(uint16_t operation, uint32_t change, uint8_t rounds) {
    resv_outbound_t outbound;
    d1_arg_change_t arg;
    memset(&arg, 0, sizeof arg);
    if (resv_outbound(d1fx_resv(), d1fx_texts(), change, &outbound)) (void)d1wire_change_arg(&outbound, rounds, &arg);
    return d1fx_wanted(operation, &arg, sizeof arg);
}

static resv_request_t book_request(uint8_t texts, const char *table) {
    resv_request_t request;
    memset(&request, 0, sizeof request);
    d1fx_id(d1fx_event_a, request.event);
    memcpy(request.table, table, strlen(table));
    request.at_utc = at_utc;
    request.person = D1FX_PERSON;
    request.kind = RESV_BOOK;
    request.fields = RESV_F_BOOK;
    request.texts = texts;
    request.party = PARTY_TWO;
    request.arrival_min = ARRIVAL_EIGHT;
    memcpy(request.lang, "bg", 2);
    return request;
}

static uint32_t booked(uint8_t texts, const char *table, const char *const text[5]) {
    resv_request_t request = book_request(texts, table);
    d1fx_reset();
    if (!d1fx_prepare()) return 0;
    return d1fx_request(&request, text);
}

static void booking_uuid(uint32_t change, char out[37]) {
    const resv_change_t *entry = resv_change(d1fx_resv(), change);
    memset(out, 0, 37);
    if (entry != NULL) (void)club_id_to_uuid_text(entry->request.resv, out, 37);
}

static const char *book_body(uint32_t change, const char *guest, const char *notes) {
    char uuid[37], token[D1_TOKEN_TEXT_BYTES + 1];
    const resv_change_t *entry = resv_change(d1fx_resv(), change);
    core_buf_t body;
    memset(token, 0, sizeof token);
    booking_uuid(change, uuid);
    if (entry != NULL) (void)d1wire_manage_token(d1fx_str(d1fx_manage_key), entry->request.resv, token);
    (void)core_buf_init(&body, g_body, sizeof g_body);
    core_buf_put_str(&body, d1fx_str("{\"sql\":\""));
    core_buf_put_str(&body, d1fx_str(d1fx_sql_book));
    core_buf_put_str(&body, d1fx_str("\",\"params\":[\""));
    core_buf_put_str(&body, d1fx_str(uuid));
    core_buf_put_str(&body, d1fx_str("\",\"11111111-2222-4333-8444-000000000001\",\"A1\",2,\"20:00\","));
    core_buf_put_str(&body, d1fx_str(guest));
    core_buf_put_str(&body, d1fx_str(",\""));
    core_buf_put_str(&body, d1fx_str(token));
    core_buf_put_str(&body, d1fx_str("\",\"bg\","));
    core_buf_put_str(&body, d1fx_str(notes));
    core_buf_put_str(&body, d1fx_str("]}"));
    return g_body;
}

static const char *placeholder_guest(uint32_t change) {
    static char room[512];
    char uuid[37];
    core_buf_t guest;
    booking_uuid(change, uuid);
    (void)core_buf_init(&guest, room, sizeof room);
    core_buf_put_str(&guest, d1fx_str("\"Иван Пример\",\"manual\",\"manual+"));
    core_buf_put_str(&guest, d1fx_str(uuid));
    core_buf_put_str(&guest, d1fx_str("@booking.invalid\",\"manual+"));
    core_buf_put_str(&guest, d1fx_str(uuid));
    core_buf_put_str(&guest, d1fx_str("@booking.invalid\""));
    return room;
}

static void t_a_booking_without_phone_or_email_binds_the_placeholders(ctest_t *t) {
    const char *texts[5] = {"Иван Пример", NULL, NULL, NULL, NULL};
    uint32_t change = booked(RESV_T_NAME, "A1", texts);
    club_net_wanted_t wanted = change_wanted(D1_OP_PUSH, change, 0);
    club_request_t request;
    const char *want = book_body(change, placeholder_guest(change), "null");
    CHECK(t, change != 0);
    CHECK(t, d1fx_build(&wanted, &request));
    CHECK_EQ_MEM(t, request.body.ptr, request.body.len, want, strlen(want));
}

static void t_a_booking_binds_the_email_and_its_normalized_form(ctest_t *t) {
    const char *texts[5] = {"Ана Пример", "+000 000 000 002", " A.Na+club@GMail.com", "Рожден ден", NULL};
    uint32_t change = booked(RESV_T_NAME | RESV_T_PHONE | RESV_T_EMAIL | RESV_T_NOTES, "A1", texts);
    club_net_wanted_t wanted = change_wanted(D1_OP_PUSH, change, 0);
    club_request_t request;
    const char *want = book_body(change,
                                 "\"Ана Пример\",\"+000 000 000 002\",\" A.Na+club@GMail.com\","
                                 "\"ana@gmail.com\"",
                                 "\"Рожден ден\"");
    CHECK(t, change != 0);
    CHECK(t, d1fx_build(&wanted, &request));
    CHECK_EQ_MEM(t, request.body.ptr, request.body.len, want, strlen(want));
}

static const json_value_t *parsed_body(const club_request_t *request) {
    core_arena_t arena;
    const json_value_t *root = NULL;
    size_t offset = 0;
    if (!core_arena_init(&arena, g_jdom, sizeof g_jdom)) return NULL;
    if (json_parse(&arena, request->body, NULL, &root, &offset) != JSON_OK) return NULL;
    return root;
}

static bool param_is(const json_value_t *root, size_t pos, const char *want) {
    core_str_t got = {NULL, 0};
    return json_get_str(json_at(json_obj_get(root, d1fx_str("params")), pos), &got) &&
           core_str_eq(got, d1fx_str(want));
}

static bool sql_is(const json_value_t *root, const char *want) {
    core_str_t got = {NULL, 0};
    return json_get_str(json_obj_get(root, d1fx_str("sql")), &got) && got.len == strlen(want) &&
           memcmp(got.ptr, want, got.len) == 0;
}

static void t_quotes_and_sql_in_every_booking_text_stay_bound_parameters(ctest_t *t) {
    const char *texts[5] = {injected_name, injected_phone, injected_email, injected_notes, NULL};
    uint32_t change = booked(RESV_T_NAME | RESV_T_PHONE | RESV_T_EMAIL | RESV_T_NOTES, injected_table, texts);
    club_net_wanted_t wanted = change_wanted(D1_OP_PUSH, change, 0);
    club_request_t request;
    const json_value_t *root;
    CHECK(t, change != 0);
    CHECK(t, d1fx_build(&wanted, &request));
    root = parsed_body(&request);
    CHECK(t, sql_is(root, d1fx_sql_book));
    CHECK(t, param_is(root, 2, injected_table));
    CHECK(t, param_is(root, 5, injected_name));
    CHECK(t, param_is(root, 6, injected_phone));
    CHECK(t, param_is(root, 7, injected_email));
    CHECK(t, param_is(root, 11, injected_notes));
    CHECK_EQ_U64(t, json_len(root), 2);
}

static resv_request_t mirror_request(uint8_t kind, uint8_t fields, uint8_t texts, const char *table) {
    resv_request_t request = book_request(texts, table);
    request.kind = kind;
    request.fields = fields;
    request.party = 0;
    request.arrival_min = 0;
    memset(request.lang, 0, sizeof request.lang);
    memset(request.event, 0, sizeof request.event);
    d1fx_id(d1fx_resv_a, request.resv);
    return request;
}

static void t_quotes_and_sql_in_a_cancel_reason_stay_a_bound_parameter(ctest_t *t) {
    const char *texts[5] = {NULL, NULL, NULL, NULL, injected_name};
    resv_request_t cancel = mirror_request(RESV_CANCEL, RESV_F_STATUS, RESV_T_REASON, "");
    club_net_wanted_t wanted;
    club_request_t request;
    d1fx_reset();
    CHECK(t, d1fx_prepare() && d1fx_put_resv(d1fx_resv_a, d1fx_event_a, RESV_ACTIVE));
    wanted = change_wanted(D1_OP_PUSH, d1fx_request(&cancel, texts), 0);
    CHECK(t, d1fx_build(&wanted, &request) && sql_is(parsed_body(&request), d1fx_sql_cancel));
    CHECK(t, param_is(parsed_body(&request), 1, injected_name));
}

static void t_quotes_and_sql_in_a_new_table_and_notes_stay_bound_parameters(ctest_t *t) {
    const char *texts[5] = {NULL, NULL, NULL, injected_notes, NULL};
    resv_request_t update = mirror_request(RESV_UPDATE, RESV_F_NOTES | RESV_F_TABLE, RESV_T_NOTES, injected_table);
    club_net_wanted_t wanted;
    club_request_t request;
    d1fx_reset();
    CHECK(t, d1fx_prepare() && d1fx_put_resv(d1fx_resv_a, d1fx_event_a, RESV_ACTIVE));
    wanted = change_wanted(D1_OP_PUSH, d1fx_request(&update, texts), 0);
    CHECK(t, d1fx_build(&wanted, &request) && sql_is(parsed_body(&request), d1fx_sql_update));
    CHECK(t, param_is(parsed_body(&request), 1, injected_table) && param_is(parsed_body(&request), 7, injected_notes));
}

CTEST_SUITE("d1wire_book",
            {"a_booking_without_phone_or_email_binds_the_placeholders",
             t_a_booking_without_phone_or_email_binds_the_placeholders},
            {"a_booking_binds_the_email_and_its_normalized_form",
             t_a_booking_binds_the_email_and_its_normalized_form},
            {"quotes_and_sql_in_every_booking_text_stay_bound_parameters",
             t_quotes_and_sql_in_every_booking_text_stay_bound_parameters},
            {"quotes_and_sql_in_a_cancel_reason_stay_a_bound_parameter",
             t_quotes_and_sql_in_a_cancel_reason_stay_a_bound_parameter},
            {"quotes_and_sql_in_a_new_table_and_notes_stay_bound_parameters",
             t_quotes_and_sql_in_a_new_table_and_notes_stay_bound_parameters})
