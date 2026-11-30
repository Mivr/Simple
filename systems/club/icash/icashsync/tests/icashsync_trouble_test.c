#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/icash/icashsync/tests/synchub.h"

enum { NOON = 1767268800, WARM = NOON + 100 };

static void check_invariants(ctest_t *t) {
    CHECK_EQ_U64(t, shub_stats.icash_facts, 0);
    CHECK(t, shub_stats.max_tick_events <= ICASH_MAX_EMIT);
    CHECK(t, shub_stats.max_input_events <= ICASH_MAX_EMIT);
    CHECK_EQ_U64(t, shub_stats.failed_runs, 0);
    CHECK(t, shub_one_call_per_second());
}

static bool warm(void) {
    if (!shub_open()) return false;
    shub_item(5001, 450, "Invented Lager");
    (void)shub_ticks(NOON, WARM, 1);
    return shub_pos.n_calls == 6;
}

static const shub_call_t *call_from(int64_t from_utc, size_t nth) {
    size_t index;
    for (index = 0; index < shub_pos.n_calls; index++) {
        if (shub_pos.calls[index].at_utc < from_utc) continue;
        if (nth-- == 0) return &shub_pos.calls[index];
    }
    return NULL;
}

static int64_t gap_after(int64_t from_utc) {
    const shub_call_t *first = call_from(from_utc, 0), *second = call_from(from_utc, 1);
    return first == NULL || second == NULL ? -1 : second->at_utc - first->at_utc;
}

static void limit_next(uint16_t op, uint16_t retry_after_s) {
    shub_pos.fail_op = op;
    shub_pos.fail_outcome = CLUB_NET_LIMITED;
    shub_pos.fail_times = 1;
    shub_pos.fail_retry_after_s = retry_after_s;
}

static void t_a_rate_limit_with_retry_after_waits_that_long(ctest_t *t) {
    CHECK(t, warm());
    CHECK(t, shub_request_price(pos_key_of_pos_id(shub_catalog(), 5001), 500));
    limit_next(ICASH_OP_UPDATE, 200);
    (void)shub_ticks(WARM, WARM + 400, 1);
    CHECK_EQ_U64(t, call_from(WARM, 0)->op, ICASH_OP_UPDATE);
    CHECK_EQ_I64(t, gap_after(WARM), 200);
    CHECK_EQ_U64(t, call_from(WARM, 1)->op, ICASH_OP_UPDATE);
    CHECK_EQ_U64(t, shub_sync()->limited_streak, 0);
    check_invariants(t);
}

static void t_a_rate_limit_without_retry_after_waits_ten_seconds(ctest_t *t) {
    CHECK(t, warm());
    CHECK(t, shub_request_price(pos_key_of_pos_id(shub_catalog(), 5001), 500));
    limit_next(ICASH_OP_UPDATE, 0);
    (void)shub_ticks(WARM, WARM + 100, 1);
    CHECK_EQ_I64(t, gap_after(WARM), ICASH_LIMITED_BASE_S);
    CHECK_EQ_U64(t, call_from(WARM, 1)->op, ICASH_OP_UPDATE);
    check_invariants(t);
}

static void t_a_rate_limited_detail_pauses_details_but_not_the_rest(ctest_t *t) {
    CHECK(t, warm());
    shub_receipt(7101, WARM + 10);
    shub_receipt(7102, WARM + 20);
    limit_next(ICASH_OP_RECEIPT, 0);
    CHECK(t, shub_cal_night(NOON, NOON + 8 * 3600));
    (void)shub_ticks(WARM, NOON + 3600, 1);
    CHECK_EQ_U64(t, shub_calls_between(ICASH_OP_RECEIPT, NOON, NOON + ICASH_DETAIL_PAUSE_S), 1);
    CHECK(t, shub_calls_between(ICASH_OP_COMPLETED, WARM + 120, NOON + ICASH_DETAIL_WINDOW_S) >= 20);
    CHECK_EQ_U64(t, shub_calls_between(ICASH_OP_RECEIPT, NOON, NOON + 3600), 1);
    (void)shub_ticks(NOON + 3600, NOON + 3800, 1);
    CHECK(t, sales_receipt(shub_sales(), 7101) != NULL);
    CHECK(t, sales_receipt(shub_sales(), 7102) != NULL);
    check_invariants(t);
}

static void t_an_expired_session_logs_in_again_and_repeats_the_call(ctest_t *t) {
    const shub_call_t *lost, *login, *again;
    CHECK(t, warm());
    shub_pos.expire_session = true;
    shub_receipt(7201, WARM + 1);
    CHECK(t, shub_cal_night(NOON, NOON + 8 * 3600));
    (void)shub_ticks(WARM, WARM + 400, 1);
    lost = call_from(WARM, 0);
    login = call_from(WARM, 1);
    again = call_from(WARM, 2);
    CHECK(t, lost != NULL && login != NULL && again != NULL);
    if (lost == NULL || login == NULL || again == NULL) return;
    CHECK(t, !lost->login);
    CHECK(t, login->login);
    CHECK(t, !again->login);
    CHECK_EQ_U64(t, again->op, lost->op);
    CHECK_EQ_I64(t, again->at_utc - lost->at_utc, 2);
    CHECK_EQ_U64(t, shub_sync()->relogins, 0);
    CHECK_EQ_I64(t, shub_sync()->retry_at_utc, 0);
    CHECK(t, sales_receipt(shub_sales(), 7201) != NULL);
    check_invariants(t);
}

static void t_missing_configuration_makes_no_call_and_retries_every_fifteen_minutes(ctest_t *t) {
    club_sync_status_t status;
    CHECK(t, shub_open());
    shub_pos.not_configured = true;
    (void)shub_ticks(NOON, NOON + 3600, 1);
    CHECK_EQ_U64(t, shub_pos.n_calls, 0);
    CHECK_EQ_U64(t, shub_pos.n_refused_builds, 4);
    CHECK(t, icash_status(shub_sync(), &status));
    CHECK_EQ_U64(t, status.last_outcome, CLUB_NET_NOT_CONFIGURED);
    CHECK_EQ_I64(t, status.last_failure_utc, NOON + 3 * ICASH_CONFIG_RETRY_S);
    CHECK_EQ_I64(t, status.last_ok_utc, 0);
    shub_sync_now();
    CHECK(t, shub_tick(NOON + 3600));
    CHECK_EQ_U64(t, shub_pos.n_refused_builds, 5);
    shub_pos.not_configured = false;
    shub_sync_now();
    (void)shub_ticks(NOON + 3601, NOON + 3610, 1);
    CHECK(t, shub_pos.n_calls >= 5);
    CHECK_EQ_U64(t, shub_sync()->not_configured, 0);
    check_invariants(t);
}

static size_t storm(size_t n) {
    size_t index, requested = 0;
    for (index = 0; index < n; index++) {
        shub_sync_now();
        requested += shub_signal_count(ICASH_SYNC_REQUESTED);
    }
    return requested;
}

static void t_a_storm_of_sync_now_is_one_request_and_one_call_per_second(ctest_t *t) {
    int64_t now;
    CHECK(t, warm());
    CHECK_EQ_U64(t, storm(50), 1);
    (void)shub_ticks(WARM, WARM + 10, 1);
    CHECK_EQ_U64(t, call_from(WARM, 0)->op, ICASH_OP_GROUPS);
    CHECK_EQ_U64(t, call_from(WARM, 1)->op, ICASH_OP_ITEMS);
    CHECK_EQ_U64(t, call_from(WARM, 2)->op, ICASH_OP_COMPLETED);
    CHECK_EQ_U64(t, call_from(WARM, 3)->op, ICASH_OP_DELETED);
    CHECK_EQ_U64(t, call_from(WARM, 4)->op, ICASH_OP_OPEN);
    CHECK(t, call_from(WARM, 5) == NULL);
    for (now = WARM + 10; now < WARM + 70; now++) {
        (void)storm(5);
        (void)shub_tick(now);
    }
    CHECK(t, shub_calls_between(0, WARM + 10, WARM + 70) <= 60);
    CHECK(t, shub_most_in_window(0, 5) <= 5);
    check_invariants(t);
}

static void t_a_call_never_answered_is_given_up_after_a_minute(ctest_t *t) {
    club_tick_t tick = {WARM, 0};
    CHECK(t, warm());
    shub_sync_now();
    CHECK_EQ_U64(t, shub_command(CLUB_TICK, &tick, sizeof tick), HUB_OK);
    CHECK(t, shub_sync()->op != ICASH_OP_NONE);
    (void)shub_ticks(WARM + 1, WARM + ICASH_GIVE_UP_S, 1);
    CHECK(t, shub_sync()->op != ICASH_OP_NONE);
    CHECK(t, !shub_tick(WARM + ICASH_GIVE_UP_S));
    CHECK_EQ_U64(t, shub_signal_count(ICASH_ENDED), 1);
    CHECK_EQ_U64(t, shub_sync()->op, ICASH_OP_NONE);
    CHECK_EQ_U64(t, shub_sync()->last_outcome, CLUB_NET_TIMEOUT);
    CHECK_EQ_I64(t, shub_sync()->retry_at_utc, WARM + ICASH_GIVE_UP_S + ICASH_RETRY_BASE_S);
    check_invariants(t);
}

CTEST_SUITE("icashsync_trouble",
            {"a_rate_limit_with_retry_after_waits_that_long", t_a_rate_limit_with_retry_after_waits_that_long},
            {"a_rate_limit_without_retry_after_waits_ten_seconds", t_a_rate_limit_without_retry_after_waits_ten_seconds},
            {"a_rate_limited_detail_pauses_details_but_not_the_rest",
             t_a_rate_limited_detail_pauses_details_but_not_the_rest},
            {"an_expired_session_logs_in_again_and_repeats_the_call",
             t_an_expired_session_logs_in_again_and_repeats_the_call},
            {"missing_configuration_makes_no_call_and_retries_each_15_min",
             t_missing_configuration_makes_no_call_and_retries_every_fifteen_minutes},
            {"a_storm_of_sync_now_is_one_request_and_one_call_per_second",
             t_a_storm_of_sync_now_is_one_request_and_one_call_per_second},
            {"a_call_never_answered_is_given_up_after_a_minute", t_a_call_never_answered_is_given_up_after_a_minute})
