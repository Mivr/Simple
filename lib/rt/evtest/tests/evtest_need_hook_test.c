#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/tests/need.h"

static evtest_kit kit;

static void check_wake(ctest_t *test, uint32_t index, uint32_t after_s, uint32_t from_s) {
    evtest_wake_record wake = {0};
    CHECK(test, evtest_wake(&kit.bench, index, &wake));
    CHECK_EQ_U64(test, wake.after_s, after_s);
    CHECK_EQ_U64(test, wake.from_s, from_s);
}

static void t_the_need_hook_runs_after_every_step(ctest_t *test) {
    CHECK(test, need_open(&kit));
    CHECK_EQ_I64(test, need_step_due(&kit, 5, 0), EVTEST_OK);
    check_wake(test, 0, 1, 0);
    CHECK_EQ_I64(test, need_step_tick(&kit, 0, 1), EVTEST_OK);
    check_wake(test, 0, 4, 1);
    CHECK_EQ_I64(test, need_step_start(&kit, 1, NEED_TIME), EVTEST_OK);
    check_wake(test, 0, 4, 0);
    CHECK_EQ_I64(test, evtest_kit_need_fault(&kit), EVTEST_NEED_OK);
    CHECK_EQ_U64(test, need_state_of(&kit)->wake_s, 4);
}

static void t_a_broken_set_step_is_caught_where_a_right_one_passes(ctest_t *test) {
    CHECK(test, need_open(&kit));
    need_mode = NEED_MODE_SET_AFTER_TWO;
    CHECK_EQ_I64(test, need_step_due(&kit, 5, 0), EVTEST_NEED);
    CHECK_EQ_I64(test, evtest_kit_need_fault(&kit), EVTEST_NEED_WAKE_AFTER);
    CHECK(test, !evtest_kit_spoiled(&kit));
}

static void t_a_broken_tick_step_is_caught_where_a_right_one_passes(ctest_t *test) {
    CHECK(test, need_open(&kit));
    CHECK_EQ_I64(test, need_step_due(&kit, 5, 0), EVTEST_OK);
    need_mode = NEED_MODE_TICK_PLUS_ONE;
    CHECK_EQ_I64(test, need_step_tick(&kit, 0, 1), EVTEST_NEED);
    CHECK_EQ_I64(test, evtest_kit_need_fault(&kit), EVTEST_NEED_WAKE_AFTER);
}

static void t_a_broken_start_step_is_caught_where_a_right_one_passes(ctest_t *test) {
    CHECK(test, need_open(&kit));
    CHECK_EQ_I64(test, need_step_due(&kit, 5, 0), EVTEST_OK);
    need_mode = NEED_MODE_START_SILENT;
    CHECK_EQ_I64(test, need_step_start(&kit, 1, NEED_TIME), EVTEST_NEED);
    CHECK_EQ_I64(test, evtest_kit_need_fault(&kit), EVTEST_NEED_WAKE_MISSING);
}

static void t_the_fault_is_cleared_by_the_next_step(ctest_t *test) {
    CHECK(test, need_open(&kit));
    need_mode = NEED_MODE_SET_AFTER_TWO;
    CHECK_EQ_I64(test, need_step_due(&kit, 5, 0), EVTEST_NEED);
    need_mode = NEED_MODE_RIGHT;
    CHECK_EQ_I64(test, need_step_tick(&kit, 0, 1), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_need_fault(&kit), EVTEST_NEED_OK);
}

static void t_a_need_below_the_pending_wake_posts_1(ctest_t *test) {
    CHECK(test, need_open(&kit));
    CHECK_EQ_I64(test, need_step_due(&kit, 5, 0), EVTEST_OK);
    CHECK_EQ_I64(test, need_step_tick(&kit, 0, 1), EVTEST_OK);
    CHECK_EQ_I64(test, need_step_due(&kit, 2, 0), EVTEST_OK);
    check_wake(test, 0, 1, 0);
    CHECK_EQ_U64(test, need_state_of(&kit)->wake_s, 1);
}

static void t_a_need_equal_to_the_pending_wake_posts_nothing(ctest_t *test) {
    CHECK(test, need_open(&kit));
    CHECK_EQ_I64(test, need_step_due(&kit, 5, 0), EVTEST_OK);
    CHECK_EQ_I64(test, need_step_due(&kit, 1, 0), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_wake_count(&kit.bench), 0);
    CHECK_EQ_U64(test, need_state_of(&kit)->wake_s, 1);
}

static void t_a_need_not_below_the_pending_wake_posts_nothing(ctest_t *test) {
    CHECK(test, need_open(&kit));
    CHECK_EQ_I64(test, need_step_due(&kit, 5, 0), EVTEST_OK);
    CHECK_EQ_I64(test, need_step_due(&kit, 9, 0), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_wake_count(&kit.bench), 0);
    CHECK_EQ_U64(test, need_state_of(&kit)->wake_s, 1);
}

static void t_a_data_time_wake_is_the_need_and_not_1(ctest_t *test) {
    need_set order = {.due_s = 7200, .owed = 0, .data_time = 1, .refuse = 0};
    CHECK(test, need_open(&kit));
    CHECK_EQ_I64(test, need_step_set(&kit, &order, NEED_TIME), EVTEST_OK);
    check_wake(test, 0, NEED_DATA_CAP, 0);
}

static void t_an_unknown_time_is_given_to_need_as_unknown(ctest_t *test) {
    need_set order = {.due_s = 7200, .owed = 0, .data_time = 1, .refuse = 0};
    CHECK(test, need_open(&kit));
    CHECK_EQ_I64(test, need_step_set(&kit, &order, INT64_MIN), EVTEST_OK);
    check_wake(test, 0, NEED_DATA_UNKNOWN, 0);
}

static void t_a_tick_for_1_that_changes_state_passes(ctest_t *test) {
    CHECK(test, need_open(&kit));
    CHECK_EQ_I64(test, need_step_due(&kit, 1, 0), EVTEST_OK);
    CHECK_EQ_I64(test, need_step_tick(&kit, 0, 1), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_wake_count(&kit.bench), 0);
    CHECK_EQ_U64(test, need_state_of(&kit)->expired, 1);
}

static void t_a_start_without_a_need_posts_nothing(ctest_t *test) {
    CHECK(test, need_open(&kit));
    CHECK_EQ_I64(test, need_step_start(&kit, 1, NEED_TIME), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_wake_count(&kit.bench), 0);
}

static void t_the_pending_wake_may_sit_anywhere_in_the_state(ctest_t *test) {
    CHECK(test, need_open(&kit));
    CHECK_EQ_I64(test, need_step_due(&kit, 5, 0), EVTEST_OK);
    CHECK_EQ_U64(test, need_state_of(&kit)->due_s, 5);
    CHECK_EQ_U64(test, need_state_of(&kit)->wake_s, 1);
    CHECK_EQ_U64(test, need_config.wake_offset, 4);
}

CTEST_SUITE("need_hook",
            {"the_need_hook_runs_after_every_step", t_the_need_hook_runs_after_every_step},
            {"a_broken_set_step_is_caught_where_a_right_one_passes", t_a_broken_set_step_is_caught_where_a_right_one_passes},
            {"a_broken_tick_step_is_caught_where_a_right_one_passes", t_a_broken_tick_step_is_caught_where_a_right_one_passes},
            {"a_broken_start_step_is_caught_where_a_right_one_passes", t_a_broken_start_step_is_caught_where_a_right_one_passes},
            {"the_fault_is_cleared_by_the_next_step", t_the_fault_is_cleared_by_the_next_step},
            {"a_need_below_the_pending_wake_posts_1", t_a_need_below_the_pending_wake_posts_1},
            {"a_need_equal_to_the_pending_wake_posts_nothing", t_a_need_equal_to_the_pending_wake_posts_nothing},
            {"a_need_not_below_the_pending_wake_posts_nothing", t_a_need_not_below_the_pending_wake_posts_nothing},
            {"a_data_time_wake_is_the_need_and_not_1", t_a_data_time_wake_is_the_need_and_not_1},
            {"an_unknown_time_is_given_to_need_as_unknown", t_an_unknown_time_is_given_to_need_as_unknown},
            {"a_tick_for_1_that_changes_state_passes", t_a_tick_for_1_that_changes_state_passes},
            {"a_start_without_a_need_posts_nothing", t_a_start_without_a_need_posts_nothing},
            {"the_pending_wake_may_sit_anywhere_in_the_state", t_the_pending_wake_may_sit_anywhere_in_the_state})
