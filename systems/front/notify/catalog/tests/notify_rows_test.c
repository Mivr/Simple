#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/front/notify/catalog/notify_catalog.h"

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
    CHECK_EQ_I64(test, entry->use, EV_CONSUMED);
}

static void check_rows(ctest_t *test, const ev_entry *entry, const ev_field *want, uint16_t count) {
    CHECK_EQ_U64(test, entry->field_count, count);
    for (uint16_t index = 0; index < count && index < entry->field_count; index++)
        check_row(test, &entry->fields[index], &want[index]);
}

static void t_raise_rows_equal_the_struct(ctest_t *test) {
    const ev_field want[] = {
        {.name = "kind", .scalar = EV_U16, .offset = 0, .count = 1, .bounded = true, .low = 0x0601, .high = 0x1005},
        {.name = "title_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = 2, .count = 1, .bounded = true, .low = 1, .high = 32},
        {.name = "night", .scalar = EV_I32, .offset = 4, .count = 1, .bounded = true, .low = 0, .high = INT32_MAX},
        {.name = "amount_cents", .scalar = EV_I64, .offset = 8, .count = 1},
        {.name = "subject", .scalar = EV_U8, .offset = 16, .count = 16}};
    check_entry(test, &notify_raise_entry, "notify.raise", 32);
    CHECK_EQ_I64(test, notify_raise_entry.border, EV_EXTERNAL);
    check_rows(test, &notify_raise_entry, want, 5);
    CHECK_EQ_I64(test, notify_raise_entry.tail, EV_TAIL_TEXT);
    CHECK_EQ_U64(test, notify_raise_entry.tail_max_bytes, 32);
}

static void t_opened_rows_equal_the_struct(ctest_t *test) {
    const ev_field want[] = {
        {.name = "kind", .scalar = EV_U16, .offset = 0, .count = 1, .bounded = true, .low = 0x0601, .high = 0x1005},
        {.name = "title_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = 2, .count = 1, .bounded = true, .low = 1, .high = 32},
        {.name = "night", .scalar = EV_I32, .offset = 4, .count = 1, .bounded = true, .low = 0, .high = INT32_MAX},
        {.name = "amount_cents", .scalar = EV_I64, .offset = 8, .count = 1},
        {.name = "subject", .scalar = EV_U8, .offset = 16, .count = 16}};
    check_entry(test, &notify_opened_entry, "notify.opened", 32);
    CHECK_EQ_I64(test, notify_opened_entry.border, EV_EXTERNAL);
    check_rows(test, &notify_opened_entry, want, 5);
    CHECK_EQ_U64(test, notify_opened_entry.tail_max_bytes, 32);
}

static void t_rejected_rows_equal_the_struct(ctest_t *test) {
    const ev_field want[] = {
        {.name = "notification", .scalar = EV_U32, .offset = 0, .count = 1},
        {.name = "kind", .scalar = EV_U16, .offset = 4, .count = 1, .bounded = true, .low = 0x0601, .high = 0x1005},
        {.name = "reason", .scalar = EV_U8, .offset = 6, .count = 1, .bounded = true, .low = 1, .high = 9},
        {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = 7, .count = 1},
        {.name = "subject", .scalar = EV_U8, .offset = 8, .count = 16}};
    check_entry(test, &notify_rejected_entry, "notify.rejected", 24);
    CHECK_EQ_I64(test, notify_rejected_entry.border, EV_EXTERNAL);
    check_rows(test, &notify_rejected_entry, want, 5);
    CHECK_EQ_I64(test, notify_rejected_entry.tail, EV_TAIL_NONE);
}

static void t_refused_rows_equal_the_struct(ctest_t *test) {
    const ev_field want[] = {
        {.name = "notification", .scalar = EV_U32, .offset = 0, .count = 1},
        {.name = "request", .scalar = EV_U8, .offset = 4, .count = 1, .bounded = true, .low = 1, .high = 2},
        {.name = "reason", .scalar = EV_U8, .offset = 5, .count = 1, .bounded = true, .low = 1, .high = 8},
        {.name = "reserved", .scalar = EV_U16, .role = EV_RESERVED, .offset = 6, .count = 1}};
    check_entry(test, &notify_refused_entry, "notify.refused", 8);
    CHECK_EQ_I64(test, notify_refused_entry.border, EV_INTERNAL);
    check_rows(test, &notify_refused_entry, want, 4);
    CHECK_EQ_I64(test, notify_refused_entry.tail, EV_TAIL_NONE);
}

static void t_done_rows_equal_the_struct(ctest_t *test) {
    const ev_field want[] = {
        {.name = "notification", .scalar = EV_U32, .offset = 0, .count = 1, .bounded = true, .low = 1, .high = 2048},
        {.name = "person", .scalar = EV_U32, .offset = 4, .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
        {.name = "note_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = 8, .count = 1, .bounded = true, .low = 0, .high = 160},
        {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = 10, .count = 6}};
    check_entry(test, &notify_done_entry, "notify.done", 16);
    CHECK_EQ_I64(test, notify_done_entry.border, EV_INTERNAL);
    check_rows(test, &notify_done_entry, want, 4);
    CHECK_EQ_I64(test, notify_done_entry.tail, EV_TAIL_TEXT);
    CHECK_EQ_U64(test, notify_done_entry.tail_max_bytes, 160);
}

static void t_imported_call_is_internal_and_recorded_only(ctest_t *test) {
    const ev_field want[] = {
        {.name = "person", .scalar = EV_U32, .offset = 0, .count = 1},
        {.name = "toolset", .scalar = EV_U16, .offset = 4, .count = 1},
        {.name = "tool", .scalar = EV_U16, .offset = 6, .count = 1}};
    CHECK_EQ_STR(test, notify_imported_call_entry.name, "notify.imported_call");
    CHECK_EQ_U64(test, notify_imported_call_entry.fixed_bytes, 8);
    CHECK_EQ_I64(test, notify_imported_call_entry.border, EV_INTERNAL);
    check_rows(test, &notify_imported_call_entry, want, 3);
    CHECK_EQ_I64(test, notify_imported_call_entry.use, EV_RECORDED_ONLY);
}

static void t_raise_and_opened_have_one_layout(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(notify_raise), sizeof(notify_opened));
    CHECK_EQ_U64(test, notify_raise_entry.field_count, notify_opened_entry.field_count);
    for (uint16_t index = 0; index < notify_raise_entry.field_count; index++)
        check_row(test, &notify_opened_entry.fields[index], &notify_raise_entry.fields[index]);
}

CTEST_SUITE("notify_rows",
            {"raise_rows_equal_the_struct", t_raise_rows_equal_the_struct},
            {"opened_rows_equal_the_struct", t_opened_rows_equal_the_struct},
            {"rejected_rows_equal_the_struct", t_rejected_rows_equal_the_struct},
            {"refused_rows_equal_the_struct", t_refused_rows_equal_the_struct},
            {"done_rows_equal_the_struct", t_done_rows_equal_the_struct},
            {"imported_call_is_internal_and_recorded_only", t_imported_call_is_internal_and_recorded_only},
            {"raise_and_opened_have_one_layout", t_raise_and_opened_have_one_layout})
