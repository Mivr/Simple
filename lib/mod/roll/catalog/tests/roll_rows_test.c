#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/roll/catalog/roll_catalog.h"
#include "lib/rt/evcat/evcat.h"

static void check_row(ctest_t *test, uint32_t index, const ev_field *expected) {
    const ev_field *row = &roll_present_entry.fields[index];
    CHECK_EQ_STR(test, row->name, expected->name);
    CHECK_EQ_I64(test, row->scalar, expected->scalar);
    CHECK_EQ_I64(test, row->role, expected->role);
    CHECK_EQ_U64(test, row->offset, expected->offset);
    CHECK_EQ_U64(test, row->count, 1);
}

static void t_present_rows_equal_the_struct(ctest_t *test) {
    const ev_field expected[] = {
        {.name = "starts", .scalar = EV_U64, .role = EV_PLAIN, .offset = offsetof(roll_present, starts)},
        {.name = "system", .scalar = EV_U16, .role = EV_PLAIN, .offset = offsetof(roll_present, system)},
        {.name = "base", .scalar = EV_U16, .role = EV_PLAIN, .offset = offsetof(roll_present, base)},
        {.name = "label_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(roll_present, label_bytes)},
        {.name = "reserved", .scalar = EV_U16, .role = EV_RESERVED, .offset = offsetof(roll_present, reserved)},
    };
    CHECK_EQ_U64(test, roll_present_entry.field_count, 5);
    for (uint32_t index = 0; index < 5; index++) check_row(test, index, &expected[index]);
}

static void t_present_ranges_are_system_one_to_sixteen_and_label_to_thirty_two(ctest_t *test) {
    const ev_field *rows = roll_present_entry.fields;
    CHECK(test, !rows[0].bounded);
    CHECK(test, rows[1].bounded);
    CHECK_EQ_I64(test, rows[1].low, 1);
    CHECK_EQ_I64(test, rows[1].high, 16);
    CHECK(test, !rows[2].bounded);
    CHECK(test, rows[3].bounded);
    CHECK_EQ_I64(test, rows[3].low, 0);
    CHECK_EQ_I64(test, rows[3].high, 32);
    CHECK(test, !rows[4].bounded);
}

static void t_present_fields_sit_at_their_planned_offsets(ctest_t *test) {
    CHECK_EQ_U64(test, offsetof(roll_present, starts), 0);
    CHECK_EQ_U64(test, offsetof(roll_present, system), 8);
    CHECK_EQ_U64(test, offsetof(roll_present, base), 10);
    CHECK_EQ_U64(test, offsetof(roll_present, label_bytes), 12);
    CHECK_EQ_U64(test, offsetof(roll_present, reserved), 14);
}

static void t_present_entry_carries_its_fixed_size_tail_border_and_use(ctest_t *test) {
    CHECK_EQ_STR(test, roll_present_entry.name, "roll.present");
    CHECK_EQ_I64(test, roll_present_entry.border, EV_EXTERNAL);
    CHECK_EQ_I64(test, roll_present_entry.use, EV_CONSUMED);
    CHECK_EQ_U64(test, roll_present_entry.fixed_bytes, 16);
    CHECK_EQ_I64(test, roll_present_entry.tail, EV_TAIL_TEXT);
    CHECK_EQ_U64(test, roll_present_entry.tail_max_bytes, 32);
    CHECK_EQ_U64(test, roll_present_entry.tail_record_bytes, 0);
    CHECK_EQ_U64(test, roll_present_entry.tail_field_count, 0);
}

static void t_present_largest_payload_is_fixed_part_plus_thirty_two(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_U64(test, evcat_payload_max(&roll_present_entry), 48);
    CHECK_EQ_I64(test, evcat_entry_check(&roll_present_entry, &report), EVCAT_OK);
}

CTEST_SUITE("roll_rows",
            {"present_rows_equal_the_struct", t_present_rows_equal_the_struct},
            {"present_ranges_are_system_one_to_sixteen_and_label_to_thirty_two",
             t_present_ranges_are_system_one_to_sixteen_and_label_to_thirty_two},
            {"present_fields_sit_at_their_planned_offsets", t_present_fields_sit_at_their_planned_offsets},
            {"present_entry_carries_its_fixed_size_tail_border_and_use",
             t_present_entry_carries_its_fixed_size_tail_border_and_use},
            {"present_largest_payload_is_fixed_part_plus_thirty_two", t_present_largest_payload_is_fixed_part_plus_thirty_two})
