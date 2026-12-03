#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"

enum { PAYLOAD_CAP = 256 };

static unsigned char payload[PAYLOAD_CAP];

static evcat_validity judge(const ev_entry *entry, const void *fixed, uint32_t fixed_bytes, uint32_t length) {
    evcat_validity layout;
    memset(payload, 0, sizeof payload);
    memcpy(payload, fixed, fixed_bytes);
    layout = evcat_layout(entry, payload, length);
    if (layout != EVCAT_VALID) return layout;
    return evcat_values(entry, payload, length);
}

static calendar_event_set good_event(void) {
    return (calendar_event_set){.start_utc = INT64_MIN, .end_utc = INT64_MAX, .brand = 1, .extra_brands = 0xFF,
                                .status = CALENDAR_STATUS_MAX, .kind = CALENDAR_KIND_MAX, .flags = CALENDAR_FLAGS_MAX};
}

static void t_event_set_lowest_and_highest_values_are_valid(ctest_t *test) {
    calendar_event_set record = good_event();
    CHECK_EQ_I64(test, judge(&calendar_event_set_entry, &record, sizeof record, sizeof record), EVCAT_VALID);
    record.brand = CALENDAR_BRANDS_MAX;
    record.status = 0;
    record.kind = 0;
    record.flags = 0;
    CHECK_EQ_I64(test, judge(&calendar_event_set_entry, &record, sizeof record, sizeof record), EVCAT_VALID);
}

static void t_event_set_one_past_each_range_is_out_of_range(ctest_t *test) {
    calendar_event_set record = good_event();
    record.brand = 0;
    CHECK_EQ_I64(test, judge(&calendar_event_set_entry, &record, sizeof record, sizeof record), EVCAT_OUT_OF_RANGE);
    record.brand = CALENDAR_BRANDS_MAX + 1;
    CHECK_EQ_I64(test, judge(&calendar_event_set_entry, &record, sizeof record, sizeof record), EVCAT_OUT_OF_RANGE);
    record = good_event();
    record.status = CALENDAR_STATUS_MAX + 1;
    CHECK_EQ_I64(test, judge(&calendar_event_set_entry, &record, sizeof record, sizeof record), EVCAT_OUT_OF_RANGE);
    record = good_event();
    record.kind = CALENDAR_KIND_MAX + 1;
    CHECK_EQ_I64(test, judge(&calendar_event_set_entry, &record, sizeof record, sizeof record), EVCAT_OUT_OF_RANGE);
    record = good_event();
    record.flags = CALENDAR_FLAGS_MAX + 1;
    CHECK_EQ_I64(test, judge(&calendar_event_set_entry, &record, sizeof record, sizeof record), EVCAT_OUT_OF_RANGE);
}

static void t_put_event_carries_any_value_for_the_handler_to_reject(ctest_t *test) {
    calendar_put_event record = {.start_utc = 5, .end_utc = 1, .brand = 0, .extra_brands = 0xFF, .status = 0xFF,
                                 .kind = 0xFF, .flags = 0xFF};
    CHECK_EQ_I64(test, judge(&calendar_put_event_entry, &record, sizeof record, sizeof record), EVCAT_VALID);
    record.brand = 0xFF;
    CHECK_EQ_I64(test, judge(&calendar_put_event_entry, &record, sizeof record, sizeof record), EVCAT_VALID);
}

static void t_event_cores_have_one_length_and_zero_reserved_bytes(ctest_t *test) {
    calendar_event_set record = good_event();
    CHECK_EQ_I64(test, judge(&calendar_event_set_entry, &record, sizeof record, sizeof record - 1), EVCAT_SHORT);
    CHECK_EQ_I64(test, judge(&calendar_event_set_entry, &record, sizeof record, sizeof record + 1), EVCAT_LONG);
    CHECK_EQ_I64(test, judge(&calendar_event_set_entry, &record, sizeof record, 0), EVCAT_SHORT);
    record.reserved[2] = 1;
    CHECK_EQ_I64(test, judge(&calendar_event_set_entry, &record, sizeof record, sizeof record), EVCAT_NOT_ZERO);
    CHECK_EQ_I64(test, judge(&calendar_put_event_entry, &record, sizeof record, sizeof record), EVCAT_NOT_ZERO);
}

static void t_text_parts_of_56_bytes_fit_and_57_do_not(ctest_t *test) {
    const ev_entry *const entries[] = {&calendar_put_name_entry, &calendar_put_slug_entry, &calendar_event_named_entry,
                                       &calendar_event_slugged_entry};
    for (unsigned index = 0; index < 4; index++) {
        calendar_put_name record = {.text_bytes = CALENDAR_TEXT_MAX};
        CHECK_EQ_I64(test, judge(entries[index], &record, sizeof record, sizeof record + 56), EVCAT_VALID);
        record.text_bytes = CALENDAR_TEXT_MAX + 1;
        CHECK_EQ_I64(test, judge(entries[index], &record, sizeof record, sizeof record + 57), EVCAT_LONG);
        record.text_bytes = 0;
        CHECK_EQ_I64(test, judge(entries[index], &record, sizeof record, sizeof record), EVCAT_VALID);
    }
}

static void t_series_names_of_56_bytes_fit_and_57_do_not(ctest_t *test) {
    const ev_entry *const entries[] = {&calendar_put_series_entry, &calendar_series_set_entry};
    for (unsigned index = 0; index < 2; index++) {
        calendar_put_series record = {.name_bytes = CALENDAR_TEXT_MAX};
        CHECK_EQ_I64(test, judge(entries[index], &record, sizeof record, sizeof record + 56), EVCAT_VALID);
        record.name_bytes = CALENDAR_TEXT_MAX + 1;
        CHECK_EQ_I64(test, judge(entries[index], &record, sizeof record, sizeof record + 57), EVCAT_LONG);
        record.name_bytes = 7;
        CHECK_EQ_I64(test, judge(entries[index], &record, sizeof record, sizeof record + 6), EVCAT_TAIL_MISMATCH);
    }
}

static void t_a_text_part_longer_than_its_tail_is_a_mismatch(ctest_t *test) {
    calendar_put_name record = {.text_bytes = 10};
    CHECK_EQ_I64(test, judge(&calendar_event_named_entry, &record, sizeof record, sizeof record + 9), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, judge(&calendar_event_named_entry, &record, sizeof record, sizeof record + 11), EVCAT_TAIL_MISMATCH);
    record.reserved[5] = 1;
    CHECK_EQ_I64(test, judge(&calendar_event_named_entry, &record, sizeof record, sizeof record + 10), EVCAT_NOT_ZERO);
}

static void t_brand_name_of_28_and_url_of_40_fit_and_one_more_does_not(ctest_t *test) {
    calendar_brand_set record = {.brand = CALENDAR_BRANDS_MAX, .name_bytes = CALENDAR_BRAND_NAME_MAX,
                                 .url_bytes = CALENDAR_BRAND_URL_MAX};
    CHECK_EQ_I64(test, judge(&calendar_brand_set_entry, &record, sizeof record, sizeof record + 68), EVCAT_VALID);
    record.name_bytes = CALENDAR_BRAND_NAME_MAX + 1;
    record.url_bytes = CALENDAR_BRAND_URL_MAX - 1;
    CHECK_EQ_I64(test, judge(&calendar_brand_set_entry, &record, sizeof record, sizeof record + 68), EVCAT_OUT_OF_RANGE);
    record.name_bytes = CALENDAR_BRAND_NAME_MAX - 1;
    record.url_bytes = CALENDAR_BRAND_URL_MAX + 1;
    CHECK_EQ_I64(test, judge(&calendar_brand_set_entry, &record, sizeof record, sizeof record + 68), EVCAT_OUT_OF_RANGE);
    record.name_bytes = CALENDAR_BRAND_NAME_MAX;
    CHECK_EQ_I64(test, judge(&calendar_brand_set_entry, &record, sizeof record, sizeof record + 68), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, judge(&calendar_brand_set_entry, &record, sizeof record, sizeof record + 69), EVCAT_LONG);
}

static void t_brand_set_needs_a_brand_of_one_to_eight_and_put_brand_does_not(ctest_t *test) {
    calendar_brand_set record = {.brand = 0};
    CHECK_EQ_I64(test, judge(&calendar_brand_set_entry, &record, sizeof record, sizeof record), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, judge(&calendar_put_brand_entry, &record, sizeof record, sizeof record), EVCAT_VALID);
    record.brand = CALENDAR_BRANDS_MAX + 1;
    CHECK_EQ_I64(test, judge(&calendar_brand_set_entry, &record, sizeof record, sizeof record), EVCAT_OUT_OF_RANGE);
    record.brand = 0xFF;
    CHECK_EQ_I64(test, judge(&calendar_put_brand_entry, &record, sizeof record, sizeof record), EVCAT_VALID);
    record.reserved[0] = 1;
    CHECK_EQ_I64(test, judge(&calendar_put_brand_entry, &record, sizeof record, sizeof record), EVCAT_NOT_ZERO);
}

static void t_rejected_reasons_one_to_five_are_valid_and_the_rest_are_not(ctest_t *test) {
    calendar_rejected record = {.reason = CALENDAR_REJECTED_FULL};
    for (uint8_t reason = 1; reason <= CALENDAR_REJECTED_BAD_SERIES; reason++) {
        record.reason = reason;
        CHECK_EQ_I64(test, judge(&calendar_rejected_entry, &record, sizeof record, sizeof record), EVCAT_VALID);
    }
    record.reason = 0;
    CHECK_EQ_I64(test, judge(&calendar_rejected_entry, &record, sizeof record, sizeof record), EVCAT_OUT_OF_RANGE);
    record.reason = CALENDAR_REJECTED_BAD_SERIES + 1;
    CHECK_EQ_I64(test, judge(&calendar_rejected_entry, &record, sizeof record, sizeof record), EVCAT_OUT_OF_RANGE);
    record.reason = 0xFF;
    CHECK_EQ_I64(test, judge(&calendar_rejected_entry, &record, sizeof record, sizeof record), EVCAT_OUT_OF_RANGE);
}

static void t_gaps_carry_any_bounds_byte_and_zero_reserved_bytes(ctest_t *test) {
    calendar_drop_event_gap record = {.bounds = 0xFF};
    CHECK_EQ_I64(test, judge(&calendar_drop_event_gap_entry, &record, sizeof record, sizeof record), EVCAT_VALID);
    CHECK_EQ_I64(test, judge(&calendar_drop_series_gap_entry, &record, sizeof record, sizeof record), EVCAT_VALID);
    record.reserved[6] = 1;
    CHECK_EQ_I64(test, judge(&calendar_drop_event_gap_entry, &record, sizeof record, sizeof record), EVCAT_NOT_ZERO);
    CHECK_EQ_I64(test, judge(&calendar_drop_series_gap_entry, &record, sizeof record, sizeof record), EVCAT_NOT_ZERO);
}

static void t_ids_and_pairs_have_their_one_length(ctest_t *test) {
    calendar_put_event_series pair = {.series_id = {0xFF}};
    CHECK_EQ_I64(test, judge(&calendar_event_series_set_entry, &pair, sizeof pair, sizeof pair), EVCAT_VALID);
    CHECK_EQ_I64(test, judge(&calendar_put_event_series_entry, &pair, sizeof pair, sizeof pair + 1), EVCAT_LONG);
    CHECK_EQ_I64(test, judge(&calendar_drop_event_entry, &pair, sizeof pair, CALENDAR_ID_BYTES), EVCAT_VALID);
    CHECK_EQ_I64(test, judge(&calendar_event_removed_entry, &pair, sizeof pair, CALENDAR_ID_BYTES - 1), EVCAT_SHORT);
    CHECK_EQ_I64(test, judge(&calendar_drop_series_entry, &pair, sizeof pair, CALENDAR_ID_BYTES + 1), EVCAT_LONG);
    CHECK_EQ_I64(test, judge(&calendar_series_removed_entry, &pair, sizeof pair, CALENDAR_ID_BYTES), EVCAT_VALID);
}

CTEST_SUITE("calendar_values",
            {"event_set_lowest_and_highest_values_are_valid", t_event_set_lowest_and_highest_values_are_valid},
            {"event_set_one_past_each_range_is_out_of_range", t_event_set_one_past_each_range_is_out_of_range},
            {"put_event_carries_any_value_for_the_handler_to_reject",
             t_put_event_carries_any_value_for_the_handler_to_reject},
            {"event_cores_have_one_length_and_zero_reserved_bytes",
             t_event_cores_have_one_length_and_zero_reserved_bytes},
            {"text_parts_of_56_bytes_fit_and_57_do_not", t_text_parts_of_56_bytes_fit_and_57_do_not},
            {"series_names_of_56_bytes_fit_and_57_do_not", t_series_names_of_56_bytes_fit_and_57_do_not},
            {"a_text_part_longer_than_its_tail_is_a_mismatch", t_a_text_part_longer_than_its_tail_is_a_mismatch},
            {"brand_name_of_28_and_url_of_40_fit_and_one_more_does_not",
             t_brand_name_of_28_and_url_of_40_fit_and_one_more_does_not},
            {"brand_set_needs_a_brand_of_one_to_eight_and_put_brand_does_not",
             t_brand_set_needs_a_brand_of_one_to_eight_and_put_brand_does_not},
            {"rejected_reasons_one_to_five_are_valid_and_the_rest_are_not",
             t_rejected_reasons_one_to_five_are_valid_and_the_rest_are_not},
            {"gaps_carry_any_bounds_byte_and_zero_reserved_bytes", t_gaps_carry_any_bounds_byte_and_zero_reserved_bytes},
            {"ids_and_pairs_have_their_one_length", t_ids_and_pairs_have_their_one_length})
