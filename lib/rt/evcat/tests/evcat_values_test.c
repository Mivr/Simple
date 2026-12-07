#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evcat/tests/fixtures/fixtures.h"
#include "lib/rt/evcat/tests/kit.h"
#include "lib/rt/evdecl/evdecl.h"

enum { WIDE_FIXED = 24, WIDE_RECORD = 8, WIDE_RECORDS = 2, PAYLOAD_CAP = 64 };

typedef struct wide_values {
    uint64_t big;
    uint32_t full;
    int16_t small;
    uint8_t grid[2];
    uint32_t count;
    uint32_t reserved;
} wide_values;

typedef struct wide_record {
    int32_t level;
    uint32_t reserved;
} wide_record;

_Static_assert(sizeof(wide_values) == WIDE_FIXED, "the wide fixture is 24 bytes");

static unsigned char payload[PAYLOAD_CAP];

static uint32_t wide_payload(const wide_values *fixed, int32_t first_level, int32_t second_level) {
    wide_record first = {.level = first_level};
    wide_record second = {.level = second_level};
    memcpy(payload, fixed, sizeof *fixed);
    memcpy(payload + WIDE_FIXED, &first, sizeof first);
    memcpy(payload + WIDE_FIXED + WIDE_RECORD, &second, sizeof second);
    return WIDE_FIXED + WIDE_RECORDS * WIDE_RECORD;
}

static wide_values wide_base(void) {
    wide_values fixed = {.big = 5, .full = UINT32_MAX, .small = -5, .grid = {1, 3}, .count = WIDE_RECORDS};
    return fixed;
}

static evcat_validity wide_check(const wide_values *fixed, int32_t first_level, int32_t second_level) {
    uint32_t len = wide_payload(fixed, first_level, second_level);
    evcat_validity layout = evcat_layout(kit_wide_entry(), payload, len);
    if (layout != EVCAT_VALID) return layout;
    return evcat_values(kit_wide_entry(), payload, len);
}

static void t_valid_at_every_bound(ctest_t *test) {
    wide_values fixed = wide_base();
    CHECK_EQ_I64(test, evcat_entry_check(kit_wide_entry(), NULL), EVCAT_OK);
    CHECK_EQ_I64(test, wide_check(&fixed, -1, 1), EVCAT_VALID);
    fixed.big = INT64_MAX;
    fixed.small = 5;
    fixed.full = 0;
    CHECK_EQ_I64(test, wide_check(&fixed, 1, -1), EVCAT_VALID);
}

static void t_unsigned_bounds_compared_as_unsigned(ctest_t *test) {
    wide_values fixed = wide_base();
    fixed.full = 0x80000000u;
    CHECK_EQ_I64(test, wide_check(&fixed, 0, 0), EVCAT_VALID);
    fixed.big = (uint64_t)INT64_MAX + 1;
    CHECK_EQ_I64(test, wide_check(&fixed, 0, 0), EVCAT_OUT_OF_RANGE);
    fixed.big = UINT64_MAX;
    CHECK_EQ_I64(test, wide_check(&fixed, 0, 0), EVCAT_OUT_OF_RANGE);
}

static void t_out_of_range_signed_fixed_field(ctest_t *test) {
    wide_values fixed = wide_base();
    fixed.small = 6;
    CHECK_EQ_I64(test, wide_check(&fixed, 0, 0), EVCAT_OUT_OF_RANGE);
    fixed.small = -6;
    CHECK_EQ_I64(test, wide_check(&fixed, 0, 0), EVCAT_OUT_OF_RANGE);
    fixed.small = INT16_MIN;
    CHECK_EQ_I64(test, wide_check(&fixed, 0, 0), EVCAT_OUT_OF_RANGE);
}

static void t_out_of_range_in_any_array_element(ctest_t *test) {
    wide_values fixed = wide_base();
    fixed.grid[1] = 4;
    CHECK_EQ_I64(test, wide_check(&fixed, 0, 0), EVCAT_OUT_OF_RANGE);
    fixed.grid[1] = 2;
    fixed.grid[0] = 0;
    CHECK_EQ_I64(test, wide_check(&fixed, 0, 0), EVCAT_OUT_OF_RANGE);
}

static void t_out_of_range_in_any_tail_record(ctest_t *test) {
    wide_values fixed = wide_base();
    CHECK_EQ_I64(test, wide_check(&fixed, 0, 2), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, wide_check(&fixed, -2, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, wide_check(&fixed, INT32_MIN, 0), EVCAT_OUT_OF_RANGE);
}

static void t_values_of_fixture_entries(ctest_t *test) {
    counts_add add = {.ticket = UINT64_MAX, .counter = 1000, .amount = -1000, .label_bytes = 32};
    counts_refused refused = {.counter = UINT32_MAX, .reason = 2};
    CHECK_EQ_I64(test, evcat_values(&evcat_counts_add_entry, (const unsigned char *)&add, sizeof add), EVCAT_VALID);
    add.amount = -1001;
    CHECK_EQ_I64(test, evcat_values(&evcat_counts_add_entry, (const unsigned char *)&add, sizeof add), EVCAT_OUT_OF_RANGE);
    add.amount = 0;
    add.label_bytes = 33;
    CHECK_EQ_I64(test, evcat_values(&evcat_counts_add_entry, (const unsigned char *)&add, sizeof add), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, evcat_values(&evcat_counts_refused_entry, (const unsigned char *)&refused, sizeof refused),
                 EVCAT_VALID);
    refused.reason = 3;
    CHECK_EQ_I64(test, evcat_values(&evcat_counts_refused_entry, (const unsigned char *)&refused, sizeof refused),
                 EVCAT_OUT_OF_RANGE);
}

static void t_values_short_without_entry_or_bytes(ctest_t *test) {
    counts_added added = {.counter = 1};
    CHECK_EQ_I64(test, evcat_values(NULL, payload, 24), EVCAT_SHORT);
    CHECK_EQ_I64(test, evcat_values(&evcat_counts_added_entry, NULL, 24), EVCAT_SHORT);
    CHECK_EQ_I64(test, evcat_values(&evcat_counts_added_entry, (const unsigned char *)&added, 23), EVCAT_SHORT);
    CHECK_EQ_I64(test, evcat_values(&evcat_counts_added_entry, (const unsigned char *)&added, 24), EVCAT_VALID);
}

CTEST_SUITE("evcat_values",
            {"valid_at_every_bound", t_valid_at_every_bound},
            {"unsigned_bounds_compared_as_unsigned", t_unsigned_bounds_compared_as_unsigned},
            {"out_of_range_signed_fixed_field", t_out_of_range_signed_fixed_field},
            {"out_of_range_in_any_array_element", t_out_of_range_in_any_array_element},
            {"out_of_range_in_any_tail_record", t_out_of_range_in_any_tail_record},
            {"values_of_fixture_entries", t_values_of_fixture_entries},
            {"values_short_without_entry_or_bytes", t_values_short_without_entry_or_bytes})
