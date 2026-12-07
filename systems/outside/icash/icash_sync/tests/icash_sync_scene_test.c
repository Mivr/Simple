#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_sync/tests/icash_sync_bench.h"

enum { MARK = BENCH_NOON - 4 * 3600, WARM = BENCH_NOON + 100, HTTP_TOO_MANY = 429, FIRST_LIMIT_S = 200 };

static uint16_t limited_operation;
static uint16_t limited_after_s;
static uint32_t limited_times;
static uint32_t silent_calls;

static void put_done(icash_ended *ended, const icash_done *done) {
    memcpy(ended->done, done, sizeof ended->done);
}

static void answer_listing(const scene_call *call, icash_ended *ended) {
    const uint32_t ids[] = {7002, 7003};
    icash_done done = bench_done(ICASH_ANSWER_DATA, ICASH_DONE_END, 0);
    icash_queued queued = {.listing = ICASH_LISTING_COMPLETED, .count = 2};
    memcpy(queued.ids, ids, sizeof ids);
    if (call->operation == ICASH_OP_COMPLETED && call->arg.offset == 0 && call->at_utc < WARM) {
        icash_sync_scene_fold(&icash_queued_entry, &queued, call->at_utc);
    }
    if (call->operation == ICASH_OP_RECEIPT) done.status = MONEY_RECEIPT_COMPLETE;
    put_done(ended, &done);
}

static void answer_limited(const scene_call *call, icash_ended *ended) {
    icash_done done = bench_done(ICASH_ANSWER_HTTP_ERROR, 0, 0);
    if (call->operation != limited_operation || limited_times == 0) return;
    limited_times--;
    ended->outcome = OUTCALL_OUTCOME_LIMITED;
    ended->http_status = HTTP_TOO_MANY;
    ended->retry_after_s = limited_after_s;
    put_done(ended, &done);
}

static void answer_not_configured(const scene_call *call, icash_ended *ended) {
    icash_done done = bench_done(ICASH_ANSWER_NONE, 0, 0);
    (void)call;
    ended->note = ICASH_NOTE_NOT_CONFIGURED;
    ended->outcome = OUTCALL_OUTCOME_NOT_CONFIGURED;
    put_done(ended, &done);
}

static void answer_silently(const scene_call *call, icash_ended *ended) {
    (void)call;
    if (silent_calls == 0) return;
    silent_calls--;
    ended->call = 0;
}

static bool warm(void) {
    if (!icash_sync_scene_open()) return false;
    icash_sync_scene_run(BENCH_NOON, WARM, NULL);
    return icash_sync_scene_count() == 5;
}

static void t_a_cold_start_pulls_then_reads_from_the_mark(ctest_t *test) {
    const uint16_t order[] = {ICASH_OP_GROUPS,  ICASH_OP_ITEMS,   ICASH_OP_COMPLETED, ICASH_OP_RECEIPT,
                              ICASH_OP_RECEIPT, ICASH_OP_DELETED, ICASH_OP_OPEN};
    bool same = true;
    CHECK(test, icash_sync_scene_open() && bench_sales_taken(MARK));
    icash_sync_scene_run(BENCH_NOON, BENCH_NOON + 9, answer_listing);
    CHECK_EQ_U64(test, icash_sync_scene_count(), 7);
    for (uint32_t index = 0; index < 7; index++) same = scene_op_from(0, index) == order[index] && same;
    CHECK(test, same);
    CHECK_EQ_I64(test, icash_sync_scene_nth_from(0, 2)->arg.from_utc, MARK - ICASH_SYNC_OVERLAP_S);
    CHECK_EQ_U64(test, icash_sync_scene_nth_from(0, 3)->arg.item_id, 7002);
    CHECK_EQ_U64(test, icash_sync_scene_nth_from(0, 4)->arg.item_id, 7003);
    CHECK_EQ_U64(test, icash_sync_queue_len(icash_sync_scene_state()), 0);
    CHECK_EQ_U64(test, icash_sync_scene_state()->pulled, 1);
}

static void t_a_cold_start_without_a_mark_reads_from_configuration(ctest_t *test) {
    CHECK(test, icash_sync_scene_open());
    icash_sync_scene_run(BENCH_NOON, BENCH_NOON + 5, NULL);
    CHECK_EQ_U64(test, icash_sync_scene_count(), 5);
    CHECK_EQ_U64(test, scene_op_from(0, 2), ICASH_OP_COMPLETED);
    CHECK_EQ_I64(test, icash_sync_scene_nth_from(0, 2)->arg.from_utc, 0);
    CHECK_EQ_I64(test, icash_sync_scene_nth_from(0, 2)->arg.mark_utc, 0);
}

static void t_the_next_pass_sends_the_mark_once_the_queue_is_empty(ctest_t *test) {
    const scene_call *pass = NULL;
    CHECK(test, icash_sync_scene_open() && bench_sales_taken(MARK));
    icash_sync_scene_run(BENCH_NOON, BENCH_NOON + 1000, NULL);
    CHECK(test, icash_sync_scene_between(ICASH_OP_COMPLETED, BENCH_NOON, BENCH_NOON + 1000) >= 2);
    for (uint32_t index = 0; index < icash_sync_scene_count(); index++) {
        const scene_call *call = icash_sync_scene_nth_from(0, index);
        if (call->operation == ICASH_OP_COMPLETED && call->arg.mark_utc > 0 && pass == NULL) pass = call;
    }
    CHECK(test, pass != NULL);
    CHECK_EQ_I64(test, pass != NULL ? pass->arg.mark_utc : 0, BENCH_NOON + 2 - ICASH_SYNC_COMPLETE_LAG_S);
}

static void t_a_quiet_day_reads_receipts_every_fifteen_minutes(ctest_t *test) {
    CHECK(test, icash_sync_scene_open());
    icash_sync_scene_run(BENCH_NOON, BENCH_NOON + 2 * 3600, NULL);
    CHECK_EQ_U64(test, icash_sync_scene_between(ICASH_OP_COMPLETED, BENCH_NOON, BENCH_NOON + 2 * 3600), 8);
    CHECK_EQ_U64(test, icash_sync_scene_between(ICASH_OP_ITEMS, BENCH_NOON, BENCH_NOON + 2 * 3600), 12);
    CHECK_EQ_U64(test, scene_most_in_window(ICASH_SYNC_OPERATION_NONE, 1), 1);
}

static void t_a_running_night_reads_receipts_every_two_minutes(ctest_t *test) {
    CHECK(test, icash_sync_scene_open() && icash_sync_bench_cal_event(1, BENCH_EVENING, BENCH_EVENING + 7 * 3600, BENCH_CAL_PUBLISHED));
    icash_sync_scene_run(BENCH_EVENING, BENCH_EVENING + 2 * 3600, NULL);
    CHECK_EQ_U64(test, icash_sync_scene_between(ICASH_OP_COMPLETED, BENCH_EVENING, BENCH_EVENING + 2 * 3600), 60);
}

static void answer_with_sales(const scene_call *call, icash_ended *ended) {
    icash_done done = bench_done(ICASH_ANSWER_DATA, ICASH_DONE_END, 0);
    if (call->operation == ICASH_OP_COMPLETED && call->at_utc >= BENCH_EVENING + 300) done.newest_utc = call->at_utc - 60;
    put_done(ended, &done);
}

static void t_sales_alone_make_a_night_run_without_a_calendar_event(ctest_t *test) {
    CHECK(test, icash_sync_scene_open());
    icash_sync_scene_run(BENCH_EVENING, BENCH_EVENING + 3600, answer_with_sales);
    CHECK(test, icash_sync_scene_between(ICASH_OP_COMPLETED, BENCH_EVENING + 1800, BENCH_EVENING + 3600) >= 10);
}

static bool price_change(void) {
    return bench_pos_item(BENCH_KEY, BENCH_POS_ID) && bench_pos_change(BENCH_CHANGE, 1, BENCH_KEY, POS_CHANGE_UPDATE);
}

static void t_a_rate_limit_with_retry_after_waits_that_long(ctest_t *test) {
    CHECK(test, warm() && price_change());
    limited_operation = ICASH_OP_UPDATE;
    limited_after_s = FIRST_LIMIT_S;
    limited_times = 1;
    icash_sync_scene_run(WARM, WARM + 400, answer_limited);
    CHECK_EQ_U64(test, scene_op_from(WARM, 0), ICASH_OP_UPDATE);
    CHECK_EQ_U64(test, scene_op_from(WARM, 1), ICASH_OP_UPDATE);
    CHECK_EQ_I64(test, icash_sync_scene_nth_from(WARM, 1)->at_utc - icash_sync_scene_nth_from(WARM, 0)->at_utc, FIRST_LIMIT_S + 1);
    CHECK_EQ_U64(test, icash_sync_scene_state()->limited_streak, 0);
}

static void t_a_rate_limit_without_retry_after_waits_ten_seconds(ctest_t *test) {
    CHECK(test, warm() && price_change());
    limited_operation = ICASH_OP_UPDATE;
    limited_after_s = 0;
    limited_times = 1;
    icash_sync_scene_run(WARM, WARM + 100, answer_limited);
    CHECK_EQ_I64(test, icash_sync_scene_nth_from(WARM, 1)->at_utc - icash_sync_scene_nth_from(WARM, 0)->at_utc, ICASH_SYNC_LIMITED_BASE_S + 1);
    CHECK_EQ_U64(test, scene_op_from(WARM, 1), ICASH_OP_UPDATE);
}

static bool queue_two(void) {
    const uint32_t ids[] = {7101, 7102};
    icash_queued queued = {.listing = ICASH_LISTING_COMPLETED, .count = 2};
    memcpy(queued.ids, ids, sizeof ids);
    icash_sync_scene_fold(&icash_queued_entry, &queued, WARM);
    return icash_sync_queue_len(icash_sync_scene_state()) == 2;
}

static void t_a_rate_limited_detail_pauses_details_but_not_the_rest(ctest_t *test) {
    CHECK(test, warm() && icash_sync_bench_cal_event(1, BENCH_NOON, BENCH_NOON + 8 * 3600, BENCH_CAL_PUBLISHED));
    CHECK(test, queue_two());
    limited_operation = ICASH_OP_RECEIPT;
    limited_after_s = 0;
    limited_times = 1;
    icash_sync_scene_run(WARM, WARM + 3600, answer_limited);
    CHECK_EQ_U64(test, icash_sync_scene_between(ICASH_OP_RECEIPT, WARM, WARM + 3600), 1);
    CHECK(test, icash_sync_scene_between(ICASH_OP_COMPLETED, WARM + 120, WARM + 3600) >= 20);
    icash_sync_scene_run(WARM + 3600, WARM + 3800, answer_limited);
    CHECK_EQ_U64(test, icash_sync_scene_between(ICASH_OP_RECEIPT, WARM + 3600, WARM + 3800), 2);
    CHECK_EQ_U64(test, icash_sync_queue_len(icash_sync_scene_state()), 0);
}

static void t_missing_configuration_makes_no_call_and_retries_each_15_min(ctest_t *test) {
    sync_run_wanted wanted = {.adapter = SYNC_ADAPTER_ICASH};
    CHECK(test, icash_sync_scene_open());
    icash_sync_scene_run(BENCH_NOON, BENCH_NOON + 3600, answer_not_configured);
    CHECK_EQ_U64(test, icash_sync_scene_count(), 4);
    CHECK_EQ_U64(test, icash_sync_scene_state()->last_outcome, OUTCALL_OUTCOME_NOT_CONFIGURED);
    CHECK_EQ_I64(test, icash_sync_scene_state()->last_failure_utc, BENCH_NOON + 3 * (ICASH_SYNC_CONFIG_RETRY_S + 1));
    CHECK_EQ_I64(test, icash_sync_scene_state()->last_ok_utc, 0);
    icash_sync_scene_fold(&sync_run_wanted_entry, &wanted, BENCH_NOON + 3600);
    icash_sync_scene_tick(BENCH_NOON + 3600, 0, answer_not_configured);
    CHECK_EQ_U64(test, icash_sync_scene_count(), 5);
    icash_sync_scene_fold(&sync_run_wanted_entry, &wanted, BENCH_NOON + 3601);
    icash_sync_scene_run(BENCH_NOON + 3601, BENCH_NOON + 3610, NULL);
    CHECK(test, icash_sync_scene_count() >= 9);
    CHECK_EQ_U64(test, icash_sync_scene_state()->not_configured, 0);
}

static void t_a_storm_of_sync_now_is_one_request_and_one_call_per_second(ctest_t *test) {
    sync_run_wanted wanted = {.adapter = SYNC_ADAPTER_ICASH};
    CHECK(test, warm());
    for (int64_t now = WARM; now < WARM + 60; now++) {
        for (uint32_t storm = 0; storm < 5; storm++) icash_sync_scene_fold(&sync_run_wanted_entry, &wanted, now);
        icash_sync_scene_tick(now, 0, NULL);
    }
    CHECK_EQ_U64(test, scene_most_in_window(ICASH_SYNC_OPERATION_NONE, 1), 1);
    CHECK(test, icash_sync_scene_between(ICASH_SYNC_OPERATION_NONE, WARM, WARM + 60) <= 60);
}

static void t_a_call_never_answered_is_given_up_after_a_minute(ctest_t *test) {
    sync_run_wanted wanted = {.adapter = SYNC_ADAPTER_ICASH};
    CHECK(test, warm());
    icash_sync_scene_fold(&sync_run_wanted_entry, &wanted, WARM);
    silent_calls = 1;
    icash_sync_scene_tick(WARM, 0, answer_silently);
    CHECK(test, icash_sync_scene_state()->operation != ICASH_SYNC_OPERATION_NONE);
    icash_sync_scene_run(WARM + 1, WARM + ICASH_SYNC_GIVE_UP_S + 1, NULL);
    CHECK(test, icash_sync_scene_state()->operation != ICASH_SYNC_OPERATION_NONE);
    icash_sync_scene_tick(WARM + ICASH_SYNC_GIVE_UP_S + 1, 0, NULL);
    CHECK_EQ_U64(test, icash_sync_scene_state()->operation, ICASH_SYNC_OPERATION_NONE);
    CHECK_EQ_U64(test, icash_sync_scene_state()->last_outcome, OUTCALL_OUTCOME_TIMEOUT);
    CHECK_EQ_U64(test, icash_sync_scene_state()->left_s[ICASH_SYNC_COUNT_RETRY], ICASH_SYNC_RETRY_BASE_S);
}

CTEST_SUITE("icash_sync_scene",
            {"a_cold_start_pulls_then_reads_from_the_mark", t_a_cold_start_pulls_then_reads_from_the_mark},
            {"a_cold_start_without_a_mark_reads_from_configuration",
             t_a_cold_start_without_a_mark_reads_from_configuration},
            {"the_next_pass_sends_the_mark_once_the_queue_is_empty",
             t_the_next_pass_sends_the_mark_once_the_queue_is_empty},
            {"a_quiet_day_reads_receipts_every_fifteen_minutes", t_a_quiet_day_reads_receipts_every_fifteen_minutes},
            {"a_running_night_reads_receipts_every_two_minutes", t_a_running_night_reads_receipts_every_two_minutes},
            {"sales_alone_make_a_night_run_without_a_calendar_event",
             t_sales_alone_make_a_night_run_without_a_calendar_event},
            {"a_rate_limit_with_retry_after_waits_that_long", t_a_rate_limit_with_retry_after_waits_that_long},
            {"a_rate_limit_without_retry_after_waits_ten_seconds", t_a_rate_limit_without_retry_after_waits_ten_seconds},
            {"a_rate_limited_detail_pauses_details_but_not_the_rest",
             t_a_rate_limited_detail_pauses_details_but_not_the_rest},
            {"missing_configuration_makes_no_call_and_retries_each_15_min",
             t_missing_configuration_makes_no_call_and_retries_each_15_min},
            {"a_storm_of_sync_now_is_one_request_and_one_call_per_second",
             t_a_storm_of_sync_now_is_one_request_and_one_call_per_second},
            {"a_call_never_answered_is_given_up_after_a_minute", t_a_call_never_answered_is_given_up_after_a_minute})
