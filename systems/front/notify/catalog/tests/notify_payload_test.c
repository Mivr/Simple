#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/front/notify/catalog/notify_catalog.h"

static unsigned char payload[512];

static evcat_validity judge(const ev_entry *entry, const void *fixed, uint32_t fixed_bytes, uint32_t length) {
    evcat_validity layout;
    memset(payload, 0, sizeof payload);
    memcpy(payload, fixed, fixed_bytes);
    layout = evcat_layout(entry, payload, length);
    if (layout != EVCAT_VALID) return layout;
    return evcat_values(entry, payload, length);
}

static evcat_validity judge_raise(uint16_t kind, uint16_t title, int32_t night) {
    notify_raise raise = {.kind = kind, .title_bytes = title, .night = night};
    return judge(&notify_raise_entry, &raise, sizeof raise, sizeof raise + title);
}

static evcat_validity judge_opened(uint16_t kind, uint16_t title, int32_t night) {
    notify_opened opened = {.kind = kind, .title_bytes = title, .night = night};
    return judge(&notify_opened_entry, &opened, sizeof opened, sizeof opened + title);
}

static evcat_validity judge_rejected(uint16_t kind, uint8_t reason) {
    notify_rejected rejected = {.kind = kind, .reason = reason};
    return judge(&notify_rejected_entry, &rejected, sizeof rejected, sizeof rejected);
}

static evcat_validity judge_refused(uint8_t request, uint8_t reason) {
    notify_refused refused = {.request = request, .reason = reason};
    return judge(&notify_refused_entry, &refused, sizeof refused, sizeof refused);
}

static evcat_validity judge_done(uint32_t notification, uint32_t person, uint16_t note) {
    notify_done done = {.notification = notification, .person = person, .note_bytes = note};
    return judge(&notify_done_entry, &done, sizeof done, sizeof done + note);
}

static void t_raise_kind_is_one_of_the_known_range(ctest_t *test) {
    CHECK_EQ_I64(test, judge_raise(0x0600, 3, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_raise(0x0601, 3, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_raise(0x1005, 3, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_raise(0x1006, 3, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_raise(0, 3, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_raise(UINT16_MAX, 3, 0), EVCAT_OUT_OF_RANGE);
}

static void t_raise_title_is_one_to_thirty_two_bytes(ctest_t *test) {
    CHECK_EQ_I64(test, judge_raise(0x0C01, 0, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_raise(0x0C01, 1, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_raise(0x0C01, 32, 0), EVCAT_VALID);
    CHECK(test, judge_raise(0x0C01, 33, 0) != EVCAT_VALID);
}

static void t_raise_night_is_zero_or_more(ctest_t *test) {
    CHECK_EQ_I64(test, judge_raise(0x0C01, 3, -1), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_raise(0x0C01, 3, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_raise(0x0C01, 3, INT32_MAX), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_raise(0x0C01, 3, INT32_MIN), EVCAT_OUT_OF_RANGE);
}

static void t_raise_amount_and_subject_take_any_value(ctest_t *test) {
    notify_raise raise = {.kind = 0x0E01, .title_bytes = 3, .amount_cents = INT64_MIN};
    memset(raise.subject, 0xFF, sizeof raise.subject);
    CHECK_EQ_I64(test, judge(&notify_raise_entry, &raise, sizeof raise, sizeof raise + 3), EVCAT_VALID);
    raise.amount_cents = INT64_MAX;
    memset(raise.subject, 0, sizeof raise.subject);
    CHECK_EQ_I64(test, judge(&notify_raise_entry, &raise, sizeof raise, sizeof raise + 3), EVCAT_VALID);
}

static void t_raise_tail_must_match_the_title_length(ctest_t *test) {
    notify_raise raise = {.kind = 0x0E01, .title_bytes = 5};
    CHECK_EQ_I64(test, judge(&notify_raise_entry, &raise, sizeof raise, sizeof raise + 4), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, judge(&notify_raise_entry, &raise, sizeof raise, sizeof raise + 6), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, judge(&notify_raise_entry, &raise, sizeof raise, sizeof raise - 1), EVCAT_SHORT);
}

static void t_opened_checks_what_raise_checks(ctest_t *test) {
    CHECK_EQ_I64(test, judge_opened(0x0600, 3, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_opened(0x1005, 32, INT32_MAX), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_opened(0x1005, 0, 0), EVCAT_OUT_OF_RANGE);
    CHECK(test, judge_opened(0x1005, 33, 0) != EVCAT_VALID);
    CHECK_EQ_I64(test, judge_opened(0x1005, 3, -1), EVCAT_OUT_OF_RANGE);
}

static void t_rejected_reason_ranges(ctest_t *test) {
    CHECK_EQ_I64(test, judge_rejected(0x0C01, 1), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_rejected(0x0C01, 9), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_rejected(0x0C01, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_rejected(0x0C01, 10), EVCAT_OUT_OF_RANGE);
}

static void t_rejected_kind_is_one_of_the_known_range(ctest_t *test) {
    CHECK_EQ_I64(test, judge_rejected(0x0601, 1), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_rejected(0x1005, 1), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_rejected(0, 1), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_rejected(0x1006, 1), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_rejected(UINT16_MAX, 1), EVCAT_OUT_OF_RANGE);
}

static void t_rejected_reserved_byte_must_be_zero(ctest_t *test) {
    notify_rejected rejected = {.kind = 0x0C01, .reason = 1, .reserved = 1};
    CHECK_EQ_I64(test, judge(&notify_rejected_entry, &rejected, sizeof rejected, sizeof rejected), EVCAT_NOT_ZERO);
}

static void t_refused_request_and_reason_ranges(ctest_t *test) {
    CHECK_EQ_I64(test, judge_refused(0, 1), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_refused(1, 1), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_refused(2, 8), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_refused(3, 1), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_refused(1, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_refused(1, 9), EVCAT_OUT_OF_RANGE);
}

static void t_refused_notification_takes_any_value(ctest_t *test) {
    notify_refused refused = {.notification = UINT32_MAX, .request = 1, .reason = 1};
    CHECK_EQ_I64(test, judge(&notify_refused_entry, &refused, sizeof refused, sizeof refused), EVCAT_VALID);
    refused.notification = 0;
    CHECK_EQ_I64(test, judge(&notify_refused_entry, &refused, sizeof refused, sizeof refused), EVCAT_VALID);
}

static void t_rejected_id_and_subject_take_any_value(ctest_t *test) {
    notify_rejected rejected = {.notification = UINT32_MAX, .kind = 0x0C01, .reason = 1};
    memset(rejected.subject, 0xAB, sizeof rejected.subject);
    CHECK_EQ_I64(test, judge(&notify_rejected_entry, &rejected, sizeof rejected, sizeof rejected), EVCAT_VALID);
    rejected.notification = 0;
    CHECK_EQ_I64(test, judge(&notify_rejected_entry, &rejected, sizeof rejected, sizeof rejected), EVCAT_VALID);
}

static void t_done_id_person_and_note_ranges_at_their_edges(ctest_t *test) {
    CHECK_EQ_I64(test, judge_done(0, 1, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_done(1, 1, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_done(2048, UINT32_MAX, 160), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_done(2049, 1, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_done(1, 0, 0), EVCAT_OUT_OF_RANGE);
    CHECK(test, judge_done(1, 1, 161) != EVCAT_VALID);
    CHECK_EQ_I64(test, judge_done(1, 1, 3), EVCAT_VALID);
}

static void t_done_reserved_bytes_must_be_zero(ctest_t *test) {
    notify_done done = {.notification = 1, .person = 1};
    CHECK_EQ_I64(test, judge(&notify_done_entry, &done, sizeof done, sizeof done), EVCAT_VALID);
    done.reserved[5] = 1;
    CHECK_EQ_I64(test, judge(&notify_done_entry, &done, sizeof done, sizeof done), EVCAT_NOT_ZERO);
}

static void t_imported_call_takes_any_value(ctest_t *test) {
    notify_imported_call call = {.person = UINT32_MAX, .toolset = UINT16_MAX, .tool = UINT16_MAX};
    CHECK_EQ_I64(test, judge(&notify_imported_call_entry, &call, sizeof call, sizeof call), EVCAT_VALID);
    memset(&call, 0, sizeof call);
    CHECK_EQ_I64(test, judge(&notify_imported_call_entry, &call, sizeof call, sizeof call), EVCAT_VALID);
}

static void t_a_short_or_long_fixed_part_is_refused(ctest_t *test) {
    notify_rejected rejected = {.kind = 0x0C01, .reason = 1};
    CHECK_EQ_I64(test, judge(&notify_rejected_entry, &rejected, sizeof rejected, sizeof rejected - 1), EVCAT_SHORT);
    CHECK_EQ_I64(test, judge(&notify_rejected_entry, &rejected, sizeof rejected, sizeof rejected + 1), EVCAT_LONG);
    CHECK_EQ_I64(test, judge(&notify_imported_call_entry, &rejected, sizeof rejected, 0), EVCAT_SHORT);
}

CTEST_SUITE("notify_payload",
            {"raise_kind_is_one_of_the_known_range", t_raise_kind_is_one_of_the_known_range},
            {"raise_title_is_one_to_thirty_two_bytes", t_raise_title_is_one_to_thirty_two_bytes},
            {"raise_night_is_zero_or_more", t_raise_night_is_zero_or_more},
            {"raise_amount_and_subject_take_any_value", t_raise_amount_and_subject_take_any_value},
            {"raise_tail_must_match_the_title_length", t_raise_tail_must_match_the_title_length},
            {"opened_checks_what_raise_checks", t_opened_checks_what_raise_checks},
            {"rejected_reason_ranges", t_rejected_reason_ranges},
            {"rejected_kind_is_one_of_the_known_range", t_rejected_kind_is_one_of_the_known_range},
            {"rejected_reserved_byte_must_be_zero", t_rejected_reserved_byte_must_be_zero},
            {"refused_request_and_reason_ranges", t_refused_request_and_reason_ranges},
            {"refused_notification_takes_any_value", t_refused_notification_takes_any_value},
            {"rejected_id_and_subject_take_any_value", t_rejected_id_and_subject_take_any_value},
            {"done_id_person_and_note_ranges_at_their_edges", t_done_id_person_and_note_ranges_at_their_edges},
            {"done_reserved_bytes_must_be_zero", t_done_reserved_bytes_must_be_zero},
            {"imported_call_takes_any_value", t_imported_call_takes_any_value},
            {"a_short_or_long_fixed_part_is_refused", t_a_short_or_long_fixed_part_is_refused})
