#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"

static void check_rows(ctest_t *test, const ev_entry *entry, const ev_field *expected, uint16_t count) {
    CHECK_EQ_U64(test, entry->field_count, count);
    for (uint16_t index = 0; index < count && index < entry->field_count; index++) {
        const ev_field *row = &entry->fields[index];
        CHECK_EQ_STR(test, row->name, expected[index].name);
        CHECK_EQ_I64(test, row->scalar, expected[index].scalar);
        CHECK_EQ_I64(test, row->role, expected[index].role);
        CHECK_EQ_U64(test, row->offset, expected[index].offset);
        CHECK_EQ_U64(test, row->count, expected[index].count);
        CHECK_EQ_I64(test, row->bounded, expected[index].bounded);
        CHECK_EQ_I64(test, row->low, expected[index].low);
        CHECK_EQ_I64(test, row->high, expected[index].high);
    }
}

static void check_shape(ctest_t *test, const ev_entry *entry, uint32_t fixed, uint32_t tail_max) {
    CHECK_EQ_U64(test, entry->fixed_bytes, fixed);
    CHECK_EQ_U64(test, entry->tail_max_bytes, tail_max);
    CHECK_EQ_I64(test, entry->tail, tail_max == 0 ? EV_TAIL_NONE : EV_TAIL_TEXT);
    CHECK_EQ_U64(test, evcat_payload_max(entry), fixed + tail_max);
}

static const ev_field identifier = {.name = "event_id", .scalar = EV_U8, .offset = 0, .count = CALENDAR_ID_BYTES};

static void t_put_event_rows_equal_the_struct_and_bound_nothing(ctest_t *test) {
    const ev_field expected[] = {
        identifier,
        {.name = "start_utc", .scalar = EV_I64, .offset = 16, .count = 1},
        {.name = "end_utc", .scalar = EV_I64, .offset = 24, .count = 1},
        {.name = "brand", .scalar = EV_U8, .offset = 32, .count = 1},
        {.name = "extra_brands", .scalar = EV_U8, .offset = 33, .count = 1},
        {.name = "status", .scalar = EV_U8, .offset = 34, .count = 1},
        {.name = "kind", .scalar = EV_U8, .offset = 35, .count = 1},
        {.name = "flags", .scalar = EV_U8, .offset = 36, .count = 1},
        {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = 37, .count = 3},
    };
    check_rows(test, &calendar_put_event_entry, expected, 9);
    check_shape(test, &calendar_put_event_entry, CALENDAR_CORE_BYTES, 0);
}

static void t_event_set_rows_equal_the_struct_and_bound_the_four_enumerations(ctest_t *test) {
    const ev_field expected[] = {
        identifier,
        {.name = "start_utc", .scalar = EV_I64, .offset = 16, .count = 1},
        {.name = "end_utc", .scalar = EV_I64, .offset = 24, .count = 1},
        {.name = "brand", .scalar = EV_U8, .offset = 32, .count = 1, .bounded = true, .low = 1, .high = 8},
        {.name = "extra_brands", .scalar = EV_U8, .offset = 33, .count = 1},
        {.name = "status", .scalar = EV_U8, .offset = 34, .count = 1, .bounded = true, .low = 0, .high = 4},
        {.name = "kind", .scalar = EV_U8, .offset = 35, .count = 1, .bounded = true, .low = 0, .high = 3},
        {.name = "flags", .scalar = EV_U8, .offset = 36, .count = 1, .bounded = true, .low = 0, .high = 1},
        {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = 37, .count = 3},
    };
    check_rows(test, &calendar_event_set_entry, expected, 9);
    check_shape(test, &calendar_event_set_entry, CALENDAR_CORE_BYTES, 0);
}

static void t_event_text_rows_are_one_part_of_at_most_56_bytes(ctest_t *test) {
    const ev_field expected[] = {
        identifier,
        {.name = "text_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = 16, .count = 1, .bounded = true,
         .low = 0, .high = 56},
        {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = 18, .count = 6},
    };
    const ev_entry *const entries[] = {&calendar_put_name_entry, &calendar_put_slug_entry, &calendar_event_named_entry,
                                       &calendar_event_slugged_entry};
    for (size_t index = 0; index < 4; index++) {
        check_rows(test, entries[index], expected, 3);
        check_shape(test, entries[index], CALENDAR_TEXT_BYTES, CALENDAR_TEXT_MAX);
    }
}

static void t_series_text_rows_are_one_part_of_at_most_56_bytes(ctest_t *test) {
    const ev_field expected[] = {
        {.name = "series_id", .scalar = EV_U8, .offset = 0, .count = CALENDAR_ID_BYTES},
        {.name = "name_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = 16, .count = 1, .bounded = true,
         .low = 0, .high = 56},
        {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = 18, .count = 6},
    };
    check_rows(test, &calendar_put_series_entry, expected, 3);
    check_rows(test, &calendar_series_set_entry, expected, 3);
    check_shape(test, &calendar_put_series_entry, CALENDAR_SERIES_BYTES, CALENDAR_TEXT_MAX);
    check_shape(test, &calendar_series_set_entry, CALENDAR_SERIES_BYTES, CALENDAR_TEXT_MAX);
}

static void t_brand_rows_are_a_name_part_and_a_url_part(ctest_t *test) {
    const ev_field put[] = {
        {.name = "brand", .scalar = EV_U8, .offset = 0, .count = 1},
        {.name = "name_bytes", .scalar = EV_U8, .role = EV_TAIL_PART, .offset = 1, .count = 1, .bounded = true,
         .low = 0, .high = 28},
        {.name = "url_bytes", .scalar = EV_U8, .role = EV_TAIL_PART, .offset = 2, .count = 1, .bounded = true,
         .low = 0, .high = 40},
        {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = 3, .count = 5},
    };
    ev_field set[4];
    for (size_t index = 0; index < 4; index++) set[index] = put[index];
    set[0].bounded = true;
    set[0].low = 1;
    set[0].high = 8;
    check_rows(test, &calendar_put_brand_entry, put, 4);
    check_rows(test, &calendar_brand_set_entry, set, 4);
    check_shape(test, &calendar_put_brand_entry, CALENDAR_BRAND_BYTES, CALENDAR_BRAND_TEXT_MAX);
    check_shape(test, &calendar_brand_set_entry, CALENDAR_BRAND_BYTES, CALENDAR_BRAND_TEXT_MAX);
}

static void t_id_and_series_rows_equal_the_structs(ctest_t *test) {
    const ev_field pair[] = {identifier, {.name = "series_id", .scalar = EV_U8, .offset = 16, .count = CALENDAR_ID_BYTES}};
    const ev_field series[] = {{.name = "series_id", .scalar = EV_U8, .offset = 0, .count = CALENDAR_ID_BYTES}};
    check_rows(test, &calendar_drop_event_entry, &identifier, 1);
    check_rows(test, &calendar_event_removed_entry, &identifier, 1);
    check_rows(test, &calendar_drop_series_entry, series, 1);
    check_rows(test, &calendar_series_removed_entry, series, 1);
    check_rows(test, &calendar_put_event_series_entry, pair, 2);
    check_rows(test, &calendar_event_series_set_entry, pair, 2);
    check_shape(test, &calendar_put_event_series_entry, CALENDAR_EVENT_SERIES_BYTES, 0);
    check_shape(test, &calendar_drop_series_entry, CALENDAR_EVENT_ID_BYTES, 0);
}

static void t_gap_rows_equal_the_struct_for_both_drops(ctest_t *test) {
    const ev_field expected[] = {
        {.name = "after", .scalar = EV_U8, .offset = 0, .count = CALENDAR_ID_BYTES},
        {.name = "before", .scalar = EV_U8, .offset = 16, .count = CALENDAR_ID_BYTES},
        {.name = "bounds", .scalar = EV_U8, .offset = 32, .count = 1},
        {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = 33, .count = 7},
    };
    check_rows(test, &calendar_drop_event_gap_entry, expected, 4);
    check_rows(test, &calendar_drop_series_gap_entry, expected, 4);
    check_shape(test, &calendar_drop_event_gap_entry, CALENDAR_GAP_BYTES, 0);
    check_shape(test, &calendar_drop_series_gap_entry, CALENDAR_GAP_BYTES, 0);
}

static void t_rejected_rows_bound_the_reason_to_the_five_codes(ctest_t *test) {
    const ev_field expected[] = {
        {.name = "subject", .scalar = EV_U8, .offset = 0, .count = CALENDAR_ID_BYTES},
        {.name = "reason", .scalar = EV_U8, .offset = 16, .count = 1, .bounded = true, .low = 1, .high = 5},
        {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = 17, .count = 7},
    };
    check_rows(test, &calendar_rejected_entry, expected, 3);
    check_shape(test, &calendar_rejected_entry, CALENDAR_REJECTED_BYTES, 0);
}

static void t_the_reason_codes_hold_the_old_values(ctest_t *test) {
    CHECK_EQ_U64(test, CALENDAR_REJECTED_FULL, 1);
    CHECK_EQ_U64(test, CALENDAR_REJECTED_BAD_BRAND, 2);
    CHECK_EQ_U64(test, CALENDAR_REJECTED_BAD_TIME, 3);
    CHECK_EQ_U64(test, CALENDAR_REJECTED_BAD_TEXT, 4);
    CHECK_EQ_U64(test, CALENDAR_REJECTED_BAD_SERIES, 5);
    CHECK_EQ_U64(test, CALENDAR_GAP_FROM_LOWEST, 1);
    CHECK_EQ_U64(test, CALENDAR_GAP_TO_HIGHEST, 2);
}

CTEST_SUITE("calendar_rows",
            {"put_event_rows_equal_the_struct_and_bound_nothing", t_put_event_rows_equal_the_struct_and_bound_nothing},
            {"event_set_rows_equal_the_struct_and_bound_the_four_enumerations",
             t_event_set_rows_equal_the_struct_and_bound_the_four_enumerations},
            {"event_text_rows_are_one_part_of_at_most_56_bytes", t_event_text_rows_are_one_part_of_at_most_56_bytes},
            {"series_text_rows_are_one_part_of_at_most_56_bytes", t_series_text_rows_are_one_part_of_at_most_56_bytes},
            {"brand_rows_are_a_name_part_and_a_url_part", t_brand_rows_are_a_name_part_and_a_url_part},
            {"id_and_series_rows_equal_the_structs", t_id_and_series_rows_equal_the_structs},
            {"gap_rows_equal_the_struct_for_both_drops", t_gap_rows_equal_the_struct_for_both_drops},
            {"rejected_rows_bound_the_reason_to_the_five_codes", t_rejected_rows_bound_the_reason_to_the_five_codes},
            {"the_reason_codes_hold_the_old_values", t_the_reason_codes_hold_the_old_values})
