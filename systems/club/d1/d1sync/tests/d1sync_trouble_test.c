#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/d1/d1sync/tests/d1fx.h"

enum { ROWS = 30, EVENT_TAG = 200, GONE_TAG = 7, HOUR = 3600, FIRST_PULL = DFX_NOW + D1_RESV_PERIOD_S };

static bool cold_start(void) {
    uint8_t tag;
    if (!dfx_open()) return false;
    for (tag = 1; tag <= ROWS; tag++) (void)dfx_row(tag, DFX_NOW - 86400 + (int64_t)tag * 60);
    dfx_event(EVENT_TAG);
    return dfx_tick(DFX_NOW);
}

static void fail_next(uint8_t outcome, uint16_t http_status, uint16_t retry_after_s) {
    dfx_site.fail_op = 0;
    dfx_site.fail_outcome = outcome;
    dfx_site.fail_status = http_status;
    dfx_site.fail_retry_after_s = retry_after_s;
    dfx_site.fail_times = 1;
}

static int64_t next_call_after(int64_t from_utc) {
    size_t index;
    for (index = 0; index < dfx_site.n_calls; index++) {
        if (dfx_call_at(index)->at_utc > from_utc) return dfx_call_at(index)->at_utc;
    }
    return 0;
}

static int64_t wait_after_failure(uint8_t outcome, uint16_t retry_after_s) {
    if (!cold_start()) return -1;
    fail_next(outcome, outcome == CLUB_NET_LIMITED ? 429 : 401, retry_after_s);
    (void)dfx_ticks(DFX_NOW + 1, DFX_NOW + 2 * HOUR, 1);
    return next_call_after(FIRST_PULL) - FIRST_PULL;
}

static void t_a_reservation_deleted_outside_is_noticed_by_the_reconcile(ctest_t *t) {
    resv_view_t view;
    uint8_t id_bytes[16];
    CHECK(t, cold_start());
    dfx_find(GONE_TAG)->gone = true;
    dfx_id(GONE_TAG, id_bytes);
    (void)dfx_ticks(DFX_NOW + 10, DFX_NOW + HOUR - 10, 10);
    CHECK(t, resv_view(dfx_resv(), id_bytes, &view));
    (void)dfx_ticks(DFX_NOW + HOUR, DFX_NOW + HOUR + 10, 10);
    CHECK_EQ_U64(t, dfx_calls_between(D1_OP_RESV_ALL, DFX_NOW + HOUR, DFX_NOW + HOUR + 1), 2);
    CHECK_EQ_U64(t, dfx_calls_between(D1_OP_RESV_MISSING, DFX_NOW + HOUR, DFX_NOW + HOUR + 1), 1);
    CHECK(t, !resv_view(dfx_resv(), id_bytes, &view));
    CHECK_EQ_U64(t, dfx_resv()->n_records, ROWS - 1);
    CHECK(t, dfx_quiet());
}

static void t_a_rate_limit_without_retry_after_waits_six_minutes(ctest_t *t) {
    CHECK_EQ_I64(t, wait_after_failure(CLUB_NET_LIMITED, 0), D1_LIMITED_WAIT_S);
    CHECK_EQ_U64(t, dfx_sync()->run.streak, 0);
    CHECK_EQ_U64(t, dfx_sync()->run.outcome, CLUB_NET_LIMITED);
    CHECK(t, dfx_quiet());
}

static void t_a_rate_limit_with_retry_after_waits_as_asked(ctest_t *t) {
    CHECK_EQ_I64(t, wait_after_failure(CLUB_NET_LIMITED, 1000), 1000);
    CHECK(t, dfx_quiet());
}

static void t_a_retry_after_longer_than_an_hour_is_cut_to_an_hour(ctest_t *t) {
    CHECK_EQ_I64(t, wait_after_failure(CLUB_NET_LIMITED, 7200), D1_RETRY_AFTER_MAX_S);
    CHECK(t, dfx_quiet());
}

static void t_refused_credentials_wait_fifteen_minutes(ctest_t *t) {
    CHECK_EQ_I64(t, wait_after_failure(CLUB_NET_UNAUTHORIZED, 0), D1_UNAUTHORIZED_WAIT_S);
    CHECK_EQ_U64(t, dfx_sync()->run.outcome, CLUB_NET_UNAUTHORIZED);
    CHECK_EQ_I64(t, dfx_sync()->run.last_failure_utc, FIRST_PULL);
    CHECK(t, dfx_quiet());
}

static void t_refused_credentials_with_a_longer_retry_after_wait_longer(ctest_t *t) {
    CHECK_EQ_I64(t, wait_after_failure(CLUB_NET_UNAUTHORIZED, 1200), 1200);
    CHECK(t, dfx_quiet());
}

static void t_missing_configuration_stops_every_call(ctest_t *t) {
    club_sync_status_t status;
    CHECK(t, dfx_open());
    dfx_site.not_configured = true;
    CHECK(t, dfx_tick(DFX_NOW));
    CHECK_EQ_U64(t, dfx_site.n_calls, 1);
    CHECK_EQ_U64(t, dfx_ticks(DFX_NOW + 1, DFX_NOW + HOUR, 1), 0);
    CHECK(t, d1sync_status(dfx_sync(), &status));
    CHECK_EQ_U64(t, status.last_outcome, CLUB_NET_NOT_CONFIGURED);
    CHECK_EQ_I64(t, status.last_ok_utc, 0);
    CHECK_EQ_U64(t, status.in_flight, 0);
    dfx_sync_now();
    CHECK_EQ_U64(t, dfx_ticks(DFX_NOW + HOUR, DFX_NOW + HOUR + 60, 1), 1);
    CHECK_EQ_U64(t, dfx_site.n_calls, 2);
    dfx_site.not_configured = false;
    CHECK_EQ_U64(t, dfx_ticks(DFX_NOW + HOUR + 60, DFX_NOW + HOUR + 120, 1), 0);
    dfx_sync_now();
    CHECK(t, dfx_tick(DFX_NOW + HOUR + 120));
    CHECK_EQ_U64(t, dfx_sync()->run.not_configured, 0);
    CHECK_EQ_I64(t, dfx_sync()->run.last_ok_utc, DFX_NOW + HOUR + 120);
    CHECK(t, dfx_quiet());
}

static void t_a_storm_of_sync_now_keeps_one_call_and_the_bucket(ctest_t *t) {
    int64_t now;
    int round;
    CHECK(t, cold_start());
    for (now = DFX_NOW + 1; now < DFX_NOW + 900; now++) {
        for (round = 0; round < 4; round++) dfx_sync_now();
        (void)dfx_tick(now);
    }
    CHECK(t, dfx_calls_between(0, DFX_NOW + 1, DFX_NOW + 2) <= D1_BURST_CALLS);
    CHECK(t, dfx_most_in_window(300) <= 70);
    CHECK(t, dfx_calls_between(0, DFX_NOW + 600, DFX_NOW + 900) >= 45);
    CHECK_EQ_U64(t, dfx_sync()->run.call, 0);
    CHECK(t, dfx_quiet());
}

static void t_a_day_of_pulls_stays_under_the_api_limit(ctest_t *t) {
    CHECK(t, cold_start());
    (void)dfx_ticks(DFX_NOW + 1, DFX_NOW + 86400, 7);
    CHECK(t, dfx_most_in_window(300) <= 70);
    CHECK(t, dfx_calls(0) > 1440);
    CHECK(t, dfx_quiet());
}

CTEST_SUITE("d1sync_trouble",
            {"a_reservation_deleted_outside_is_noticed_by_the_reconcile",
             t_a_reservation_deleted_outside_is_noticed_by_the_reconcile},
            {"a_rate_limit_without_retry_after_waits_six_minutes",
             t_a_rate_limit_without_retry_after_waits_six_minutes},
            {"a_rate_limit_with_retry_after_waits_as_asked", t_a_rate_limit_with_retry_after_waits_as_asked},
            {"a_retry_after_longer_than_an_hour_is_cut_to_an_hour",
             t_a_retry_after_longer_than_an_hour_is_cut_to_an_hour},
            {"refused_credentials_wait_fifteen_minutes", t_refused_credentials_wait_fifteen_minutes},
            {"refused_credentials_with_a_longer_retry_after_wait_longer",
             t_refused_credentials_with_a_longer_retry_after_wait_longer},
            {"missing_configuration_stops_every_call", t_missing_configuration_stops_every_call},
            {"a_storm_of_sync_now_keeps_one_call_and_the_bucket", t_a_storm_of_sync_now_keeps_one_call_and_the_bucket},
            {"a_day_of_pulls_stays_under_the_api_limit", t_a_day_of_pulls_stays_under_the_api_limit})
