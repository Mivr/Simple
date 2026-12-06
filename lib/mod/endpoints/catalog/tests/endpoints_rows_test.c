#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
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
    {"address.system", EV_U16, EV_PLAIN, offsetof(endpoints_verdict, address.system), 1, true, 1, CALL_SYSTEM_MAX},
    {"address.slot", EV_U16, EV_PLAIN, offsetof(endpoints_verdict, address.slot), 1, true, 1, CALL_SLOT_MAX},
    {"row_kind", EV_U8, EV_PLAIN, offsetof(endpoints_verdict, row_kind), 1, true, DECLARE_TOOL, DECLARE_ENDPOINT},
    {"verdict", EV_U8, EV_PLAIN, offsetof(endpoints_verdict, verdict), 1, true, ENDPOINTS_ACCEPTED, ENDPOINTS_MALFORMED},
    {"row", EV_U16, EV_PLAIN, offsetof(endpoints_verdict, row), 1, true, 0, DECLARE_ROW_MAX},
    {"generation", EV_U32, EV_PLAIN, offsetof(endpoints_verdict, generation), 1, false, 0, 0},
    {"reserved", EV_U32, EV_RESERVED, offsetof(endpoints_verdict, reserved), 1, false, 0, 0},
    {"hash", EV_U8, EV_PLAIN, offsetof(endpoints_verdict, hash), ENDPOINTS_HASH_BYTES, false, 0, 0},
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

static void t_verdict_rows_equal_the_struct(ctest_t *test) {
    size_t want_count = sizeof rows / sizeof rows[0];
    CHECK_EQ_U64(test, endpoints_verdict_entry.field_count, want_count);
    for (size_t index = 0; index < want_count && index < endpoints_verdict_entry.field_count; index++) {
        expect_row(test, &endpoints_verdict_entry.fields[index], &rows[index]);
    }
}

static void t_entry_carries_its_name_fixed_size_no_tail_border_and_use(ctest_t *test) {
    CHECK_EQ_STR(test, endpoints_verdict_entry.name, "endpoints.verdict");
    CHECK_EQ_I64(test, endpoints_verdict_entry.border, EV_EXTERNAL);
    CHECK_EQ_I64(test, endpoints_verdict_entry.use, EV_CONSUMED);
    CHECK_EQ_U64(test, endpoints_verdict_entry.fixed_bytes, sizeof(endpoints_verdict));
    CHECK_EQ_I64(test, endpoints_verdict_entry.tail, EV_TAIL_NONE);
    CHECK_EQ_U64(test, endpoints_verdict_entry.tail_max_bytes, 0);
    CHECK_EQ_U64(test, endpoints_verdict_entry.tail_record_bytes, 0);
    CHECK_EQ_U64(test, endpoints_verdict_entry.tail_field_count, 0);
    CHECK(test, endpoints_verdict_entry.tail_fields == NULL);
}

static void t_catalog_lists_the_one_entry_first(ctest_t *test) {
    CHECK_EQ_STR(test, endpoints_library.name, "endpoints");
    CHECK_EQ_I64(test, endpoints_library.scope, EV_SCOPE_LIBRARY);
    CHECK_EQ_U64(test, endpoints_library.entry_count, 1);
    CHECK(test, endpoints_library.entries[0] == &endpoints_verdict_entry);
}

static void t_fixed_size_offsets_and_payload_maximum_equal_the_plan(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(endpoints_verdict), 48);
    CHECK_EQ_U64(test, offsetof(endpoints_verdict, address), 0);
    CHECK_EQ_U64(test, offsetof(endpoints_verdict, row_kind), 4);
    CHECK_EQ_U64(test, offsetof(endpoints_verdict, verdict), 5);
    CHECK_EQ_U64(test, offsetof(endpoints_verdict, row), 6);
    CHECK_EQ_U64(test, offsetof(endpoints_verdict, generation), 8);
    CHECK_EQ_U64(test, offsetof(endpoints_verdict, reserved), 12);
    CHECK_EQ_U64(test, offsetof(endpoints_verdict, hash), 16);
    CHECK_EQ_U64(test, sizeof(((endpoints_verdict *)0)->hash), 32);
    CHECK_EQ_U64(test, evcat_payload_max(&endpoints_verdict_entry), 48);
}

static void t_entry_passes_the_layout_rules(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_entry_check(&endpoints_verdict_entry, &report), EVCAT_OK);
}

static void t_constants_equal_the_plan(ctest_t *test) {
    CHECK_EQ_I64(test, ENDPOINTS_VERDICT_BYTES, 48);
    CHECK_EQ_I64(test, ENDPOINTS_HASH_BYTES, 32);
    CHECK_EQ_I64(test, ENDPOINTS_ACCEPTED, 1);
    CHECK_EQ_I64(test, ENDPOINTS_NOT_FRONT, 2);
    CHECK_EQ_I64(test, ENDPOINTS_SECOND_SERVER, 3);
    CHECK_EQ_I64(test, ENDPOINTS_NAME_TAKEN, 4);
    CHECK_EQ_I64(test, ENDPOINTS_FULL, 5);
    CHECK_EQ_I64(test, ENDPOINTS_MALFORMED, 6);
    CHECK_EQ_I64(test, ENDPOINTS_ROWS_MAX, 8);
    CHECK_EQ_I64(test, ENDPOINTS_PATH_MAX, 64);
}

CTEST_SUITE("endpoints_rows",
            {"verdict_rows_equal_the_struct", t_verdict_rows_equal_the_struct},
            {"entry_carries_its_name_fixed_size_no_tail_border_and_use", t_entry_carries_its_name_fixed_size_no_tail_border_and_use},
            {"catalog_lists_the_one_entry_first", t_catalog_lists_the_one_entry_first},
            {"fixed_size_offsets_and_payload_maximum_equal_the_plan", t_fixed_size_offsets_and_payload_maximum_equal_the_plan},
            {"entry_passes_the_layout_rules", t_entry_passes_the_layout_rules},
            {"constants_equal_the_plan", t_constants_equal_the_plan})
