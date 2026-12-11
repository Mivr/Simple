#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/outside/d1/catalog/d1_catalog.h"

static void check_row(ctest_t *test, const ev_field *row, const ev_field *want) {
    CHECK_EQ_STR(test, row->name, want->name);
    CHECK_EQ_I64(test, row->scalar, want->scalar);
    CHECK_EQ_I64(test, row->role, want->role);
    CHECK_EQ_U64(test, row->offset, want->offset);
    CHECK_EQ_U64(test, row->count, want->count);
    CHECK_EQ_I64(test, row->bounded, want->bounded);
    CHECK_EQ_I64(test, row->low, want->low);
    CHECK_EQ_I64(test, row->high, want->high);
}

static void check_entry(ctest_t *test, const ev_entry *entry, const char *name, uint32_t fixed) {
    CHECK_EQ_STR(test, entry->name, name);
    CHECK_EQ_U64(test, entry->fixed_bytes, fixed);
    CHECK_EQ_I64(test, entry->tail, EV_TAIL_NONE);
    CHECK_EQ_I64(test, entry->use, EV_CONSUMED);
}

static void check_rows(ctest_t *test, const ev_entry *entry, const ev_field *want, uint16_t count) {
    CHECK_EQ_U64(test, entry->field_count, count);
    for (uint16_t index = 0; index < count && index < entry->field_count; index++)
        check_row(test, &entry->fields[index], &want[index]);
}

static void t_started_rows_equal_the_struct(ctest_t *test) {
    const ev_field want[] = {
        {.name = "call", .scalar = EV_U32, .offset = 0, .count = 1},
        {.name = "operation", .scalar = EV_U16, .offset = 4, .count = 1, .bounded = true, .low = 1, .high = 7},
        {.name = "reserved", .scalar = EV_U16, .role = EV_RESERVED, .offset = 6, .count = 1},
        {.name = "arg", .scalar = EV_U8, .offset = 8, .count = 56}};
    check_entry(test, &d1_started_entry, "d1.started", 64);
    CHECK_EQ_I64(test, d1_started_entry.border, EV_EXTERNAL);
    check_rows(test, &d1_started_entry, want, 4);
}

static void t_ended_rows_equal_the_struct(ctest_t *test) {
    const ev_field want[] = {
        {.name = "call", .scalar = EV_U32, .offset = 0, .count = 1},
        {.name = "operation", .scalar = EV_U16, .offset = 4, .count = 1, .bounded = true, .low = 1, .high = 7},
        {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = 6, .count = 1},
        {.name = "outcome", .scalar = EV_U8, .offset = 7, .count = 1, .bounded = true, .low = 0, .high = 10},
        {.name = "http_status", .scalar = EV_U16, .offset = 8, .count = 1, .bounded = true, .low = 0, .high = 599},
        {.name = "retry_after_s", .scalar = EV_U16, .offset = 10, .count = 1, .bounded = true, .low = 0, .high = 3600},
        {.name = "commands", .scalar = EV_U32, .offset = 12, .count = 1},
        {.name = "done", .scalar = EV_U8, .offset = 16, .count = 48}};
    check_entry(test, &d1_ended_entry, "d1.ended", 64);
    CHECK_EQ_I64(test, d1_ended_entry.border, EV_EXTERNAL);
    check_rows(test, &d1_ended_entry, want, 8);
}

static void t_parse_next_rows_equal_the_struct(ctest_t *test) {
    const ev_field want[] = {
        {.name = "go_seq", .scalar = EV_U64, .offset = 0, .count = 1},
        {.name = "call", .scalar = EV_U32, .offset = 8, .count = 1},
        {.name = "operation", .scalar = EV_U16, .offset = 12, .count = 1, .bounded = true, .low = 1, .high = 5},
        {.name = "phase", .scalar = EV_U8, .offset = 14, .count = 1, .bounded = true, .low = 0, .high = 7},
        {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = 15, .count = 1},
        {.name = "offset", .scalar = EV_U32, .offset = 16, .count = 1, .bounded = true, .low = 0, .high = 1048576},
        {.name = "rows", .scalar = EV_U32, .offset = 20, .count = 1, .bounded = true, .low = 0, .high = 1048576},
        {.name = "hash", .scalar = EV_U8, .offset = 24, .count = 32},
        {.name = "arg", .scalar = EV_U8, .offset = 56, .count = 56},
        {.name = "done", .scalar = EV_U8, .offset = 112, .count = 48}};
    check_entry(test, &d1_parse_next_entry, "d1.parse_next", 160);
    CHECK_EQ_I64(test, d1_parse_next_entry.border, EV_INTERNAL);
    check_rows(test, &d1_parse_next_entry, want, 10);
}

static void t_pull_again_rows_equal_the_struct(ctest_t *test) {
    const ev_field want[] = {
        {.name = "operation", .scalar = EV_U16, .offset = 0, .count = 1, .bounded = true, .low = 1, .high = 5},
        {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = 2, .count = 6},
        {.name = "arg", .scalar = EV_U8, .offset = 8, .count = 56}};
    check_entry(test, &d1_pull_again_entry, "d1.pull_again", 64);
    CHECK_EQ_I64(test, d1_pull_again_entry.border, EV_INTERNAL);
    check_rows(test, &d1_pull_again_entry, want, 3);
}

static void t_unsure_rows_equal_the_struct(ctest_t *test) {
    const ev_field want[] = {
        {.name = "change", .scalar = EV_U32, .offset = 0, .count = 1},
        {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = 4, .count = 1}};
    check_entry(test, &d1_unsure_entry, "d1.unsure", 8);
    CHECK_EQ_I64(test, d1_unsure_entry.border, EV_INTERNAL);
    check_rows(test, &d1_unsure_entry, want, 2);
}

static void t_parse_slice_rows_equal_the_struct(ctest_t *test) {
    const ev_field want[] = {
        {.name = "go_seq", .scalar = EV_U64, .offset = 0, .count = 1},
        {.name = "hash", .scalar = EV_U8, .offset = 8, .count = 32},
        {.name = "offset", .scalar = EV_U32, .offset = 40, .count = 1, .bounded = true, .low = 0, .high = 1048576},
        {.name = "rows", .scalar = EV_U32, .offset = 44, .count = 1, .bounded = true, .low = 0, .high = 1048576},
        {.name = "phase", .scalar = EV_U8, .offset = 48, .count = 1, .bounded = true, .low = 0, .high = 7},
        {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = 49, .count = 7}};
    check_entry(test, &d1_parse_slice_entry, "d1.parse_slice", 56);
    CHECK_EQ_I64(test, d1_parse_slice_entry.border, EV_INTERNAL);
    check_rows(test, &d1_parse_slice_entry, want, 6);
}

static void t_brands_set_rows_equal_the_struct(ctest_t *test) {
    const ev_field want[] = {
        {.name = "count", .scalar = EV_U8, .role = EV_TAIL_COUNT, .offset = 0, .count = 1, .bounded = true, .low = 0,
         .high = 8},
        {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = 1, .count = 7}};
    const ev_field records[] = {
        {.name = "outside", .scalar = EV_U8, .offset = 0, .count = 16},
        {.name = "brand", .scalar = EV_U8, .offset = 16, .count = 1, .bounded = true, .low = 1, .high = 8},
        {.name = "name_bytes", .scalar = EV_U8, .offset = 17, .count = 1, .bounded = true, .low = 1, .high = 28},
        {.name = "url_bytes", .scalar = EV_U8, .offset = 18, .count = 1, .bounded = true, .low = 1, .high = 40},
        {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = 19, .count = 5},
        {.name = "name", .scalar = EV_CHAR, .offset = 24, .count = 28},
        {.name = "url", .scalar = EV_CHAR, .offset = 52, .count = 40},
        {.name = "reserved_tail", .scalar = EV_U8, .role = EV_RESERVED, .offset = 92, .count = 4}};
    CHECK_EQ_STR(test, d1_brands_set_entry.name, "d1.brands_set");
    CHECK_EQ_U64(test, d1_brands_set_entry.fixed_bytes, 8);
    CHECK_EQ_I64(test, d1_brands_set_entry.tail, EV_TAIL_RECORDS);
    CHECK_EQ_U64(test, d1_brands_set_entry.tail_max_bytes, 768);
    CHECK_EQ_U64(test, d1_brands_set_entry.tail_record_bytes, 96);
    CHECK_EQ_I64(test, d1_brands_set_entry.border, EV_INTERNAL);
    check_rows(test, &d1_brands_set_entry, want, 2);
    CHECK_EQ_U64(test, d1_brands_set_entry.tail_field_count, 8);
    for (uint16_t index = 0; index < 8 && index < d1_brands_set_entry.tail_field_count; index++)
        check_row(test, &d1_brands_set_entry.tail_fields[index], &records[index]);
}

static void t_status_records_cross_the_border_and_the_rest_do_not(ctest_t *test) {
    const ev_entry *const status[] = {&d1_started_entry, &d1_ended_entry};
    const ev_entry *const inside[] = {&d1_parse_next_entry, &d1_pull_again_entry, &d1_unsure_entry,
                                      &d1_parse_slice_entry, &d1_brands_set_entry};
    for (size_t index = 0; index < 2; index++) CHECK_EQ_I64(test, status[index]->border, EV_EXTERNAL);
    for (size_t index = 0; index < 5; index++) CHECK_EQ_I64(test, inside[index]->border, EV_INTERNAL);
}

static void t_no_own_record_holds_a_time_or_a_secret(ctest_t *test) {
    for (size_t index = 0; index < D1_OWN_COUNT; index++) {
        const ev_entry *entry = d1_catalog.entries[index];
        for (uint16_t row = 0; row < entry->field_count; row++) {
            CHECK(test, entry->fields[row].scalar != EV_I64);
            CHECK(test, strstr(entry->fields[row].name, "_utc") == NULL);
            CHECK(test, strstr(entry->fields[row].name, "session") == NULL);
            CHECK(test, strstr(entry->fields[row].name, "secret") == NULL);
        }
    }
}

CTEST_SUITE("d1_rows",
            {"started_rows_equal_the_struct", t_started_rows_equal_the_struct},
            {"ended_rows_equal_the_struct", t_ended_rows_equal_the_struct},
            {"parse_next_rows_equal_the_struct", t_parse_next_rows_equal_the_struct},
            {"pull_again_rows_equal_the_struct", t_pull_again_rows_equal_the_struct},
            {"unsure_rows_equal_the_struct", t_unsure_rows_equal_the_struct},
            {"parse_slice_rows_equal_the_struct", t_parse_slice_rows_equal_the_struct},
            {"brands_set_rows_equal_the_struct", t_brands_set_rows_equal_the_struct},
            {"status_records_cross_the_border_and_the_rest_do_not", t_status_records_cross_the_border_and_the_rest_do_not},
            {"no_own_record_holds_a_time_or_a_secret", t_no_own_record_holds_a_time_or_a_secret})
