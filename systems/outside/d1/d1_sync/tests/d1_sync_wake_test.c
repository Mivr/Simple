#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/d1/d1_sync/tests/d1_sync_bench.h"

enum { RETRY_LEFT = 100, MISSING = D1_SYNC_COUNT_DUE + D1_SYNC_STREAM_RESV_MISSING, MIRROR_TAG = 7 };

static d1_sync_sync image;

static uint32_t wake_now(void) {
    return d1_sync_bench_sync()->wake_s;
}

static clockwake_need need_now(void) {
    return d1_sync_need(d1_sync_bench_sync(), bench_venue(), d1_sync_bench_now() * 1000000);
}

static bool quiet_and_waiting(void) {
    return d1_sync_bench_reset() && d1_sync_bench_quiet() && d1_sync_bench_tick(0) && wake_now() == BENCH_FAR - 1;
}

static bool preset_with(uint32_t count, uint32_t seconds) {
    image = *d1_sync_bench_sync();
    image.left_s[count] = seconds;
    return d1_sync_bench_preset(&image);
}

static void t_in_flight_posts_the_give_up_count(ctest_t *test) {
    CHECK(test, d1_sync_bench_reset() && d1_sync_bench_tick(0));
    CHECK(test, d1_sync_bench_sync()->operation != D1_SYNC_OPERATION_NONE);
    CHECK_EQ_U64(test, wake_now(), 1);
    CHECK(test, d1_sync_bench_tick(0));
    CHECK_EQ_U64(test, wake_now(), D1_SYNC_GIVE_UP_S);
    CHECK_EQ_U64(test, need_now().seconds, D1_SYNC_GIVE_UP_S);
}

static void t_not_configured_posts_nothing(ctest_t *test) {
    CHECK(test, d1_sync_bench_reset());
    image = *d1_sync_bench_sync();
    image.not_configured = 1;
    CHECK(test, d1_sync_bench_preset(&image) && d1_sync_bench_tick(0));
    CHECK_EQ_U64(test, d1_sync_bench_outputs(), 0);
    CHECK_EQ_U64(test, wake_now(), 0);
    CHECK_EQ_U64(test, need_now().seconds, 0);
}

static void t_a_retry_gate_posts_its_rest(ctest_t *test) {
    CHECK(test, d1_sync_bench_reset() && preset_with(D1_SYNC_COUNT_RETRY, RETRY_LEFT) && d1_sync_bench_tick(0));
    CHECK_EQ_U64(test, d1_sync_bench_outputs(), 0);
    CHECK_EQ_U64(test, wake_now(), RETRY_LEFT - 1);
}

static void t_run_wanted_posts_1(ctest_t *test) {
    sync_run_wanted wanted;
    memset(&wanted, 0, sizeof wanted);
    wanted.adapter = SYNC_ADAPTER_D1;
    CHECK(test, quiet_and_waiting());
    CHECK_EQ_I64(test, d1_sync_bench_step(BENCH_RUN_WANTED, &wanted, sizeof wanted, false), EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), 1);
}

static void t_pull_again_posts_1(ctest_t *test) {
    d1_pull_again again;
    memset(&again, 0, sizeof again);
    again.operation = D1_OP_EVENTS;
    CHECK(test, quiet_and_waiting());
    CHECK_EQ_I64(test, d1_sync_bench_step(D1_PULL_AGAIN, &again, sizeof again, false), EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), 1);
    CHECK_EQ_U64(test, need_now().seconds, 1);
}

static void t_an_empty_missing_stream_posts_no_1(ctest_t *test) {
    CHECK(test, d1_sync_bench_reset() && d1_sync_bench_quiet() && preset_with(MISSING, 0));
    CHECK(test, d1_sync_bench_tick(0));
    CHECK_EQ_U64(test, d1_sync_bench_outputs(), 0);
    CHECK_EQ_U64(test, wake_now(), BENCH_FAR - 1);
    CHECK_EQ_I64(test, bench_mirror_step(MIRROR_TAG), EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), 1);
    CHECK_EQ_U64(test, need_now().seconds, 1);
}

static void t_an_outbound_change_posts_1(ctest_t *test) {
    CHECK(test, quiet_and_waiting());
    CHECK(test, d1_sync_bench_mirror(MIRROR_TAG, BENCH_NOW, BENCH_PARTY));
    CHECK_EQ_I64(test, bench_request_step(MIRROR_TAG, BENCH_CHANGE), EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), 1);
    CHECK_EQ_U64(test, need_now().seconds, 1);
}

static void t_started_posts_need(ctest_t *test) {
    CHECK(test, d1_sync_bench_reset() && d1_sync_bench_start() == EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), 1);
    CHECK(test, d1_sync_bench_quiet() && d1_sync_bench_start() == EVTEST_OK);
    CHECK_EQ_U64(test, wake_now(), 1);
}

static void t_unknown_time_wakes_in_60(ctest_t *test) {
    clockwake_need need;
    CHECK(test, quiet_and_waiting());
    need = d1_sync_need(d1_sync_bench_sync(), bench_venue(), INT64_MIN);
    CHECK_EQ_U64(test, need.seconds, 60);
}

static void t_the_probe_names_the_sync_selector_and_its_wake(ctest_t *test) {
    CHECK(test, strcmp(d1_sync_clock_probe.selector, "d1.sync") == 0);
    CHECK_EQ_U64(test, d1_sync_clock_probe.wake_offset, offsetof(d1_sync_sync, wake_s));
    CHECK(test, d1_sync_clock_probe.need == d1_sync_need_view);
}

CTEST_SUITE("d1_sync_wake", {"in_flight_posts_the_give_up_count", t_in_flight_posts_the_give_up_count},
            {"not_configured_posts_nothing", t_not_configured_posts_nothing},
            {"a_retry_gate_posts_its_rest", t_a_retry_gate_posts_its_rest},
            {"run_wanted_posts_1", t_run_wanted_posts_1},
            {"pull_again_posts_1", t_pull_again_posts_1},
            {"an_empty_missing_stream_posts_no_1", t_an_empty_missing_stream_posts_no_1},
            {"an_outbound_change_posts_1", t_an_outbound_change_posts_1},
            {"started_posts_need", t_started_posts_need},
            {"unknown_time_wakes_in_60", t_unknown_time_wakes_in_60},
            {"the_probe_names_the_sync_selector_and_its_wake", t_the_probe_names_the_sync_selector_and_its_wake})
