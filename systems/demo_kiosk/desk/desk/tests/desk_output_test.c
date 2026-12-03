#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/demo_kiosk/desk/desk/tests/desk_bench.h"

static void t_counts_add_bytes_are_pinned_exactly(ctest_t *test) {
    static const unsigned char expected[] = {0x07, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00,
                                             0x19, 0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                                             'a', 'b', 'c'};
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_ask(7, 3, 25, "abc"), EVTEST_OK);
    CHECK(test, evtest_output_is(desk_bench_get(), 0, &(evtest_expect){DESK_BENCH_FOREIGN_ADD, sizeof expected, expected}));
}

static void t_counts_add_with_a_negative_amount_bytes_are_pinned(ctest_t *test) {
    static const unsigned char expected[] = {0x2A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xE8, 0x03, 0x00, 0x00,
                                             0x18, 0xFC, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_ask(42, 1000, -1000, ""), EVTEST_OK);
    CHECK(test, evtest_output_is(desk_bench_get(), 0, &(evtest_expect){DESK_BENCH_FOREIGN_ADD, sizeof expected, expected}));
}

static void t_waiting_bytes_are_pinned_exactly(ctest_t *test) {
    static const unsigned char expected[] = {0x07, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_ask(7, 3, 25, "abc"), EVTEST_OK);
    CHECK(test, evtest_output_is(desk_bench_get(), 1, &(evtest_expect){DESK_WAITING, sizeof expected, expected}));
}

static void t_added_answer_bytes_are_pinned_exactly(ctest_t *test) {
    static const unsigned char expected[] = {0xD6, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x03, 0x00, 0x00, 0x00,
                                             0x07, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_fold_waiting(7, false), EVTEST_OK);
    CHECK_EQ_I64(test, desk_bench_added(7, -42, 3, false), EVTEST_OK);
    CHECK(test, evtest_only_output(desk_bench_get(), &(evtest_expect){DESK_ANSWER, sizeof expected, expected}));
}

static void t_full_answer_bytes_are_pinned_exactly(ctest_t *test) {
    static const unsigned char expected[] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x05, 0x00, 0x00, 0x00,
                                             0x08, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_fold_waiting(8, false), EVTEST_OK);
    CHECK_EQ_I64(test, desk_bench_refused(8, 5, COUNTS_REFUSED_FULL, false), EVTEST_OK);
    CHECK(test, evtest_only_output(desk_bench_get(), &(evtest_expect){DESK_ANSWER, sizeof expected, expected}));
}

static void t_unknown_answer_bytes_are_pinned_exactly(ctest_t *test) {
    static const unsigned char expected[] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46, 0x00, 0x00, 0x00,
                                             0x08, 0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_fold_waiting(8, false), EVTEST_OK);
    CHECK_EQ_I64(test, desk_bench_refused(8, 70, COUNTS_REFUSED_UNKNOWN, false), EVTEST_OK);
    CHECK(test, evtest_only_output(desk_bench_get(), &(evtest_expect){DESK_ANSWER, sizeof expected, expected}));
}

static void t_rejected_answer_bytes_are_pinned_exactly(ctest_t *test) {
    static const unsigned char expected[] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                                             0x04, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_ask(4, 0, 5, "ignored"), EVTEST_OK);
    CHECK(test, evtest_only_output(desk_bench_get(), &(evtest_expect){DESK_ANSWER, sizeof expected, expected}));
}

static void t_duplicate_answer_bytes_are_pinned_exactly(ctest_t *test) {
    static const unsigned char expected[] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00,
                                             0xFF, 0x00, 0x00, 0x00, 0x05, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_fold_waiting(255, false), EVTEST_OK);
    CHECK_EQ_I64(test, desk_bench_ask(255, 2, 5, ""), EVTEST_OK);
    CHECK(test, evtest_only_output(desk_bench_get(), &(evtest_expect){DESK_ANSWER, sizeof expected, expected}));
}

static void t_outputs_carry_the_cause_and_the_time_of_the_ask(ctest_t *test) {
    ev_head head = {0};
    const unsigned char *payload = NULL;
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_ask(7, 3, 25, "abc"), EVTEST_OK);
    for (uint32_t index = 0; index < 2; index++) {
        CHECK(test, evtest_output(desk_bench_get(), index, &head, &payload));
        CHECK_EQ_U64(test, head.cause, 1);
        CHECK_EQ_I64(test, head.time_us, 1000);
    }
    CHECK_EQ_U64(test, head.kind, DESK_WAITING);
    CHECK_EQ_U64(test, head.len, DESK_WAITING_BYTES);
}

static void t_a_valid_ask_changes_no_state(ctest_t *test) {
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_ask(7, 3, 25, "abc"), EVTEST_OK);
    CHECK_EQ_U64(test, desk_bench_book()->waiting, 0);
    CHECK(test, !desk_bench_bit(desk_bench_book()->forwarded, 7));
}

static void t_a_new_delivery_drops_the_previous_outputs(ctest_t *test) {
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_ask(7, 3, 25, "abc"), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_fold_outputs(desk_bench_kit()), EVTEST_OK);
    CHECK_EQ_I64(test, desk_bench_added(7, 1, 3, false), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(desk_bench_get()), 1);
}

static void t_unhandled_kinds_are_not_handled(ctest_t *test) {
    desk_waiting waiting = {.request = 1};
    CHECK(test, desk_bench_open());
    CHECK_EQ_I64(test, desk_bench_deliver(DESK_WAITING, &waiting, sizeof waiting, false), EVTEST_NOT_HANDLED);
    CHECK_EQ_I64(test, desk_bench_deliver(DESK_BENCH_FOREIGN_ADD, &waiting, sizeof waiting, false), EVTEST_INVALID);
}

CTEST_SUITE("desk_output",
            {"counts_add_bytes_are_pinned_exactly", t_counts_add_bytes_are_pinned_exactly},
            {"counts_add_with_a_negative_amount_bytes_are_pinned", t_counts_add_with_a_negative_amount_bytes_are_pinned},
            {"waiting_bytes_are_pinned_exactly", t_waiting_bytes_are_pinned_exactly},
            {"added_answer_bytes_are_pinned_exactly", t_added_answer_bytes_are_pinned_exactly},
            {"full_answer_bytes_are_pinned_exactly", t_full_answer_bytes_are_pinned_exactly},
            {"unknown_answer_bytes_are_pinned_exactly", t_unknown_answer_bytes_are_pinned_exactly},
            {"rejected_answer_bytes_are_pinned_exactly", t_rejected_answer_bytes_are_pinned_exactly},
            {"duplicate_answer_bytes_are_pinned_exactly", t_duplicate_answer_bytes_are_pinned_exactly},
            {"outputs_carry_the_cause_and_the_time_of_the_ask", t_outputs_carry_the_cause_and_the_time_of_the_ask},
            {"a_valid_ask_changes_no_state", t_a_valid_ask_changes_no_state},
            {"a_new_delivery_drops_the_previous_outputs", t_a_new_delivery_drops_the_previous_outputs},
            {"unhandled_kinds_are_not_handled", t_unhandled_kinds_are_not_handled})
