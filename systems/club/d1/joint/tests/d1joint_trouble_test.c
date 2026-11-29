#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/d1/joint/tests/d1joint.h"

enum { COLD_EXCHANGES = 5, LIMITED_AT = DJ_NOW + 60, SHORT_WAIT_S = 360, LONG_WAIT_S = 1200 };

static bool cold_start(void) {
    if (!dj_open(DJ_CONFIG_FULL)) return false;
    dj_seed();
    return dj_tick(DJ_NOW) == COLD_EXCHANGES;
}

static void limit_the_next_change_pull(uint16_t retry_after_s) {
    dj_site.fault = DJ_FAULT_LIMITED;
    dj_site.fault_sql = DJ_SQL_CHANGED;
    dj_site.fault_times = 1;
    dj_site.retry_after_s = retry_after_s;
}

static void t_a_rate_limit_answer_waits_six_minutes(ctest_t *t) {
    club_sync_status_t status;
    CHECK(t, cold_start());
    limit_the_next_change_pull(30);
    CHECK_EQ_U64(t, dj_tick(LIMITED_AT), 1);
    CHECK_EQ_U64(t, dj_stats.last_outcome, CLUB_NET_LIMITED);
    CHECK(t, d1_adapter.status(dj_sync(), &status));
    CHECK_EQ_U64(t, status.last_outcome, CLUB_NET_LIMITED);
    CHECK_EQ_I64(t, status.last_failure_utc, LIMITED_AT);
    CHECK_EQ_U64(t, dj_ticks(LIMITED_AT + 1, LIMITED_AT + SHORT_WAIT_S, 1), 0);
    CHECK_EQ_U64(t, dj_tick(LIMITED_AT + SHORT_WAIT_S), 1);
    CHECK_EQ_U64(t, dj_stats.last_outcome, CLUB_NET_OK);
    CHECK_EQ_U64(t, dj_site.exchanges, COLD_EXCHANGES + 2);
    CHECK_EQ_U64(t, dj_row_mismatches(), 0);
    CHECK(t, dj_quiet());
}

static void t_a_long_retry_after_is_honoured(ctest_t *t) {
    CHECK(t, cold_start());
    limit_the_next_change_pull(LONG_WAIT_S);
    CHECK_EQ_U64(t, dj_tick(LIMITED_AT), 1);
    CHECK_EQ_U64(t, dj_ticks(LIMITED_AT + 1, LIMITED_AT + LONG_WAIT_S, 10), 0);
    CHECK(t, dj_tick(LIMITED_AT + LONG_WAIT_S) >= 1);
    CHECK_EQ_U64(t, dj_site.served[DJ_SQL_CHANGED], 2 + 2);
    CHECK_EQ_U64(t, dj_row_mismatches(), 0);
    CHECK(t, dj_quiet());
}

static void t_missing_configuration_makes_no_call(ctest_t *t) {
    club_sync_status_t status;
    resv_counts_t counts;
    CHECK(t, dj_open(DJ_CONFIG_NO_TOKEN));
    dj_seed();
    CHECK_EQ_U64(t, dj_tick(DJ_NOW), 1);
    CHECK_EQ_U64(t, dj_stats.refused_builds, 1);
    CHECK_EQ_U64(t, dj_site.exchanges, 0);
    CHECK(t, d1_adapter.status(dj_sync(), &status));
    CHECK_EQ_U64(t, status.last_outcome, CLUB_NET_NOT_CONFIGURED);
    CHECK_EQ_I64(t, status.last_ok_utc, 0);
    CHECK_EQ_U64(t, dj_ticks(DJ_NOW + 1, DJ_NOW + 3600, 7), 0);
    dj_sync_now();
    CHECK_EQ_U64(t, dj_tick(DJ_NOW + 3600), 1);
    CHECK_EQ_U64(t, dj_stats.builds, 2);
    CHECK_EQ_U64(t, dj_stats.refused_builds, 2);
    CHECK_EQ_U64(t, dj_site.exchanges, 0);
    resv_counts(dj_resv(), &counts);
    CHECK_EQ_U64(t, counts.records, 0);
    CHECK_EQ_U64(t, dj_facts(), 0);
    CHECK(t, dj_quiet());
}

CTEST_SUITE("d1joint_trouble", {"a_rate_limit_answer_waits_six_minutes", t_a_rate_limit_answer_waits_six_minutes},
            {"a_long_retry_after_is_honoured", t_a_long_retry_after_is_honoured},
            {"missing_configuration_makes_no_call", t_missing_configuration_makes_no_call})
