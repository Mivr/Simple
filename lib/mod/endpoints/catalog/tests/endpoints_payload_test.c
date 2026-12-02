#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/rt/evcat/evcat.h"

enum { PAYLOAD_CAP = ENDPOINTS_VERDICT_BYTES + 1 };

static unsigned char payload[PAYLOAD_CAP];

static endpoints_verdict fixed_make(void) {
    endpoints_verdict fixed = {.address = {.system = 2, .slot = 3},
                               .row_kind = DECLARE_ENDPOINT,
                               .verdict = ENDPOINTS_ACCEPTED,
                               .row = 7,
                               .generation = 90000};
    memset(fixed.hash, 0xAB, sizeof fixed.hash);
    return fixed;
}

static uint32_t verdict_store(const endpoints_verdict *fixed) {
    memset(payload, 0, sizeof payload);
    memcpy(payload, fixed, sizeof *fixed);
    return (uint32_t)sizeof *fixed;
}

static evcat_validity values_of(const endpoints_verdict *fixed) {
    uint32_t length = verdict_store(fixed);
    return evcat_values(&endpoints_verdict_entry, payload, length);
}

static void t_verdict_at_its_one_size_is_valid_and_one_byte_off_is_not(ctest_t *test) {
    endpoints_verdict fixed = fixed_make();
    uint32_t length = verdict_store(&fixed);
    CHECK_EQ_U64(test, length, ENDPOINTS_VERDICT_BYTES);
    CHECK_EQ_I64(test, evcat_layout(&endpoints_verdict_entry, payload, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(&endpoints_verdict_entry, payload, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&endpoints_verdict_entry, payload, length - 1), EVCAT_SHORT);
    CHECK_EQ_I64(test, evcat_layout(&endpoints_verdict_entry, payload, length + 1), EVCAT_LONG);
}

static void t_verdict_follows_its_range_from_accepted_to_malformed(ctest_t *test) {
    uint8_t verdicts[] = {0, ENDPOINTS_ACCEPTED, ENDPOINTS_NOT_FRONT, ENDPOINTS_SECOND_SERVER, ENDPOINTS_NAME_TAKEN,
                          ENDPOINTS_FULL, ENDPOINTS_MALFORMED, ENDPOINTS_MALFORMED + 1};
    evcat_validity want[] = {EVCAT_OUT_OF_RANGE, EVCAT_VALID, EVCAT_VALID, EVCAT_VALID, EVCAT_VALID,
                             EVCAT_VALID, EVCAT_VALID, EVCAT_OUT_OF_RANGE};
    for (size_t index = 0; index < sizeof want / sizeof want[0]; index++) {
        endpoints_verdict fixed = fixed_make();
        fixed.verdict = verdicts[index];
        CHECK_EQ_I64(test, values_of(&fixed), want[index]);
    }
}

static void t_verdict_address_outside_its_bounds_fails_the_value_check(ctest_t *test) {
    uint16_t systems[] = {0, CALL_SYSTEM_MAX + 1, CALL_SYSTEM_MAX, 1, 1, 1};
    uint16_t slots[] = {1, 1, CALL_SLOT_MAX, 0, CALL_SLOT_MAX + 1, 1};
    evcat_validity want[] = {EVCAT_OUT_OF_RANGE, EVCAT_OUT_OF_RANGE, EVCAT_VALID, EVCAT_OUT_OF_RANGE, EVCAT_OUT_OF_RANGE, EVCAT_VALID};
    for (size_t index = 0; index < sizeof want / sizeof want[0]; index++) {
        endpoints_verdict fixed = fixed_make();
        fixed.address.system = systems[index];
        fixed.address.slot = slots[index];
        CHECK_EQ_I64(test, values_of(&fixed), want[index]);
    }
}

static void t_verdict_row_kind_follows_its_range_from_tool_to_endpoint(ctest_t *test) {
    uint8_t kinds[] = {0, DECLARE_TOOL, DECLARE_ENDPOINT, DECLARE_ENDPOINT + 1};
    evcat_validity want[] = {EVCAT_OUT_OF_RANGE, EVCAT_VALID, EVCAT_VALID, EVCAT_OUT_OF_RANGE};
    for (size_t index = 0; index < sizeof want / sizeof want[0]; index++) {
        endpoints_verdict fixed = fixed_make();
        fixed.row_kind = kinds[index];
        CHECK_EQ_I64(test, values_of(&fixed), want[index]);
    }
}

static void t_verdict_row_follows_its_range_up_to_the_largest_table(ctest_t *test) {
    endpoints_verdict fixed = fixed_make();
    fixed.row = 0;
    CHECK_EQ_I64(test, values_of(&fixed), EVCAT_VALID);
    fixed.row = DECLARE_ROW_MAX;
    CHECK_EQ_I64(test, values_of(&fixed), EVCAT_VALID);
    fixed.row = DECLARE_ROW_MAX + 1;
    CHECK_EQ_I64(test, values_of(&fixed), EVCAT_OUT_OF_RANGE);
}

static void t_verdict_reserved_field_must_be_zero(ctest_t *test) {
    endpoints_verdict fixed = fixed_make();
    uint32_t length = verdict_store(&fixed);
    payload[offsetof(endpoints_verdict, reserved)] = 1;
    CHECK_EQ_I64(test, evcat_layout(&endpoints_verdict_entry, payload, length), EVCAT_NOT_ZERO);
}

static void t_verdict_generation_and_hash_accept_every_value(ctest_t *test) {
    endpoints_verdict fixed = fixed_make();
    fixed.generation = 0;
    memset(fixed.hash, 0, sizeof fixed.hash);
    CHECK_EQ_I64(test, values_of(&fixed), EVCAT_VALID);
    fixed.generation = UINT32_MAX;
    memset(fixed.hash, 0xFF, sizeof fixed.hash);
    CHECK_EQ_I64(test, values_of(&fixed), EVCAT_VALID);
}

CTEST_SUITE("endpoints_payload",
            {"verdict_one_size_valid_and_one_byte_off_is_not", t_verdict_at_its_one_size_is_valid_and_one_byte_off_is_not},
            {"verdict_follows_its_range_accepted_to_malformed", t_verdict_follows_its_range_from_accepted_to_malformed},
            {"verdict_address_outside_its_bounds_fails_values", t_verdict_address_outside_its_bounds_fails_the_value_check},
            {"verdict_row_kind_follows_its_range", t_verdict_row_kind_follows_its_range_from_tool_to_endpoint},
            {"verdict_row_follows_its_range_to_the_largest_table", t_verdict_row_follows_its_range_up_to_the_largest_table},
            {"verdict_reserved_field_must_be_zero", t_verdict_reserved_field_must_be_zero},
            {"verdict_generation_and_hash_accept_every_value", t_verdict_generation_and_hash_accept_every_value})
