#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/venue/feedback/catalog/feedback_catalog.h"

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

static void t_open_rows_equal_the_struct(ctest_t *test) {
    const ev_field title = {.name = "title_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = 32, .count = 1,
                            .bounded = true, .low = 0, .high = 160};
    const ev_field body = {.name = "body_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = 34, .count = 1,
                           .bounded = true, .low = 0, .high = 4096};
    const ev_field kind = {.name = "kind", .scalar = EV_U8, .offset = 36, .count = 1, .bounded = true, .low = 1, .high = 2};
    const ev_field reserved = {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = 37, .count = 3};
    check_entry(test, &feedback_open_entry, "feedback.open", 40);
    CHECK_EQ_U64(test, feedback_open_entry.field_count, 13);
    check_row(test, &feedback_open_entry, 9, &title);
    check_row(test, &feedback_open_entry, 10, &body);
    check_row(test, &feedback_open_entry, 11, &kind);
    check_row(test, &feedback_open_entry, 12, &reserved);
    CHECK_EQ_U64(test, feedback_open_entry.tail_max_bytes, 4256);
}

static void t_edit_rows_equal_the_struct(ctest_t *test) {
    const ev_field request = {.name = "request", .scalar = EV_U32, .offset = 32, .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX};
    const ev_field title = {.name = "title_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = 36, .count = 1,
                            .bounded = true, .low = 0, .high = 160};
    const ev_field body = {.name = "body_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = 38, .count = 1,
                           .bounded = true, .low = 0, .high = 4096};
    const ev_field edits = {.name = "edits", .scalar = EV_U8, .offset = 40, .count = 1, .bounded = true, .low = 1, .high = 3};
    const ev_field reserved = {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = 41, .count = 7};
    check_entry(test, &feedback_edit_entry, "feedback.edit", 48);
    CHECK_EQ_U64(test, feedback_edit_entry.field_count, 14);
    check_row(test, &feedback_edit_entry, 9, &request);
    check_row(test, &feedback_edit_entry, 10, &title);
    check_row(test, &feedback_edit_entry, 11, &body);
    check_row(test, &feedback_edit_entry, 12, &edits);
    check_row(test, &feedback_edit_entry, 13, &reserved);
    CHECK_EQ_U64(test, feedback_edit_entry.tail_max_bytes, 4256);
}

static void t_set_status_rows_equal_the_struct(ctest_t *test) {
    const ev_field request = {.name = "request", .scalar = EV_U32, .offset = 32, .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX};
    const ev_field duplicate = {.name = "duplicate_of", .scalar = EV_U32, .offset = 36, .count = 1};
    const ev_field note = {.name = "note_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = 40, .count = 1,
                           .bounded = true, .low = 0, .high = 48};
    const ev_field status = {.name = "status", .scalar = EV_U8, .offset = 42, .count = 1, .bounded = true, .low = 1, .high = 8};
    const ev_field reserved = {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = 43, .count = 5};
    check_entry(test, &feedback_set_status_entry, "feedback.set_status", 48);
    CHECK_EQ_U64(test, feedback_set_status_entry.field_count, 14);
    check_row(test, &feedback_set_status_entry, 9, &request);
    check_row(test, &feedback_set_status_entry, 10, &duplicate);
    check_row(test, &feedback_set_status_entry, 11, &note);
    check_row(test, &feedback_set_status_entry, 12, &status);
    check_row(test, &feedback_set_status_entry, 13, &reserved);
    CHECK_EQ_U64(test, feedback_set_status_entry.tail_max_bytes, 48);
}

static void t_comment_rows_equal_the_struct(ctest_t *test) {
    const ev_field request = {.name = "request", .scalar = EV_U32, .offset = 32, .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX};
    const ev_field text = {.name = "text_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = 36, .count = 1,
                           .bounded = true, .low = 0, .high = 1024};
    const ev_field reserved = {.name = "reserved", .scalar = EV_U16, .role = EV_RESERVED, .offset = 38, .count = 1};
    check_entry(test, &feedback_comment_entry, "feedback.comment", 40);
    CHECK_EQ_U64(test, feedback_comment_entry.field_count, 12);
    check_row(test, &feedback_comment_entry, 9, &request);
    check_row(test, &feedback_comment_entry, 10, &text);
    check_row(test, &feedback_comment_entry, 11, &reserved);
    CHECK_EQ_U64(test, feedback_comment_entry.tail_max_bytes, 1024);
}

static void t_answered_rows_equal_the_struct(ctest_t *test) {
    const ev_field request = {.name = "request", .scalar = EV_U32, .offset = 32, .count = 1};
    const ev_field position = {.name = "position", .scalar = EV_U32, .offset = 36, .count = 1, .bounded = true, .low = 0, .high = 4096};
    const ev_field duplicate = {.name = "duplicate_of", .scalar = EV_U32, .offset = 40, .count = 1};
    const ev_field text = {.name = "text_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = 44, .count = 1,
                           .bounded = true, .low = 0, .high = 4096};
    const ev_field outcome = {.name = "outcome", .scalar = EV_U8, .offset = 46, .count = 1, .bounded = true, .low = 1, .high = 4};
    const ev_field reason = {.name = "reason", .scalar = EV_U8, .offset = 47, .count = 1, .bounded = true, .low = 0, .high = 16};
    check_entry(test, &feedback_answered_entry, "feedback.answered", 56);
    CHECK_EQ_U64(test, feedback_answered_entry.field_count, 20);
    check_row(test, &feedback_answered_entry, 9, &request);
    check_row(test, &feedback_answered_entry, 10, &position);
    check_row(test, &feedback_answered_entry, 11, &duplicate);
    check_row(test, &feedback_answered_entry, 12, &text);
    check_row(test, &feedback_answered_entry, 13, &outcome);
    check_row(test, &feedback_answered_entry, 14, &reason);
    CHECK_EQ_U64(test, feedback_answered_entry.tail_max_bytes, 4096);
}

static void t_answered_word_filters_and_flags_close_the_row(ctest_t *test) {
    const ev_field word = {.name = "word", .scalar = EV_U8, .offset = 48, .count = 1, .bounded = true, .low = 0, .high = 12};
    const ev_field kind = {.name = "kind", .scalar = EV_U8, .offset = 49, .count = 1, .bounded = true, .low = 0, .high = 2};
    const ev_field mine = {.name = "mine", .scalar = EV_U8, .offset = 50, .count = 1, .bounded = true, .low = 0, .high = 1};
    const ev_field missing = {.name = "missing", .scalar = EV_U8, .offset = 51, .count = 1, .bounded = true, .low = 0, .high = 3};
    const ev_field reserved = {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = 52, .count = 4};
    check_row(test, &feedback_answered_entry, 15, &word);
    check_row(test, &feedback_answered_entry, 16, &kind);
    check_row(test, &feedback_answered_entry, 17, &mine);
    check_row(test, &feedback_answered_entry, 18, &missing);
    check_row(test, &feedback_answered_entry, 19, &reserved);
}

CTEST_SUITE("feedback_call_rows",
            {"open_rows_equal_the_struct", t_open_rows_equal_the_struct},
            {"edit_rows_equal_the_struct", t_edit_rows_equal_the_struct},
            {"set_status_rows_equal_the_struct", t_set_status_rows_equal_the_struct},
            {"comment_rows_equal_the_struct", t_comment_rows_equal_the_struct},
            {"answered_rows_equal_the_struct", t_answered_rows_equal_the_struct},
            {"answered_word_filters_and_flags_close_the_row", t_answered_word_filters_and_flags_close_the_row})
