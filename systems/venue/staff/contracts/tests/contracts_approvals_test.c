#include "ctest/ctest.h"
#include "systems/venue/staff/contracts/tests/contracts_bench.h"

static void t_the_store_holds_240_approvals(ctest_t *test) {
    bool all = true;
    CHECK(test, bench_scene());
    for (int count = 0; count < CONTRACTS_APPROVALS_CAP; count++) {
        all = all && bench_approve_many(bench_month_after(count), 1) == BENCH_ACCEPTED;
    }
    CHECK(test, all);
    CHECK_EQ_U64(test, contracts_bench_book()->n_approvals, CONTRACTS_APPROVALS_CAP);
    CHECK_EQ_U64(test, bench_approve_many(bench_month_after(CONTRACTS_APPROVALS_CAP), 1), STAFF_CONTRACT_REASON_FULL);
    CHECK_EQ_U64(test, bench_approve_many(bench_month_after(7), 2), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, contracts_bench_book()->n_rows, CONTRACTS_APPROVALS_CAP + 1);
    CHECK_EQ_I64(test, contracts_bench_book()->approval[CONTRACTS_APPROVALS_CAP - 1].month_day,
                 bench_month_after(CONTRACTS_APPROVALS_CAP - 1));
}

CTEST_SUITE("contracts_approvals", {"the_store_holds_240_approvals", t_the_store_holds_240_approvals})
