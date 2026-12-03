#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/front/notify/catalog/notify_catalog.h"

static unsigned char payload[5000];

static call_request good_call(void) {
    call_request call = {0};
    call.ticket.caller = CALL_CALLER_PERSON;
    call.address.system = 4;
    call.address.slot = 1;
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

static evcat_validity judge_mark(uint32_t notification, uint16_t note) {
    notify_mark_done mark = {.call = good_call(), .notification = notification, .note_bytes = note};
    return judge(&notify_mark_done_entry, &mark, sizeof mark, sizeof mark + note);
}

static evcat_validity judge_answered(uint8_t outcome, uint8_t reason, uint8_t show, uint16_t text) {
    notify_answered answered = {.call = good_call(), .text_bytes = text, .outcome = outcome, .reason = reason, .show = show};
    return judge(&notify_answered_entry, &answered, sizeof answered, sizeof answered + text);
}

static void t_mark_done_id_is_one_to_the_capacity(ctest_t *test) {
    CHECK_EQ_I64(test, judge_mark(0, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_mark(1, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_mark(2048, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_mark(2049, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_mark(UINT32_MAX, 0), EVCAT_OUT_OF_RANGE);
}

static void t_mark_done_note_is_at_most_160_bytes(ctest_t *test) {
    CHECK_EQ_I64(test, judge_mark(1, 160), EVCAT_VALID);
    CHECK(test, judge_mark(1, 161) != EVCAT_VALID);
    CHECK_EQ_I64(test, judge_mark(1, 1), EVCAT_VALID);
}

static void t_mark_done_tail_must_match_the_note_length(ctest_t *test) {
    notify_mark_done mark = {.call = good_call(), .notification = 1, .note_bytes = 4};
    CHECK_EQ_I64(test, judge(&notify_mark_done_entry, &mark, sizeof mark, sizeof mark + 3), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, judge(&notify_mark_done_entry, &mark, sizeof mark, sizeof mark + 5), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, judge(&notify_mark_done_entry, &mark, sizeof mark, sizeof mark - 1), EVCAT_SHORT);
}

static void t_the_call_prefix_is_range_checked_in_every_request(ctest_t *test) {
    notify_mark_done mark = {.call = good_call(), .notification = 1};
    mark.call.ticket.tool = 160;
    CHECK_EQ_I64(test, judge(&notify_mark_done_entry, &mark, sizeof mark, sizeof mark), EVCAT_OUT_OF_RANGE);
    mark.call = good_call();
    mark.call.ticket.caller = 0;
    CHECK_EQ_I64(test, judge(&notify_mark_done_entry, &mark, sizeof mark, sizeof mark), EVCAT_OUT_OF_RANGE);
    mark.call = good_call();
    mark.call.address.slot = 6;
    CHECK_EQ_I64(test, judge(&notify_mark_done_entry, &mark, sizeof mark, sizeof mark), EVCAT_OUT_OF_RANGE);
    mark.call = good_call();
    mark.call.address.system = 17;
    CHECK_EQ_I64(test, judge(&notify_mark_done_entry, &mark, sizeof mark, sizeof mark), EVCAT_OUT_OF_RANGE);
}

static void t_answered_outcome_and_reason_ranges(ctest_t *test) {
    CHECK_EQ_I64(test, judge_answered(0, 0, 0, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_answered(1, 0, 1, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_answered(5, 9, 0, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_answered(6, 0, 0, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_answered(4, 10, 0, 0), EVCAT_OUT_OF_RANGE);
}

static void t_answered_show_is_none_open_done_or_all(ctest_t *test) {
    CHECK_EQ_I64(test, judge_answered(1, 0, 0, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_answered(1, 0, 3, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_answered(1, 0, 4, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_answered(1, 0, UINT8_MAX, 0), EVCAT_OUT_OF_RANGE);
}

static void t_answered_text_is_at_most_4096_bytes(ctest_t *test) {
    CHECK_EQ_I64(test, judge_answered(5, 0, 0, 4096), EVCAT_VALID);
    CHECK(test, judge_answered(5, 0, 0, 4097) != EVCAT_VALID);
    CHECK_EQ_I64(test, judge_answered(5, 0, 0, 1), EVCAT_VALID);
}

static void t_answered_filter_and_page_ranges(ctest_t *test) {
    notify_answered answered = {.call = good_call(), .outcome = 1, .notification = 2048, .from_day = INT32_MAX, .to_day = INT32_MAX, .offset = 2048};
    CHECK_EQ_I64(test, judge(&notify_answered_entry, &answered, sizeof answered, sizeof answered), EVCAT_VALID);
    answered.offset = 2049;
    CHECK_EQ_I64(test, judge(&notify_answered_entry, &answered, sizeof answered, sizeof answered), EVCAT_OUT_OF_RANGE);
    answered.offset = 0;
    answered.from_day = -1;
    CHECK_EQ_I64(test, judge(&notify_answered_entry, &answered, sizeof answered, sizeof answered), EVCAT_OUT_OF_RANGE);
    answered.from_day = 0;
    answered.to_day = -1;
    CHECK_EQ_I64(test, judge(&notify_answered_entry, &answered, sizeof answered, sizeof answered), EVCAT_OUT_OF_RANGE);
    answered.to_day = 0;
    answered.notification = 2049;
    CHECK_EQ_I64(test, judge(&notify_answered_entry, &answered, sizeof answered, sizeof answered), EVCAT_OUT_OF_RANGE);
}

static void t_answered_note_given_is_zero_or_one(ctest_t *test) {
    notify_answered answered = {.call = good_call(), .outcome = 3, .note_given = 1};
    CHECK_EQ_I64(test, judge(&notify_answered_entry, &answered, sizeof answered, sizeof answered), EVCAT_VALID);
    answered.note_given = 2;
    CHECK_EQ_I64(test, judge(&notify_answered_entry, &answered, sizeof answered, sizeof answered), EVCAT_OUT_OF_RANGE);
}

static void t_answered_reserved_bytes_must_be_zero(ctest_t *test) {
    notify_answered answered = {.call = good_call(), .outcome = 1};
    CHECK_EQ_I64(test, judge(&notify_answered_entry, &answered, sizeof answered, sizeof answered), EVCAT_VALID);
    answered.reserved = 1;
    CHECK_EQ_I64(test, judge(&notify_answered_entry, &answered, sizeof answered, sizeof answered), EVCAT_NOT_ZERO);
}

CTEST_SUITE("notify_call_payload",
            {"mark_done_id_is_one_to_the_capacity", t_mark_done_id_is_one_to_the_capacity},
            {"mark_done_note_is_at_most_160_bytes", t_mark_done_note_is_at_most_160_bytes},
            {"mark_done_tail_must_match_the_note_length", t_mark_done_tail_must_match_the_note_length},
            {"the_call_prefix_is_range_checked_in_every_request", t_the_call_prefix_is_range_checked_in_every_request},
            {"answered_outcome_and_reason_ranges", t_answered_outcome_and_reason_ranges},
            {"answered_show_is_none_open_done_or_all", t_answered_show_is_none_open_done_or_all},
            {"answered_text_is_at_most_4096_bytes", t_answered_text_is_at_most_4096_bytes},
            {"answered_filter_and_page_ranges", t_answered_filter_and_page_ranges},
            {"answered_note_given_is_zero_or_one", t_answered_note_given_is_zero_or_one},
            {"answered_reserved_bytes_must_be_zero", t_answered_reserved_bytes_must_be_zero})
