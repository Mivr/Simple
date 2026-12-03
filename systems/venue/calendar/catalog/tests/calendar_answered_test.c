#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"

enum { PAYLOAD_CAP = CALENDAR_ANSWERED_BYTES + CALENDAR_ANSWERED_TEXT_MAX + 16 };

static unsigned char payload[PAYLOAD_CAP];

static call_request call_low(void) {
    return (call_request){.ticket = {.conn = 1, .person = 2, .tool = 0, .caller = 1}, .starts = 3,
                          .address = {.system = 1, .slot = 1}, .args_bytes = 0};
}

static calendar_answered lowest(void) {
    return (calendar_answered){.call = call_low(), .outcome = CALENDAR_OUTCOME_UPCOMING};
}

static calendar_answered highest(void) {
    calendar_answered record = {.call = call_low(), .offset = INT64_MAX, .first_night = CALENDAR_NIGHT_MAX,
                                .last_night = CALENDAR_NIGHT_MAX, .limit = CALENDAR_LIMIT_MAX,
                                .brand = CALENDAR_BRANDS_MAX, .series_given = 1,
                                .outcome = CALENDAR_OUTCOME_FOUND_RANGE};
    record.call.ticket.tool = CALL_TOOL_MAX;
    record.call.ticket.caller = CALL_CALLER_LOGGED;
    record.call.address.system = CALL_SYSTEM_MAX;
    record.call.address.slot = CALL_SLOT_MAX;
    record.call.args_bytes = CALL_ARGS_MAX;
    memset(record.series_id, 0xFF, sizeof record.series_id);
    return record;
}

static evcat_validity judge(const calendar_answered *record, uint32_t length) {
    evcat_validity layout;
    memset(payload, 0, sizeof payload);
    memcpy(payload, record, sizeof *record);
    layout = evcat_layout(&calendar_answered_entry, payload, length);
    if (layout != EVCAT_VALID) return layout;
    return evcat_values(&calendar_answered_entry, payload, length);
}

static void t_answered_rows_follow_the_call_prefix(ctest_t *test) {
    static const char *const names[] = {"call.ticket.conn", "call.ticket.person", "call.ticket.tool",
                                        "call.ticket.caller", "call.ticket.reserved", "call.starts",
                                        "call.address.system", "call.address.slot", "call.args_bytes"};
    static const uint32_t offsets[] = {0, 8, 12, 14, 15, 16, 24, 26, 28};
    CHECK_EQ_U64(test, calendar_answered_entry.field_count, 19);
    for (uint32_t index = 0; index < 9; index++) {
        CHECK_EQ_STR(test, calendar_answered_entry.fields[index].name, names[index]);
        CHECK_EQ_U64(test, calendar_answered_entry.fields[index].offset, offsets[index]);
    }
    CHECK_EQ_I64(test, calendar_answered_entry.fields[8].role, EV_PLAIN);
}

static void t_answered_rows_equal_the_struct(ctest_t *test) {
    const ev_field *rows = &calendar_answered_entry.fields[9];
    CHECK_EQ_STR(test, rows[0].name, "offset");
    CHECK_EQ_U64(test, rows[0].offset, 32);
    CHECK_EQ_I64(test, rows[0].high, INT64_MAX);
    CHECK_EQ_U64(test, rows[1].offset, 40);
    CHECK_EQ_U64(test, rows[2].offset, 44);
    CHECK_EQ_STR(test, rows[3].name, "series_id");
    CHECK_EQ_U64(test, rows[3].offset, 48);
    CHECK_EQ_U64(test, rows[3].count, CALENDAR_ID_BYTES);
    CHECK_EQ_I64(test, rows[4].role, EV_TAIL_PART);
    CHECK_EQ_U64(test, rows[4].offset, 64);
    CHECK_EQ_U64(test, rows[5].offset, 66);
    CHECK_EQ_U64(test, rows[8].offset, 69);
    CHECK_EQ_I64(test, rows[9].role, EV_RESERVED);
    CHECK_EQ_U64(test, rows[9].offset, 70);
}

static void t_answered_is_internal_with_a_text_tail_of_4096(ctest_t *test) {
    CHECK_EQ_I64(test, calendar_answered_entry.border, EV_INTERNAL);
    CHECK_EQ_I64(test, calendar_answered_entry.tail, EV_TAIL_TEXT);
    CHECK_EQ_U64(test, calendar_answered_entry.fixed_bytes, CALENDAR_ANSWERED_BYTES);
    CHECK_EQ_U64(test, calendar_answered_entry.tail_max_bytes, CALENDAR_ANSWERED_TEXT_MAX);
    CHECK_EQ_U64(test, evcat_payload_max(&calendar_answered_entry), 72 + 4096);
}

static void t_answered_lowest_and_highest_are_valid(ctest_t *test) {
    calendar_answered low = lowest();
    calendar_answered high = highest();
    CHECK_EQ_I64(test, judge(&low, sizeof low), EVCAT_VALID);
    CHECK_EQ_I64(test, judge(&high, sizeof high), EVCAT_VALID);
    high.text_bytes = CALENDAR_ANSWERED_TEXT_MAX;
    CHECK_EQ_I64(test, judge(&high, sizeof high + CALENDAR_ANSWERED_TEXT_MAX), EVCAT_VALID);
}

static void t_answered_one_past_each_range_is_out_of_range(ctest_t *test) {
    calendar_answered record = lowest();
    record.outcome = 0;
    CHECK_EQ_I64(test, judge(&record, sizeof record), EVCAT_OUT_OF_RANGE);
    record.outcome = CALENDAR_OUTCOME_FOUND_RANGE + 1;
    CHECK_EQ_I64(test, judge(&record, sizeof record), EVCAT_OUT_OF_RANGE);
    record = lowest();
    record.limit = CALENDAR_LIMIT_MAX + 1;
    CHECK_EQ_I64(test, judge(&record, sizeof record), EVCAT_OUT_OF_RANGE);
    record = lowest();
    record.brand = CALENDAR_BRANDS_MAX + 1;
    CHECK_EQ_I64(test, judge(&record, sizeof record), EVCAT_OUT_OF_RANGE);
    record = lowest();
    record.series_given = 2;
    CHECK_EQ_I64(test, judge(&record, sizeof record), EVCAT_OUT_OF_RANGE);
}

static void t_answered_nights_and_offset_are_bounded_both_ways(ctest_t *test) {
    calendar_answered record = lowest();
    record.first_night = -1;
    CHECK_EQ_I64(test, judge(&record, sizeof record), EVCAT_OUT_OF_RANGE);
    record = lowest();
    record.last_night = CALENDAR_NIGHT_MAX + 1;
    CHECK_EQ_I64(test, judge(&record, sizeof record), EVCAT_OUT_OF_RANGE);
    record = lowest();
    record.offset = -1;
    CHECK_EQ_I64(test, judge(&record, sizeof record), EVCAT_OUT_OF_RANGE);
    record.offset = INT64_MIN;
    CHECK_EQ_I64(test, judge(&record, sizeof record), EVCAT_OUT_OF_RANGE);
}

static void t_answered_call_prefix_ranges_are_checked(ctest_t *test) {
    calendar_answered record = lowest();
    record.call.ticket.tool = CALL_TOOL_MAX + 1;
    CHECK_EQ_I64(test, judge(&record, sizeof record), EVCAT_OUT_OF_RANGE);
    record = lowest();
    record.call.ticket.caller = 0;
    CHECK_EQ_I64(test, judge(&record, sizeof record), EVCAT_OUT_OF_RANGE);
    record = lowest();
    record.call.address.system = CALL_SYSTEM_MAX + 1;
    CHECK_EQ_I64(test, judge(&record, sizeof record), EVCAT_OUT_OF_RANGE);
    record = lowest();
    record.call.address.slot = 0;
    CHECK_EQ_I64(test, judge(&record, sizeof record), EVCAT_OUT_OF_RANGE);
    record = lowest();
    record.call.args_bytes = CALL_ARGS_MAX + 1;
    CHECK_EQ_I64(test, judge(&record, sizeof record), EVCAT_OUT_OF_RANGE);
}

static void t_answered_text_must_fill_the_tail_and_fit_4096(ctest_t *test) {
    calendar_answered record = lowest();
    record.text_bytes = 5;
    CHECK_EQ_I64(test, judge(&record, sizeof record), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, judge(&record, sizeof record + 5), EVCAT_VALID);
    CHECK_EQ_I64(test, judge(&record, sizeof record + 6), EVCAT_TAIL_MISMATCH);
    record.text_bytes = CALENDAR_ANSWERED_TEXT_MAX + 1;
    CHECK_EQ_I64(test, judge(&record, sizeof record + CALENDAR_ANSWERED_TEXT_MAX + 1), EVCAT_LONG);
}

static void t_answered_reserved_bytes_must_be_zero(ctest_t *test) {
    calendar_answered record = lowest();
    record.reserved[1] = 1;
    CHECK_EQ_I64(test, judge(&record, sizeof record), EVCAT_NOT_ZERO);
    record = lowest();
    record.call.ticket.reserved = 1;
    CHECK_EQ_I64(test, judge(&record, sizeof record), EVCAT_NOT_ZERO);
}

static void t_answered_outcomes_hold_their_values(ctest_t *test) {
    CHECK_EQ_U64(test, CALENDAR_OUTCOME_UPCOMING, 1);
    CHECK_EQ_U64(test, CALENDAR_OUTCOME_FOUND, 2);
    CHECK_EQ_U64(test, CALENDAR_OUTCOME_SERIES, 3);
    CHECK_EQ_U64(test, CALENDAR_OUTCOME_BAD_ARGUMENTS, 4);
    CHECK_EQ_U64(test, CALENDAR_OUTCOME_BROKEN, 5);
    CHECK_EQ_U64(test, CALENDAR_OUTCOME_FOUND_RANGE, 6);
    CHECK_EQ_U64(test, CALENDAR_NIGHT_MAX, 84005);
}

CTEST_SUITE("calendar_answered",
            {"answered_rows_follow_the_call_prefix", t_answered_rows_follow_the_call_prefix},
            {"answered_rows_equal_the_struct", t_answered_rows_equal_the_struct},
            {"answered_is_internal_with_a_text_tail_of_4096", t_answered_is_internal_with_a_text_tail_of_4096},
            {"answered_lowest_and_highest_are_valid", t_answered_lowest_and_highest_are_valid},
            {"answered_one_past_each_range_is_out_of_range", t_answered_one_past_each_range_is_out_of_range},
            {"answered_nights_and_offset_are_bounded_both_ways", t_answered_nights_and_offset_are_bounded_both_ways},
            {"answered_call_prefix_ranges_are_checked", t_answered_call_prefix_ranges_are_checked},
            {"answered_text_must_fill_the_tail_and_fit_4096", t_answered_text_must_fill_the_tail_and_fit_4096},
            {"answered_reserved_bytes_must_be_zero", t_answered_reserved_bytes_must_be_zero},
            {"answered_outcomes_hold_their_values", t_answered_outcomes_hold_their_values})
