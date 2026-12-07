#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evcat/tests/fixtures/fixtures.h"
#include "lib/rt/evcat/tests/kit.h"
#include "lib/rt/evdecl/evdecl.h"

static void check_tail(ctest_t *test, const kit_entry *copy, evcat_rc want) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_entry_check(&copy->entry, &report), want);
    CHECK_EQ_U64(test, report.field, EVCAT_NO_INDEX);
}

static void t_tail_none_with_sizes_fields_or_roles(ctest_t *test) {
    kit_entry *copy = kit_entry_copy(0, &evcat_counts_added_entry);
    copy->entry.tail_max_bytes = 8;
    check_tail(test, copy, EVCAT_TAIL);
    copy = kit_entry_copy(0, &evcat_counts_added_entry);
    copy->entry.tail_record_bytes = 8;
    check_tail(test, copy, EVCAT_TAIL);
    copy = kit_entry_copy(0, &evcat_counts_added_entry);
    copy->entry.tail_fields = probe_nested_entry.tail_fields;
    copy->entry.tail_field_count = 1;
    check_tail(test, copy, EVCAT_TAIL);
    copy = kit_entry_copy(0, &evcat_counts_added_entry);
    copy->fields[2].role = EV_TAIL_PART;
    check_tail(test, copy, EVCAT_TAIL);
    copy->fields[2].role = EV_TAIL_COUNT;
    check_tail(test, copy, EVCAT_TAIL);
}

static void t_tail_text_without_part_field(ctest_t *test) {
    kit_entry *copy = kit_entry_copy(0, &evcat_counts_add_entry);
    copy->fields[3].role = EV_PLAIN;
    check_tail(test, copy, EVCAT_TAIL);
}

static void t_tail_text_with_zero_max_records_or_count(ctest_t *test) {
    kit_entry *copy = kit_entry_copy(0, &evcat_counts_add_entry);
    copy->entry.tail_max_bytes = 0;
    check_tail(test, copy, EVCAT_TAIL);
    copy = kit_entry_copy(0, &evcat_counts_add_entry);
    copy->entry.tail_fields = probe_nested_entry.tail_fields;
    copy->entry.tail_field_count = 1;
    check_tail(test, copy, EVCAT_TAIL);
    copy = kit_entry_copy(0, &evcat_counts_add_entry);
    copy->entry.tail_record_bytes = 8;
    check_tail(test, copy, EVCAT_TAIL);
    copy = kit_entry_copy(0, &evcat_roll_present_entry);
    copy->fields[2].role = EV_TAIL_COUNT;
    check_tail(test, copy, EVCAT_TAIL);
}

static void t_tail_records_count_roles(ctest_t *test) {
    kit_entry *copy = kit_entry_copy(0, &probe_nested_entry);
    copy->fields[4].role = EV_PLAIN;
    check_tail(test, copy, EVCAT_TAIL);
    copy->fields[4].role = EV_TAIL_COUNT;
    copy->fields[0].role = EV_TAIL_COUNT;
    check_tail(test, copy, EVCAT_TAIL);
    copy->fields[0].role = EV_TAIL_PART;
    check_tail(test, copy, EVCAT_TAIL);
}

static void t_tail_records_sizes(ctest_t *test) {
    kit_entry *copy = kit_entry_copy(0, &probe_nested_entry);
    copy->entry.tail_max_bytes = 60;
    check_tail(test, copy, EVCAT_TAIL);
    copy = kit_entry_copy(0, &probe_nested_entry);
    copy->entry.tail_record_bytes = 0;
    copy->entry.tail_field_count = 0;
    check_tail(test, copy, EVCAT_TAIL);
}

static void t_tail_needs_fixed_part_multiple_of_eight(ctest_t *test) {
    kit_entry *copy = kit_entry_copy(0, &evcat_desk_waiting_entry);
    copy->entry.fixed_bytes = 4;
    copy->entry.field_count = 1;
    check_tail(test, copy, EVCAT_OK);
    copy->fields[0].role = EV_TAIL_PART;
    copy->entry.tail = EV_TAIL_TEXT;
    copy->entry.tail_max_bytes = 16;
    check_tail(test, copy, EVCAT_TAIL);
    copy->entry.fixed_bytes = 8;
    copy->entry.field_count = 2;
    check_tail(test, copy, EVCAT_OK);
}

static void t_tail_form_outside_enum(ctest_t *test) {
    kit_entry *copy = kit_entry_copy(0, &evcat_counts_added_entry);
    copy->entry.tail = (ev_tail_form)(EV_TAIL_RECORDS + 1);
    check_tail(test, copy, EVCAT_TAIL);
}

static void t_too_large_past_sixty_four_kilobytes(ctest_t *test) {
    kit_entry *copy = kit_entry_copy(0, &evcat_counts_add_entry);
    copy->entry.tail_max_bytes = EV_MAX_EVENT_BYTES - EV_HEAD_BYTES - 24;
    check_tail(test, copy, EVCAT_OK);
    copy->entry.tail_max_bytes += 1;
    check_tail(test, copy, EVCAT_TOO_LARGE);
    copy->entry.tail_max_bytes = UINT32_MAX;
    check_tail(test, copy, EVCAT_TOO_LARGE);
    copy = kit_entry_copy(0, &probe_nested_entry);
    copy->entry.tail_max_bytes = UINT32_MAX - 7;
    check_tail(test, copy, EVCAT_TOO_LARGE);
}

static void t_largest_entry_fits_exactly(ctest_t *test) {
    kit_entry *copy = kit_entry_copy(0, &probe_nested_entry);
    copy->fields[5].count = (EV_MAX_FIXED_BYTES - 28) / 4;
    copy->entry.fixed_bytes = EV_MAX_FIXED_BYTES;
    copy->entry.tail_max_bytes = EV_MAX_EVENT_BYTES - EV_HEAD_BYTES - EV_MAX_FIXED_BYTES;
    check_tail(test, copy, EVCAT_OK);
    CHECK_EQ_U64(test, evcat_payload_max(&copy->entry), EV_MAX_PAYLOAD_BYTES);
}

CTEST_SUITE("evcat_tail",
            {"tail_none_with_sizes_fields_or_roles", t_tail_none_with_sizes_fields_or_roles},
            {"tail_text_without_part_field", t_tail_text_without_part_field},
            {"tail_text_with_zero_max_records_or_count", t_tail_text_with_zero_max_records_or_count},
            {"tail_records_count_roles", t_tail_records_count_roles},
            {"tail_records_sizes", t_tail_records_sizes},
            {"tail_needs_fixed_part_multiple_of_eight", t_tail_needs_fixed_part_multiple_of_eight},
            {"tail_form_outside_enum", t_tail_form_outside_enum},
            {"too_large_past_sixty_four_kilobytes", t_too_large_past_sixty_four_kilobytes},
            {"largest_entry_fits_exactly", t_largest_entry_fits_exactly})
