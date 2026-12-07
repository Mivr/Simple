#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evcat/tests/fixtures/fixtures.h"
#include "lib/rt/evcat/tests/kit.h"
#include "lib/rt/evdecl/evdecl.h"

static void check_at(ctest_t *test, const kit_entry *copy, evcat_rc want, evcat_report where) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_entry_check(&copy->entry, &report), want);
    CHECK_EQ_I64(test, report.result, want);
    CHECK_EQ_U64(test, report.field, where.field);
    CHECK_EQ_U64(test, report.in_tail, where.in_tail);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static evcat_report fixed_at(uint16_t field) {
    evcat_report where = {.result = EVCAT_OK, .entry = EVCAT_NO_INDEX, .field = field, .in_tail = false};
    return where;
}

static evcat_report tail_at(uint16_t field) {
    evcat_report where = {.result = EVCAT_OK, .entry = EVCAT_NO_INDEX, .field = field, .in_tail = true};
    return where;
}

static void t_ok_reports_no_field(ctest_t *test) {
    kit_entry *copy = kit_entry_copy(0, &probe_nested_entry);
    check_at(test, copy, EVCAT_OK, fixed_at(EVCAT_NO_INDEX));
}

static void t_field_name_grammar(ctest_t *test) {
    static const char *const bad_names[] = {"", "Ticket", "1ticket", "ticket.", "call..scope", "tick-et", NULL};
    kit_entry *copy = kit_entry_copy(0, &evcat_counts_add_entry);
    for (size_t index = 0; index < sizeof bad_names / sizeof bad_names[0]; index++) {
        copy->fields[2].name = bad_names[index];
        check_at(test, copy, EVCAT_FIELD_NAME, fixed_at(2));
    }
    copy = kit_entry_copy(0, &probe_nested_entry);
    copy->tail_fields[0].name = "Value";
    check_at(test, copy, EVCAT_FIELD_NAME, tail_at(0));
}

static void t_field_twice_within_one_part(ctest_t *test) {
    kit_entry *copy = kit_entry_copy(0, &evcat_counts_add_entry);
    copy->fields[2].name = "ticket";
    check_at(test, copy, EVCAT_FIELD_TWICE, fixed_at(2));
    copy = kit_entry_copy(0, &probe_nested_entry);
    copy->tail_fields[0].name = "count";
    check_at(test, copy, EVCAT_OK, fixed_at(EVCAT_NO_INDEX));
}

static void t_scalar_outside_enum_or_zero_count(ctest_t *test) {
    kit_entry *copy = kit_entry_copy(0, &evcat_counts_add_entry);
    copy->fields[1].scalar = (ev_scalar)0;
    check_at(test, copy, EVCAT_SCALAR, fixed_at(1));
    copy->fields[1].scalar = (ev_scalar)(EV_CHAR + 1);
    check_at(test, copy, EVCAT_SCALAR, fixed_at(1));
    copy = kit_entry_copy(0, &evcat_counts_add_entry);
    copy->fields[4].count = 0;
    check_at(test, copy, EVCAT_SCALAR, fixed_at(4));
}

static void t_alignment_of_each_offset(ctest_t *test) {
    kit_entry *copy = kit_entry_copy(0, &evcat_counts_add_entry);
    copy->fields[3].offset = 17;
    check_at(test, copy, EVCAT_ALIGNMENT, fixed_at(3));
    copy = kit_entry_copy(0, &probe_nested_entry);
    copy->tail_fields[0].offset = 4;
    check_at(test, copy, EVCAT_ALIGNMENT, tail_at(0));
}

static void t_padding_gap_overlap_and_coverage(ctest_t *test) {
    kit_entry *copy = kit_entry_copy(0, &evcat_counts_add_entry);
    copy->fields[4].count = 5;
    check_at(test, copy, EVCAT_PADDING, fixed_at(EVCAT_NO_INDEX));
    copy->fields[4].count = 6;
    copy->fields[1].offset = 12;
    copy->fields[2].offset = 8;
    check_at(test, copy, EVCAT_PADDING, fixed_at(1));
    copy = kit_entry_copy(0, &evcat_counts_added_entry);
    copy->entry.fixed_bytes = 0;
    check_at(test, copy, EVCAT_PADDING, fixed_at(EVCAT_NO_INDEX));
    copy->entry.field_count = 0;
    check_at(test, copy, EVCAT_OK, fixed_at(EVCAT_NO_INDEX));
    copy = kit_entry_copy(0, &probe_nested_entry);
    copy->entry.tail_record_bytes = 16;
    copy->entry.tail_max_bytes = 64;
    check_at(test, copy, EVCAT_PADDING, tail_at(EVCAT_NO_INDEX));
}

static void t_fixed_too_large(ctest_t *test) {
    kit_entry *copy = kit_entry_copy(0, &evcat_counts_added_entry);
    copy->fields[3].count = 1 + (EV_MAX_FIXED_BYTES - 24) / 4 + 2;
    copy->entry.fixed_bytes = 20 + 4 * copy->fields[3].count;
    check_at(test, copy, EVCAT_FIXED_TOO_LARGE, fixed_at(EVCAT_NO_INDEX));
    copy->fields[3].count = (EV_MAX_FIXED_BYTES - 20) / 4;
    copy->entry.fixed_bytes = EV_MAX_FIXED_BYTES;
    check_at(test, copy, EVCAT_OK, fixed_at(EVCAT_NO_INDEX));
}

static void t_role_part_and_count_need_small_unsigned_scalars(ctest_t *test) {
    kit_entry *copy = kit_entry_copy(0, &evcat_counts_add_entry);
    copy->fields[2].role = EV_TAIL_PART;
    check_at(test, copy, EVCAT_ROLE, fixed_at(2));
    copy->fields[2].role = EV_PLAIN;
    copy->fields[0].role = EV_TAIL_PART;
    check_at(test, copy, EVCAT_ROLE, fixed_at(0));
    copy = kit_entry_copy(0, &evcat_counts_add_entry);
    copy->fields[4].role = EV_TAIL_PART;
    check_at(test, copy, EVCAT_ROLE, fixed_at(4));
    copy = kit_entry_copy(0, &probe_nested_entry);
    copy->fields[3].role = EV_TAIL_COUNT;
    check_at(test, copy, EVCAT_ROLE, fixed_at(3));
    copy->fields[3].role = EV_PLAIN;
    copy->fields[3].scalar = EV_U8;
    copy->fields[3].role = EV_TAIL_COUNT;
    check_at(test, copy, EVCAT_ROLE, fixed_at(3));
}

static void t_role_reserved_signed_char_tail_and_unknown(ctest_t *test) {
    kit_entry *copy = kit_entry_copy(0, &evcat_counts_add_entry);
    copy->fields[2].role = EV_RESERVED;
    check_at(test, copy, EVCAT_ROLE, fixed_at(2));
    copy = kit_entry_copy(0, &probe_nested_entry);
    copy->fields[3].role = EV_RESERVED;
    check_at(test, copy, EVCAT_ROLE, fixed_at(3));
    copy = kit_entry_copy(0, &probe_nested_entry);
    copy->tail_fields[0].role = EV_TAIL_COUNT;
    copy->tail_fields[0].scalar = EV_U32;
    copy->tail_fields[0].count = 2;
    check_at(test, copy, EVCAT_ROLE, tail_at(0));
    copy = kit_entry_copy(0, &evcat_counts_added_entry);
    copy->fields[0].role = (ev_role)(EV_TAIL_COUNT + 1);
    check_at(test, copy, EVCAT_ROLE, fixed_at(0));
}

static void t_range_order_scalar_bounds_and_char(ctest_t *test) {
    kit_entry *copy = kit_entry_copy(0, &evcat_counts_add_entry);
    copy->fields[1].low = 5;
    copy->fields[1].high = 4;
    check_at(test, copy, EVCAT_RANGE, fixed_at(1));
    copy->fields[1].low = -1;
    copy->fields[1].high = 4;
    check_at(test, copy, EVCAT_RANGE, fixed_at(1));
    copy->fields[1].low = 0;
    copy->fields[1].high = (int64_t)UINT32_MAX + 1;
    check_at(test, copy, EVCAT_RANGE, fixed_at(1));
    copy->fields[1].high = UINT32_MAX;
    copy->fields[2].low = INT32_MIN - (int64_t)1;
    check_at(test, copy, EVCAT_RANGE, fixed_at(2));
    copy->fields[2].low = INT32_MIN;
    copy->fields[2].high = INT32_MAX;
    check_at(test, copy, EVCAT_OK, fixed_at(EVCAT_NO_INDEX));
}

static void t_range_char_and_tail_records(ctest_t *test) {
    kit_entry *copy = kit_entry_copy(0, &probe_nested_entry);
    copy->fields[3].bounded = true;
    copy->fields[3].low = 0;
    copy->fields[3].high = 127;
    check_at(test, copy, EVCAT_RANGE, fixed_at(3));
    copy = kit_entry_copy(0, &probe_nested_entry);
    copy->tail_fields[0].bounded = true;
    copy->tail_fields[0].low = INT64_MIN;
    copy->tail_fields[0].high = INT64_MAX;
    check_at(test, copy, EVCAT_OK, fixed_at(EVCAT_NO_INDEX));
    copy->fields[0].bounded = true;
    copy->fields[0].low = INT64_MIN;
    check_at(test, copy, EVCAT_RANGE, fixed_at(0));
}

static void t_unsigned_64_bounds_lie_in_signed_range(ctest_t *test) {
    kit_entry *copy = kit_entry_copy(0, &evcat_counts_added_entry);
    copy->fields[0].bounded = true;
    copy->fields[0].low = 0;
    copy->fields[0].high = INT64_MAX;
    check_at(test, copy, EVCAT_OK, fixed_at(EVCAT_NO_INDEX));
    copy->fields[0].low = -1;
    check_at(test, copy, EVCAT_RANGE, fixed_at(0));
}

CTEST_SUITE("evcat_fields",
            {"ok_reports_no_field", t_ok_reports_no_field},
            {"field_name_grammar", t_field_name_grammar},
            {"field_twice_within_one_part", t_field_twice_within_one_part},
            {"scalar_outside_enum_or_zero_count", t_scalar_outside_enum_or_zero_count},
            {"alignment_of_each_offset", t_alignment_of_each_offset},
            {"padding_gap_overlap_and_coverage", t_padding_gap_overlap_and_coverage},
            {"fixed_too_large", t_fixed_too_large},
            {"role_part_and_count_need_small_unsigned_scalars", t_role_part_and_count_need_small_unsigned_scalars},
            {"role_reserved_signed_char_tail_and_unknown", t_role_reserved_signed_char_tail_and_unknown},
            {"range_order_scalar_bounds_and_char", t_range_order_scalar_bounds_and_char},
            {"range_char_and_tail_records", t_range_char_and_tail_records},
            {"unsigned_64_bounds_lie_in_signed_range", t_unsigned_64_bounds_lie_in_signed_range})
