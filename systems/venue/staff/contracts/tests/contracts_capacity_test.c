#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/contracts/tests/contracts_bench.h"

enum { ROW_MINUTES = 60, MINUTE_S = 60 };

static staff_schedule_row rows[CONTRACTS_STAGING_CAP + 1];
static contracts_book local;

static int32_t month_after(int count) {
    int32_t month = bench_month("2026-01");
    for (int index = 0; index < count; index++) month = eutime_month_next(month);
    return month;
}

static void make_rows(int32_t month_day, uint16_t count) {
    int64_t base = bench_at("2026-01-01", 22, 0) + (int64_t)(month_day - bench_month("2026-01")) * BENCH_DAY;
    for (uint16_t index = 0; index < count; index++) {
        rows[index] = bench_row(base + (int64_t)index * MINUTE_S, ROW_MINUTES, BENCH_BEN, BENCH_BAR, 1);
    }
}

static uint8_t stage_and_approve(int32_t month_day, uint16_t count) {
    make_rows(month_day, count);
    return bench_stage_and_approve(month_day, rows, count, bench_at("2025-12-01", 12, 0));
}

static void t_the_staging_holds_256_rows(ctest_t *test) {
    CHECK(test, bench_scene());
    CHECK_EQ_U64(test, stage_and_approve(bench_month("2026-11"), CONTRACTS_STAGING_CAP), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, bench_count(), CONTRACTS_STAGING_CAP / CONTRACTS_BATCH_ROWS + 2);
    CHECK_EQ_U64(test, bench_book()->n_rows, CONTRACTS_STAGING_CAP);
    CHECK_EQ_U64(test, stage_and_approve(bench_month("2026-12"), CONTRACTS_STAGING_CAP + 1),
                 STAFF_CONTRACT_REASON_FULL);
    CHECK_EQ_U64(test, bench_book()->n_staged, 0);
}

static void t_the_store_holds_240_approvals(ctest_t *test) {
    bool all = true;
    CHECK(test, bench_scene());
    for (int count = 0; count < CONTRACTS_APPROVALS_CAP; count++) {
        all = all && stage_and_approve(month_after(count), 1) == BENCH_ACCEPTED;
    }
    CHECK(test, all);
    CHECK_EQ_U64(test, bench_book()->n_approvals, CONTRACTS_APPROVALS_CAP);
    CHECK_EQ_U64(test, stage_and_approve(month_after(CONTRACTS_APPROVALS_CAP), 1), STAFF_CONTRACT_REASON_FULL);
    CHECK_EQ_U64(test, stage_and_approve(month_after(7), 2), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, bench_book()->n_rows, CONTRACTS_APPROVALS_CAP + 1);
    CHECK_EQ_I64(test, bench_book()->approval[CONTRACTS_APPROVALS_CAP - 1].month_day,
                 month_after(CONTRACTS_APPROVALS_CAP - 1));
}

static void t_the_store_holds_8192_approved_rows(ctest_t *test) {
    bool all = true;
    CHECK(test, bench_scene());
    for (int count = 0; count < CONTRACTS_ROWS_CAP / CONTRACTS_STAGING_CAP; count++) {
        all = all && stage_and_approve(month_after(count), CONTRACTS_STAGING_CAP) == BENCH_ACCEPTED;
    }
    CHECK(test, all);
    CHECK_EQ_U64(test, bench_book()->n_rows, CONTRACTS_ROWS_CAP);
    CHECK_EQ_U64(test, stage_and_approve(month_after(40), 1), STAFF_CONTRACT_REASON_FULL);
    CHECK_EQ_U64(test, stage_and_approve(month_after(3), 1), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, bench_book()->n_rows, CONTRACTS_ROWS_CAP - CONTRACTS_STAGING_CAP + 1);
}

static void t_a_fact_the_fold_cannot_apply_is_counted(ctest_t *test) {
    staff_approval approval = {.month_day = bench_month("2026-11"), .person = BENCH_DECIDER, .shifts = 1};
    staff_role role = {.position = CONTRACTS_ROLES_CAP + 1};
    memset(&local, 0, sizeof local);
    CHECK(test, bench_fold_into(&local, STAFF_CONTRACTS_APPROVED, &approval, sizeof approval));
    CHECK(test, bench_fold_into(&local, STAFF_CONTRACTS_ROLE_SET, &role, sizeof role));
    CHECK_EQ_U64(test, local.n_rejected, 2);
    CHECK_EQ_U64(test, local.n_approvals, 0);
}

CTEST_SUITE("contracts_capacity",
    {"the_staging_holds_256_rows", t_the_staging_holds_256_rows},
    {"the_store_holds_240_approvals", t_the_store_holds_240_approvals},
    {"the_store_holds_8192_approved_rows", t_the_store_holds_8192_approved_rows},
    {"a_fact_the_fold_cannot_apply_is_counted", t_a_fact_the_fold_cannot_apply_is_counted})
