#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/roll/catalog/roll_catalog.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"

static void check_row(ctest_t *test, const ev_entry *entry, uint32_t index, const ev_field *expected) {
    const ev_field *row = &entry->fields[index];
    CHECK_EQ_STR(test, row->name, expected->name);
    CHECK_EQ_I64(test, row->scalar, expected->scalar);
    CHECK_EQ_I64(test, row->role, expected->role);
    CHECK_EQ_U64(test, row->offset, expected->offset);
    CHECK_EQ_U64(test, row->count, expected->count);
    CHECK_EQ_I64(test, row->bounded, expected->bounded);
    CHECK_EQ_I64(test, row->low, expected->low);
    CHECK_EQ_I64(test, row->high, expected->high);
}

static void check_entry(ctest_t *test, const ev_entry *entry, const char *name, uint32_t fixed) {
    CHECK_EQ_STR(test, entry->name, name);
    CHECK_EQ_I64(test, entry->border, EV_EXTERNAL);
    CHECK_EQ_I64(test, entry->use, EV_CONSUMED);
    CHECK_EQ_U64(test, entry->fixed_bytes, fixed);
}

static void t_add_rows_equal_the_struct(ctest_t *test) {
    const ev_field expected[] = {
        {.name = "ticket", .scalar = EV_U64, .offset = offsetof(counts_add, ticket), .count = 1},
        {.name = "counter", .scalar = EV_U32, .offset = offsetof(counts_add, counter), .count = 1,
         .bounded = true, .low = 1, .high = 1000},
        {.name = "amount", .scalar = EV_I32, .offset = offsetof(counts_add, amount), .count = 1,
         .bounded = true, .low = -1000, .high = 1000},
        {.name = "label_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(counts_add, label_bytes),
         .count = 1, .bounded = true, .low = 0, .high = 32},
        {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(counts_add, reserved), .count = 6},
    };
    check_entry(test, &counts_add_entry, "counts.add", 24);
    CHECK_EQ_U64(test, counts_add_entry.field_count, 5);
    for (uint32_t index = 0; index < 5; index++) check_row(test, &counts_add_entry, index, &expected[index]);
}

static void t_added_rows_equal_the_struct(ctest_t *test) {
    const ev_field expected[] = {
        {.name = "ticket", .scalar = EV_U64, .offset = offsetof(counts_added, ticket), .count = 1},
        {.name = "total", .scalar = EV_I64, .offset = offsetof(counts_added, total), .count = 1,
         .bounded = true, .low = -5000, .high = 5000},
        {.name = "counter", .scalar = EV_U32, .offset = offsetof(counts_added, counter), .count = 1,
         .bounded = true, .low = 1, .high = 64},
        {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(counts_added, reserved),
         .count = 1},
    };
    check_entry(test, &counts_added_entry, "counts.added", 24);
    CHECK_EQ_U64(test, counts_added_entry.field_count, 4);
    for (uint32_t index = 0; index < 4; index++) check_row(test, &counts_added_entry, index, &expected[index]);
}

static void t_refused_rows_equal_the_struct(ctest_t *test) {
    const ev_field expected[] = {
        {.name = "ticket", .scalar = EV_U64, .offset = offsetof(counts_refused, ticket), .count = 1},
        {.name = "counter", .scalar = EV_U32, .offset = offsetof(counts_refused, counter), .count = 1},
        {.name = "reason", .scalar = EV_U16, .offset = offsetof(counts_refused, reason), .count = 1,
         .bounded = true, .low = 1, .high = 2},
        {.name = "reserved", .scalar = EV_U16, .role = EV_RESERVED, .offset = offsetof(counts_refused, reserved),
         .count = 1},
    };
    check_entry(test, &counts_refused_entry, "counts.refused", 16);
    CHECK_EQ_U64(test, counts_refused_entry.field_count, 4);
    for (uint32_t index = 0; index < 4; index++) check_row(test, &counts_refused_entry, index, &expected[index]);
}

static void t_only_add_has_a_text_tail_of_thirty_two(ctest_t *test) {
    CHECK_EQ_I64(test, counts_add_entry.tail, EV_TAIL_TEXT);
    CHECK_EQ_U64(test, counts_add_entry.tail_max_bytes, 32);
    CHECK_EQ_I64(test, counts_added_entry.tail, EV_TAIL_NONE);
    CHECK_EQ_U64(test, counts_added_entry.tail_max_bytes, 0);
    CHECK_EQ_I64(test, counts_refused_entry.tail, EV_TAIL_NONE);
    CHECK_EQ_U64(test, counts_refused_entry.tail_max_bytes, 0);
}

static void t_struct_layout_has_no_padding(ctest_t *test) {
    CHECK_EQ_U64(test, offsetof(counts_add, counter), 8);
    CHECK_EQ_U64(test, offsetof(counts_add, amount), 12);
    CHECK_EQ_U64(test, offsetof(counts_add, label_bytes), 16);
    CHECK_EQ_U64(test, offsetof(counts_add, reserved), 18);
    CHECK_EQ_U64(test, offsetof(counts_added, total), 8);
    CHECK_EQ_U64(test, offsetof(counts_added, counter), 16);
    CHECK_EQ_U64(test, offsetof(counts_added, reserved), 20);
    CHECK_EQ_U64(test, offsetof(counts_refused, counter), 8);
    CHECK_EQ_U64(test, offsetof(counts_refused, reason), 12);
    CHECK_EQ_U64(test, offsetof(counts_refused, reserved), 14);
}

static void t_largest_payloads_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, evcat_payload_max(&counts_add_entry), 56);
    CHECK_EQ_U64(test, evcat_payload_max(&counts_added_entry), 24);
    CHECK_EQ_U64(test, evcat_payload_max(&counts_refused_entry), 16);
}

static void t_constants_hold_their_values(ctest_t *test) {
    CHECK_EQ_U64(test, COUNTS_SCOPE, 1);
    CHECK_EQ_U64(test, COUNTS_COUNTERS, 64);
    CHECK_EQ_U64(test, COUNTS_COUNTER_MAX, 1000);
    CHECK_EQ_U64(test, COUNTS_LABEL_MAX, 32);
    CHECK_EQ_U64(test, COUNTS_AMOUNT_LIMIT, 1000);
    CHECK_EQ_U64(test, COUNTS_TOTAL_LIMIT, 5000);
    CHECK_EQ_U64(test, COUNTS_REFUSED_FULL, 1);
    CHECK_EQ_U64(test, COUNTS_REFUSED_UNKNOWN, 2);
}

CTEST_SUITE("counts_rows",
            {"add_rows_equal_the_struct", t_add_rows_equal_the_struct},
            {"added_rows_equal_the_struct", t_added_rows_equal_the_struct},
            {"refused_rows_equal_the_struct", t_refused_rows_equal_the_struct},
            {"only_add_has_a_text_tail_of_thirty_two", t_only_add_has_a_text_tail_of_thirty_two},
            {"struct_layout_has_no_padding", t_struct_layout_has_no_padding},
            {"largest_payloads_are_pinned", t_largest_payloads_are_pinned},
            {"constants_hold_their_values", t_constants_hold_their_values})
