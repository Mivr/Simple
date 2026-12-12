#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/hostsim/tests/storm.h"

enum { HOUR = 3600, FAILING_RUN = 3000, BACKOFF_STARTS = 7, HEALTHY_AT = 420, LIMITED_RUN = 3700, RESTART_MOST_MS = 60000 };

static void t_failures_back_off_60_120_240_480_900_900(ctest_t *test) {
    static const uint64_t gaps[] = {60, 120, 240, 480, 900, 900};
    CHECK(test, fix_init());
    CHECK_EQ_U64(test, storm_failing(STORM_UNAVAILABLE, 0, 0), 1);
    CHECK(test, storm_serving());
    CHECK(test, storm_run(FAILING_RUN, NULL));
    CHECK_EQ_U64(test, storm_log.count, BACKOFF_STARTS);
    for (uint32_t index = 0; index < BACKOFF_STARTS - 1u; index++) CHECK_EQ_U64(test, storm_gap(index + 1u), gaps[index]);
    CHECK_EQ_U64(test, fix_pace()->failures, BACKOFF_STARTS);
    CHECK_EQ_U64(test, fix_pace()->failed_fetches, BACKOFF_STARTS);
    CHECK_EQ_U64(test, fix_pace()->last_http_status, STORM_UNAVAILABLE);
    CHECK_EQ_U64(test, hostsim_rule_used(&fix_sim, 1), BACKOFF_STARTS);
    CHECK_EQ_U64(test, fix_keys()->store.n_keys, 0);
}

static void t_success_after_failures_returns_to_the_hourly_fetch(ctest_t *test) {
    CHECK(test, fix_init());
    CHECK_EQ_U64(test, storm_failing(STORM_UNAVAILABLE, 0, 3), 1);
    CHECK_EQ_U64(test, hostsim_serve_keys(&fix_sim), 2);
    CHECK(test, storm_serving());
    CHECK(test, storm_run(HEALTHY_AT + HOUR + 30u, NULL));
    CHECK_EQ_U64(test, storm_log.count, 5);
    CHECK_EQ_U64(test, storm_log.seconds[3] - storm_log.seconds[0], HEALTHY_AT);
    CHECK_EQ_U64(test, storm_log.ends, 5);
    CHECK_EQ_U64(test, storm_log.seconds[4] - storm_log.ended[3], HOUR + 1u);
    CHECK_EQ_U64(test, hostsim_rule_used(&fix_sim, 1), 3);
    CHECK_EQ_U64(test, hostsim_rule_used(&fix_sim, 2), 2);
    CHECK_EQ_U64(test, fix_pace()->failures, 0);
    CHECK_EQ_U64(test, fix_keys()->store.n_keys, 1);
}

static uint64_t next_fetch_after_limited(ctest_t *test, uint32_t retry_after_s) {
    CHECK(test, fix_init());
    CHECK_EQ_U64(test, storm_failing(STORM_LIMITED, retry_after_s, 1), 1);
    CHECK_EQ_U64(test, hostsim_serve_keys(&fix_sim), 2);
    CHECK(test, storm_serving());
    CHECK_EQ_I64(test, hostsim_quiesce(&fix_sim), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, fix_pace()->retry_after_s, retry_after_s < HOUR ? retry_after_s : HOUR);
    while (storm_log.count < 2 && storm_seconds() - storm_log.seconds[0] < LIMITED_RUN) {
        if (hostsim_turn(&fix_sim) != HOSTSIM_RUNNING) return 0;
        storm_note();
    }
    if (hostsim_quiesce(&fix_sim) != HOSTSIM_RUNNING) return 0;
    return storm_gap(1);
}

static void t_retry_after_delays_the_next_fetch_up_to_an_hour(ctest_t *test) {
    CHECK_EQ_U64(test, next_fetch_after_limited(test, 1800), 1800);
    CHECK_EQ_U64(test, next_fetch_after_limited(test, 7200), HOUR);
    CHECK_EQ_U64(test, next_fetch_after_limited(test, 0), 60);
    CHECK_EQ_U64(test, next_fetch_after_limited(test, 30), 60);
    CHECK_EQ_U64(test, hostsim_rule_used(&fix_sim, 2), 1);
}

static void t_a_restart_during_a_retry_after_hold_fetches_at_once(ctest_t *test) {
    uint64_t restarted;
    CHECK(test, fix_init());
    CHECK_EQ_U64(test, storm_failing(STORM_LIMITED, HOUR, 1), 1);
    CHECK_EQ_U64(test, hostsim_serve_keys(&fix_sim), 2);
    CHECK(test, storm_serving());
    CHECK_EQ_I64(test, hostsim_quiesce(&fix_sim), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, fix_pace()->retry_after_s, HOUR);
    CHECK_EQ_U64(test, hostsim_rule_used(&fix_sim, 2), 0);
    CHECK_EQ_I64(test, hostsim_stop(&fix_sim), ROOT_EXIT_OK);
    restarted = hostsim_now(&fix_sim);
    CHECK_EQ_I64(test, fix_start(), HOSTSIM_RUNNING);
    CHECK_EQ_I64(test, hostsim_quiesce(&fix_sim), HOSTSIM_RUNNING);
    CHECK(test, hostsim_now(&fix_sim) - restarted < RESTART_MOST_MS);
    CHECK_EQ_U64(test, hostsim_rule_used(&fix_sim, 1), 1);
    CHECK_EQ_U64(test, hostsim_rule_used(&fix_sim, 2), 1);
    CHECK_EQ_U64(test, fix_keys()->store.n_keys, 1);
    CHECK_EQ_I64(test, hostsim_stop(&fix_sim), ROOT_EXIT_OK);
    CHECK(test, fix_replays_same());
}

CTEST_SUITE("hostsim_backoff",
            {"failures_back_off_60_120_240_480_900_900", t_failures_back_off_60_120_240_480_900_900},
            {"success_after_failures_returns_to_the_hourly_fetch",
             t_success_after_failures_returns_to_the_hourly_fetch},
            {"retry_after_delays_the_next_fetch_up_to_an_hour", t_retry_after_delays_the_next_fetch_up_to_an_hour},
            {"a_restart_during_a_retry_after_hold_fetches_at_once",
             t_a_restart_during_a_retry_after_hold_fetches_at_once})
