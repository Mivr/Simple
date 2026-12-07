#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evdecl/evdecl.h"

typedef struct expected_field {
    const char *name;
    ev_scalar scalar;
    ev_role role;
    uint32_t offset;
    uint32_t count;
    bool bounded;
    int64_t low;
    int64_t high;
} expected_field;

static const expected_field REFUSED_FIELDS[] = {
    {"at_seq", EV_U64, EV_PLAIN, 0, 1, false, 0, 0},
    {"origin_seq", EV_U64, EV_PLAIN, 8, 1, false, 0, 0},
    {"reason", EV_U16, EV_PLAIN, 16, 1, true, 1, 10},
    {"module", EV_U16, EV_PLAIN, 18, 1, false, 0, 0},
    {"kind", EV_U16, EV_PLAIN, 20, 1, false, 0, 0},
    {"emit_kind", EV_U16, EV_PLAIN, 22, 1, false, 0, 0},
    {"origin_system", EV_U16, EV_PLAIN, 24, 1, false, 0, 0},
    {"reserved", EV_U8, EV_RESERVED, 26, 6, false, 0, 0},
};

static const expected_field STARTED_FIELDS[] = {
    {"starts", EV_U64, EV_PLAIN, 0, 1, false, 0, 0},
};

static uint32_t scalar_bytes(ev_scalar scalar) {
    switch (scalar) {
    case EV_U8:
    case EV_I8:
    case EV_CHAR: return 1;
    case EV_U16:
    case EV_I16: return 2;
    case EV_U32:
    case EV_I32: return 4;
    default: return 8;
    }
}

static void check_field(ctest_t *test, const ev_field *field, const expected_field *want) {
    CHECK_EQ_STR(test, field->name, want->name);
    CHECK_EQ_U64(test, field->scalar, want->scalar);
    CHECK_EQ_U64(test, field->role, want->role);
    CHECK_EQ_U64(test, field->offset, want->offset);
    CHECK_EQ_U64(test, field->count, want->count);
    CHECK_EQ_U64(test, field->bounded, want->bounded);
    CHECK_EQ_I64(test, field->low, want->low);
    CHECK_EQ_I64(test, field->high, want->high);
}

static void check_fields(ctest_t *test, const ev_entry *entry, const expected_field *want, size_t count) {
    uint32_t next = 0;
    CHECK_EQ_U64(test, entry->field_count, count);
    for (size_t index = 0; index < count && index < entry->field_count; index++) {
        const ev_field *field = &entry->fields[index];
        check_field(test, field, &want[index]);
        CHECK_EQ_U64(test, field->offset, next);
        next = field->offset + scalar_bytes(field->scalar) * field->count;
    }
    CHECK_EQ_U64(test, next, entry->fixed_bytes);
}

static void check_no_tail(ctest_t *test, const ev_entry *entry) {
    CHECK_EQ_U64(test, entry->tail, EV_TAIL_NONE);
    CHECK_EQ_U64(test, entry->tail_max_bytes, 0);
    CHECK_EQ_U64(test, entry->tail_record_bytes, 0);
    CHECK(test, entry->tail_fields == NULL);
    CHECK_EQ_U64(test, entry->tail_field_count, 0);
}

static void t_step_refused_row_matches_its_struct_field_by_field(ctest_t *test) {
    const ev_entry *entry = &ev_rt_step_refused_entry;
    CHECK_EQ_STR(test, entry->name, "rt.step_refused");
    CHECK_EQ_U64(test, entry->fixed_bytes, sizeof(ev_step_refused));
    check_fields(test, entry, REFUSED_FIELDS, sizeof REFUSED_FIELDS / sizeof REFUSED_FIELDS[0]);
    check_no_tail(test, entry);
}

static void t_started_row_matches_its_struct_field_by_field(ctest_t *test) {
    const ev_entry *entry = &ev_rt_started_entry;
    CHECK_EQ_STR(test, entry->name, "rt.started");
    CHECK_EQ_U64(test, entry->fixed_bytes, sizeof(ev_started));
    check_fields(test, entry, STARTED_FIELDS, sizeof STARTED_FIELDS / sizeof STARTED_FIELDS[0]);
    check_no_tail(test, entry);
}

static void t_both_runtime_entries_are_external_and_recorded_only(ctest_t *test) {
    CHECK_EQ_U64(test, ev_rt_step_refused_entry.border, EV_EXTERNAL);
    CHECK_EQ_U64(test, ev_rt_step_refused_entry.use, EV_RECORDED_ONLY);
    CHECK_EQ_U64(test, ev_rt_started_entry.border, EV_EXTERNAL);
    CHECK_EQ_U64(test, ev_rt_started_entry.use, EV_RECORDED_ONLY);
}

static void t_runtime_catalog_lists_both_entries_at_their_kind_indices(ctest_t *test) {
    CHECK_EQ_STR(test, ev_rt_catalog.name, "rt");
    CHECK_EQ_U64(test, ev_rt_catalog.scope, EV_SCOPE_RUNTIME);
    CHECK_EQ_U64(test, ev_rt_catalog.entry_count, 2);
    CHECK(test, ev_rt_catalog.entries[EV_KIND_STEP_REFUSED] == &ev_rt_step_refused_entry);
    CHECK(test, ev_rt_catalog.entries[EV_KIND_STARTED] == &ev_rt_started_entry);
    CHECK_EQ_U64(test, EV_KIND_STEP_REFUSED, 0);
    CHECK_EQ_U64(test, EV_KIND_STARTED, 1);
}

static void t_runtime_catalog_has_no_libraries(ctest_t *test) {
    CHECK(test, ev_rt_catalog.libraries == NULL);
    CHECK_EQ_U64(test, ev_rt_catalog.library_count, 0);
}

static void t_reason_is_bounded_one_to_ten_and_nothing_else_is_bounded(ctest_t *test) {
    unsigned bounded = 0;
    const ev_field *reason = &ev_rt_step_refused_entry.fields[2];
    for (uint16_t index = 0; index < ev_rt_step_refused_entry.field_count; index++) {
        bounded += ev_rt_step_refused_entry.fields[index].bounded ? 1 : 0;
    }
    CHECK_EQ_STR(test, reason->name, "reason");
    CHECK(test, reason->bounded);
    CHECK_EQ_I64(test, reason->low, 1);
    CHECK_EQ_I64(test, reason->high, 10);
    CHECK_EQ_U64(test, bounded, 1);
    CHECK_EQ_U64(test, ev_rt_started_entry.fields[0].bounded, 0);
}

CTEST_SUITE("evdecl_runtime_rows",
    {"step_refused_row_matches_its_struct_field_by_field", t_step_refused_row_matches_its_struct_field_by_field},
    {"started_row_matches_its_struct_field_by_field", t_started_row_matches_its_struct_field_by_field},
    {"both_runtime_entries_are_external_and_recorded_only", t_both_runtime_entries_are_external_and_recorded_only},
    {"runtime_catalog_lists_both_entries_at_their_kind_indices", t_runtime_catalog_lists_both_entries_at_their_kind_indices},
    {"runtime_catalog_has_no_libraries", t_runtime_catalog_has_no_libraries},
    {"reason_is_bounded_one_to_ten_and_nothing_else_is_bounded", t_reason_is_bounded_one_to_ten_and_nothing_else_is_bounded})
