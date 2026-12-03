#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"

enum { PAYLOAD_CAP = COUNTS_ANSWERED_BYTES + COUNTS_ANSWERED_TEXT_MAX + 16 };

static unsigned char payload[PAYLOAD_CAP];

static call_request call_low(void) {
    return (call_request){.ticket = {.conn = 1, .person = 2, .tool = 0, .caller = 1}, .starts = 3,
                          .address = {.system = 1, .slot = 1}, .args_bytes = 0};
}

static call_request call_high(void) {
    return (call_request){.ticket = {.conn = UINT64_MAX, .person = UINT32_MAX, .tool = CALL_TOOL_MAX,
                                     .caller = CALL_CALLER_LOGGED},
                          .starts = UINT64_MAX, .address = {.system = CALL_SYSTEM_MAX, .slot = CALL_SLOT_MAX},
                          .args_bytes = CALL_ARGS_MAX};
}

static evcat_validity judge(const ev_entry *entry, const void *fixed, uint32_t fixed_bytes, uint32_t length) {
    evcat_validity layout;
    memset(payload, 0, sizeof payload);
    memcpy(payload, fixed, fixed_bytes);
    layout = evcat_layout(entry, payload, length);
    if (layout != EVCAT_VALID) return layout;
    return evcat_values(entry, payload, length);
}

static evcat_validity judge_add(const counts_ask_add *record, uint32_t length) {
    return judge(&counts_ask_add_entry, record, sizeof *record, length);
}

static evcat_validity judge_show(const counts_ask_show *record, uint32_t length) {
    return judge(&counts_ask_show_entry, record, sizeof *record, length);
}

static evcat_validity judge_answered(const counts_answered *record, uint32_t length) {
    return judge(&counts_answered_entry, record, sizeof *record, length);
}

static void t_ask_add_full_and_lowest_are_valid(ctest_t *test) {
    counts_ask_add high = {.call = call_high(), .counter = COUNTS_COUNTERS, .amount = COUNTS_AMOUNT_LIMIT};
    counts_ask_add low = {.call = call_low(), .counter = 1, .amount = -COUNTS_AMOUNT_LIMIT};
    CHECK_EQ_I64(test, judge_add(&high, sizeof high), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_add(&low, sizeof low), EVCAT_VALID);
}

static void t_ask_add_empty_and_one_byte_off_have_the_wrong_length(ctest_t *test) {
    counts_ask_add record = {.call = call_low(), .counter = 1};
    CHECK_EQ_I64(test, judge_add(&record, 0), EVCAT_SHORT);
    CHECK_EQ_I64(test, judge_add(&record, sizeof record - 1), EVCAT_SHORT);
    CHECK_EQ_I64(test, judge_add(&record, sizeof record + 1), EVCAT_LONG);
}

static void t_ask_add_one_past_each_range_is_out_of_range(ctest_t *test) {
    counts_ask_add record = {.call = call_low(), .counter = 1};
    record.counter = 0;
    CHECK_EQ_I64(test, judge_add(&record, sizeof record), EVCAT_OUT_OF_RANGE);
    record.counter = COUNTS_COUNTERS + 1;
    CHECK_EQ_I64(test, judge_add(&record, sizeof record), EVCAT_OUT_OF_RANGE);
    record.counter = 1;
    record.amount = COUNTS_AMOUNT_LIMIT + 1;
    CHECK_EQ_I64(test, judge_add(&record, sizeof record), EVCAT_OUT_OF_RANGE);
    record.amount = -COUNTS_AMOUNT_LIMIT - 1;
    CHECK_EQ_I64(test, judge_add(&record, sizeof record), EVCAT_OUT_OF_RANGE);
}

static void t_the_call_prefix_ranges_are_checked_in_all_three_own_entries(ctest_t *test) {
    counts_ask_add add = {.call = call_low(), .counter = 1};
    counts_ask_show show = {.call = call_low(), .counter = 1};
    counts_answered answered = {.call = call_low(), .outcome = COUNTS_OUTCOME_BROKEN};
    add.call.ticket.tool = CALL_TOOL_MAX + 1;
    show.call.ticket.caller = 0;
    answered.call.address.slot = CALL_SLOT_MAX + 1;
    CHECK_EQ_I64(test, judge_add(&add, sizeof add), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_show(&show, sizeof show), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_answered(&answered, sizeof answered), EVCAT_OUT_OF_RANGE);
    add.call = call_low();
    add.call.ticket.caller = CALL_CALLER_LOGGED + 1;
    show.call = call_low();
    show.call.address.system = 0;
    answered.call = call_low();
    answered.call.args_bytes = CALL_ARGS_MAX + 1;
    CHECK_EQ_I64(test, judge_add(&add, sizeof add), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_show(&show, sizeof show), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_answered(&answered, sizeof answered), EVCAT_OUT_OF_RANGE);
}

static void t_the_call_reserved_byte_must_be_zero_in_all_three_own_entries(ctest_t *test) {
    counts_ask_add add = {.call = call_low(), .counter = 1};
    counts_ask_show show = {.call = call_low(), .counter = 1};
    counts_answered answered = {.call = call_low(), .outcome = COUNTS_OUTCOME_BROKEN};
    add.call.ticket.reserved = 1;
    show.call.ticket.reserved = 1;
    answered.call.ticket.reserved = 1;
    CHECK_EQ_I64(test, judge_add(&add, sizeof add), EVCAT_NOT_ZERO);
    CHECK_EQ_I64(test, judge_show(&show, sizeof show), EVCAT_NOT_ZERO);
    CHECK_EQ_I64(test, judge_answered(&answered, sizeof answered), EVCAT_NOT_ZERO);
}

static void t_ask_show_full_empty_and_one_off(ctest_t *test) {
    counts_ask_show high = {.call = call_high(), .counter = COUNTS_COUNTERS};
    counts_ask_show record = {.call = call_low(), .counter = 1};
    CHECK_EQ_I64(test, judge_show(&high, sizeof high), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_show(&record, 0), EVCAT_SHORT);
    CHECK_EQ_I64(test, judge_show(&record, sizeof record - 1), EVCAT_SHORT);
    CHECK_EQ_I64(test, judge_show(&record, sizeof record + 1), EVCAT_LONG);
    record.counter = 0;
    CHECK_EQ_I64(test, judge_show(&record, sizeof record), EVCAT_OUT_OF_RANGE);
    record.counter = COUNTS_COUNTERS + 1;
    CHECK_EQ_I64(test, judge_show(&record, sizeof record), EVCAT_OUT_OF_RANGE);
    record.counter = 1;
    record.reserved = 1;
    CHECK_EQ_I64(test, judge_show(&record, sizeof record), EVCAT_NOT_ZERO);
}

static void t_answered_full_and_lowest_are_valid(ctest_t *test) {
    counts_answered high = {.call = call_high(), .total = COUNTS_TOTAL_LIMIT, .counter = COUNTS_COUNTERS,
                            .amount = COUNTS_AMOUNT_LIMIT, .text_bytes = COUNTS_ANSWERED_TEXT_MAX,
                            .outcome = COUNTS_OUTCOME_BROKEN};
    counts_answered low = {.call = call_low(), .total = -COUNTS_TOTAL_LIMIT, .counter = 0,
                           .amount = -COUNTS_AMOUNT_LIMIT, .outcome = COUNTS_OUTCOME_ADDED};
    CHECK_EQ_I64(test, judge_answered(&high, sizeof high + COUNTS_ANSWERED_TEXT_MAX), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_answered(&low, sizeof low), EVCAT_VALID);
}

static void t_answered_empty_and_one_byte_off_have_the_wrong_length(ctest_t *test) {
    counts_answered record = {.call = call_low(), .outcome = COUNTS_OUTCOME_SHOWN};
    CHECK_EQ_I64(test, judge_answered(&record, 0), EVCAT_SHORT);
    CHECK_EQ_I64(test, judge_answered(&record, sizeof record - 1), EVCAT_SHORT);
    CHECK_EQ_I64(test, judge_answered(&record, sizeof record + 1), EVCAT_TAIL_MISMATCH);
    record.text_bytes = 5;
    CHECK_EQ_I64(test, judge_answered(&record, sizeof record + 4), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, judge_answered(&record, sizeof record + 6), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, judge_answered(&record, sizeof record + 5), EVCAT_VALID);
}

static void t_answered_text_is_at_most_4096_bytes(ctest_t *test) {
    counts_answered record = {.call = call_low(), .outcome = COUNTS_OUTCOME_BAD_ARGUMENTS};
    record.text_bytes = COUNTS_ANSWERED_TEXT_MAX + 1;
    CHECK(test, judge_answered(&record, sizeof record + COUNTS_ANSWERED_TEXT_MAX + 1) != EVCAT_VALID);
    record.text_bytes = UINT16_MAX;
    CHECK(test, judge_answered(&record, sizeof record + COUNTS_ANSWERED_TEXT_MAX) != EVCAT_VALID);
}

static void t_answered_one_past_each_range_is_out_of_range(ctest_t *test) {
    counts_answered record = {.call = call_low(), .outcome = COUNTS_OUTCOME_ADDED};
    record.total = COUNTS_TOTAL_LIMIT + 1;
    CHECK_EQ_I64(test, judge_answered(&record, sizeof record), EVCAT_OUT_OF_RANGE);
    record.total = -COUNTS_TOTAL_LIMIT - 1;
    CHECK_EQ_I64(test, judge_answered(&record, sizeof record), EVCAT_OUT_OF_RANGE);
    record.total = 0;
    record.counter = COUNTS_COUNTERS + 1;
    CHECK_EQ_I64(test, judge_answered(&record, sizeof record), EVCAT_OUT_OF_RANGE);
    record.counter = 0;
    record.amount = COUNTS_AMOUNT_LIMIT + 1;
    CHECK_EQ_I64(test, judge_answered(&record, sizeof record), EVCAT_OUT_OF_RANGE);
    record.amount = -COUNTS_AMOUNT_LIMIT - 1;
    CHECK_EQ_I64(test, judge_answered(&record, sizeof record), EVCAT_OUT_OF_RANGE);
}

static void t_answered_outcome_is_one_to_five(ctest_t *test) {
    counts_answered record = {.call = call_low(), .outcome = 0};
    CHECK_EQ_I64(test, judge_answered(&record, sizeof record), EVCAT_OUT_OF_RANGE);
    record.outcome = COUNTS_OUTCOME_BROKEN + 1;
    CHECK_EQ_I64(test, judge_answered(&record, sizeof record), EVCAT_OUT_OF_RANGE);
    record.outcome = UINT8_MAX;
    CHECK_EQ_I64(test, judge_answered(&record, sizeof record), EVCAT_OUT_OF_RANGE);
}

static void t_answered_reserved_bytes_must_be_zero(ctest_t *test) {
    counts_answered record = {.call = call_low(), .outcome = COUNTS_OUTCOME_ADDED};
    for (uint32_t index = 0; index < sizeof record.reserved; index++) {
        record.reserved[index] = 1;
        CHECK_EQ_I64(test, judge_answered(&record, sizeof record), EVCAT_NOT_ZERO);
        record.reserved[index] = 0;
    }
}

CTEST_SUITE("counts_ask_payload",
            {"ask_add_full_and_lowest_are_valid", t_ask_add_full_and_lowest_are_valid},
            {"ask_add_empty_and_one_byte_off_have_the_wrong_length",
             t_ask_add_empty_and_one_byte_off_have_the_wrong_length},
            {"ask_add_one_past_each_range_is_out_of_range", t_ask_add_one_past_each_range_is_out_of_range},
            {"the_call_prefix_ranges_are_checked_in_all_three_own_entries",
             t_the_call_prefix_ranges_are_checked_in_all_three_own_entries},
            {"the_call_reserved_byte_must_be_zero_in_all_three_own_entries",
             t_the_call_reserved_byte_must_be_zero_in_all_three_own_entries},
            {"ask_show_full_empty_and_one_off", t_ask_show_full_empty_and_one_off},
            {"answered_full_and_lowest_are_valid", t_answered_full_and_lowest_are_valid},
            {"answered_empty_and_one_byte_off_have_the_wrong_length",
             t_answered_empty_and_one_byte_off_have_the_wrong_length},
            {"answered_text_is_at_most_4096_bytes", t_answered_text_is_at_most_4096_bytes},
            {"answered_one_past_each_range_is_out_of_range", t_answered_one_past_each_range_is_out_of_range},
            {"answered_outcome_is_one_to_five", t_answered_outcome_is_one_to_five},
            {"answered_reserved_bytes_must_be_zero", t_answered_reserved_bytes_must_be_zero})
