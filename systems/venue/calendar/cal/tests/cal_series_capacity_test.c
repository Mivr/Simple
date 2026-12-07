#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/calendar/cal/tests/cal_bench.h"

enum { NEW_EVENT = 9000, SERIES_CAP = VENUE_CALENDAR_SERIES_CAP };

static bool fill_series(unsigned count) {
    return cal_bench_open() && bench_fill_series(count);
}

static bool fill_events(unsigned count) {
    return cal_bench_open() && bench_seed_brand(1) && cal_bench_fill_events(count);
}

static bool full_for(const uint8_t *identity) {
    return bench_only_rejected(CALENDAR_REJECTED_FULL, identity);
}

static void t_the_64th_series_is_accepted(ctest_t *test) {
    CHECK(test, fill_series(SERIES_CAP - 1));
    CHECK_EQ_I64(test, bench_put_series(SERIES_CAP, "Last Room"), EVTEST_OK);
    CHECK(test, cal_bench_only_kind(CALENDAR_SERIES_SET));
    CHECK_EQ_U64(test, bench_calendar()->n_series, SERIES_CAP);
    CHECK_EQ_U64(test, bench_calendar()->n_rejected, 0);
}

static void t_the_65th_series_is_full(ctest_t *test) {
    uint8_t identity[16];
    bench_series_id(identity, SERIES_CAP + 1);
    CHECK(test, fill_series(SERIES_CAP));
    CHECK_EQ_I64(test, bench_put_series(SERIES_CAP + 1, "No Room"), EVTEST_OK);
    CHECK(test, full_for(identity));
    CHECK_EQ_U64(test, bench_calendar()->n_series, SERIES_CAP);
    CHECK_EQ_U64(test, bench_calendar()->n_rejected, 1);
}

static void t_a_known_series_updates_on_a_full_table(ctest_t *test) {
    CHECK(test, fill_series(SERIES_CAP));
    CHECK_EQ_I64(test, bench_put_series(9, "Renamed Series"), EVTEST_OK);
    CHECK(test, cal_bench_only_kind(CALENDAR_SERIES_SET));
    CHECK_EQ_STR(test, bench_calendar()->series[8].name, "Renamed Series");
}

static void t_bad_data_on_a_full_table_reports_the_data(ctest_t *test) {
    static const uint8_t broken[] = {0xFE, 'a', 'd'};
    uint8_t identity[16];
    bench_series_id(identity, SERIES_CAP + 1);
    CHECK(test, fill_series(SERIES_CAP));
    CHECK_EQ_I64(test, bench_put_series_bytes(SERIES_CAP + 1, broken, sizeof broken), EVTEST_OK);
    CHECK(test, bench_only_rejected(CALENDAR_REJECTED_BAD_TEXT, identity));
}

static void t_a_series_gap_frees_room(ctest_t *test) {
    CHECK(test, fill_series(SERIES_CAP));
    CHECK_EQ_I64(test, bench_series_gap(5, 7, 0), EVTEST_OK);
    CHECK(test, cal_bench_only_kind(CALENDAR_SERIES_REMOVED));
    CHECK_EQ_U64(test, bench_calendar()->n_series, SERIES_CAP - 1);
    CHECK_EQ_I64(test, bench_put_series(SERIES_CAP + 1, "Late Arrival"), EVTEST_OK);
    CHECK(test, cal_bench_only_kind(CALENDAR_SERIES_SET));
    CHECK_EQ_U64(test, bench_calendar()->n_series, SERIES_CAP);
    CHECK_EQ_STR(test, bench_calendar()->series[5].name, "Late Arrival");
}

static void t_put_event_series_for_a_new_event_on_a_full_calendar_is_full(ctest_t *test) {
    uint8_t identity[16];
    cal_bench_id(identity, NEW_EVENT);
    CHECK(test, fill_events(VENUE_CALENDAR_EVENTS_CAP));
    CHECK_EQ_I64(test, bench_put_event_series(NEW_EVENT, 7), EVTEST_OK);
    CHECK(test, full_for(identity));
    CHECK_EQ_I64(test, bench_put_event_series(NEW_EVENT, 0), EVTEST_OK);
    CHECK_EQ_U64(test, bench_outputs(), 0);
    CHECK_EQ_I64(test, bench_put_event_series(4, 7), EVTEST_OK);
    CHECK(test, cal_bench_only_kind(CALENDAR_EVENT_SERIES_SET));
    CHECK_EQ_U64(test, bench_calendar()->n_events, VENUE_CALENDAR_EVENTS_CAP);
    CHECK_EQ_U64(test, bench_calendar()->n_rejected, 1);
}

static void t_an_event_gap_frees_room_for_a_new_event(ctest_t *test) {
    CHECK(test, fill_events(VENUE_CALENDAR_EVENTS_CAP));
    CHECK_EQ_I64(test, bench_event_gap(VENUE_CALENDAR_EVENTS_CAP - 2, 0, CALENDAR_GAP_TO_HIGHEST), EVTEST_OK);
    CHECK(test, cal_bench_only_kind(CALENDAR_EVENT_REMOVED));
    CHECK_EQ_U64(test, bench_calendar()->n_events, VENUE_CALENDAR_EVENTS_CAP - 1);
    CHECK_EQ_I64(test, bench_put_event_series(NEW_EVENT, 7), EVTEST_OK);
    CHECK(test, cal_bench_only_kind(CALENDAR_EVENT_SERIES_SET));
    CHECK(test, bench_entry(NEW_EVENT) != NULL);
}

CTEST_SUITE("cal_series_capacity",
    {"the_64th_series_is_accepted", t_the_64th_series_is_accepted},
    {"the_65th_series_is_full", t_the_65th_series_is_full},
    {"a_known_series_updates_on_a_full_table", t_a_known_series_updates_on_a_full_table},
    {"bad_data_on_a_full_table_reports_the_data", t_bad_data_on_a_full_table_reports_the_data},
    {"a_series_gap_frees_room", t_a_series_gap_frees_room},
    {"put_event_series_for_a_new_event_on_a_full_calendar_is_full",
     t_put_event_series_for_a_new_event_on_a_full_calendar_is_full},
    {"an_event_gap_frees_room_for_a_new_event", t_an_event_gap_frees_room_for_a_new_event})
