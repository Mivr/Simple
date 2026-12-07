#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/reservations/resv_change/tests/resv_change_bench.h"
#include "systems/venue/reservations/resv_change/tests/resv_change_direct.h"

enum { PARTY = RESERVATIONS_CHANGE_PARTY, TABLE = RESERVATIONS_CHANGE_TABLE, ARRIVAL = RESERVATIONS_CHANGE_ARRIVAL };

static uint8_t refused_update(const bench_update *update) {
    if (bench_update_request(update) != EVTEST_OK) return BENCH_NO_OUTPUT;
    return resv_change_bench_reason();
}

static void t_an_update_without_fields_is_bad_field(ctest_t *test) {
    CHECK(test, bench_open_night());
    CHECK_EQ_U64(test, refused_update(&(bench_update){.reservation = 1, .fields = 0}), RESERVATIONS_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, resv_change_bench_outputs(), 2);
    CHECK_EQ_U64(test, resv_change_bench_kind(0), RESERVATIONS_REJECTED);
    CHECK_EQ_U64(test, resv_change_bench_kind(1), RESERVATIONS_ANSWERED);
}

static void t_an_update_field_outside_the_updatable_ones_is_bad_field(ctest_t *test) {
    const uint8_t fields[] = {RESERVATIONS_CHANGE_STATUS, RESERVATIONS_CHANGE_EVENT, RESERVATIONS_CHANGE_GUEST, 0xFF,
                              PARTY | RESERVATIONS_CHANGE_STATUS};
    CHECK(test, bench_open_night());
    for (size_t index = 0; index < sizeof fields; index++) {
        bench_update update = {.reservation = 1, .fields = fields[index], .party = 3};
        CHECK_EQ_U64(test, refused_update(&update), RESERVATIONS_REJECT_BAD_FIELD);
    }
    CHECK_EQ_U64(test, resv_change_bench_book()->n_rejected, sizeof fields);
}

static void t_a_value_without_its_field_is_bad_field(ctest_t *test) {
    CHECK(test, bench_open_night());
    CHECK_EQ_U64(test, refused_update(&(bench_update){.reservation = 1, .fields = PARTY, .party = 3, .table = "b2"}),
                 RESERVATIONS_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, refused_update(&(bench_update){.reservation = 1, .fields = TABLE, .table = "b2", .party = 3}),
                 RESERVATIONS_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, refused_update(&(bench_update){.reservation = 1, .fields = PARTY, .party = 3, .arrival = 900}),
                 RESERVATIONS_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, refused_update(&(bench_update){.reservation = 1, .fields = ARRIVAL, .arrival = 900, .party = 3}),
                 RESERVATIONS_REJECT_BAD_FIELD);
}

static void t_notes_without_the_notes_field_are_bad_field(ctest_t *test) {
    CHECK(test, bench_open_night());
    CHECK_EQ_U64(test, refused_update(&(bench_update){.reservation = 1, .fields = PARTY, .party = 3, .notes = "by the window"}),
                 RESERVATIONS_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, refused_update(&(bench_update){.reservation = 1, .fields = RESERVATIONS_CHANGE_NOTES, .notes = ""}),
                 0);
}

static void t_a_request_without_an_admission_time_is_bad_field(ctest_t *test) {
    const int64_t times[] = {INT64_MIN, 0, -5, 999999, INT64_MIN + 1};
    CHECK(test, bench_open_night());
    for (size_t index = 0; index < sizeof times / sizeof times[0]; index++) {
        resv_change_bench_set_time(times[index]);
        CHECK_EQ_U64(test, refused_update(&(bench_update){.reservation = 1, .fields = PARTY, .party = 3}),
                     RESERVATIONS_REJECT_BAD_FIELD);
    }
    resv_change_bench_set_time(resv_change_bench_seconds(1));
    CHECK_EQ_U64(test, refused_update(&(bench_update){.reservation = 1, .fields = PARTY, .party = 3}), 0);
}

static void t_a_zero_reservation_is_bad_field_for_every_kind(ctest_t *test) {
    CHECK(test, bench_open_night());
    CHECK_EQ_U64(test, refused_update(&(bench_update){.reservation = 0, .fields = PARTY, .party = 3}),
                 RESERVATIONS_REJECT_BAD_FIELD);
    CHECK_EQ_I64(test, bench_cancel_request(0, "guest called"), EVTEST_OK);
    CHECK_EQ_U64(test, resv_change_bench_reason(), RESERVATIONS_REJECT_BAD_FIELD);
    CHECK_EQ_I64(test, bench_reinstate_request(0), EVTEST_OK);
    CHECK_EQ_U64(test, resv_change_bench_reason(), RESERVATIONS_REJECT_BAD_FIELD);
}

static void t_a_cancel_without_a_reason_is_bad_field(ctest_t *test) {
    CHECK(test, bench_open_night());
    CHECK_EQ_I64(test, bench_cancel_request(1, NULL), EVTEST_OK);
    CHECK_EQ_U64(test, resv_change_bench_reason(), RESERVATIONS_REJECT_BAD_FIELD);
    CHECK_EQ_I64(test, bench_cancel_request(1, "guest called"), EVTEST_OK);
    CHECK_EQ_U64(test, resv_change_bench_reason(), 0);
}

static void t_a_booking_without_a_name_is_bad_field(ctest_t *test) {
    bench_booking booking = {.event = 1, .table = "booth-9", .party = 3, .phone = "+000 000 0101", .email = "a@example.com"};
    CHECK(test, bench_open_night());
    CHECK_EQ_I64(test, bench_book_request(&booking), EVTEST_OK);
    CHECK_EQ_U64(test, resv_change_bench_reason(), RESERVATIONS_REJECT_BAD_FIELD);
    booking.name = "Mira Example";
    CHECK_EQ_I64(test, bench_book_request(&booking), EVTEST_OK);
    CHECK_EQ_U64(test, resv_change_bench_reason(), 0);
}

static void t_a_booking_with_a_bad_language_is_bad_field(ctest_t *test) {
    const char *langs[] = {"EN", "e1", "\xC3\xA9", "  ", "e\0"};
    bench_booking booking = {.event = 1, .table = "booth-9", .party = 3, .name = "Mira Example"};
    CHECK(test, bench_open_night());
    for (size_t index = 0; index < sizeof langs / sizeof langs[0]; index++) {
        booking.lang = langs[index];
        CHECK_EQ_I64(test, bench_book_request(&booking), EVTEST_OK);
        CHECK_EQ_U64(test, resv_change_bench_reason(), RESERVATIONS_REJECT_BAD_FIELD);
    }
    booking.lang = "bg";
    CHECK_EQ_I64(test, bench_book_request(&booking), EVTEST_OK);
    CHECK_EQ_U64(test, resv_change_bench_reason(), 0);
}

static uint8_t direct_reason(const char *tail, uint32_t tail_bytes) {
    static direct_sink sink;
    reservations_book book = {.call = resv_change_bench_call(RESERVATIONS_TOOL_BOOK), .party = 3, .arrival_min = 1290, .name_bytes = 5};
    direct_call call = {.kind = RESERVATIONS_BOOK, .payload = &book, .payload_bytes = sizeof book,
                        .tail = (const unsigned char *)tail, .tail_bytes = tail_bytes, .time_us = resv_change_bench_seconds(BENCH_NOW)};
    resv_change_bench_event_id(book.event, 1);
    bench_table(book.table, "booth-9");
    memcpy(book.lang, "en", 2);
    resv_change_direct_run(&call, &sink);
    if (sink.commits == 0) return BENCH_NO_OUTPUT;
    return sink.bytes[sink.commits - 1][offsetof(reservations_answered, outcome)] == RESERVATIONS_OUTCOME_REFUSED
               ? sink.bytes[sink.commits - 1][offsetof(reservations_answered, reason)]
               : 0;
}

static void t_a_tail_that_is_not_the_declared_lengths_is_bad_field(ctest_t *test) {
    CHECK(test, bench_open_night());
    CHECK_EQ_U64(test, direct_reason("abc", 3), RESERVATIONS_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, direct_reason("abcdefg", 7), RESERVATIONS_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, direct_reason(NULL, 0), RESERVATIONS_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, direct_reason(NULL, 5), RESERVATIONS_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, direct_reason("abcde", 5), 0);
}

static void t_the_layout_check_stops_a_tail_that_is_not_the_lengths(ctest_t *test) {
    reservations_book book = {.call = resv_change_bench_call(RESERVATIONS_TOOL_BOOK), .party = 3, .arrival_min = 1290, .name_bytes = 5};
    CHECK(test, bench_open_night());
    resv_change_bench_event_id(book.event, 1);
    bench_table(book.table, "booth-9");
    memcpy(book.lang, "en", 2);
    CHECK_EQ_I64(test, bench_send_payload(RESERVATIONS_BOOK, &book, sizeof book, "abc"), EVTEST_INVALID);
    CHECK_EQ_I64(test, bench_send_payload(RESERVATIONS_BOOK, &book, sizeof book, "abcde"), EVTEST_OK);
}

static void t_a_malformed_request_is_bad_field_before_any_other_check(ctest_t *test) {
    reservations_rejected rejected;
    CHECK(test, bench_open_night());
    CHECK_EQ_U64(test, refused_update(&(bench_update){.reservation = 77, .fields = 0}), RESERVATIONS_REJECT_BAD_FIELD);
    rejected = resv_change_bench_rejected(0);
    CHECK_EQ_U64(test, rejected.command, RESERVATIONS_COMMAND_REQUEST);
    CHECK_EQ_U64(test, rejected.change, 0);
    CHECK_EQ_U64(test, rejected.field, 0);
    CHECK_EQ_U64(test, resv_change_bench_book()->n_rejected, 1);
    CHECK_EQ_U64(test, bench_last_change(), 0);
}

CTEST_SUITE("resv_change_shape",
            {"an_update_without_fields_is_bad_field", t_an_update_without_fields_is_bad_field},
            {"an_update_field_outside_the_updatable_ones_is_bad_field", t_an_update_field_outside_the_updatable_ones_is_bad_field},
            {"a_value_without_its_field_is_bad_field", t_a_value_without_its_field_is_bad_field},
            {"notes_without_the_notes_field_are_bad_field", t_notes_without_the_notes_field_are_bad_field},
            {"a_request_without_an_admission_time_is_bad_field", t_a_request_without_an_admission_time_is_bad_field},
            {"a_zero_reservation_is_bad_field_for_every_kind", t_a_zero_reservation_is_bad_field_for_every_kind},
            {"a_cancel_without_a_reason_is_bad_field", t_a_cancel_without_a_reason_is_bad_field},
            {"a_booking_without_a_name_is_bad_field", t_a_booking_without_a_name_is_bad_field},
            {"a_booking_with_a_bad_language_is_bad_field", t_a_booking_with_a_bad_language_is_bad_field},
            {"a_tail_that_is_not_the_declared_lengths_is_bad_field", t_a_tail_that_is_not_the_declared_lengths_is_bad_field},
            {"the_layout_check_stops_a_tail_that_is_not_the_lengths", t_the_layout_check_stops_a_tail_that_is_not_the_lengths},
            {"a_malformed_request_is_bad_field_before_any_other_check", t_a_malformed_request_is_bad_field_before_any_other_check})
