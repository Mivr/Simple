#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/roll/catalog/roll_catalog.h"
#include "lib/rt/evcat/evcat.h"

static unsigned char payload[ROLL_PRESENT_BYTES + ROLL_PRESENT_LABEL_MAX + 1];

static uint32_t present_build(uint16_t system, uint16_t label_bytes, uint32_t tail_bytes) {
    roll_present fixed = {.starts = 1, .system = system, .base = 4096, .label_bytes = label_bytes};
    memset(payload, 0, sizeof payload);
    memcpy(payload, &fixed, sizeof fixed);
    return (uint32_t)sizeof fixed + tail_bytes;
}

static void t_present_with_empty_label_is_valid(ctest_t *test) {
    uint32_t length = present_build(1, 0, 0);
    CHECK_EQ_I64(test, evcat_layout(&roll_present_entry, payload, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(&roll_present_entry, payload, length), EVCAT_VALID);
}

static void t_present_with_label_of_thirty_two_is_valid(ctest_t *test) {
    uint32_t length = present_build(16, 32, 32);
    CHECK_EQ_I64(test, evcat_layout(&roll_present_entry, payload, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(&roll_present_entry, payload, length), EVCAT_VALID);
}

static void t_present_with_label_of_thirty_three_is_invalid_by_value(ctest_t *test) {
    uint32_t length = present_build(1, 33, 33);
    CHECK(test, evcat_layout(&roll_present_entry, payload, length) != EVCAT_VALID ||
                evcat_values(&roll_present_entry, payload, length) != EVCAT_VALID);
}

static void t_present_with_system_zero_or_seventeen_fails_the_value_check(ctest_t *test) {
    uint32_t length = present_build(0, 0, 0);
    CHECK_EQ_I64(test, evcat_layout(&roll_present_entry, payload, length), EVCAT_VALID);
    CHECK(test, evcat_values(&roll_present_entry, payload, length) != EVCAT_VALID);
    length = present_build(17, 0, 0);
    CHECK(test, evcat_values(&roll_present_entry, payload, length) != EVCAT_VALID);
}

static void t_present_tail_must_equal_label_bytes(ctest_t *test) {
    uint32_t length = present_build(1, 5, 4);
    CHECK(test, evcat_layout(&roll_present_entry, payload, length) != EVCAT_VALID);
    length = present_build(1, 5, 6);
    CHECK(test, evcat_layout(&roll_present_entry, payload, length) != EVCAT_VALID);
}

static void t_present_one_byte_short_of_the_fixed_part_is_short(ctest_t *test) {
    uint32_t length = present_build(1, 0, 0);
    CHECK_EQ_I64(test, evcat_layout(&roll_present_entry, payload, length - 1), EVCAT_SHORT);
    CHECK_EQ_I64(test, evcat_layout(&roll_present_entry, payload, 0), EVCAT_SHORT);
}

static void t_present_reserved_bytes_must_be_zero(ctest_t *test) {
    uint32_t length = present_build(1, 0, 0);
    for (size_t index = 0; index < sizeof(((roll_present *)0)->reserved); index++) {
        payload[offsetof(roll_present, reserved) + index] = 1;
        CHECK_EQ_I64(test, evcat_layout(&roll_present_entry, payload, length), EVCAT_NOT_ZERO);
        payload[offsetof(roll_present, reserved) + index] = 0;
    }
}

CTEST_SUITE("roll_payload",
            {"present_with_empty_label_is_valid", t_present_with_empty_label_is_valid},
            {"present_with_label_of_thirty_two_is_valid", t_present_with_label_of_thirty_two_is_valid},
            {"present_with_label_of_thirty_three_is_invalid_by_value", t_present_with_label_of_thirty_three_is_invalid_by_value},
            {"present_with_system_zero_or_seventeen_fails_the_value_check",
             t_present_with_system_zero_or_seventeen_fails_the_value_check},
            {"present_tail_must_equal_label_bytes", t_present_tail_must_equal_label_bytes},
            {"present_one_byte_short_of_the_fixed_part_is_short", t_present_one_byte_short_of_the_fixed_part_is_short},
            {"present_reserved_bytes_must_be_zero", t_present_reserved_bytes_must_be_zero})
