#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/club/viva/vivasync/tests/vsfx.h"

enum {
    NOON = VSFX_WINTER_NOON,
    SUMMER_NOON = VSFX_SUMMER_NOON,
    HOUR = VSFX_HOUR,
    DAY = VSFX_DAY,
    MINUTE = 60,
    PUBLISHED = 1,
    COMPLETED = 2,
    DRAFT = 0
};

static int32_t night_in_subject(const uint8_t subject[CLUB_ID_BYTES]) {
    uint32_t bits = (uint32_t)subject[4] | (uint32_t)subject[5] << 8 | (uint32_t)subject[6] << 16 |
                    (uint32_t)subject[7] << 24;
    return (int32_t)bits;
}

static bool subject_tail_zero(const uint8_t subject[CLUB_ID_BYTES]) {
    size_t position;
    for (position = 8; position < CLUB_ID_BYTES; position++) {
        if (subject[position] != 0) return false;
    }
    return true;
}

static void t_status_reports_the_slice(ctest_t *test) {
    club_sync_status_t status;
    vsfx_reset();
    vsfx_sync()->last_ok_utc = NOON;
    vsfx_sync()->last_failure_utc = NOON - 5;
    vsfx_sync()->last_outcome = CLUB_NET_LIMITED;
    vsfx_sync()->op = VIVA_OP_SALES;
    vsfx_sync()->skipped = 70000;
    memset(&status, 0xAB, sizeof status);
    CHECK(test, viva_status(vsfx_sync(), &status));
    CHECK_EQ_I64(test, status.last_ok_utc, NOON);
    CHECK_EQ_I64(test, status.last_failure_utc, NOON - 5);
    CHECK_EQ_U64(test, status.last_outcome, CLUB_NET_LIMITED);
    CHECK_EQ_U64(test, status.in_flight, 1);
    CHECK_EQ_U64(test, status.skipped_records, 65535);
    CHECK_EQ_U64(test, status.waiting_changes, 0);
    CHECK_EQ_U64(test, status.failed_changes, 0);
    CHECK_EQ_U64(test, status.reserved[0] | status.reserved[1] | status.reserved[2] | status.reserved[3], 0);
    vsfx_sync()->op = VIVA_OP_NONE;
    vsfx_sync()->skipped = 12;
    CHECK(test, viva_status(vsfx_sync(), &status));
    CHECK_EQ_U64(test, status.in_flight, 0);
    CHECK_EQ_U64(test, status.skipped_records, 12);
    CHECK(test, !viva_status(NULL, &status));
    CHECK(test, !viva_status(vsfx_sync(), NULL));
}

static void t_a_recent_sale_means_running(ctest_t *test) {
    vsfx_reset();
    CHECK(test, !viva_running(vsfx_sync(), vsfx_cardpay(), vsfx_cal(), NOON));
    vsfx_set_newest_sale(NOON);
    CHECK(test, viva_running(vsfx_sync(), vsfx_cardpay(), vsfx_cal(), NOON + VIVA_ACTIVE_S - 1));
    CHECK(test, !viva_running(vsfx_sync(), vsfx_cardpay(), vsfx_cal(), NOON + VIVA_ACTIVE_S));
    CHECK(test, viva_running(vsfx_sync(), vsfx_cardpay(), NULL, NOON + 1));
    CHECK(test, !viva_running(vsfx_sync(), NULL, vsfx_cal(), NOON + 1));
    CHECK(test, !viva_running(NULL, vsfx_cardpay(), vsfx_cal(), NOON + 1));
}

static void t_a_published_event_runs_from_an_hour_before_to_an_hour_after(ctest_t *test) {
    int64_t start = NOON + 10 * HOUR, end = NOON + 16 * HOUR;
    vsfx_reset();
    vsfx_set_event(start, end, PUBLISHED);
    CHECK(test, !viva_running(vsfx_sync(), vsfx_cardpay(), vsfx_cal(), start - VIVA_EVENT_LEAD_S - 1));
    CHECK(test, viva_running(vsfx_sync(), vsfx_cardpay(), vsfx_cal(), start - VIVA_EVENT_LEAD_S));
    CHECK(test, viva_running(vsfx_sync(), vsfx_cardpay(), vsfx_cal(), start + HOUR));
    CHECK(test, viva_running(vsfx_sync(), NULL, vsfx_cal(), end + VIVA_EVENT_TAIL_S - 1));
    CHECK(test, !viva_running(vsfx_sync(), vsfx_cardpay(), vsfx_cal(), end + VIVA_EVENT_TAIL_S));
}

static void t_only_published_or_completed_events_run(ctest_t *test) {
    int64_t start = NOON + 10 * HOUR;
    vsfx_reset();
    vsfx_set_event(start, start + 6 * HOUR, DRAFT);
    CHECK(test, !viva_running(vsfx_sync(), vsfx_cardpay(), vsfx_cal(), start + HOUR));
    vsfx_set_event(start, start + 6 * HOUR, COMPLETED);
    CHECK(test, viva_running(vsfx_sync(), vsfx_cardpay(), vsfx_cal(), start + HOUR));
}

static void t_the_pass_mark_is_the_end_of_the_last_night_settled_six_hours(ctest_t *test) {
    CHECK_EQ_I64(test, viva_pass_mark(NOON + DAY, NOON + 6 * HOUR), NOON);
    CHECK_EQ_I64(test, viva_pass_mark(NOON + DAY, NOON + 6 * HOUR - 1), NOON - DAY);
    CHECK_EQ_I64(test, viva_pass_mark(NOON - 2 * DAY + 5, NOON + 6 * HOUR), NOON - 2 * DAY);
    CHECK_EQ_I64(test, viva_pass_mark(NOON - 2 * DAY, NOON + 6 * HOUR), NOON - 2 * DAY);
    CHECK_EQ_I64(test, viva_pass_mark(NOON - 2 * DAY - 1, NOON + 6 * HOUR), NOON - 3 * DAY);
}

static void t_the_pass_mark_of_bad_values_is_zero(ctest_t *test) {
    CHECK_EQ_I64(test, viva_pass_mark(0, NOON), 0);
    CHECK_EQ_I64(test, viva_pass_mark(NOON, 0), 0);
    CHECK_EQ_I64(test, viva_pass_mark(-NOON, NOON), 0);
    CHECK_EQ_I64(test, viva_pass_mark(NOON, -1), 0);
    CHECK_EQ_I64(test, viva_pass_mark(NOON, VIVA_SETTLE_S), 0);
}

static void t_the_pass_mark_follows_summer_time(ctest_t *test) {
    CHECK_EQ_I64(test, viva_pass_mark(SUMMER_NOON + DAY, SUMMER_NOON + 6 * HOUR), SUMMER_NOON);
    CHECK_EQ_I64(test, viva_pass_mark(SUMMER_NOON + DAY, SUMMER_NOON + 6 * HOUR - 1), SUMMER_NOON - DAY);
}

static void t_failing_is_due_a_day_after_the_episode_began(ctest_t *test) {
    vsfx_reset();
    CHECK(test, !viva_failing_due(vsfx_sync(), NOON + 2 * DAY));
    vsfx_sync()->failing_since_utc = NOON;
    CHECK(test, !viva_failing_due(vsfx_sync(), NOON + VIVA_FAILING_S - 1));
    CHECK(test, viva_failing_due(vsfx_sync(), NOON + VIVA_FAILING_S));
    CHECK(test, !viva_failing_due(NULL, NOON + VIVA_FAILING_S));
    vsfx_sync()->failing_since_utc = -5;
    CHECK(test, !viva_failing_due(vsfx_sync(), NOON));
}

static void t_the_subject_holds_the_adapter_and_the_night_the_streak_began(ctest_t *test) {
    uint8_t subject[CLUB_ID_BYTES];
    memset(subject, 0xEE, sizeof subject);
    viva_failing_subject(NOON + 5 * HOUR, subject);
    CHECK_EQ_U64(test, subject[0], CLUB_ADAPTER_VIVA);
    CHECK_EQ_U64(test, subject[1] | subject[2] | subject[3], 0);
    CHECK_EQ_I64(test, night_in_subject(subject), eutime_night(NOON, CLUB_UTC_OFFSET_S));
    CHECK(test, subject_tail_zero(subject));
    viva_failing_subject(NOON, NULL);
}

static void t_a_streak_at_eleven_fifty_nine_belongs_to_the_previous_night(ctest_t *test) {
    uint8_t before[CLUB_ID_BYTES], at_noon[CLUB_ID_BYTES];
    int32_t night = eutime_night(NOON, CLUB_UTC_OFFSET_S);
    viva_failing_subject(NOON - MINUTE, before);
    viva_failing_subject(NOON, at_noon);
    CHECK_EQ_I64(test, night_in_subject(before), night - 1);
    CHECK_EQ_I64(test, night_in_subject(at_noon), night);
}

static void t_the_night_boundary_is_local_noon_in_summer(ctest_t *test) {
    uint8_t before[CLUB_ID_BYTES], at_noon[CLUB_ID_BYTES];
    int32_t night = eutime_night(SUMMER_NOON, CLUB_UTC_OFFSET_S);
    CHECK_EQ_I64(test, eutime_night_start_utc(night, CLUB_UTC_OFFSET_S), SUMMER_NOON);
    viva_failing_subject(SUMMER_NOON - MINUTE, before);
    viva_failing_subject(SUMMER_NOON, at_noon);
    CHECK_EQ_I64(test, night_in_subject(before), night - 1);
    CHECK_EQ_I64(test, night_in_subject(at_noon), night);
}

CTEST_SUITE("vivasync_select",
            {"status_reports_the_slice", t_status_reports_the_slice},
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
