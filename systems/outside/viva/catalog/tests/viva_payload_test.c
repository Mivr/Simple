#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/outside/viva/catalog/viva_catalog.h"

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
    viva_started started = {.call = UINT32_MAX, .operation = operation};
    return judge(&viva_started_entry, &started, sizeof started, sizeof started);
}

static evcat_validity judge_ended(uint8_t note, uint8_t outcome) {
    viva_ended ended = {.call = 1, .operation = VIVA_OP_SALES, .note = note, .outcome = outcome};
    return judge(&viva_ended_entry, &ended, sizeof ended, sizeof ended);
}

static evcat_validity judge_ended_numbers(uint16_t status, uint16_t retry) {
    viva_ended ended = {.call = 1, .operation = VIVA_OP_TOKEN, .http_status = status, .retry_after_s = retry};
    return judge(&viva_ended_entry, &ended, sizeof ended, sizeof ended);
}

static evcat_validity judge_parse_next(uint8_t phase, uint32_t offset, uint32_t rows) {
    viva_parse_next next = {.go_seq = UINT64_MAX, .operation = VIVA_OP_WALLETS, .phase = phase, .offset = offset, .rows = rows};
    return judge(&viva_parse_next_entry, &next, sizeof next, sizeof next);
}

static evcat_validity judge_unsure(uint16_t operation, uint16_t reserved) {
    viva_unsure unsure = {.call = UINT32_MAX, .operation = operation, .reserved = reserved};
    return judge(&viva_unsure_entry, &unsure, sizeof unsure, sizeof unsure);
}

static evcat_validity judge_raise(uint16_t kind, uint8_t reserved) {
    viva_raise_refused refused = {.kind = kind};
    memset(refused.subject, 0xff, sizeof refused.subject);
    refused.reserved[VIVA_RAISE_REFUSED_RESERVED_BYTES - 1] = reserved;
    return judge(&viva_raise_refused_entry, &refused, sizeof refused, sizeof refused);
}

static void t_started_op_is_one_to_five(ctest_t *test) {
    CHECK_EQ_I64(test, judge_started(0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_started(1), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_started(VIVA_OP_TOKEN), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_started(6), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_started(UINT16_MAX), EVCAT_OUT_OF_RANGE);
}

static void t_started_arg_takes_any_bytes(ctest_t *test) {
    viva_started started = {.call = 7, .operation = VIVA_OP_TOKEN};
    memset(started.arg, 0xff, sizeof started.arg);
    CHECK_EQ_I64(test, judge(&viva_started_entry, &started, sizeof started, sizeof started), EVCAT_VALID);
    started.reserved = 1;
    CHECK_EQ_I64(test, judge(&viva_started_entry, &started, sizeof started, sizeof started), EVCAT_NOT_ZERO);
}

static void t_ended_note_and_outcome_ranges(ctest_t *test) {
    CHECK_EQ_I64(test, judge_ended(0, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_ended(0, 10), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_ended(3, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_ended(4, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_ended(UINT8_MAX, 0), EVCAT_OUT_OF_RANGE);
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
    viva_ended ended = {.call = UINT32_MAX, .operation = VIVA_OP_TOKEN, .commands = UINT32_MAX};
    memset(ended.done, 0xff, sizeof ended.done);
    CHECK_EQ_I64(test, judge(&viva_ended_entry, &ended, sizeof ended, sizeof ended), EVCAT_VALID);
}

static void t_parse_next_phase_offset_and_rows_at_their_edges(ctest_t *test) {
    CHECK_EQ_I64(test, judge_parse_next(0, 0, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_parse_next(7, 1048576, 1048576), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_parse_next(8, 0, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_parse_next(0, 1048577, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_parse_next(0, 0, 1048577), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_parse_next(0, UINT32_MAX, UINT32_MAX), EVCAT_OUT_OF_RANGE);
}

static void t_parse_next_takes_a_list_operation_only(ctest_t *test) {
    viva_parse_next next = {.operation = VIVA_OP_ACCOUNT_TXNS};
    CHECK_EQ_I64(test, judge(&viva_parse_next_entry, &next, sizeof next, sizeof next), EVCAT_VALID);
    next.operation = VIVA_OP_TOKEN;
    CHECK_EQ_I64(test, judge(&viva_parse_next_entry, &next, sizeof next, sizeof next), EVCAT_OUT_OF_RANGE);
    next.operation = VIVA_OP_TOKEN;
    CHECK_EQ_I64(test, judge(&viva_parse_next_entry, &next, sizeof next, sizeof next), EVCAT_OUT_OF_RANGE);
}

static void t_parse_next_op_and_reserved_byte(ctest_t *test) {
    viva_parse_next next = {.operation = VIVA_OP_SALES};
    CHECK_EQ_I64(test, judge(&viva_parse_next_entry, &next, sizeof next, sizeof next), EVCAT_VALID);
    next.operation = 0;
    CHECK_EQ_I64(test, judge(&viva_parse_next_entry, &next, sizeof next, sizeof next), EVCAT_OUT_OF_RANGE);
    next.operation = VIVA_OP_ACCOUNT_TXNS;
    next.reserved = 1;
    CHECK_EQ_I64(test, judge(&viva_parse_next_entry, &next, sizeof next, sizeof next), EVCAT_NOT_ZERO);
}

static void t_pull_again_op_and_reserved_bytes(ctest_t *test) {
    viva_pull_again again = {.operation = VIVA_OP_ACCOUNT_TXNS};
    CHECK_EQ_I64(test, judge(&viva_pull_again_entry, &again, sizeof again, sizeof again), EVCAT_VALID);
    again.operation = VIVA_OP_TOKEN;
    CHECK_EQ_I64(test, judge(&viva_pull_again_entry, &again, sizeof again, sizeof again), EVCAT_OUT_OF_RANGE);
    again.operation = VIVA_OP_BENEFICIARIES;
    again.reserved[VIVA_PULL_AGAIN_RESERVED_BYTES - 1] = 1;
    CHECK_EQ_I64(test, judge(&viva_pull_again_entry, &again, sizeof again, sizeof again), EVCAT_NOT_ZERO);
}

static void t_unsure_takes_any_call_and_a_read_or_token_operation(ctest_t *test) {
    CHECK_EQ_I64(test, judge_unsure(VIVA_OP_SALES, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_unsure(VIVA_OP_TOKEN, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_unsure(0, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_unsure(6, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_unsure(VIVA_OP_SALES, 1), EVCAT_NOT_ZERO);
}

static void t_raise_refused_takes_the_failing_kind_only(ctest_t *test) {
    CHECK_EQ_I64(test, judge_raise(VIVA_NOTIFY_ADAPTER_FAILING, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_raise(VIVA_NOTIFY_ADAPTER_FAILING - 1, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_raise(VIVA_NOTIFY_ADAPTER_FAILING + 1, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_raise(0, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_raise(UINT16_MAX, 0), EVCAT_OUT_OF_RANGE);
}

static void t_raise_refused_reserved_bytes_are_zero(ctest_t *test) {
    CHECK_EQ_I64(test, judge_raise(VIVA_NOTIFY_ADAPTER_FAILING, 1), EVCAT_NOT_ZERO);
    CHECK_EQ_I64(test, judge_raise(VIVA_NOTIFY_ADAPTER_FAILING, UINT8_MAX), EVCAT_NOT_ZERO);
}

static viva_done_token token_done(uint32_t expires) {
    viva_done_token done = {.expires_in_s = expires, .answer = VIVA_ANSWER_TOKEN};
    return done;
}

static void t_token_result_expires_in_is_300_to_86400(ctest_t *test) {
    viva_done_token done = token_done(VIVA_TOKEN_LIFE_MIN_S);
    CHECK(test, viva_done_token_valid(&done));
    done = token_done(VIVA_TOKEN_LIFE_MAX_S);
    CHECK(test, viva_done_token_valid(&done));
    done = token_done(VIVA_TOKEN_LIFE_MIN_S - 1);
    CHECK(test, !viva_done_token_valid(&done));
    done = token_done(VIVA_TOKEN_LIFE_MAX_S + 1);
    CHECK(test, !viva_done_token_valid(&done));
    done = token_done(UINT32_MAX);
    CHECK(test, !viva_done_token_valid(&done));
    done = token_done(0);
    CHECK(test, !viva_done_token_valid(&done));
}

static void t_token_result_refuses_other_answers_and_stray_bytes(ctest_t *test) {
    viva_done_token done = token_done(3600);
    done.answer = VIVA_ANSWER_DATA;
    CHECK(test, !viva_done_token_valid(&done));
    done = token_done(3600);
    done.reserved_gap[VIVA_DONE_TOKEN_GAP_BYTES - 1] = 1;
    CHECK(test, !viva_done_token_valid(&done));
    done = token_done(3600);
    done.error_code = 1;
    CHECK(test, !viva_done_token_valid(&done));
    CHECK(test, !viva_done_token_valid(NULL));
}

static evcat_validity judge_parse_slice(uint8_t phase, uint32_t offset, uint32_t rows) {
    viva_parse_slice slice = {.go_seq = UINT64_MAX, .phase = phase, .offset = offset, .rows = rows};
    memset(slice.hash, 0xff, sizeof slice.hash);
    return judge(&viva_parse_slice_entry, &slice, sizeof slice, sizeof slice);
}

static void t_parse_slice_phase_offset_and_rows_at_their_edges(ctest_t *test) {
    CHECK_EQ_I64(test, judge_parse_slice(0, 0, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_parse_slice(7, 1048576, 1048576), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_parse_slice(8, 0, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_parse_slice(0, 1048577, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_parse_slice(0, 0, 1048577), EVCAT_OUT_OF_RANGE);
}

static void t_parse_slice_reserved_bytes_are_zero(ctest_t *test) {
    viva_parse_slice slice = {.go_seq = 1};
    for (size_t index = 0; index < VIVA_PARSE_SLICE_RESERVED_BYTES; index++) {
        memset(slice.reserved, 0, sizeof slice.reserved);
        slice.reserved[index] = 1;
        CHECK_EQ_I64(test, judge(&viva_parse_slice_entry, &slice, sizeof slice, sizeof slice), EVCAT_NOT_ZERO);
    }
    CHECK_EQ_I64(test, judge(&viva_parse_slice_entry, &slice, sizeof slice, sizeof slice - 1), EVCAT_SHORT);
}

static void t_a_short_or_long_fixed_part_is_refused(ctest_t *test) {
    viva_unsure unsure = {.call = 1, .operation = VIVA_OP_SALES};
    CHECK_EQ_I64(test, judge(&viva_unsure_entry, &unsure, sizeof unsure, sizeof unsure - 1), EVCAT_SHORT);
    CHECK_EQ_I64(test, judge(&viva_unsure_entry, &unsure, sizeof unsure, sizeof unsure + 1), EVCAT_LONG);
    CHECK_EQ_I64(test, judge(&viva_started_entry, &unsure, sizeof unsure, sizeof unsure), EVCAT_SHORT);
    CHECK_EQ_I64(test, judge(&viva_ended_entry, &unsure, sizeof unsure, VIVA_ENDED_BYTES + 1), EVCAT_LONG);
}

static evcat_validity judge_config(uint8_t terminal_count, uint8_t start_set, uint8_t reserved) {
    viva_config_set config = {.start_day = INT32_MIN, .terminal_count = terminal_count, .start_set = start_set};
    memset(config.terminals, 0xff, sizeof config.terminals);
    config.reserved[1] = reserved;
    return judge(&viva_config_set_entry, &config, sizeof config, sizeof config);
}

static void t_config_set_counts_at_their_edges(ctest_t *test) {
    CHECK_EQ_I64(test, judge_config(0, 0, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_config(16, 1, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_config(17, 0, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_config(0, 2, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_config(0, 0, 1), EVCAT_NOT_ZERO);
}

static void t_config_set_is_exactly_72_bytes(ctest_t *test) {
    viva_config_set config = {.terminal_count = 1};
    CHECK_EQ_I64(test, judge(&viva_config_set_entry, &config, sizeof config, 71), EVCAT_SHORT);
    CHECK(test, judge(&viva_config_set_entry, &config, sizeof config, 73) != EVCAT_VALID);
}

CTEST_SUITE("viva_payload",
            {"started_op_is_one_to_five", t_started_op_is_one_to_five},
            {"started_arg_takes_any_bytes", t_started_arg_takes_any_bytes},
            {"ended_note_and_outcome_ranges", t_ended_note_and_outcome_ranges},
            {"ended_status_and_retry_after_ranges", t_ended_status_and_retry_after_ranges},
            {"ended_commands_take_any_value", t_ended_commands_take_any_value},
            {"parse_next_phase_offset_and_rows_at_their_edges", t_parse_next_phase_offset_and_rows_at_their_edges},
            {"parse_next_takes_a_list_operation_only", t_parse_next_takes_a_list_operation_only},
            {"parse_next_op_and_reserved_byte", t_parse_next_op_and_reserved_byte},
            {"pull_again_op_and_reserved_bytes", t_pull_again_op_and_reserved_bytes},
            {"unsure_takes_any_call_and_a_read_or_token_operation", t_unsure_takes_any_call_and_a_read_or_token_operation},
            {"raise_refused_takes_the_failing_kind_only", t_raise_refused_takes_the_failing_kind_only},
            {"raise_refused_reserved_bytes_are_zero", t_raise_refused_reserved_bytes_are_zero},
            {"token_result_expires_in_is_300_to_86400", t_token_result_expires_in_is_300_to_86400},
            {"token_result_refuses_other_answers_and_stray_bytes", t_token_result_refuses_other_answers_and_stray_bytes},
            {"parse_slice_phase_offset_and_rows_at_their_edges", t_parse_slice_phase_offset_and_rows_at_their_edges},
            {"parse_slice_reserved_bytes_are_zero", t_parse_slice_reserved_bytes_are_zero},
            {"config_set_counts_at_their_edges", t_config_set_counts_at_their_edges},
            {"config_set_is_exactly_72_bytes", t_config_set_is_exactly_72_bytes},
            {"a_short_or_long_fixed_part_is_refused", t_a_short_or_long_fixed_part_is_refused})
