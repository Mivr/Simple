#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/labourwatch/tests/labourwatch_bench.h"

enum { TICKS = 24, FINDINGS = 3 };

static labourwatch_raises before;
static uint8_t finding[NOTIFY_SUBJECT_BYTES];

static bool short_rest_open(void) {
    bench_finding(BENCH_BEN, "2026-11-21", CONTRACTS_RULE_REST_SHORT, finding);
    return labourwatch_bench_scene() && bench_short_rest();
}

static void keep_before(void) {
    memcpy(&before, bench_raises(), sizeof before);
}

static bool quiet_at_us(int64_t time_us) {
    return labourwatch_bench_tick_us(time_us) == EVTEST_OK && labourwatch_bench_total() == 0 &&
           memcmp(&before, bench_raises(), sizeof before) == 0;
}

static void t_a_step_older_than_the_last_is_handled(ctest_t *test) {
    CHECK(test, short_rest_open());
    CHECK_EQ_I64(test, labourwatch_bench_tick(bench_noon("2026-12-06")), EVTEST_OK);
    CHECK_EQ_U64(test, labourwatch_bench_total(), 0);
    CHECK_EQ_I64(test, labourwatch_bench_tick(bench_noon("2026-11-24")), EVTEST_OK);
    CHECK(test, labourwatch_bench_raised_about(NOTIFY_KIND_LABOUR_FINDING, finding));
}

static void t_a_step_of_unknown_time_decides_nothing_that_needs_it(ctest_t *test) {
    CHECK(test, short_rest_open());
    keep_before();
    CHECK(test, quiet_at_us(INT64_MIN));
    CHECK_EQ_I64(test, labourwatch_bench_tick(bench_noon("2026-11-24")), EVTEST_OK);
    CHECK(test, labourwatch_bench_raised_about(NOTIFY_KIND_LABOUR_FINDING, finding));
}

static void t_a_tick_outside_the_old_seconds_range_raises_nothing(ctest_t *test) {
    CHECK(test, short_rest_open());
    keep_before();
    CHECK(test, quiet_at_us(0));
    CHECK(test, quiet_at_us(999999));
    CHECK(test, quiet_at_us(-labourwatch_bench_us(bench_noon("2026-11-24"))));
    CHECK(test, quiet_at_us(labourwatch_bench_us((int64_t)UINT32_MAX + 1)));
    CHECK(test, quiet_at_us(labourwatch_bench_us((int64_t)UINT32_MAX)));
    CHECK(test, quiet_at_us(INT64_MAX));
}

static void t_a_window_reaching_before_2000_raises_nothing(ctest_t *test) {
    bench_sales sales = {VENUE_MONEY_LANE_BAR, BENCH_H_2300, 30, 900};
    int32_t night = labourwatch_bench_day("2000-01-03");
    uint8_t subject[NOTIFY_SUBJECT_BYTES];
    bench_day_of("2000-01-03", subject);
    CHECK(test, labourwatch_bench_scene() && bench_role(BENCH_BAR, STAFF_ROLE_BAR));
    CHECK(test, labourwatch_bench_receipts(night, &sales) && bench_final(night));
    keep_before();
    CHECK(test, quiet_at_us(labourwatch_bench_us(bench_noon("2000-01-10"))));
    CHECK_EQ_I64(test, labourwatch_bench_tick(bench_noon("2000-01-16")), EVTEST_OK);
    CHECK(test, labourwatch_bench_raised_about(NOTIFY_KIND_COVERAGE, subject));
    CHECK(test, bench_titled("Staffing 2000-01-03"));
}

static void t_each_tick_opens_one_notification_and_never_a_pair_twice(ctest_t *test) {
    uint32_t raised = 0;
    CHECK(test, short_rest_open() && bench_unstaffed_final_night());
    for (uint32_t tick = 0; tick < TICKS; tick++) {
        CHECK_EQ_I64(test, labourwatch_bench_tick(bench_noon("2026-11-25") + (int64_t)tick * BENCH_HOUR), EVTEST_OK);
        CHECK(test, labourwatch_bench_count(VENUE_FOREIGN_NOTIFY_RAISE) <= 1);
        raised += labourwatch_bench_count(VENUE_FOREIGN_NOTIFY_RAISE);
        CHECK_EQ_I64(test, bench_open_what_was_raised(), EVTEST_OK);
    }
    CHECK_EQ_U64(test, raised, FINDINGS);
    CHECK_EQ_U64(test, labourwatch_raised_count(bench_raises()), FINDINGS);
    CHECK(test, labourwatch_raised(bench_raises(), NOTIFY_KIND_LABOUR_FINDING, finding));
}

static void t_a_notification_marked_done_is_not_raised_again(ctest_t *test) {
    CHECK(test, short_rest_open());
    CHECK_EQ_I64(test, labourwatch_bench_tick(bench_noon("2026-11-23")), EVTEST_OK);
    CHECK(test, labourwatch_bench_raised_about(NOTIFY_KIND_LABOUR_FINDING, finding));
    CHECK_EQ_I64(test, labourwatch_bench_opened(NOTIFY_KIND_LABOUR_FINDING, finding), EVTEST_OK);
    for (uint32_t tick = 1; tick < TICKS; tick++) {
        CHECK_EQ_I64(test, labourwatch_bench_tick(bench_noon("2026-11-23") + (int64_t)tick * BENCH_HOUR), EVTEST_OK);
        CHECK_EQ_U64(test, labourwatch_bench_total(), 0);
    }
}

static void t_a_converted_seed_raises_nothing_new_in_a_day_of_ticks(ctest_t *test) {
    uint8_t month[NOTIFY_SUBJECT_BYTES];
    uint8_t night[NOTIFY_SUBJECT_BYTES];
    bench_month_of("2026-12", month);
    bench_day_of("2026-11-19", night);
    CHECK(test, short_rest_open() && bench_unstaffed_final_night());
    CHECK_EQ_I64(test, labourwatch_bench_opened(NOTIFY_KIND_LABOUR_FINDING, finding), EVTEST_OK);
    CHECK_EQ_I64(test, labourwatch_bench_opened(NOTIFY_KIND_SCHEDULE_UNAPPROVED, month), EVTEST_OK);
    CHECK_EQ_I64(test, labourwatch_bench_opened(NOTIFY_KIND_COVERAGE, night), EVTEST_OK);
    for (uint32_t tick = 0; tick < TICKS; tick++) {
        CHECK_EQ_I64(test, labourwatch_bench_tick(bench_noon("2026-11-25") + (int64_t)tick * BENCH_HOUR), EVTEST_OK);
        CHECK_EQ_U64(test, labourwatch_bench_total(), 0);
    }
}

CTEST_SUITE("labourwatch_time",
            {"a_step_older_than_the_last_is_handled", t_a_step_older_than_the_last_is_handled},
            {"a_step_of_unknown_time_decides_nothing_that_needs_it",
             t_a_step_of_unknown_time_decides_nothing_that_needs_it},
            {"a_tick_outside_the_old_seconds_range_raises_nothing",
             t_a_tick_outside_the_old_seconds_range_raises_nothing},
            {"a_window_reaching_before_2000_raises_nothing", t_a_window_reaching_before_2000_raises_nothing},
            {"each_tick_opens_one_notification_and_never_a_pair_twice",
             t_each_tick_opens_one_notification_and_never_a_pair_twice},
            {"a_notification_marked_done_is_not_raised_again", t_a_notification_marked_done_is_not_raised_again},
            {"a_converted_seed_raises_nothing_new_in_a_day_of_ticks",
             t_a_converted_seed_raises_nothing_new_in_a_day_of_ticks})
