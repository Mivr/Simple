#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/shifts/src/shifts_glue.h"
#include "systems/venue/staff/shifts/tests/shifts_bench.h"

enum { NIGHT_HOURS = 5, LATER_S = 600 };

static bool world(void) {
    shifts_line lines[1] = {{BENCH_BARMAN, 1, -60, 60}};
    return shifts_bench_open() && bench_positions() && bench_series(3) &&
           bench_defaults(3, lines, 1, BENCH_NOW - 100 * BENCH_DAY);
}

static bool night(unsigned event, int64_t start, bool with_series) {
    if (!bench_event(event, start, start + NIGHT_HOURS * BENCH_HOUR)) return false;
    return !with_series || bench_link(event, 3);
}

static bool only_wake(uint32_t after_s, uint32_t from_s) {
    evtest_wake_record wake = {0};
    evtest *bench = &shifts_bench_kit()->bench;
    if (evtest_wake_count(bench) != 1 || !evtest_wake(bench, 0, &wake)) return false;
    return wake.after_s == after_s && wake.from_s == from_s;
}

static uint32_t wakes(void) {
    return evtest_wake_count(&shifts_bench_kit()->bench);
}

static void t_the_next_start_wake_is_at_most_3600(ctest_t *test) {
    CHECK(test, world());
    CHECK(test, night(10, BENCH_NOW + 2 * BENCH_HOUR, true));
    CHECK(test, bench_commit_calendar());
    CHECK_EQ_I64(test, shifts_bench_tick(BENCH_NOW), EVTEST_OK);
    CHECK(test, only_wake(CLOCKWAKE_DATA_MAX_S, 0));
    CHECK(test, night(11, BENCH_NOW + LATER_S, true));
    CHECK(test, bench_commit_calendar());
    CHECK_EQ_I64(test, shifts_bench_tick(BENCH_NOW + 1), EVTEST_OK);
    CHECK(test, only_wake(LATER_S - 1, 0));
    CHECK_EQ_I64(test, shifts_bench_tick(BENCH_NOW + LATER_S), EVTEST_OK);
    CHECK_EQ_U64(test, shifts_bench_count(), 1);
    CHECK(test, bench_is_frozen(0, 11, 3, BENCH_NOW + LATER_S));
}

static void t_unknown_time_wakes_in_60(ctest_t *test) {
    CHECK(test, world());
    CHECK(test, night(10, BENCH_NOW - BENCH_HOUR, true));
    CHECK(test, bench_commit_calendar());
    CHECK_EQ_I64(test, bench_tick_us(INT64_MIN), EVTEST_OK);
    CHECK_EQ_U64(test, shifts_bench_count(), 0);
    CHECK(test, only_wake(CLOCKWAKE_UNKNOWN_S, 0));
    CHECK_EQ_U64(test, bench_roster()->wake_s, CLOCKWAKE_UNKNOWN_S);
}

static void t_an_unfrozen_started_event_posts_1(ctest_t *test) {
    CHECK(test, world());
    for (unsigned index = 0; index < 3; index++) {
        CHECK(test, night(20 + index, BENCH_NOW - (int64_t)(3 - index) * BENCH_DAY, true));
    }
    CHECK(test, bench_commit_calendar());
    CHECK_EQ_I64(test, shifts_bench_tick(BENCH_NOW), EVTEST_OK);
    CHECK_EQ_U64(test, shifts_bench_count(), SHIFTS_FREEZE_PER_TICK);
    CHECK(test, only_wake(1, 0));
    CHECK_EQ_I64(test, shifts_bench_tick(BENCH_NOW + 1), EVTEST_OK);
    CHECK_EQ_U64(test, shifts_bench_count(), 1);
    CHECK(test, only_wake(CLOCKWAKE_DATA_MAX_S, 0));
}

static void t_a_hand_added_row_is_posted_by_the_answer_of_its_step(ctest_t *test) {
    CHECK(test, world());
    CHECK(test, night(10, BENCH_NOW - BENCH_HOUR, false));
    CHECK(test, bench_commit_calendar());
    CHECK_EQ_I64(test, shifts_bench_tick(BENCH_NOW), EVTEST_OK);
    CHECK_EQ_U64(test, shifts_bench_count(), 0);
    CHECK(test, only_wake(CLOCKWAKE_DATA_MAX_S, 0));
    CHECK(test, bench_row(10, (shifts_place){BENCH_BARMAN, 1}, STAFF_ROW_ADDED, BENCH_ALEX));
    CHECK_EQ_I64(test, bench_put_position(BENCH_BARMAN, "Barman", 0, true), EVTEST_OK);
    CHECK(test, only_wake(1, 0));
    CHECK_EQ_U64(test, bench_roster()->wake_s, 1);
    CHECK_EQ_I64(test, shifts_bench_tick(BENCH_NOW + 1), EVTEST_OK);
    CHECK_EQ_U64(test, shifts_bench_count(), 1);
    CHECK(test, bench_is_frozen(0, 10, 0, BENCH_NOW - BENCH_HOUR));
}

static void t_new_defaults_never_reach_a_started_event(ctest_t *test) {
    shifts_line lines[1] = {{BENCH_HOST, 1, 0, 0}};
    CHECK(test, shifts_bench_open() && bench_positions() && bench_series(3));
    CHECK(test, night(10, BENCH_NOW - BENCH_HOUR, true));
    CHECK(test, bench_commit_calendar());
    CHECK_EQ_I64(test, shifts_bench_tick(BENCH_NOW), EVTEST_OK);
    CHECK(test, only_wake(CLOCKWAKE_DATA_MAX_S, 0));
    CHECK_EQ_I64(test, bench_put_defaults(3, lines, 1, true), EVTEST_OK);
    CHECK_EQ_U64(test, wakes(), 0);
    CHECK_EQ_I64(test, shifts_bench_tick(BENCH_NOW + 1), EVTEST_OK);
    CHECK_EQ_U64(test, shifts_bench_count(), 0);
}

static void t_a_request_that_changes_nothing_posts_only_when_no_ask_is_pending(ctest_t *test) {
    CHECK(test, world());
    CHECK(test, bench_commit_calendar());
    CHECK_EQ_I64(test, bench_put_position(BENCH_BARMAN, "Barman", 0, true), EVTEST_OK);
    CHECK(test, only_wake(CLOCKWAKE_DATA_MAX_S, 0));
    CHECK_EQ_I64(test, bench_put_position(BENCH_BARMAN, "Barman", 0, true), EVTEST_OK);
    CHECK_EQ_U64(test, wakes(), 0);
}

static void t_a_calendar_event_set_posts_1(ctest_t *test) {
    CHECK(test, world());
    CHECK(test, bench_commit_calendar());
    CHECK_EQ_I64(test, shifts_bench_tick(BENCH_NOW), EVTEST_OK);
    CHECK(test, only_wake(CLOCKWAKE_DATA_MAX_S, 0));
    CHECK_EQ_I64(test, shifts_bench_calendar_moved(10, BENCH_NOW - BENCH_HOUR), EVTEST_OK);
    CHECK(test, only_wake(1, 0));
    CHECK_EQ_U64(test, bench_roster()->wake_s, 1);
    CHECK(test, night(10, BENCH_NOW - BENCH_HOUR, true));
    CHECK(test, bench_commit_calendar());
    CHECK_EQ_I64(test, shifts_bench_tick(BENCH_NOW + 1), EVTEST_OK);
    CHECK_EQ_U64(test, shifts_bench_count(), 1);
    CHECK(test, bench_is_frozen(0, 10, 3, BENCH_NOW - BENCH_HOUR));
}

static void t_a_calendar_change_behind_a_wake_of_1_posts_nothing(ctest_t *test) {
    CHECK(test, world());
    CHECK(test, bench_commit_calendar());
    CHECK_EQ_I64(test, shifts_bench_calendar_moved(10, BENCH_NOW - BENCH_HOUR), EVTEST_OK);
    CHECK(test, only_wake(1, 0));
    CHECK_EQ_I64(test, shifts_bench_calendar_linked(10, 3), EVTEST_OK);
    CHECK_EQ_U64(test, wakes(), 0);
    CHECK_EQ_U64(test, shifts_bench_count(), 0);
}

static void t_a_calendar_series_link_posts_1(ctest_t *test) {
    CHECK(test, world());
    CHECK(test, night(10, BENCH_NOW - BENCH_HOUR, false));
    CHECK(test, bench_commit_calendar());
    CHECK_EQ_I64(test, shifts_bench_tick(BENCH_NOW), EVTEST_OK);
    CHECK_EQ_U64(test, shifts_bench_count(), 0);
    CHECK(test, only_wake(CLOCKWAKE_DATA_MAX_S, 0));
    CHECK_EQ_I64(test, shifts_bench_calendar_linked(10, 3), EVTEST_OK);
    CHECK(test, only_wake(1, 0));
}

static void t_started_posts_need(ctest_t *test) {
    CHECK(test, world());
    CHECK(test, night(10, BENCH_NOW - BENCH_HOUR, true));
    CHECK(test, bench_commit_calendar());
    CHECK_EQ_I64(test, shifts_bench_start_at(shifts_bench_seconds(BENCH_NOW)), EVTEST_OK);
    CHECK(test, only_wake(1, 0));
    CHECK_EQ_I64(test, shifts_bench_tick(BENCH_NOW + 1), EVTEST_OK);
    CHECK_EQ_U64(test, shifts_bench_count(), 1);
    CHECK_EQ_I64(test, shifts_bench_start_at(shifts_bench_seconds(BENCH_NOW + 2)), EVTEST_OK);
    CHECK(test, only_wake(CLOCKWAKE_DATA_MAX_S, 0));
}

static void t_the_probe_names_the_roster_and_its_wake(ctest_t *test) {
    CHECK(test, world());
    CHECK(test, strcmp(shifts_clock_probe.selector, "staff.roster") == 0);
    CHECK_EQ_U64(test, shifts_clock_probe.wake_offset, offsetof(shifts_roster, wake_s));
    CHECK(test, shifts_clock_probe.need == shifts_need_view);
    CHECK_EQ_U64(test, shifts_need(NULL, shifts_bench_calendar(), 0).seconds, 0);
    CHECK_EQ_U64(test, shifts_need(bench_roster(), NULL, 0).seconds, 0);
    CHECK_EQ_U64(test, shifts_need(bench_roster(), shifts_bench_calendar(), INT64_MIN).seconds, CLOCKWAKE_UNKNOWN_S);
}

CTEST_SUITE("shifts_wake",
            {"the_next_start_wake_is_at_most_3600", t_the_next_start_wake_is_at_most_3600},
            {"unknown_time_wakes_in_60", t_unknown_time_wakes_in_60},
            {"an_unfrozen_started_event_posts_1", t_an_unfrozen_started_event_posts_1},
            {"a_hand_added_row_is_posted_by_the_answer_of_its_step",
             t_a_hand_added_row_is_posted_by_the_answer_of_its_step},
            {"new_defaults_never_reach_a_started_event", t_new_defaults_never_reach_a_started_event},
            {"a_request_that_changes_nothing_posts_only_when_no_ask_is_pending",
             t_a_request_that_changes_nothing_posts_only_when_no_ask_is_pending},
            {"a_calendar_event_set_posts_1", t_a_calendar_event_set_posts_1},
            {"a_calendar_change_behind_a_wake_of_1_posts_nothing", t_a_calendar_change_behind_a_wake_of_1_posts_nothing},
            {"a_calendar_series_link_posts_1", t_a_calendar_series_link_posts_1},
            {"started_posts_need", t_started_posts_need},
            {"the_probe_names_the_roster_and_its_wake", t_the_probe_names_the_roster_and_its_wake})
