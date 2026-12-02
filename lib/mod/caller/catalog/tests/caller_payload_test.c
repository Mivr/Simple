#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/caller/catalog/caller_catalog.h"
#include "lib/rt/evcat/evcat.h"

enum { PAYLOAD_CAP = 1024 };

static unsigned char payload[PAYLOAD_CAP];

static uint32_t ask_build(uint16_t email_bytes, uint16_t name_bytes) {
    caller_ask fixed = {.conn = 9, .email_bytes = email_bytes, .name_bytes = name_bytes, .reader = 1};
    uint32_t tail = (uint32_t)email_bytes + name_bytes;
    memset(payload, 0, sizeof payload);
    memcpy(payload, &fixed, sizeof fixed);
    memset(payload + sizeof fixed, 'x', tail);
    return (uint32_t)sizeof fixed + tail;
}

static uint32_t known_build(uint16_t email_bytes) {
    caller_known fixed = {.conn = 9, .person = 4, .email_bytes = email_bytes};
    memset(payload, 0, sizeof payload);
    memcpy(payload, &fixed, sizeof fixed);
    memset(payload + sizeof fixed, 'x', email_bytes);
    return (uint32_t)sizeof fixed + email_bytes;
}

static uint32_t gone_build(void) {
    caller_gone fixed = {.person = 4};
    memset(payload, 0, sizeof payload);
    memcpy(payload, &fixed, sizeof fixed);
    return (uint32_t)sizeof fixed;
}

static uint32_t refused_build(uint16_t email_bytes, uint8_t reason) {
    caller_refused fixed = {.conn = 9, .email_bytes = email_bytes, .reason = reason};
    memset(payload, 0, sizeof payload);
    memcpy(payload, &fixed, sizeof fixed);
    memset(payload + sizeof fixed, 'x', email_bytes);
    return (uint32_t)sizeof fixed + email_bytes;
}

static evcat_validity verdict(const ev_entry *entry, uint32_t length) {
    evcat_validity layout = evcat_layout(entry, payload, length);
    if (layout != EVCAT_VALID) return layout;
    return evcat_values(entry, payload, length);
}

static void t_ask_at_its_minimum_size_is_valid_and_one_byte_short_is_short(ctest_t *test) {
    uint32_t length = ask_build(0, 0);
    CHECK_EQ_U64(test, length, CALLER_ASK_BYTES);
    CHECK_EQ_I64(test, verdict(&caller_ask_entry, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&caller_ask_entry, payload, length - 1), EVCAT_SHORT);
}

static void t_ask_at_its_maximum_size_is_valid_and_one_byte_over_is_long(ctest_t *test) {
    uint32_t length = ask_build(CALLER_EMAIL_MAX, CALLER_NAME_MAX);
    CHECK_EQ_U64(test, length, CALLER_ASK_BYTES + CALLER_ASK_TAIL_MAX);
    CHECK_EQ_I64(test, verdict(&caller_ask_entry, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&caller_ask_entry, payload, length + 1), EVCAT_LONG);
}

static void t_ask_with_a_tail_off_its_parts_is_refused(ctest_t *test) {
    uint32_t length = ask_build(20, 5);
    CHECK_EQ_I64(test, verdict(&caller_ask_entry, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&caller_ask_entry, payload, length + 1), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, evcat_layout(&caller_ask_entry, payload, length - 1), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, evcat_layout(&caller_ask_entry, payload, CALLER_ASK_BYTES), EVCAT_TAIL_MISMATCH);
}

static void t_ask_with_a_part_above_its_bound_fails_the_value_check(ctest_t *test) {
    uint32_t wide_email = ask_build(CALLER_EMAIL_MAX + 1, 0);
    CHECK_EQ_I64(test, evcat_layout(&caller_ask_entry, payload, wide_email), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(&caller_ask_entry, payload, wide_email), EVCAT_OUT_OF_RANGE);
    uint32_t wide_name = ask_build(0, CALLER_NAME_MAX + 1);
    CHECK_EQ_I64(test, evcat_values(&caller_ask_entry, payload, wide_name), EVCAT_OUT_OF_RANGE);
}

static void t_ask_reader_is_bounded_to_zero_or_one(ctest_t *test) {
    uint32_t length = ask_build(0, 0);
    payload[offsetof(caller_ask, reader)] = 2;
    CHECK_EQ_I64(test, evcat_values(&caller_ask_entry, payload, length), EVCAT_OUT_OF_RANGE);
    payload[offsetof(caller_ask, reader)] = 0;
    CHECK_EQ_I64(test, evcat_values(&caller_ask_entry, payload, length), EVCAT_VALID);
}

static void t_ask_reserved_bytes_must_be_zero(ctest_t *test) {
    uint32_t length = ask_build(0, 0);
    for (size_t index = 0; index < CALLER_ASK_RESERVED_BYTES; index++) {
        payload[offsetof(caller_ask, reserved) + index] = 1;
        CHECK_EQ_I64(test, evcat_layout(&caller_ask_entry, payload, length), EVCAT_NOT_ZERO);
        payload[offsetof(caller_ask, reserved) + index] = 0;
    }
}

static void t_known_at_its_minimum_and_maximum_is_valid(ctest_t *test) {
    uint32_t least = known_build(0);
    CHECK_EQ_U64(test, least, CALLER_KNOWN_BYTES);
    CHECK_EQ_I64(test, verdict(&caller_known_entry, least), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&caller_known_entry, payload, least - 1), EVCAT_SHORT);
    uint32_t most = known_build(CALLER_EMAIL_MAX);
    CHECK_EQ_U64(test, most, CALLER_KNOWN_BYTES + CALLER_EMAIL_MAX);
    CHECK_EQ_I64(test, verdict(&caller_known_entry, most), EVCAT_VALID);
}

static void t_known_one_byte_over_its_maximum_is_long(ctest_t *test) {
    uint32_t most = known_build(CALLER_EMAIL_MAX);
    CHECK_EQ_I64(test, evcat_layout(&caller_known_entry, payload, most + 1), EVCAT_LONG);
}

static void t_known_with_a_tail_off_its_email_bytes_is_refused(ctest_t *test) {
    uint32_t length = known_build(12);
    CHECK_EQ_I64(test, evcat_layout(&caller_known_entry, payload, length + 1), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, evcat_layout(&caller_known_entry, payload, length - 1), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, evcat_layout(&caller_known_entry, payload, CALLER_KNOWN_BYTES), EVCAT_TAIL_MISMATCH);
}

static void t_known_email_bytes_above_its_bound_fails_the_value_check(ctest_t *test) {
    uint32_t length = known_build(CALLER_EMAIL_MAX + 1);
    CHECK_EQ_I64(test, evcat_values(&caller_known_entry, payload, length), EVCAT_OUT_OF_RANGE);
}

static void t_known_reserved_bytes_must_be_zero(ctest_t *test) {
    uint32_t length = known_build(0);
    payload[offsetof(caller_known, reserved)] = 1;
    CHECK_EQ_I64(test, evcat_layout(&caller_known_entry, payload, length), EVCAT_NOT_ZERO);
}

static void t_gone_has_exactly_its_fixed_size(ctest_t *test) {
    uint32_t length = gone_build();
    CHECK_EQ_U64(test, length, CALLER_GONE_BYTES);
    CHECK_EQ_I64(test, verdict(&caller_gone_entry, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&caller_gone_entry, payload, length - 1), EVCAT_SHORT);
    CHECK_EQ_I64(test, evcat_layout(&caller_gone_entry, payload, length + 1), EVCAT_LONG);
}

static void t_gone_reserved_bytes_must_be_zero(ctest_t *test) {
    uint32_t length = gone_build();
    payload[offsetof(caller_gone, reserved)] = 1;
    CHECK_EQ_I64(test, evcat_layout(&caller_gone_entry, payload, length), EVCAT_NOT_ZERO);
}

static void t_refused_at_its_minimum_and_maximum_is_valid(ctest_t *test) {
    uint32_t least = refused_build(0, CALLER_BAD_EMAIL);
    CHECK_EQ_U64(test, least, CALLER_REFUSED_BYTES);
    CHECK_EQ_I64(test, verdict(&caller_refused_entry, least), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&caller_refused_entry, payload, least - 1), EVCAT_SHORT);
    uint32_t most = refused_build(CALLER_EMAIL_MAX, CALLER_NOT_ADDED);
    CHECK_EQ_U64(test, most, CALLER_REFUSED_BYTES + CALLER_EMAIL_MAX);
    CHECK_EQ_I64(test, verdict(&caller_refused_entry, most), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&caller_refused_entry, payload, most + 1), EVCAT_LONG);
}

static void t_refused_with_a_tail_off_its_email_bytes_is_refused(ctest_t *test) {
    uint32_t length = refused_build(12, CALLER_FULL);
    CHECK_EQ_I64(test, evcat_layout(&caller_refused_entry, payload, length + 1), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, evcat_layout(&caller_refused_entry, payload, length - 1), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, evcat_layout(&caller_refused_entry, payload, CALLER_REFUSED_BYTES), EVCAT_TAIL_MISMATCH);
}

static void t_refused_reason_is_bounded_to_one_to_three(ctest_t *test) {
    uint32_t length = refused_build(0, CALLER_BAD_EMAIL);
    for (uint8_t reason = 0; reason <= 4; reason++) {
        payload[offsetof(caller_refused, reason)] = reason;
        evcat_validity want = reason >= CALLER_BAD_EMAIL && reason <= CALLER_NOT_ADDED ? EVCAT_VALID : EVCAT_OUT_OF_RANGE;
        CHECK_EQ_I64(test, evcat_values(&caller_refused_entry, payload, length), want);
    }
}

static void t_refused_email_bytes_above_its_bound_fails_the_value_check(ctest_t *test) {
    uint32_t length = refused_build(CALLER_EMAIL_MAX + 1, CALLER_FULL);
    CHECK_EQ_I64(test, evcat_values(&caller_refused_entry, payload, length), EVCAT_OUT_OF_RANGE);
}

static void t_refused_reserved_bytes_must_be_zero(ctest_t *test) {
    uint32_t length = refused_build(0, CALLER_BAD_EMAIL);
    for (size_t index = 0; index < CALLER_REFUSED_RESERVED_BYTES; index++) {
        payload[offsetof(caller_refused, reserved) + index] = 1;
        CHECK_EQ_I64(test, evcat_layout(&caller_refused_entry, payload, length), EVCAT_NOT_ZERO);
        payload[offsetof(caller_refused, reserved) + index] = 0;
    }
}

CTEST_SUITE("caller_payload",
            {"ask_at_its_minimum_size_is_valid_and_one_byte_short_is_short", t_ask_at_its_minimum_size_is_valid_and_one_byte_short_is_short},
            {"ask_at_its_maximum_size_is_valid_and_one_byte_over_is_long", t_ask_at_its_maximum_size_is_valid_and_one_byte_over_is_long},
            {"ask_with_a_tail_off_its_parts_is_refused", t_ask_with_a_tail_off_its_parts_is_refused},
            {"ask_with_a_part_above_its_bound_fails_the_value_check", t_ask_with_a_part_above_its_bound_fails_the_value_check},
            {"ask_reader_is_bounded_to_zero_or_one", t_ask_reader_is_bounded_to_zero_or_one},
            {"ask_reserved_bytes_must_be_zero", t_ask_reserved_bytes_must_be_zero},
            {"known_at_its_minimum_and_maximum_is_valid", t_known_at_its_minimum_and_maximum_is_valid},
            {"known_one_byte_over_its_maximum_is_long", t_known_one_byte_over_its_maximum_is_long},
            {"known_with_a_tail_off_its_email_bytes_is_refused", t_known_with_a_tail_off_its_email_bytes_is_refused},
            {"known_email_bytes_above_its_bound_fails_the_value_check", t_known_email_bytes_above_its_bound_fails_the_value_check},
            {"known_reserved_bytes_must_be_zero", t_known_reserved_bytes_must_be_zero},
            {"gone_has_exactly_its_fixed_size", t_gone_has_exactly_its_fixed_size},
            {"gone_reserved_bytes_must_be_zero", t_gone_reserved_bytes_must_be_zero},
            {"refused_at_its_minimum_and_maximum_is_valid", t_refused_at_its_minimum_and_maximum_is_valid},
            {"refused_with_a_tail_off_its_email_bytes_is_refused", t_refused_with_a_tail_off_its_email_bytes_is_refused},
            {"refused_reason_is_bounded_to_one_to_three", t_refused_reason_is_bounded_to_one_to_three},
            {"refused_email_bytes_above_its_bound_fails_the_value_check", t_refused_email_bytes_above_its_bound_fails_the_value_check},
            {"refused_reserved_bytes_must_be_zero", t_refused_reserved_bytes_must_be_zero})
