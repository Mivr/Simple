#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/club/staff/contracts/tests/cfx.h"

enum { ROW_MINUTES = 60, MINUTE_S = 60 };

static contracts_row_t g_rows[CONTRACTS_STAGING_CAP + 1];
static contracts_slice_t g_slice;

static int32_t month_after(int count) {
    int32_t month = cfx_month("2026-01");
    int index;
    for (index = 0; index < count; index++) month = eutime_month_next(month);
    return month;
}

static void make_rows(int32_t month_day, uint16_t count) {
    int64_t base = cfx_at("2026-01-01", 22, 0) + (int64_t)(month_day - cfx_month("2026-01")) * CFX_DAY;
    uint16_t index;
    for (index = 0; index < count; index++) {
        g_rows[index] = cfx_row(base + (int64_t)index * MINUTE_S, ROW_MINUTES, CFX_BEN, CFX_BAR, 1);
    }
}

static uint8_t stage_and_approve(int32_t month_day, uint16_t count) {
    uint8_t staged;
    make_rows(month_day, count);
    staged = cfx_stage(month_day, g_rows, count);
    if (staged != CFX_ACCEPTED) return staged;
    return cfx_approve_now(month_day, cfx_at("2025-12-01", 12, 0));
}

static void t_the_staging_holds_256_rows(ctest_t *test) {
    contracts_planned_t planned;
    CHECK(test, cfx_open());
    make_rows(cfx_month("2026-11"), CONTRACTS_STAGING_CAP + 1);
    CHECK_EQ_U64(test, cfx_stage(cfx_month("2026-11"), g_rows, CONTRACTS_STAGING_CAP), CFX_ACCEPTED);
    planned = cfx_planned(cfx_month("2026-11"), CONTRACTS_STAGING_CAP, &g_rows[CONTRACTS_STAGING_CAP], 1);
    CHECK_EQ_U64(test, cfx_outcome(CONTRACTS_PUT_PLANNED, &planned, sizeof planned, CONTRACTS_PLANNED_SET),
                 CONTRACTS_REJECT_FULL);
    CHECK_EQ_U64(test, cfx_contracts()->n_staged, CONTRACTS_STAGING_CAP);
    CHECK_EQ_U64(test, cfx_approve_now(cfx_month("2026-11"), cfx_at("2026-10-20", 12, 0)), CFX_ACCEPTED);
}

static void t_the_store_holds_240_approvals(ctest_t *test) {
    int count;
    bool all = true;
    CHECK(test, cfx_open());
    for (count = 0; count < CONTRACTS_APPROVALS_CAP; count++) {
        all = all && stage_and_approve(month_after(count), 1) == CFX_ACCEPTED;
    }
    CHECK(test, all);
    CHECK_EQ_U64(test, cfx_contracts()->n_approvals, CONTRACTS_APPROVALS_CAP);
    CHECK_EQ_U64(test, stage_and_approve(month_after(CONTRACTS_APPROVALS_CAP), 1), CONTRACTS_REJECT_FULL);
    CHECK_EQ_U64(test, stage_and_approve(month_after(7), 2), CFX_ACCEPTED);
    CHECK_EQ_U64(test, cfx_contracts()->n_approved_rows, CONTRACTS_APPROVALS_CAP + 1);
    CHECK_EQ_I64(test, cfx_contracts()->approvals[CONTRACTS_APPROVALS_CAP - 1].month_day,
                 month_after(CONTRACTS_APPROVALS_CAP - 1));
}

static void t_the_store_holds_8192_approved_rows(ctest_t *test) {
    int count;
    bool all = true;
    CHECK(test, cfx_open());
    for (count = 0; count < CONTRACTS_ROWS_CAP / CONTRACTS_STAGING_CAP; count++) {
        all = all && stage_and_approve(month_after(count), CONTRACTS_STAGING_CAP) == CFX_ACCEPTED;
    }
    CHECK(test, all);
    CHECK_EQ_U64(test, cfx_contracts()->n_approved_rows, CONTRACTS_ROWS_CAP);
    CHECK_EQ_U64(test, stage_and_approve(month_after(40), 1), CONTRACTS_REJECT_FULL);
    CHECK_EQ_U64(test, stage_and_approve(month_after(3), 1), CFX_ACCEPTED);
    CHECK_EQ_U64(test, cfx_contracts()->n_approved_rows, CONTRACTS_ROWS_CAP - CONTRACTS_STAGING_CAP + 1);
}

static void t_a_fact_the_fold_cannot_apply_is_counted(ctest_t *test) {
    contracts_approval_t approval = cfx_approval(cfx_month("2026-11"), cfx_at("2026-10-20", 12, 0), 1, 0);
    contracts_role_t role;
    memset(&g_slice, 0, sizeof g_slice);
    memset(&role, 0, sizeof role);
    cfx_fold(&g_slice, CONTRACTS_APPROVED, &approval, sizeof approval);
    role.position = CONTRACTS_ROLES_CAP + 1;
    cfx_fold(&g_slice, CONTRACTS_ROLE_SET, &role, sizeof role);
    CHECK_EQ_U64(test, g_slice.n_rejected, 2);
    CHECK_EQ_U64(test, g_slice.n_approvals, 0);
}

CTEST_SUITE("contracts_capacity",
    {"the_staging_holds_256_rows", t_the_staging_holds_256_rows},
    {"the_store_holds_240_approvals", t_the_store_holds_240_approvals},
    {"the_store_holds_8192_approved_rows", t_the_store_holds_8192_approved_rows},
    {"a_fact_the_fold_cannot_apply_is_counted", t_a_fact_the_fold_cannot_apply_is_counted})
