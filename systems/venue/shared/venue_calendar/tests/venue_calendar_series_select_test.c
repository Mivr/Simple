#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/shared/venue_calendar/tests/venue_calendar_bench.h"

static const venue_calendar_series_entry *listed[VENUE_CALENDAR_SERIES_CAP];

static bool add_in_series(unsigned event, unsigned series, uint8_t status, int64_t end) {
    calendar_event_set core = calendar_bench_core(event, 100, end, 1);
    core.status = status;
    return bench_set_event(&core) && bench_event_series(event, series);
}

static size_t upcoming_in(unsigned series, int64_t now) {
    uint8_t identity[VENUE_CALENDAR_ID_BYTES];
    venue_calendar_bench_series_id(identity, series);
    return venue_calendar_series_upcoming(calendar_bench_calendar(), identity, now);
}

static void t_series_returns_the_record_of_a_known_id(ctest_t *test) {
    uint8_t identity[VENUE_CALENDAR_ID_BYTES];
    CHECK(test, calendar_bench_open());
    CHECK(test, venue_calendar_bench_series(7, "Invented Monthly"));
    venue_calendar_bench_series_id(identity, 7);
    CHECK(test, venue_calendar_series(calendar_bench_calendar(), identity) == &calendar_bench_calendar()->series[0]);
    venue_calendar_bench_series_id(identity, 8);
    CHECK(test, venue_calendar_series(calendar_bench_calendar(), identity) == NULL);
    venue_calendar_bench_series_id(identity, 0);
    CHECK(test, venue_calendar_series(calendar_bench_calendar(), identity) == NULL);
    CHECK(test, venue_calendar_series(NULL, identity) == NULL);
    CHECK(test, venue_calendar_series(calendar_bench_calendar(), NULL) == NULL);
}

static void t_series_name_stops_at_the_first_nul(ctest_t *test) {
    uint8_t identity[VENUE_CALENDAR_ID_BYTES];
    core_str_t name;
    CHECK(test, calendar_bench_open());
    CHECK(test, venue_calendar_bench_series(7, "Invented Monthly"));
    venue_calendar_bench_series_id(identity, 7);
    name = venue_calendar_series_name(calendar_bench_calendar(), identity);
    CHECK_EQ_U64(test, name.len, 16);
    CHECK_EQ_MEM(test, name.ptr, name.len, "Invented Monthly", 16);
}

static void t_an_empty_name_is_still_a_known_series(ctest_t *test) {
    uint8_t identity[VENUE_CALENDAR_ID_BYTES];
    core_str_t name;
    CHECK(test, calendar_bench_open());
    CHECK(test, venue_calendar_bench_series(7, ""));
    venue_calendar_bench_series_id(identity, 7);
    name = venue_calendar_series_name(calendar_bench_calendar(), identity);
    CHECK(test, name.ptr != NULL);
    CHECK_EQ_U64(test, name.len, 0);
    CHECK(test, venue_calendar_series(calendar_bench_calendar(), identity) != NULL);
}

static void t_a_full_name_has_no_terminator(ctest_t *test) {
    uint8_t identity[VENUE_CALENDAR_ID_BYTES];
    char full[VENUE_CALENDAR_TEXT];
    memset(full, 'q', sizeof full);
    CHECK(test, calendar_bench_open());
    CHECK(test, bench_series_of(7, full, sizeof full));
    venue_calendar_bench_series_id(identity, 7);
    CHECK_EQ_U64(test, venue_calendar_series_name(calendar_bench_calendar(), identity).len, VENUE_CALENDAR_TEXT);
}

static void t_unknown_zero_or_null_series_has_no_name(ctest_t *test) {
    uint8_t identity[VENUE_CALENDAR_ID_BYTES];
    core_str_t name;
    CHECK(test, calendar_bench_open());
    CHECK(test, venue_calendar_bench_series(7, "Invented Monthly"));
    venue_calendar_bench_series_id(identity, 8);
    name = venue_calendar_series_name(calendar_bench_calendar(), identity);
    CHECK(test, name.ptr == NULL && name.len == 0);
    venue_calendar_bench_series_id(identity, 0);
    name = venue_calendar_series_name(calendar_bench_calendar(), identity);
    CHECK(test, name.ptr == NULL && name.len == 0);
    CHECK(test, venue_calendar_series_name(NULL, identity).ptr == NULL);
    CHECK(test, venue_calendar_series_name(calendar_bench_calendar(), NULL).ptr == NULL);
}

static void t_event_series_copies_the_series_of_an_event(ctest_t *test) {
    uint8_t identity[VENUE_CALENDAR_ID_BYTES], got[VENUE_CALENDAR_ID_BYTES], want[VENUE_CALENDAR_ID_BYTES];
    CHECK(test, calendar_bench_open());
    CHECK(test, add_in_series(1, 7, 1, 200));
    calendar_bench_id(identity, 1);
    venue_calendar_bench_series_id(want, 7);
    memset(got, 0xAA, sizeof got);
    CHECK(test, venue_calendar_event_series(calendar_bench_calendar(), identity, got));
    CHECK_EQ_MEM(test, got, sizeof got, want, sizeof want);
}

static void t_event_series_is_false_and_zeroed_without_a_series(ctest_t *test) {
    static const uint8_t zero[VENUE_CALENDAR_ID_BYTES] = {0};
    uint8_t identity[VENUE_CALENDAR_ID_BYTES], got[VENUE_CALENDAR_ID_BYTES];
    CHECK(test, calendar_bench_open());
    CHECK(test, add_in_series(1, 0, 1, 200));
    calendar_bench_id(identity, 1);
    memset(got, 0xAA, sizeof got);
    CHECK(test, !venue_calendar_event_series(calendar_bench_calendar(), identity, got));
    CHECK_EQ_MEM(test, got, sizeof got, zero, sizeof zero);
    calendar_bench_id(identity, 2);
    memset(got, 0xAA, sizeof got);
    CHECK(test, !venue_calendar_event_series(calendar_bench_calendar(), identity, got));
    CHECK_EQ_MEM(test, got, sizeof got, zero, sizeof zero);
    memset(got, 0xAA, sizeof got);
    CHECK(test, !venue_calendar_event_series(NULL, identity, got));
    CHECK_EQ_MEM(test, got, sizeof got, zero, sizeof zero);
    CHECK(test, !venue_calendar_event_series(calendar_bench_calendar(), identity, NULL));
}

static void t_list_orders_by_name_bytes_then_id(ctest_t *test) {
    CHECK(test, calendar_bench_open());
    CHECK(test, venue_calendar_bench_series(3, "Beta"));
    CHECK(test, venue_calendar_bench_series(1, "Alpha Long"));
    CHECK(test, venue_calendar_bench_series(9, "Alpha"));
    CHECK(test, venue_calendar_bench_series(2, "Beta"));
    CHECK(test, venue_calendar_bench_series(5, ""));
    CHECK_EQ_U64(test, venue_calendar_series_list(calendar_bench_calendar(), listed, VENUE_CALENDAR_SERIES_CAP), 5);
    CHECK_EQ_U64(test, listed[0]->series_id[15], 5);
    CHECK_EQ_U64(test, listed[1]->series_id[15], 9);
    CHECK_EQ_U64(test, listed[2]->series_id[15], 1);
    CHECK_EQ_U64(test, listed[3]->series_id[15], 2);
    CHECK_EQ_U64(test, listed[4]->series_id[15], 3);
}

static void t_list_cap_keeps_the_first_and_bad_arguments_give_nothing(ctest_t *test) {
    CHECK(test, calendar_bench_open());
    CHECK(test, venue_calendar_bench_series(3, "Gamma"));
    CHECK(test, venue_calendar_bench_series(1, "Alpha"));
    CHECK(test, venue_calendar_bench_series(2, "Beta"));
    CHECK_EQ_U64(test, venue_calendar_series_list(calendar_bench_calendar(), listed, 2), 2);
    CHECK_EQ_U64(test, listed[0]->series_id[15], 1);
    CHECK_EQ_U64(test, listed[1]->series_id[15], 2);
    CHECK_EQ_U64(test, venue_calendar_series_list(calendar_bench_calendar(), listed, 0), 0);
    CHECK_EQ_U64(test, venue_calendar_series_list(calendar_bench_calendar(), NULL, 2), 0);
    CHECK_EQ_U64(test, venue_calendar_series_list(NULL, listed, 2), 0);
    CHECK(test, calendar_bench_open());
    CHECK_EQ_U64(test, venue_calendar_series_list(calendar_bench_calendar(), listed, 2), 0);
}

static void t_upcoming_counts_published_events_not_ended(ctest_t *test) {
    uint8_t identity[VENUE_CALENDAR_ID_BYTES];
    CHECK(test, calendar_bench_open());
    CHECK(test, add_in_series(1, 7, 1, 1000));
    CHECK(test, add_in_series(2, 7, 1, 999));
    CHECK(test, add_in_series(3, 7, 3, 2000));
    CHECK(test, add_in_series(4, 8, 1, 2000));
    CHECK(test, add_in_series(5, 7, 1, 5000));
    CHECK(test, bench_event_series(9, 7));
    CHECK_EQ_U64(test, upcoming_in(7, 1000), 2);
    CHECK_EQ_U64(test, upcoming_in(7, 0), 3);
    CHECK_EQ_U64(test, upcoming_in(7, 5001), 0);
    CHECK_EQ_U64(test, upcoming_in(0, 0), 0);
    venue_calendar_bench_series_id(identity, 0);
    CHECK_EQ_U64(test, venue_calendar_series_upcoming(NULL, identity, 0), 0);
    CHECK_EQ_U64(test, venue_calendar_series_upcoming(calendar_bench_calendar(), NULL, 0), 0);
}

CTEST_SUITE("venue_calendar_series_select",
            {"series_returns_the_record_of_a_known_id", t_series_returns_the_record_of_a_known_id},
            {"series_name_stops_at_the_first_nul", t_series_name_stops_at_the_first_nul},
            {"an_empty_name_is_still_a_known_series", t_an_empty_name_is_still_a_known_series},
            {"a_full_name_has_no_terminator", t_a_full_name_has_no_terminator},
            {"unknown_zero_or_null_series_has_no_name", t_unknown_zero_or_null_series_has_no_name},
            {"event_series_copies_the_series_of_an_event", t_event_series_copies_the_series_of_an_event},
            {"event_series_is_false_and_zeroed_without_a_series", t_event_series_is_false_and_zeroed_without_a_series},
            {"list_orders_by_name_bytes_then_id", t_list_orders_by_name_bytes_then_id},
            {"list_cap_keeps_the_first_and_bad_arguments_give_nothing",
             t_list_cap_keeps_the_first_and_bad_arguments_give_nothing},
            {"upcoming_counts_published_events_not_ended", t_upcoming_counts_published_events_not_ended})
