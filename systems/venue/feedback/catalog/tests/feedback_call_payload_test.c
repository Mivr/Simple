#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/venue/feedback/catalog/feedback_catalog.h"

static unsigned char payload[5000];

static call_request good_call(void) {
    call_request call = {0};
    call.ticket.caller = CALL_CALLER_PERSON;
    call.address.system = 1;
    call.address.slot = 5;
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

static evcat_validity judge_open(uint16_t title, uint16_t body, uint8_t kind) {
    feedback_open open = {.call = good_call(), .title_bytes = title, .body_bytes = body, .kind = kind};
    return judge(&feedback_open_entry, &open, sizeof open, sizeof open + title + body);
}

static evcat_validity judge_edit(uint32_t request, uint8_t edits, uint16_t title, uint16_t body) {
    feedback_edit edit = {.call = good_call(), .request = request, .title_bytes = title, .body_bytes = body, .edits = edits};
    return judge(&feedback_edit_entry, &edit, sizeof edit, sizeof edit + title + body);
}

static evcat_validity judge_set_status(uint32_t request, uint8_t status, uint16_t note) {
    feedback_set_status set = {.call = good_call(), .request = request, .note_bytes = note, .status = status};
    return judge(&feedback_set_status_entry, &set, sizeof set, sizeof set + note);
}

static evcat_validity judge_comment(uint32_t request, uint16_t text) {
    feedback_comment comment = {.call = good_call(), .request = request, .text_bytes = text};
    return judge(&feedback_comment_entry, &comment, sizeof comment, sizeof comment + text);
}

static evcat_validity judge_answered(uint8_t outcome, uint8_t reason, uint16_t text) {
    feedback_answered answered = {.call = good_call(), .text_bytes = text, .outcome = outcome, .reason = reason};
    return judge(&feedback_answered_entry, &answered, sizeof answered, sizeof answered + text);
}

static void t_a_4096_byte_body_fits(ctest_t *test) {
    CHECK_EQ_I64(test, judge_open(160, 4096, 1), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_edit(1, 3, 160, 4096), EVCAT_VALID);
    CHECK_EQ_U64(test, feedback_open_entry.tail_max_bytes, 160 + 4096);
    CHECK_EQ_U64(test, feedback_edit_entry.tail_max_bytes, 160 + 4096);
    CHECK_EQ_U64(test, feedback_opened_entry.tail_max_bytes, 160 + 4096);
    CHECK_EQ_U64(test, feedback_edited_entry.tail_max_bytes, 160 + 4096);
    CHECK(test, judge_open(160, 4097, 1) != EVCAT_VALID);
    CHECK(test, judge_open(161, 4096, 1) != EVCAT_VALID);
}

static void t_the_largest_open_fits_the_event_size_limit(ctest_t *test) {
    uint32_t most = EV_HEAD_BYTES + FEEDBACK_OPEN_BYTES + FEEDBACK_TITLE_BODY_MAX;
    CHECK(test, most <= EV_MAX_EVENT_BYTES);
    CHECK_EQ_U64(test, most, 32 + 40 + 4256);
    CHECK(test, FEEDBACK_EDIT_BYTES <= EV_MAX_FIXED_BYTES);
    CHECK(test, FEEDBACK_ANSWERED_BYTES <= EV_MAX_FIXED_BYTES);
}

static void t_open_kind_is_feature_or_bug(ctest_t *test) {
    CHECK_EQ_I64(test, judge_open(1, 0, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_open(1, 0, 1), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_open(1, 0, 2), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_open(1, 0, 3), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_open(0, 0, 1), EVCAT_VALID);
}

static void t_open_tail_must_equal_the_two_lengths(ctest_t *test) {
    feedback_open open = {.call = good_call(), .title_bytes = 3, .body_bytes = 4, .kind = 1};
    CHECK_EQ_I64(test, judge(&feedback_open_entry, &open, sizeof open, sizeof open + 6), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, judge(&feedback_open_entry, &open, sizeof open, sizeof open + 8), EVCAT_TAIL_MISMATCH);
    open.reserved[2] = 1;
    CHECK_EQ_I64(test, judge(&feedback_open_entry, &open, sizeof open, sizeof open + 7), EVCAT_NOT_ZERO);
}

static void t_edit_request_and_edits_ranges(ctest_t *test) {
    CHECK_EQ_I64(test, judge_edit(0, 1, 1, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_edit(UINT32_MAX, 1, 1, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_edit(1, 0, 0, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_edit(1, 2, 0, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_edit(1, 4, 0, 0), EVCAT_OUT_OF_RANGE);
}

static void t_set_status_request_and_status_ranges(ctest_t *test) {
    CHECK_EQ_I64(test, judge_set_status(0, 1, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_set_status(1, 0, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_set_status(1, 1, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_set_status(UINT32_MAX, 8, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_set_status(1, 9, 0), EVCAT_OUT_OF_RANGE);
}

static void t_set_status_note_is_at_most_48_bytes(ctest_t *test) {
    CHECK_EQ_I64(test, judge_set_status(1, 7, 48), EVCAT_VALID);
    CHECK(test, judge_set_status(1, 7, 49) != EVCAT_VALID);
    CHECK_EQ_I64(test, judge_set_status(1, 7, 1), EVCAT_VALID);
}

static void t_set_status_duplicate_of_takes_any_value(ctest_t *test) {
    feedback_set_status set = {.call = good_call(), .request = 1, .duplicate_of = UINT32_MAX, .status = 7};
    CHECK_EQ_I64(test, judge(&feedback_set_status_entry, &set, sizeof set, sizeof set), EVCAT_VALID);
    set.duplicate_of = 0;
    CHECK_EQ_I64(test, judge(&feedback_set_status_entry, &set, sizeof set, sizeof set), EVCAT_VALID);
}

static void t_comment_request_and_text_ranges(ctest_t *test) {
    CHECK_EQ_I64(test, judge_comment(0, 1), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_comment(1, 1024), EVCAT_VALID);
    CHECK(test, judge_comment(1, 1025) != EVCAT_VALID);
    CHECK_EQ_I64(test, judge_comment(UINT32_MAX, 0), EVCAT_VALID);
}

static void t_the_call_prefix_is_range_checked_in_every_request(ctest_t *test) {
    feedback_comment comment = {.call = good_call(), .request = 1};
    comment.call.ticket.tool = 160;
    CHECK_EQ_I64(test, judge(&feedback_comment_entry, &comment, sizeof comment, sizeof comment), EVCAT_OUT_OF_RANGE);
    comment.call = good_call();
    comment.call.ticket.caller = 0;
    CHECK_EQ_I64(test, judge(&feedback_comment_entry, &comment, sizeof comment, sizeof comment), EVCAT_OUT_OF_RANGE);
    comment.call = good_call();
    comment.call.address.slot = 6;
    CHECK_EQ_I64(test, judge(&feedback_comment_entry, &comment, sizeof comment, sizeof comment), EVCAT_OUT_OF_RANGE);
    comment.call = good_call();
    comment.call.address.system = 17;
    CHECK_EQ_I64(test, judge(&feedback_comment_entry, &comment, sizeof comment, sizeof comment), EVCAT_OUT_OF_RANGE);
}

static void t_answered_outcome_and_reason_ranges(ctest_t *test) {
    CHECK_EQ_I64(test, judge_answered(0, 0, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_answered(1, 0, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_answered(4, 16, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_answered(5, 0, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_answered(3, 17, 0), EVCAT_OUT_OF_RANGE);
}

static void t_answered_text_is_at_most_4096_bytes(ctest_t *test) {
    CHECK_EQ_I64(test, judge_answered(4, 0, 4096), EVCAT_VALID);
    CHECK(test, judge_answered(4, 0, 4097) != EVCAT_VALID);
    CHECK_EQ_I64(test, judge_answered(4, 0, 1), EVCAT_VALID);
}

static void t_answered_filters_and_marks_are_range_checked(ctest_t *test) {
    feedback_answered answered = {.call = good_call(), .outcome = 1, .position = 4096, .word = 12, .kind = 2, .mine = 1, .missing = 3};
    CHECK_EQ_I64(test, judge(&feedback_answered_entry, &answered, sizeof answered, sizeof answered), EVCAT_VALID);
    answered.position = 4097;
    CHECK_EQ_I64(test, judge(&feedback_answered_entry, &answered, sizeof answered, sizeof answered), EVCAT_OUT_OF_RANGE);
    answered.position = 0;
    answered.word = 13;
    CHECK_EQ_I64(test, judge(&feedback_answered_entry, &answered, sizeof answered, sizeof answered), EVCAT_OUT_OF_RANGE);
    answered.word = 0;
    answered.kind = 3;
    CHECK_EQ_I64(test, judge(&feedback_answered_entry, &answered, sizeof answered, sizeof answered), EVCAT_OUT_OF_RANGE);
}

static void t_answered_mine_missing_and_reserved_bytes(ctest_t *test) {
    feedback_answered answered = {.call = good_call(), .outcome = 1, .mine = 2};
    CHECK_EQ_I64(test, judge(&feedback_answered_entry, &answered, sizeof answered, sizeof answered), EVCAT_OUT_OF_RANGE);
    answered.mine = 0;
    answered.missing = 4;
    CHECK_EQ_I64(test, judge(&feedback_answered_entry, &answered, sizeof answered, sizeof answered), EVCAT_OUT_OF_RANGE);
    answered.missing = 0;
    answered.reserved[3] = 1;
    CHECK_EQ_I64(test, judge(&feedback_answered_entry, &answered, sizeof answered, sizeof answered), EVCAT_NOT_ZERO);
}

CTEST_SUITE("feedback_call_payload",
            {"a_4096_byte_body_fits", t_a_4096_byte_body_fits},
            {"the_largest_open_fits_the_event_size_limit", t_the_largest_open_fits_the_event_size_limit},
            {"open_kind_is_feature_or_bug", t_open_kind_is_feature_or_bug},
            {"open_tail_must_equal_the_two_lengths", t_open_tail_must_equal_the_two_lengths},
            {"edit_request_and_edits_ranges", t_edit_request_and_edits_ranges},
            {"set_status_request_and_status_ranges", t_set_status_request_and_status_ranges},
            {"set_status_note_is_at_most_48_bytes", t_set_status_note_is_at_most_48_bytes},
            {"set_status_duplicate_of_takes_any_value", t_set_status_duplicate_of_takes_any_value},
            {"comment_request_and_text_ranges", t_comment_request_and_text_ranges},
            {"the_call_prefix_is_range_checked_in_every_request", t_the_call_prefix_is_range_checked_in_every_request},
            {"answered_outcome_and_reason_ranges", t_answered_outcome_and_reason_ranges},
            {"answered_text_is_at_most_4096_bytes", t_answered_text_is_at_most_4096_bytes},
            {"answered_filters_and_marks_are_range_checked", t_answered_filters_and_marks_are_range_checked},
            {"answered_mine_missing_and_reserved_bytes", t_answered_mine_missing_and_reserved_bytes})
