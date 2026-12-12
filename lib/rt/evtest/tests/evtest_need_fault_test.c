#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/tests/need.h"

static evtest_kit kit;

static void expect_fault(ctest_t *test, evtest_rc result, evtest_need_fault fault) {
    CHECK_EQ_I64(test, result, EVTEST_NEED);
    CHECK_EQ_I64(test, evtest_kit_need_fault(&kit), fault);
    CHECK(test, !evtest_kit_spoiled(&kit));
}

static void t_a_non_tick_step_posting_more_than_1_fails(ctest_t *test) {
    CHECK(test, need_open(&kit));
    need_mode = NEED_MODE_SET_AFTER_TWO;
    expect_fault(test, need_step_due(&kit, 5, 0), EVTEST_NEED_WAKE_AFTER);
}

static void t_a_non_tick_step_posting_two_wakes_fails(ctest_t *test) {
    CHECK(test, need_open(&kit));
    need_mode = NEED_MODE_SET_TWICE;
    expect_fault(test, need_step_due(&kit, 5, 0), EVTEST_NEED_WAKE_TWICE);
}

static void t_two_posters_may_post_two_wakes(ctest_t *test) {
    CHECK(test, need_open_with(&kit, &need_two_config));
    need_mode = NEED_MODE_SET_TWICE;
    CHECK_EQ_I64(test, need_step_due(&kit, 5, 0), EVTEST_OK);
    need_mode = NEED_MODE_TICK_TWICE;
    CHECK_EQ_I64(test, need_step_tick(&kit, 0, 1), EVTEST_OK);
}

static void t_two_posters_may_leave_an_early_wake(ctest_t *test) {
    CHECK(test, need_open_with(&kit, &need_two_config));
    need_mode = NEED_MODE_SET_ALWAYS;
    CHECK_EQ_I64(test, need_step_due(&kit, 0, 0), EVTEST_OK);
}

static void t_two_posters_still_owe_the_expected_wake(ctest_t *test) {
    CHECK(test, need_open_with(&kit, &need_two_config));
    need_mode = NEED_MODE_SET_AFTER_TWO;
    expect_fault(test, need_step_due(&kit, 5, 0), EVTEST_NEED_WAKE_AFTER);
}

static void t_a_non_tick_step_posting_without_a_need_fails(ctest_t *test) {
    CHECK(test, need_open(&kit));
    need_mode = NEED_MODE_SET_ALWAYS;
    expect_fault(test, need_step_due(&kit, 0, 0), EVTEST_NEED_WAKE_UNWANTED);
}

static void t_a_non_tick_step_posting_when_the_pending_wake_is_enough_fails(ctest_t *test) {
    CHECK(test, need_open(&kit));
    CHECK_EQ_I64(test, need_step_due(&kit, 5, 0), EVTEST_OK);
    need_mode = NEED_MODE_SET_ALWAYS;
    expect_fault(test, need_step_due(&kit, 9, 0), EVTEST_NEED_WAKE_UNWANTED);
}

static void t_a_non_tick_step_staying_silent_when_its_need_fell_fails(ctest_t *test) {
    CHECK(test, need_open(&kit));
    need_mode = NEED_MODE_SET_SILENT;
    expect_fault(test, need_step_due(&kit, 5, 0), EVTEST_NEED_WAKE_MISSING);
}

static void t_a_non_tick_wake_counted_from_a_second_fails(ctest_t *test) {
    CHECK(test, need_open(&kit));
    need_mode = NEED_MODE_SET_FROM_ONE;
    expect_fault(test, need_step_due(&kit, 5, 0), EVTEST_NEED_WAKE_FROM);
}

static void t_a_tick_posting_need_plus_1_fails(ctest_t *test) {
    CHECK(test, need_open(&kit));
    CHECK_EQ_I64(test, need_step_due(&kit, 5, 0), EVTEST_OK);
    need_mode = NEED_MODE_TICK_PLUS_ONE;
    expect_fault(test, need_step_tick(&kit, 0, 1), EVTEST_NEED_WAKE_AFTER);
}

static void t_a_tick_posting_nothing_for_its_need_fails(ctest_t *test) {
    CHECK(test, need_open(&kit));
    CHECK_EQ_I64(test, need_step_due(&kit, 5, 0), EVTEST_OK);
    need_mode = NEED_MODE_TICK_SILENT;
    expect_fault(test, need_step_tick(&kit, 0, 1), EVTEST_NEED_WAKE_MISSING);
}

static void t_a_tick_wake_not_counted_from_its_at_s_fails(ctest_t *test) {
    CHECK(test, need_open(&kit));
    CHECK_EQ_I64(test, need_step_due(&kit, 5, 0), EVTEST_OK);
    need_mode = NEED_MODE_TICK_FROM_ZERO;
    expect_fault(test, need_step_tick(&kit, 0, 1), EVTEST_NEED_WAKE_FROM);
}

static void t_a_tick_posting_without_a_need_fails(ctest_t *test) {
    CHECK(test, need_open(&kit));
    CHECK_EQ_I64(test, need_step_due(&kit, 1, 0), EVTEST_OK);
    need_mode = NEED_MODE_TICK_ALWAYS;
    expect_fault(test, need_step_tick(&kit, 0, 1), EVTEST_NEED_WAKE_UNWANTED);
}

static void t_a_tick_posting_two_wakes_fails(ctest_t *test) {
    CHECK(test, need_open(&kit));
    CHECK_EQ_I64(test, need_step_due(&kit, 5, 0), EVTEST_OK);
    need_mode = NEED_MODE_TICK_TWICE;
    expect_fault(test, need_step_tick(&kit, 0, 1), EVTEST_NEED_WAKE_TWICE);
}

static void t_a_tick_for_1_that_does_nothing_fails(ctest_t *test) {
    CHECK(test, need_open(&kit));
    CHECK_EQ_I64(test, need_step_due(&kit, 0, 1), EVTEST_OK);
    need_mode = NEED_MODE_TICK_IDLE;
    expect_fault(test, need_step_tick(&kit, 0, 1), EVTEST_NEED_TICK_IDLE);
}

static void t_a_tick_before_a_data_time_of_1_that_does_nothing_passes(ctest_t *test) {
    need_set order = {.due_s = 1, .owed = 0, .data_time = 1, .refuse = 0};
    CHECK(test, need_open(&kit));
    CHECK_EQ_I64(test, need_step_set(&kit, &order, NEED_TIME), EVTEST_OK);
    need_mode = NEED_MODE_TICK_HOLDS;
    CHECK_EQ_I64(test, need_step_tick(&kit, 0, 1), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_need_fault(&kit), EVTEST_NEED_OK);
    CHECK_EQ_U64(test, need_state_of(&kit)->wake_s, 1);
}

static void t_a_tick_for_a_plain_1_that_changes_nothing_fails(ctest_t *test) {
    need_set order = {.due_s = 1, .owed = 0, .data_time = 0, .refuse = 0};
    CHECK(test, need_open(&kit));
    CHECK_EQ_I64(test, need_step_set(&kit, &order, NEED_TIME), EVTEST_OK);
    need_mode = NEED_MODE_TICK_HOLDS;
    expect_fault(test, need_step_tick(&kit, 0, 1), EVTEST_NEED_TICK_IDLE);
}

static void t_a_tick_for_1_that_emits_passes(ctest_t *test) {
    CHECK(test, need_open(&kit));
    CHECK_EQ_I64(test, need_step_due(&kit, 0, 2), EVTEST_OK);
    CHECK_EQ_I64(test, need_step_tick(&kit, 0, 1), EVTEST_OK);
    CHECK_EQ_I64(test, need_step_tick(&kit, 0, 2), EVTEST_OK);
    CHECK_EQ_U64(test, need_state_of(&kit)->worked, 2);
    CHECK_EQ_U64(test, evtest_wake_count(&kit.bench), 0);
}

static void t_a_start_posting_nothing_for_its_need_fails(ctest_t *test) {
    CHECK(test, need_open(&kit));
    CHECK_EQ_I64(test, need_step_due(&kit, 3, 0), EVTEST_OK);
    need_mode = NEED_MODE_START_SILENT;
    expect_fault(test, need_step_start(&kit, 1, NEED_TIME), EVTEST_NEED_WAKE_MISSING);
}

static void t_a_start_wake_counted_from_a_second_fails(ctest_t *test) {
    CHECK(test, need_open(&kit));
    CHECK_EQ_I64(test, need_step_due(&kit, 3, 0), EVTEST_OK);
    need_mode = NEED_MODE_START_FROM_ONE;
    expect_fault(test, need_step_start(&kit, 1, NEED_TIME), EVTEST_NEED_WAKE_FROM);
}

static void t_a_pending_wake_that_the_fold_dropped_fails(ctest_t *test) {
    CHECK(test, need_open(&kit));
    need_mode = NEED_MODE_FOLD_DROPS;
    expect_fault(test, need_step_due(&kit, 5, 0), EVTEST_NEED_NO_WAKE_BEHIND);
}

static void t_a_pending_wake_later_than_the_need_fails(ctest_t *test) {
    need_state preset = {.due_s = 5, .wake_s = 5};
    CHECK(test, need_open(&kit));
    need_preset(&kit, &preset);
    need_mode = NEED_MODE_FOLD_MAX;
    expect_fault(test, need_step_due(&kit, 1, 0), EVTEST_NEED_WAKE_TOO_LATE);
}

CTEST_SUITE("need_fault",
            {"a_non_tick_step_posting_more_than_1_fails", t_a_non_tick_step_posting_more_than_1_fails},
            {"a_non_tick_step_posting_two_wakes_fails", t_a_non_tick_step_posting_two_wakes_fails},
            {"two_posters_may_post_two_wakes", t_two_posters_may_post_two_wakes},
            {"two_posters_may_leave_an_early_wake", t_two_posters_may_leave_an_early_wake},
            {"two_posters_still_owe_the_expected_wake", t_two_posters_still_owe_the_expected_wake},
            {"a_non_tick_step_posting_without_a_need_fails", t_a_non_tick_step_posting_without_a_need_fails},
            {"a_non_tick_step_posting_when_the_pending_wake_is_enough_fails",
             t_a_non_tick_step_posting_when_the_pending_wake_is_enough_fails},
            {"a_non_tick_step_staying_silent_when_its_need_fell_fails",
             t_a_non_tick_step_staying_silent_when_its_need_fell_fails},
            {"a_non_tick_wake_counted_from_a_second_fails", t_a_non_tick_wake_counted_from_a_second_fails},
            {"a_tick_posting_need_plus_1_fails", t_a_tick_posting_need_plus_1_fails},
            {"a_tick_posting_nothing_for_its_need_fails", t_a_tick_posting_nothing_for_its_need_fails},
            {"a_tick_wake_not_counted_from_its_at_s_fails", t_a_tick_wake_not_counted_from_its_at_s_fails},
            {"a_tick_posting_without_a_need_fails", t_a_tick_posting_without_a_need_fails},
            {"a_tick_posting_two_wakes_fails", t_a_tick_posting_two_wakes_fails},
            {"a_tick_for_1_that_does_nothing_fails", t_a_tick_for_1_that_does_nothing_fails},
            {"a_tick_before_a_data_time_of_1_that_does_nothing_passes",
             t_a_tick_before_a_data_time_of_1_that_does_nothing_passes},
            {"a_tick_for_a_plain_1_that_changes_nothing_fails", t_a_tick_for_a_plain_1_that_changes_nothing_fails},
            {"a_tick_for_1_that_emits_passes", t_a_tick_for_1_that_emits_passes},
            {"a_start_posting_nothing_for_its_need_fails", t_a_start_posting_nothing_for_its_need_fails},
            {"a_start_wake_counted_from_a_second_fails", t_a_start_wake_counted_from_a_second_fails},
            {"a_pending_wake_that_the_fold_dropped_fails", t_a_pending_wake_that_the_fold_dropped_fails},
            {"a_pending_wake_later_than_the_need_fails", t_a_pending_wake_later_than_the_need_fails})
