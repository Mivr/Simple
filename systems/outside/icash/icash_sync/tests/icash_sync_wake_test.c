#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_sync/tests/icash_sync_bench.h"

enum { QUIET_LEFT = 100000, CONFIG_LEFT = 900, RETRY_LEFT = 100, IDLE_LEFT = 3000, OPENS_IN = 600, EVENT_TAG = 9 };

static icash_sync_sync image;

static uint32_t wake_now(void) {
    return bench_sync()->wake_s;
}

static clockwake_need need_now(void) {
    return icash_sync_need(bench_sync(), bench_money(), icash_sync_bench_venue(), icash_sync_bench_now() * 1000000);
}

static bool quiet_and_waiting(void) {
    return bench_reset() && bench_quiet() && icash_sync_bench_tick(0) && wake_now() == QUIET_LEFT - 1;
}

static bool wanted_with(uint32_t count, uint32_t seconds, bool not_configured) {
    if (!bench_reset() || !bench_quiet()) return false;
    image = *bench_sync();
    image.pull_wanted = 1;
    image.left_s[count] = seconds;
    image.not_configured = not_configured ? 1 : 0;
    return bench_preset(&image) && icash_sync_bench_tick(0);
}

static void t_in_flight_posts_the_give_up_count(ctest_t *test) {
    CHECK(test, bench_reset() && icash_sync_bench_tick(0));
    CHECK(test, bench_sync()->operation != ICASH_SYNC_OPERATION_NONE);
    CHECK_EQ_U64(test, wake_now(), 1);
    CHECK(test, icash_sync_bench_tick(0));
    CHECK_EQ_U64(test, wake_now(), ICASH_SYNC_GIVE_UP_S);
    CHECK_EQ_U64(test, need_now().seconds, ICASH_SYNC_GIVE_UP_S);
}

static void t_not_configured_posts_the_config_count(ctest_t *test) {
    CHECK(test, wanted_with(ICASH_SYNC_COUNT_CONFIG, CONFIG_LEFT, true));
    CHECK_EQ_U64(test, icash_sync_bench_outputs(), 0);
    CHECK_EQ_U64(test, wake_now(), CONFIG_LEFT - 1);
    CHECK_EQ_U64(test, need_now().seconds, CONFIG_LEFT - 1);
}

static void t_a_retry_gate_posts_its_rest(ctest_t *test) {
    CHECK(test, wanted_with(ICASH_SYNC_COUNT_RETRY, RETRY_LEFT, false));
    CHECK_EQ_U64(test, icash_sync_bench_outputs(), 0);
    CHECK_EQ_U64(test, wake_now(), RETRY_LEFT - 1);
}

static void t_run_wanted_posts_1(ctest_t *test) {
    sync_run_wanted wanted;
    memset(&wanted, 0, sizeof wanted);
    wanted.adapter = SYNC_ADAPTER_ICASH;
    CHECK(test, quiet_and_waiting());
    CHECK_EQ_I64(test, icash_sync_bench_step(BENCH_RUN_WANTED, &wanted, sizeof wanted, false), EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), 1);
}

static void t_pull_again_posts_1(ctest_t *test) {
    icash_pull_again again;
    memset(&again, 0, sizeof again);
    again.operation = ICASH_OP_ITEMS;
    CHECK(test, quiet_and_waiting());
    CHECK_EQ_I64(test, icash_sync_bench_step(ICASH_PULL_AGAIN, &again, sizeof again, false), EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), 1);
    CHECK_EQ_U64(test, need_now().seconds, 1);
}

static void t_a_waiting_change_posts_1(ctest_t *test) {
    CHECK(test, quiet_and_waiting());
    CHECK_EQ_I64(test, bench_pos_change_step(BENCH_CHANGE, BENCH_REV, BENCH_KEY, POS_CHANGE_UPDATE), EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), 1);
    CHECK_EQ_U64(test, need_now().seconds, 1);
}

static void t_an_event_ahead_shortens_the_idle_wait(ctest_t *test) {
    int64_t opens = icash_sync_bench_now() + ICASH_SYNC_EVENT_LEAD_S + OPENS_IN;
    CHECK(test, bench_reset() && bench_quiet());
    CHECK(test, icash_sync_bench_cal_event(EVENT_TAG, opens, opens + ICASH_SYNC_EVENT_TAIL_S, 1));
    image = *bench_sync();
    image.left_s[ICASH_SYNC_COUNT_PASS_RUNNING] = 0;
    image.left_s[ICASH_SYNC_COUNT_PASS_IDLE] = IDLE_LEFT;
    CHECK(test, bench_preset(&image) && icash_sync_bench_tick(0));
    CHECK_EQ_U64(test, icash_sync_bench_outputs(), 0);
    CHECK_EQ_U64(test, wake_now(), OPENS_IN);
    CHECK_EQ_U64(test, need_now().seconds, OPENS_IN);
    CHECK(test, need_now().data_time);
}

static void t_started_posts_need(ctest_t *test) {
    CHECK(test, bench_reset() && icash_sync_bench_start() == EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), 1);
    CHECK(test, bench_quiet() && icash_sync_bench_start() == EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), 1);
}

static void t_unknown_time_wakes_in_60(ctest_t *test) {
    clockwake_need need;
    CHECK(test, quiet_and_waiting());
    need = icash_sync_need(bench_sync(), bench_money(), icash_sync_bench_venue(), INT64_MIN);
    CHECK_EQ_U64(test, need.seconds, 60);
    CHECK(test, need.data_time);
}

static void t_the_probe_names_the_sync_selector_and_its_wake(ctest_t *test) {
    CHECK(test, strcmp(icash_sync_clock_probe.selector, "icash.sync") == 0);
    CHECK_EQ_U64(test, icash_sync_clock_probe.wake_offset, offsetof(icash_sync_sync, wake_s));
    CHECK(test, icash_sync_clock_probe.need == icash_sync_need_view);
}

CTEST_SUITE("icash_sync_wake", {"in_flight_posts_the_give_up_count", t_in_flight_posts_the_give_up_count},
            {"not_configured_posts_the_config_count", t_not_configured_posts_the_config_count},
            {"a_retry_gate_posts_its_rest", t_a_retry_gate_posts_its_rest},
            {"run_wanted_posts_1", t_run_wanted_posts_1},
            {"pull_again_posts_1", t_pull_again_posts_1},
            {"a_waiting_change_posts_1", t_a_waiting_change_posts_1},
            {"an_event_ahead_shortens_the_idle_wait", t_an_event_ahead_shortens_the_idle_wait},
            {"started_posts_need", t_started_posts_need},
            {"unknown_time_wakes_in_60", t_unknown_time_wakes_in_60},
            {"the_probe_names_the_sync_selector_and_its_wake", t_the_probe_names_the_sync_selector_and_its_wake})
