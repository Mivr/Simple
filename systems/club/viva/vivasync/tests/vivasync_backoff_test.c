#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/viva/vivasync/tests/vsfx.h"

enum { NOON = VSFX_WINTER_NOON, DAY = VSFX_DAY };

static int64_t fail_once(uint8_t outcome, int64_t now) {
    viva_started_t started;
    if (!vsfx_begin(now, &started)) return -1;
    vsfx_finish(outcome, now);
    return vsfx_sync()->retry_at_utc - now;
}

static int64_t limited_once(int64_t now, uint16_t retry_after_s) {
    viva_started_t started;
    if (!vsfx_begin(now, &started)) return -1;
    vsfx_finish_limited(now, retry_after_s);
    return vsfx_sync()->retry_at_utc - now;
}

static void t_a_failure_records_its_time_outcome_and_the_episode_start(ctest_t *test) {
    vsfx_reset();
    CHECK_EQ_I64(test, fail_once(CLUB_NET_UNREACHABLE, NOON), 60);
    CHECK_EQ_I64(test, vsfx_sync()->last_failure_utc, NOON);
    CHECK_EQ_U64(test, vsfx_sync()->last_outcome, CLUB_NET_UNREACHABLE);
    CHECK_EQ_I64(test, vsfx_sync()->failing_since_utc, NOON);
    CHECK_EQ_U64(test, vsfx_sync()->fail_streak, 1);
    CHECK_EQ_I64(test, fail_once(CLUB_NET_BAD_ANSWER, NOON + 60), 120);
    CHECK_EQ_I64(test, vsfx_sync()->last_failure_utc, NOON + 60);
    CHECK_EQ_U64(test, vsfx_sync()->last_outcome, CLUB_NET_BAD_ANSWER);
    CHECK_EQ_I64(test, vsfx_sync()->failing_since_utc, NOON);
}

static void t_failures_back_off_sixty_seconds_doubling_to_fifteen_minutes(ctest_t *test) {
    static const int64_t waits[] = {60, 120, 240, 480, 900, 900, 900, 900, 900, 900};
    int64_t now = NOON;
    size_t index;
    vsfx_reset();
    for (index = 0; index < sizeof waits / sizeof waits[0]; index++) {
        int64_t wait = fail_once(CLUB_NET_TIMEOUT, now);
        CHECK_EQ_I64(test, wait, waits[index]);
        now += wait;
    }
    CHECK_EQ_U64(test, vsfx_sync()->fail_streak, VIVA_STREAK_MAX);
    CHECK_EQ_U64(test, vsfx_sync()->limited_streak, 0);
}

static void t_forbidden_counts_as_an_ordinary_failure(ctest_t *test) {
    viva_started_t started;
    viva_ended_t ended;
    vsfx_reset();
    CHECK(test, vsfx_begin(NOON, &started));
    ended = vsfx_ended(CLUB_NET_UNAUTHORIZED, NOON);
    ended.http_status = 403;
    vsfx_fold_ended(&ended);
    CHECK_EQ_U64(test, vsfx_sync()->fail_streak, 1);
    CHECK_EQ_I64(test, vsfx_sync()->retry_at_utc, NOON + VIVA_RETRY_BASE_S);
    CHECK_EQ_U64(test, vsfx_sync()->last_outcome, CLUB_NET_UNAUTHORIZED);
}

static void t_limited_without_retry_after_waits_ten_seconds_doubling(ctest_t *test) {
    static const int64_t waits[] = {10, 20, 40, 80, 160, 320, 640, 900, 900};
    int64_t now = NOON;
    size_t index;
    vsfx_reset();
    for (index = 0; index < sizeof waits / sizeof waits[0]; index++) {
        int64_t wait = limited_once(now, 0);
        CHECK_EQ_I64(test, wait, waits[index]);
        now += wait;
    }
    CHECK_EQ_U64(test, vsfx_sync()->limited_streak, VIVA_STREAK_MAX);
    CHECK_EQ_U64(test, vsfx_sync()->fail_streak, 0);
    CHECK_EQ_U64(test, vsfx_sync()->last_outcome, CLUB_NET_LIMITED);
    CHECK_EQ_I64(test, vsfx_sync()->failing_since_utc, NOON);
}

static void t_limited_with_retry_after_waits_that_long_at_most_an_hour(ctest_t *test) {
    vsfx_reset();
    CHECK_EQ_I64(test, limited_once(NOON, 30), 30);
    CHECK_EQ_I64(test, limited_once(NOON + 30, 7200), VIVA_RETRY_AFTER_MAX_S);
    CHECK_EQ_U64(test, vsfx_sync()->limited_streak, 2);
}

static void t_a_rate_limit_survives_a_sync_request(ctest_t *test) {
    viva_started_t started;
    vsfx_reset();
    CHECK_EQ_I64(test, limited_once(NOON, 600), 600);
    vsfx_fold_requested();
    CHECK(test, !vsfx_pick(NOON + 599, &started));
    CHECK(test, vsfx_pick(NOON + 600, &started));
}

static void t_a_sync_request_lifts_an_ordinary_back_off(ctest_t *test) {
    viva_started_t started;
    vsfx_reset();
    CHECK_EQ_I64(test, fail_once(CLUB_NET_TIMEOUT, NOON), 60);
    CHECK(test, !vsfx_pick(NOON + 30, &started));
    vsfx_fold_requested();
    CHECK(test, vsfx_pick(NOON + 30, &started));
}

static void t_a_failed_window_is_asked_again(ctest_t *test) {
    viva_started_t first, again;
    vsfx_reset();
    vsfx_set_mark(NOON - 10 * DAY);
    vsfx_sync()->wallets_done_utc = NOON;
    vsfx_sync()->beneficiaries_done_utc = NOON;
    vsfx_sync()->account_done_utc = NOON;
    CHECK(test, vsfx_begin(NOON, &first));
    vsfx_finish_rows(NOON, 150);
    CHECK(test, vsfx_begin(NOON + 2, &first));
    CHECK_EQ_U64(test, first.arg.flags, 0);
    vsfx_finish(CLUB_NET_UNREACHABLE, NOON + 2);
    CHECK(test, vsfx_begin(NOON + 62, &again));
    CHECK_EQ_I64(test, again.arg.from_utc, first.arg.from_utc);
    CHECK_EQ_I64(test, again.arg.to_utc, first.arg.to_utc);
    CHECK_EQ_I64(test, again.arg.pass_to_utc, first.arg.pass_to_utc);
    CHECK_EQ_U64(test, again.call, first.call + 1u);
}

static void t_a_given_up_call_is_a_failure(ctest_t *test) {
    viva_started_t started;
    viva_ended_t ended;
    vsfx_reset();
    CHECK(test, vsfx_begin(NOON, &started));
    ended = vsfx_ended(CLUB_NET_TIMEOUT, NOON + VIVA_GIVE_UP_S);
    ended.note = VIVA_NOTE_GIVEN_UP;
    vsfx_fold_ended(&ended);
    CHECK_EQ_U64(test, vsfx_sync()->op, VIVA_OP_NONE);
    CHECK_EQ_U64(test, vsfx_sync()->fail_streak, 1);
    CHECK_EQ_I64(test, vsfx_sync()->failing_since_utc, NOON + VIVA_GIVE_UP_S);
}

static void t_a_refused_token_is_a_failure(ctest_t *test) {
    viva_ended_t ended;
    viva_arg_t arg;
    vsfx_reset();
    memset(&arg, 0, sizeof arg);
    arg.now_utc = NOON;
    arg.page = 1;
    vsfx_fold_started(1, VIVA_OP_ACCOUNT_TXNS, &arg);
    ended = vsfx_ended(CLUB_NET_UNAUTHORIZED, NOON);
    ended.http_status = 401;
    ended.done.answer = VIVA_ANSWER_TOKEN_REFUSED;
    vsfx_fold_ended(&ended);
    CHECK_EQ_U64(test, vsfx_sync()->fail_streak, 1);
    CHECK_EQ_U64(test, vsfx_sync()->account_active, 1);
    CHECK_EQ_U64(test, vsfx_sync()->account_page, 1);
}

CTEST_SUITE("vivasync_backoff",
            {"a_failure_records_its_time_outcome_and_the_episode_start",
             t_a_failure_records_its_time_outcome_and_the_episode_start},
            {"failures_back_off_sixty_seconds_doubling_to_fifteen_minutes",
             t_failures_back_off_sixty_seconds_doubling_to_fifteen_minutes},
            {"forbidden_counts_as_an_ordinary_failure", t_forbidden_counts_as_an_ordinary_failure},
            {"limited_without_retry_after_waits_ten_seconds_doubling",
             t_limited_without_retry_after_waits_ten_seconds_doubling},
            {"limited_with_retry_after_waits_that_long_at_most_an_hour",
             t_limited_with_retry_after_waits_that_long_at_most_an_hour},
            {"a_rate_limit_survives_a_sync_request", t_a_rate_limit_survives_a_sync_request},
            {"a_sync_request_lifts_an_ordinary_back_off", t_a_sync_request_lifts_an_ordinary_back_off},
            {"a_failed_window_is_asked_again", t_a_failed_window_is_asked_again},
            {"a_given_up_call_is_a_failure", t_a_given_up_call_is_a_failure},
            {"a_refused_token_is_a_failure", t_a_refused_token_is_a_failure})
