#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/contracts/tests/contracts_bench.h"

static contracts_book local;

static void t_the_staging_holds_256_rows(ctest_t *test) {
    CHECK(test, bench_scene());
    CHECK_EQ_U64(test, bench_approve_many(contracts_bench_month("2026-11"), CONTRACTS_STAGING_CAP), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, contracts_bench_count(), CONTRACTS_STAGING_CAP / CONTRACTS_BATCH_ROWS + 2);
    CHECK_EQ_U64(test, contracts_bench_book()->n_rows, CONTRACTS_STAGING_CAP);
    CHECK_EQ_U64(test, bench_approve_many(contracts_bench_month("2026-12"), CONTRACTS_STAGING_CAP + 1),
                 STAFF_CONTRACT_REASON_FULL);
    CHECK_EQ_U64(test, contracts_bench_book()->n_staged, 0);
}

static void t_a_fact_the_fold_cannot_apply_is_counted(ctest_t *test) {
    staff_approval approval = {.month_day = contracts_bench_month("2026-11"), .person = BENCH_DECIDER, .shifts = 1};
    staff_role role = {.position = CONTRACTS_ROLES_CAP + 1};
    memset(&local, 0, sizeof local);
    CHECK(test, bench_fold_into(&local, STAFF_CONTRACTS_APPROVED, &approval, sizeof approval));
    CHECK(test, bench_fold_into(&local, STAFF_CONTRACTS_ROLE_SET, &role, sizeof role));
    CHECK_EQ_U64(test, local.n_rejected, 2);
    CHECK_EQ_U64(test, local.n_approvals, 0);
}

CTEST_SUITE("contracts_capacity",
    {"the_staging_holds_256_rows", t_the_staging_holds_256_rows},
    {"a_fact_the_fold_cannot_apply_is_counted", t_a_fact_the_fold_cannot_apply_is_counted})
