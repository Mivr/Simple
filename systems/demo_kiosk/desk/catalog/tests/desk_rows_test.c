#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/roll/catalog/roll_catalog.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/demo_kiosk/desk/catalog/desk_catalog.h"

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
    CHECK_EQ_I64(test, entry->border, EV_INTERNAL);
    CHECK_EQ_I64(test, entry->use, EV_CONSUMED);
    CHECK_EQ_U64(test, entry->fixed_bytes, fixed);
}

static void t_ask_rows_equal_the_struct(ctest_t *test) {
    const ev_field expected[] = {
        {.name = "request", .scalar = EV_U32, .offset = offsetof(desk_ask, request), .count = 1,
         .bounded = true, .low = 0, .high = 255},
        {.name = "counter", .scalar = EV_U32, .offset = offsetof(desk_ask, counter), .count = 1},
        {.name = "amount", .scalar = EV_I32, .offset = offsetof(desk_ask, amount), .count = 1},
        {.name = "label_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(desk_ask, label_bytes),
         .count = 1, .bounded = true, .low = 0, .high = 32},
        {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(desk_ask, reserved), .count = 2},
    };
    check_entry(test, &desk_ask_entry, "desk.ask", 16);
    CHECK_EQ_U64(test, desk_ask_entry.field_count, 5);
    for (uint32_t index = 0; index < 5; index++) check_row(test, &desk_ask_entry, index, &expected[index]);
}

static void t_waiting_rows_equal_the_struct(ctest_t *test) {
    const ev_field expected[] = {
        {.name = "request", .scalar = EV_U32, .offset = offsetof(desk_waiting, request), .count = 1,
         .bounded = true, .low = 0, .high = 255},
        {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(desk_waiting, reserved),
         .count = 1},
    };
    check_entry(test, &desk_waiting_entry, "desk.waiting", 8);
    CHECK_EQ_U64(test, desk_waiting_entry.field_count, 2);
    for (uint32_t index = 0; index < 2; index++) check_row(test, &desk_waiting_entry, index, &expected[index]);
}

static void t_answer_rows_equal_the_struct(ctest_t *test) {
    const ev_field expected[] = {
        {.name = "total", .scalar = EV_I64, .offset = offsetof(desk_answer, total), .count = 1},
        {.name = "counter", .scalar = EV_U32, .offset = offsetof(desk_answer, counter), .count = 1},
        {.name = "request", .scalar = EV_U32, .offset = offsetof(desk_answer, request), .count = 1,
         .bounded = true, .low = 0, .high = 255},
        {.name = "outcome", .scalar = EV_U16, .offset = offsetof(desk_answer, outcome), .count = 1,
         .bounded = true, .low = 1, .high = 6},
        {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(desk_answer, reserved),
         .count = 6},
    };
    check_entry(test, &desk_answer_entry, "desk.answer", 24);
    CHECK_EQ_U64(test, desk_answer_entry.field_count, 5);
    for (uint32_t index = 0; index < 5; index++) check_row(test, &desk_answer_entry, index, &expected[index]);
}

static void t_only_ask_has_a_text_tail_of_thirty_two(ctest_t *test) {
    CHECK_EQ_I64(test, desk_ask_entry.tail, EV_TAIL_TEXT);
    CHECK_EQ_U64(test, desk_ask_entry.tail_max_bytes, 32);
    CHECK_EQ_I64(test, desk_waiting_entry.tail, EV_TAIL_NONE);
    CHECK_EQ_U64(test, desk_waiting_entry.tail_max_bytes, 0);
    CHECK_EQ_I64(test, desk_answer_entry.tail, EV_TAIL_NONE);
    CHECK_EQ_U64(test, desk_answer_entry.tail_max_bytes, 0);
}

static void t_the_library_entry_is_listed_by_pointer_and_stays_external(ctest_t *test) {
    CHECK(test, desk_catalog.entries[3] == &roll_present_entry);
    CHECK_EQ_I64(test, roll_present_entry.border, EV_EXTERNAL);
}

static void t_struct_layout_has_no_padding(ctest_t *test) {
    CHECK_EQ_U64(test, offsetof(desk_ask, counter), 4);
    CHECK_EQ_U64(test, offsetof(desk_ask, amount), 8);
    CHECK_EQ_U64(test, offsetof(desk_ask, label_bytes), 12);
    CHECK_EQ_U64(test, offsetof(desk_ask, reserved), 14);
    CHECK_EQ_U64(test, offsetof(desk_waiting, reserved), 4);
    CHECK_EQ_U64(test, offsetof(desk_answer, counter), 8);
    CHECK_EQ_U64(test, offsetof(desk_answer, request), 12);
    CHECK_EQ_U64(test, offsetof(desk_answer, outcome), 16);
    CHECK_EQ_U64(test, offsetof(desk_answer, reserved), 18);
}

static void t_largest_payloads_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, evcat_payload_max(&desk_ask_entry), 48);
    CHECK_EQ_U64(test, evcat_payload_max(&desk_waiting_entry), 8);
    CHECK_EQ_U64(test, evcat_payload_max(&desk_answer_entry), 24);
}

static void t_constants_hold_their_values(ctest_t *test) {
    CHECK_EQ_U64(test, DESK_SCOPE, 1);
    CHECK_EQ_U64(test, DESK_REQUEST_MAX, 255);
    CHECK_EQ_U64(test, DESK_COUNTER_MAX, 1000);
    CHECK_EQ_U64(test, DESK_AMOUNT_LIMIT, 1000);
    CHECK_EQ_U64(test, DESK_LABEL_MAX, 32);
    CHECK_EQ_U64(test, DESK_OUTCOME_ADDED, 1);
    CHECK_EQ_U64(test, DESK_OUTCOME_FULL, 2);
    CHECK_EQ_U64(test, DESK_OUTCOME_UNKNOWN, 3);
    CHECK_EQ_U64(test, DESK_OUTCOME_REJECTED, 4);
    CHECK_EQ_U64(test, DESK_OUTCOME_DUPLICATE, 5);
    CHECK_EQ_U64(test, DESK_OUTCOME_OTHER, 6);
}

CTEST_SUITE("desk_rows",
            {"ask_rows_equal_the_struct", t_ask_rows_equal_the_struct},
            {"waiting_rows_equal_the_struct", t_waiting_rows_equal_the_struct},
            {"answer_rows_equal_the_struct", t_answer_rows_equal_the_struct},
            {"only_ask_has_a_text_tail_of_thirty_two", t_only_ask_has_a_text_tail_of_thirty_two},
            {"the_library_entry_is_listed_by_pointer_and_stays_external",
             t_the_library_entry_is_listed_by_pointer_and_stays_external},
            {"struct_layout_has_no_padding", t_struct_layout_has_no_padding},
            {"largest_payloads_are_pinned", t_largest_payloads_are_pinned},
            {"constants_hold_their_values", t_constants_hold_their_values})
