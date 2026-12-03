#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/demo_kiosk/desk/desk/tests/desk_bench.h"

static uint32_t outputs_of_ask(uint32_t request, uint32_t counter, int32_t amount) {
    if (!desk_bench_open()) return UINT32_MAX;
    if (desk_bench_ask(request, counter, amount, "") != EVTEST_OK) return UINT32_MAX;
    return evtest_output_count(desk_bench_get());
}

static bool is_rejected(uint32_t counter, int32_t amount) {
    desk_answer expected = {.counter = counter, .request = 5, .outcome = DESK_OUTCOME_REJECTED};
    return outputs_of_ask(5, counter, amount) == 1 && evtest_only_output(desk_bench_get(), &(evtest_expect){DESK_ANSWER, sizeof expected, &expected});
}

static bool is_forwarded(uint32_t counter, int32_t amount) {
    return outputs_of_ask(5, counter, amount) == 2;
}

static void t_counter_zero_is_rejected(ctest_t *test) {
    CHECK(test, is_rejected(0, 1));
}

static void t_counter_one_is_forwarded(ctest_t *test) {
    CHECK(test, is_forwarded(1, 1));
}

static void t_counter_one_thousand_is_forwarded(ctest_t *test) {
    CHECK(test, is_forwarded(1000, 1));
}

static void t_counter_one_thousand_and_one_is_rejected(ctest_t *test) {
    CHECK(test, is_rejected(1001, 1));
}

static void t_counter_at_the_top_of_its_type_is_rejected(ctest_t *test) {
    CHECK(test, is_rejected(UINT32_MAX, 1));
}

static void t_amount_minus_one_thousand_is_forwarded(ctest_t *test) {
    CHECK(test, is_forwarded(1, -1000));
}

static void t_amount_minus_one_thousand_and_one_is_rejected(ctest_t *test) {
    CHECK(test, is_rejected(1, -1001));
}

static void t_amount_plus_one_thousand_is_forwarded(ctest_t *test) {
    CHECK(test, is_forwarded(1, 1000));
}

static void t_amount_plus_one_thousand_and_one_is_rejected(ctest_t *test) {
    CHECK(test, is_rejected(1, 1001));
}

static void t_amount_zero_is_forwarded(ctest_t *test) {
    CHECK(test, is_forwarded(1, 0));
}

static void t_amounts_at_the_ends_of_their_type_are_rejected(ctest_t *test) {
    CHECK(test, is_rejected(1, INT32_MIN));
    CHECK(test, is_rejected(1, INT32_MAX));
}

static void t_request_zero_is_served(ctest_t *test) {
    CHECK_EQ_U64(test, outputs_of_ask(0, 1, 1), 2);
}

static void t_request_two_hundred_fifty_five_is_served(ctest_t *test) {
    CHECK_EQ_U64(test, outputs_of_ask(255, 1, 1), 2);
}

static void t_request_two_hundred_fifty_six_is_refused_as_invalid(ctest_t *test) {
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_ask(256, 1, 1, ""), EVTEST_INVALID);
}

static void t_label_of_thirty_three_bytes_is_refused_as_invalid(ctest_t *test) {
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_ask(1, 1, 1, "0123456789abcdef0123456789abcdefX"), EVTEST_INVALID);
}

static void t_added_with_ticket_two_fifty_five_is_answered(ctest_t *test) {
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_fold_waiting(255, false), EVTEST_OK);
    CHECK_EQ_I64(test, desk_bench_added(255, 1, 1, false), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(desk_bench_get()), 1);
}

static void t_added_with_ticket_two_fifty_six_is_answered_nothing_when_stored(ctest_t *test) {
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_added(256, 1, 1, true), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(desk_bench_get()), 0);
}

static void t_added_with_a_ticket_above_thirty_two_bits_answers_nothing(ctest_t *test) {
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_added(UINT64_C(0x100000001), 1, 1, true), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(desk_bench_get()), 0);
}

static void t_refused_with_ticket_two_fifty_five_is_answered(ctest_t *test) {
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_fold_waiting(255, false), EVTEST_OK);
    CHECK_EQ_I64(test, desk_bench_refused(255, 1, COUNTS_REFUSED_FULL, false), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(desk_bench_get()), 1);
}

static void t_refused_with_ticket_two_fifty_six_answers_nothing(ctest_t *test) {
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_refused(256, 1, COUNTS_REFUSED_FULL, true), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(desk_bench_get()), 0);
}

static void t_refused_with_a_reason_outside_one_and_two_is_invalid_when_fresh(ctest_t *test) {
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_refused(1, 1, 0, false), EVTEST_INVALID);
    CHECK_EQ_I64(test, desk_bench_refused(1, 1, 3, false), EVTEST_INVALID);
}

CTEST_SUITE("desk_edges",
            {"counter_zero_is_rejected", t_counter_zero_is_rejected},
            {"counter_one_is_forwarded", t_counter_one_is_forwarded},
            {"counter_one_thousand_is_forwarded", t_counter_one_thousand_is_forwarded},
            {"counter_one_thousand_and_one_is_rejected", t_counter_one_thousand_and_one_is_rejected},
            {"counter_at_the_top_of_its_type_is_rejected", t_counter_at_the_top_of_its_type_is_rejected},
            {"amount_minus_one_thousand_is_forwarded", t_amount_minus_one_thousand_is_forwarded},
            {"amount_minus_one_thousand_and_one_is_rejected", t_amount_minus_one_thousand_and_one_is_rejected},
            {"amount_plus_one_thousand_is_forwarded", t_amount_plus_one_thousand_is_forwarded},
            {"amount_plus_one_thousand_and_one_is_rejected", t_amount_plus_one_thousand_and_one_is_rejected},
            {"amount_zero_is_forwarded", t_amount_zero_is_forwarded},
            {"amounts_at_the_ends_of_their_type_are_rejected", t_amounts_at_the_ends_of_their_type_are_rejected},
            {"request_zero_is_served", t_request_zero_is_served},
            {"request_two_hundred_fifty_five_is_served", t_request_two_hundred_fifty_five_is_served},
            {"request_two_hundred_fifty_six_is_refused_as_invalid",
             t_request_two_hundred_fifty_six_is_refused_as_invalid},
            {"label_of_thirty_three_bytes_is_refused_as_invalid", t_label_of_thirty_three_bytes_is_refused_as_invalid},
            {"added_with_ticket_two_fifty_five_is_answered", t_added_with_ticket_two_fifty_five_is_answered},
            {"added_with_ticket_two_fifty_six_is_answered_nothing_when_stored",
             t_added_with_ticket_two_fifty_six_is_answered_nothing_when_stored},
            {"added_with_a_ticket_above_thirty_two_bits_answers_nothing",
             t_added_with_a_ticket_above_thirty_two_bits_answers_nothing},
            {"refused_with_ticket_two_fifty_five_is_answered", t_refused_with_ticket_two_fifty_five_is_answered},
            {"refused_with_ticket_two_fifty_six_answers_nothing", t_refused_with_ticket_two_fifty_six_answers_nothing},
            {"refused_with_a_reason_outside_one_and_two_is_invalid_when_fresh",
             t_refused_with_a_reason_outside_one_and_two_is_invalid_when_fresh})
