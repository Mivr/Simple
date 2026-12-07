#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/reservations/resv_change/tests/resv_change_bench.h"

enum { PARTY = RESERVATIONS_CHANGE_PARTY, TABLE = RESERVATIONS_CHANGE_TABLE, ARRIVAL = RESERVATIONS_CHANGE_ARRIVAL };

static uint8_t party_reason(unsigned reservation, uint8_t party) {
    bench_update update = {.reservation = reservation, .fields = PARTY, .party = party};
    if (bench_update_request(&update) != EVTEST_OK) return BENCH_NO_OUTPUT;
    return resv_change_bench_reason();
}

static uint8_t booking_reason(unsigned event, const char *table, uint8_t party) {
    bench_booking booking = {.event = event, .table = table, .party = party, .name = "Mira Example"};
    if (bench_book_request(&booking) != EVTEST_OK) return BENCH_NO_OUTPUT;
    return resv_change_bench_reason();
}

static void t_unknown_and_state_rules_come_after_the_shape(ctest_t *test) {
    CHECK(test, bench_open_night());
    CHECK_EQ_U64(test, party_reason(2, 5), RESERVATIONS_REJECT_UNKNOWN);
    CHECK_EQ_I64(test, bench_reinstate_request(1), EVTEST_OK);
    CHECK_EQ_U64(test, resv_change_bench_reason(), RESERVATIONS_REJECT_NOT_CANCELLED);
    CHECK_EQ_I64(test, bench_cancel_request(1, "guest called"), EVTEST_OK);
    CHECK_EQ_U64(test, resv_change_bench_reason(), 0);
    CHECK_EQ_U64(test, resv_change_bench_apply(1), EVTEST_OK);
    CHECK_EQ_I64(test, bench_cancel_request(1, "guest called"), EVTEST_OK);
    CHECK_EQ_U64(test, resv_change_bench_reason(), RESERVATIONS_REJECT_NOT_ACTIVE);
    CHECK_EQ_U64(test, party_reason(1, 4), RESERVATIONS_REJECT_NOT_ACTIVE);
}

static void t_the_refusal_names_the_reservation_it_was_asked_about(ctest_t *test) {
    uint8_t identity[16];
    CHECK(test, bench_open_night());
    CHECK_EQ_U64(test, party_reason(2, 5), RESERVATIONS_REJECT_UNKNOWN);
    resv_change_bench_id(identity, 2);
    CHECK_EQ_MEM(test, resv_change_bench_rejected(0).reservation, 16, identity, 16);
    CHECK_EQ_MEM(test, bench_answered(1).reservation, 16, identity, 16);
    CHECK_EQ_U64(test, bench_answered(1).outcome, RESERVATIONS_OUTCOME_REFUSED);
}

static void t_a_failed_booking_is_unknown_to_later_requests(ctest_t *test) {
    bench_booking booking = {.event = 1, .table = "booth-9", .party = 3, .name = "Mira Example"};
    uint8_t identity[16];
    CHECK(test, bench_open_night());
    CHECK_EQ_I64(test, bench_book_request(&booking), EVTEST_OK);
    memcpy(identity, bench_requested(0).resv, 16);
    CHECK_EQ_I64(test, resv_change_bench_fail(1, "website: guest already booked"), EVTEST_OK);
    CHECK_EQ_I64(test, bench_cancel_identity(identity, "guest called"), EVTEST_OK);
    CHECK_EQ_U64(test, resv_change_bench_reason(), RESERVATIONS_REJECT_UNKNOWN);
}

static void t_a_waiting_booking_can_be_changed(ctest_t *test) {
    bench_booking booking = {.event = 1, .table = "booth-9", .party = 3, .name = "Mira Example"};
    uint8_t identity[16];
    CHECK(test, bench_open_night());
    CHECK_EQ_I64(test, bench_book_request(&booking), EVTEST_OK);
    memcpy(identity, bench_requested(0).resv, 16);
    CHECK_EQ_I64(test, bench_cancel_identity(identity, "why"), EVTEST_OK);
    CHECK_EQ_U64(test, resv_change_bench_reason(), 0);
    CHECK_EQ_U64(test, bench_requested(0).change, 2);
}

static void t_party_and_arrival_outside_the_local_ranges_are_refused(ctest_t *test) {
    bench_update arrival = {.reservation = 1, .fields = ARRIVAL, .arrival = 1440};
    CHECK(test, bench_open_night());
    CHECK_EQ_U64(test, party_reason(1, 1), RESERVATIONS_REJECT_BAD_PARTY);
    CHECK_EQ_U64(test, party_reason(1, 7), RESERVATIONS_REJECT_BAD_PARTY);
    CHECK_EQ_U64(test, party_reason(1, 255), RESERVATIONS_REJECT_BAD_PARTY);
    CHECK_EQ_U64(test, booking_reason(1, "booth-9", 7), RESERVATIONS_REJECT_BAD_PARTY);
    CHECK_EQ_I64(test, bench_update_request(&arrival), EVTEST_OK);
    CHECK_EQ_U64(test, resv_change_bench_reason(), RESERVATIONS_REJECT_BAD_ARRIVAL);
    arrival.arrival = 5999;
    CHECK_EQ_I64(test, bench_update_request(&arrival), EVTEST_OK);
    CHECK_EQ_U64(test, resv_change_bench_reason(), RESERVATIONS_REJECT_BAD_ARRIVAL);
    arrival = (bench_update){.reservation = 1, .fields = ARRIVAL | PARTY, .party = 2, .arrival = 1439};
    CHECK_EQ_I64(test, bench_update_request(&arrival), EVTEST_OK);
    CHECK_EQ_U64(test, resv_change_bench_reason(), 0);
    CHECK_EQ_U64(test, party_reason(1, 6), 0);
}

static void t_the_party_is_judged_before_the_arrival(ctest_t *test) {
    bench_update update = {.reservation = 1, .fields = PARTY | ARRIVAL, .party = 9, .arrival = 2000};
    CHECK(test, bench_open_night());
    CHECK_EQ_I64(test, bench_update_request(&update), EVTEST_OK);
    CHECK_EQ_U64(test, resv_change_bench_reason(), RESERVATIONS_REJECT_BAD_PARTY);
}

static void t_bad_tables_are_refused(ctest_t *test) {
    bench_update update = {.reservation = 1, .fields = TABLE, .table = ""};
    reservations_update raw = {.call = resv_change_bench_call(RESERVATIONS_TOOL_UPDATE), .fields = TABLE};
    CHECK(test, bench_open_night());
    CHECK_EQ_I64(test, bench_update_request(&update), EVTEST_OK);
    CHECK_EQ_U64(test, resv_change_bench_reason(), RESERVATIONS_REJECT_BAD_TABLE);
    resv_change_bench_id(raw.reservation, 1);
    raw.table[0] = (char)0xC3;
    CHECK_EQ_I64(test, bench_send_payload(RESERVATIONS_UPDATE, &raw, sizeof raw, NULL), EVTEST_OK);
    CHECK_EQ_U64(test, resv_change_bench_reason(), RESERVATIONS_REJECT_BAD_TABLE);
    memcpy(raw.table, "b2\0z", 4);
    CHECK_EQ_I64(test, bench_send_payload(RESERVATIONS_UPDATE, &raw, sizeof raw, NULL), EVTEST_OK);
    CHECK_EQ_U64(test, resv_change_bench_reason(), RESERVATIONS_REJECT_BAD_TABLE);
    CHECK_EQ_U64(test, booking_reason(1, "", 3), RESERVATIONS_REJECT_BAD_TABLE);
}

static void t_the_event_must_be_known_and_not_ended(ctest_t *test) {
    CHECK(test, bench_open_night());
    CHECK_EQ_U64(test, booking_reason(9, "booth-9", 3), RESERVATIONS_REJECT_NO_EVENT);
    CHECK(test, bench_add_draft_event(3));
    CHECK_EQ_U64(test, booking_reason(3, "booth-9", 3), RESERVATIONS_REJECT_NO_EVENT);
    resv_change_bench_set_time(resv_change_bench_seconds(BENCH_EVENT_END));
    CHECK_EQ_U64(test, booking_reason(1, "booth-9", 3), RESERVATIONS_REJECT_EVENT_ENDED);
    resv_change_bench_set_time(resv_change_bench_seconds(BENCH_EVENT_END - 1));
    CHECK_EQ_U64(test, booking_reason(1, "booth-9", 3), 0);
}

static void t_an_ended_event_stops_a_booking_but_not_a_change(ctest_t *test) {
    CHECK(test, bench_open_night());
    resv_change_bench_set_time(resv_change_bench_seconds(BENCH_EVENT_END + 5));
    CHECK_EQ_U64(test, booking_reason(1, "booth-9", 3), RESERVATIONS_REJECT_EVENT_ENDED);
    CHECK_EQ_U64(test, party_reason(1, 5), 0);
    CHECK_EQ_I64(test, bench_cancel_request(1, "guest called"), EVTEST_OK);
    CHECK_EQ_U64(test, resv_change_bench_reason(), 0);
}

static void t_a_request_on_a_reservation_whose_event_is_gone_has_no_event(ctest_t *test) {
    CHECK(test, bench_open_night());
    CHECK(test, resv_change_bench_seed_row(2, 4, "booth-1"));
    CHECK_EQ_U64(test, party_reason(2, 3), RESERVATIONS_REJECT_NO_EVENT);
    CHECK_EQ_U64(test, bench_answered(1).event[15], 4);
}

static void t_a_status_outside_the_two_is_neither_active_nor_cancelled(ctest_t *test) {
    CHECK(test, bench_open_night());
    CHECK(test, bench_seed_with_status(2, 1, 7));
    CHECK_EQ_U64(test, party_reason(2, 3), RESERVATIONS_REJECT_NOT_ACTIVE);
    CHECK_EQ_I64(test, bench_reinstate_request(2), EVTEST_OK);
    CHECK_EQ_U64(test, resv_change_bench_reason(), RESERVATIONS_REJECT_NOT_CANCELLED);
    CHECK(test, bench_seed_with_status(3, 1, 0));
    CHECK_EQ_U64(test, party_reason(3, 3), RESERVATIONS_REJECT_NOT_ACTIVE);
}

CTEST_SUITE("resv_change_state",
            {"unknown_and_state_rules_come_after_the_shape", t_unknown_and_state_rules_come_after_the_shape},
            {"the_refusal_names_the_reservation_it_was_asked_about", t_the_refusal_names_the_reservation_it_was_asked_about},
            {"a_failed_booking_is_unknown_to_later_requests", t_a_failed_booking_is_unknown_to_later_requests},
            {"a_waiting_booking_can_be_changed", t_a_waiting_booking_can_be_changed},
            {"party_and_arrival_outside_the_local_ranges_are_refused", t_party_and_arrival_outside_the_local_ranges_are_refused},
            {"the_party_is_judged_before_the_arrival", t_the_party_is_judged_before_the_arrival},
            {"bad_tables_are_refused", t_bad_tables_are_refused},
            {"the_event_must_be_known_and_not_ended", t_the_event_must_be_known_and_not_ended},
            {"an_ended_event_stops_a_booking_but_not_a_change", t_an_ended_event_stops_a_booking_but_not_a_change},
            {"a_request_on_a_reservation_whose_event_is_gone_has_no_event",
             t_a_request_on_a_reservation_whose_event_is_gone_has_no_event},
            {"a_status_outside_the_two_is_neither_active_nor_cancelled",
             t_a_status_outside_the_two_is_neither_active_nor_cancelled})
