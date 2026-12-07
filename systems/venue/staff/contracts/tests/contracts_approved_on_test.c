#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/contracts/tests/contracts_bench.h"

enum { SHIFT_MINUTES = 480, MICROSECONDS = 1000000 };

static staff_schedule_row rows[1];

static int32_t november(void) {
    return contracts_bench_month("2026-11");
}

static int32_t december(void) {
    return contracts_bench_month("2026-12");
}

static void make_row(const char *night) {
    rows[0] = contracts_bench_row(bench_at(night, 22, 0), SHIFT_MINUTES, BENCH_BEN, (bench_place){BENCH_BAR, 1});
}

static bool stored_approval(int64_t time_us) {
    staff_planned planned = {.month_day = november(), .index = 0, .row_count = 1};
    staff_approval approval = {.hash = 7, .month_day = november(), .person = BENCH_DECIDER, .shifts = 1,
                               .minutes = SHIFT_MINUTES};
    if (!bench_fold_planned(&planned, rows)) return false;
    return contracts_bench_fold_at(STAFF_CONTRACTS_APPROVED, &approval, sizeof approval, time_us);
}

static void t_an_approval_keeps_the_local_day_of_its_step(ctest_t *test) {
    CHECK(test, bench_scene());
    make_row("2026-11-06");
    CHECK_EQ_U64(test, bench_stage_and_approve(november(), rows, 1, bench_at("2026-10-29", 0, 30)), BENCH_ACCEPTED);
    CHECK_EQ_I64(test, contracts_approved_on(contracts_bench_book(), november()), contracts_bench_day("2026-10-29"));
    CHECK_EQ_I64(test, contracts_approved_on(contracts_bench_book(), december()), 0);
    CHECK_EQ_I64(test, contracts_approved_on(contracts_bench_book(), november() + 1), 0);
    CHECK_EQ_I64(test, contracts_approved_on(NULL, november()), 0);
}

static void t_an_approval_of_unknown_or_non_positive_time_keeps_no_day(ctest_t *test) {
    const int64_t times[] = {INT64_MIN, -5 * (int64_t)BENCH_DAY * MICROSECONDS, 0, -1};
    const int64_t known = contracts_bench_seconds(bench_at("2026-10-20", 12, 0));
    CHECK(test, bench_scene());
    make_row("2026-11-06");
    for (unsigned index = 0; index < sizeof times / sizeof times[0]; index++) {
        CHECK(test, stored_approval(known));
        CHECK_EQ_I64(test, contracts_approved_on(contracts_bench_book(), november()), contracts_bench_day("2026-10-20"));
        CHECK(test, stored_approval(times[index]));
        CHECK_EQ_I64(test, contracts_approved_on(contracts_bench_book(), november()), 0);
        CHECK_EQ_U64(test, contracts_approval_of(contracts_bench_book(), november())->shifts, 1);
    }
    CHECK_EQ_U64(test, contracts_bench_book()->n_rejected, 0);
}

static void t_the_same_day_changes_nothing_and_another_day_moves_it(ctest_t *test) {
    CHECK(test, bench_scene());
    make_row("2026-11-06");
    CHECK_EQ_U64(test, bench_stage_and_approve(november(), rows, 1, bench_at("2026-10-20", 9, 0)), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, bench_stage_and_approve(november(), rows, 1, bench_at("2026-10-20", 18, 0)), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, contracts_bench_book()->n_approvals_made, 1);
    CHECK_EQ_U64(test, contracts_bench_book()->n_staged, 1);
    CHECK_EQ_I64(test, contracts_approved_on(contracts_bench_book(), november()), contracts_bench_day("2026-10-20"));
    CHECK_EQ_U64(test, bench_stage_and_approve(november(), rows, 1, bench_at("2026-10-27", 12, 0)), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, contracts_bench_book()->n_approvals_made, 2);
    CHECK_EQ_U64(test, contracts_bench_book()->n_staged, 0);
    CHECK_EQ_U64(test, contracts_bench_book()->n_rows, 1);
    CHECK_EQ_I64(test, contracts_approved_on(contracts_bench_book(), november()), contracts_bench_day("2026-10-27"));
}

static void t_an_earlier_month_approved_later_moves_the_days_along(ctest_t *test) {
    CHECK(test, bench_scene());
    make_row("2026-12-04");
    CHECK_EQ_U64(test, bench_stage_and_approve(december(), rows, 1, bench_at("2026-11-20", 12, 0)), BENCH_ACCEPTED);
    make_row("2026-11-06");
    CHECK_EQ_U64(test, bench_stage_and_approve(november(), rows, 1, bench_at("2026-10-25", 12, 0)), BENCH_ACCEPTED);
    CHECK_EQ_I64(test, contracts_bench_book()->approval[0].month_day, november());
    CHECK_EQ_I64(test, contracts_approved_on(contracts_bench_book(), november()), contracts_bench_day("2026-10-25"));
    CHECK_EQ_I64(test, contracts_approved_on(contracts_bench_book(), december()), contracts_bench_day("2026-11-20"));
    CHECK_EQ_I64(test, evtest_kit_refold(contracts_bench_kit()), EVTEST_OK);
    CHECK_EQ_I64(test, contracts_approved_on(contracts_bench_book(), december()), contracts_bench_day("2026-11-20"));
}

CTEST_SUITE("contracts_approved_on",
    {"an_approval_keeps_the_local_day_of_its_step", t_an_approval_keeps_the_local_day_of_its_step},
    {"an_approval_of_unknown_or_non_positive_time_keeps_no_day",
     t_an_approval_of_unknown_or_non_positive_time_keeps_no_day},
    {"the_same_day_changes_nothing_and_another_day_moves_it",
     t_the_same_day_changes_nothing_and_another_day_moves_it},
    {"an_earlier_month_approved_later_moves_the_days_along", t_an_earlier_month_approved_later_moves_the_days_along})
