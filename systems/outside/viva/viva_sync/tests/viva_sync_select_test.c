#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/viva/viva_sync/tests/viva_sync_bench.h"

enum {
    NOON = BENCH_NOON,
    SUMMER_NOON = BENCH_SUMMER_NOON,
    HOUR = BENCH_HOUR,
    DAY = BENCH_DAY,
    MINUTE = BENCH_MINUTE,
    NIGHT_AT = VIVA_SYNC_SUBJECT_NIGHT_AT,
    USED = VIVA_SYNC_SUBJECT_USED_BYTES
};

static viva_sync_sync image;

static int32_t night_in_subject(const uint8_t subject[NOTIFY_SUBJECT_BYTES]) {
    uint32_t bits = (uint32_t)subject[NIGHT_AT] | (uint32_t)subject[NIGHT_AT + 1] << 8 |
                    (uint32_t)subject[NIGHT_AT + 2] << 16 | (uint32_t)subject[NIGHT_AT + 3] << 24;
    return (int32_t)bits;
}

static bool subject_tail_zero(const uint8_t subject[NOTIFY_SUBJECT_BYTES]) {
    for (uint32_t position = USED; position < NOTIFY_SUBJECT_BYTES; position++) {
        if (subject[position] != 0) return false;
    }
    return true;
}

static bool running(const outside_money_money *money, const outside_venue_venue *venue, int64_t now) {
    viva_sync_world world = {.money = money, .venue = venue, .now_utc = now};
    return viva_sync_running(&world, now);
}

static int32_t night_of_a_failure_at(int64_t now) {
    if (!viva_sync_bench_reset()) return INT32_MIN;
    viva_sync_bench_at(now);
    if (!bench_call(VIVA_OP_WALLETS) || !viva_sync_bench_finish(NULL, OUTCALL_OUTCOME_UNREACHABLE)) return INT32_MIN;
    return viva_sync_bench_sync()->failing_night;
}

static void t_a_recent_sale_means_running(ctest_t *test) {
    CHECK(test, viva_sync_bench_reset());
    CHECK(test, !running(viva_sync_bench_money(), viva_sync_bench_venue(), NOON));
    CHECK(test, viva_sync_bench_sale(1, NOON));
    CHECK(test, running(viva_sync_bench_money(), viva_sync_bench_venue(), NOON + VIVA_SYNC_ACTIVE_S - 1));
    CHECK(test, !running(viva_sync_bench_money(), viva_sync_bench_venue(), NOON + VIVA_SYNC_ACTIVE_S));
    CHECK(test, running(viva_sync_bench_money(), NULL, NOON + 1));
    CHECK(test, !running(NULL, viva_sync_bench_venue(), NOON + 1));
    CHECK(test, !viva_sync_running(NULL, NOON + 1));
    CHECK(test, !running(viva_sync_bench_money(), viva_sync_bench_venue(), 0));
}

static void t_a_published_event_runs_from_an_hour_before_to_an_hour_after(ctest_t *test) {
    int64_t start = NOON + 10 * HOUR;
    int64_t end = NOON + 16 * HOUR;
    CHECK(test, viva_sync_bench_reset() && bench_cal_event(1, start, end, BENCH_CAL_PUBLISHED));
    CHECK(test, !running(viva_sync_bench_money(), viva_sync_bench_venue(), start - VIVA_SYNC_EVENT_LEAD_S - 1));
    CHECK(test, running(viva_sync_bench_money(), viva_sync_bench_venue(), start - VIVA_SYNC_EVENT_LEAD_S));
    CHECK(test, running(viva_sync_bench_money(), viva_sync_bench_venue(), start + HOUR));
    CHECK(test, running(NULL, viva_sync_bench_venue(), end + VIVA_SYNC_EVENT_TAIL_S - 1));
    CHECK(test, !running(viva_sync_bench_money(), viva_sync_bench_venue(), end + VIVA_SYNC_EVENT_TAIL_S));
}

static void t_only_published_or_completed_events_run(ctest_t *test) {
    int64_t start = NOON + 10 * HOUR;
    CHECK(test, viva_sync_bench_reset());
    (void)bench_cal_event(1, start, start + 6 * HOUR, BENCH_CAL_DRAFT);
    CHECK(test, !running(viva_sync_bench_money(), viva_sync_bench_venue(), start + HOUR));
    CHECK(test, bench_cal_event(1, start, start + 6 * HOUR, BENCH_CAL_COMPLETED));
    CHECK(test, running(viva_sync_bench_money(), viva_sync_bench_venue(), start + HOUR));
}

static void t_the_pass_mark_is_the_end_of_the_last_night_settled_six_hours(ctest_t *test) {
    CHECK_EQ_I64(test, viva_sync_pass_mark(NOON + DAY, NOON + 6 * HOUR), NOON);
    CHECK_EQ_I64(test, viva_sync_pass_mark(NOON + DAY, NOON + 6 * HOUR - 1), NOON - DAY);
    CHECK_EQ_I64(test, viva_sync_pass_mark(NOON - 2 * DAY + 5, NOON + 6 * HOUR), NOON - 2 * DAY);
    CHECK_EQ_I64(test, viva_sync_pass_mark(NOON - 2 * DAY, NOON + 6 * HOUR), NOON - 2 * DAY);
    CHECK_EQ_I64(test, viva_sync_pass_mark(NOON - 2 * DAY - 1, NOON + 6 * HOUR), NOON - 3 * DAY);
}

static void t_the_pass_mark_of_bad_values_is_zero(ctest_t *test) {
    CHECK_EQ_I64(test, viva_sync_pass_mark(0, NOON), 0);
    CHECK_EQ_I64(test, viva_sync_pass_mark(NOON, 0), 0);
    CHECK_EQ_I64(test, viva_sync_pass_mark(-NOON, NOON), 0);
    CHECK_EQ_I64(test, viva_sync_pass_mark(NOON, -1), 0);
    CHECK_EQ_I64(test, viva_sync_pass_mark(NOON, VIVA_SYNC_SETTLE_S), 0);
    CHECK_EQ_I64(test, viva_sync_pass_mark(INT64_MAX, INT64_MAX), viva_sync_pass_mark(INT64_MAX - 1, INT64_MAX));
    CHECK(test, viva_sync_pass_mark(INT64_MIN, INT64_MIN) == 0);
}

static void t_the_pass_mark_follows_summer_time(ctest_t *test) {
    CHECK_EQ_I64(test, viva_sync_pass_mark(SUMMER_NOON + DAY, SUMMER_NOON + 6 * HOUR), SUMMER_NOON);
    CHECK_EQ_I64(test, viva_sync_pass_mark(SUMMER_NOON + DAY, SUMMER_NOON + 6 * HOUR - 1), SUMMER_NOON - DAY);
}

static void t_failing_is_due_a_day_after_the_episode_began(ctest_t *test) {
    CHECK(test, viva_sync_bench_reset());
    image = *viva_sync_bench_sync();
    CHECK(test, !viva_sync_failing_due(&image));
    image.failing = 1;
    image.night_known = 1;
    image.failing_age_s = VIVA_SYNC_FAILING_S - 1u;
    CHECK(test, !viva_sync_failing_due(&image));
    image.failing_age_s = VIVA_SYNC_FAILING_S;
    CHECK(test, viva_sync_failing_due(&image));
    CHECK(test, !viva_sync_failing_due(NULL));
    image.night_known = 0;
    CHECK(test, !viva_sync_failing_due(&image));
}

static void t_the_subject_holds_the_adapter_and_the_night_the_streak_began(ctest_t *test) {
    uint8_t subject[NOTIFY_SUBJECT_BYTES];
    int32_t night = eutime_night(NOON + 5 * HOUR, VIVA_SYNC_UTC_OFFSET_S);
    memset(subject, 0xEE, sizeof subject);
    viva_sync_failing_subject(night, subject);
    CHECK_EQ_U64(test, subject[0], VIVA_SYNC_ADAPTER);
    CHECK_EQ_U64(test, subject[1] | subject[2] | subject[3], 0);
    CHECK_EQ_I64(test, night_in_subject(subject), eutime_night(NOON, VIVA_SYNC_UTC_OFFSET_S));
    CHECK(test, subject_tail_zero(subject));
    viva_sync_failing_subject(night, NULL);
    CHECK_EQ_I64(test, night_of_a_failure_at(NOON + 5 * HOUR), night);
}

static void t_a_streak_at_eleven_fifty_nine_belongs_to_the_previous_night(ctest_t *test) {
    int32_t night = eutime_night(NOON, VIVA_SYNC_UTC_OFFSET_S);
    CHECK_EQ_I64(test, night_of_a_failure_at(NOON - MINUTE), night - 1);
    CHECK_EQ_I64(test, night_of_a_failure_at(NOON), night);
}

static void t_the_night_boundary_is_local_noon_in_summer(ctest_t *test) {
    int32_t night = eutime_night(SUMMER_NOON, VIVA_SYNC_UTC_OFFSET_S);
    CHECK_EQ_I64(test, eutime_night_start_utc(night, VIVA_SYNC_UTC_OFFSET_S), SUMMER_NOON);
    CHECK_EQ_I64(test, night_of_a_failure_at(SUMMER_NOON - MINUTE), night - 1);
    CHECK_EQ_I64(test, night_of_a_failure_at(SUMMER_NOON), night);
}

CTEST_SUITE("viva_sync_select",
            {"a_recent_sale_means_running", t_a_recent_sale_means_running},
            {"a_published_event_runs_from_an_hour_before_to_an_hour_after",
             t_a_published_event_runs_from_an_hour_before_to_an_hour_after},
            {"only_published_or_completed_events_run", t_only_published_or_completed_events_run},
            {"the_pass_mark_is_the_end_of_the_last_night_settled_six_hours",
             t_the_pass_mark_is_the_end_of_the_last_night_settled_six_hours},
            {"the_pass_mark_of_bad_values_is_zero", t_the_pass_mark_of_bad_values_is_zero},
            {"the_pass_mark_follows_summer_time", t_the_pass_mark_follows_summer_time},
            {"failing_is_due_a_day_after_the_episode_began", t_failing_is_due_a_day_after_the_episode_began},
            {"the_subject_holds_the_adapter_and_the_night_the_streak_began",
             t_the_subject_holds_the_adapter_and_the_night_the_streak_began},
            {"a_streak_at_eleven_fifty_nine_belongs_to_the_previous_night",
             t_a_streak_at_eleven_fifty_nine_belongs_to_the_previous_night},
            {"the_night_boundary_is_local_noon_in_summer", t_the_night_boundary_is_local_noon_in_summer})
