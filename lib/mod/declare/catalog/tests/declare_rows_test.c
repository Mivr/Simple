#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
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

static const row_expect rows[] = {
    {"address.system", EV_U16, EV_PLAIN, offsetof(declare_row, address.system), 1, true, 1, CALL_SYSTEM_MAX},
    {"address.slot", EV_U16, EV_PLAIN, offsetof(declare_row, address.slot), 1, true, 1, CALL_SLOT_MAX},
    {"row_kind", EV_U8, EV_PLAIN, offsetof(declare_row, row_kind), 1, true, DECLARE_TOOL, DECLARE_ENDPOINT},
    {"reserved", EV_U8, EV_RESERVED, offsetof(declare_row, reserved), 1, false, 0, 0},
    {"row", EV_U16, EV_PLAIN, offsetof(declare_row, row), 1, true, 0, DECLARE_ROW_MAX},
    {"wire_bytes", EV_U32, EV_TAIL_PART, offsetof(declare_row, wire_bytes), 1, true, 0, DECLARE_WIRE_MAX},
    {"reserved_wire", EV_U32, EV_RESERVED, offsetof(declare_row, reserved_wire), 1, false, 0, 0},
    {"hash", EV_U8, EV_PLAIN, offsetof(declare_row, hash), DECLARE_HASH_BYTES, false, 0, 0},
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

static void t_row_rows_equal_the_struct(ctest_t *test) {
    size_t want_count = sizeof rows / sizeof rows[0];
    CHECK_EQ_U64(test, declare_row_entry.field_count, want_count);
    for (size_t index = 0; index < want_count && index < declare_row_entry.field_count; index++) {
        expect_row(test, &declare_row_entry.fields[index], &rows[index]);
    }
}

static void t_entry_carries_its_name_fixed_size_tail_border_and_use(ctest_t *test) {
    CHECK_EQ_STR(test, declare_row_entry.name, "declare.row");
    CHECK_EQ_I64(test, declare_row_entry.border, EV_EXTERNAL);
    CHECK_EQ_I64(test, declare_row_entry.use, EV_CONSUMED);
    CHECK_EQ_U64(test, declare_row_entry.fixed_bytes, sizeof(declare_row));
    CHECK_EQ_I64(test, declare_row_entry.tail, EV_TAIL_TEXT);
    CHECK_EQ_U64(test, declare_row_entry.tail_max_bytes, DECLARE_WIRE_MAX);
    CHECK_EQ_U64(test, declare_row_entry.tail_record_bytes, 0);
    CHECK_EQ_U64(test, declare_row_entry.tail_field_count, 0);
    CHECK(test, declare_row_entry.tail_fields == NULL);
}

static void t_catalog_lists_the_one_entry_first(ctest_t *test) {
    CHECK_EQ_U64(test, declare_library.entry_count, 1);
    CHECK(test, declare_library.entries[0] == &declare_row_entry);
}

static void t_fixed_size_offsets_and_tail_maximum_equal_the_plan(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(declare_row), 48);
    CHECK_EQ_U64(test, offsetof(declare_row, address), 0);
    CHECK_EQ_U64(test, offsetof(declare_row, row_kind), 4);
    CHECK_EQ_U64(test, offsetof(declare_row, reserved), 5);
    CHECK_EQ_U64(test, offsetof(declare_row, row), 6);
    CHECK_EQ_U64(test, offsetof(declare_row, wire_bytes), 8);
    CHECK_EQ_U64(test, offsetof(declare_row, reserved_wire), 12);
    CHECK_EQ_U64(test, offsetof(declare_row, hash), 16);
    CHECK_EQ_U64(test, sizeof(((declare_row *)0)->hash), 32);
    CHECK_EQ_U64(test, evcat_payload_max(&declare_row_entry), 48 + 32768);
}

static void t_entry_passes_the_layout_rules(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_entry_check(&declare_row_entry, &report), EVCAT_OK);
}

static void t_constants_equal_the_plan(ctest_t *test) {
    CHECK_EQ_I64(test, DECLARE_ROW_BYTES, 48);
    CHECK_EQ_I64(test, DECLARE_WIRE_MAX, 32768);
    CHECK_EQ_I64(test, DECLARE_HASH_BYTES, 32);
    CHECK_EQ_I64(test, DECLARE_ROW_MAX, 191);
    CHECK_EQ_I64(test, DECLARE_TOOL, 1);
    CHECK_EQ_I64(test, DECLARE_FAMILY, 2);
    CHECK_EQ_I64(test, DECLARE_ACTION, 3);
    CHECK_EQ_I64(test, DECLARE_SERVER, 4);
    CHECK_EQ_I64(test, DECLARE_ENDPOINT, 5);
}

CTEST_SUITE("declare_rows",
            {"row_rows_equal_the_struct", t_row_rows_equal_the_struct},
            {"entry_carries_its_name_fixed_size_tail_border_and_use", t_entry_carries_its_name_fixed_size_tail_border_and_use},
            {"catalog_lists_the_one_entry_first", t_catalog_lists_the_one_entry_first},
            {"fixed_size_offsets_and_tail_maximum_equal_the_plan", t_fixed_size_offsets_and_tail_maximum_equal_the_plan},
            {"entry_passes_the_layout_rules", t_entry_passes_the_layout_rules},
            {"constants_equal_the_plan", t_constants_equal_the_plan})
