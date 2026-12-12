#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/tests/need.h"

static evtest_kit kit;

static evtest_rc due_by_data(void) {
    need_set order = {.due_s = 5, .owed = 0, .data_time = 1, .refuse = 0};
    return need_step_set(&kit, &order, NEED_TIME);
}

static void t_a_wake_of_1_across_is_unwanted_without_the_list(ctest_t *test) {
    CHECK(test, need_open(&kit));
    CHECK_EQ_I64(test, due_by_data(), EVTEST_OK);
    CHECK_EQ_I64(test, need_step_seen(&kit), EVTEST_NEED);
    CHECK_EQ_I64(test, evtest_kit_need_fault(&kit), EVTEST_NEED_WAKE_UNWANTED);
}

static void t_a_listed_kind_posts_1_while_the_need_is_unchanged(ctest_t *test) {
    evtest_wake_record wake = {0};
    CHECK(test, need_open_with(&kit, &need_cross_config));
    CHECK_EQ_I64(test, due_by_data(), EVTEST_OK);
    CHECK_EQ_I64(test, need_step_seen(&kit), EVTEST_OK);
    CHECK(test, evtest_wake(&kit.bench, 0, &wake));
    CHECK_EQ_U64(test, wake.after_s, 1);
    CHECK_EQ_U64(test, wake.from_s, 0);
    CHECK_EQ_U64(test, need_state_of(&kit)->wake_s, 1);
}

static void t_a_listed_kind_posts_nothing_behind_a_wake_of_1(ctest_t *test) {
    CHECK(test, need_open_with(&kit, &need_cross_config));
    CHECK_EQ_I64(test, need_step_due(&kit, 0, 1), EVTEST_OK);
    CHECK_EQ_I64(test, need_step_seen(&kit), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_wake_count(&kit.bench), 0);
}

static void t_a_listed_kind_that_posts_nothing_fails(ctest_t *test) {
    CHECK(test, need_open_with(&kit, &need_cross_config));
    CHECK_EQ_I64(test, due_by_data(), EVTEST_OK);
    need_mode = NEED_MODE_SEEN_SILENT;
    CHECK_EQ_I64(test, need_step_seen(&kit), EVTEST_NEED);
    CHECK_EQ_I64(test, evtest_kit_need_fault(&kit), EVTEST_NEED_WAKE_MISSING);
}

static void t_a_listed_kind_that_posts_2_fails(ctest_t *test) {
    CHECK(test, need_open_with(&kit, &need_cross_config));
    CHECK_EQ_I64(test, due_by_data(), EVTEST_OK);
    need_mode = NEED_MODE_SEEN_TWO;
    CHECK_EQ_I64(test, need_step_seen(&kit), EVTEST_NEED);
    CHECK_EQ_I64(test, evtest_kit_need_fault(&kit), EVTEST_NEED_WAKE_AFTER);
}

static void t_a_list_count_without_a_list_does_not_open(ctest_t *test) {
    evtest_need_config config = need_cross_config;
    config.cross_kinds = NULL;
    CHECK(test, !need_open_with(&kit, &config));
}

CTEST_SUITE("need_cross",
            {"a_wake_of_1_across_is_unwanted_without_the_list", t_a_wake_of_1_across_is_unwanted_without_the_list},
            {"a_listed_kind_posts_1_while_the_need_is_unchanged",
             t_a_listed_kind_posts_1_while_the_need_is_unchanged},
            {"a_listed_kind_posts_nothing_behind_a_wake_of_1", t_a_listed_kind_posts_nothing_behind_a_wake_of_1},
            {"a_listed_kind_that_posts_nothing_fails", t_a_listed_kind_that_posts_nothing_fails},
            {"a_listed_kind_that_posts_2_fails", t_a_listed_kind_that_posts_2_fails},
            {"a_list_count_without_a_list_does_not_open", t_a_list_count_without_a_list_does_not_open})
