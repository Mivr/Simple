#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/shared/outside_venue/tests/outside_venue_bench.h"

static outside_venue_calendar snapshot;
static outside_venue_calendar empty;
static const outside_venue_event *found[OUTSIDE_VENUE_EVENTS_CAP];

static const outside_venue_calendar *calendar(void) {
    return &outside_venue_bench_state()->calendar;
}

static unsigned number_of(const outside_venue_event *entry) {
    return ((unsigned)entry->core.event_id[14] << 8) | entry->core.event_id[15];
}

static size_t between(int64_t from_utc, int64_t to_utc, size_t cap) {
    outside_venue_span span = {.from_utc = from_utc, .to_utc = to_utc};
    return outside_venue_events_between(outside_venue_bench_state(), &span, found, cap);
}

static bool fill_events(unsigned count) {
    for (unsigned number = 0; number < count; number++) {
        if (!outside_venue_bench_event(number, (int64_t)number, (int64_t)number + 10)) return false;
    }
    return true;
}

static void t_event_set_stores_the_core(ctest_t *test) {
    calendar_event_set core = outside_venue_bench_core(7, 1000, 4600, 1);
    CHECK(test, outside_venue_bench_open());
    CHECK(test, outside_venue_bench_event_set(&core));
    CHECK_EQ_U64(test, calendar()->n_events, 1);
    CHECK(test, outside_venue_bench_entry(7) != NULL);
    if (outside_venue_bench_entry(7) == NULL) return;
    CHECK_EQ_MEM(test, &outside_venue_bench_entry(7)->core, sizeof core, &core, sizeof core);
}

static void t_event_named_and_slugged_store_the_text(ctest_t *test) {
    CHECK(test, outside_venue_bench_open());
    CHECK(test, outside_venue_bench_text(OUTSIDE_FOREIGN_CALENDAR_EVENT_NAMED, 3, "Invented Night"));
    CHECK(test, outside_venue_bench_text(OUTSIDE_FOREIGN_CALENDAR_EVENT_SLUGGED, 3, "invented-night"));
    CHECK_EQ_U64(test, calendar()->n_events, 1);
    CHECK(test, outside_venue_bench_entry(3) != NULL);
    if (outside_venue_bench_entry(3) == NULL) return;
    CHECK_EQ_STR(test, outside_venue_bench_entry(3)->name, "Invented Night");
    CHECK_EQ_STR(test, outside_venue_bench_entry(3)->slug, "invented-night");
}

static void fold_long_name(unsigned number, uint16_t declared, uint32_t present) {
    unsigned char payload[128] = {0};
    calendar_put_name head = {.text_bytes = declared};
    outside_venue_bench_id(head.event_id, number);
    memcpy(payload, &head, sizeof head);
    memset(payload + sizeof head, 'n', present);
    outside_venue_bench_fold_direct_at(OUTSIDE_FOREIGN_CALENDAR_EVENT_NAMED, payload, (uint32_t)sizeof head + present,
                                       BENCH_NOW * 1000000);
}

static void t_a_text_above_56_bytes_is_counted_not_applied(ctest_t *test) {
    char text[58];
    memset(text, 'n', 57);
    text[57] = '\0';
    CHECK(test, outside_venue_bench_open());
    fold_long_name(3, 57, 57);
    fold_long_name(3, 20, 19);
    CHECK_EQ_U64(test, calendar()->n_rejected, 2);
    CHECK(test, outside_venue_bench_entry(3) == NULL);
    text[56] = '\0';
    CHECK(test, outside_venue_bench_text(OUTSIDE_FOREIGN_CALENDAR_EVENT_NAMED, 3, text));
    CHECK_EQ_MEM(test, outside_venue_bench_entry(3)->name, 56, text, 56);
}

static void t_event_removed_clears_the_entry(ctest_t *test) {
    CHECK(test, outside_venue_bench_open());
    CHECK(test, outside_venue_bench_event(5, 100, 3700));
    CHECK(test, outside_venue_bench_remove_event(6));
    CHECK_EQ_U64(test, calendar()->n_events, 1);
    CHECK(test, outside_venue_bench_remove_event(5));
    CHECK_EQ_U64(test, calendar()->n_events, 0);
    CHECK(test, outside_venue_bench_entry(5) == NULL);
    CHECK_EQ_MEM(test, calendar(), sizeof empty, &empty, sizeof empty);
}

static void t_event_series_set_makes_a_draft_entry_when_the_event_is_new(ctest_t *test) {
    uint8_t series[OUTSIDE_VENUE_ID_BYTES];
    CHECK(test, outside_venue_bench_open());
    CHECK(test, outside_venue_bench_link(4, 3));
    CHECK_EQ_U64(test, calendar()->n_events, 1);
    CHECK(test, outside_venue_bench_entry(4) != NULL);
    if (outside_venue_bench_entry(4) == NULL) return;
    outside_venue_bench_series_id(series, 3);
    CHECK_EQ_MEM(test, outside_venue_bench_entry(4)->series, 16, series, 16);
    CHECK_EQ_U64(test, outside_venue_bench_entry(4)->core.brand, 0);
    CHECK_EQ_U64(test, between(INT64_MIN, INT64_MAX, 4), 0);
}

static bool fold_round(void) {
    return outside_venue_bench_event(2, 500, 4100) && outside_venue_bench_text(OUTSIDE_FOREIGN_CALENDAR_EVENT_NAMED, 2, "Two") &&
           outside_venue_bench_text(OUTSIDE_FOREIGN_CALENDAR_EVENT_SLUGGED, 2, "two") && outside_venue_bench_link(2, 5) &&
           outside_venue_bench_series(5, "Five") && outside_venue_bench_remove_event(9) && outside_venue_bench_drop_series(8);
}

static void t_state_facts_applied_twice_equal_once(ctest_t *test) {
    CHECK(test, outside_venue_bench_open());
    CHECK(test, fold_round());
    memcpy(&snapshot, calendar(), sizeof snapshot);
    CHECK(test, fold_round());
    CHECK_EQ_MEM(test, calendar(), sizeof snapshot, &snapshot, sizeof snapshot);
}

static void t_full_calendar_drops_and_counts_a_new_id(ctest_t *test) {
    CHECK(test, outside_venue_bench_open());
    CHECK(test, fill_events(OUTSIDE_VENUE_EVENTS_CAP));
    CHECK_EQ_U64(test, calendar()->n_events, OUTSIDE_VENUE_EVENTS_CAP);
    CHECK(test, outside_venue_bench_event(OUTSIDE_VENUE_EVENTS_CAP, 1, 3601));
    CHECK(test, outside_venue_bench_text(OUTSIDE_FOREIGN_CALENDAR_EVENT_NAMED, OUTSIDE_VENUE_EVENTS_CAP, "x"));
    CHECK(test, outside_venue_bench_link(OUTSIDE_VENUE_EVENTS_CAP, 3));
    CHECK_EQ_U64(test, calendar()->n_events, OUTSIDE_VENUE_EVENTS_CAP);
    CHECK_EQ_U64(test, calendar()->n_rejected, 3);
    CHECK(test, outside_venue_bench_entry(OUTSIDE_VENUE_EVENTS_CAP) == NULL);
    CHECK(test, outside_venue_bench_text(OUTSIDE_FOREIGN_CALENDAR_EVENT_NAMED, 0, "known"));
    CHECK_EQ_STR(test, outside_venue_bench_entry(0)->name, "known");
}

static void t_events_between_orders_by_start_then_id(ctest_t *test) {
    int64_t night = outside_venue_bench_start(1);
    CHECK(test, outside_venue_bench_open());
    CHECK(test, outside_venue_bench_event(9, night + 2 * BENCH_HOUR, night + 6 * BENCH_HOUR));
    CHECK(test, outside_venue_bench_event(4, night, night + 5 * BENCH_HOUR));
    CHECK(test, outside_venue_bench_event(3, night + 2 * BENCH_HOUR, night + 4 * BENCH_HOUR));
    CHECK(test, outside_venue_bench_event(8, outside_venue_bench_start(5), outside_venue_bench_start(5) + BENCH_HOUR));
    CHECK_EQ_U64(test, between(night, night + 1, 8), 3);
    CHECK_EQ_U64(test, number_of(found[0]), 4);
    CHECK_EQ_U64(test, number_of(found[1]), 3);
    CHECK_EQ_U64(test, number_of(found[2]), 9);
    CHECK_EQ_U64(test, between(night, night + 1, 2), 2);
    CHECK_EQ_U64(test, number_of(found[1]), 3);
    CHECK_EQ_U64(test, between(INT64_MIN, INT64_MAX, 8), 4);
    CHECK_EQ_U64(test, number_of(found[3]), 8);
}

static void t_events_between_spans_the_whole_night_of_an_event(ctest_t *test) {
    int64_t start = outside_venue_bench_start(2);
    int32_t night = eutime_night(start, OUTSIDE_VENUE_UTC_OFFSET_S);
    int64_t night_start = eutime_night_start_utc(night, OUTSIDE_VENUE_UTC_OFFSET_S);
    int64_t night_end = eutime_night_start_utc(night + 1, OUTSIDE_VENUE_UTC_OFFSET_S);
    CHECK(test, outside_venue_bench_open());
    CHECK(test, outside_venue_bench_event(1, start, start + BENCH_HOUR));
    CHECK_EQ_U64(test, between(night_start, night_start + 1, 4), 1);
    CHECK_EQ_U64(test, between(night_end - 1, night_end, 4), 1);
    CHECK_EQ_U64(test, between(night_end, night_end + BENCH_DAY, 4), 0);
    CHECK_EQ_U64(test, between(night_start - BENCH_DAY, night_start, 4), 0);
}

static void t_events_between_takes_null_and_empty_arguments(ctest_t *test) {
    outside_venue_span span = {.from_utc = INT64_MIN, .to_utc = INT64_MAX};
    CHECK(test, outside_venue_bench_open());
    CHECK(test, outside_venue_bench_event(1, 100, 200));
    CHECK_EQ_U64(test, outside_venue_events_between(NULL, &span, found, 4), 0);
    CHECK_EQ_U64(test, outside_venue_events_between(outside_venue_bench_state(), NULL, found, 4), 0);
    CHECK_EQ_U64(test, outside_venue_events_between(outside_venue_bench_state(), &span, NULL, 4), 0);
    CHECK_EQ_U64(test, outside_venue_events_between(outside_venue_bench_state(), &span, found, 0), 0);
    CHECK_EQ_U64(test, between(500, 500, 4), 0);
    CHECK(test, outside_venue_event_of(NULL, outside_venue_event_at(outside_venue_bench_state(), 0)->core.event_id) == NULL);
    CHECK(test, outside_venue_event_of(outside_venue_bench_state(), NULL) == NULL);
    CHECK(test, outside_venue_event_at(NULL, 0) == NULL);
    CHECK(test, outside_venue_event_at(outside_venue_bench_state(), OUTSIDE_VENUE_EVENTS_CAP) == NULL);
    CHECK(test, outside_venue_event_at(outside_venue_bench_state(), 0) != NULL);
}

static void t_kinds_the_module_does_not_fold_change_nothing(ctest_t *test) {
    calendar_put_event command = {.brand = 1, .start_utc = 10, .end_utc = 20};
    CHECK(test, outside_venue_bench_open());
    CHECK_EQ_I64(test, outside_venue_bench_fold(0x0999, &command, sizeof command, false), EVTEST_UNKNOWN_KIND);
    CHECK_EQ_I64(test, outside_venue_bench_fold(OUTSIDE_FOREIGN_CALENDAR_EVENT_SET, NULL, 0, false), EVTEST_INVALID);
    CHECK_EQ_MEM(test, calendar(), sizeof empty, &empty, sizeof empty);
}

CTEST_SUITE("outside_venue_calendar",
    {"event_set_stores_the_core", t_event_set_stores_the_core},
    {"event_named_and_slugged_store_the_text", t_event_named_and_slugged_store_the_text},
    {"a_text_above_56_bytes_is_counted_not_applied", t_a_text_above_56_bytes_is_counted_not_applied},
    {"event_removed_clears_the_entry", t_event_removed_clears_the_entry},
    {"event_series_set_makes_a_draft_entry_when_the_event_is_new", t_event_series_set_makes_a_draft_entry_when_the_event_is_new},
    {"state_facts_applied_twice_equal_once", t_state_facts_applied_twice_equal_once},
    {"full_calendar_drops_and_counts_a_new_id", t_full_calendar_drops_and_counts_a_new_id},
    {"events_between_orders_by_start_then_id", t_events_between_orders_by_start_then_id},
    {"events_between_spans_the_whole_night_of_an_event", t_events_between_spans_the_whole_night_of_an_event},
    {"events_between_takes_null_and_empty_arguments", t_events_between_takes_null_and_empty_arguments},
    {"kinds_the_module_does_not_fold_change_nothing", t_kinds_the_module_does_not_fold_change_nothing})
