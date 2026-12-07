#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/shared/venue_calendar/tests/venue_calendar_bench.h"

static venue_calendar_calendar snapshot;

static bool reset_with_event(unsigned number) {
    return calendar_bench_open() && calendar_bench_add_event(number, 1000, 2000);
}

static void t_event_series_set_on_a_known_entry_stores_the_series(ctest_t *test) {
    uint8_t want[VENUE_CALENDAR_ID_BYTES];
    CHECK(test, reset_with_event(1));
    CHECK(test, bench_event_series(1, 7));
    venue_calendar_bench_series_id(want, 7);
    CHECK(test, venue_calendar_bench_entry(1) != NULL);
    if (venue_calendar_bench_entry(1) == NULL) return;
    CHECK_EQ_MEM(test, venue_calendar_bench_entry(1)->series, sizeof want, want, sizeof want);
    CHECK_EQ_U64(test, venue_calendar_bench_entry(1)->core.brand, 1);
    CHECK_EQ_U64(test, calendar_bench_calendar()->n_events, 1);
}

static void t_event_series_set_on_an_unknown_id_makes_a_draft(ctest_t *test) {
    const venue_calendar_entry *entry;
    CHECK(test, reset_with_event(1));
    CHECK(test, bench_event_series(2, 7));
    entry = venue_calendar_bench_entry(2);
    CHECK(test, entry != NULL);
    if (entry == NULL) return;
    CHECK_EQ_U64(test, calendar_bench_calendar()->n_events, 2);
    CHECK_EQ_U64(test, entry->core.brand, 0);
    CHECK_EQ_I64(test, entry->core.start_utc, 0);
    CHECK_EQ_U64(test, entry->series[0], 0x5E);
}

static void t_event_series_set_with_zero_clears_the_series(ctest_t *test) {
    static const uint8_t zero[VENUE_CALENDAR_ID_BYTES] = {0};
    CHECK(test, reset_with_event(1));
    CHECK(test, bench_event_series(1, 7));
    CHECK(test, bench_event_series(1, 0));
    CHECK_EQ_MEM(test, venue_calendar_bench_entry(1)->series, sizeof zero, zero, sizeof zero);
    CHECK_EQ_U64(test, calendar_bench_calendar()->n_events, 1);
}

static void t_event_series_set_on_a_full_calendar_is_dropped_and_counted(ctest_t *test) {
    CHECK(test, calendar_bench_open());
    CHECK(test, bench_fill_events(VENUE_CALENDAR_EVENTS_CAP));
    CHECK(test, bench_event_series(9000, 7));
    CHECK(test, venue_calendar_bench_entry(9000) == NULL);
    CHECK_EQ_U64(test, calendar_bench_calendar()->n_rejected, 1);
    CHECK(test, bench_event_series(3, 7));
    CHECK_EQ_U64(test, venue_calendar_bench_entry(3)->series[0], 0x5E);
    CHECK_EQ_U64(test, calendar_bench_calendar()->n_rejected, 1);
}

static void t_series_set_adds_then_overwrites(ctest_t *test) {
    CHECK(test, calendar_bench_open());
    CHECK(test, venue_calendar_bench_series(4, "Invented Monthly"));
    CHECK_EQ_U64(test, calendar_bench_calendar()->n_series, 1);
    CHECK_EQ_STR(test, calendar_bench_calendar()->series[0].name, "Invented Monthly");
    CHECK(test, venue_calendar_bench_series(4, "Invented Weekly"));
    CHECK_EQ_U64(test, calendar_bench_calendar()->n_series, 1);
    CHECK_EQ_STR(test, calendar_bench_calendar()->series[0].name, "Invented Weekly");
    CHECK(test, venue_calendar_bench_series(5, "Other"));
    CHECK_EQ_U64(test, calendar_bench_calendar()->n_series, 2);
    CHECK_EQ_U64(test, calendar_bench_calendar()->n_rejected, 0);
}

static void t_series_set_with_zero_id_is_dropped_and_counted(ctest_t *test) {
    CHECK(test, calendar_bench_open());
    CHECK(test, venue_calendar_bench_series(0, "Nobody"));
    CHECK_EQ_U64(test, calendar_bench_calendar()->n_series, 0);
    CHECK_EQ_U64(test, calendar_bench_calendar()->n_rejected, 1);
    CHECK_EQ_U64(test, (uint8_t)calendar_bench_calendar()->series[0].name[0], 0);
}

static void t_series_set_on_a_full_table_is_dropped_and_counted(ctest_t *test) {
    CHECK(test, calendar_bench_open());
    for (unsigned number = 1; number <= VENUE_CALENDAR_SERIES_CAP; number++) CHECK(test, venue_calendar_bench_series(number, "Filler"));
    CHECK_EQ_U64(test, calendar_bench_calendar()->n_series, VENUE_CALENDAR_SERIES_CAP);
    CHECK(test, venue_calendar_bench_series(VENUE_CALENDAR_SERIES_CAP + 1, "One Too Many"));
    CHECK_EQ_U64(test, calendar_bench_calendar()->n_series, VENUE_CALENDAR_SERIES_CAP);
    CHECK_EQ_U64(test, calendar_bench_calendar()->n_rejected, 1);
    CHECK(test, venue_calendar_bench_series(3, "Renamed"));
    CHECK_EQ_STR(test, calendar_bench_calendar()->series[2].name, "Renamed");
    CHECK_EQ_U64(test, calendar_bench_calendar()->n_rejected, 1);
}

static void t_series_removed_clears_the_record_and_events_keep_the_id(ctest_t *test) {
    static const uint8_t zero[sizeof(venue_calendar_series_entry)] = {0};
    CHECK(test, reset_with_event(1));
    CHECK(test, venue_calendar_bench_series(7, "Invented Monthly"));
    CHECK(test, bench_event_series(1, 7));
    CHECK(test, bench_remove_series(7));
    CHECK_EQ_U64(test, calendar_bench_calendar()->n_series, 0);
    CHECK_EQ_MEM(test, &calendar_bench_calendar()->series[0], sizeof zero, zero, sizeof zero);
    CHECK_EQ_U64(test, venue_calendar_bench_entry(1)->series[15], 7);
}

static void t_series_removed_for_an_unknown_id_changes_nothing(ctest_t *test) {
    CHECK(test, reset_with_event(1));
    CHECK(test, venue_calendar_bench_series(7, "Invented Monthly"));
    memcpy(&snapshot, calendar_bench_calendar(), sizeof snapshot);
    CHECK(test, bench_remove_series(8));
    CHECK(test, bench_remove_series(0));
    CHECK_EQ_MEM(test, calendar_bench_calendar(), sizeof snapshot, &snapshot, sizeof snapshot);
}

static void t_event_removed_clears_the_series_of_the_entry(ctest_t *test) {
    CHECK(test, reset_with_event(1));
    CHECK(test, bench_event_series(1, 7));
    CHECK(test, bench_remove_event(1));
    CHECK(test, calendar_bench_add_event(1, 1000, 2000));
    CHECK_EQ_U64(test, venue_calendar_bench_entry(1)->series[0], 0);
    CHECK_EQ_U64(test, venue_calendar_bench_entry(1)->series[15], 0);
}

static bool series_round(void) {
    return venue_calendar_bench_series(7, "Invented Monthly") && bench_event_series(1, 7) && bench_event_series(2, 7);
}

static void t_new_set_facts_applied_twice_equal_once(ctest_t *test) {
    CHECK(test, reset_with_event(1));
    CHECK(test, series_round());
    memcpy(&snapshot, calendar_bench_calendar(), sizeof snapshot);
    CHECK(test, series_round());
    CHECK(test, bench_remove_series(9));
    CHECK_EQ_MEM(test, calendar_bench_calendar(), sizeof snapshot, &snapshot, sizeof snapshot);
}

CTEST_SUITE("venue_calendar_series_fold",
            {"event_series_set_on_a_known_entry_stores_the_series", t_event_series_set_on_a_known_entry_stores_the_series},
            {"event_series_set_on_an_unknown_id_makes_a_draft", t_event_series_set_on_an_unknown_id_makes_a_draft},
            {"event_series_set_with_zero_clears_the_series", t_event_series_set_with_zero_clears_the_series},
            {"event_series_set_on_a_full_calendar_is_dropped_and_counted",
             t_event_series_set_on_a_full_calendar_is_dropped_and_counted},
            {"series_set_adds_then_overwrites", t_series_set_adds_then_overwrites},
            {"series_set_with_zero_id_is_dropped_and_counted", t_series_set_with_zero_id_is_dropped_and_counted},
            {"series_set_on_a_full_table_is_dropped_and_counted", t_series_set_on_a_full_table_is_dropped_and_counted},
            {"series_removed_clears_the_record_and_events_keep_the_id",
             t_series_removed_clears_the_record_and_events_keep_the_id},
            {"series_removed_for_an_unknown_id_changes_nothing", t_series_removed_for_an_unknown_id_changes_nothing},
            {"event_removed_clears_the_series_of_the_entry", t_event_removed_clears_the_series_of_the_entry},
            {"new_set_facts_applied_twice_equal_once", t_new_set_facts_applied_twice_equal_once})
