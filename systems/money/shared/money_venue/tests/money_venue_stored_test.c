#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_venue/tests/money_venue_bench.h"

static money_venue_venue image;
static money_venue_venue second;
static money_venue_shifts_shift shown[MONEY_VENUE_PER_EVENT];
static const money_venue_event *listed[MONEY_VENUE_EVENTS_CAP];

static void t_a_stored_event_count_past_the_array_refuses_a_new_event(ctest_t *test) {
    CHECK(test, money_venue_bench_scene());
    image = *money_venue_bench_state();
    image.calendar.n_events = UINT32_MAX;
    CHECK_EQ_I64(test, money_venue_bench_preset_state(&image), EVTEST_OK);
    CHECK(test, money_venue_bench_event(77, 100, 200));
    CHECK_EQ_U64(test, money_venue_bench_state()->calendar.n_events, UINT32_MAX);
    CHECK_EQ_U64(test, money_venue_bench_state()->calendar.n_rejected, 1);
    CHECK(test, money_venue_bench_entry(77) == NULL);
    CHECK(test, money_venue_bench_entry(1) != NULL);
}

static void t_the_roster_counts_saturate_at_the_top_and_floor_at_zero(ctest_t *test) {
    CHECK(test, money_venue_bench_scene());
    image = *money_venue_bench_state();
    image.roster.n_events = UINT32_MAX;
    image.roster.n_series = 0;
    image.roster.n_unapplied = UINT32_MAX;
    CHECK_EQ_I64(test, money_venue_bench_preset_state(&image), EVTEST_OK);
    CHECK(test, money_venue_bench_row(50, (money_venue_bench_place){BENCH_DOOR, 1}, STAFF_ROW_ADDED, 0));
    CHECK_EQ_U64(test, money_venue_bench_state()->roster.n_events, UINT32_MAX);
    CHECK(test, money_venue_bench_defaults(3, &(money_venue_line){0, 0, 0, 0}, 0));
    CHECK_EQ_U64(test, money_venue_bench_state()->roster.n_series, 0);
    CHECK(test, money_venue_bench_row(51, (money_venue_bench_place){0, 1}, 0, 0));
    CHECK_EQ_U64(test, money_venue_bench_state()->roster.n_unapplied, UINT32_MAX);
}

static void t_the_rejected_counts_saturate_at_the_top(ctest_t *test) {
    CHECK(test, money_venue_bench_open());
    image = *money_venue_bench_state();
    image.calendar.n_rejected = UINT32_MAX - 1u;
    image.calendar.n_events = MONEY_VENUE_EVENTS_CAP;
    image.people.n_rejected = UINT32_MAX - 1u;
    CHECK_EQ_I64(test, money_venue_bench_preset_state(&image), EVTEST_OK);
    for (unsigned count = 0; count < 3; count++) {
        CHECK_EQ_I64(test, money_venue_bench_removed(9), EVTEST_OK);
        CHECK(test, money_venue_bench_event(count, 100, 200));
    }
    CHECK_EQ_U64(test, money_venue_bench_state()->people.n_rejected, UINT32_MAX);
    CHECK_EQ_U64(test, money_venue_bench_state()->calendar.n_rejected, UINT32_MAX);
}

static void t_a_stored_row_count_past_the_array_is_read_as_sixteen(ctest_t *test) {
    money_venue_shifts_event event;
    CHECK(test, money_venue_bench_scene());
    CHECK(test, money_venue_bench_row(2, (money_venue_bench_place){BENCH_DOOR, 1}, STAFF_ROW_ADDED, 3));
    image = *money_venue_bench_state();
    for (unsigned index = 0; index < MONEY_VENUE_ROSTER_EVENTS_CAP; index++) {
        if (image.roster.event[index].state != MONEY_VENUE_ENTRY_FREE) image.roster.event[index].n_rows = UINT8_MAX;
    }
    CHECK_EQ_I64(test, money_venue_bench_preset_state(&image), EVTEST_OK);
    CHECK(test, money_venue_bench_shifts_event(2, &event));
    CHECK(test, money_venue_shifts_view(money_venue_bench_state(), &event, shown, MONEY_VENUE_PER_EVENT) <= MONEY_VENUE_PER_EVENT);
    CHECK(test, money_venue_bench_drop_row(2, (money_venue_bench_place){BENCH_DOOR, 1}));
    CHECK(test, money_venue_bench_row(2, (money_venue_bench_place){BENCH_HOST, 1}, STAFF_ROW_ADDED, 0));
    CHECK_EQ_U64(test, money_venue_bench_held(2)->n_rows, UINT8_MAX);
}

static void t_a_stored_head_count_past_the_lines_is_read_as_the_lines_held(ctest_t *test) {
    money_venue_shifts_event event;
    CHECK(test, money_venue_bench_scene());
    image = *money_venue_bench_state();
    image.roster.series[0].n_heads = UINT8_MAX;
    image.roster.series[0].n_lines = UINT8_MAX;
    CHECK_EQ_I64(test, money_venue_bench_preset_state(&image), EVTEST_OK);
    CHECK(test, money_venue_bench_shifts_event(1, &event));
    CHECK_EQ_U64(test, money_venue_shifts_view(money_venue_bench_state(), &event, shown, MONEY_VENUE_PER_EVENT), 3);
    CHECK(test, money_venue_bench_frozen(1, 3, money_venue_bench_start(1), money_venue_bench_start(1) + BENCH_HOUR));
    CHECK(test, money_venue_bench_held(1)->n_rows <= MONEY_VENUE_PER_EVENT);
}

static void t_a_view_of_an_event_at_the_edge_of_time_does_not_overflow(ctest_t *test) {
    CHECK(test, money_venue_bench_scene());
    CHECK(test, money_venue_bench_event(1, INT64_MAX, INT64_MIN));
    CHECK(test, money_venue_bench_link(1, 3));
    CHECK(test, money_venue_bench_defaults_at(3, &(money_venue_line){BENCH_HOST, 1, 1440, -1440}, 1, INT64_MIN / 1000000));
    CHECK_EQ_U64(test, money_venue_bench_view(1, shown, MONEY_VENUE_PER_EVENT), 1);
    CHECK_EQ_I64(test, shown[0].start_utc, INT64_MAX);
    CHECK_EQ_I64(test, shown[0].end_utc, INT64_MIN);
}

static void t_the_night_of_a_stored_start_at_the_limits_is_clamped(ctest_t *test) {
    CHECK(test, money_venue_bench_open());
    CHECK(test, money_venue_bench_event(1, INT64_MAX, INT64_MAX));
    CHECK(test, money_venue_bench_event(2, INT64_MIN, INT64_MIN));
    CHECK(test, money_venue_event_night(money_venue_bench_entry(1)) > 0);
    CHECK(test, money_venue_event_night(money_venue_bench_entry(2)) != INT32_MIN);
    CHECK_EQ_I64(test, money_venue_event_night(NULL), INT32_MIN);
}

static void t_a_span_at_the_limits_lists_events_in_start_order(ctest_t *test) {
    money_venue_span span = {.from_utc = INT64_MIN, .to_utc = INT64_MAX};
    CHECK(test, money_venue_bench_open());
    CHECK(test, money_venue_bench_event(1, INT64_MAX - 5, INT64_MAX));
    CHECK(test, money_venue_bench_event(2, INT64_MIN, INT64_MIN + 5));
    CHECK(test, money_venue_bench_event(3, 0, 10));
    CHECK_EQ_U64(test, money_venue_events_between(money_venue_bench_state(), &span, listed, MONEY_VENUE_EVENTS_CAP), 3);
    CHECK_EQ_U64(test, money_venue_bench_number_of(listed[0]), 2);
    CHECK_EQ_U64(test, money_venue_bench_number_of(listed[1]), 3);
    CHECK_EQ_U64(test, money_venue_bench_number_of(listed[2]), 1);
}

static void t_a_series_set_at_an_unknown_time_applies_from_the_beginning(ctest_t *test) {
    staff_defaults fact = {.line_count = 1};
    unsigned char bytes[sizeof fact + sizeof(money_venue_line)];
    money_venue_line line = {BENCH_HOST, 1, 0, 0};
    CHECK(test, money_venue_bench_open());
    CHECK(test, money_venue_bench_positions());
    money_venue_bench_series_id(fact.series, 9);
    memcpy(bytes, &fact, sizeof fact);
    memcpy(bytes + sizeof fact, &line, sizeof line);
    CHECK_EQ_I64(test, money_venue_bench_fold_at(MONEY_FOREIGN_STAFF_SHIFTS_DEFAULTS_SET, bytes, sizeof bytes, INT64_MIN),
                 EVTEST_OK);
    CHECK_EQ_I64(test, money_venue_defaults_of(money_venue_bench_state(), fact.series)->since_utc, INT64_MIN);
    CHECK(test, money_venue_bench_event(5, 0, BENCH_HOUR));
    CHECK(test, money_venue_bench_link(5, 9));
    CHECK_EQ_U64(test, money_venue_bench_view(5, shown, MONEY_VENUE_PER_EVENT), 1);
}

static void t_refold_gives_the_same_state(ctest_t *test) {
    CHECK(test, money_venue_bench_scene());
    CHECK(test, money_venue_bench_row(1, (money_venue_bench_place){BENCH_DOOR, 1}, STAFF_ROW_ADDED, 4));
    CHECK(test, money_venue_bench_frozen(2, 0, 50000, 60000));
    CHECK_EQ_I64(test, money_venue_bench_added(1, "Ana Example", "ana@example.com"), EVTEST_OK);
    image = *money_venue_bench_state();
    CHECK_EQ_I64(test, evtest_kit_refold(money_venue_bench_kit()), EVTEST_OK);
    second = *money_venue_bench_state();
    CHECK_EQ_MEM(test, &second, sizeof image, &image, sizeof image);
}

CTEST_SUITE("money_venue_stored",
    {"a_stored_event_count_past_the_array_refuses_a_new_event", t_a_stored_event_count_past_the_array_refuses_a_new_event},
    {"the_roster_counts_saturate_at_the_top_and_floor_at_zero",
     t_the_roster_counts_saturate_at_the_top_and_floor_at_zero},
    {"the_rejected_counts_saturate_at_the_top", t_the_rejected_counts_saturate_at_the_top},
    {"a_stored_row_count_past_the_array_is_read_as_sixteen", t_a_stored_row_count_past_the_array_is_read_as_sixteen},
    {"a_stored_head_count_past_the_lines_is_read_as_the_lines_held",
     t_a_stored_head_count_past_the_lines_is_read_as_the_lines_held},
    {"a_view_of_an_event_at_the_edge_of_time_does_not_overflow",
     t_a_view_of_an_event_at_the_edge_of_time_does_not_overflow},
    {"the_night_of_a_stored_start_at_the_limits_is_clamped", t_the_night_of_a_stored_start_at_the_limits_is_clamped},
    {"a_span_at_the_limits_lists_events_in_start_order", t_a_span_at_the_limits_lists_events_in_start_order},
    {"a_series_set_at_an_unknown_time_applies_from_the_beginning",
     t_a_series_set_at_an_unknown_time_applies_from_the_beginning},
    {"refold_gives_the_same_state", t_refold_gives_the_same_state})
