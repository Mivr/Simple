#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evtest/tests/need.h"

static evtest_kit kit;

static void check_work(ctest_t *test, uint32_t index) {
    need_work work = {.count = 1, .reserved = 0};
    evtest_expect expect = {.kind = NEED_WORK, .len = sizeof work, .payload = &work};
    CHECK(test, evtest_output_is(&kit.bench, index, &expect));
}

static void t_outputs_skip_clock_wake_and_wakes_are_read_apart(ctest_t *test) {
    evtest_wake_record wake = {0};
    CHECK(test, need_open(&kit));
    CHECK_EQ_I64(test, need_step_due(&kit, 0, 1), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&kit.bench), 0);
    CHECK_EQ_U64(test, evtest_wake_count(&kit.bench), 1);
    CHECK(test, !evtest_output(&kit.bench, 0, NULL, NULL));
    CHECK(test, evtest_wake(&kit.bench, 0, &wake));
    CHECK_EQ_U64(test, wake.after_s, 1);
    CHECK(test, !evtest_wake(&kit.bench, 1, &wake));
    CHECK(test, !evtest_wake(&kit.bench, 0, NULL));
}

static void t_a_wake_before_an_output_is_skipped(ctest_t *test) {
    CHECK(test, need_open(&kit));
    CHECK_EQ_I64(test, need_step_due(&kit, 0, 2), EVTEST_OK);
    need_mode = NEED_MODE_TICK_WAKE_FIRST;
    CHECK_EQ_I64(test, need_step_tick(&kit, 0, 1), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&kit.bench), 1);
    CHECK_EQ_U64(test, evtest_wake_count(&kit.bench), 1);
    check_work(test, 0);
    CHECK(test, !evtest_output(&kit.bench, 1, NULL, NULL));
}

static void t_a_wake_after_an_output_is_skipped(ctest_t *test) {
    CHECK(test, need_open(&kit));
    CHECK_EQ_I64(test, need_step_due(&kit, 0, 2), EVTEST_OK);
    CHECK_EQ_I64(test, need_step_tick(&kit, 0, 1), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&kit.bench), 1);
    check_work(test, 0);
    CHECK(test, !evtest_output(&kit.bench, 1, NULL, NULL));
}

static void t_the_only_output_compares_without_the_wake(ctest_t *test) {
    need_work work = {.count = 1, .reserved = 0};
    evtest_expect expect = {.kind = NEED_WORK, .len = sizeof work, .payload = &work};
    CHECK(test, need_open(&kit));
    CHECK_EQ_I64(test, need_step_due(&kit, 0, 2), EVTEST_OK);
    CHECK_EQ_I64(test, need_step_tick(&kit, 0, 1), EVTEST_OK);
    CHECK(test, evtest_only_output(&kit.bench, &expect));
}

static void t_a_wake_that_is_the_only_record_leaves_no_output(ctest_t *test) {
    evtest_expect expect = {.kind = NEED_WAKE, .len = 0, .payload = NULL};
    CHECK(test, need_open(&kit));
    CHECK_EQ_I64(test, need_step_due(&kit, 5, 0), EVTEST_OK);
    CHECK(test, !evtest_only_output(&kit.bench, &expect));
    CHECK(test, evtest_outputs_caused_by(&kit.bench, 1, NEED_TIME));
}

static void t_outputs_caused_by_the_input_still_counts_the_wake(ctest_t *test) {
    CHECK(test, need_open(&kit));
    CHECK_EQ_I64(test, need_step_due(&kit, 0, 2), EVTEST_OK);
    CHECK_EQ_I64(test, need_step_tick(&kit, 0, 1), EVTEST_OK);
    CHECK(test, evtest_outputs_caused_by(&kit.bench, evtest_next_seq(&kit.bench) - 3, NEED_TIME));
}

static void t_a_kit_without_need_sees_every_output(ctest_t *test) {
    CHECK(test, need_open_plain(&kit));
    CHECK_EQ_I64(test, need_step_due(&kit, 5, 0), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&kit.bench), 1);
    CHECK_EQ_U64(test, evtest_wake_count(&kit.bench), 0);
    CHECK(test, evtest_output(&kit.bench, 0, NULL, NULL));
}

static void t_a_kit_without_need_checks_nothing_of_the_wakes(ctest_t *test) {
    CHECK(test, need_open_plain(&kit));
    need_mode = NEED_MODE_SET_AFTER_TWO;
    CHECK_EQ_I64(test, need_step_due(&kit, 5, 0), EVTEST_OK);
    need_mode = NEED_MODE_TICK_SILENT;
    CHECK_EQ_I64(test, need_step_tick(&kit, 0, 1), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_need_fault(&kit), EVTEST_NEED_OK);
}

static void t_a_bench_that_is_not_open_has_no_wakes(ctest_t *test) {
    evtest_wake_record wake = {0};
    static evtest closed;
    CHECK_EQ_U64(test, evtest_wake_count(&closed), 0);
    CHECK(test, !evtest_wake(&closed, 0, &wake));
    CHECK_EQ_I64(test, evtest_kit_need_fault(NULL), EVTEST_NEED_OK);
}

CTEST_SUITE("need_wakes",
            {"outputs_skip_clock_wake_and_wakes_are_read_apart", t_outputs_skip_clock_wake_and_wakes_are_read_apart},
            {"a_wake_before_an_output_is_skipped", t_a_wake_before_an_output_is_skipped},
            {"a_wake_after_an_output_is_skipped", t_a_wake_after_an_output_is_skipped},
            {"the_only_output_compares_without_the_wake", t_the_only_output_compares_without_the_wake},
            {"a_wake_that_is_the_only_record_leaves_no_output", t_a_wake_that_is_the_only_record_leaves_no_output},
            {"outputs_caused_by_the_input_still_counts_the_wake", t_outputs_caused_by_the_input_still_counts_the_wake},
            {"a_kit_without_need_sees_every_output", t_a_kit_without_need_sees_every_output},
            {"a_kit_without_need_checks_nothing_of_the_wakes", t_a_kit_without_need_checks_nothing_of_the_wakes},
            {"a_bench_that_is_not_open_has_no_wakes", t_a_bench_that_is_not_open_has_no_wakes})
