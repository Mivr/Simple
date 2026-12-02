#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/demo_kiosk/desk/catalog/desk_catalog.h"

static unsigned char payload[DESK_ASK_BYTES + DESK_LABEL_MAX + 8];

static evcat_validity judge(const ev_entry *entry, const void *fixed, uint32_t fixed_bytes, uint32_t length) {
    evcat_validity layout;
    memset(payload, 0, sizeof payload);
    memcpy(payload, fixed, fixed_bytes);
    layout = evcat_layout(entry, payload, length);
    if (layout != EVCAT_VALID) return layout;
    return evcat_values(entry, payload, length);
}

static evcat_validity judge_ask(uint32_t request, uint16_t label_bytes, uint32_t tail_bytes) {
    desk_ask ask = {.request = request, .counter = 1, .label_bytes = label_bytes};
    return judge(&desk_ask_entry, &ask, sizeof ask, sizeof ask + tail_bytes);
}

static evcat_validity judge_waiting(uint32_t request) {
    desk_waiting waiting = {.request = request};
    return judge(&desk_waiting_entry, &waiting, sizeof waiting, sizeof waiting);
}

static evcat_validity judge_answer(uint32_t request, uint16_t outcome) {
    desk_answer answer = {.total = 1, .counter = 1, .request = request, .outcome = outcome};
    return judge(&desk_answer_entry, &answer, sizeof answer, sizeof answer);
}

static void t_ask_request_range_edges(ctest_t *test) {
    CHECK_EQ_I64(test, judge_ask(0, 0, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_ask(255, 0, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_ask(256, 0, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_ask(UINT32_MAX, 0, 0), EVCAT_OUT_OF_RANGE);
}

static void t_ask_counter_and_amount_have_no_range(ctest_t *test) {
    desk_ask ask = {.request = 1, .counter = UINT32_MAX, .amount = INT32_MIN};
    CHECK_EQ_I64(test, judge(&desk_ask_entry, &ask, sizeof ask, sizeof ask), EVCAT_VALID);
    ask.counter = 0;
    ask.amount = INT32_MAX;
    CHECK_EQ_I64(test, judge(&desk_ask_entry, &ask, sizeof ask, sizeof ask), EVCAT_VALID);
}

static void t_ask_label_range_edges(ctest_t *test) {
    CHECK_EQ_I64(test, judge_ask(1, 0, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_ask(1, 1, 1), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_ask(1, 32, 32), EVCAT_VALID);
    CHECK(test, judge_ask(1, 33, 33) != EVCAT_VALID);
    CHECK(test, judge_ask(1, UINT16_MAX, 32) != EVCAT_VALID);
}

static void t_ask_tail_must_equal_label_bytes(ctest_t *test) {
    CHECK_EQ_I64(test, judge_ask(1, 5, 4), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, judge_ask(1, 5, 6), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, judge_ask(1, 0, 1), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, judge_ask(1, 1, 0), EVCAT_TAIL_MISMATCH);
}

static void t_ask_short_by_one_byte_is_short(ctest_t *test) {
    desk_ask ask = {.request = 1, .counter = 1};
    CHECK_EQ_I64(test, judge(&desk_ask_entry, &ask, sizeof ask, sizeof ask - 1), EVCAT_SHORT);
    CHECK_EQ_I64(test, judge(&desk_ask_entry, &ask, sizeof ask, 0), EVCAT_SHORT);
}

static void t_ask_reserved_bytes_must_be_zero(ctest_t *test) {
    desk_ask ask = {.request = 1, .counter = 1};
    for (uint32_t index = 0; index < sizeof ask.reserved; index++) {
        ask.reserved[index] = 1;
        CHECK_EQ_I64(test, judge(&desk_ask_entry, &ask, sizeof ask, sizeof ask), EVCAT_NOT_ZERO);
        ask.reserved[index] = 0;
    }
}

static void t_waiting_request_range_edges(ctest_t *test) {
    CHECK_EQ_I64(test, judge_waiting(0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_waiting(255), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_waiting(256), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_waiting(UINT32_MAX), EVCAT_OUT_OF_RANGE);
}

static void t_waiting_length_and_reserved_are_checked(ctest_t *test) {
    desk_waiting waiting = {.request = 1};
    CHECK_EQ_I64(test, judge(&desk_waiting_entry, &waiting, sizeof waiting, sizeof waiting - 1), EVCAT_SHORT);
    CHECK_EQ_I64(test, judge(&desk_waiting_entry, &waiting, sizeof waiting, sizeof waiting + 1), EVCAT_LONG);
    waiting.reserved = 1;
    CHECK_EQ_I64(test, judge(&desk_waiting_entry, &waiting, sizeof waiting, sizeof waiting), EVCAT_NOT_ZERO);
}

static void t_answer_request_range_edges(ctest_t *test) {
    CHECK_EQ_I64(test, judge_answer(0, 1), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_answer(255, 1), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_answer(256, 1), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_answer(UINT32_MAX, 1), EVCAT_OUT_OF_RANGE);
}

static void t_answer_outcome_range_edges(ctest_t *test) {
    CHECK_EQ_I64(test, judge_answer(1, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_answer(1, 1), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_answer(1, 5), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_answer(1, 6), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_answer(1, 7), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_answer(1, UINT16_MAX), EVCAT_OUT_OF_RANGE);
}

static void t_answer_total_and_counter_have_no_range(ctest_t *test) {
    desk_answer answer = {.total = INT64_MIN, .counter = UINT32_MAX, .request = 1, .outcome = 1};
    CHECK_EQ_I64(test, judge(&desk_answer_entry, &answer, sizeof answer, sizeof answer), EVCAT_VALID);
    answer.total = INT64_MAX;
    answer.counter = 0;
    CHECK_EQ_I64(test, judge(&desk_answer_entry, &answer, sizeof answer, sizeof answer), EVCAT_VALID);
}

static void t_answer_length_and_reserved_are_checked(ctest_t *test) {
    desk_answer answer = {.total = 1, .counter = 1, .request = 1, .outcome = 1};
    CHECK_EQ_I64(test, judge(&desk_answer_entry, &answer, sizeof answer, sizeof answer - 1), EVCAT_SHORT);
    CHECK_EQ_I64(test, judge(&desk_answer_entry, &answer, sizeof answer, sizeof answer + 1), EVCAT_LONG);
    for (uint32_t index = 0; index < sizeof answer.reserved; index++) {
        answer.reserved[index] = 1;
        CHECK_EQ_I64(test, judge(&desk_answer_entry, &answer, sizeof answer, sizeof answer), EVCAT_NOT_ZERO);
        answer.reserved[index] = 0;
    }
}

CTEST_SUITE("desk_payload",
            {"ask_request_range_edges", t_ask_request_range_edges},
            {"ask_counter_and_amount_have_no_range", t_ask_counter_and_amount_have_no_range},
            {"ask_label_range_edges", t_ask_label_range_edges},
            {"ask_tail_must_equal_label_bytes", t_ask_tail_must_equal_label_bytes},
            {"ask_short_by_one_byte_is_short", t_ask_short_by_one_byte_is_short},
            {"ask_reserved_bytes_must_be_zero", t_ask_reserved_bytes_must_be_zero},
            {"waiting_request_range_edges", t_waiting_request_range_edges},
            {"waiting_length_and_reserved_are_checked", t_waiting_length_and_reserved_are_checked},
            {"answer_request_range_edges", t_answer_request_range_edges},
            {"answer_outcome_range_edges", t_answer_outcome_range_edges},
            {"answer_total_and_counter_have_no_range", t_answer_total_and_counter_have_no_range},
            {"answer_length_and_reserved_are_checked", t_answer_length_and_reserved_are_checked})
