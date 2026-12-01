#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/staff/contracts/tests/cfx.h"

enum { ROWS = 5, SHIFT_MINUTES = 480 };

static contracts_row_t g_rows[ROWS];

static int32_t november(void) {
    return cfx_month("2026-11");
}

static int32_t december(void) {
    return cfx_month("2026-12");
}

static void make_rows(const char *first_night, uint16_t count) {
    uint16_t index;
    for (index = 0; index < count && index < ROWS; index++) {
        g_rows[index] = cfx_row(cfx_at(first_night, 22, 0) + (int64_t)index * CFX_DAY, SHIFT_MINUTES,
                                index % 2 == 0 ? CFX_BEN : CFX_CAI, CFX_BAR, 1);
    }
}

static uint8_t planned_outcome(const contracts_planned_t *planned) {
    return cfx_outcome(CONTRACTS_PUT_PLANNED, planned, sizeof *planned, CONTRACTS_PLANNED_SET);
}

static uint8_t approval_outcome(const contracts_approval_t *approval) {
    return cfx_outcome(CONTRACTS_APPROVE, approval, sizeof *approval, CONTRACTS_APPROVED);
}

static int64_t before_month(int32_t month_day) {
    return cfx_at("2026-10-28", 12, 0) + (int64_t)(month_day - november()) * CFX_DAY;
}

static void t_rows_staged_in_order_build_the_month(ctest_t *test) {
    CHECK(test, cfx_open());
    make_rows("2026-11-06", 3);
    CHECK_EQ_U64(test, cfx_stage(november(), g_rows, 3), CFX_ACCEPTED);
    CHECK_EQ_U64(test, cfx_contracts()->n_staged, 3);
    CHECK_EQ_I64(test, cfx_contracts()->staging_month, november());
    CHECK_EQ_MEM(test, cfx_contracts()->staging, 3 * sizeof g_rows[0], g_rows, 3 * sizeof g_rows[0]);
}

static void t_a_gap_or_a_row_out_of_order_is_staging(ctest_t *test) {
    contracts_planned_t planned;
    CHECK(test, cfx_open());
    make_rows("2026-11-06", 4);
    CHECK_EQ_U64(test, cfx_stage(november(), g_rows, 2), CFX_ACCEPTED);
    planned = cfx_planned(november(), 3, &g_rows[2], 2);
    CHECK_EQ_U64(test, planned_outcome(&planned), CONTRACTS_REJECT_STAGING);
    planned = cfx_planned(november(), 2, &g_rows[0], 1);
    CHECK_EQ_U64(test, planned_outcome(&planned), CONTRACTS_REJECT_STAGING);
    planned = cfx_planned(december(), 2, &g_rows[2], 2);
    CHECK_EQ_U64(test, planned_outcome(&planned), CONTRACTS_REJECT_STAGING);
    planned = cfx_planned(november(), 2, &g_rows[2], 2);
    planned.rows[1] = g_rows[2];
    CHECK_EQ_U64(test, planned_outcome(&planned), CONTRACTS_REJECT_STAGING);
    planned = cfx_planned(november(), 2, &g_rows[2], 2);
    CHECK_EQ_U64(test, planned_outcome(&planned), CFX_ACCEPTED);
    CHECK_EQ_U64(test, cfx_contracts()->n_staged, 4);
}

static void t_index_zero_restarts_the_staging(ctest_t *test) {
    CHECK(test, cfx_open());
    make_rows("2026-11-06", 4);
    CHECK_EQ_U64(test, cfx_stage(november(), g_rows, 4), CFX_ACCEPTED);
    CHECK_EQ_U64(test, cfx_stage(december(), g_rows, 1), CFX_ACCEPTED);
    CHECK_EQ_U64(test, cfx_contracts()->n_staged, 1);
    CHECK_EQ_I64(test, cfx_contracts()->staging_month, december());
    CHECK_EQ_U64(test, cfx_contracts()->staging[1].person, 0);
    CHECK_EQ_I64(test, cfx_contracts()->staging[3].start_utc, 0);
}

static void t_a_planned_event_outside_its_limits_is_refused(ctest_t *test) {
    contracts_planned_t planned;
    CHECK(test, cfx_open());
    make_rows("2026-11-06", 2);
    planned = cfx_planned(november(), 0, g_rows, 2), planned.count = 0;
    CHECK_EQ_U64(test, planned_outcome(&planned), CONTRACTS_REJECT_BAD_FIELD);
    planned = cfx_planned(november(), 0, g_rows, 2), planned.count = 3;
    CHECK_EQ_U64(test, planned_outcome(&planned), CONTRACTS_REJECT_BAD_FIELD);
    planned = cfx_planned(november(), 0, g_rows, 1), planned.rows[0].end_utc = planned.rows[0].start_utc;
    CHECK_EQ_U64(test, planned_outcome(&planned), CONTRACTS_REJECT_BAD_FIELD);
    planned = cfx_planned(november(), 0, g_rows, 1), planned.rows[0].end_utc += CFX_DAY;
    CHECK_EQ_U64(test, planned_outcome(&planned), CONTRACTS_REJECT_BAD_FIELD);
    planned = cfx_planned(november(), 0, g_rows, 1), planned.rows[0].position = 0;
    CHECK_EQ_U64(test, planned_outcome(&planned), CONTRACTS_REJECT_BAD_FIELD);
    planned = cfx_planned(november(), 0, g_rows, 1), planned.rows[1].slot = 1;
    CHECK_EQ_U64(test, planned_outcome(&planned), CONTRACTS_REJECT_BAD_FIELD);
    planned = cfx_planned(november(), 0, g_rows, 1), planned.rows[0].reserved2 = 1;
    CHECK_EQ_U64(test, planned_outcome(&planned), CONTRACTS_REJECT_BAD_FIELD);
    planned = cfx_planned(november() + 1, 0, g_rows, 1);
    CHECK_EQ_U64(test, planned_outcome(&planned), CONTRACTS_REJECT_BAD_DATE);
    planned = cfx_planned(november(), 0, g_rows, 1), planned.rows[0].person = 99;
    CHECK_EQ_U64(test, planned_outcome(&planned), CONTRACTS_REJECT_UNKNOWN);
    CHECK_EQ_U64(test, cfx_contracts()->n_staged, 0);
}

static void t_an_approval_moves_the_staged_rows_and_empties_the_staging(ctest_t *test) {
    const contracts_row_t *rows[ROWS];
    CHECK(test, cfx_open());
    make_rows("2026-11-06", 3);
    CHECK_EQ_U64(test, cfx_stage(november(), g_rows, 3), CFX_ACCEPTED);
    CHECK_EQ_U64(test, cfx_approve_now(november(), before_month(november())), CFX_ACCEPTED);
    CHECK_EQ_U64(test, cfx_contracts()->n_staged, 0);
    CHECK_EQ_I64(test, cfx_contracts()->staging_month, 0);
    CHECK_EQ_U64(test, cfx_contracts()->n_approved_rows, 3);
    CHECK_EQ_U64(test, cfx_contracts()->approvals_made, 1);
    CHECK_EQ_U64(test, contracts_approval(cfx_contracts(), november())->shifts, 3);
    CHECK_EQ_U64(test, contracts_approval(cfx_contracts(), november())->late, 0);
    CHECK_EQ_U64(test, contracts_approved_rows(cfx_contracts(), november(), 1, rows, ROWS), 2);
    CHECK_EQ_MEM(test, rows[0], sizeof g_rows[1], &g_rows[1], sizeof g_rows[1]);
    CHECK_EQ_MEM(test, rows[1], sizeof g_rows[2], &g_rows[2], sizeof g_rows[2]);
}

static void t_an_approval_that_does_not_match_the_staged_rows_is_staging(ctest_t *test) {
    contracts_approval_t approval;
    CHECK(test, cfx_open());
    make_rows("2026-11-06", 3);
    approval = cfx_approval(november(), before_month(november()), 3, cfx_hash(g_rows, 3));
    CHECK_EQ_U64(test, approval_outcome(&approval), CONTRACTS_REJECT_STAGING);
    CHECK_EQ_U64(test, cfx_stage(november(), g_rows, 3), CFX_ACCEPTED);
    approval = cfx_approval(november(), before_month(november()), 2, cfx_hash(g_rows, 2));
    CHECK_EQ_U64(test, approval_outcome(&approval), CONTRACTS_REJECT_STAGING);
    approval = cfx_approval(november(), before_month(november()), 3, cfx_hash(g_rows, 3) ^ 1u);
    CHECK_EQ_U64(test, approval_outcome(&approval), CONTRACTS_REJECT_STAGING);
    approval = cfx_approval(december(), before_month(november()), 3, cfx_hash(g_rows, 3));
    CHECK_EQ_U64(test, approval_outcome(&approval), CONTRACTS_REJECT_STAGING);
    approval = cfx_approval(november(), before_month(november()), 3, cfx_hash(g_rows, 3));
    CHECK_EQ_U64(test, approval_outcome(&approval), CFX_ACCEPTED);
}

static void t_an_approval_outside_its_limits_is_refused(ctest_t *test) {
    contracts_approval_t approval;
    CHECK(test, cfx_open());
    make_rows("2026-11-06", 1);
    CHECK_EQ_U64(test, cfx_stage(november(), g_rows, 1), CFX_ACCEPTED);
    approval = cfx_approval(november(), before_month(november()), 1, cfx_hash(g_rows, 1));
    approval.person = 0;
    CHECK_EQ_U64(test, approval_outcome(&approval), CONTRACTS_REJECT_BAD_FIELD);
    approval = cfx_approval(november(), 0, 1, cfx_hash(g_rows, 1));
    CHECK_EQ_U64(test, approval_outcome(&approval), CONTRACTS_REJECT_BAD_FIELD);
    approval = cfx_approval(november(), before_month(november()), 1, cfx_hash(g_rows, 1));
    approval.late = 1;
    CHECK_EQ_U64(test, approval_outcome(&approval), CONTRACTS_REJECT_BAD_FIELD);
    approval.late = 0;
    approval.reserved[6] = 1;
    CHECK_EQ_U64(test, approval_outcome(&approval), CONTRACTS_REJECT_BAD_FIELD);
    approval = cfx_approval(november() + 3, before_month(november()), 1, cfx_hash(g_rows, 1));
    CHECK_EQ_U64(test, approval_outcome(&approval), CONTRACTS_REJECT_BAD_DATE);
    CHECK_EQ_U64(test, cfx_contracts()->n_approvals, 0);
}

static void t_an_approval_on_the_first_day_of_the_month_is_late(ctest_t *test) {
    CHECK(test, cfx_open());
    make_rows("2026-11-06", 1);
    CHECK_EQ_U64(test, cfx_stage(november(), g_rows, 1), CFX_ACCEPTED);
    CHECK_EQ_U64(test, cfx_approve_now(november(), cfx_at("2026-11-01", 0, 30)), CFX_ACCEPTED);
    CHECK_EQ_U64(test, contracts_approval(cfx_contracts(), november())->late, 1);
}

static void t_a_re_approval_replaces_only_that_months_rows(ctest_t *test) {
    const contracts_row_t *rows[ROWS];
    CHECK(test, cfx_open());
    make_rows("2026-12-04", 2);
    CHECK_EQ_U64(test, cfx_stage(december(), g_rows, 2), CFX_ACCEPTED);
    CHECK_EQ_U64(test, cfx_approve_now(december(), before_month(december())), CFX_ACCEPTED);
    make_rows("2026-11-06", 3);
    CHECK_EQ_U64(test, cfx_stage(november(), g_rows, 3), CFX_ACCEPTED);
    CHECK_EQ_U64(test, cfx_approve_now(november(), before_month(november())), CFX_ACCEPTED);
    CHECK_EQ_I64(test, cfx_contracts()->approvals[0].month_day, november());
    CHECK_EQ_U64(test, cfx_contracts()->n_approved_rows, 5);
    make_rows("2026-11-13", 1);
    CHECK_EQ_U64(test, cfx_stage(november(), g_rows, 1), CFX_ACCEPTED);
    CHECK_EQ_U64(test, cfx_approve_now(november(), before_month(november()) + CFX_HOUR), CFX_ACCEPTED);
    CHECK_EQ_U64(test, cfx_contracts()->n_approvals, 2);
    CHECK_EQ_U64(test, cfx_contracts()->approvals_made, 3);
    CHECK_EQ_U64(test, cfx_contracts()->n_approved_rows, 3);
    CHECK_EQ_U64(test, contracts_approved_rows(cfx_contracts(), november(), 0, rows, ROWS), 1);
    CHECK_EQ_MEM(test, rows[0], sizeof g_rows[0], &g_rows[0], sizeof g_rows[0]);
    CHECK_EQ_U64(test, contracts_approved_rows(cfx_contracts(), december(), 0, rows, ROWS), 2);
    CHECK_EQ_I64(test, rows[0]->start_utc, cfx_at("2026-12-04", 22, 0));
    CHECK_EQ_U64(test, cfx_contracts()->approved_rows[3].person, 0);
}

CTEST_SUITE("contracts_schedule",
    {"rows_staged_in_order_build_the_month", t_rows_staged_in_order_build_the_month},
    {"a_gap_or_a_row_out_of_order_is_staging", t_a_gap_or_a_row_out_of_order_is_staging},
    {"index_zero_restarts_the_staging", t_index_zero_restarts_the_staging},
    {"a_planned_event_outside_its_limits_is_refused", t_a_planned_event_outside_its_limits_is_refused},
    {"an_approval_moves_the_staged_rows_and_empties_the_staging",
     t_an_approval_moves_the_staged_rows_and_empties_the_staging},
    {"an_approval_that_does_not_match_the_staged_rows_is_staging",
     t_an_approval_that_does_not_match_the_staged_rows_is_staging},
    {"an_approval_outside_its_limits_is_refused", t_an_approval_outside_its_limits_is_refused},
    {"an_approval_on_the_first_day_of_the_month_is_late", t_an_approval_on_the_first_day_of_the_month_is_late},
    {"a_re_approval_replaces_only_that_months_rows", t_a_re_approval_replaces_only_that_months_rows})
