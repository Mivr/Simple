#include "ctest/ctest.h"
#include "systems/venue/staff/contracts/tests/contracts_bench.h"

static void t_the_store_holds_8192_approved_rows(ctest_t *test) {
    bool all = true;
    CHECK(test, bench_scene());
    for (int count = 0; count < CONTRACTS_ROWS_CAP / CONTRACTS_STAGING_CAP; count++) {
        all = all && bench_approve_many(bench_month_after(count), CONTRACTS_STAGING_CAP) == BENCH_ACCEPTED;
    }
    CHECK(test, all);
    CHECK_EQ_U64(test, contracts_bench_book()->n_rows, CONTRACTS_ROWS_CAP);
    CHECK_EQ_U64(test, bench_approve_many(bench_month_after(40), 1), STAFF_CONTRACT_REASON_FULL);
    CHECK_EQ_U64(test, bench_approve_many(bench_month_after(3), 1), BENCH_ACCEPTED);
    CHECK_EQ_U64(test, contracts_bench_book()->n_rows, CONTRACTS_ROWS_CAP - CONTRACTS_STAGING_CAP + 1);
}

CTEST_SUITE("contracts_rows", {"the_store_holds_8192_approved_rows", t_the_store_holds_8192_approved_rows})
