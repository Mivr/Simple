#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/shared/venue_calendar/tests/venue_calendar_bench.h"

static venue_calendar_calendar before;
static const venue_calendar_entry *listed[VENUE_CALENDAR_EVENTS_CAP];

static void keep_before(void) {
    memcpy(&before, calendar_bench_calendar(), sizeof before);
}

static bool unchanged_but_rejected(unsigned rejected) {
    static venue_calendar_calendar expected;
    memcpy(&expected, &before, sizeof expected);
    expected.n_rejected = before.n_rejected + rejected;
    return memcmp(calendar_bench_calendar(), &expected, sizeof expected) == 0;
}

static bool fold_stored(uint16_t kind, const void *bytes, uint32_t length) {
    return venue_calendar_bench_fold(kind, bytes, length, true) == EVTEST_OK;
}

static void t_night_of_an_event_as_before(ctest_t *test) {
    CHECK(test, calendar_bench_open());
    CHECK(test, calendar_bench_add_event(1, 1796414400, 1796443200));
    CHECK(test, calendar_bench_add_event(2, 1796464800, 1796468400));
    CHECK(test, calendar_bench_add_event(3, 1796464799, 1796468400));
    CHECK(test, calendar_bench_add_event(4, 1774774800, 1774778400));
    CHECK(test, calendar_bench_add_event(5, 1792922400, 1792926000));
    CHECK(test, calendar_bench_text(CALENDAR_EVENT_NAMED, 6, "Draft"));
    CHECK_EQ_I64(test, venue_calendar_event_night(venue_calendar_bench_entry(1)), 20791);
    CHECK_EQ_I64(test, venue_calendar_event_night(venue_calendar_bench_entry(2)), 20792);
    CHECK_EQ_I64(test, venue_calendar_event_night(venue_calendar_bench_entry(3)), 20791);
    CHECK_EQ_I64(test, venue_calendar_event_night(venue_calendar_bench_entry(4)), 20541);
    CHECK_EQ_I64(test, venue_calendar_event_night(venue_calendar_bench_entry(5)), 20751);
    CHECK_EQ_I64(test, venue_calendar_event_night(venue_calendar_bench_entry(6)), INT32_MIN);
}

static void t_night_of_a_stored_start_at_the_limits_is_clamped(ctest_t *test) {
    CHECK(test, calendar_bench_open());
    CHECK(test, calendar_bench_add_event(1, INT64_MIN, INT64_MIN));
    CHECK(test, calendar_bench_add_event(2, INT64_MAX, INT64_MAX));
    CHECK_EQ_I64(test, venue_calendar_event_night(venue_calendar_bench_entry(1)), -1);
    CHECK_EQ_I64(test, venue_calendar_event_night(venue_calendar_bench_entry(2)), 84005);
}

static void t_a_stored_span_at_the_limits_is_listed_in_start_order(ctest_t *test) {
    venue_calendar_span everything = {.from_utc = INT64_MIN, .to_utc = INT64_MAX};
    CHECK(test, calendar_bench_open());
    CHECK(test, calendar_bench_add_event(1, INT64_MIN, INT64_MAX));
    CHECK(test, calendar_bench_add_event(2, 1000, INT64_MIN));
    CHECK(test, calendar_bench_add_event(3, INT64_MAX, INT64_MIN));
    CHECK(test, calendar_bench_add_event(4, INT64_MIN, INT64_MIN + 1));
    CHECK_EQ_U64(test, venue_calendar_events_between(calendar_bench_calendar(), &everything, listed, VENUE_CALENDAR_EVENTS_CAP), 4);
    CHECK_EQ_U64(test, bench_number_of(listed[0]), 1);
    CHECK_EQ_U64(test, bench_number_of(listed[1]), 4);
    CHECK_EQ_U64(test, bench_number_of(listed[2]), 2);
    CHECK_EQ_U64(test, bench_number_of(listed[3]), 3);
}

static void t_stored_event_index_past_the_array_changes_nothing(ctest_t *test) {
    CHECK(test, calendar_bench_open());
    CHECK(test, bench_fill_events(VENUE_CALENDAR_EVENTS_CAP));
    keep_before();
    CHECK(test, venue_calendar_event_at(calendar_bench_calendar(), VENUE_CALENDAR_EVENTS_CAP - 1) != NULL);
    CHECK(test, venue_calendar_event_at(calendar_bench_calendar(), VENUE_CALENDAR_EVENTS_CAP) == NULL);
    CHECK(test, venue_calendar_event_at(calendar_bench_calendar(), SIZE_MAX) == NULL);
    CHECK(test, venue_calendar_series_at(calendar_bench_calendar(), VENUE_CALENDAR_SERIES_CAP) == NULL);
    CHECK(test, venue_calendar_series_at(calendar_bench_calendar(), SIZE_MAX) == NULL);
    CHECK(test, venue_calendar_event_at(NULL, 0) == NULL);
    CHECK_EQ_MEM(test, calendar_bench_calendar(), sizeof before, &before, sizeof before);
}

static void t_stored_count_past_the_array_changes_nothing(ctest_t *test) {
    CHECK(test, calendar_bench_open());
    CHECK(test, calendar_bench_add_event(1, 100, 200));
    bench_calendar_to_change()->n_events = UINT32_MAX;
    keep_before();
    CHECK(test, bench_remove_event(77));
    CHECK(test, calendar_bench_add_event(2, 100, 200));
    CHECK(test, calendar_bench_text(CALENDAR_EVENT_NAMED, 3, "Three"));
    CHECK(test, bench_event_series(4, 7));
    CHECK(test, unchanged_but_rejected(3));
    CHECK(test, calendar_bench_add_event(1, 150, 250));
    CHECK_EQ_I64(test, venue_calendar_bench_entry(1)->core.end_utc, 250);
}

static bool open_full(void) {
    if (!calendar_bench_open() || !bench_fill_events(VENUE_CALENDAR_EVENTS_CAP)) return false;
    for (unsigned number = 1; number <= VENUE_CALENDAR_SERIES_CAP; number++) {
        if (!venue_calendar_bench_series(number, "Filler")) return false;
    }
    return true;
}

static bool fold_brands_past_the_array(void) {
    calendar_brand_set brand = {.brand = 9};
    bool nine = fold_stored(CALENDAR_BRAND_SET, &brand, sizeof brand);
    brand.brand = 0;
    bool zero = fold_stored(CALENDAR_BRAND_SET, &brand, sizeof brand);
    brand.brand = 255;
    return nine && zero && fold_stored(CALENDAR_BRAND_SET, &brand, sizeof brand);
}

static void t_stored_fold_outside_the_array_changes_nothing_in_a_full_state(ctest_t *test) {
    CHECK(test, open_full());
    keep_before();
    CHECK(test, fold_brands_past_the_array());
    CHECK(test, calendar_bench_add_event(VENUE_CALENDAR_EVENTS_CAP + 1, 1, 2));
    CHECK(test, venue_calendar_bench_series(VENUE_CALENDAR_SERIES_CAP + 1, "Late"));
    CHECK(test, bench_remove_event(VENUE_CALENDAR_EVENTS_CAP + 2));
    CHECK(test, bench_remove_series(VENUE_CALENDAR_SERIES_CAP + 2));
    CHECK(test, unchanged_but_rejected(5));
}

static bool fold_run(void) {
    return bench_brand(2, "Second", "https://events.example/b/") && calendar_bench_add_event(1, 100, 5000) &&
           calendar_bench_text(CALENDAR_EVENT_NAMED, 1, "One") && calendar_bench_text(CALENDAR_EVENT_SLUGGED, 1, "one") &&
           venue_calendar_bench_series(4, "Four") && bench_event_series(1, 4) && calendar_bench_add_event(2, 300, 900) &&
           bench_remove_event(2) && calendar_bench_rejected(5, CALENDAR_REJECTED_FULL);
}

static void t_refold_gives_the_same_state(ctest_t *test) {
    CHECK(test, calendar_bench_open());
    CHECK(test, fold_run());
    keep_before();
    CHECK(test, calendar_bench_refold());
    CHECK_EQ_MEM(test, calendar_bench_calendar(), sizeof before, &before, sizeof before);
    CHECK_EQ_U64(test, calendar_bench_calendar()->n_events, 1);
}

static void t_rejected_count_saturates(ctest_t *test) {
    CHECK(test, calendar_bench_open());
    bench_calendar_to_change()->n_rejected = UINT32_MAX - 1u;
    CHECK(test, calendar_bench_rejected(1, CALENDAR_REJECTED_FULL));
    CHECK_EQ_U64(test, calendar_bench_calendar()->n_rejected, UINT32_MAX);
    CHECK(test, calendar_bench_rejected(1, CALENDAR_REJECTED_FULL));
    CHECK(test, venue_calendar_bench_series(0, "Nobody"));
    CHECK_EQ_U64(test, calendar_bench_calendar()->n_rejected, UINT32_MAX);
}

static void t_series_count_saturates_at_the_top(ctest_t *test) {
    CHECK(test, calendar_bench_open());
    bench_calendar_to_change()->n_series = UINT32_MAX;
    CHECK(test, venue_calendar_bench_series(1, "First"));
    CHECK_EQ_U64(test, calendar_bench_calendar()->n_series, UINT32_MAX);
    CHECK_EQ_STR(test, calendar_bench_calendar()->series[0].name, "First");
}

static void t_counts_floor_at_zero(ctest_t *test) {
    CHECK(test, calendar_bench_open());
    CHECK(test, calendar_bench_add_event(1, 100, 200));
    CHECK(test, venue_calendar_bench_series(1, "First"));
    bench_calendar_to_change()->n_events = 0;
    bench_calendar_to_change()->n_series = 0;
    CHECK(test, bench_remove_event(1));
    CHECK(test, bench_remove_series(1));
    CHECK_EQ_U64(test, calendar_bench_calendar()->n_events, 0);
    CHECK_EQ_U64(test, calendar_bench_calendar()->n_series, 0);
    CHECK(test, venue_calendar_bench_entry(1) == NULL);
}

CTEST_SUITE("venue_calendar_stored",
            {"night_of_an_event_as_before", t_night_of_an_event_as_before},
            {"night_of_a_stored_start_at_the_limits_is_clamped", t_night_of_a_stored_start_at_the_limits_is_clamped},
            {"a_stored_span_at_the_limits_is_listed_in_start_order", t_a_stored_span_at_the_limits_is_listed_in_start_order},
            {"stored_event_index_past_the_array_changes_nothing", t_stored_event_index_past_the_array_changes_nothing},
            {"stored_count_past_the_array_changes_nothing", t_stored_count_past_the_array_changes_nothing},
            {"stored_fold_outside_the_array_changes_nothing_in_a_full_state",
             t_stored_fold_outside_the_array_changes_nothing_in_a_full_state},
            {"refold_gives_the_same_state", t_refold_gives_the_same_state},
            {"rejected_count_saturates", t_rejected_count_saturates},
            {"series_count_saturates_at_the_top", t_series_count_saturates_at_the_top},
            {"counts_floor_at_zero", t_counts_floor_at_zero})
