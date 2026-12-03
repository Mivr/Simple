#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/venue/feedback/catalog/feedback_catalog.h"

static unsigned char payload[5000];

static evcat_validity judge(const ev_entry *entry, const void *fixed, uint32_t fixed_bytes, uint32_t length) {
    evcat_validity layout;
    memset(payload, 0, sizeof payload);
    memcpy(payload, fixed, fixed_bytes);
    layout = evcat_layout(entry, payload, length);
    if (layout != EVCAT_VALID) return layout;
    return evcat_values(entry, payload, length);
}

static evcat_validity judge_opened(uint32_t request, uint32_t author, uint16_t title, uint16_t body) {
    feedback_opened opened = {.request = request, .author = author, .title_bytes = title, .body_bytes = body, .kind = 1};
    return judge(&feedback_opened_entry, &opened, sizeof opened, sizeof opened + title + body);
}

static evcat_validity judge_edited(uint8_t edits, uint8_t missing) {
    feedback_edited edited = {.request = 1, .editor = 1, .edits = edits, .missing = missing};
    return judge(&feedback_edited_entry, &edited, sizeof edited, sizeof edited);
}

static evcat_validity judge_status_set(uint8_t status, uint8_t from_status, uint16_t note) {
    feedback_status_set set = {.request = 1, .changer = 1, .note_bytes = note, .status = status, .from_status = from_status};
    return judge(&feedback_status_set_entry, &set, sizeof set, sizeof set + note);
}

static evcat_validity judge_commented(uint32_t comment, uint16_t text, uint8_t missing) {
    feedback_commented commented = {.comment = comment, .request = 1, .author = 1, .text_bytes = text, .missing = missing};
    return judge(&feedback_commented_entry, &commented, sizeof commented, sizeof commented + text);
}

static evcat_validity judge_rejected(uint8_t command, uint8_t reason, uint8_t field) {
    feedback_rejected rejected = {.command = command, .reason = reason, .field = field};
    return judge(&feedback_rejected_entry, &rejected, sizeof rejected, sizeof rejected);
}

static void t_opened_ids_and_text_lengths_at_their_edges(ctest_t *test) {
    CHECK_EQ_I64(test, judge_opened(0, 1, 0, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_opened(1, 0, 0, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_opened(1, 1, 0, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_opened(UINT32_MAX, UINT32_MAX, 160, 4096), EVCAT_VALID);
    CHECK(test, judge_opened(1, 1, 161, 0) != EVCAT_VALID);
    CHECK(test, judge_opened(1, 1, 0, 4097) != EVCAT_VALID);
}

static void t_opened_tail_must_equal_the_two_lengths(ctest_t *test) {
    feedback_opened opened = {.request = 1, .author = 1, .title_bytes = 3, .body_bytes = 4, .kind = 2};
    CHECK_EQ_I64(test, judge(&feedback_opened_entry, &opened, sizeof opened, sizeof opened + 7), EVCAT_VALID);
    CHECK_EQ_I64(test, judge(&feedback_opened_entry, &opened, sizeof opened, sizeof opened + 6), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, judge(&feedback_opened_entry, &opened, sizeof opened, sizeof opened + 8), EVCAT_TAIL_MISMATCH);
    opened.kind = 0;
    CHECK_EQ_I64(test, judge(&feedback_opened_entry, &opened, sizeof opened, sizeof opened + 7), EVCAT_OUT_OF_RANGE);
    opened.kind = 3;
    CHECK_EQ_I64(test, judge(&feedback_opened_entry, &opened, sizeof opened, sizeof opened + 7), EVCAT_OUT_OF_RANGE);
}

static void t_opened_missing_marks_are_zero_to_three(ctest_t *test) {
    feedback_opened opened = {.request = 1, .author = 1, .kind = 1, .missing = 3};
    CHECK_EQ_I64(test, judge(&feedback_opened_entry, &opened, sizeof opened, sizeof opened), EVCAT_VALID);
    opened.missing = 4;
    CHECK_EQ_I64(test, judge(&feedback_opened_entry, &opened, sizeof opened, sizeof opened), EVCAT_OUT_OF_RANGE);
    opened.missing = 0;
    opened.reserved = 1;
    CHECK_EQ_I64(test, judge(&feedback_opened_entry, &opened, sizeof opened, sizeof opened), EVCAT_NOT_ZERO);
}

static void t_edited_bits_and_missing_marks(ctest_t *test) {
    CHECK_EQ_I64(test, judge_edited(0, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_edited(1, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_edited(3, 3), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_edited(4, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_edited(1, 4), EVCAT_OUT_OF_RANGE);
}

static void t_status_set_status_and_previous_status_are_one_to_eight(ctest_t *test) {
    CHECK_EQ_I64(test, judge_status_set(1, 1, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_status_set(8, 8, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_status_set(0, 1, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_status_set(9, 1, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_status_set(1, 0, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_status_set(1, 9, 0), EVCAT_OUT_OF_RANGE);
}

static void t_status_set_note_is_at_most_48_bytes(ctest_t *test) {
    CHECK_EQ_I64(test, judge_status_set(2, 1, 48), EVCAT_VALID);
    CHECK(test, judge_status_set(2, 1, 49) != EVCAT_VALID);
    CHECK_EQ_I64(test, judge_status_set(2, 1, 1), EVCAT_VALID);
}

static void t_commented_ids_text_and_missing_mark(ctest_t *test) {
    CHECK_EQ_I64(test, judge_commented(0, 1, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_commented(1, 1024, 0), EVCAT_VALID);
    CHECK(test, judge_commented(1, 1025, 0) != EVCAT_VALID);
    CHECK_EQ_I64(test, judge_commented(UINT32_MAX, 0, 1), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_commented(1, 0, 2), EVCAT_OUT_OF_RANGE);
}

static void t_rejected_command_reason_and_field_ranges(ctest_t *test) {
    CHECK_EQ_I64(test, judge_rejected(0, 1, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_rejected(1, 1, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_rejected(5, 16, 3), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_rejected(6, 1, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_rejected(1, 0, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_rejected(1, 17, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_rejected(1, 1, 4), EVCAT_OUT_OF_RANGE);
}

static void t_rejected_subject_takes_any_value(ctest_t *test) {
    feedback_rejected rejected = {.subject = UINT32_MAX, .command = 1, .reason = 1};
    CHECK_EQ_I64(test, judge(&feedback_rejected_entry, &rejected, sizeof rejected, sizeof rejected), EVCAT_VALID);
    rejected.subject = 0;
    CHECK_EQ_I64(test, judge(&feedback_rejected_entry, &rejected, sizeof rejected, sizeof rejected), EVCAT_VALID);
    rejected.reserved = 1;
    CHECK_EQ_I64(test, judge(&feedback_rejected_entry, &rejected, sizeof rejected, sizeof rejected), EVCAT_NOT_ZERO);
}

static void t_a_short_or_long_fixed_part_is_refused(ctest_t *test) {
    feedback_rejected rejected = {.command = 1, .reason = 1};
    CHECK_EQ_I64(test, judge(&feedback_rejected_entry, &rejected, sizeof rejected, sizeof rejected - 1), EVCAT_SHORT);
    CHECK_EQ_I64(test, judge(&feedback_rejected_entry, &rejected, sizeof rejected, sizeof rejected + 1), EVCAT_LONG);
    CHECK_EQ_I64(test, judge(&feedback_opened_entry, &rejected, sizeof rejected, 0), EVCAT_SHORT);
}

CTEST_SUITE("feedback_payload",
            {"opened_ids_and_text_lengths_at_their_edges", t_opened_ids_and_text_lengths_at_their_edges},
            {"opened_tail_must_equal_the_two_lengths", t_opened_tail_must_equal_the_two_lengths},
            {"opened_missing_marks_are_zero_to_three", t_opened_missing_marks_are_zero_to_three},
            {"edited_bits_and_missing_marks", t_edited_bits_and_missing_marks},
            {"status_set_status_and_previous_are_one_to_eight", t_status_set_status_and_previous_status_are_one_to_eight},
            {"status_set_note_is_at_most_48_bytes", t_status_set_note_is_at_most_48_bytes},
            {"commented_ids_text_and_missing_mark", t_commented_ids_text_and_missing_mark},
            {"rejected_command_reason_and_field_ranges", t_rejected_command_reason_and_field_ranges},
            {"rejected_subject_takes_any_value", t_rejected_subject_takes_any_value},
            {"a_short_or_long_fixed_part_is_refused", t_a_short_or_long_fixed_part_is_refused})
