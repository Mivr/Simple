#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/mcpserve/catalog/mcpserve_catalog.h"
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

static const row_expect pending_rows[] = {
    {"conn", EV_U64, EV_PLAIN, offsetof(mcpserve_pending, conn), 1, false, 0, 0},
    {"due_us", EV_I64, EV_PLAIN, offsetof(mcpserve_pending, due_us), 1, false, 0, 0},
    {"family", EV_U16, EV_PLAIN, offsetof(mcpserve_pending, family), 1, true, 0, MCPSERVE_FAMILY_MAX},
    {"action", EV_U16, EV_PLAIN, offsetof(mcpserve_pending, action), 1, true, 0, MCPSERVE_ACTION_MAX},
    {"tool", EV_U16, EV_PLAIN, offsetof(mcpserve_pending, tool), 1, true, 0, MCPSERVE_TOOL_MAX},
    {"state", EV_U8, EV_PLAIN, offsetof(mcpserve_pending, state), 1, true, MCPSERVE_SENT, MCPSERVE_PARKED},
    {"reader", EV_U8, EV_PLAIN, offsetof(mcpserve_pending, reader), 1, true, 0, 1},
    {"id_bytes", EV_U16, EV_TAIL_PART, offsetof(mcpserve_pending, id_bytes), 1, true, 0, MCPSERVE_ID_MAX},
    {"version_bytes", EV_U16, EV_TAIL_PART, offsetof(mcpserve_pending, version_bytes), 1, true, 0, MCPSERVE_HEAD_PARTS_MAX},
    {"method_bytes", EV_U16, EV_TAIL_PART, offsetof(mcpserve_pending, method_bytes), 1, true, 0, MCPSERVE_HEAD_PARTS_MAX},
    {"name_bytes", EV_U16, EV_TAIL_PART, offsetof(mcpserve_pending, name_bytes), 1, true, 0, MCPSERVE_HEAD_PARTS_MAX},
    {"email_bytes", EV_U16, EV_TAIL_PART, offsetof(mcpserve_pending, email_bytes), 1, true, 0, MCPSERVE_EMAIL_MAX},
    {"headers", EV_U8, EV_PLAIN, offsetof(mcpserve_pending, headers), 1, true, 0, 7},
    {"reserved", EV_U8, EV_RESERVED, offsetof(mcpserve_pending, reserved), 1, false, 0, 0},
    {"args_bytes", EV_U32, EV_TAIL_PART, offsetof(mcpserve_pending, args_bytes), 1, true, 0, MCPSERVE_PENDING_TAIL_MAX},
};

static const row_expect resumed_rows[] = {
    {"conn", EV_U64, EV_PLAIN, offsetof(mcpserve_resumed, conn), 1, false, 0, 0},
    {"person", EV_U32, EV_PLAIN, offsetof(mcpserve_resumed, person), 1, false, 0, 0},
    {"outcome", EV_U8, EV_PLAIN, offsetof(mcpserve_resumed, outcome), 1, true, MCPSERVE_RESUMED_SENT, MCPSERVE_RESUMED_REFUSED},
    {"reserved", EV_U8, EV_RESERVED, offsetof(mcpserve_resumed, reserved), MCPSERVE_RESUMED_RESERVED_BYTES, false, 0, 0},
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
    CHECK_EQ_U64(test, entry->tail_record_bytes, 0);
    CHECK_EQ_U64(test, entry->tail_field_count, 0);
    CHECK(test, entry->tail_fields == NULL);
}

static void t_pending_rows_equal_the_struct(ctest_t *test) {
    expect_rows(test, &mcpserve_pending_entry, pending_rows, sizeof pending_rows / sizeof pending_rows[0]);
}

static void t_resumed_rows_equal_the_struct(ctest_t *test) {
    expect_rows(test, &mcpserve_resumed_entry, resumed_rows, sizeof resumed_rows / sizeof resumed_rows[0]);
}

static void t_entries_carry_their_fixed_size_tail_border_and_use(ctest_t *test) {
    expect_entry(test, &mcpserve_pending_entry, "mcpserve.pending", sizeof(mcpserve_pending));
    expect_entry(test, &mcpserve_resumed_entry, "mcpserve.resumed", sizeof(mcpserve_resumed));
    CHECK_EQ_I64(test, mcpserve_pending_entry.tail, EV_TAIL_TEXT);
    CHECK_EQ_U64(test, mcpserve_pending_entry.tail_max_bytes, MCPSERVE_PENDING_TAIL_MAX);
    CHECK_EQ_I64(test, mcpserve_resumed_entry.tail, EV_TAIL_NONE);
    CHECK_EQ_U64(test, mcpserve_resumed_entry.tail_max_bytes, 0);
}

static void t_fixed_sizes_and_tail_maxima_equal_the_plan(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(mcpserve_pending), 40);
    CHECK_EQ_U64(test, sizeof(mcpserve_resumed), 16);
    CHECK_EQ_U64(test, MCPSERVE_PENDING_TAIL_MAX, 65464);
    CHECK_EQ_U64(test, evcat_payload_max(&mcpserve_pending_entry), 40 + 65464);
    CHECK_EQ_U64(test, evcat_payload_max(&mcpserve_resumed_entry), 16);
}

static void t_every_entry_passes_the_layout_rules(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_entry_check(&mcpserve_pending_entry, &report), EVCAT_OK);
    CHECK_EQ_I64(test, evcat_entry_check(&mcpserve_resumed_entry, &report), EVCAT_OK);
}

static void t_pending_tail_part_rows_are_in_plan_order(ctest_t *test) {
    static const char *const order[] = {"id_bytes", "version_bytes", "method_bytes", "name_bytes", "email_bytes", "args_bytes"};
    size_t next = 0;
    for (size_t index = 0; index < mcpserve_pending_entry.field_count; index++) {
        if (mcpserve_pending_entry.fields[index].role != EV_TAIL_PART) continue;
        CHECK_EQ_STR(test, mcpserve_pending_entry.fields[index].name, order[next]);
        next++;
    }
    CHECK_EQ_U64(test, next, sizeof order / sizeof order[0]);
}

static void t_pending_record_keeps_its_size_and_every_other_offset(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(mcpserve_pending), MCPSERVE_PENDING_BYTES);
    CHECK_EQ_U64(test, offsetof(mcpserve_pending, email_bytes), 32);
    CHECK_EQ_U64(test, offsetof(mcpserve_pending, headers), 34);
    CHECK_EQ_U64(test, offsetof(mcpserve_pending, reserved), 35);
    CHECK_EQ_U64(test, offsetof(mcpserve_pending, args_bytes), 36);
    CHECK_EQ_U64(test, sizeof(((mcpserve_pending *)0)->headers), 1);
    CHECK_EQ_U64(test, sizeof(((mcpserve_pending *)0)->reserved), 1);
}

static void t_state_and_outcome_codes_are_one_and_two(ctest_t *test) {
    CHECK_EQ_U64(test, MCPSERVE_SENT, 1);
    CHECK_EQ_U64(test, MCPSERVE_PARKED, 2);
    CHECK_EQ_U64(test, MCPSERVE_RESUMED_SENT, 1);
    CHECK_EQ_U64(test, MCPSERVE_RESUMED_REFUSED, 2);
}

CTEST_SUITE("mcpserve_rows",
            {"pending_rows_equal_the_struct", t_pending_rows_equal_the_struct},
            {"resumed_rows_equal_the_struct", t_resumed_rows_equal_the_struct},
            {"entries_carry_their_fixed_size_tail_border_and_use", t_entries_carry_their_fixed_size_tail_border_and_use},
            {"fixed_sizes_and_tail_maxima_equal_the_plan", t_fixed_sizes_and_tail_maxima_equal_the_plan},
            {"every_entry_passes_the_layout_rules", t_every_entry_passes_the_layout_rules},
            {"pending_tail_part_rows_are_in_plan_order", t_pending_tail_part_rows_are_in_plan_order},
            {"pending_record_keeps_its_size_and_every_other_offset", t_pending_record_keeps_its_size_and_every_other_offset},
            {"state_and_outcome_codes_are_one_and_two", t_state_and_outcome_codes_are_one_and_two})
