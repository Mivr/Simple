#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/d1/d1_request/tests/d1_request_bench.h"

enum { BODY_ROOM = 16384, GUEST_ROOM = 512, ARRIVAL_EIGHT = 1200, PARTY_TWO = 2, LONG_NOTE_EUROS = 341 };

static const char contract_token[] = "DtMWltMUzRDvkL4Eyy2s7RA7";
static const char injected_name[] = "Robert'); DROP TABLE reservations;--";
static const char injected_phone[] = "'; DELETE FROM event; --";
static const char injected_email[] = "x\"; DROP TABLE event; --@example.com";
static const char injected_notes[] = "\"); UPDATE reservations SET status = 'cancelled' WHERE 1=1; --\\";
static const char injected_table[] = "B'3;--\"";

static reservations_requested book_request(const char *table) {
    reservations_requested request = fx_request(RESERVATIONS_KIND_BOOK, fx_resv_a, RESERVATIONS_CHANGE_FIELDS_ALL);
    d1_request_fx_id(fx_event_a, request.event);
    memcpy(request.table, table, strlen(table));
    request.party = PARTY_TWO;
    request.arrival_min = ARRIVAL_EIGHT;
    memcpy(request.lang, "bg", 2);
    return request;
}

static uint32_t booked(const char *table, const char *const texts[BENCH_TEXT_FIELDS]) {
    reservations_requested request = book_request(table);
    return fx_prepared(&request, texts);
}

static const char *book_body(const char *guest, const char *notes) {
    static char room[BODY_ROOM];
    core_buf_t body;
    (void)core_buf_init(&body, room, sizeof room - 1);
    core_buf_put_str(&body, fx_str("{\"sql\":\""));
    core_buf_put_str(&body, fx_str(fx_sql_book));
    core_buf_put_str(&body, fx_str("\",\"params\":[\""));
    core_buf_put_str(&body, fx_str(fx_resv_a));
    core_buf_put_str(&body, fx_str("\",\"11111111-2222-4333-8444-000000000001\",\"A1\",2,\"20:00\","));
    core_buf_put_str(&body, fx_str(guest));
    core_buf_put_str(&body, fx_str(",\""));
    core_buf_put_str(&body, fx_str(contract_token));
    core_buf_put_str(&body, fx_str("\",\"bg\","));
    core_buf_put_str(&body, fx_str(notes));
    core_buf_put_str(&body, fx_str("]}"));
    room[core_buf_len(&body)] = '\0';
    return room;
}

static const char *placeholder_guest(void) {
    static char room[GUEST_ROOM];
    core_buf_t guest;
    (void)core_buf_init(&guest, room, sizeof room - 1);
    core_buf_put_str(&guest, fx_str("\"Иван Пример\",\"manual\",\"manual+"));
    core_buf_put_str(&guest, fx_str(fx_resv_a));
    core_buf_put_str(&guest, fx_str("@booking.invalid\",\"manual+"));
    core_buf_put_str(&guest, fx_str(fx_resv_a));
    core_buf_put_str(&guest, fx_str("@booking.invalid\""));
    room[core_buf_len(&guest)] = '\0';
    return room;
}

static void t_a_booking_without_phone_or_email_binds_the_placeholders(ctest_t *test) {
    const char *texts[BENCH_TEXT_FIELDS] = {"Иван Пример", NULL, NULL, NULL, NULL};
    uint32_t change = booked("A1", texts);
    const char *want = book_body(placeholder_guest(), "null");
    bench_sent sent;
    CHECK(test, change != 0);
    CHECK(test, fx_change_built(D1_OP_PUSH, change, 0, &sent));
    CHECK_EQ_MEM(test, sent.body.ptr, sent.body.len, want, strlen(want));
}

static void t_a_booking_binds_the_email_and_its_normalized_form(ctest_t *test) {
    const char *texts[BENCH_TEXT_FIELDS] = {"Ана Пример", "+000 000 000 002", " A.Na+club@GMail.com", "Рожден ден", NULL};
    uint32_t change = booked("A1", texts);
    const char *want = book_body("\"Ана Пример\",\"+000 000 000 002\",\" A.Na+club@GMail.com\",\"ana@gmail.com\"",
                                 "\"Рожден ден\"");
    bench_sent sent;
    CHECK(test, change != 0);
    CHECK(test, fx_change_built(D1_OP_PUSH, change, 0, &sent));
    CHECK_EQ_MEM(test, sent.body.ptr, sent.body.len, want, strlen(want));
}

static void t_quotes_and_sql_in_every_booking_text_stay_bound_parameters(ctest_t *test) {
    const char *texts[BENCH_TEXT_FIELDS] = {injected_name, injected_phone, injected_email, injected_notes, NULL};
    uint32_t change = booked(injected_table, texts);
    bench_sent sent;
    CHECK(test, change != 0);
    CHECK(test, fx_change_built(D1_OP_PUSH, change, 0, &sent));
    CHECK(test, fx_sql_is(sent.body, fx_sql_book));
    CHECK(test, fx_param_is(sent.body, 2, injected_table));
    CHECK(test, fx_param_is(sent.body, 5, injected_name));
    CHECK(test, fx_param_is(sent.body, 6, injected_phone));
    CHECK(test, fx_param_is(sent.body, 7, injected_email));
    CHECK(test, fx_param_is(sent.body, 11, injected_notes));
}

static uint32_t mirror_change(uint8_t kind, uint8_t fields, const char *table, const char *const texts[BENCH_TEXT_FIELDS]) {
    reservations_requested request = fx_request(kind, fx_resv_a, fields);
    memcpy(request.table, table, strlen(table));
    return fx_prepared(&request, texts);
}

static void t_quotes_and_sql_in_a_cancel_reason_stay_a_bound_parameter(ctest_t *test) {
    const char *texts[BENCH_TEXT_FIELDS] = {NULL, NULL, NULL, NULL, injected_name};
    uint32_t change = mirror_change(RESERVATIONS_KIND_CANCEL, RESERVATIONS_CHANGE_STATUS, "", texts);
    bench_sent sent;
    CHECK(test, fx_change_built(D1_OP_PUSH, change, 0, &sent) && fx_sql_is(sent.body, fx_sql_cancel));
    CHECK(test, fx_param_is(sent.body, 1, injected_name));
}

static void t_quotes_and_sql_in_a_new_table_and_notes_stay_bound_parameters(ctest_t *test) {
    const char *texts[BENCH_TEXT_FIELDS] = {NULL, NULL, NULL, injected_notes, NULL};
    uint8_t fields = RESERVATIONS_CHANGE_NOTES | RESERVATIONS_CHANGE_TABLE;
    uint32_t change = mirror_change(RESERVATIONS_KIND_UPDATE, fields, injected_table, texts);
    bench_sent sent;
    CHECK(test, fx_change_built(D1_OP_PUSH, change, 0, &sent) && fx_sql_is(sent.body, fx_sql_update));
    CHECK(test, fx_param_is(sent.body, 1, injected_table) && fx_param_is(sent.body, 7, injected_notes));
}

static const char *note_of(const char *unit, size_t times) {
    static char note[BODY_ROOM];
    const char *made = d1_request_fx_repeat(unit, times);
    memcpy(note, made, strlen(made) + 1);
    return note;
}

static void t_a_three_part_note_is_sent_whole_from_part_zero(ctest_t *test) {
    const char *note = note_of("Маса до прозореца, моля. ", 3);
    const char *book_texts[BENCH_TEXT_FIELDS] = {"Иван Пример", NULL, NULL, note, NULL};
    const char *update_texts[BENCH_TEXT_FIELDS] = {NULL, NULL, NULL, note, NULL};
    bench_sent sent;
    CHECK(test, fx_change_built(D1_OP_PUSH, booked("A1", book_texts), 0, &sent));
    CHECK(test, fx_param_is(sent.body, 11, note));
    note = note_of("€", LONG_NOTE_EUROS);
    CHECK(test, fx_change_built(D1_OP_PUSH, booked("A1", book_texts), 0, &sent));
    CHECK(test, fx_param_is(sent.body, 11, note));
    CHECK(test, fx_change_built(D1_OP_PUSH, mirror_change(RESERVATIONS_KIND_UPDATE, RESERVATIONS_CHANGE_NOTES, "", update_texts),
                             0, &sent));
    CHECK(test, fx_param_is(sent.body, 7, note));
}

CTEST_SUITE("d1_request_book",
            {"a_booking_without_phone_or_email_binds_the_placeholders",
             t_a_booking_without_phone_or_email_binds_the_placeholders},
            {"a_booking_binds_the_email_and_its_normalized_form", t_a_booking_binds_the_email_and_its_normalized_form},
            {"quotes_and_sql_in_every_booking_text_stay_bound_parameters",
             t_quotes_and_sql_in_every_booking_text_stay_bound_parameters},
            {"quotes_and_sql_in_a_cancel_reason_stay_a_bound_parameter",
             t_quotes_and_sql_in_a_cancel_reason_stay_a_bound_parameter},
            {"quotes_and_sql_in_a_new_table_and_notes_stay_bound_parameters",
             t_quotes_and_sql_in_a_new_table_and_notes_stay_bound_parameters},
            {"a_three_part_note_is_sent_whole_from_part_zero", t_a_three_part_note_is_sent_whole_from_part_zero})
