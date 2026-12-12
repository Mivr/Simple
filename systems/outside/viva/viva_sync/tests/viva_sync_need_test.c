#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/viva/viva_sync/tests/viva_sync_bench.h"

enum { FAR = 1000000, HOUR = 3600, DAY = 86400, OFFSET = 7200, SETTLE = 21600 };

static viva_sync_sync image;

static uint32_t need_now(bool time_known) {
    viva_sync_world world = {.money = viva_sync_bench_money(), .venue = viva_sync_bench_venue(), .now_utc = bench_now()};
    return viva_sync_need_s(viva_sync_bench_sync(), &world, time_known);
}

static bool quiet_image(void) {
    if (!viva_sync_bench_reset()) return false;
    image = *viva_sync_bench_sync();
    for (uint32_t count = VIVA_SYNC_COUNT_WALLETS; count < VIVA_SYNC_COUNTS; count++) image.left_s[count] = FAR;
    return true;
}

static bool acts_first_at(uint32_t need) {
    return need > 1u && bench_picked_in(need - 1u) == VIVA_OP_NONE && bench_picked_in(need) != VIVA_OP_NONE;
}

static void t_need_is_one_for_a_fresh_mark(ctest_t *test) {
    CHECK(test, quiet_image());
    image.left_s[VIVA_SYNC_COUNT_RETRY] = 500;
    image.left_s[VIVA_SYNC_COUNT_WALLETS] = 0;
    image.fresh = 1u << VIVA_SYNC_COUNT_RETRY;
    CHECK(test, viva_sync_bench_preset(&image));
    CHECK_EQ_U64(test, need_now(true), 1);
    image.fresh = VIVA_SYNC_FRESH_AGE;
    CHECK(test, viva_sync_bench_preset(&image));
    CHECK_EQ_U64(test, need_now(true), 1);
    image.fresh = 0;
    CHECK(test, viva_sync_bench_preset(&image));
    CHECK_EQ_U64(test, need_now(true), 500);
}

static void t_need_is_one_for_a_continuation(ctest_t *test) {
    CHECK(test, quiet_image());
    image.pass_active = 1;
    image.pass_cursor_utc = BENCH_NOON;
    image.pass_to_utc = BENCH_NOON + HOUR;
    CHECK(test, viva_sync_bench_preset(&image));
    CHECK_EQ_U64(test, need_now(true), 1);
    CHECK_EQ_U64(test, bench_picked_in(1), VIVA_OP_SALES);
    image.pass_active = 0;
    image.account_active = 1;
    image.account_page = 2;
    CHECK(test, viva_sync_bench_preset(&image));
    CHECK_EQ_U64(test, need_now(true), 1);
    CHECK_EQ_U64(test, bench_picked_in(1), VIVA_OP_ACCOUNT_TXNS);
    image.left_s[VIVA_SYNC_COUNT_SPACING] = 2;
    CHECK(test, viva_sync_bench_preset(&image));
    CHECK_EQ_U64(test, need_now(true), 2);
    CHECK(test, acts_first_at(2));
}

static void t_need_is_the_give_up_count_while_a_call_is_in_flight(ctest_t *test) {
    CHECK(test, viva_sync_bench_reset() && bench_call(VIVA_OP_WALLETS) && bench_tick(0));
    CHECK_EQ_U64(test, need_now(true), VIVA_SYNC_GIVE_UP_S - 1u);
    CHECK_EQ_U64(test, need_now(false), VIVA_SYNC_GIVE_UP_S - 1u);
    image = *viva_sync_bench_sync();
    image.left_s[VIVA_SYNC_COUNT_CALL] = 0;
    CHECK(test, viva_sync_bench_preset(&image));
    CHECK_EQ_U64(test, need_now(true), 1);
    CHECK_EQ_I64(test, viva_sync_bench_tick_deliver(0), EVTEST_OK);
    CHECK_EQ_U64(test, bench_output_kind(0), VIVA_ENDED);
}

static void t_need_is_none_without_reads_or_a_free_call(ctest_t *test) {
    viva_sync_world bare = {.money = NULL, .venue = NULL, .now_utc = BENCH_EVENING};
    CHECK(test, viva_sync_bench_reset());
    CHECK_EQ_U64(test, viva_sync_need_s(viva_sync_bench_sync(), NULL, true), VIVA_SYNC_NEED_NONE);
    CHECK_EQ_U64(test, viva_sync_need_s(viva_sync_bench_sync(), &bare, true), VIVA_SYNC_NEED_NONE);
    CHECK_EQ_U64(test, viva_sync_need_s(NULL, &bare, true), VIVA_SYNC_NEED_NONE);
    image = *viva_sync_bench_sync();
    for (uint32_t slot = 0; slot < VIVA_SYNC_ASKED_CAP; slot++) image.asked[slot].used = 1;
    CHECK(test, viva_sync_bench_preset(&image));
    CHECK_EQ_U64(test, need_now(true), VIVA_SYNC_NEED_NONE);
    CHECK_EQ_U64(test, bench_picked_in(FAR), VIVA_OP_NONE);
}

static void t_need_is_sixty_while_the_time_is_unknown(ctest_t *test) {
    CHECK(test, quiet_image() && viva_sync_bench_preset(&image));
    CHECK_EQ_U64(test, need_now(false), VIVA_SYNC_UNKNOWN_TIME_WAIT_S);
    viva_sync_bench_at(0);
    CHECK_EQ_U64(test, need_now(true), VIVA_SYNC_UNKNOWN_TIME_WAIT_S);
}

static void t_need_is_at_most_an_hour_for_a_data_time(ctest_t *test) {
    int64_t mark = BENCH_NOON - DAY;
    int64_t settled = eutime_night_start_utc(eutime_night(mark, OFFSET) + 1, OFFSET) + SETTLE;
    CHECK(test, quiet_image() && viva_sync_bench_preset(&image) && bench_mark(mark));
    viva_sync_bench_at(settled - 5 * HOUR);
    CHECK_EQ_U64(test, need_now(true), VIVA_SYNC_DATA_WAIT_MAX_S);
    CHECK_EQ_U64(test, bench_picked_in(VIVA_SYNC_DATA_WAIT_MAX_S), VIVA_OP_NONE);
    viva_sync_bench_at(settled - 500);
    CHECK_EQ_U64(test, need_now(true), 500);
    CHECK(test, acts_first_at(500));
    CHECK_EQ_U64(test, bench_picked_in(500), VIVA_OP_SALES);
}

static void t_need_waits_for_the_retry_and_spacing_gates(ctest_t *test) {
    CHECK(test, viva_sync_bench_reset());
    image = *viva_sync_bench_sync();
    image.left_s[VIVA_SYNC_COUNT_RETRY] = 300;
    image.left_s[VIVA_SYNC_COUNT_SPACING] = 2;
    CHECK(test, viva_sync_bench_preset(&image));
    CHECK_EQ_U64(test, need_now(true), 300);
    CHECK(test, acts_first_at(300));
    image.left_s[VIVA_SYNC_COUNT_RETRY] = 0;
    CHECK(test, viva_sync_bench_preset(&image));
    CHECK_EQ_U64(test, need_now(true), 2);
    CHECK(test, acts_first_at(2));
}

static void t_need_waits_for_the_config_count_when_not_configured(ctest_t *test) {
    CHECK(test, viva_sync_bench_reset());
    image = *viva_sync_bench_sync();
    image.left_s[VIVA_SYNC_COUNT_CONFIG] = VIVA_SYNC_CONFIG_RETRY_S;
    CHECK(test, viva_sync_bench_preset(&image));
    CHECK_EQ_U64(test, need_now(true), 1);
    image.not_configured = 1;
    CHECK(test, viva_sync_bench_preset(&image));
    CHECK_EQ_U64(test, need_now(true), VIVA_SYNC_CONFIG_RETRY_S);
    CHECK(test, acts_first_at(VIVA_SYNC_CONFIG_RETRY_S));
}

static void t_need_waits_for_the_soonest_list_pass_or_account(ctest_t *test) {
    CHECK(test, quiet_image());
    image.left_s[VIVA_SYNC_COUNT_WALLETS] = 70;
    image.left_s[VIVA_SYNC_COUNT_BENEFICIARIES] = 50;
    image.left_s[VIVA_SYNC_COUNT_ACCOUNT] = 90;
    image.left_s[VIVA_SYNC_COUNT_PASS_IDLE] = 200;
    CHECK(test, viva_sync_bench_preset(&image));
    CHECK_EQ_U64(test, need_now(true), 50);
    CHECK(test, acts_first_at(50));
    image.left_s[VIVA_SYNC_COUNT_WALLETS] = image.left_s[VIVA_SYNC_COUNT_BENEFICIARIES] = FAR;
    image.account_off = 1;
    image.left_s[VIVA_SYNC_COUNT_ACCOUNT_OFF] = 400;
    CHECK(test, viva_sync_bench_preset(&image));
    CHECK_EQ_U64(test, need_now(true), 200);
    CHECK_EQ_U64(test, bench_picked_in(200), VIVA_OP_SALES);
    image.left_s[VIVA_SYNC_COUNT_PASS_IDLE] = FAR;
    CHECK(test, viva_sync_bench_preset(&image));
    CHECK_EQ_U64(test, need_now(true), 400);
    CHECK(test, acts_first_at(400));
}

static void t_without_account_keys_the_account_count_wakes_nothing(ctest_t *test) {
    CHECK(test, quiet_image());
    image.left_s[VIVA_SYNC_COUNT_ACCOUNT] = 0;
    image.left_s[VIVA_SYNC_COUNT_PASS_IDLE] = 200;
    image.account_wanted = 1;
    image.account_active = 1;
    image.account_keys = 0;
    CHECK(test, viva_sync_bench_preset(&image));
    CHECK_EQ_U64(test, need_now(true), 200);
    CHECK_EQ_U64(test, bench_picked_in(199), VIVA_OP_NONE);
    image.account_keys = 1;
    CHECK(test, viva_sync_bench_preset(&image));
    CHECK_EQ_U64(test, need_now(true), 1);
}

static void t_need_waits_for_the_pass_period_running_or_idle(ctest_t *test) {
    CHECK(test, quiet_image());
    image.left_s[VIVA_SYNC_COUNT_PASS_RUNNING] = 100;
    image.left_s[VIVA_SYNC_COUNT_PASS_IDLE] = 1000;
    CHECK(test, viva_sync_bench_preset(&image) && bench_mark(BENCH_EVENING - HOUR));
    CHECK_EQ_U64(test, need_now(true), 1000);
    CHECK(test, acts_first_at(1000));
    CHECK(test, viva_sync_bench_sale(1, BENCH_EVENING - 60));
    CHECK_EQ_U64(test, need_now(true), 100);
    CHECK(test, acts_first_at(100));
    image.left_s[VIVA_SYNC_COUNT_PASS_IDLE] = 40;
    CHECK(test, viva_sync_bench_preset(&image));
    CHECK_EQ_U64(test, need_now(true), 40);
}

static void t_need_wakes_for_an_event_about_to_open(ctest_t *test) {
    CHECK(test, quiet_image());
    image.left_s[VIVA_SYNC_COUNT_PASS_RUNNING] = 100;
    image.left_s[VIVA_SYNC_COUNT_PASS_IDLE] = 3000;
    CHECK(test, viva_sync_bench_preset(&image) && bench_mark(BENCH_EVENING - HOUR));
    CHECK(test, bench_cal_event(1, BENCH_EVENING + HOUR + 900, BENCH_EVENING + 7 * HOUR, BENCH_CAL_PUBLISHED));
    CHECK_EQ_U64(test, need_now(true), 900);
    CHECK(test, acts_first_at(900));
}

CTEST_SUITE("viva_sync_need",
            {"need_is_one_for_a_fresh_mark", t_need_is_one_for_a_fresh_mark},
            {"need_is_one_for_a_continuation", t_need_is_one_for_a_continuation},
            {"need_is_the_give_up_count_while_a_call_is_in_flight",
             t_need_is_the_give_up_count_while_a_call_is_in_flight},
            {"need_is_none_without_reads_or_a_free_call", t_need_is_none_without_reads_or_a_free_call},
            {"need_is_sixty_while_the_time_is_unknown", t_need_is_sixty_while_the_time_is_unknown},
            {"need_is_at_most_an_hour_for_a_data_time", t_need_is_at_most_an_hour_for_a_data_time},
            {"need_waits_for_the_retry_and_spacing_gates", t_need_waits_for_the_retry_and_spacing_gates},
            {"need_waits_for_the_config_count_when_not_configured",
             t_need_waits_for_the_config_count_when_not_configured},
            {"need_waits_for_the_soonest_list_pass_or_account", t_need_waits_for_the_soonest_list_pass_or_account},
            {"without_account_keys_the_account_count_wakes_nothing",
             t_without_account_keys_the_account_count_wakes_nothing},
            {"need_waits_for_the_pass_period_running_or_idle", t_need_waits_for_the_pass_period_running_or_idle},
            {"need_wakes_for_an_event_about_to_open", t_need_wakes_for_an_event_about_to_open})
