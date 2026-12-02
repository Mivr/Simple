#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/rt/evcat/evcat.h"

enum { PAYLOAD_CAP = 32768 + 48 + 1 };

static unsigned char payload[PAYLOAD_CAP];

static declare_row fixed_make(uint32_t wire_bytes) {
    declare_row fixed = {.address = {.system = 2, .slot = 3},
                         .row_kind = DECLARE_ACTION,
                         .row = 7,
                         .wire_bytes = wire_bytes};
    memset(fixed.hash, 0xAB, sizeof fixed.hash);
    return fixed;
}

static uint32_t row_store(const declare_row *fixed) {
    memset(payload, 0, sizeof payload);
    memcpy(payload, fixed, sizeof *fixed);
    memset(payload + sizeof *fixed, 'x', fixed->wire_bytes);
    return (uint32_t)sizeof *fixed + fixed->wire_bytes;
}

static uint32_t row_build(uint32_t wire_bytes) {
    declare_row fixed = fixed_make(wire_bytes);
    return row_store(&fixed);
}

static evcat_validity values_of(const declare_row *fixed) {
    uint32_t length = row_store(fixed);
    return evcat_values(&declare_row_entry, payload, length);
}

static void t_row_at_its_minimum_size_is_valid_and_one_byte_short_is_short(ctest_t *test) {
    uint32_t length = row_build(0);
    CHECK_EQ_U64(test, length, DECLARE_ROW_BYTES);
    CHECK_EQ_I64(test, evcat_layout(&declare_row_entry, payload, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(&declare_row_entry, payload, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&declare_row_entry, payload, length - 1), EVCAT_SHORT);
}

static void t_row_at_its_maximum_size_is_valid_and_one_byte_over_is_long(ctest_t *test) {
    uint32_t length = row_build(DECLARE_WIRE_MAX);
    CHECK_EQ_U64(test, length, DECLARE_ROW_BYTES + DECLARE_WIRE_MAX);
    CHECK_EQ_I64(test, evcat_layout(&declare_row_entry, payload, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(&declare_row_entry, payload, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&declare_row_entry, payload, length + 1), EVCAT_LONG);
}

static void t_row_with_a_tail_longer_or_shorter_than_wire_bytes_is_refused(ctest_t *test) {
    uint32_t length = row_build(100);
    CHECK_EQ_I64(test, evcat_layout(&declare_row_entry, payload, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&declare_row_entry, payload, length + 1), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, evcat_layout(&declare_row_entry, payload, length - 1), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, evcat_layout(&declare_row_entry, payload, DECLARE_ROW_BYTES), EVCAT_TAIL_MISMATCH);
}

static void t_row_with_wire_bytes_above_its_bound_fails_the_value_check(ctest_t *test) {
    declare_row fixed = fixed_make(DECLARE_WIRE_MAX + 1);
    memset(payload, 0, sizeof payload);
    memcpy(payload, &fixed, sizeof fixed);
    CHECK_EQ_I64(test, evcat_values(&declare_row_entry, payload, DECLARE_ROW_BYTES), EVCAT_OUT_OF_RANGE);
}

static void t_row_address_outside_its_bounds_fails_the_value_check(ctest_t *test) {
    uint16_t systems[] = {0, CALL_SYSTEM_MAX + 1, CALL_SYSTEM_MAX, 1, 1, 1};
    uint16_t slots[] = {1, 1, CALL_SLOT_MAX, 0, CALL_SLOT_MAX + 1, 1};
    evcat_validity want[] = {EVCAT_OUT_OF_RANGE, EVCAT_OUT_OF_RANGE, EVCAT_VALID, EVCAT_OUT_OF_RANGE, EVCAT_OUT_OF_RANGE, EVCAT_VALID};
    for (size_t index = 0; index < sizeof want / sizeof want[0]; index++) {
        declare_row fixed = fixed_make(0);
        fixed.address.system = systems[index];
        fixed.address.slot = slots[index];
        CHECK_EQ_I64(test, values_of(&fixed), want[index]);
    }
}

static void t_row_kind_follows_its_range_from_tool_to_endpoint(ctest_t *test) {
    uint8_t kinds[] = {0, DECLARE_TOOL, DECLARE_FAMILY, DECLARE_ACTION, DECLARE_SERVER, DECLARE_ENDPOINT, DECLARE_ENDPOINT + 1};
    evcat_validity want[] = {EVCAT_OUT_OF_RANGE, EVCAT_VALID, EVCAT_VALID, EVCAT_VALID, EVCAT_VALID, EVCAT_VALID, EVCAT_OUT_OF_RANGE};
    for (size_t index = 0; index < sizeof want / sizeof want[0]; index++) {
        declare_row fixed = fixed_make(0);
        fixed.row_kind = kinds[index];
        CHECK_EQ_I64(test, values_of(&fixed), want[index]);
    }
}

static void t_row_index_follows_its_range_up_to_the_largest_table(ctest_t *test) {
    declare_row fixed = fixed_make(0);
    fixed.row = 0;
    CHECK_EQ_I64(test, values_of(&fixed), EVCAT_VALID);
    fixed.row = DECLARE_ROW_MAX;
    CHECK_EQ_I64(test, values_of(&fixed), EVCAT_VALID);
    fixed.row = DECLARE_ROW_MAX + 1;
    CHECK_EQ_I64(test, values_of(&fixed), EVCAT_OUT_OF_RANGE);
}

static void t_row_reserved_fields_must_be_zero(ctest_t *test) {
    uint32_t length = row_build(0);
    payload[offsetof(declare_row, reserved)] = 1;
    CHECK_EQ_I64(test, evcat_layout(&declare_row_entry, payload, length), EVCAT_NOT_ZERO);
    payload[offsetof(declare_row, reserved)] = 0;
    payload[offsetof(declare_row, reserved_wire)] = 1;
    CHECK_EQ_I64(test, evcat_layout(&declare_row_entry, payload, length), EVCAT_NOT_ZERO);
}

static void t_row_hash_accepts_every_value(ctest_t *test) {
    declare_row fixed = fixed_make(0);
    memset(fixed.hash, 0, sizeof fixed.hash);
    CHECK_EQ_I64(test, values_of(&fixed), EVCAT_VALID);
    memset(fixed.hash, 0xFF, sizeof fixed.hash);
    CHECK_EQ_I64(test, values_of(&fixed), EVCAT_VALID);
}

CTEST_SUITE("declare_payload",
            {"row_minimum_is_valid_and_one_byte_short_is_short", t_row_at_its_minimum_size_is_valid_and_one_byte_short_is_short},
            {"row_maximum_is_valid_and_one_byte_over_is_long", t_row_at_its_maximum_size_is_valid_and_one_byte_over_is_long},
            {"row_tail_longer_or_shorter_than_wire_bytes_is_refused", t_row_with_a_tail_longer_or_shorter_than_wire_bytes_is_refused},
            {"row_wire_bytes_above_its_bound_fails_values", t_row_with_wire_bytes_above_its_bound_fails_the_value_check},
            {"row_address_outside_its_bounds_fails_values", t_row_address_outside_its_bounds_fails_the_value_check},
            {"row_kind_follows_its_range_from_tool_to_endpoint", t_row_kind_follows_its_range_from_tool_to_endpoint},
            {"row_index_follows_its_range_up_to_the_largest_table", t_row_index_follows_its_range_up_to_the_largest_table},
            {"row_reserved_fields_must_be_zero", t_row_reserved_fields_must_be_zero},
            {"row_hash_accepts_every_value", t_row_hash_accepts_every_value})
