#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/access/keysync/keysync.h"
#include "systems/club/access/keysync/tests/ksfx.h"

enum { MINUTE = 60, TEN_MINUTES = 600, STORM = 100, STARTS_CAP = 64 };

static int64_t g_starts[STARTS_CAP];

static void fetch_ok_at(ctest_t *t, int64_t now_utc) {
    CHECK_EQ_I64(t, ksfx_tick_at(now_utc), HUB_OK);
    CHECK_EQ_U64(t, ksfx_count(KEYSYNC_STARTED), 1);
    CHECK_EQ_I64(t, ksfx_answer(CLUB_NET_OK, 200, 0, now_utc), HUB_OK);
}

static void t_storm_of_100_unknown_keys_in_one_second_gives_one_started(ctest_t *t) {
    size_t started = 0;
    keysync_started_t first;
    CHECK_EQ_I64(t, ksfx_open(), HUB_OK);
    fetch_ok_at(t, KSFX_T0);
    for (int k = 0; k < STORM; k++) {
        CHECK_EQ_I64(t, ksfx_want_at(KSFX_T0 + MINUTE, KEYSYNC_REASON_UNKNOWN_KEY), HUB_OK);
        if (started == 0 && ksfx_started(&first)) {
            CHECK_EQ_U64(t, first.reason, KEYSYNC_REASON_UNKNOWN_KEY);
        }
        started += ksfx_count(KEYSYNC_STARTED);
    }
    CHECK_EQ_U64(t, started, 1);
    CHECK_EQ_U64(t, ksfx_facts_seen(), 0);
}

static void t_forged_key_storm_stays_at_one_fetch_a_minute(ctest_t *t) {
    ksfx_plan_t plan = {KSFX_T0 + 1, KSFX_T0 + TEN_MINUTES, CLUB_NET_OK, 0, STORM};
    CHECK_EQ_I64(t, ksfx_open(), HUB_OK);
    fetch_ok_at(t, KSFX_T0);
    CHECK_EQ_U64(t, ksfx_simulate(&plan, g_starts, STARTS_CAP), 10);
    for (size_t k = 0; k < 10; k++) {
        CHECK_EQ_I64(t, g_starts[k], KSFX_T0 + (int64_t)(k + 1) * MINUTE);
    }
    CHECK_EQ_U64(t, ksfx_slice()->fetches, 11);
    CHECK_EQ_U64(t, ksfx_slice()->reason, KEYSYNC_REASON_UNKNOWN_KEY);
    CHECK_EQ_U64(t, ksfx_facts_seen(), 0);
}

static void t_unknown_key_waits_59_s_and_fetches_at_60_s(ctest_t *t) {
    CHECK_EQ_I64(t, ksfx_open(), HUB_OK);
    fetch_ok_at(t, KSFX_T0);
    CHECK_EQ_I64(t, ksfx_want_at(KSFX_T0 + 59, KEYSYNC_REASON_UNKNOWN_KEY), HUB_OK);
    CHECK_EQ_U64(t, ksfx_n_signals(), 0);
    CHECK_EQ_I64(t, ksfx_want_at(KSFX_T0 + 59, KEYSYNC_REASON_NO_KEYS), HUB_OK);
    CHECK_EQ_U64(t, ksfx_n_signals(), 0);
    CHECK_EQ_I64(t, ksfx_want_at(KSFX_T0 + 60, KEYSYNC_REASON_UNKNOWN_KEY), HUB_OK);
    CHECK_EQ_U64(t, ksfx_count(KEYSYNC_STARTED), 1);
    CHECK_EQ_U64(t, ksfx_count(CLUB_NET_WANTED), 1);
}

static void t_start_is_never_rate_limited(ctest_t *t) {
    CHECK_EQ_I64(t, ksfx_open(), HUB_OK);
    fetch_ok_at(t, KSFX_T0);
    CHECK_EQ_I64(t, ksfx_want_at(KSFX_T0 + 1, KEYSYNC_REASON_START), HUB_OK);
    CHECK_EQ_U64(t, ksfx_count(KEYSYNC_STARTED), 1);
    CHECK_EQ_U64(t, ksfx_slice()->reason, KEYSYNC_REASON_START);
}

static void t_failures_back_off_60_120_240_480_900_900(ctest_t *t) {
    static const int64_t gaps[] = {60, 120, 240, 480, 900, 900};
    ksfx_plan_t plan = {KSFX_T0, KSFX_T0 + 3000, CLUB_NET_UNREACHABLE, 0, 0};
    CHECK_EQ_I64(t, ksfx_open(), HUB_OK);
    CHECK_EQ_U64(t, ksfx_simulate(&plan, g_starts, STARTS_CAP), 7);
    for (size_t k = 0; k < 6; k++) {
        CHECK_EQ_I64(t, g_starts[k + 1] - g_starts[k], gaps[k]);
    }
    CHECK_EQ_U64(t, ksfx_slice()->failures, 7);
    CHECK_EQ_U64(t, ksfx_slice()->failed_fetches, 7);
}

static void t_success_after_failures_returns_to_the_hourly_fetch(ctest_t *t) {
    ksfx_plan_t failing = {KSFX_T0, KSFX_T0 + 200, CLUB_NET_TIMEOUT, 0, 0};
    ksfx_plan_t healthy = {KSFX_T0 + 201, KSFX_T0 + 420 + 2 * 3600, CLUB_NET_OK, 0, 0};
    CHECK_EQ_I64(t, ksfx_open(), HUB_OK);
    CHECK_EQ_U64(t, ksfx_simulate(&failing, g_starts, STARTS_CAP), 3);
    CHECK_EQ_U64(t, ksfx_simulate(&healthy, g_starts, STARTS_CAP), 3);
    CHECK_EQ_I64(t, g_starts[0], KSFX_T0 + 420);
    CHECK_EQ_I64(t, g_starts[1], KSFX_T0 + 420 + 3600);
    CHECK_EQ_U64(t, ksfx_slice()->failures, 0);
}

static int64_t next_fetch_after_limited(ctest_t *t, uint16_t retry_after_s) {
    ksfx_plan_t plan = {KSFX_T0 + 1, KSFX_T0 + 5000, CLUB_NET_OK, 0, 1};
    CHECK_EQ_I64(t, ksfx_open(), HUB_OK);
    CHECK_EQ_I64(t, ksfx_tick_at(KSFX_T0), HUB_OK);
    CHECK_EQ_I64(t, ksfx_answer(CLUB_NET_LIMITED, 429, retry_after_s, KSFX_T0), HUB_OK);
    CHECK_EQ_U64(t, ksfx_slice()->retry_after_s, retry_after_s);
    if (ksfx_simulate(&plan, g_starts, STARTS_CAP) == 0) {
        return 0;
    }
    return g_starts[0] - KSFX_T0;
}

static void t_retry_after_delays_the_next_fetch_up_to_an_hour(ctest_t *t) {
    CHECK_EQ_I64(t, next_fetch_after_limited(t, 1800), 1800);
    CHECK_EQ_I64(t, next_fetch_after_limited(t, 7200), 3600);
    CHECK_EQ_I64(t, next_fetch_after_limited(t, 0), 60);
    CHECK_EQ_I64(t, next_fetch_after_limited(t, 30), 60);
}

static void t_wanted_without_a_clock_or_with_a_bad_reason_does_nothing(ctest_t *t) {
    CHECK_EQ_I64(t, ksfx_open(), HUB_OK);
    CHECK_EQ_I64(t, ksfx_want_at(0, KEYSYNC_REASON_START), HUB_OK);
    CHECK_EQ_I64(t, ksfx_want_at(-1, KEYSYNC_REASON_NO_KEYS), HUB_OK);
    CHECK_EQ_I64(t, ksfx_want_at(KSFX_T0, KEYSYNC_REASON_SCHEDULE), HUB_OK);
    CHECK_EQ_I64(t, ksfx_want_at(KSFX_T0, KEYSYNC_REASON_MANUAL), HUB_OK);
    CHECK_EQ_I64(t, ksfx_want_at(KSFX_T0, 9), HUB_OK);
    CHECK_EQ_U64(t, ksfx_n_signals(), 0);
    CHECK_EQ_U64(t, ksfx_slice()->last_call, 0);
}

CTEST_SUITE("keysync_storm",
            {"storm_of_100_unknown_keys_in_one_second_gives_one_started",
             t_storm_of_100_unknown_keys_in_one_second_gives_one_started},
            {"forged_key_storm_stays_at_one_fetch_a_minute", t_forged_key_storm_stays_at_one_fetch_a_minute},
            {"unknown_key_waits_59_s_and_fetches_at_60_s", t_unknown_key_waits_59_s_and_fetches_at_60_s},
            {"start_is_never_rate_limited", t_start_is_never_rate_limited},
            {"failures_back_off_60_120_240_480_900_900", t_failures_back_off_60_120_240_480_900_900},
            {"success_after_failures_returns_to_the_hourly_fetch",
             t_success_after_failures_returns_to_the_hourly_fetch},
            {"retry_after_delays_the_next_fetch_up_to_an_hour", t_retry_after_delays_the_next_fetch_up_to_an_hour},
            {"wanted_without_a_clock_or_with_a_bad_reason_does_nothing",
             t_wanted_without_a_clock_or_with_a_bad_reason_does_nothing})
