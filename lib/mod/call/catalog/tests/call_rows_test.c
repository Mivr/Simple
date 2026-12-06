#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evcat/evcat.h"

typedef struct row_expect {
    const char *name;
    ev_scalar scalar;
    ev_role role;
    uint32_t offset;
    uint32_t count;
    bool bounded;
    int64_t low;
    int64_t high;
} row_expect;

static const row_expect request_rows[] = {
    {"ticket.conn", EV_U64, EV_PLAIN, offsetof(call_request, ticket.conn), 1, false, 0, 0},
    {"ticket.person", EV_U32, EV_PLAIN, offsetof(call_request, ticket.person), 1, false, 0, 0},
    {"ticket.tool", EV_U16, EV_PLAIN, offsetof(call_request, ticket.tool), 1, true, 0, CALL_TOOL_MAX},
    {"ticket.caller", EV_U8, EV_PLAIN, offsetof(call_request, ticket.caller), 1, true, CALL_CALLER_PERSON, CALL_CALLER_LOGGED},
    {"ticket.reserved", EV_U8, EV_RESERVED, offsetof(call_request, ticket.reserved), 1, false, 0, 0},
    {"starts", EV_U64, EV_PLAIN, offsetof(call_request, starts), 1, false, 0, 0},
    {"address.system", EV_U16, EV_PLAIN, offsetof(call_request, address.system), 1, true, 1, CALL_SYSTEM_MAX},
    {"address.slot", EV_U16, EV_PLAIN, offsetof(call_request, address.slot), 1, true, 1, CALL_SLOT_MAX},
    {"args_bytes", EV_U32, EV_TAIL_PART, offsetof(call_request, args_bytes), 1, true, 0, CALL_ARGS_MAX},
};

static const row_expect reply_rows[] = {
    {"conn", EV_U64, EV_PLAIN, offsetof(call_reply, conn), 1, false, 0, 0},
    {"is_error", EV_U8, EV_PLAIN, offsetof(call_reply, is_error), 1, true, 0, 1},
    {"overflow", EV_U8, EV_PLAIN, offsetof(call_reply, overflow), 1, true, 0, 1},
    {"rows", EV_U16, EV_PLAIN, offsetof(call_reply, rows), 1, false, 0, 0},
    {"bytes", EV_U32, EV_TAIL_PART, offsetof(call_reply, bytes), 1, true, 0, CALL_REPLY_MAX},
};

static const ev_entry *const entries[] = {
    &call_request_1_entry,
    &call_request_2_entry,
    &call_request_3_entry,
    &call_request_4_entry,
    &call_request_5_entry,
    &call_request_6_entry,
    &call_request_7_entry,
    &call_request_8_entry,
    &call_request_9_entry,
    &call_request_10_entry,
    &call_request_11_entry,
    &call_request_12_entry,
    &call_request_13_entry,
    &call_request_14_entry,
    &call_request_15_entry,
    &call_request_16_entry,
    &call_asked_entry,
    &call_reply_entry,
};
static const char *const names[] = {
    "call.request_1",
    "call.request_2",
    "call.request_3",
    "call.request_4",
    "call.request_5",
    "call.request_6",
    "call.request_7",
    "call.request_8",
    "call.request_9",
    "call.request_10",
    "call.request_11",
    "call.request_12",
    "call.request_13",
    "call.request_14",
    "call.request_15",
    "call.request_16",
    "call.asked",
    "call.reply",
};

static void expect_row(ctest_t *test, const ev_field *row, const row_expect *want) {
    CHECK_EQ_STR(test, row->name, want->name);
    CHECK_EQ_I64(test, row->scalar, want->scalar);
    CHECK_EQ_I64(test, row->role, want->role);
    CHECK_EQ_U64(test, row->offset, want->offset);
    CHECK_EQ_U64(test, row->count, want->count);
    CHECK_EQ_I64(test, row->bounded, want->bounded);
    CHECK_EQ_I64(test, row->low, want->low);
    CHECK_EQ_I64(test, row->high, want->high);
}

static void expect_rows(ctest_t *test, const ev_entry *entry, const row_expect *want, size_t want_count) {
    CHECK_EQ_U64(test, entry->field_count, want_count);
    for (size_t index = 0; index < want_count && index < entry->field_count; index++) {
        expect_row(test, &entry->fields[index], &want[index]);
    }
}

static void expect_entry(ctest_t *test, const ev_entry *entry, const char *name, uint32_t fixed) {
    CHECK_EQ_STR(test, entry->name, name);
    CHECK_EQ_I64(test, entry->border, EV_EXTERNAL);
    CHECK_EQ_I64(test, entry->use, EV_CONSUMED);
    CHECK_EQ_U64(test, entry->fixed_bytes, fixed);
    CHECK_EQ_I64(test, entry->tail, EV_TAIL_TEXT);
    CHECK_EQ_U64(test, entry->tail_record_bytes, 0);
    CHECK_EQ_U64(test, entry->tail_field_count, 0);
    CHECK(test, entry->tail_fields == NULL);
}

static void t_request_rows_equal_the_struct_in_every_request_entry(ctest_t *test) {
    for (size_t index = 0; index < 17; index++) {
        expect_rows(test, entries[index], request_rows, sizeof request_rows / sizeof request_rows[0]);
    }
}

static void t_reply_rows_equal_the_struct(ctest_t *test) {
    expect_rows(test, &call_reply_entry, reply_rows, sizeof reply_rows / sizeof reply_rows[0]);
}

static void t_the_seventeen_request_entries_share_one_field_array(ctest_t *test) {
    for (size_t index = 1; index < 17; index++) {
        CHECK(test, entries[index]->fields == entries[0]->fields);
    }
    CHECK(test, call_reply_entry.fields != entries[0]->fields);
}

static void t_entries_carry_their_name_fixed_size_tail_border_and_use(ctest_t *test) {
    for (size_t index = 0; index < 17; index++) {
        expect_entry(test, entries[index], names[index], sizeof(call_request));
        CHECK_EQ_U64(test, entries[index]->tail_max_bytes, CALL_ARGS_MAX);
    }
    expect_entry(test, &call_reply_entry, "call.reply", sizeof(call_reply));
    CHECK_EQ_U64(test, call_reply_entry.tail_max_bytes, CALL_REPLY_MAX);
}

static void t_fixed_sizes_and_tail_maxima_equal_the_plan(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(call_address), 4);
    CHECK_EQ_U64(test, sizeof(call_ticket), 16);
    CHECK_EQ_U64(test, sizeof(call_request), 32);
    CHECK_EQ_U64(test, sizeof(call_reply), 16);
    for (size_t index = 0; index < 17; index++) {
        CHECK_EQ_U64(test, evcat_payload_max(entries[index]), 32 + 65472);
        CHECK_EQ_U64(test, 32 + evcat_payload_max(entries[index]), 65536);
    }
    CHECK_EQ_U64(test, evcat_payload_max(&call_reply_entry), 16 + 65488);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&call_reply_entry), 65536);
}

static void t_every_entry_passes_the_layout_rules(ctest_t *test) {
    evcat_report report;
    for (size_t index = 0; index < 18; index++) {
        CHECK_EQ_I64(test, evcat_entry_check(entries[index], &report), EVCAT_OK);
    }
}

static void t_request_ranges_equal_the_plan_constants(ctest_t *test) {
    CHECK_EQ_I64(test, CALL_ARGS_MAX, 65536 - 32 - 32);
    CHECK_EQ_I64(test, CALL_REPLY_MAX, 65536 - 32 - 16);
    CHECK_EQ_I64(test, CALL_SYSTEM_MAX, 16);
    CHECK_EQ_I64(test, CALL_SLOT_MAX, 5);
    CHECK_EQ_I64(test, CALL_TOOL_MAX, 159);
    CHECK_EQ_I64(test, CALL_CALLER_PERSON, 1);
    CHECK_EQ_I64(test, CALL_CALLER_READER, 2);
    CHECK_EQ_I64(test, CALL_CALLER_LOGGED, 3);
}

CTEST_SUITE("call_rows",
            {"request_rows_equal_the_struct_in_every_request_entry", t_request_rows_equal_the_struct_in_every_request_entry},
            {"reply_rows_equal_the_struct", t_reply_rows_equal_the_struct},
            {"the_seventeen_request_entries_share_one_field_array", t_the_seventeen_request_entries_share_one_field_array},
            {"entries_carry_their_name_fixed_size_tail_border_and_use", t_entries_carry_their_name_fixed_size_tail_border_and_use},
            {"fixed_sizes_and_tail_maxima_equal_the_plan", t_fixed_sizes_and_tail_maxima_equal_the_plan},
            {"every_entry_passes_the_layout_rules", t_every_entry_passes_the_layout_rules},
            {"request_ranges_equal_the_plan_constants", t_request_ranges_equal_the_plan_constants})
