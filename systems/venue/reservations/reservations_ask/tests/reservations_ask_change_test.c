#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/reservations/reservations_ask/tests/reservations_ask_bench.h"

enum { JSON_BYTES = 2048 };

static const char cyrillic_notes[] =
    "\xD0\x9C\xD0\xB0\xD1\x81\xD0\xB0 \xD0\xB4\xD0\xBE \xD0\xBF\xD1\x80\xD0\xBE\xD0\xB7\xD0\xBE\xD1\x80\xD0\xB5\xD1\x86"
    "\xD0\xB0, \xD0\xBC\xD0\xBE\xD0\xBB\xD1\x8F.";

static reservations_update update_of(unsigned resv, uint8_t fields) {
    reservations_update request;
    memset(&request, 0, sizeof request);
    ask_bench_resv_id(request.reservation, resv);
    request.fields = fields;
    return request;
}

static bool updated(const char *arguments, const reservations_update *request, const char *tail) {
    ask_bench_request expected = {.kind = RESERVATIONS_UPDATE, .fixed = request, .fixed_bytes = sizeof *request,
                                  .tail = tail};
    return reserve_ask_bench_request_is(RESERVATIONS_TOOL_UPDATE, arguments, &expected);
}

static const char *update_call(char *json, unsigned resv, const char *key, const char *value) {
    snprintf(json, JSON_BYTES, "{\"reservation_id\":\"2b7e1516-28ae-4d2a-9f15-88094f3c4a%02x\",\"%s\":%s}", resv, key,
             value);
    return json;
}

static bool refused_late(const char *arguments, unsigned resv, uint8_t reason) {
    reservations_answered answered = {.outcome = RESERVATIONS_OUTCOME_REFUSED, .reason = reason};
    ask_bench_resv_id(answered.reservation, resv);
    return ask_bench_late(RESERVATIONS_TOOL_UPDATE, arguments, &answered);
}

static void t_an_update_is_requested_and_shown_as_it_will_be(ctest_t *test) {
    reservations_update request = update_of(1, RESERVATIONS_CHANGE_PARTY | RESERVATIONS_CHANGE_ARRIVAL);
    request.party = 5;
    request.arrival_min = 1320;
    CHECK(test, ask_bench_seeded());
    CHECK(test, updated("{\"reservation_id\":\"2b7e1516-28ae-4d2a-9f15-88094f3c4a01\",\"party_size\":5,"
                        "\"arrival\":\"22:00\"}",
                        &request, NULL));
}

static void t_every_field_of_an_update_is_carried(ctest_t *test) {
    reservations_update request = update_of(2, RESERVATIONS_UPDATE_FIELDS_ALL);
    memcpy(request.table, "booth-9", 7);
    request.party = 6;
    request.arrival_min = 0;
    request.notes_bytes = 4;
    CHECK(test, ask_bench_seeded());
    CHECK(test, updated("{\"notes\":\"Late\",\"arrival\":\"00:00\",\"party_size\":6,\"table\":\"booth-9\","
                        "\"reservation_id\":\"2b7e1516-28ae-4d2a-9f15-88094f3c4a02\"}",
                        &request, "Late"));
}

static void t_cyrillic_notes_in_several_parts_round_trip(ctest_t *test) {
    static char json[JSON_BYTES];
    static char quoted[JSON_BYTES];
    reservations_update request = update_of(1, RESERVATIONS_CHANGE_NOTES);
    request.notes_bytes = (uint16_t)strlen(cyrillic_notes);
    snprintf(quoted, sizeof quoted, "\"%s\"", cyrillic_notes);
    CHECK(test, ask_bench_seeded());
    CHECK(test, updated(update_call(json, 1, "notes", quoted), &request, cyrillic_notes));
}

static void t_empty_notes_remove_them(ctest_t *test) {
    static char json[JSON_BYTES];
    reservations_update request = update_of(1, RESERVATIONS_CHANGE_NOTES);
    CHECK(test, ask_bench_seeded());
    CHECK(test, updated(update_call(json, 1, "notes", "\"\""), &request, NULL));
}

static void t_a_party_outside_the_rule_is_refused_here_without_a_command(ctest_t *test) {
    static char json[JSON_BYTES];
    CHECK(test, ask_bench_seeded());
    CHECK(test, refused_late(update_call(json, 1, "party_size", "7"), 1, RESERVATIONS_REJECT_BAD_PARTY));
    CHECK(test, refused_late(update_call(json, 1, "party_size", "1"), 1, RESERVATIONS_REJECT_BAD_PARTY));
}

static void t_an_arrival_after_midnight_is_refused_here(ctest_t *test) {
    static char json[JSON_BYTES];
    CHECK(test, ask_bench_seeded());
    CHECK(test, refused_late(update_call(json, 1, "arrival", "\"24:00\""), 1, RESERVATIONS_REJECT_BAD_ARRIVAL));
}

static void t_a_late_party_is_refused_before_a_late_arrival(ctest_t *test) {
    CHECK(test, ask_bench_seeded());
    CHECK(test, refused_late("{\"reservation_id\":\"2b7e1516-28ae-4d2a-9f15-88094f3c4a02\",\"arrival\":\"30:00\","
                             "\"party_size\":0}",
                             2, RESERVATIONS_REJECT_BAD_PARTY));
}

static void t_a_table_with_a_nul_byte_is_refused_as_not_valid(ctest_t *test) {
    static char json[JSON_BYTES];
    reservations_update request = update_of(1, RESERVATIONS_CHANGE_TABLE);
    memcpy(request.table, "a\0b", 3);
    CHECK(test, ask_bench_seeded());
    CHECK(test, updated(update_call(json, 1, "table", "\"a\\u0000b\""), &request, NULL));
}

static void t_a_waiting_booking_can_be_changed(ctest_t *test) {
    static char json[JSON_BYTES];
    reservations_update request = update_of(7, RESERVATIONS_CHANGE_PARTY);
    request.party = 3;
    CHECK(test, ask_bench_seeded());
    CHECK_EQ_I64(test, ask_bench_booking(7, ASK_BENCH_WINTER, 1), EVTEST_OK);
    CHECK(test, updated(update_call(json, 7, "party_size", "3"), &request, NULL));
}

static void t_a_cancellation_is_requested_with_its_reason(ctest_t *test) {
    reservations_cancel request;
    ask_bench_request expected = {.kind = RESERVATIONS_CANCEL, .fixed = &request, .fixed_bytes = sizeof request,
                                  .tail = "Guest called to cancel"};
    memset(&request, 0, sizeof request);
    ask_bench_resv_id(request.reservation, 2);
    request.reason_bytes = 22;
    CHECK(test, ask_bench_seeded());
    CHECK(test, reserve_ask_bench_request_is(RESERVATIONS_TOOL_CANCEL,
                                     "{\"reservation_id\":\"2b7e1516-28ae-4d2a-9f15-88094f3c4a02\","
                                     "\"reason\":\"Guest called to cancel\"}",
                                     &expected));
}

static void t_a_cancelled_reservation_can_be_asked_back(ctest_t *test) {
    reservations_reinstate request;
    ask_bench_request expected = {.kind = RESERVATIONS_REINSTATE, .fixed = &request, .fixed_bytes = sizeof request};
    memset(&request, 0, sizeof request);
    ask_bench_resv_id(request.reservation, 3);
    CHECK(test, ask_bench_seeded());
    CHECK_EQ_I64(test, ask_bench_reservation(3, ASK_BENCH_WINTER, "booth-2", RESERVATIONS_STATUS_CANCELLED), EVTEST_OK);
    CHECK(test, reserve_ask_bench_request_is(RESERVATIONS_TOOL_REINSTATE,
                                     "{\"reservation_id\":\"2b7e1516-28ae-4d2a-9f15-88094f3c4a03\"}", &expected));
}

static void t_a_reservation_read_names_the_reservation(ctest_t *test) {
    reservations_answered answered = {.outcome = RESERVATIONS_OUTCOME_READ};
    ask_bench_resv_id(answered.reservation, 2);
    CHECK(test, ask_bench_seeded());
    CHECK(test, ask_bench_answered_is(RESERVATIONS_TOOL_GET,
                                      "{\"reservation_id\":\"2b7e1516-28ae-4d2a-9f15-88094f3c4a02\"}", &answered, ""));
}

CTEST_SUITE("reservations_ask_change",
            {"an_update_is_requested_and_shown_as_it_will_be", t_an_update_is_requested_and_shown_as_it_will_be},
            {"every_field_of_an_update_is_carried", t_every_field_of_an_update_is_carried},
            {"cyrillic_notes_in_several_parts_round_trip", t_cyrillic_notes_in_several_parts_round_trip},
            {"empty_notes_remove_them", t_empty_notes_remove_them},
            {"a_party_outside_the_rule_is_refused_here_without_a_command",
             t_a_party_outside_the_rule_is_refused_here_without_a_command},
            {"an_arrival_after_midnight_is_refused_here", t_an_arrival_after_midnight_is_refused_here},
            {"a_late_party_is_refused_before_a_late_arrival", t_a_late_party_is_refused_before_a_late_arrival},
            {"a_table_with_a_nul_byte_is_refused_as_not_valid", t_a_table_with_a_nul_byte_is_refused_as_not_valid},
            {"a_waiting_booking_can_be_changed", t_a_waiting_booking_can_be_changed},
            {"a_cancellation_is_requested_with_its_reason", t_a_cancellation_is_requested_with_its_reason},
            {"a_cancelled_reservation_can_be_asked_back", t_a_cancelled_reservation_can_be_asked_back},
            {"a_reservation_read_names_the_reservation", t_a_reservation_read_names_the_reservation})
