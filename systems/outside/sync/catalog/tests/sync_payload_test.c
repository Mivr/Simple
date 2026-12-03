#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/outside/sync/catalog/sync_catalog.h"

static unsigned char payload[512];

static call_request good_call(void) {
    call_request call = {0};
    call.ticket.caller = CALL_CALLER_PERSON;
    call.address.system = 3;
    call.address.slot = 4;
    return call;
}

static evcat_validity judge(const ev_entry *entry, const void *fixed, uint32_t fixed_bytes, uint32_t length) {
    evcat_validity layout;
    memset(payload, 0, sizeof payload);
    memcpy(payload, fixed, fixed_bytes);
    layout = evcat_layout(entry, payload, length);
    if (layout != EVCAT_VALID) return layout;
    return evcat_values(entry, payload, length);
}

static evcat_validity judge_wanted(uint8_t adapter) {
    sync_run_wanted wanted = {.adapter = adapter};
    return judge(&sync_run_wanted_entry, &wanted, sizeof wanted, sizeof wanted);
}

static evcat_validity judge_answered(uint8_t outcome, uint8_t systems, uint16_t text) {
    sync_answered answered = {.call = good_call(), .text_bytes = text, .outcome = outcome, .systems = systems};
    return judge(&sync_answered_entry, &answered, sizeof answered, sizeof answered + text);
}

static void t_run_wanted_adapter_is_one_to_three(ctest_t *test) {
    CHECK_EQ_I64(test, judge_wanted(0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_wanted(1), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_wanted(3), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_wanted(4), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_wanted(UINT8_MAX), EVCAT_OUT_OF_RANGE);
}

static void t_run_wanted_reserved_bytes_must_be_zero(ctest_t *test) {
    sync_run_wanted wanted = {.adapter = 1};
    for (size_t index = 0; index < sizeof wanted.reserved; index++) {
        wanted.reserved[index] = 1;
        CHECK_EQ_I64(test, judge(&sync_run_wanted_entry, &wanted, sizeof wanted, sizeof wanted), EVCAT_NOT_ZERO);
        wanted.reserved[index] = 0;
    }
    CHECK_EQ_I64(test, judge(&sync_run_wanted_entry, &wanted, sizeof wanted, sizeof wanted), EVCAT_VALID);
}

static void t_run_wanted_has_no_tail_and_a_fixed_size(ctest_t *test) {
    sync_run_wanted wanted = {.adapter = 2};
    CHECK_EQ_I64(test, judge(&sync_run_wanted_entry, &wanted, sizeof wanted, sizeof wanted + 1), EVCAT_LONG);
    CHECK_EQ_I64(test, judge(&sync_run_wanted_entry, &wanted, sizeof wanted, sizeof wanted - 1), EVCAT_SHORT);
    CHECK_EQ_I64(test, judge(&sync_run_wanted_entry, &wanted, sizeof wanted, 0), EVCAT_SHORT);
}

static void t_answered_outcome_is_one_to_three(ctest_t *test) {
    CHECK_EQ_I64(test, judge_answered(0, 0, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_answered(1, 0, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_answered(3, 0, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_answered(4, 0, 0), EVCAT_OUT_OF_RANGE);
}

static void t_answered_systems_are_a_mask_of_four_bits(ctest_t *test) {
    CHECK_EQ_I64(test, judge_answered(2, 0, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_answered(2, 15, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_answered(2, 16, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_answered(2, UINT8_MAX, 0), EVCAT_OUT_OF_RANGE);
}

static void t_answered_text_is_at_most_256_bytes(ctest_t *test) {
    CHECK_EQ_I64(test, judge_answered(3, 0, 256), EVCAT_VALID);
    CHECK(test, judge_answered(3, 0, 257) != EVCAT_VALID);
    CHECK_EQ_I64(test, judge_answered(3, 0, 1), EVCAT_VALID);
}

static void t_answered_text_must_fill_the_tail(ctest_t *test) {
    sync_answered answered = {.call = good_call(), .text_bytes = 4, .outcome = 3};
    CHECK_EQ_I64(test, judge(&sync_answered_entry, &answered, sizeof answered, sizeof answered + 3), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, judge(&sync_answered_entry, &answered, sizeof answered, sizeof answered + 5), EVCAT_TAIL_MISMATCH);
}

static void t_the_call_prefix_is_range_checked(ctest_t *test) {
    sync_answered answered = {.call = good_call(), .outcome = 1};
    answered.call.ticket.tool = 160;
    CHECK_EQ_I64(test, judge(&sync_answered_entry, &answered, sizeof answered, sizeof answered), EVCAT_OUT_OF_RANGE);
    answered.call = good_call();
    answered.call.ticket.caller = 4;
    CHECK_EQ_I64(test, judge(&sync_answered_entry, &answered, sizeof answered, sizeof answered), EVCAT_OUT_OF_RANGE);
    answered.call = good_call();
    answered.call.address.slot = 0;
    CHECK_EQ_I64(test, judge(&sync_answered_entry, &answered, sizeof answered, sizeof answered), EVCAT_OUT_OF_RANGE);
    answered.call = good_call();
    answered.call.address.system = 17;
    CHECK_EQ_I64(test, judge(&sync_answered_entry, &answered, sizeof answered, sizeof answered), EVCAT_OUT_OF_RANGE);
}

static void t_answered_reserved_word_must_be_zero(ctest_t *test) {
    sync_answered answered = {.call = good_call(), .outcome = 1};
    CHECK_EQ_I64(test, judge(&sync_answered_entry, &answered, sizeof answered, sizeof answered), EVCAT_VALID);
    answered.reserved = 1;
    CHECK_EQ_I64(test, judge(&sync_answered_entry, &answered, sizeof answered, sizeof answered), EVCAT_NOT_ZERO);
}

CTEST_SUITE("sync_payload",
            {"run_wanted_adapter_is_one_to_three", t_run_wanted_adapter_is_one_to_three},
            {"run_wanted_reserved_bytes_must_be_zero", t_run_wanted_reserved_bytes_must_be_zero},
            {"run_wanted_has_no_tail_and_a_fixed_size", t_run_wanted_has_no_tail_and_a_fixed_size},
            {"answered_outcome_is_one_to_three", t_answered_outcome_is_one_to_three},
            {"answered_systems_are_a_mask_of_four_bits", t_answered_systems_are_a_mask_of_four_bits},
            {"answered_text_is_at_most_256_bytes", t_answered_text_is_at_most_256_bytes},
            {"answered_text_must_fill_the_tail", t_answered_text_must_fill_the_tail},
            {"the_call_prefix_is_range_checked", t_the_call_prefix_is_range_checked},
            {"answered_reserved_word_must_be_zero", t_answered_reserved_word_must_be_zero})
