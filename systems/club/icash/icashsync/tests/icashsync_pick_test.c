#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/icash/icashsync/tests/syncfx.h"

static icash_started_t g_pick;

static icash_slice_t *sync_slice(void) {
    return &sfx_world.sync;
}

static bool pick_at(int64_t now) {
    memset(&g_pick, 0, sizeof g_pick);
    return icash_pick(&sfx_world.sync, &sfx_world.pos, &sfx_world.sales, &sfx_world.cal, now, &g_pick);
}

static uint16_t op_at(int64_t now) {
    return pick_at(now) ? g_pick.op : ICASH_OP_NONE;
}

static void queue_one(uint32_t receipt) {
    ev_t queued = sfx_queued(ICASH_PASS_COMPLETED, &receipt, 1, 0);
    sfx_fold(&queued);
}

static void everything_running(void) {
    icash_slice_t *s = sync_slice();
    sfx_reset();
    sfx_quiet(SFX_EVENING);
    sfx_pos_change(SFX_CHANGE, SFX_REV, SFX_KEY, POS_CHANGE_ADD);
    queue_one(777);
    s->pull_active = 1;
    s->pull_phase = ICASH_PHASE_ITEMS;
    s->pull_offset = 100;
    s->pass_active = 1;
    s->pass_offset = 200;
    s->deleted_active = 1;
    s->open_active = 1;
    s->pull_wanted = 1;
    s->pass_wanted = 1;
    s->deleted_wanted = 1;
    s->open_wanted = 1;
}

static void t_the_rows_apply_in_priority_order(ctest_t *t) {
    icash_slice_t *s = sync_slice();
    everything_running();
    CHECK_EQ_U64(t, op_at(SFX_EVENING), ICASH_OP_ITEMS);
    CHECK_EQ_U64(t, g_pick.arg.offset, 100);
    s->pull_active = 0;
    CHECK_EQ_U64(t, op_at(SFX_EVENING), ICASH_OP_ADD);
    sfx_pos_change_failed(SFX_CHANGE);
    CHECK_EQ_U64(t, op_at(SFX_EVENING), ICASH_OP_COMPLETED);
    CHECK_EQ_U64(t, g_pick.arg.offset, 200);
    s->pass_active = 0;
    CHECK_EQ_U64(t, op_at(SFX_EVENING), ICASH_OP_DELETED);
    s->deleted_active = 0;
    CHECK_EQ_U64(t, op_at(SFX_EVENING), ICASH_OP_OPEN);
    s->open_active = 0;
    CHECK_EQ_U64(t, op_at(SFX_EVENING), ICASH_OP_RECEIPT);
    CHECK_EQ_U64(t, g_pick.arg.id, 777);
    s->queue_len = 0;
    CHECK_EQ_U64(t, op_at(SFX_EVENING), ICASH_OP_GROUPS);
    CHECK_EQ_U64(t, g_pick.arg.offset, 0);
    s->pull_wanted = 0;
    CHECK_EQ_U64(t, op_at(SFX_EVENING), ICASH_OP_COMPLETED);
    s->pass_wanted = 0;
    CHECK_EQ_U64(t, op_at(SFX_EVENING), ICASH_OP_DELETED);
    s->deleted_wanted = 0;
    CHECK_EQ_U64(t, op_at(SFX_EVENING), ICASH_OP_OPEN);
    s->open_wanted = 0;
    CHECK_EQ_U64(t, op_at(SFX_EVENING), ICASH_OP_NONE);
}

static void t_a_pick_numbers_the_next_call_and_carries_the_time(ctest_t *t) {
    everything_running();
    sync_slice()->call = 41;
    CHECK(t, pick_at(SFX_EVENING));
    CHECK_EQ_U64(t, g_pick.call, 42);
    CHECK_EQ_I64(t, g_pick.arg.now_utc, SFX_EVENING);
}

static void t_a_running_pull_continues_with_its_cursor_and_flags(ctest_t *t) {
    icash_slice_t *s = sync_slice();
    sfx_reset();
    s->pull_active = 1;
    s->pull_phase = ICASH_PHASE_ITEMS;
    s->pull_offset = 200;
    s->pull_prev = 5123;
    s->pull_count = 198;
    s->pull_unsorted = 1;
    s->sort_off = 1;
    CHECK_EQ_U64(t, op_at(SFX_EVENING), ICASH_OP_ITEMS);
    CHECK_EQ_U64(t, g_pick.arg.prev_id, 5123);
    CHECK_EQ_U64(t, g_pick.arg.count, 198);
    CHECK_EQ_U64(t, g_pick.arg.flags, ICASH_ARG_SORT_OFF | ICASH_ARG_UNSORTED);
}

static void t_no_push_goes_out_before_a_first_pull_or_after_a_lost_add(ctest_t *t) {
    icash_slice_t *s = sync_slice();
    sfx_reset();
    sfx_pos_change(SFX_CHANGE, SFX_REV, SFX_KEY, POS_CHANGE_ADD);
    CHECK_EQ_U64(t, op_at(SFX_EVENING), ICASH_OP_GROUPS);
    CHECK_EQ_U64(t, g_pick.arg.offset, 0);
    s->pull_done_utc = SFX_NOON;
    s->pull_started_utc = SFX_EVENING;
    CHECK_EQ_U64(t, op_at(SFX_EVENING + 1), ICASH_OP_ADD);
    CHECK_EQ_U64(t, g_pick.arg.id, SFX_CHANGE);
    CHECK_EQ_U64(t, g_pick.arg.rev, SFX_REV);
    s->pull_before_push = 1;
    CHECK_EQ_U64(t, op_at(SFX_EVENING + 1), ICASH_OP_GROUPS);
}

static void t_a_change_of_an_item_on_the_pos_is_an_update(ctest_t *t) {
    sfx_reset();
    sfx_pos_item(SFX_KEY, SFX_POS_ID);
    sfx_pos_change(SFX_CHANGE, SFX_REV, SFX_KEY, POS_CHANGE_UPDATE);
    sync_slice()->pull_done_utc = SFX_NOON;
    CHECK_EQ_U64(t, op_at(SFX_EVENING), ICASH_OP_UPDATE);
    CHECK_EQ_U64(t, g_pick.arg.id, SFX_CHANGE);
}

static void t_no_push_runs_inside_a_pull(ctest_t *t) {
    sfx_reset();
    sfx_pos_change(SFX_CHANGE, SFX_REV, SFX_KEY, POS_CHANGE_ADD);
    sync_slice()->pull_done_utc = SFX_NOON;
    sync_slice()->pull_active = 1;
    sync_slice()->pull_phase = ICASH_PHASE_ITEMS;
    sync_slice()->pull_offset = 100;
    CHECK_EQ_U64(t, op_at(SFX_EVENING), ICASH_OP_ITEMS);
    CHECK_EQ_U64(t, g_pick.arg.offset, 100);
}

static void t_one_call_per_wall_second_and_a_clock_back_more_than_five_seconds(ctest_t *t) {
    sfx_reset();
    sync_slice()->started_utc = SFX_EVENING;
    CHECK(t, !pick_at(SFX_EVENING));
    CHECK(t, !pick_at(SFX_EVENING - 5));
    CHECK(t, pick_at(SFX_EVENING - 6));
    CHECK(t, pick_at(SFX_EVENING + 1));
    CHECK(t, !pick_at(0));
}

static void t_nothing_starts_while_a_call_is_in_flight(ctest_t *t) {
    icash_arg_t arg = sfx_arg(SFX_NOON, 0);
    sfx_reset();
    sfx_in_flight(ICASH_OP_DELETED, &arg);
    CHECK(t, !pick_at(SFX_EVENING));
}

static void t_a_back_off_holds_every_call_until_its_end(ctest_t *t) {
    sfx_reset();
    sync_slice()->retry_at_utc = SFX_EVENING + 60;
    CHECK(t, !pick_at(SFX_EVENING + 59));
    CHECK(t, pick_at(SFX_EVENING + 60));
}

static void t_a_missing_configuration_is_tried_again_after_fifteen_minutes(ctest_t *t) {
    ev_t requested = sfx_sync_requested();
    sfx_reset();
    sync_slice()->not_configured = 1;
    sync_slice()->config_retry_utc = SFX_EVENING + ICASH_CONFIG_RETRY_S;
    CHECK(t, !pick_at(SFX_EVENING + ICASH_CONFIG_RETRY_S - 1));
    CHECK(t, pick_at(SFX_EVENING + ICASH_CONFIG_RETRY_S));
    sfx_fold(&requested);
    CHECK(t, pick_at(SFX_EVENING + 1));
}

static void t_details_wait_for_a_pause_and_the_hourly_budget(ctest_t *t) {
    icash_slice_t *s = sync_slice();
    sfx_reset();
    sfx_quiet(SFX_EVENING);
    queue_one(31);
    s->detail_pause_utc = SFX_EVENING + 10;
    CHECK_EQ_U64(t, op_at(SFX_EVENING), ICASH_OP_NONE);
    s->detail_pause_utc = 0;
    s->detail_window_utc = SFX_EVENING - 100;
    s->detail_calls = ICASH_DETAIL_BUDGET - 1u;
    CHECK_EQ_U64(t, op_at(SFX_EVENING), ICASH_OP_RECEIPT);
    s->detail_calls = ICASH_DETAIL_BUDGET;
    CHECK_EQ_U64(t, op_at(SFX_EVENING), ICASH_OP_NONE);
    CHECK_EQ_U64(t, op_at(SFX_EVENING - 100 + ICASH_DETAIL_WINDOW_S - 1), ICASH_OP_GROUPS);
    sfx_quiet(SFX_EVENING - 100 + ICASH_DETAIL_WINDOW_S);
    CHECK_EQ_U64(t, op_at(SFX_EVENING - 100 + ICASH_DETAIL_WINDOW_S), ICASH_OP_RECEIPT);
}

static void t_the_catalog_is_pulled_every_ten_minutes(ctest_t *t) {
    sfx_reset();
    sfx_quiet(SFX_EVENING);
    sync_slice()->pass_started_utc = SFX_EVENING + 10000;
    sync_slice()->deleted_started_utc = SFX_EVENING + 10000;
    sync_slice()->open_started_utc = SFX_EVENING + 10000;
    CHECK_EQ_U64(t, op_at(SFX_EVENING - 1 + ICASH_CATALOG_S - 1), ICASH_OP_NONE);
    CHECK_EQ_U64(t, op_at(SFX_EVENING - 1 + ICASH_CATALOG_S), ICASH_OP_GROUPS);
}

static void t_receipts_are_read_every_fifteen_minutes_on_a_quiet_day(ctest_t *t) {
    int64_t started = SFX_NOON;
    sfx_reset();
    sfx_quiet(SFX_NOON + 1);
    sync_slice()->pull_started_utc = SFX_NOON + 100000;
    CHECK_EQ_U64(t, op_at(started + ICASH_RECEIPTS_RUNNING_S), ICASH_OP_NONE);
    CHECK_EQ_U64(t, op_at(started + ICASH_SIDE_PASS_S - 1), ICASH_OP_NONE);
    sync_slice()->deleted_started_utc = SFX_NOON + 100000;
    sync_slice()->open_started_utc = SFX_NOON + 100000;
    CHECK_EQ_U64(t, op_at(started + ICASH_RECEIPTS_IDLE_S - 1), ICASH_OP_NONE);
    CHECK_EQ_U64(t, op_at(started + ICASH_RECEIPTS_IDLE_S), ICASH_OP_COMPLETED);
}

static void t_receipts_are_read_every_two_minutes_on_a_running_night(ctest_t *t) {
    sfx_reset();
    sfx_quiet(SFX_EVENING + 1);
    sync_slice()->pull_started_utc = SFX_EVENING + 100000;
    sfx_cal_event(1, SFX_EVENING, SFX_EVENING + 6 * 3600, SFX_CAL_PUBLISHED, 1);
    CHECK_EQ_U64(t, op_at(SFX_EVENING + ICASH_RECEIPTS_RUNNING_S - 1), ICASH_OP_NONE);
    CHECK_EQ_U64(t, op_at(SFX_EVENING + ICASH_RECEIPTS_RUNNING_S), ICASH_OP_COMPLETED);
}

static void t_a_pass_starts_from_the_mark_minus_the_overlap(ctest_t *t) {
    sfx_reset();
    sfx_quiet(SFX_EVENING);
    sync_slice()->pass_wanted = 1;
    CHECK_EQ_U64(t, op_at(SFX_EVENING), ICASH_OP_COMPLETED);
    CHECK_EQ_I64(t, g_pick.arg.from_utc, 0);
    sfx_sales_taken(SFX_NOON);
    CHECK_EQ_U64(t, op_at(SFX_EVENING), ICASH_OP_COMPLETED);
    CHECK_EQ_I64(t, g_pick.arg.from_utc, SFX_NOON - ICASH_OVERLAP_S);
    CHECK(t, icash_pick(sync_slice(), &sfx_world.pos, NULL, &sfx_world.cal, SFX_EVENING, &g_pick));
    CHECK_EQ_I64(t, g_pick.arg.from_utc, 0);
}

static void t_a_mark_goes_out_only_with_an_empty_queue(ctest_t *t) {
    sfx_reset();
    sfx_quiet(SFX_EVENING);
    sync_slice()->pass_wanted = 1;
    sync_slice()->mark_utc = SFX_NOON;
    CHECK_EQ_U64(t, op_at(SFX_EVENING), ICASH_OP_COMPLETED);
    CHECK_EQ_I64(t, g_pick.arg.mark_utc, SFX_NOON);
    queue_one(55);
    sync_slice()->detail_pause_utc = SFX_EVENING + 100;
    CHECK_EQ_U64(t, op_at(SFX_EVENING), ICASH_OP_COMPLETED);
    CHECK_EQ_I64(t, g_pick.arg.mark_utc, 0);
}

static void t_the_side_passes_read_the_last_day_and_the_open_list(ctest_t *t) {
    sfx_reset();
    sfx_quiet(SFX_EVENING);
    sync_slice()->deleted_wanted = 1;
    CHECK_EQ_U64(t, op_at(SFX_EVENING), ICASH_OP_DELETED);
    CHECK_EQ_I64(t, g_pick.arg.from_utc, SFX_EVENING - ICASH_DELETED_WINDOW_S);
    sync_slice()->deleted_wanted = 0;
    CHECK_EQ_U64(t, op_at(SFX_EVENING - 1 + ICASH_SIDE_PASS_S), ICASH_OP_GROUPS);
    sync_slice()->pull_started_utc = SFX_EVENING + 100000;
    CHECK_EQ_U64(t, op_at(SFX_EVENING - 1 + ICASH_SIDE_PASS_S), ICASH_OP_DELETED);
}

static void t_null_arguments(ctest_t *t) {
    sfx_reset();
    sfx_pos_change(SFX_CHANGE, SFX_REV, SFX_KEY, POS_CHANGE_ADD);
    CHECK(t, !icash_pick(NULL, &sfx_world.pos, &sfx_world.sales, &sfx_world.cal, SFX_EVENING, &g_pick));
    CHECK(t, !icash_pick(sync_slice(), &sfx_world.pos, &sfx_world.sales, &sfx_world.cal, SFX_EVENING, NULL));
    CHECK(t, icash_pick(sync_slice(), NULL, &sfx_world.sales, &sfx_world.cal, SFX_EVENING, &g_pick));
    CHECK_EQ_U64(t, g_pick.op, ICASH_OP_GROUPS);
}

CTEST_SUITE("icashsync_pick",
            {"the_rows_apply_in_priority_order", t_the_rows_apply_in_priority_order},
            {"a_pick_numbers_the_next_call_and_carries_the_time", t_a_pick_numbers_the_next_call_and_carries_the_time},
            {"a_running_pull_continues_with_its_cursor_and_flags", t_a_running_pull_continues_with_its_cursor_and_flags},
            {"no_push_goes_out_before_a_first_pull_or_after_a_lost_add",
             t_no_push_goes_out_before_a_first_pull_or_after_a_lost_add},
            {"a_change_of_an_item_on_the_pos_is_an_update", t_a_change_of_an_item_on_the_pos_is_an_update},
            {"no_push_runs_inside_a_pull", t_no_push_runs_inside_a_pull},
            {"one_call_per_wall_second_and_a_clock_back_beyond_five_s",
             t_one_call_per_wall_second_and_a_clock_back_more_than_five_seconds},
            {"nothing_starts_while_a_call_is_in_flight", t_nothing_starts_while_a_call_is_in_flight},
            {"a_back_off_holds_every_call_until_its_end", t_a_back_off_holds_every_call_until_its_end},
            {"a_missing_configuration_is_tried_again_after_fifteen_min",
             t_a_missing_configuration_is_tried_again_after_fifteen_minutes},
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
