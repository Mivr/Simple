#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/venue/feedback/catalog/feedback_catalog.h"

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

static void check_rows(ctest_t *test, const ev_entry *entry, const ev_field *want, uint16_t count) {
    CHECK_EQ_U64(test, entry->field_count, count);
    for (uint16_t index = 0; index < count && index < entry->field_count; index++)
        check_row(test, &entry->fields[index], &want[index]);
}

static void check_entry(ctest_t *test, const ev_entry *entry, const char *name, uint32_t fixed) {
    CHECK_EQ_STR(test, entry->name, name);
    CHECK_EQ_I64(test, entry->border, EV_INTERNAL);
    CHECK_EQ_I64(test, entry->use, EV_CONSUMED);
    CHECK_EQ_U64(test, entry->fixed_bytes, fixed);
}

static void t_opened_rows_equal_the_struct(ctest_t *test) {
    const ev_field want[] = {
        {.name = "request", .scalar = EV_U32, .offset = 0, .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
        {.name = "author", .scalar = EV_U32, .offset = 4, .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
        {.name = "title_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = 8, .count = 1, .bounded = true, .low = 0, .high = 160},
        {.name = "body_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = 10, .count = 1, .bounded = true, .low = 0, .high = 4096},
        {.name = "kind", .scalar = EV_U8, .offset = 12, .count = 1, .bounded = true, .low = 1, .high = 2},
        {.name = "missing", .scalar = EV_U8, .offset = 13, .count = 1, .bounded = true, .low = 0, .high = 3},
        {.name = "reserved", .scalar = EV_U16, .role = EV_RESERVED, .offset = 14, .count = 1}};
    check_entry(test, &feedback_opened_entry, "feedback.opened", 16);
    check_rows(test, &feedback_opened_entry, want, 7);
    CHECK_EQ_I64(test, feedback_opened_entry.tail, EV_TAIL_TEXT);
    CHECK_EQ_U64(test, feedback_opened_entry.tail_max_bytes, 4256);
}

static void t_edited_rows_equal_the_struct(ctest_t *test) {
    const ev_field want[] = {
        {.name = "request", .scalar = EV_U32, .offset = 0, .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
        {.name = "editor", .scalar = EV_U32, .offset = 4, .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
        {.name = "title_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = 8, .count = 1, .bounded = true, .low = 0, .high = 160},
        {.name = "body_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = 10, .count = 1, .bounded = true, .low = 0, .high = 4096},
        {.name = "edits", .scalar = EV_U8, .offset = 12, .count = 1, .bounded = true, .low = 1, .high = 3},
        {.name = "missing", .scalar = EV_U8, .offset = 13, .count = 1, .bounded = true, .low = 0, .high = 3},
        {.name = "reserved", .scalar = EV_U16, .role = EV_RESERVED, .offset = 14, .count = 1}};
    check_entry(test, &feedback_edited_entry, "feedback.edited", 16);
    check_rows(test, &feedback_edited_entry, want, 7);
    CHECK_EQ_U64(test, feedback_edited_entry.tail_max_bytes, 4256);
}

static void t_status_set_rows_equal_the_struct(ctest_t *test) {
    const ev_field want[] = {
        {.name = "request", .scalar = EV_U32, .offset = 0, .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
        {.name = "changer", .scalar = EV_U32, .offset = 4, .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
        {.name = "duplicate_of", .scalar = EV_U32, .offset = 8, .count = 1},
        {.name = "note_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = 12, .count = 1, .bounded = true, .low = 0, .high = 48},
        {.name = "status", .scalar = EV_U8, .offset = 14, .count = 1, .bounded = true, .low = 1, .high = 8},
        {.name = "from_status", .scalar = EV_U8, .offset = 15, .count = 1, .bounded = true, .low = 1, .high = 8}};
    check_entry(test, &feedback_status_set_entry, "feedback.status_set", 16);
    check_rows(test, &feedback_status_set_entry, want, 6);
    CHECK_EQ_U64(test, feedback_status_set_entry.tail_max_bytes, 48);
}

static void t_commented_rows_equal_the_struct(ctest_t *test) {
    const ev_field want[] = {
        {.name = "comment", .scalar = EV_U32, .offset = 0, .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
        {.name = "request", .scalar = EV_U32, .offset = 4, .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
        {.name = "author", .scalar = EV_U32, .offset = 8, .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
        {.name = "text_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = 12, .count = 1, .bounded = true, .low = 0, .high = 1024},
        {.name = "missing", .scalar = EV_U8, .offset = 14, .count = 1, .bounded = true, .low = 0, .high = 1},
        {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = 15, .count = 1}};
    check_entry(test, &feedback_commented_entry, "feedback.commented", 16);
    check_rows(test, &feedback_commented_entry, want, 6);
    CHECK_EQ_U64(test, feedback_commented_entry.tail_max_bytes, 1024);
}

static void t_rejected_rows_equal_the_struct(ctest_t *test) {
    const ev_field want[] = {
        {.name = "subject", .scalar = EV_U32, .offset = 0, .count = 1},
        {.name = "command", .scalar = EV_U8, .offset = 4, .count = 1, .bounded = true, .low = 1, .high = 5},
        {.name = "reason", .scalar = EV_U8, .offset = 5, .count = 1, .bounded = true, .low = 1, .high = 16},
        {.name = "field", .scalar = EV_U8, .offset = 6, .count = 1, .bounded = true, .low = 0, .high = 3},
        {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = 7, .count = 1}};
    check_entry(test, &feedback_rejected_entry, "feedback.rejected", 8);
    check_rows(test, &feedback_rejected_entry, want, 5);
    CHECK_EQ_I64(test, feedback_rejected_entry.tail, EV_TAIL_NONE);
}

static void t_the_status_codes_follow_the_old_table(ctest_t *test) {
    CHECK_EQ_U64(test, FEEDBACK_STATUS_NEW, 1);
    CHECK_EQ_U64(test, FEEDBACK_STATUS_DONE, 5);
    CHECK_EQ_U64(test, FEEDBACK_STATUS_DUPLICATE, 7);
    CHECK_EQ_U64(test, FEEDBACK_STATUS_WITHDRAWN, 8);
    CHECK_EQ_U64(test, FEEDBACK_REJECT_FULL, 1);
    CHECK_EQ_U64(test, FEEDBACK_REJECT_NOBODY, 5);
    CHECK_EQ_U64(test, FEEDBACK_REJECT_BAD_DUPLICATE, 16);
    CHECK_EQ_U64(test, FEEDBACK_CAP, 1024);
    CHECK_EQ_U64(test, FEEDBACK_COMMENTS_CAP, 4096);
    CHECK_EQ_U64(test, FEEDBACK_CHANGES_CAP, 4096);
}

CTEST_SUITE("feedback_rows",
            {"opened_rows_equal_the_struct", t_opened_rows_equal_the_struct},
            {"edited_rows_equal_the_struct", t_edited_rows_equal_the_struct},
            {"status_set_rows_equal_the_struct", t_status_set_rows_equal_the_struct},
            {"commented_rows_equal_the_struct", t_commented_rows_equal_the_struct},
            {"rejected_rows_equal_the_struct", t_rejected_rows_equal_the_struct},
            {"the_status_codes_follow_the_old_table", t_the_status_codes_follow_the_old_table})
