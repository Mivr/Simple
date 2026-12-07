#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/calendar/cal/tests/cal_bench.h"

enum { NEW_NUMBER = 9000 };

static venue_calendar_state image;

static bool open_with_image(void) {
    if (!cal_bench_open() || !bench_seed_brand(1)) return false;
    memcpy(&image.calendar, bench_calendar(), sizeof image.calendar);
    return true;
}

static bool preset_image(void) {
    return cal_bench_preset(&image.calendar);
}

static void fill_array(void) {
    for (unsigned number = 0; number < VENUE_CALENDAR_EVENTS_CAP; number++) {
        calendar_put_event core = bench_core(number, 1, 2, 1);
        memcpy(&image.calendar.events[number].core, &core, sizeof core);
        image.calendar.events[number].used = 1;
    }
}

static void t_put_event_on_a_stored_count_past_the_limit_is_refused_full(ctest_t *test) {
    calendar_put_event core = bench_core(NEW_NUMBER, 1, 2, 1);
    CHECK(test, open_with_image());
    image.calendar.n_events = UINT32_MAX;
    CHECK(test, preset_image());
    CHECK_EQ_I64(test, bench_put_event(&core), EVTEST_OK);
    CHECK(test, bench_only_rejected(CALENDAR_REJECTED_FULL, core.event_id));
    image.calendar.n_events = VENUE_CALENDAR_EVENTS_CAP;
    CHECK(test, preset_image());
    CHECK_EQ_I64(test, bench_put_event(&core), EVTEST_OK);
    CHECK(test, bench_only_rejected(CALENDAR_REJECTED_FULL, core.event_id));
}

static void t_put_series_on_a_stored_count_past_the_limit_is_refused_full(ctest_t *test) {
    uint8_t identity[16];
    bench_series_id(identity, 5);
    CHECK(test, open_with_image());
    image.calendar.n_series = UINT32_MAX;
    CHECK(test, preset_image());
    CHECK_EQ_I64(test, bench_put_series(5, "Stored Past"), EVTEST_OK);
    CHECK(test, bench_only_rejected(CALENDAR_REJECTED_FULL, identity));
    CHECK_EQ_I64(test, bench_put_event_series(NEW_NUMBER, 5), EVTEST_OK);
    CHECK(test, cal_bench_only_kind(CALENDAR_EVENT_SERIES_SET));
}

static void t_stored_fold_outside_the_array_changes_nothing_in_a_full_state(ctest_t *test) {
    static venue_calendar_calendar before;
    calendar_put_event core = bench_core(NEW_NUMBER, 1, 2, 1);
    CHECK(test, open_with_image());
    fill_array();
    image.calendar.n_events = 0;
    CHECK(test, preset_image());
    CHECK_EQ_I64(test, bench_put_event(&core), EVTEST_OK);
    CHECK_EQ_U64(test, bench_calendar()->n_rejected, 1);
    memcpy(&before, bench_calendar(), sizeof before);
    before.n_rejected = 0;
    CHECK(test, bench_entry(NEW_NUMBER) == NULL);
    CHECK_EQ_U64(test, bench_calendar()->n_events, 0);
    CHECK_EQ_MEM(test, bench_calendar()->events, sizeof before.events, image.calendar.events, sizeof image.calendar.events);
}

static void t_a_stored_brand_byte_other_than_its_slot_counts_as_unset(ctest_t *test) {
    calendar_put_event core = bench_core(1, 1, 2, 1);
    CHECK(test, open_with_image());
    image.calendar.brands[0].brand = 5;
    CHECK(test, preset_image());
    CHECK_EQ_I64(test, bench_put_event(&core), EVTEST_OK);
    CHECK(test, bench_only_rejected(CALENDAR_REJECTED_BAD_BRAND, core.event_id));
    image.calendar.brands[0].brand = 0;
    CHECK(test, preset_image());
    CHECK_EQ_I64(test, bench_put_event(&core), EVTEST_OK);
    CHECK(test, bench_only_rejected(CALENDAR_REJECTED_BAD_BRAND, core.event_id));
}

static void t_extreme_times_are_compared_not_computed(ctest_t *test) {
    calendar_put_event widest = bench_core(1, INT64_MIN, INT64_MAX, 1);
    calendar_put_event backwards = bench_core(2, INT64_MAX, INT64_MIN, 1);
    calendar_put_event top = bench_core(3, INT64_MAX, INT64_MAX, 1);
    CHECK(test, open_with_image());
    CHECK(test, preset_image());
    CHECK_EQ_I64(test, bench_put_event(&widest), EVTEST_OK);
    CHECK(test, cal_bench_only_kind(CALENDAR_EVENT_SET));
    CHECK_EQ_I64(test, bench_put_event(&backwards), EVTEST_OK);
    CHECK(test, bench_only_rejected(CALENDAR_REJECTED_BAD_TIME, backwards.event_id));
    CHECK_EQ_I64(test, bench_put_event(&top), EVTEST_OK);
    CHECK(test, cal_bench_only_kind(CALENDAR_EVENT_SET));
    CHECK_EQ_I64(test, bench_put_event(&widest), EVTEST_OK);
    CHECK_EQ_U64(test, bench_outputs(), 0);
}

static void t_a_stored_series_record_with_a_zero_id_is_never_matched(ctest_t *test) {
    CHECK(test, open_with_image());
    memset(&image.calendar.series[0], 0, sizeof image.calendar.series[0]);
    memcpy(image.calendar.series[0].name, "Orphan", 6);
    image.calendar.n_series = 1;
    CHECK(test, preset_image());
    CHECK_EQ_I64(test, bench_drop_series(0), EVTEST_OK);
    CHECK_EQ_U64(test, bench_outputs(), 0);
    CHECK_EQ_I64(test, bench_series_gap(0, 0, CALENDAR_GAP_FROM_LOWEST | CALENDAR_GAP_TO_HIGHEST), EVTEST_OK);
    CHECK_EQ_U64(test, bench_outputs(), 0);
}

CTEST_SUITE("cal_stored",
    {"put_event_on_a_stored_count_past_the_limit_is_refused_full",
     t_put_event_on_a_stored_count_past_the_limit_is_refused_full},
    {"put_series_on_a_stored_count_past_the_limit_is_refused_full",
     t_put_series_on_a_stored_count_past_the_limit_is_refused_full},
    {"stored_fold_outside_the_array_changes_nothing_in_a_full_state",
     t_stored_fold_outside_the_array_changes_nothing_in_a_full_state},
    {"a_stored_brand_byte_other_than_its_slot_counts_as_unset",
     t_a_stored_brand_byte_other_than_its_slot_counts_as_unset},
    {"extreme_times_are_compared_not_computed", t_extreme_times_are_compared_not_computed},
    {"a_stored_series_record_with_a_zero_id_is_never_matched", t_a_stored_series_record_with_a_zero_id_is_never_matched})
