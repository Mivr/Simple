#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/shared/venue_calendar/src/venue_calendar_glue.h"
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

static void direct_text(uint16_t kind, unsigned number, uint32_t bytes, uint32_t present) {
    static unsigned char text[VENUE_CALENDAR_TEXT * 2];
    calendar_put_name event = {.text_bytes = (uint16_t)bytes};
    ev_head head = {0};
    ev_bytes tail = {.bytes = text, .len = present};
    memset(text, 'x', sizeof text);
    calendar_bench_id(event.event_id, number);
    if (kind == CALENDAR_EVENT_NAMED) venue_calendar_calendar_on_event_named(bench_calendar_to_change(), &head, &event, tail);
    else venue_calendar_calendar_on_event_slugged(bench_calendar_to_change(), &head, &event, tail);
}

static void direct_brand(uint8_t brand, uint8_t name_bytes, uint8_t url_bytes, uint32_t present) {
    static unsigned char text[VENUE_CALENDAR_TEXT * 2];
    calendar_brand_set event = {.brand = brand, .name_bytes = name_bytes, .url_bytes = url_bytes};
    ev_head head = {0};
    ev_bytes tail = {.bytes = text, .len = present};
    memset(text, 'x', sizeof text);
    venue_calendar_calendar_on_brand_set(bench_calendar_to_change(), &head, &event, tail);
}

static void direct_series(unsigned number, uint32_t bytes, uint32_t present) {
    static unsigned char text[VENUE_CALENDAR_TEXT * 2];
    calendar_put_series event = {.name_bytes = (uint16_t)bytes};
    ev_head head = {0};
    ev_bytes tail = {.bytes = text, .len = present};
    memset(text, 'x', sizeof text);
    venue_calendar_bench_series_id(event.series_id, number);
    venue_calendar_calendar_on_series_set(bench_calendar_to_change(), &head, &event, tail);
}

static void t_event_text_of_57_bytes_is_counted_not_stored(ctest_t *test) {
    CHECK(test, calendar_bench_open());
    CHECK(test, calendar_bench_add_event(1, 100, 200));
    keep_before();
    direct_text(CALENDAR_EVENT_NAMED, 1, VENUE_CALENDAR_TEXT + 1, VENUE_CALENDAR_TEXT + 1);
    direct_text(CALENDAR_EVENT_SLUGGED, 1, VENUE_CALENDAR_TEXT + 1, VENUE_CALENDAR_TEXT + 1);
    direct_text(CALENDAR_EVENT_NAMED, 9, VENUE_CALENDAR_TEXT + 1, VENUE_CALENDAR_TEXT + 1);
    direct_text(CALENDAR_EVENT_NAMED, 1, 10, 9);
    CHECK(test, unchanged_but_rejected(4));
    direct_text(CALENDAR_EVENT_NAMED, 1, VENUE_CALENDAR_TEXT, VENUE_CALENDAR_TEXT);
    CHECK_EQ_U64(test, strlen(venue_calendar_bench_entry(1)->name), VENUE_CALENDAR_TEXT);
}

static void t_brand_text_past_the_range_is_counted_not_stored(ctest_t *test) {
    CHECK(test, calendar_bench_open());
    keep_before();
    direct_brand(1, VENUE_CALENDAR_BRAND_NAME + 1, 0, VENUE_CALENDAR_BRAND_NAME + 1);
    direct_brand(1, 0, VENUE_CALENDAR_BRAND_URL + 1, VENUE_CALENDAR_BRAND_URL + 1);
    direct_brand(1, 255, 255, 510);
    direct_brand(1, 10, 10, 19);
    CHECK(test, unchanged_but_rejected(4));
    direct_brand(1, VENUE_CALENDAR_BRAND_NAME, VENUE_CALENDAR_BRAND_URL, 68);
    CHECK_EQ_U64(test, (uint8_t)calendar_bench_calendar()->brands[0].name[VENUE_CALENDAR_BRAND_NAME - 1], 'x');
    CHECK_EQ_U64(test, (uint8_t)calendar_bench_calendar()->brands[0].url_base[VENUE_CALENDAR_BRAND_URL - 1], 'x');
}

static void t_series_text_past_the_range_is_counted_not_stored(ctest_t *test) {
    CHECK(test, calendar_bench_open());
    CHECK(test, venue_calendar_bench_series(1, "Kept"));
    keep_before();
    direct_series(1, VENUE_CALENDAR_TEXT + 1, VENUE_CALENDAR_TEXT + 1);
    direct_series(2, VENUE_CALENDAR_TEXT + 1, VENUE_CALENDAR_TEXT + 1);
    direct_series(2, 10, 9);
    CHECK(test, unchanged_but_rejected(3));
}

static void t_stored_values_past_every_range_are_kept_and_selected_safely(ctest_t *test) {
    calendar_event_set core = calendar_bench_core(1, INT64_MIN, INT64_MAX, 255);
    venue_calendar_filter filter = {.now_utc = INT64_MIN, .brand = 255};
    core.extra_brands = 255;
    core.status = 255;
    core.kind = 255;
    core.flags = 255;
    CHECK(test, calendar_bench_open());
    CHECK_EQ_I64(test, venue_calendar_bench_fold(CALENDAR_EVENT_SET, &core, sizeof core, true), EVTEST_OK);
    CHECK_EQ_MEM(test, &venue_calendar_bench_entry(1)->core, sizeof core, &core, sizeof core);
    CHECK_EQ_U64(test, venue_calendar_upcoming(calendar_bench_calendar(), &filter, listed, 4), 0);
    core.status = VENUE_CALENDAR_STATUS_PUBLISHED;
    CHECK_EQ_I64(test, venue_calendar_bench_fold(CALENDAR_EVENT_SET, &core, sizeof core, true), EVTEST_OK);
    CHECK_EQ_U64(test, venue_calendar_upcoming(calendar_bench_calendar(), &filter, listed, 4), 1);
    filter.brand = 200;
    CHECK_EQ_U64(test, venue_calendar_upcoming(calendar_bench_calendar(), &filter, listed, 4), 0);
    filter.brand = 9;
    CHECK_EQ_U64(test, venue_calendar_upcoming(calendar_bench_calendar(), &filter, listed, 4), 0);
}

static void t_one_past_a_range_is_invalid_and_changes_nothing(ctest_t *test) {
    calendar_event_set core = calendar_bench_core(1, 100, 200, 9);
    CHECK(test, calendar_bench_open());
    keep_before();
    CHECK_EQ_I64(test, venue_calendar_bench_fold(CALENDAR_EVENT_SET, &core, sizeof core, false), EVTEST_INVALID);
    core.brand = 1;
    core.status = 5;
    CHECK_EQ_I64(test, venue_calendar_bench_fold(CALENDAR_EVENT_SET, &core, sizeof core, false), EVTEST_INVALID);
    core.status = 1;
    core.kind = 4;
    CHECK_EQ_I64(test, venue_calendar_bench_fold(CALENDAR_EVENT_SET, &core, sizeof core, false), EVTEST_INVALID);
    CHECK(test, unchanged_but_rejected(0));
}

static void t_a_brand_is_found_only_when_set(ctest_t *test) {
    CHECK(test, calendar_bench_open());
    CHECK(test, bench_brand(3, "Third", "https://events.example/c/"));
    CHECK(test, venue_calendar_brand_of(calendar_bench_calendar(), 3) == &calendar_bench_calendar()->brands[2]);
    CHECK(test, venue_calendar_brand_of(calendar_bench_calendar(), 2) == NULL);
    CHECK(test, venue_calendar_brand_of(calendar_bench_calendar(), 0) == NULL);
    CHECK(test, venue_calendar_brand_of(calendar_bench_calendar(), 9) == NULL);
    CHECK(test, venue_calendar_brand_of(NULL, 3) == NULL);
}

static void t_event_at_and_series_at_skip_unused_slots(ctest_t *test) {
    CHECK(test, calendar_bench_open());
    CHECK(test, bench_fill_events(3));
    CHECK(test, bench_remove_event(1));
    CHECK(test, venue_calendar_bench_series(5, "Five"));
    CHECK(test, venue_calendar_event_at(calendar_bench_calendar(), 0) != NULL);
    CHECK(test, venue_calendar_event_at(calendar_bench_calendar(), 1) == NULL);
    CHECK(test, venue_calendar_event_at(calendar_bench_calendar(), 2) != NULL);
    CHECK(test, venue_calendar_series_at(calendar_bench_calendar(), 0) != NULL);
    CHECK(test, venue_calendar_series_at(calendar_bench_calendar(), 1) == NULL);
}

static void t_a_freed_slot_is_claimed_first(ctest_t *test) {
    CHECK(test, calendar_bench_open());
    CHECK(test, bench_fill_events(4));
    CHECK(test, bench_remove_event(2));
    CHECK(test, calendar_bench_add_event(9, 100, 200));
    CHECK(test, venue_calendar_event_at(calendar_bench_calendar(), 2) == venue_calendar_bench_entry(9));
    CHECK_EQ_U64(test, calendar_bench_calendar()->n_events, 4);
}

static void t_end_minus_one_on_a_stored_end_at_int64_min_is_not_taken(ctest_t *test) {
    venue_calendar_span everything = {.from_utc = INT64_MIN, .to_utc = INT64_MAX};
    CHECK(test, calendar_bench_open());
    CHECK(test, calendar_bench_add_event(1, 1796414400, INT64_MIN));
    CHECK(test, calendar_bench_add_event(2, INT64_MIN + 1, INT64_MIN));
    CHECK_EQ_U64(test, venue_calendar_events_between(calendar_bench_calendar(), &everything, listed, 4), 2);
    CHECK_EQ_I64(test, venue_calendar_event_night(venue_calendar_bench_entry(1)), 20791);
}

static void t_night_plus_one_on_a_stored_night_at_int32_max_is_not_taken(ctest_t *test) {
    CHECK(test, calendar_bench_open());
    CHECK(test, calendar_bench_add_event(1, 1796414400, 1796443200));
    CHECK_EQ_U64(test, venue_calendar_events_on_night(calendar_bench_calendar(), INT32_MAX, listed, 4), 0);
    CHECK_EQ_U64(test, venue_calendar_events_on_night(calendar_bench_calendar(), INT32_MAX - 1, listed, 4), 0);
    CHECK_EQ_U64(test, venue_calendar_events_on_night(calendar_bench_calendar(), INT32_MIN, listed, 4), 0);
}

CTEST_SUITE("venue_calendar_range",
            {"event_text_of_57_bytes_is_counted_not_stored", t_event_text_of_57_bytes_is_counted_not_stored},
            {"brand_text_past_the_range_is_counted_not_stored", t_brand_text_past_the_range_is_counted_not_stored},
            {"series_text_past_the_range_is_counted_not_stored", t_series_text_past_the_range_is_counted_not_stored},
            {"stored_values_past_every_range_are_kept_and_selected_safely",
             t_stored_values_past_every_range_are_kept_and_selected_safely},
            {"one_past_a_range_is_invalid_and_changes_nothing", t_one_past_a_range_is_invalid_and_changes_nothing},
            {"end_minus_one_on_a_stored_end_at_int64_min_is_not_taken",
             t_end_minus_one_on_a_stored_end_at_int64_min_is_not_taken},
            {"night_plus_one_on_a_stored_night_at_int32_max_is_not_taken",
             t_night_plus_one_on_a_stored_night_at_int32_max_is_not_taken},
            {"a_brand_is_found_only_when_set", t_a_brand_is_found_only_when_set},
            {"event_at_and_series_at_skip_unused_slots", t_event_at_and_series_at_skip_unused_slots},
            {"a_freed_slot_is_claimed_first", t_a_freed_slot_is_claimed_first})
