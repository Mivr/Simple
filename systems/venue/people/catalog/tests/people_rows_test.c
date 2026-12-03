#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/venue/people/catalog/people_catalog.h"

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
}

static void check_rows(ctest_t *test, const ev_entry *entry, const ev_field *want, uint16_t count) {
    CHECK_EQ_U64(test, entry->field_count, count);
    for (uint16_t index = 0; index < count && index < entry->field_count; index++)
        check_row(test, &entry->fields[index], &want[index]);
}

static void t_added_rows_equal_the_struct(ctest_t *test) {
    const ev_field want[] = {
        {.name = "person", .scalar = EV_U32, .offset = 0, .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
        {.name = "name_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = 4, .count = 1, .bounded = true, .low = 0, .high = 64},
        {.name = "email_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = 6, .count = 1, .bounded = true, .low = 0, .high = 64}};
    check_entry(test, &people_added_entry, "people.added", 8);
    CHECK_EQ_I64(test, people_added_entry.border, EV_EXTERNAL);
    check_rows(test, &people_added_entry, want, 3);
    CHECK_EQ_I64(test, people_added_entry.tail, EV_TAIL_TEXT);
    CHECK_EQ_U64(test, people_added_entry.tail_max_bytes, 128);
}

static void t_named_rows_equal_the_struct(ctest_t *test) {
    const ev_field want[] = {
        {.name = "person", .scalar = EV_U32, .offset = 0, .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
        {.name = "name_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = 4, .count = 1, .bounded = true, .low = 1, .high = 64},
        {.name = "reserved", .scalar = EV_U16, .role = EV_RESERVED, .offset = 6, .count = 1}};
    check_entry(test, &people_named_entry, "people.named", 8);
    CHECK_EQ_I64(test, people_named_entry.border, EV_EXTERNAL);
    check_rows(test, &people_named_entry, want, 3);
    CHECK_EQ_U64(test, people_named_entry.tail_max_bytes, 64);
}

static void t_email_set_rows_equal_the_struct(ctest_t *test) {
    const ev_field want[] = {
        {.name = "person", .scalar = EV_U32, .offset = 0, .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
        {.name = "email_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = 4, .count = 1, .bounded = true, .low = 0, .high = 64},
        {.name = "reserved", .scalar = EV_U16, .role = EV_RESERVED, .offset = 6, .count = 1}};
    check_entry(test, &people_email_set_entry, "people.email_set", 8);
    CHECK_EQ_I64(test, people_email_set_entry.border, EV_EXTERNAL);
    check_rows(test, &people_email_set_entry, want, 3);
    CHECK_EQ_U64(test, people_email_set_entry.tail_max_bytes, 64);
}

static void t_removed_rows_equal_the_struct(ctest_t *test) {
    const ev_field want[] = {
        {.name = "person", .scalar = EV_U32, .offset = 0, .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
        {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = 4, .count = 1}};
    check_entry(test, &people_removed_entry, "people.removed", 8);
    CHECK_EQ_I64(test, people_removed_entry.border, EV_EXTERNAL);
    check_rows(test, &people_removed_entry, want, 2);
    CHECK_EQ_I64(test, people_removed_entry.tail, EV_TAIL_NONE);
}

static void t_rejected_rows_equal_the_struct(ctest_t *test) {
    const ev_field want[] = {
        {.name = "person", .scalar = EV_U32, .offset = 0, .count = 1},
        {.name = "holder", .scalar = EV_U32, .offset = 4, .count = 1},
        {.name = "request", .scalar = EV_U8, .offset = 8, .count = 1, .bounded = true, .low = 1, .high = 4},
        {.name = "reason", .scalar = EV_U8, .offset = 9, .count = 1, .bounded = true, .low = 1, .high = 7},
        {.name = "reserved", .scalar = EV_U16, .role = EV_RESERVED, .offset = 10, .count = 1}};
    check_entry(test, &people_rejected_entry, "people.rejected", 12);
    CHECK_EQ_I64(test, people_rejected_entry.border, EV_EXTERNAL);
    check_rows(test, &people_rejected_entry, want, 5);
    CHECK_EQ_I64(test, people_rejected_entry.tail, EV_TAIL_NONE);
}

static void t_seed_next_is_internal_with_its_done_field(ctest_t *test) {
    const ev_field want[] = {
        {.name = "next", .scalar = EV_U32, .offset = 0, .count = 1, .bounded = true, .low = 0, .high = 128},
        {.name = "done", .scalar = EV_U8, .offset = 4, .count = 1, .bounded = true, .low = 0, .high = 1},
        {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = 5, .count = 3}};
    check_entry(test, &people_seed_next_entry, "people.seed_next", 8);
    CHECK_EQ_I64(test, people_seed_next_entry.border, EV_INTERNAL);
    check_rows(test, &people_seed_next_entry, want, 3);
    CHECK_EQ_I64(test, people_seed_next_entry.use, EV_CONSUMED);
}

static void t_imported_call_is_internal_and_recorded_only(ctest_t *test) {
    const ev_field want[] = {
        {.name = "person", .scalar = EV_U32, .offset = 0, .count = 1},
        {.name = "toolset", .scalar = EV_U16, .offset = 4, .count = 1},
        {.name = "tool", .scalar = EV_U16, .offset = 6, .count = 1}};
    check_entry(test, &people_imported_call_entry, "people.imported_call", 8);
    CHECK_EQ_I64(test, people_imported_call_entry.border, EV_INTERNAL);
    check_rows(test, &people_imported_call_entry, want, 3);
    CHECK_EQ_I64(test, people_imported_call_entry.use, EV_RECORDED_ONLY);
}

static void t_the_facts_cross_the_border_and_the_requests_do_not(ctest_t *test) {
    const ev_entry *const facts[] = {&people_added_entry, &people_named_entry, &people_email_set_entry,
                                     &people_removed_entry, &people_rejected_entry};
    const ev_entry *const inside[] = {&people_add_entry, &people_update_entry, &people_remove_entry,
                                      &people_answered_entry, &people_seed_next_entry, &people_imported_call_entry};
    for (size_t index = 0; index < 5; index++) CHECK_EQ_I64(test, facts[index]->border, EV_EXTERNAL);
    for (size_t index = 0; index < 6; index++) CHECK_EQ_I64(test, inside[index]->border, EV_INTERNAL);
}

CTEST_SUITE("people_rows",
            {"added_rows_equal_the_struct", t_added_rows_equal_the_struct},
            {"named_rows_equal_the_struct", t_named_rows_equal_the_struct},
            {"email_set_rows_equal_the_struct", t_email_set_rows_equal_the_struct},
            {"removed_rows_equal_the_struct", t_removed_rows_equal_the_struct},
            {"rejected_rows_equal_the_struct", t_rejected_rows_equal_the_struct},
            {"seed_next_is_internal_with_its_done_field", t_seed_next_is_internal_with_its_done_field},
            {"imported_call_is_internal_and_recorded_only", t_imported_call_is_internal_and_recorded_only},
            {"the_facts_cross_the_border_and_the_requests_do_not", t_the_facts_cross_the_border_and_the_requests_do_not})
