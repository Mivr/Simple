#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/tests/need.h"

static evtest_kit kit;

static bool refused_with_a_need_and_no_wake(ctest_t *test) {
    CHECK_EQ_I64(test, need_step_refused(&kit, 5), EVTEST_REFUSED);
    CHECK_EQ_I64(test, evtest_kit_need_fault(&kit), EVTEST_NEED_OK);
    CHECK_EQ_U64(test, need_state_of(&kit)->due_s, 5);
    CHECK_EQ_U64(test, need_state_of(&kit)->wake_s, 0);
    return need_state_of(&kit)->due_s == 5 && need_state_of(&kit)->wake_s == 0;
}

static void t_a_refused_step_is_not_judged(ctest_t *test) {
    CHECK(test, need_open(&kit));
    CHECK(test, refused_with_a_need_and_no_wake(test));
    CHECK_EQ_U64(test, evtest_wake_count(&kit.bench), 0);
}

static void t_an_unchanged_module_is_excused_after_a_refusal(ctest_t *test) {
    CHECK(test, need_open(&kit));
    CHECK(test, refused_with_a_need_and_no_wake(test));
    need_mode = NEED_MODE_SET_SILENT;
    CHECK_EQ_I64(test, need_step_due(&kit, 5, 0), EVTEST_OK);
    CHECK_EQ_I64(test, need_step_due(&kit, 5, 0), EVTEST_OK);
    CHECK_EQ_U64(test, need_state_of(&kit)->wake_s, 0);
}

static void t_a_changed_one_is_not(ctest_t *test) {
    CHECK(test, need_open(&kit));
    CHECK(test, refused_with_a_need_and_no_wake(test));
    need_mode = NEED_MODE_SET_SILENT;
    CHECK_EQ_I64(test, need_step_due(&kit, 6, 0), EVTEST_NEED);
    CHECK_EQ_I64(test, evtest_kit_need_fault(&kit), EVTEST_NEED_WAKE_MISSING);
}

static void t_the_excuse_ends_with_the_first_change(ctest_t *test) {
    CHECK(test, need_open(&kit));
    CHECK(test, refused_with_a_need_and_no_wake(test));
    need_mode = NEED_MODE_SET_SILENT;
    CHECK_EQ_I64(test, need_step_due(&kit, 6, 0), EVTEST_NEED);
    CHECK_EQ_I64(test, need_step_due(&kit, 6, 0), EVTEST_NEED);
    CHECK_EQ_I64(test, evtest_kit_need_fault(&kit), EVTEST_NEED_WAKE_MISSING);
}

static void t_an_accepted_tick_ends_the_excuse(ctest_t *test) {
    CHECK(test, need_open(&kit));
    CHECK(test, refused_with_a_need_and_no_wake(test));
    need_mode = NEED_MODE_TICK_SILENT;
    CHECK_EQ_I64(test, need_step_tick(&kit, 0, 1), EVTEST_NEED);
    CHECK_EQ_I64(test, evtest_kit_need_fault(&kit), EVTEST_NEED_WAKE_MISSING);
}

static void t_a_right_tick_after_a_refusal_restores_the_predicate(ctest_t *test) {
    CHECK(test, need_open(&kit));
    CHECK(test, refused_with_a_need_and_no_wake(test));
    CHECK_EQ_I64(test, need_step_tick(&kit, 0, 1), EVTEST_OK);
    CHECK_EQ_U64(test, need_state_of(&kit)->wake_s, 4);
    need_mode = NEED_MODE_FOLD_DROPS;
    CHECK_EQ_I64(test, need_step_due(&kit, 2, 0), EVTEST_NEED);
    CHECK_EQ_I64(test, evtest_kit_need_fault(&kit), EVTEST_NEED_WAKE_TOO_LATE);
}

static void t_a_tick_that_leaves_the_state_alone_still_ends_the_excuse(ctest_t *test) {
    CHECK(test, need_open(&kit));
    CHECK(test, refused_with_a_need_and_no_wake(test));
    need_mode = NEED_MODE_TICK_FROZEN;
    CHECK_EQ_I64(test, need_step_tick(&kit, 0, 1), EVTEST_NEED);
    CHECK_EQ_I64(test, evtest_kit_need_fault(&kit), EVTEST_NEED_WAKE_MISSING);
}

static void t_a_start_ends_the_excuse(ctest_t *test) {
    CHECK(test, need_open(&kit));
    CHECK(test, refused_with_a_need_and_no_wake(test));
    need_mode = NEED_MODE_START_SILENT;
    CHECK_EQ_I64(test, need_step_start(&kit, 1, NEED_TIME), EVTEST_NEED);
    CHECK_EQ_I64(test, evtest_kit_need_fault(&kit), EVTEST_NEED_WAKE_MISSING);
}

static void t_a_second_refusal_excuses_the_state_it_leaves(ctest_t *test) {
    CHECK(test, need_open(&kit));
    CHECK(test, refused_with_a_need_and_no_wake(test));
    CHECK_EQ_I64(test, need_step_refused(&kit, 7), EVTEST_REFUSED);
    need_mode = NEED_MODE_SET_SILENT;
    CHECK_EQ_I64(test, need_step_due(&kit, 7, 0), EVTEST_OK);
    CHECK_EQ_I64(test, need_step_due(&kit, 8, 0), EVTEST_NEED);
}

static void t_a_module_with_no_need_after_a_refusal_needs_no_excuse(ctest_t *test) {
    CHECK(test, need_open(&kit));
    CHECK_EQ_I64(test, need_step_refused(&kit, 0), EVTEST_REFUSED);
    CHECK_EQ_I64(test, need_step_due(&kit, 0, 0), EVTEST_OK);
    CHECK_EQ_I64(test, need_step_tick(&kit, 0, 1), EVTEST_OK);
}

static void t_a_step_that_only_moves_the_pending_wake_keeps_the_excuse(ctest_t *test) {
    CHECK(test, need_open(&kit));
    CHECK(test, refused_with_a_need_and_no_wake(test));
    need_mode = NEED_MODE_SET_AFTER_TWO;
    CHECK_EQ_I64(test, need_step_due(&kit, 5, 0), EVTEST_OK);
    CHECK_EQ_U64(test, need_state_of(&kit)->wake_s, 2);
}

static void t_a_change_in_the_top_byte_of_the_state_ends_the_excuse(ctest_t *test) {
    CHECK(test, need_open(&kit));
    CHECK(test, refused_with_a_need_and_no_wake(test));
    need_mode = NEED_MODE_SET_SILENT;
    CHECK_EQ_I64(test, need_step_due(&kit, 5u + (1u << 24), 0), EVTEST_NEED);
}

CTEST_SUITE("need_refusal",
            {"a_refused_step_is_not_judged", t_a_refused_step_is_not_judged},
            {"an_unchanged_module_is_excused_after_a_refusal", t_an_unchanged_module_is_excused_after_a_refusal},
            {"a_changed_one_is_not", t_a_changed_one_is_not},
            {"the_excuse_ends_with_the_first_change", t_the_excuse_ends_with_the_first_change},
            {"an_accepted_tick_ends_the_excuse", t_an_accepted_tick_ends_the_excuse},
            {"a_right_tick_after_a_refusal_restores_the_predicate",
             t_a_right_tick_after_a_refusal_restores_the_predicate},
            {"a_tick_that_leaves_the_state_alone_still_ends_the_excuse",
             t_a_tick_that_leaves_the_state_alone_still_ends_the_excuse},
            {"a_start_ends_the_excuse", t_a_start_ends_the_excuse},
            {"a_second_refusal_excuses_the_state_it_leaves", t_a_second_refusal_excuses_the_state_it_leaves},
            {"a_step_that_only_moves_the_pending_wake_keeps_the_excuse",
             t_a_step_that_only_moves_the_pending_wake_keeps_the_excuse},
            {"a_change_in_the_top_byte_of_the_state_ends_the_excuse",
             t_a_change_in_the_top_byte_of_the_state_ends_the_excuse},
            {"a_module_with_no_need_after_a_refusal_needs_no_excuse",
             t_a_module_with_no_need_after_a_refusal_needs_no_excuse})
