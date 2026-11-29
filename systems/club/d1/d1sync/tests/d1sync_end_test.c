#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/d1/d1sync/tests/d1fx.h"

enum { NOW = DFX_NOW, LATER = DFX_NOW + 4 };

static void fresh(void) {
    memset(&dfx_state, 0, sizeof dfx_state);
}

static void ended(uint8_t outcome, uint16_t http_status, uint16_t retry_after_s, const void *arg48) {
    club_net_done_t done;
    ev_t event;
    memset(&done, 0, sizeof done);
    done.call = dfx_state.run.call;
    done.op = dfx_state.run.op;
    done.adapter = CLUB_ADAPTER_D1;
    done.outcome = outcome;
    done.http_status = http_status;
    done.retry_after_s = retry_after_s;
    done.now_utc = LATER;
    if (arg48 != NULL) memcpy(done.arg, arg48, sizeof done.arg);
    event = dfx_ev_signal(D1_ENDED, &done, sizeof done);
    d1sync_fold(&dfx_state, &event);
}

static const d1sync_stream_t *stream(uint8_t which) {
    return &dfx_state.run.stream[which];
}

static void events_call(uint16_t page) {
    d1_arg_page_t arg = dfx_page_arg(page, D1_PAGE_GAPS_OK);
    dfx_start(D1_OP_EVENTS, &arg, NOW);
}

static void check_call(uint8_t rounds) {
    d1_arg_change_t arg = dfx_change_arg(5, rounds);
    dfx_start(D1_OP_CHECK, &arg, NOW);
}

static void push_call(uint8_t rounds) {
    d1_arg_change_t arg = dfx_change_arg(5, rounds);
    dfx_start(D1_OP_PUSH, &arg, NOW);
}

static void t_ok_resets_the_streak_and_marks_a_pull_configured(ctest_t *t) {
    d1_done_page_t done = dfx_page_done(D1_DONE_ROWS, 3, 1);
    fresh();
    dfx_state.run.streak = 4;
    events_call(0);
    ended(CLUB_NET_OK, 200, 0, &done);
    CHECK_EQ_U64(t, dfx_state.run.streak, 0);
    CHECK_EQ_U64(t, dfx_state.run.configured, 1);
    CHECK_EQ_I64(t, dfx_state.run.last_ok_utc, LATER);
    CHECK_EQ_U64(t, dfx_state.run.call, 0);
}

static void t_ok_of_a_check_does_not_mark_configured(ctest_t *t) {
    d1_done_change_t done = dfx_change_done(D1_DONE_APPLIED, 5);
    fresh();
    check_call(0);
    ended(CLUB_NET_OK, 200, 0, &done);
    CHECK_EQ_U64(t, dfx_state.run.configured, 0);
    CHECK_EQ_I64(t, dfx_state.run.last_ok_utc, 0);
}

static void t_a_refused_build_of_a_pull_means_not_configured(ctest_t *t) {
    fresh();
    events_call(0);
    ended(CLUB_NET_REFUSED, 0, 0, NULL);
    CHECK_EQ_U64(t, dfx_state.run.not_configured, 1);
    CHECK_EQ_U64(t, dfx_state.run.outcome, CLUB_NET_NOT_CONFIGURED);
    CHECK_EQ_I64(t, dfx_state.run.last_failure_utc, LATER);
    CHECK_EQ_U64(t, stream(D1_STREAM_EVENTS)->going, 0);
    CHECK_EQ_U64(t, dfx_state.run.streak, 0);
    CHECK_EQ_I64(t, dfx_state.run.backoff_utc, 0);
}

static void t_a_refused_build_of_a_check_drops_the_push_without_back_off(ctest_t *t) {
    fresh();
    check_call(1);
    ended(CLUB_NET_REFUSED, 0, 0, NULL);
    CHECK_EQ_U64(t, dfx_state.run.push.change, 0);
    CHECK_EQ_U64(t, dfx_state.run.push.rounds, 0);
    CHECK_EQ_U64(t, dfx_state.run.not_configured, 0);
    CHECK_EQ_I64(t, dfx_state.run.backoff_utc, 0);
}

static void t_not_configured_is_handled_as_a_refused_build(ctest_t *t) {
    fresh();
    events_call(0);
    ended(CLUB_NET_NOT_CONFIGURED, 0, 0, NULL);
    CHECK_EQ_U64(t, dfx_state.run.not_configured, 1);
    CHECK_EQ_U64(t, dfx_state.run.outcome, CLUB_NET_NOT_CONFIGURED);
    CHECK_EQ_U64(t, stream(D1_STREAM_EVENTS)->going, 0);
}

static void t_unauthorized_waits_fifteen_minutes_or_retry_after(ctest_t *t) {
    fresh();
    events_call(0);
    ended(CLUB_NET_UNAUTHORIZED, 401, 0, NULL);
    CHECK_EQ_I64(t, dfx_state.run.backoff_utc, LATER + D1_UNAUTHORIZED_WAIT_S);
    CHECK_EQ_U64(t, dfx_state.run.outcome, CLUB_NET_UNAUTHORIZED);
    events_call(0);
    ended(CLUB_NET_UNAUTHORIZED, 403, 2000, NULL);
    CHECK_EQ_I64(t, dfx_state.run.backoff_utc, LATER + 2000);
}

static void t_limited_waits_at_least_six_minutes(ctest_t *t) {
    fresh();
    events_call(0);
    ended(CLUB_NET_LIMITED, 429, 0, NULL);
    CHECK_EQ_I64(t, dfx_state.run.backoff_utc, LATER + D1_LIMITED_WAIT_S);
    dfx_state.run.streak = 3;
    events_call(0);
    ended(CLUB_NET_LIMITED, 429, 0, NULL);
    CHECK_EQ_I64(t, dfx_state.run.backoff_utc, LATER + 480);
    events_call(0);
    ended(CLUB_NET_LIMITED, 429, 9000, NULL);
    CHECK_EQ_I64(t, dfx_state.run.backoff_utc, LATER + D1_RETRY_AFTER_MAX_S);
}

static void t_other_outcomes_are_failures_that_abandon_the_pull(ctest_t *t) {
    static const uint8_t outcomes[] = {CLUB_NET_UNREACHABLE, CLUB_NET_TIMEOUT, CLUB_NET_BAD_ANSWER,
                                       CLUB_NET_TOO_LARGE, CLUB_NET_REFUSED};
    size_t index;
    for (index = 0; index < sizeof outcomes; index++) {
        fresh();
        dfx_state.run.stream[D1_STREAM_EVENTS].due_utc = NOW - 5;
        events_call(1);
        ended(outcomes[index], outcomes[index] == CLUB_NET_REFUSED ? 404 : 0, 0, NULL);
        CHECK_EQ_U64(t, dfx_state.run.streak, 1);
        CHECK_EQ_U64(t, dfx_state.run.outcome, outcomes[index]);
        CHECK_EQ_I64(t, dfx_state.run.last_failure_utc, LATER);
        CHECK_EQ_I64(t, dfx_state.run.backoff_utc, LATER + D1_RETRY_FIRST_S);
        CHECK_EQ_U64(t, stream(D1_STREAM_EVENTS)->going, 0);
        CHECK_EQ_I64(t, stream(D1_STREAM_EVENTS)->due_utc, NOW - 5);
        CHECK_EQ_U64(t, dfx_state.run.configured, 0);
    }
}

static void t_the_back_off_doubles_up_to_fifteen_minutes(ctest_t *t) {
    static const int64_t waits[] = {60, 120, 240, 480, 900, 900, 900};
    size_t index;
    fresh();
    for (index = 0; index < sizeof waits / sizeof waits[0]; index++) {
        events_call(0);
        ended(CLUB_NET_TIMEOUT, 0, 0, NULL);
        CHECK_EQ_I64(t, dfx_state.run.backoff_utc - LATER, waits[index]);
    }
    dfx_state.run.streak = 255;
    events_call(0);
    ended(CLUB_NET_TIMEOUT, 0, 0, NULL);
    CHECK_EQ_U64(t, dfx_state.run.streak, 255);
}

static void t_retry_after_lengthens_a_failure_wait_up_to_an_hour(ctest_t *t) {
    fresh();
    events_call(0);
    ended(CLUB_NET_UNREACHABLE, 503, 500, NULL);
    CHECK_EQ_I64(t, dfx_state.run.backoff_utc, LATER + 500);
    events_call(0);
    ended(CLUB_NET_UNREACHABLE, 503, 60000, NULL);
    CHECK_EQ_I64(t, dfx_state.run.backoff_utc, LATER + D1_RETRY_AFTER_MAX_S);
}

static void t_a_failed_write_goes_back_to_check_with_its_rounds(ctest_t *t) {
    fresh();
    push_call(2);
    ended(CLUB_NET_TIMEOUT, 0, 0, NULL);
    CHECK_EQ_U64(t, dfx_state.run.push.phase, D1_PHASE_CHECK);
    CHECK_EQ_U64(t, dfx_state.run.push.rounds, 2);
    CHECK_EQ_U64(t, dfx_state.run.push.change, 5);
    CHECK_EQ_I64(t, dfx_state.run.backoff_utc, LATER + D1_RETRY_FIRST_S);
}

static void t_a_late_answer_with_time_zero_uses_the_last_signal_time(ctest_t *t) {
    club_net_done_t done;
    ev_t event;
    fresh();
    events_call(0);
    memset(&done, 0, sizeof done);
    done.call = 1;
    done.op = D1_OP_EVENTS;
    done.outcome = CLUB_NET_TIMEOUT;
    event = dfx_ev_signal(D1_ENDED, &done, sizeof done);
    d1sync_fold(&dfx_state, &event);
    CHECK_EQ_I64(t, dfx_state.run.last_failure_utc, NOW);
    CHECK_EQ_I64(t, dfx_state.run.backoff_utc, NOW + D1_RETRY_FIRST_S);
}

CTEST_SUITE("d1sync_end",
            {"ok_resets_the_streak_and_marks_a_pull_configured", t_ok_resets_the_streak_and_marks_a_pull_configured},
            {"ok_of_a_check_does_not_mark_configured", t_ok_of_a_check_does_not_mark_configured},
            {"a_refused_build_of_a_pull_means_not_configured", t_a_refused_build_of_a_pull_means_not_configured},
            {"a_refused_build_of_a_check_drops_the_push_without_back_off",
             t_a_refused_build_of_a_check_drops_the_push_without_back_off},
            {"not_configured_is_handled_as_a_refused_build", t_not_configured_is_handled_as_a_refused_build},
            {"unauthorized_waits_fifteen_minutes_or_retry_after", t_unauthorized_waits_fifteen_minutes_or_retry_after},
            {"limited_waits_at_least_six_minutes", t_limited_waits_at_least_six_minutes},
            {"other_outcomes_are_failures_that_abandon_the_pull", t_other_outcomes_are_failures_that_abandon_the_pull},
            {"the_back_off_doubles_up_to_fifteen_minutes", t_the_back_off_doubles_up_to_fifteen_minutes},
            {"retry_after_lengthens_a_failure_wait_up_to_an_hour",
             t_retry_after_lengthens_a_failure_wait_up_to_an_hour},
            {"a_failed_write_goes_back_to_check_with_its_rounds", t_a_failed_write_goes_back_to_check_with_its_rounds},
            {"a_late_answer_with_time_zero_uses_the_last_signal_time",
             t_a_late_answer_with_time_zero_uses_the_last_signal_time})
