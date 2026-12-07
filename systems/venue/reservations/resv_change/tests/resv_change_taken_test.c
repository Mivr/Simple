#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/reservations/resv_change/tests/resv_change_bench.h"

static bool table_is(const reservations_answered *answered, const char *expected) {
    char table[16];
    bench_table(table, expected);
    return memcmp(answered->table, table, sizeof table) == 0;
}

static uint8_t move_reason(unsigned reservation, const char *table) {
    bench_update update = {.reservation = reservation, .fields = RESERVATIONS_CHANGE_TABLE, .table = table};
    if (bench_update_request(&update) != EVTEST_OK) return BENCH_NO_OUTPUT;
    return resv_change_bench_reason();
}

static uint8_t booking_reason(unsigned event, const char *table) {
    bench_booking booking = {.event = event, .table = table, .party = 3, .arrival = 1380, .name = "Mira Example"};
    if (bench_book_request(&booking) != EVTEST_OK) return BENCH_NO_OUTPUT;
    return resv_change_bench_reason();
}

static bool open_two_rows(void) {
    return bench_open_night() && resv_change_bench_seed_row(2, 1, "booth-2");
}

static void t_taken_table_is_refused_with_the_table(ctest_t *test) {
    reservations_answered answered;
    CHECK(test, open_two_rows());
    CHECK_EQ_U64(test, move_reason(2, "booth-1"), RESERVATIONS_REJECT_TABLE_TAKEN);
    CHECK_EQ_U64(test, resv_change_bench_rejected(0).reason, RESERVATIONS_REJECT_TABLE_TAKEN);
    CHECK_EQ_U64(test, resv_change_bench_rejected(0).command, RESERVATIONS_COMMAND_REQUEST);
    answered = bench_answered(1);
    CHECK_EQ_U64(test, answered.outcome, RESERVATIONS_OUTCOME_REFUSED);
    CHECK(test, table_is(&answered, "booth-1"));
}

static void t_the_answer_to_a_taken_booking_carries_the_booked_table(ctest_t *test) {
    reservations_answered answered;
    CHECK(test, open_two_rows());
    CHECK_EQ_U64(test, booking_reason(1, "booth-1"), RESERVATIONS_REJECT_TABLE_TAKEN);
    answered = bench_answered(1);
    CHECK(test, table_is(&answered, "booth-1"));
    CHECK_EQ_U64(test, answered.reservation[0], 0);
    CHECK_EQ_U64(test, resv_change_bench_kind(0), RESERVATIONS_REJECTED);
}

static void t_the_table_taken_rule_reads_the_effective_view(ctest_t *test) {
    CHECK(test, open_two_rows());
    CHECK_EQ_U64(test, move_reason(2, "booth-1"), RESERVATIONS_REJECT_TABLE_TAKEN);
    CHECK_EQ_I64(test, bench_cancel_request(1, "guest called"), EVTEST_OK);
    CHECK_EQ_U64(test, resv_change_bench_reason(), 0);
    CHECK_EQ_U64(test, move_reason(2, "booth-1"), 0);
    CHECK_EQ_U64(test, booking_reason(1, "booth-1"), RESERVATIONS_REJECT_TABLE_TAKEN);
    CHECK_EQ_U64(test, booking_reason(1, "booth-2"), 0);
    CHECK_EQ_U64(test, booking_reason(2, "booth-1"), RESERVATIONS_REJECT_NO_EVENT);
}

static void t_a_reinstate_is_refused_while_its_table_is_taken(ctest_t *test) {
    reservations_answered answered;
    CHECK(test, bench_open_night());
    CHECK(test, bench_seed_cancelled(2, 1, "booth-1"));
    CHECK_EQ_I64(test, bench_reinstate_request(2), EVTEST_OK);
    CHECK_EQ_U64(test, resv_change_bench_reason(), RESERVATIONS_REJECT_TABLE_TAKEN);
    answered = bench_answered(1);
    CHECK(test, table_is(&answered, "booth-1"));
    CHECK_EQ_I64(test, bench_cancel_request(1, "guest called"), EVTEST_OK);
    CHECK_EQ_I64(test, bench_reinstate_request(2), EVTEST_OK);
    CHECK_EQ_U64(test, resv_change_bench_reason(), 0);
}

static void t_a_move_to_the_own_table_is_not_taken(ctest_t *test) {
    CHECK(test, open_two_rows());
    CHECK_EQ_U64(test, move_reason(1, "booth-1"), 0);
}

static void t_a_waiting_booking_holds_its_table(ctest_t *test) {
    CHECK(test, bench_open_night());
    CHECK_EQ_U64(test, booking_reason(1, "booth-7"), 0);
    CHECK_EQ_U64(test, booking_reason(1, "booth-7"), RESERVATIONS_REJECT_TABLE_TAKEN);
    CHECK_EQ_U64(test, move_reason(1, "booth-7"), RESERVATIONS_REJECT_TABLE_TAKEN);
}

static void t_the_same_table_at_another_event_is_free(ctest_t *test) {
    CHECK(test, bench_open_night());
    CHECK(test, bench_add_event(2, BENCH_EVENT_START, BENCH_EVENT_END));
    CHECK_EQ_U64(test, booking_reason(2, "booth-1"), 0);
}

static void t_the_answers_pin_the_fields_the_view_reads(ctest_t *test) {
    reservations_answered answered;
    uint8_t identity[16];
    CHECK(test, open_two_rows());
    resv_change_bench_id(identity, 2);
    CHECK_EQ_U64(test, move_reason(2, "booth-1"), RESERVATIONS_REJECT_TABLE_TAKEN);
    answered = bench_answered(1);
    CHECK_EQ_MEM(test, answered.reservation, 16, identity, 16);
    CHECK_EQ_U64(test, answered.field, 0);
    CHECK_EQ_U64(test, bench_cancel_request(2, NULL), EVTEST_OK);
    answered = bench_answered(1);
    CHECK_EQ_U64(test, answered.reason, RESERVATIONS_REJECT_BAD_FIELD);
    CHECK_EQ_U64(test, answered.field, 0);
    CHECK(test, table_is(&answered, ""));
    CHECK_EQ_MEM(test, answered.reservation, 16, identity, 16);
    CHECK_EQ_U64(test, answered.change, 0);
}

CTEST_SUITE("resv_change_taken",
            {"the_answers_pin_the_fields_the_view_reads", t_the_answers_pin_the_fields_the_view_reads},
            {"taken_table_is_refused_with_the_table", t_taken_table_is_refused_with_the_table},
            {"the_answer_to_a_taken_booking_carries_the_booked_table", t_the_answer_to_a_taken_booking_carries_the_booked_table},
            {"the_table_taken_rule_reads_the_effective_view", t_the_table_taken_rule_reads_the_effective_view},
            {"a_reinstate_is_refused_while_its_table_is_taken", t_a_reinstate_is_refused_while_its_table_is_taken},
            {"a_move_to_the_own_table_is_not_taken", t_a_move_to_the_own_table_is_not_taken},
            {"a_waiting_booking_holds_its_table", t_a_waiting_booking_holds_its_table},
            {"the_same_table_at_another_event_is_free", t_the_same_table_at_another_event_is_free})
