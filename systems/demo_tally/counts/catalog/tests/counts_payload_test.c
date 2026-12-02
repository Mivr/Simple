#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"

static unsigned char payload[COUNTS_ADD_BYTES + COUNTS_LABEL_MAX + 8];

static evcat_validity judge(const ev_entry *entry, const void *fixed, uint32_t fixed_bytes, uint32_t length) {
    evcat_validity layout;
    memset(payload, 0, sizeof payload);
    memcpy(payload, fixed, fixed_bytes);
    layout = evcat_layout(entry, payload, length);
    if (layout != EVCAT_VALID) return layout;
    return evcat_values(entry, payload, length);
}

static evcat_validity judge_add(uint32_t counter, int32_t amount, uint16_t label_bytes, uint32_t tail_bytes) {
    counts_add add = {.ticket = 1, .counter = counter, .amount = amount, .label_bytes = label_bytes};
    return judge(&counts_add_entry, &add, sizeof add, sizeof add + tail_bytes);
}

static evcat_validity judge_added(uint32_t counter, int64_t total) {
    counts_added added = {.ticket = 1, .total = total, .counter = counter};
    return judge(&counts_added_entry, &added, sizeof added, sizeof added);
}

static evcat_validity judge_refused(uint32_t counter, uint16_t reason) {
    counts_refused refused = {.ticket = 1, .counter = counter, .reason = reason};
    return judge(&counts_refused_entry, &refused, sizeof refused, sizeof refused);
}

static void t_add_counter_range_edges(ctest_t *test) {
    CHECK_EQ_I64(test, judge_add(0, 0, 0, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_add(1, 0, 0, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_add(1000, 0, 0, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_add(1001, 0, 0, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_add(UINT32_MAX, 0, 0, 0), EVCAT_OUT_OF_RANGE);
}

static void t_add_amount_range_edges(ctest_t *test) {
    CHECK_EQ_I64(test, judge_add(1, -1001, 0, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_add(1, -1000, 0, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_add(1, 0, 0, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_add(1, 1000, 0, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_add(1, 1001, 0, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_add(1, INT32_MIN, 0, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_add(1, INT32_MAX, 0, 0), EVCAT_OUT_OF_RANGE);
}

static void t_add_label_range_edges(ctest_t *test) {
    CHECK_EQ_I64(test, judge_add(1, 0, 0, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_add(1, 0, 1, 1), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_add(1, 0, 32, 32), EVCAT_VALID);
    CHECK(test, judge_add(1, 0, 33, 33) != EVCAT_VALID);
    CHECK(test, judge_add(1, 0, UINT16_MAX, 32) != EVCAT_VALID);
}

static void t_add_tail_must_equal_label_bytes(ctest_t *test) {
    CHECK_EQ_I64(test, judge_add(1, 0, 5, 4), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, judge_add(1, 0, 5, 6), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, judge_add(1, 0, 0, 1), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, judge_add(1, 0, 1, 0), EVCAT_TAIL_MISMATCH);
}

static void t_add_short_by_one_byte_is_short(ctest_t *test) {
    counts_add add = {.ticket = 1, .counter = 1};
    CHECK_EQ_I64(test, judge(&counts_add_entry, &add, sizeof add, sizeof add - 1), EVCAT_SHORT);
    CHECK_EQ_I64(test, judge(&counts_add_entry, &add, sizeof add, 0), EVCAT_SHORT);
}

static void t_add_reserved_bytes_must_be_zero(ctest_t *test) {
    counts_add add = {.ticket = 1, .counter = 1};
    for (uint32_t index = 0; index < sizeof add.reserved; index++) {
        add.reserved[index] = 1;
        CHECK_EQ_I64(test, judge(&counts_add_entry, &add, sizeof add, sizeof add), EVCAT_NOT_ZERO);
        add.reserved[index] = 0;
    }
}

static void t_added_total_range_edges(ctest_t *test) {
    CHECK_EQ_I64(test, judge_added(1, -5001), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_added(1, -5000), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_added(1, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_added(1, 5000), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_added(1, 5001), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_added(1, INT64_MIN), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_added(1, INT64_MAX), EVCAT_OUT_OF_RANGE);
}

static void t_added_counter_range_edges(ctest_t *test) {
    CHECK_EQ_I64(test, judge_added(0, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_added(1, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_added(64, 0), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_added(65, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_added(UINT32_MAX, 0), EVCAT_OUT_OF_RANGE);
}

static void t_added_length_and_reserved_are_checked(ctest_t *test) {
    counts_added added = {.ticket = 1, .total = 1, .counter = 1};
    CHECK_EQ_I64(test, judge(&counts_added_entry, &added, sizeof added, sizeof added - 1), EVCAT_SHORT);
    CHECK_EQ_I64(test, judge(&counts_added_entry, &added, sizeof added, sizeof added + 1), EVCAT_LONG);
    added.reserved = 1;
    CHECK_EQ_I64(test, judge(&counts_added_entry, &added, sizeof added, sizeof added), EVCAT_NOT_ZERO);
}

static void t_refused_reason_range_edges(ctest_t *test) {
    CHECK_EQ_I64(test, judge_refused(1, 0), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_refused(1, COUNTS_REFUSED_FULL), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_refused(1, COUNTS_REFUSED_UNKNOWN), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_refused(1, 3), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge_refused(1, UINT16_MAX), EVCAT_OUT_OF_RANGE);
}

static void t_refused_counter_has_no_range(ctest_t *test) {
    CHECK_EQ_I64(test, judge_refused(0, COUNTS_REFUSED_UNKNOWN), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_refused(65, COUNTS_REFUSED_UNKNOWN), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_refused(1001, COUNTS_REFUSED_UNKNOWN), EVCAT_VALID);
    CHECK_EQ_I64(test, judge_refused(UINT32_MAX, COUNTS_REFUSED_UNKNOWN), EVCAT_VALID);
}

static void t_refused_length_and_reserved_are_checked(ctest_t *test) {
    counts_refused refused = {.ticket = 1, .counter = 1, .reason = 1};
    CHECK_EQ_I64(test, judge(&counts_refused_entry, &refused, sizeof refused, sizeof refused - 1), EVCAT_SHORT);
    CHECK_EQ_I64(test, judge(&counts_refused_entry, &refused, sizeof refused, sizeof refused + 1), EVCAT_LONG);
    refused.reserved = 1;
    CHECK_EQ_I64(test, judge(&counts_refused_entry, &refused, sizeof refused, sizeof refused), EVCAT_NOT_ZERO);
}

CTEST_SUITE("counts_payload",
            {"add_counter_range_edges", t_add_counter_range_edges},
            {"add_amount_range_edges", t_add_amount_range_edges},
            {"add_label_range_edges", t_add_label_range_edges},
            {"add_tail_must_equal_label_bytes", t_add_tail_must_equal_label_bytes},
            {"add_short_by_one_byte_is_short", t_add_short_by_one_byte_is_short},
            {"add_reserved_bytes_must_be_zero", t_add_reserved_bytes_must_be_zero},
            {"added_total_range_edges", t_added_total_range_edges},
            {"added_counter_range_edges", t_added_counter_range_edges},
            {"added_length_and_reserved_are_checked", t_added_length_and_reserved_are_checked},
            {"refused_reason_range_edges", t_refused_reason_range_edges},
            {"refused_counter_has_no_range", t_refused_counter_has_no_range},
            {"refused_length_and_reserved_are_checked", t_refused_length_and_reserved_are_checked})
