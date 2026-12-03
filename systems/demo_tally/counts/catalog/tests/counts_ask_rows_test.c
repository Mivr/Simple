#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"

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

static void check_row(ctest_t *test, const ev_field *row, const ev_field *expected) {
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
    check_call_rows(test, entry);
}

static void t_ask_add_rows_equal_the_struct(ctest_t *test) {
    const ev_field counter = {.name = "counter", .scalar = EV_U32, .offset = 32, .count = 1, .bounded = true,
                              .low = 1, .high = 64};
    const ev_field amount = {.name = "amount", .scalar = EV_I32, .offset = 36, .count = 1, .bounded = true,
                             .low = -1000, .high = 1000};
    check_entry(test, &counts_ask_add_entry, "counts.ask_add", 40);
    CHECK_EQ_U64(test, counts_ask_add_entry.field_count, 11);
    check_row(test, &counts_ask_add_entry.fields[9], &counter);
    check_row(test, &counts_ask_add_entry.fields[10], &amount);
    CHECK_EQ_I64(test, counts_ask_add_entry.tail, EV_TAIL_NONE);
}

static void t_ask_show_rows_equal_the_struct(ctest_t *test) {
    const ev_field counter = {.name = "counter", .scalar = EV_U32, .offset = 32, .count = 1, .bounded = true,
                              .low = 1, .high = 64};
    const ev_field reserved = {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = 36, .count = 1};
    check_entry(test, &counts_ask_show_entry, "counts.ask_show", 40);
    CHECK_EQ_U64(test, counts_ask_show_entry.field_count, 11);
    check_row(test, &counts_ask_show_entry.fields[9], &counter);
    check_row(test, &counts_ask_show_entry.fields[10], &reserved);
    CHECK_EQ_I64(test, counts_ask_show_entry.tail, EV_TAIL_NONE);
}

static void t_answered_rows_equal_the_struct(ctest_t *test) {
    const ev_field expected[] = {
        {.name = "total", .scalar = EV_I64, .offset = 32, .count = 1, .bounded = true, .low = -5000, .high = 5000},
        {.name = "counter", .scalar = EV_U32, .offset = 40, .count = 1, .bounded = true, .low = 0, .high = 64},
        {.name = "amount", .scalar = EV_I32, .offset = 44, .count = 1, .bounded = true, .low = -1000, .high = 1000},
        {.name = "text_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = 48, .count = 1, .bounded = true,
         .low = 0, .high = 4096},
        {.name = "outcome", .scalar = EV_U8, .offset = 50, .count = 1, .bounded = true, .low = 1, .high = 5},
        {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = 51, .count = 5},
    };
    check_entry(test, &counts_answered_entry, "counts.answered", 56);
    CHECK_EQ_U64(test, counts_answered_entry.field_count, 15);
    for (uint32_t index = 0; index < 6; index++) check_row(test, &counts_answered_entry.fields[9 + index], &expected[index]);
}

static void t_only_answered_has_a_text_tail_of_4096(ctest_t *test) {
    CHECK_EQ_I64(test, counts_answered_entry.tail, EV_TAIL_TEXT);
    CHECK_EQ_U64(test, counts_answered_entry.tail_max_bytes, 4096);
    CHECK_EQ_U64(test, counts_ask_add_entry.tail_max_bytes, 0);
    CHECK_EQ_U64(test, counts_ask_show_entry.tail_max_bytes, 0);
}

static void t_the_args_bytes_of_the_prefix_is_a_plain_field(ctest_t *test) {
    CHECK_EQ_I64(test, counts_ask_add_entry.fields[8].role, EV_PLAIN);
    CHECK_EQ_I64(test, counts_ask_show_entry.fields[8].role, EV_PLAIN);
    CHECK_EQ_I64(test, counts_answered_entry.fields[8].role, EV_PLAIN);
}

static void t_largest_payloads_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, evcat_payload_max(&counts_ask_add_entry), 40);
    CHECK_EQ_U64(test, evcat_payload_max(&counts_ask_show_entry), 40);
    CHECK_EQ_U64(test, evcat_payload_max(&counts_answered_entry), 56 + 4096);
}

static void t_new_constants_hold_their_values(ctest_t *test) {
    CHECK_EQ_U64(test, COUNTS_ASK_ADD_BYTES, 40);
    CHECK_EQ_U64(test, COUNTS_ASK_SHOW_BYTES, 40);
    CHECK_EQ_U64(test, COUNTS_ANSWERED_BYTES, 56);
    CHECK_EQ_U64(test, COUNTS_ANSWERED_TEXT_MAX, 4096);
    CHECK_EQ_U64(test, COUNTS_ANSWERED_RESERVED_BYTES, 5);
    CHECK_EQ_U64(test, COUNTS_OUTCOME_ADDED, 1);
    CHECK_EQ_U64(test, COUNTS_OUTCOME_SHOWN, 2);
    CHECK_EQ_U64(test, COUNTS_OUTCOME_FULL, 3);
    CHECK_EQ_U64(test, COUNTS_OUTCOME_BAD_ARGUMENTS, 4);
    CHECK_EQ_U64(test, COUNTS_OUTCOME_BROKEN, 5);
}

CTEST_SUITE("counts_ask_rows",
            {"ask_add_rows_equal_the_struct", t_ask_add_rows_equal_the_struct},
            {"ask_show_rows_equal_the_struct", t_ask_show_rows_equal_the_struct},
            {"answered_rows_equal_the_struct", t_answered_rows_equal_the_struct},
            {"only_answered_has_a_text_tail_of_4096", t_only_answered_has_a_text_tail_of_4096},
            {"the_args_bytes_of_the_prefix_is_a_plain_field", t_the_args_bytes_of_the_prefix_is_a_plain_field},
            {"largest_payloads_are_pinned", t_largest_payloads_are_pinned},
            {"new_constants_hold_their_values", t_new_constants_hold_their_values})
