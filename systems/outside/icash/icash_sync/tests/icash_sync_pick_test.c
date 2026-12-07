#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_sync/tests/icash_sync_bench.h"

static icash_sync_sync image;
static icash_started chosen;
static icash_arg picked;

static void fresh(void) {
    memset(&image, 0, sizeof image);
}

static bool pick_with(const icash_sync_world *world, uint32_t step_s) {
    icash_sync_clock clock = {.now_utc = icash_sync_bench_now(), .step_s = step_s};
    memset(&chosen, 0, sizeof chosen);
    memset(&picked, 0, sizeof picked);
    if (!icash_sync_pick(&image, world, &clock, &chosen)) return false;
    memcpy(&picked, chosen.arg, sizeof picked);
    return true;
}

static bool pick_after(uint32_t step_s) {
    icash_sync_world world = {.money = bench_money(), .venue = icash_sync_bench_venue()};
    return pick_with(&world, step_s);
}

static uint16_t op_after(uint32_t step_s) {
    return pick_after(step_s) ? chosen.operation : (uint16_t)ICASH_SYNC_OPERATION_NONE;
}

static void quiet(void) {
    image.left_s[ICASH_SYNC_COUNT_PULL] = BENCH_LONG;
    image.left_s[ICASH_SYNC_COUNT_PASS_RUNNING] = BENCH_LONG;
    image.left_s[ICASH_SYNC_COUNT_PASS_IDLE] = BENCH_LONG;
    image.left_s[ICASH_SYNC_COUNT_DELETED] = BENCH_LONG;
    image.left_s[ICASH_SYNC_COUNT_OPEN] = BENCH_LONG;
    image.pulled = 1;
}

static void queue_one(uint32_t receipt) {
    image.queue[(image.queue_head + image.queue_len) % ICASH_SYNC_QUEUE_CAP] = receipt;
    image.queue_len++;
}

static void everything_running(void) {
    fresh();
    quiet();
    queue_one(777);
    image.pull_active = 1;
    image.pull_phase = ICASH_SYNC_PHASE_ITEMS;
    image.pull_offset = 100;
    image.pass_active = 1;
    image.pass_offset = 200;
    image.deleted_active = 1;
    image.open_active = 1;
    image.pull_wanted = 1;
    image.pass_wanted = 1;
    image.deleted_wanted = 1;
    image.open_wanted = 1;
}

static void t_the_rows_apply_in_priority_order(ctest_t *test) {
    CHECK(test, bench_reset() && bench_pos_change(BENCH_CHANGE, BENCH_REV, BENCH_KEY, POS_CHANGE_ADD));
    everything_running();
    CHECK_EQ_U64(test, op_after(1), ICASH_OP_ITEMS);
    CHECK_EQ_U64(test, picked.offset, 100);
    image.pull_active = 0;
    CHECK_EQ_U64(test, op_after(1), ICASH_OP_ADD);
    CHECK(test, bench_pos_change_failed(BENCH_CHANGE));
    CHECK_EQ_U64(test, op_after(1), ICASH_OP_COMPLETED);
    CHECK_EQ_U64(test, picked.offset, 200);
    image.pass_active = 0;
    CHECK_EQ_U64(test, op_after(1), ICASH_OP_DELETED);
    image.deleted_active = 0;
    CHECK_EQ_U64(test, op_after(1), ICASH_OP_OPEN);
    image.open_active = 0;
    CHECK_EQ_U64(test, op_after(1), ICASH_OP_RECEIPT);
    CHECK_EQ_U64(test, picked.item_id, 777);
    image.queue_len = 0;
    CHECK_EQ_U64(test, op_after(1), ICASH_OP_GROUPS);
    CHECK_EQ_U64(test, picked.offset, 0);
    image.pull_wanted = 0;
    CHECK_EQ_U64(test, op_after(1), ICASH_OP_COMPLETED);
    image.pass_wanted = 0;
    CHECK_EQ_U64(test, op_after(1), ICASH_OP_DELETED);
    image.deleted_wanted = 0;
    CHECK_EQ_U64(test, op_after(1), ICASH_OP_OPEN);
    image.open_wanted = 0;
    CHECK_EQ_U64(test, op_after(1), ICASH_SYNC_OPERATION_NONE);
}

static void t_a_pick_numbers_the_next_call_and_carries_the_time(ctest_t *test) {
    CHECK(test, bench_reset());
    everything_running();
    image.call = 41;
    CHECK(test, pick_after(1));
    CHECK_EQ_U64(test, chosen.call, 42);
    CHECK_EQ_I64(test, picked.now_utc, BENCH_EVENING);
    image.call = UINT32_MAX;
    CHECK(test, pick_after(1));
    CHECK_EQ_U64(test, chosen.call, 1);
}

static void t_a_running_pull_continues_with_its_cursor_and_flags(ctest_t *test) {
    CHECK(test, bench_reset());
    fresh();
    image.pull_active = 1;
    image.pull_phase = ICASH_SYNC_PHASE_ITEMS;
    image.pull_offset = 200;
    image.pull_prev = 5123;
    image.pull_count = 198;
    image.pull_unsorted = 1;
    image.sort_off = 1;
    CHECK_EQ_U64(test, op_after(1), ICASH_OP_ITEMS);
    CHECK_EQ_U64(test, picked.prev_id, 5123);
    CHECK_EQ_U64(test, picked.count, 198);
    CHECK_EQ_U64(test, picked.flags, ICASH_ARG_SORT_OFF | ICASH_ARG_UNSORTED);
    image.pull_phase = ICASH_SYNC_PHASE_GROUPS;
    CHECK_EQ_U64(test, op_after(1), ICASH_OP_GROUPS);
    CHECK_EQ_U64(test, picked.flags, ICASH_ARG_UNSORTED);
}

static void t_no_push_goes_out_before_a_first_pull_or_after_a_lost_add(ctest_t *test) {
    CHECK(test, bench_reset() && bench_pos_change(BENCH_CHANGE, BENCH_REV, BENCH_KEY, POS_CHANGE_ADD));
    fresh();
    CHECK_EQ_U64(test, op_after(1), ICASH_OP_GROUPS);
    CHECK_EQ_U64(test, picked.offset, 0);
    image.pulled = 1;
    image.left_s[ICASH_SYNC_COUNT_PULL] = ICASH_SYNC_CATALOG_S;
    CHECK_EQ_U64(test, op_after(1), ICASH_OP_ADD);
    CHECK_EQ_U64(test, picked.item_id, BENCH_CHANGE);
    CHECK_EQ_U64(test, picked.rev, BENCH_REV);
    image.pull_before_push = 1;
    CHECK_EQ_U64(test, op_after(1), ICASH_OP_GROUPS);
}

static void t_a_change_of_an_item_on_the_pos_is_an_update(ctest_t *test) {
    CHECK(test, bench_reset() && bench_pos_item(BENCH_KEY, BENCH_POS_ID));
    CHECK(test, bench_pos_change(BENCH_CHANGE, BENCH_REV, BENCH_KEY, POS_CHANGE_UPDATE));
    fresh();
    image.pulled = 1;
    CHECK_EQ_U64(test, op_after(1), ICASH_OP_UPDATE);
    CHECK_EQ_U64(test, picked.item_id, BENCH_CHANGE);
}

static void t_no_push_runs_inside_a_pull(ctest_t *test) {
    CHECK(test, bench_reset() && bench_pos_change(BENCH_CHANGE, BENCH_REV, BENCH_KEY, POS_CHANGE_ADD));
    fresh();
    image.pulled = 1;
    image.pull_active = 1;
    image.pull_phase = ICASH_SYNC_PHASE_ITEMS;
    image.pull_offset = 100;
    CHECK_EQ_U64(test, op_after(1), ICASH_OP_ITEMS);
    CHECK_EQ_U64(test, picked.offset, 100);
}

static void t_calls_start_only_in_ticks_of_known_time(ctest_t *test) {
    CHECK(test, bench_reset());
    fresh();
    icash_sync_bench_at(0);
    CHECK(test, !pick_after(1));
    icash_sync_bench_at(-5);
    CHECK(test, !pick_after(1));
    icash_sync_bench_at(BENCH_EVENING - 6);
    CHECK(test, pick_after(1));
    icash_sync_bench_at(BENCH_EVENING + 1);
    CHECK(test, pick_after(1));
}

static void t_nothing_starts_while_a_call_is_in_flight(ctest_t *test) {
    icash_arg arg = bench_arg(BENCH_NOON, 0);
    CHECK(test, bench_reset() && bench_in_flight(ICASH_OP_DELETED, &arg));
    image = *bench_sync();
    CHECK(test, !pick_after(1));
    CHECK(test, !pick_after(BENCH_LONG));
}

static void t_a_back_off_holds_every_call_until_its_end(ctest_t *test) {
    CHECK(test, bench_reset());
    fresh();
    image.left_s[ICASH_SYNC_COUNT_RETRY] = 60;
    CHECK(test, !pick_after(59));
    CHECK(test, pick_after(60));
}

static void t_a_missing_configuration_is_tried_again_after_fifteen_min(ctest_t *test) {
    CHECK(test, bench_reset());
    fresh();
    image.not_configured = 1;
    image.config_set = 1;
    image.left_s[ICASH_SYNC_COUNT_CONFIG] = ICASH_SYNC_CONFIG_RETRY_S;
    CHECK(test, !pick_after(ICASH_SYNC_CONFIG_RETRY_S - 1));
    CHECK(test, pick_after(ICASH_SYNC_CONFIG_RETRY_S));
    CHECK(test, bench_preset(&image) && icash_sync_bench_run_wanted(SYNC_ADAPTER_ICASH));
    image = *bench_sync();
    CHECK(test, pick_after(1));
}

static void t_details_wait_for_a_pause_and_the_hourly_budget(ctest_t *test) {
    CHECK(test, bench_reset());
    fresh();
    quiet();
    queue_one(31);
    image.left_s[ICASH_SYNC_COUNT_PAUSE] = 10;
    CHECK_EQ_U64(test, op_after(1), ICASH_SYNC_OPERATION_NONE);
    image.left_s[ICASH_SYNC_COUNT_PAUSE] = 0;
    image.detail_window_utc = BENCH_EVENING - 100;
    image.detail_calls = ICASH_SYNC_DETAIL_BUDGET - 1u;
    CHECK_EQ_U64(test, op_after(1), ICASH_OP_RECEIPT);
    image.detail_calls = ICASH_SYNC_DETAIL_BUDGET;
    CHECK_EQ_U64(test, op_after(1), ICASH_SYNC_OPERATION_NONE);
    icash_sync_bench_at(BENCH_EVENING - 100 + ICASH_SYNC_DETAIL_WINDOW_S - 1);
    CHECK_EQ_U64(test, op_after(1), ICASH_SYNC_OPERATION_NONE);
    icash_sync_bench_at(BENCH_EVENING - 100 + ICASH_SYNC_DETAIL_WINDOW_S);
    CHECK_EQ_U64(test, op_after(1), ICASH_OP_RECEIPT);
}

static void t_the_catalog_is_pulled_every_ten_minutes(ctest_t *test) {
    CHECK(test, bench_reset());
    fresh();
    quiet();
    image.left_s[ICASH_SYNC_COUNT_PULL] = ICASH_SYNC_CATALOG_S;
    CHECK_EQ_U64(test, op_after(ICASH_SYNC_CATALOG_S - 1), ICASH_SYNC_OPERATION_NONE);
    CHECK_EQ_U64(test, op_after(ICASH_SYNC_CATALOG_S), ICASH_OP_GROUPS);
}

static void t_receipts_are_read_every_fifteen_minutes_on_a_quiet_day(ctest_t *test) {
    CHECK(test, bench_reset());
    icash_sync_bench_at(BENCH_NOON);
    fresh();
    quiet();
    image.left_s[ICASH_SYNC_COUNT_PASS_RUNNING] = ICASH_SYNC_RECEIPTS_RUNNING_S;
    image.left_s[ICASH_SYNC_COUNT_PASS_IDLE] = ICASH_SYNC_RECEIPTS_IDLE_S;
    CHECK_EQ_U64(test, op_after(ICASH_SYNC_RECEIPTS_RUNNING_S), ICASH_SYNC_OPERATION_NONE);
    CHECK_EQ_U64(test, op_after(ICASH_SYNC_RECEIPTS_IDLE_S - 1), ICASH_SYNC_OPERATION_NONE);
    CHECK_EQ_U64(test, op_after(ICASH_SYNC_RECEIPTS_IDLE_S), ICASH_OP_COMPLETED);
}

static void t_receipts_are_read_every_two_minutes_on_a_running_night(ctest_t *test) {
    CHECK(test, bench_reset());
    CHECK(test, icash_sync_bench_cal_event(1, BENCH_EVENING, BENCH_EVENING + 6 * 3600, BENCH_CAL_PUBLISHED));
    icash_sync_bench_at(BENCH_EVENING + 1);
    fresh();
    quiet();
    image.left_s[ICASH_SYNC_COUNT_PASS_RUNNING] = ICASH_SYNC_RECEIPTS_RUNNING_S;
    image.left_s[ICASH_SYNC_COUNT_PASS_IDLE] = ICASH_SYNC_RECEIPTS_IDLE_S;
    CHECK_EQ_U64(test, op_after(ICASH_SYNC_RECEIPTS_RUNNING_S - 1), ICASH_SYNC_OPERATION_NONE);
    CHECK_EQ_U64(test, op_after(ICASH_SYNC_RECEIPTS_RUNNING_S), ICASH_OP_COMPLETED);
}

static void t_a_pass_starts_from_the_mark_minus_the_overlap(ctest_t *test) {
    icash_sync_world blind = {.money = NULL, .venue = NULL};
    CHECK(test, bench_reset());
    fresh();
    quiet();
    image.pass_wanted = 1;
    CHECK_EQ_U64(test, op_after(1), ICASH_OP_COMPLETED);
    CHECK_EQ_I64(test, picked.from_utc, 0);
    CHECK(test, bench_sales_taken(BENCH_NOON));
    CHECK_EQ_U64(test, op_after(1), ICASH_OP_COMPLETED);
    CHECK_EQ_I64(test, picked.from_utc, BENCH_NOON - ICASH_SYNC_OVERLAP_S);
    CHECK(test, pick_with(&blind, 1));
    CHECK_EQ_I64(test, picked.from_utc, 0);
}

static void t_a_mark_goes_out_only_with_an_empty_queue(ctest_t *test) {
    CHECK(test, bench_reset());
    fresh();
    quiet();
    image.pass_wanted = 1;
    image.mark_utc = BENCH_NOON;
    CHECK_EQ_U64(test, op_after(1), ICASH_OP_COMPLETED);
    CHECK_EQ_I64(test, picked.mark_utc, BENCH_NOON);
    queue_one(55);
    image.left_s[ICASH_SYNC_COUNT_PAUSE] = 100;
    CHECK_EQ_U64(test, op_after(1), ICASH_OP_COMPLETED);
    CHECK_EQ_I64(test, picked.mark_utc, 0);
}

static void t_the_side_passes_read_the_last_day_and_the_open_list(ctest_t *test) {
    CHECK(test, bench_reset());
    fresh();
    quiet();
    image.deleted_wanted = 1;
    CHECK_EQ_U64(test, op_after(1), ICASH_OP_DELETED);
    CHECK_EQ_I64(test, picked.from_utc, BENCH_EVENING - ICASH_SYNC_DELETED_WINDOW_S);
    image.deleted_wanted = 0;
    image.left_s[ICASH_SYNC_COUNT_PULL] = ICASH_SYNC_CATALOG_S;
    image.left_s[ICASH_SYNC_COUNT_DELETED] = ICASH_SYNC_SIDE_PASS_S;
    CHECK_EQ_U64(test, op_after(ICASH_SYNC_SIDE_PASS_S), ICASH_OP_GROUPS);
    image.left_s[ICASH_SYNC_COUNT_PULL] = BENCH_LONG;
    CHECK_EQ_U64(test, op_after(ICASH_SYNC_SIDE_PASS_S), ICASH_OP_DELETED);
    image.left_s[ICASH_SYNC_COUNT_DELETED] = BENCH_LONG;
    image.left_s[ICASH_SYNC_COUNT_OPEN] = ICASH_SYNC_SIDE_PASS_S;
    CHECK_EQ_U64(test, op_after(ICASH_SYNC_SIDE_PASS_S), ICASH_OP_OPEN);
    CHECK_EQ_U64(test, picked.offset, 0);
}

static void t_null_arguments(ctest_t *test) {
    icash_sync_world blind = {.money = NULL, .venue = NULL};
    icash_sync_clock clock = {.now_utc = BENCH_EVENING, .step_s = 1};
    icash_sync_world world = {.money = bench_money(), .venue = icash_sync_bench_venue()};
    CHECK(test, bench_reset() && bench_pos_change(BENCH_CHANGE, BENCH_REV, BENCH_KEY, POS_CHANGE_ADD));
    fresh();
    image.pulled = 1;
    CHECK(test, !icash_sync_pick(NULL, &world, &clock, &chosen));
    CHECK(test, !icash_sync_pick(&image, NULL, &clock, &chosen));
    CHECK(test, !icash_sync_pick(&image, &world, NULL, &chosen));
    CHECK(test, !icash_sync_pick(&image, &world, &clock, NULL));
    CHECK(test, pick_with(&blind, 1));
    CHECK_EQ_U64(test, chosen.operation, ICASH_OP_GROUPS);
}

CTEST_SUITE("icash_sync_pick",
            {"the_rows_apply_in_priority_order", t_the_rows_apply_in_priority_order},
            {"a_pick_numbers_the_next_call_and_carries_the_time", t_a_pick_numbers_the_next_call_and_carries_the_time},
            {"a_running_pull_continues_with_its_cursor_and_flags", t_a_running_pull_continues_with_its_cursor_and_flags},
            {"no_push_goes_out_before_a_first_pull_or_after_a_lost_add",
             t_no_push_goes_out_before_a_first_pull_or_after_a_lost_add},
            {"a_change_of_an_item_on_the_pos_is_an_update", t_a_change_of_an_item_on_the_pos_is_an_update},
            {"no_push_runs_inside_a_pull", t_no_push_runs_inside_a_pull},
            {"calls_start_only_in_ticks_of_known_time", t_calls_start_only_in_ticks_of_known_time},
            {"nothing_starts_while_a_call_is_in_flight", t_nothing_starts_while_a_call_is_in_flight},
            {"a_back_off_holds_every_call_until_its_end", t_a_back_off_holds_every_call_until_its_end},
            {"a_missing_configuration_is_tried_again_after_fifteen_min",
             t_a_missing_configuration_is_tried_again_after_fifteen_min},
            {"details_wait_for_a_pause_and_the_hourly_budget", t_details_wait_for_a_pause_and_the_hourly_budget},
            {"the_catalog_is_pulled_every_ten_minutes", t_the_catalog_is_pulled_every_ten_minutes},
            {"receipts_are_read_every_fifteen_minutes_on_a_quiet_day",
             t_receipts_are_read_every_fifteen_minutes_on_a_quiet_day},
            {"receipts_are_read_every_two_minutes_on_a_running_night",
             t_receipts_are_read_every_two_minutes_on_a_running_night},
            {"a_pass_starts_from_the_mark_minus_the_overlap", t_a_pass_starts_from_the_mark_minus_the_overlap},
            {"a_mark_goes_out_only_with_an_empty_queue", t_a_mark_goes_out_only_with_an_empty_queue},
            {"the_side_passes_read_the_last_day_and_the_open_list", t_the_side_passes_read_the_last_day_and_the_open_list},
            {"null_arguments", t_null_arguments})
