#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/venue/people/catalog/people_catalog.h"

static const char *const call_names[] = {"call.ticket.conn", "call.ticket.person", "call.ticket.tool",
                                         "call.ticket.caller", "call.ticket.reserved", "call.starts",
                                         "call.address.system", "call.address.slot", "call.args_bytes"};
static const uint32_t call_offsets[] = {0, 8, 12, 14, 15, 16, 24, 26, 28};
static const ev_scalar call_scalars[] = {EV_U64, EV_U32, EV_U16, EV_U8, EV_U8, EV_U64, EV_U16, EV_U16, EV_U32};
static const int64_t call_lows[] = {0, 0, 0, 1, 0, 0, 1, 1, 0};
static const int64_t call_highs[] = {0, 0, 159, 3, 0, 0, 16, 5, 65472};
static const bool call_bounds[] = {false, false, true, true, false, false, true, true, true};

static void check_call_rows(ctest_t *test, const ev_entry *entry) {
    for (uint32_t index = 0; index < 9; index++) {
        const ev_field *row = &entry->fields[index];
        CHECK_EQ_STR(test, row->name, call_names[index]);
        CHECK_EQ_I64(test, row->scalar, call_scalars[index]);
        CHECK_EQ_I64(test, row->role, index == 4 ? EV_RESERVED : EV_PLAIN);
        CHECK_EQ_U64(test, row->offset, call_offsets[index]);
        CHECK_EQ_U64(test, row->count, 1);
        CHECK_EQ_I64(test, row->bounded, call_bounds[index]);
        CHECK_EQ_I64(test, row->low, call_lows[index]);
        CHECK_EQ_I64(test, row->high, call_highs[index]);
    }
}

static void check_row(ctest_t *test, const ev_entry *entry, uint16_t index, const ev_field *want) {
    const ev_field *row = &entry->fields[index];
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
    CHECK_EQ_I64(test, entry->border, EV_INTERNAL);
    CHECK_EQ_I64(test, entry->use, EV_CONSUMED);
    CHECK_EQ_U64(test, entry->fixed_bytes, fixed);
    if (entry->field_count >= 9) check_call_rows(test, entry);
}

static void t_add_rows_equal_the_struct(ctest_t *test) {
    const ev_field names = {.name = "name_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = 32, .count = 1,
                            .bounded = true, .low = 0, .high = 64};
    const ev_field emails = {.name = "email_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = 34, .count = 1,
                             .bounded = true, .low = 0, .high = 64};
    const ev_field reserved = {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = 36, .count = 1};
    check_entry(test, &people_add_entry, "people.add", 40);
    CHECK_EQ_U64(test, people_add_entry.field_count, 12);
    check_row(test, &people_add_entry, 9, &names);
    check_row(test, &people_add_entry, 10, &emails);
    check_row(test, &people_add_entry, 11, &reserved);
    CHECK_EQ_U64(test, people_add_entry.tail_max_bytes, 128);
}

static void t_update_rows_equal_the_struct(ctest_t *test) {
    const ev_field person = {.name = "person", .scalar = EV_U32, .offset = 32, .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX};
    const ev_field names = {.name = "name_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = 36, .count = 1,
                            .bounded = true, .low = 0, .high = 64};
    const ev_field emails = {.name = "email_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = 38, .count = 1,
                             .bounded = true, .low = 0, .high = 64};
    const ev_field name_given = {.name = "name_given", .scalar = EV_U8, .offset = 40, .count = 1, .bounded = true, .low = 0, .high = 1};
    const ev_field email_given = {.name = "email_given", .scalar = EV_U8, .offset = 41, .count = 1, .bounded = true, .low = 0, .high = 1};
    const ev_field reserved = {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = 42, .count = 6};
    check_entry(test, &people_update_entry, "people.update", 48);
    CHECK_EQ_U64(test, people_update_entry.field_count, 15);
    check_row(test, &people_update_entry, 9, &person);
    check_row(test, &people_update_entry, 10, &names);
    check_row(test, &people_update_entry, 11, &emails);
    check_row(test, &people_update_entry, 12, &name_given);
    check_row(test, &people_update_entry, 13, &email_given);
    check_row(test, &people_update_entry, 14, &reserved);
}

static void t_remove_rows_equal_the_struct(ctest_t *test) {
    const ev_field person = {.name = "person", .scalar = EV_U32, .offset = 32, .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX};
    const ev_field reserved = {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = 36, .count = 1};
    check_entry(test, &people_remove_entry, "people.remove", 40);
    CHECK_EQ_U64(test, people_remove_entry.field_count, 11);
    check_row(test, &people_remove_entry, 9, &person);
    check_row(test, &people_remove_entry, 10, &reserved);
    CHECK_EQ_I64(test, people_remove_entry.tail, EV_TAIL_NONE);
}

static void t_answered_carries_include_removed(ctest_t *test) {
    const ev_field flag = {.name = "include_removed", .scalar = EV_U8, .offset = 44, .count = 1, .bounded = true, .low = 0, .high = 1};
    check_entry(test, &people_answered_entry, "people.answered", 48);
    CHECK_EQ_U64(test, people_answered_entry.field_count, 18);
    check_row(test, &people_answered_entry, 14, &flag);
    CHECK_EQ_U64(test, offsetof(people_answered, include_removed), 44);
}

static void t_answered_rows_equal_the_struct(ctest_t *test) {
    const ev_field person = {.name = "person", .scalar = EV_U32, .offset = 32, .count = 1};
    const ev_field holder = {.name = "holder", .scalar = EV_U32, .offset = 36, .count = 1};
    const ev_field text = {.name = "text_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = 40, .count = 1,
                           .bounded = true, .low = 0, .high = 4096};
    const ev_field outcome = {.name = "outcome", .scalar = EV_U8, .offset = 42, .count = 1, .bounded = true, .low = 1, .high = 5};
    const ev_field reason = {.name = "reason", .scalar = EV_U8, .offset = 43, .count = 1, .bounded = true, .low = 0, .high = 7};
    check_row(test, &people_answered_entry, 9, &person);
    check_row(test, &people_answered_entry, 10, &holder);
    check_row(test, &people_answered_entry, 11, &text);
    check_row(test, &people_answered_entry, 12, &outcome);
    check_row(test, &people_answered_entry, 13, &reason);
    CHECK_EQ_U64(test, people_answered_entry.tail_max_bytes, 4096);
}

static void t_answered_flags_for_the_given_fields_close_the_row(ctest_t *test) {
    const ev_field name_given = {.name = "name_given", .scalar = EV_U8, .offset = 45, .count = 1, .bounded = true, .low = 0, .high = 1};
    const ev_field email_given = {.name = "email_given", .scalar = EV_U8, .offset = 46, .count = 1, .bounded = true, .low = 0, .high = 1};
    const ev_field reserved = {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = 47, .count = 1};
    check_row(test, &people_answered_entry, 15, &name_given);
    check_row(test, &people_answered_entry, 16, &email_given);
    check_row(test, &people_answered_entry, 17, &reserved);
}

CTEST_SUITE("people_call_rows",
            {"add_rows_equal_the_struct", t_add_rows_equal_the_struct},
            {"update_rows_equal_the_struct", t_update_rows_equal_the_struct},
            {"remove_rows_equal_the_struct", t_remove_rows_equal_the_struct},
            {"answered_carries_include_removed", t_answered_carries_include_removed},
            {"answered_rows_equal_the_struct", t_answered_rows_equal_the_struct},
            {"answered_flags_for_the_given_fields_close_the_row", t_answered_flags_for_the_given_fields_close_the_row})
