#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/outside/d1/catalog/d1_catalog.h"

static unsigned char payload[512];

static evcat_validity judge(const ev_entry *entry, const void *fixed, uint32_t fixed_bytes, uint32_t length) {
    evcat_validity layout;
    memset(payload, 0, sizeof payload);
    memcpy(payload, fixed, fixed_bytes);
    layout = evcat_layout(entry, payload, length);
    if (layout != EVCAT_VALID) return layout;
    return evcat_values(entry, payload, length);
}

static evcat_validity judge_started(uint16_t operation) {
    d1_started started = {.call = UINT32_MAX, .operation = operation};
    return judge(&d1_started_entry, &started, sizeof started, sizeof started);
}

static evcat_validity judge_ended(uint8_t reserved, uint8_t outcome) {
    d1_ended ended = {.call = 1, .operation = D1_OP_RESV_CHANGED, .reserved = reserved, .outcome = outcome};
    return judge(&d1_ended_entry, &ended, sizeof ended, sizeof ended);
}

static evcat_validity judge_ended_numbers(uint16_t status, uint16_t retry) {
    d1_ended ended = {.call = 1, .operation = D1_OP_PUSH, .http_status = status, .retry_after_s = retry};
    return judge(&d1_ended_entry, &ended, sizeof ended, sizeof ended);
}

static evcat_validity judge_parse_next(uint8_t phase, uint32_t offset, uint32_t rows) {
    d1_parse_next next = {.go_seq = UINT64_MAX, .operation = D1_OP_RESV_ALL, .phase = phase, .offset = offset, .rows = rows};
    return judge(&d1_parse_next_entry, &next, sizeof next, sizeof next);
}

static evcat_validity judge_unsure(uint32_t reserved) {
    d1_unsure unsure = {.change = UINT32_MAX, .reserved = reserved};
    return judge(&d1_unsure_entry, &unsure, sizeof unsure, sizeof unsure);
}

static void t_started_op_is_one_to_seven(ctest_t *test) {
    CHECK_EQ_I64(test, judge_started(0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_started(1), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_started(D1_OP_PUSH), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_started(8), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_started(UINT16_MAX), EVCAT_OUT_OF_RANGE);
}

static void t_started_arg_takes_any_bytes(ctest_t *test) {
    d1_started started = {.call = 7, .operation = D1_OP_PUSH};
    memset(started.arg, 0xff, sizeof started.arg);
    CHECK_EQ_I64(test, judge(&d1_started_entry, &started, sizeof started, sizeof started), EVCAT_VALID);
    started.reserved = 1;
    CHECK_EQ_I64(test, judge(&d1_started_entry, &started, sizeof started, sizeof started), EVCAT_NOT_ZERO);
}

static void t_ended_outcome_range_and_reserved_byte(ctest_t *test) {
    CHECK_EQ_I64(test, judge_ended(0, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_ended(0, 10), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_ended(1, 0), EVCAT_NOT_ZERO);
    CHECK_EQ_I64(test, judge_ended(0, 11), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_ended(0, UINT8_MAX), EVCAT_OUT_OF_RANGE);
}

static void t_ended_status_and_retry_after_ranges(ctest_t *test) {
    CHECK_EQ_I64(test, judge_ended_numbers(0, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_ended_numbers(599, 3600), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_ended_numbers(600, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_ended_numbers(0, 3601), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_ended_numbers(UINT16_MAX, UINT16_MAX), EVCAT_OUT_OF_RANGE);
}

static void t_ended_commands_take_any_value(ctest_t *test) {
    d1_ended ended = {.call = UINT32_MAX, .operation = D1_OP_CHECK, .commands = UINT32_MAX};
    memset(ended.done, 0xff, sizeof ended.done);
    CHECK_EQ_I64(test, judge(&d1_ended_entry, &ended, sizeof ended, sizeof ended), EVCAT_VALID);
}

static void t_parse_next_phase_offset_and_rows_at_their_edges(ctest_t *test) {
    CHECK_EQ_I64(test, judge_parse_next(0, 0, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_parse_next(7, 1048576, 1048576), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_parse_next(8, 0, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_parse_next(0, 1048577, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_parse_next(0, 0, 1048577), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_parse_next(0, UINT32_MAX, UINT32_MAX), EVCAT_OUT_OF_RANGE);
}

static void t_parse_next_takes_a_read_operation_only(ctest_t *test) {
    d1_parse_next next = {.operation = D1_OP_SERIES};
    CHECK_EQ_I64(test, judge(&d1_parse_next_entry, &next, sizeof next, sizeof next), EVCAT_VALID);
    next.operation = D1_OP_CHECK;
    CHECK_EQ_I64(test, judge(&d1_parse_next_entry, &next, sizeof next, sizeof next), EVCAT_OUT_OF_RANGE);
    next.operation = D1_OP_PUSH;
    CHECK_EQ_I64(test, judge(&d1_parse_next_entry, &next, sizeof next, sizeof next), EVCAT_OUT_OF_RANGE);
}

static void t_parse_next_op_and_reserved_byte(ctest_t *test) {
    d1_parse_next next = {.operation = D1_OP_RESV_CHANGED};
    CHECK_EQ_I64(test, judge(&d1_parse_next_entry, &next, sizeof next, sizeof next), EVCAT_VALID);
    next.operation = 0;
    CHECK_EQ_I64(test, judge(&d1_parse_next_entry, &next, sizeof next, sizeof next), EVCAT_OUT_OF_RANGE);
    next.operation = D1_OP_SERIES;
    next.reserved = 1;
    CHECK_EQ_I64(test, judge(&d1_parse_next_entry, &next, sizeof next, sizeof next), EVCAT_NOT_ZERO);
}

static void t_pull_again_op_and_reserved_bytes(ctest_t *test) {
    d1_pull_again again = {.operation = D1_OP_SERIES};
    CHECK_EQ_I64(test, judge(&d1_pull_again_entry, &again, sizeof again, sizeof again), EVCAT_VALID);
    again.operation = D1_OP_CHECK;
    CHECK_EQ_I64(test, judge(&d1_pull_again_entry, &again, sizeof again, sizeof again), EVCAT_OUT_OF_RANGE);
    again.operation = D1_OP_EVENTS;
    again.reserved[D1_PULL_AGAIN_RESERVED_BYTES - 1] = 1;
    CHECK_EQ_I64(test, judge(&d1_pull_again_entry, &again, sizeof again, sizeof again), EVCAT_NOT_ZERO);
}

static void t_unsure_takes_any_change_and_a_zero_reserved_word(ctest_t *test) {
    CHECK_EQ_I64(test, judge_unsure(0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_unsure(1), EVCAT_NOT_ZERO);
    CHECK_EQ_I64(test, judge_unsure(UINT32_MAX), EVCAT_NOT_ZERO);
}

static evcat_validity judge_parse_slice(uint8_t phase, uint32_t offset, uint32_t rows) {
    d1_parse_slice slice = {.go_seq = UINT64_MAX, .phase = phase, .offset = offset, .rows = rows};
    memset(slice.hash, 0xff, sizeof slice.hash);
    return judge(&d1_parse_slice_entry, &slice, sizeof slice, sizeof slice);
}

static void t_parse_slice_phase_offset_and_rows_at_their_edges(ctest_t *test) {
    CHECK_EQ_I64(test, judge_parse_slice(0, 0, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_parse_slice(7, 1048576, 1048576), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_parse_slice(8, 0, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_parse_slice(0, 1048577, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_parse_slice(0, 0, 1048577), EVCAT_OUT_OF_RANGE);
}

static void t_parse_slice_reserved_bytes_are_zero(ctest_t *test) {
    d1_parse_slice slice = {.go_seq = 1};
    for (size_t index = 0; index < D1_PARSE_SLICE_RESERVED_BYTES; index++) {
        memset(slice.reserved, 0, sizeof slice.reserved);
        slice.reserved[index] = 1;
        CHECK_EQ_I64(test, judge(&d1_parse_slice_entry, &slice, sizeof slice, sizeof slice), EVCAT_NOT_ZERO);
    }
    CHECK_EQ_I64(test, judge(&d1_parse_slice_entry, &slice, sizeof slice, sizeof slice - 1), EVCAT_SHORT);
}

static void t_a_short_or_long_fixed_part_is_refused(ctest_t *test) {
    d1_unsure unsure = {.change = 1};
    CHECK_EQ_I64(test, judge(&d1_unsure_entry, &unsure, sizeof unsure, sizeof unsure - 1), EVCAT_SHORT);
    CHECK_EQ_I64(test, judge(&d1_unsure_entry, &unsure, sizeof unsure, sizeof unsure + 1), EVCAT_LONG);
    CHECK_EQ_I64(test, judge(&d1_started_entry, &unsure, sizeof unsure, sizeof unsure), EVCAT_SHORT);
    CHECK_EQ_I64(test, judge(&d1_ended_entry, &unsure, sizeof unsure, D1_ENDED_BYTES + 1), EVCAT_LONG);
}

CTEST_SUITE("d1_payload",
            {"started_op_is_one_to_seven", t_started_op_is_one_to_seven},
            {"started_arg_takes_any_bytes", t_started_arg_takes_any_bytes},
            {"ended_outcome_range_and_reserved_byte", t_ended_outcome_range_and_reserved_byte},
            {"ended_status_and_retry_after_ranges", t_ended_status_and_retry_after_ranges},
            {"ended_commands_take_any_value", t_ended_commands_take_any_value},
            {"parse_next_phase_offset_and_rows_at_their_edges", t_parse_next_phase_offset_and_rows_at_their_edges},
            {"parse_next_takes_a_read_operation_only", t_parse_next_takes_a_read_operation_only},
            {"parse_next_op_and_reserved_byte", t_parse_next_op_and_reserved_byte},
            {"pull_again_op_and_reserved_bytes", t_pull_again_op_and_reserved_bytes},
            {"unsure_takes_any_change_and_a_zero_reserved_word", t_unsure_takes_any_change_and_a_zero_reserved_word},
            {"parse_slice_phase_offset_and_rows_at_their_edges", t_parse_slice_phase_offset_and_rows_at_their_edges},
            {"parse_slice_reserved_bytes_are_zero", t_parse_slice_reserved_bytes_are_zero},
            {"a_short_or_long_fixed_part_is_refused", t_a_short_or_long_fixed_part_is_refused})
