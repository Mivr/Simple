#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/outside/icash/catalog/icash_catalog.h"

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
    icash_started started = {.call = UINT32_MAX, .operation = operation};
    return judge(&icash_started_entry, &started, sizeof started, sizeof started);
}

static evcat_validity judge_ended(uint8_t note, uint8_t outcome) {
    icash_ended ended = {.call = 1, .operation = ICASH_OP_ITEMS, .note = note, .outcome = outcome};
    return judge(&icash_ended_entry, &ended, sizeof ended, sizeof ended);
}

static evcat_validity judge_ended_numbers(uint16_t status, uint16_t retry) {
    icash_ended ended = {.call = 1, .operation = ICASH_OP_ITEMS, .http_status = status, .retry_after_s = retry};
    return judge(&icash_ended_entry, &ended, sizeof ended, sizeof ended);
}

static evcat_validity judge_parse_next(uint8_t phase, uint32_t offset, uint32_t rows) {
    icash_parse_next next = {.go_seq = UINT64_MAX, .operation = ICASH_OP_COMPLETED, .phase = phase, .offset = offset, .rows = rows};
    return judge(&icash_parse_next_entry, &next, sizeof next, sizeof next);
}

static evcat_validity judge_unsure(uint16_t operation) {
    icash_unsure unsure = {.change = UINT32_MAX, .operation = operation};
    return judge(&icash_unsure_entry, &unsure, sizeof unsure, sizeof unsure);
}

static void t_started_op_is_one_to_ten(ctest_t *test) {
    CHECK_EQ_I64(test, judge_started(0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_started(1), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_started(10), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_started(11), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_started(UINT16_MAX), EVCAT_OUT_OF_RANGE);
}

static void t_started_arg_takes_any_bytes(ctest_t *test) {
    icash_started started = {.call = 7, .operation = ICASH_OP_ADD};
    memset(started.arg, 0xff, sizeof started.arg);
    CHECK_EQ_I64(test, judge(&icash_started_entry, &started, sizeof started, sizeof started), EVCAT_VALID);
    started.reserved = 1;
    CHECK_EQ_I64(test, judge(&icash_started_entry, &started, sizeof started, sizeof started), EVCAT_NOT_ZERO);
}

static void t_ended_note_and_outcome_ranges(ctest_t *test) {
    CHECK_EQ_I64(test, judge_ended(0, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_ended(3, 10), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_ended(4, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_ended(0, 11), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_ended(UINT8_MAX, UINT8_MAX), EVCAT_OUT_OF_RANGE);
}

static void t_ended_status_and_retry_after_ranges(ctest_t *test) {
    CHECK_EQ_I64(test, judge_ended_numbers(0, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_ended_numbers(599, 3600), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_ended_numbers(600, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_ended_numbers(0, 3601), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_ended_numbers(UINT16_MAX, UINT16_MAX), EVCAT_OUT_OF_RANGE);
}

static void t_ended_commands_take_any_value(ctest_t *test) {
    icash_ended ended = {.call = UINT32_MAX, .operation = ICASH_OP_RECEIPT, .commands = UINT32_MAX};
    memset(ended.done, 0xff, sizeof ended.done);
    CHECK_EQ_I64(test, judge(&icash_ended_entry, &ended, sizeof ended, sizeof ended), EVCAT_VALID);
}

static void t_parse_next_phase_offset_and_rows_at_their_edges(ctest_t *test) {
    CHECK_EQ_I64(test, judge_parse_next(0, 0, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_parse_next(7, 1048576, 1048576), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_parse_next(8, 0, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_parse_next(0, 1048577, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_parse_next(0, 0, 1048577), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_parse_next(0, UINT32_MAX, UINT32_MAX), EVCAT_OUT_OF_RANGE);
}

static void t_parse_next_op_and_reserved_byte(ctest_t *test) {
    icash_parse_next next = {.operation = ICASH_OP_ITEMS};
    CHECK_EQ_I64(test, judge(&icash_parse_next_entry, &next, sizeof next, sizeof next), EVCAT_VALID);
    next.operation = 0;
    CHECK_EQ_I64(test, judge(&icash_parse_next_entry, &next, sizeof next, sizeof next), EVCAT_OUT_OF_RANGE);
    next.operation = ICASH_OP_ITEMS;
    next.reserved = 1;
    CHECK_EQ_I64(test, judge(&icash_parse_next_entry, &next, sizeof next, sizeof next), EVCAT_NOT_ZERO);
}

static void t_pull_again_op_and_reserved_bytes(ctest_t *test) {
    icash_pull_again again = {.operation = ICASH_OP_GROUPS};
    CHECK_EQ_I64(test, judge(&icash_pull_again_entry, &again, sizeof again, sizeof again), EVCAT_VALID);
    again.operation = 11;
    CHECK_EQ_I64(test, judge(&icash_pull_again_entry, &again, sizeof again, sizeof again), EVCAT_OUT_OF_RANGE);
    again.operation = ICASH_OP_ITEMS;
    again.reserved[ICASH_PULL_AGAIN_RESERVED_BYTES - 1] = 1;
    CHECK_EQ_I64(test, judge(&icash_pull_again_entry, &again, sizeof again, sizeof again), EVCAT_NOT_ZERO);
}

static void t_unsure_op_is_a_change_operation(ctest_t *test) {
    CHECK_EQ_I64(test, judge_unsure(5), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_unsure(6), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_unsure(ICASH_OP_GROUPS), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_unsure(10), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_unsure(11), EVCAT_OUT_OF_RANGE);
}

static evcat_validity judge_listed(uint8_t listing, uint8_t count, uint8_t flags) {
    icash_listed listed = {.listing = listing, .count = count, .flags = flags, .prev_id = UINT32_MAX};
    memset(listed.ids, 0xff, sizeof listed.ids);
    return judge(&icash_listed_entry, &listed, sizeof listed, sizeof listed);
}

static evcat_validity judge_queued(uint8_t listing, uint8_t count, uint8_t overflow) {
    icash_queued queued = {.listing = listing, .count = count, .overflow = overflow};
    memset(queued.ids, 0xff, sizeof queued.ids);
    return judge(&icash_queued_entry, &queued, sizeof queued, sizeof queued);
}

static void t_listed_listing_count_and_flags_at_their_edges(ctest_t *test) {
    CHECK_EQ_I64(test, judge_listed(1, 0, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_listed(2, 16, 3), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_listed(0, 0, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_listed(3, 0, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_listed(1, 17, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_listed(1, 0, 4), EVCAT_OUT_OF_RANGE);
}

static void t_queued_listing_count_and_overflow_at_their_edges(ctest_t *test) {
    CHECK_EQ_I64(test, judge_queued(1, 0, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_queued(2, 16, 1), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_queued(0, 0, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_queued(3, 0, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_queued(1, 17, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_queued(1, 0, 2), EVCAT_OUT_OF_RANGE);
}

static void t_listed_and_queued_reserved_bytes_are_zero(ctest_t *test) {
    icash_listed listed = {.listing = 1, .reserved = 1};
    icash_queued queued = {.listing = 1, .reserved_tail = 1};
    CHECK_EQ_I64(test, judge(&icash_listed_entry, &listed, sizeof listed, sizeof listed), EVCAT_NOT_ZERO);
    CHECK_EQ_I64(test, judge(&icash_queued_entry, &queued, sizeof queued, sizeof queued), EVCAT_NOT_ZERO);
    queued.reserved_tail = 0;
    queued.reserved = 1;
    CHECK_EQ_I64(test, judge(&icash_queued_entry, &queued, sizeof queued, sizeof queued), EVCAT_NOT_ZERO);
}

static void t_refusal_text_takes_any_call_and_bytes(ctest_t *test) {
    icash_refusal_text text = {.call = UINT32_MAX};
    memset(text.reason, 0xff, sizeof text.reason);
    CHECK_EQ_I64(test, judge(&icash_refusal_text_entry, &text, sizeof text, sizeof text), EVCAT_VALID);
    CHECK_EQ_I64(test, judge(&icash_refusal_text_entry, &text, sizeof text, sizeof text - 1), EVCAT_SHORT);
    CHECK_EQ_I64(test, judge(&icash_refusal_text_entry, &text, sizeof text, sizeof text + 1), EVCAT_LONG);
}

static evcat_validity judge_parse_slice(uint8_t phase, uint32_t offset, uint32_t rows) {
    icash_parse_slice slice = {.go_seq = UINT64_MAX, .phase = phase, .offset = offset, .rows = rows};
    memset(slice.hash, 0xff, sizeof slice.hash);
    return judge(&icash_parse_slice_entry, &slice, sizeof slice, sizeof slice);
}

static void t_parse_slice_phase_offset_and_rows_at_their_edges(ctest_t *test) {
    CHECK_EQ_I64(test, judge_parse_slice(0, 0, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_parse_slice(7, 1048576, 1048576), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_parse_slice(8, 0, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_parse_slice(0, 1048577, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_parse_slice(0, 0, 1048577), EVCAT_OUT_OF_RANGE);
}

static void t_parse_slice_reserved_bytes_are_zero(ctest_t *test) {
    icash_parse_slice slice = {.go_seq = 1};
    for (size_t index = 0; index < ICASH_PARSE_SLICE_RESERVED_BYTES; index++) {
        memset(slice.reserved, 0, sizeof slice.reserved);
        slice.reserved[index] = 1;
        CHECK_EQ_I64(test, judge(&icash_parse_slice_entry, &slice, sizeof slice, sizeof slice), EVCAT_NOT_ZERO);
    }
    CHECK_EQ_I64(test, judge(&icash_parse_slice_entry, &slice, sizeof slice, sizeof slice - 1), EVCAT_SHORT);
}

static void t_a_short_or_long_fixed_part_is_refused(ctest_t *test) {
    icash_unsure unsure = {.change = 1, .operation = ICASH_OP_ADD};
    CHECK_EQ_I64(test, judge(&icash_unsure_entry, &unsure, sizeof unsure, sizeof unsure - 1), EVCAT_SHORT);
    CHECK_EQ_I64(test, judge(&icash_unsure_entry, &unsure, sizeof unsure, sizeof unsure + 1), EVCAT_LONG);
    CHECK_EQ_I64(test, judge(&icash_started_entry, &unsure, sizeof unsure, sizeof unsure), EVCAT_SHORT);
    CHECK_EQ_I64(test, judge(&icash_ended_entry, &unsure, sizeof unsure, ICASH_ENDED_BYTES + 1), EVCAT_LONG);
}

static evcat_validity judge_tills(uint8_t ids, uint8_t tips, uint8_t tip_bytes, uint8_t reserved) {
    icash_tills_set tills = {.door_count = ids, .bar_count = ids, .cash_count = ids, .card_count = ids,
                             .tip_count = tips};
    memset(tills.door, 0xff, sizeof tills.door);
    memset(tills.tip, 0x7f, sizeof tills.tip);
    memset(tills.tip_bytes, tip_bytes, sizeof tills.tip_bytes);
    tills.reserved[6] = reserved;
    return judge(&icash_tills_set_entry, &tills, sizeof tills, sizeof tills);
}

static void t_tills_set_counts_and_lengths_at_their_edges(ctest_t *test) {
    CHECK_EQ_I64(test, judge_tills(0, 0, 0, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_tills(8, 4, 20, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_tills(9, 0, 0, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_tills(0, 5, 0, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_tills(0, 0, 21, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_tills(0, 0, 0, 1), EVCAT_NOT_ZERO);
}

static void t_tills_set_is_exactly_224_bytes(ctest_t *test) {
    icash_tills_set tills = {.tip_count = 1};
    CHECK_EQ_I64(test, judge(&icash_tills_set_entry, &tills, sizeof tills, 223), EVCAT_SHORT);
    CHECK(test, judge(&icash_tills_set_entry, &tills, sizeof tills, 225) != EVCAT_VALID);
}

CTEST_SUITE("icash_payload",
            {"tills_set_counts_and_lengths_at_their_edges", t_tills_set_counts_and_lengths_at_their_edges},
            {"tills_set_is_exactly_224_bytes", t_tills_set_is_exactly_224_bytes},
            {"started_op_is_one_to_ten", t_started_op_is_one_to_ten},
            {"started_arg_takes_any_bytes", t_started_arg_takes_any_bytes},
            {"ended_note_and_outcome_ranges", t_ended_note_and_outcome_ranges},
            {"ended_status_and_retry_after_ranges", t_ended_status_and_retry_after_ranges},
            {"ended_commands_take_any_value", t_ended_commands_take_any_value},
            {"parse_next_phase_offset_and_rows_at_their_edges", t_parse_next_phase_offset_and_rows_at_their_edges},
            {"parse_next_op_and_reserved_byte", t_parse_next_op_and_reserved_byte},
            {"pull_again_op_and_reserved_bytes", t_pull_again_op_and_reserved_bytes},
            {"unsure_op_is_a_change_operation", t_unsure_op_is_a_change_operation},
            {"listed_listing_count_and_flags_at_their_edges", t_listed_listing_count_and_flags_at_their_edges},
            {"queued_listing_count_and_overflow_at_their_edges", t_queued_listing_count_and_overflow_at_their_edges},
            {"listed_and_queued_reserved_bytes_are_zero", t_listed_and_queued_reserved_bytes_are_zero},
            {"refusal_text_takes_any_call_and_bytes", t_refusal_text_takes_any_call_and_bytes},
            {"parse_slice_phase_offset_and_rows_at_their_edges", t_parse_slice_phase_offset_and_rows_at_their_edges},
            {"parse_slice_reserved_bytes_are_zero", t_parse_slice_reserved_bytes_are_zero},
            {"a_short_or_long_fixed_part_is_refused", t_a_short_or_long_fixed_part_is_refused})
