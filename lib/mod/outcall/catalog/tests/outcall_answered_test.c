#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evcat/evcat.h"

enum { PAYLOAD_CAP = 65792, PATH_FILL = 256, TYPE_FILL = 64, AUTH_FILL = 512, CAPTURE_FILL = 1024 };

static unsigned char payload[PAYLOAD_CAP];

static uint32_t finish(const void *fixed, uint32_t fixed_bytes, uint32_t tail_bytes) {
    memset(payload, 0, sizeof payload);
    memcpy(payload, fixed, fixed_bytes);
    memset(payload + fixed_bytes, 'x', tail_bytes);
    return fixed_bytes + tail_bytes;
}

static outcall_answered answered_fixed(uint32_t body) {
    outcall_answered fixed = {.go_seq = 12, .retry_after_s = 99999, .body_bytes = body, .status = 200, .outcome = 0, .exchanged = 1};
    memset(fixed.blob_hash, 'h', sizeof fixed.blob_hash);
    return fixed;
}

static uint32_t answered_build(const outcall_answered *fixed) {
    uint32_t tail = (uint32_t)fixed->body_bytes + fixed->plain_bytes_1 + fixed->plain_bytes_2 + fixed->plain_bytes_3 + fixed->plain_bytes_4;
    return finish(fixed, sizeof *fixed, tail);
}

static outcall_answered plain_fixed(void) {
    outcall_answered fixed = answered_fixed(0);
    fixed.captured = 2;
    fixed.plain_count = 4;
    for (size_t index = 0; index < OUTCALL_PLAIN_MAX; index++) {
        fixed.plain_state[index] = (uint8_t)index;
        fixed.plain_number[index] = 1000 + index;
    }
    fixed.plain_bytes_1 = 10;
    fixed.plain_bytes_2 = 0;
    fixed.plain_bytes_3 = OUTCALL_PLAIN_TEXT_MAX;
    fixed.plain_bytes_4 = 7;
    return fixed;
}

static evcat_validity verdict(const ev_entry *entry, uint32_t length) {
    evcat_validity layout = evcat_layout(entry, payload, length);
    if (layout != EVCAT_VALID) return layout;
    return evcat_values(entry, payload, length);
}

static void poke(size_t offset, unsigned char value) {
    payload[offset] = value;
}

typedef struct span {
    size_t first;
    size_t count;
} span;

typedef struct byte_rule {
    size_t offset;
    uint8_t high;
} byte_rule;

static void expect_reserved_zero(ctest_t *test, const ev_entry *entry, uint32_t length, span reserved) {
    for (size_t index = 0; index < reserved.count; index++) {
        poke(reserved.first + index, 1);
        CHECK_EQ_I64(test, evcat_layout(entry, payload, length), EVCAT_NOT_ZERO);
        poke(reserved.first + index, 0);
    }
}

static void expect_byte_range(ctest_t *test, const ev_entry *entry, uint32_t length, byte_rule rule) {
    poke(rule.offset, rule.high);
    CHECK_EQ_I64(test, evcat_values(entry, payload, length), EVCAT_VALID);
    poke(rule.offset, (uint8_t)(rule.high + 1));
    CHECK_EQ_I64(test, evcat_values(entry, payload, length), EVCAT_OUT_OF_RANGE);
}

static void t_answered_at_its_minimum_is_valid_and_one_byte_short_is_short(ctest_t *test) {
    outcall_answered fixed = answered_fixed(0);
    uint32_t length = answered_build(&fixed);
    CHECK_EQ_U64(test, length, OUTCALL_ANSWERED_BYTES);
    CHECK_EQ_I64(test, verdict(&outcall_answered_entry, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&outcall_answered_entry, payload, length - 1), EVCAT_SHORT);
}

static void t_answered_at_its_maximum_size_is_valid_and_one_byte_over_is_long(ctest_t *test) {
    outcall_answered fixed = answered_fixed(OUTCALL_ANSWERED_TAIL_MAX);
    uint32_t length = answered_build(&fixed);
    CHECK_EQ_U64(test, length, OUTCALL_ANSWERED_BYTES + OUTCALL_ANSWERED_TAIL_MAX);
    CHECK_EQ_I64(test, verdict(&outcall_answered_entry, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&outcall_answered_entry, payload, length + 1), EVCAT_LONG);
}

static void t_answered_with_a_tail_off_its_parts_is_refused(ctest_t *test) {
    outcall_answered fixed = answered_fixed(40);
    uint32_t length = answered_build(&fixed);
    CHECK_EQ_I64(test, verdict(&outcall_answered_entry, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&outcall_answered_entry, payload, length + 1), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, evcat_layout(&outcall_answered_entry, payload, length - 1), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, evcat_layout(&outcall_answered_entry, payload, OUTCALL_ANSWERED_BYTES), EVCAT_TAIL_MISMATCH);
}

static void t_answered_with_plain_texts_is_valid_and_off_its_parts_is_refused(ctest_t *test) {
    outcall_answered fixed = plain_fixed();
    uint32_t length = answered_build(&fixed);
    CHECK_EQ_U64(test, length, OUTCALL_ANSWERED_BYTES + 10 + OUTCALL_PLAIN_TEXT_MAX + 7);
    CHECK_EQ_I64(test, verdict(&outcall_answered_entry, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&outcall_answered_entry, payload, length + 1), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, evcat_layout(&outcall_answered_entry, payload, length - 1), EVCAT_TAIL_MISMATCH);
}

static void t_answered_with_every_plain_text_at_its_most_is_valid(ctest_t *test) {
    outcall_answered fixed = plain_fixed();
    fixed.plain_bytes_1 = fixed.plain_bytes_2 = fixed.plain_bytes_3 = fixed.plain_bytes_4 = OUTCALL_PLAIN_TEXT_MAX;
    uint32_t length = answered_build(&fixed);
    CHECK_EQ_U64(test, length, OUTCALL_ANSWERED_BYTES + OUTCALL_PLAIN_MAX * OUTCALL_PLAIN_TEXT_MAX);
    CHECK_EQ_I64(test, verdict(&outcall_answered_entry, length), EVCAT_VALID);
    fixed.plain_bytes_4 = OUTCALL_PLAIN_TEXT_MAX + 1;
    CHECK_EQ_I64(test, evcat_values(&outcall_answered_entry, payload, answered_build(&fixed)), EVCAT_OUT_OF_RANGE);
}

static void t_answered_plain_state_is_bounded_in_each_element(ctest_t *test) {
    outcall_answered fixed = plain_fixed();
    uint32_t length = answered_build(&fixed);
    for (size_t index = 0; index < OUTCALL_PLAIN_MAX; index++) {
        size_t offset = offsetof(outcall_answered, plain_state) + index;
        unsigned char kept = payload[offset];
        poke(offset, OUTCALL_PLAIN_STATE_MAX + 1);
        CHECK_EQ_I64(test, evcat_values(&outcall_answered_entry, payload, length), EVCAT_OUT_OF_RANGE);
        poke(offset, kept);
        CHECK_EQ_I64(test, evcat_values(&outcall_answered_entry, payload, length), EVCAT_VALID);
    }
}

static void t_answered_byte_fields_are_bounded(ctest_t *test) {
    outcall_answered fixed = answered_fixed(0);
    uint32_t length = answered_build(&fixed);
    expect_byte_range(test, &outcall_answered_entry, length, (byte_rule){offsetof(outcall_answered, in_blob), 1});
    poke(offsetof(outcall_answered, in_blob), 0);
    expect_byte_range(test, &outcall_answered_entry, length, (byte_rule){offsetof(outcall_answered, exchanged), 1});
    poke(offsetof(outcall_answered, exchanged), 0);
    expect_byte_range(test, &outcall_answered_entry, length, (byte_rule){offsetof(outcall_answered, plain_count), OUTCALL_PLAIN_MAX});
    poke(offsetof(outcall_answered, plain_count), 0);
    expect_byte_range(test, &outcall_answered_entry, length, (byte_rule){offsetof(outcall_answered, outcome), OUTCALL_DRIVER_OUTCOME_MAX});
}

static void t_answered_outcome_stops_at_the_drivers_nine(ctest_t *test) {
    outcall_answered fixed = answered_fixed(0);
    fixed.outcome = OUTCALL_OUTCOME_MAX;
    CHECK_EQ_I64(test, verdict(&outcall_answered_entry, answered_build(&fixed)), EVCAT_OUT_OF_RANGE);
}

static void t_answered_status_and_captured_are_bounded(ctest_t *test) {
    outcall_answered fixed = answered_fixed(0);
    fixed.status = OUTCALL_STATUS_MAX;
    fixed.captured = OUTCALL_CAPTURED_MAX;
    CHECK_EQ_I64(test, verdict(&outcall_answered_entry, answered_build(&fixed)), EVCAT_VALID);
    fixed.captured = OUTCALL_CAPTURED_MAX + 1;
    CHECK_EQ_I64(test, evcat_values(&outcall_answered_entry, payload, answered_build(&fixed)), EVCAT_OUT_OF_RANGE);
    fixed.captured = 0;
    fixed.status = OUTCALL_STATUS_MAX + 1;
    CHECK_EQ_I64(test, evcat_values(&outcall_answered_entry, payload, answered_build(&fixed)), EVCAT_OUT_OF_RANGE);
}

static void t_answered_body_bytes_above_the_tail_maximum_is_refused(ctest_t *test) {
    outcall_answered fixed = answered_fixed(OUTCALL_ANSWERED_TAIL_MAX + 1);
    uint32_t length = answered_build(&fixed);
    CHECK_EQ_I64(test, evcat_layout(&outcall_answered_entry, payload, length), EVCAT_LONG);
    CHECK_EQ_I64(test, evcat_values(&outcall_answered_entry, payload, length), EVCAT_OUT_OF_RANGE);
}

static void t_answered_unbounded_fields_take_any_value(ctest_t *test) {
    outcall_answered fixed = answered_fixed(0);
    fixed.go_seq = UINT64_MAX;
    fixed.retry_after_s = UINT32_MAX;
    for (size_t index = 0; index < OUTCALL_PLAIN_MAX; index++) fixed.plain_number[index] = UINT64_MAX - index;
    memset(fixed.blob_hash, 0xFF, sizeof fixed.blob_hash);
    CHECK_EQ_I64(test, verdict(&outcall_answered_entry, answered_build(&fixed)), EVCAT_VALID);
}

static void t_answered_reserved_bytes_must_be_zero(ctest_t *test) {
    outcall_answered fixed = answered_fixed(0);
    uint32_t length = answered_build(&fixed);
    expect_reserved_zero(test, &outcall_answered_entry, length, (span){offsetof(outcall_answered, reserved), OUTCALL_ANSWERED_RESERVED_BYTES});
}

CTEST_SUITE("outcall_answered",
            {"answered_at_its_minimum_is_valid_and_one_byte_short_is_short", t_answered_at_its_minimum_is_valid_and_one_byte_short_is_short},
            {"answered_at_its_maximum_size_is_valid_and_one_byte_over_is_long", t_answered_at_its_maximum_size_is_valid_and_one_byte_over_is_long},
            {"answered_with_a_tail_off_its_parts_is_refused", t_answered_with_a_tail_off_its_parts_is_refused},
            {"answered_with_plain_texts_is_valid_and_off_its_parts_is_refused", t_answered_with_plain_texts_is_valid_and_off_its_parts_is_refused},
            {"answered_with_every_plain_text_at_its_most_is_valid", t_answered_with_every_plain_text_at_its_most_is_valid},
            {"answered_plain_state_is_bounded_in_each_element", t_answered_plain_state_is_bounded_in_each_element},
            {"answered_byte_fields_are_bounded", t_answered_byte_fields_are_bounded},
            {"answered_outcome_stops_at_the_drivers_nine", t_answered_outcome_stops_at_the_drivers_nine},
            {"answered_status_and_captured_are_bounded", t_answered_status_and_captured_are_bounded},
            {"answered_body_bytes_above_the_tail_maximum_is_refused", t_answered_body_bytes_above_the_tail_maximum_is_refused},
            {"answered_unbounded_fields_take_any_value", t_answered_unbounded_fields_take_any_value},
            {"answered_reserved_bytes_must_be_zero", t_answered_reserved_bytes_must_be_zero})
