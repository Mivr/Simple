#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_sales_shared/tests/money_sales_shared_bench.h"

enum { NIGHT = BENCH_NIGHT, MARK = 1796000000 };

static money_sales_shared_sales kept;

static evtest_rc step_totals(uint16_t kind, int32_t night) {
    money_sales_night_totals totals = bench_totals_of(night, 700, 300);
    return sales_shared_bench_step(kind, &totals, sizeof totals);
}

static evtest_rc step_mark(void) {
    money_sales_mark mark = {.up_to_utc = MARK};
    return sales_shared_bench_step(MONEY_SALES_TAKEN_UP_TO, &mark, sizeof mark);
}

static evtest_rc step_rejected(void) {
    money_sales_rejected rejected = {.receipt = 5, .night = NIGHT, .command = MONEY_SALES_COMMAND_RECEIPT,
                                     .reason = MONEY_SALES_SHARED_REJECT_TOO_OLD};
    return sales_shared_bench_step(MONEY_SALES_REJECTED, &rejected, sizeof rejected);
}

static void t_a_refused_step_still_copies_the_fact(ctest_t *test) {
    money_sales_receipt sale = sales_shared_bench_sale(11, NIGHT);
    CHECK(test, sales_shared_bench_open());
    sales_shared_bench_refusing(true);
    CHECK_EQ_I64(test, bench_put_step(&sale), EVTEST_REFUSED);
    CHECK(test, money_sales_shared_night_of(bench_sales(), NIGHT) != NULL);
    CHECK(test, money_sales_shared_receipt(bench_sales(), 11) != NULL);
    CHECK_EQ_U64(test, money_sales_shared_night_of(bench_sales(), NIGHT)->receipts, 1);
    CHECK_EQ_U64(test, bench_sales()->n_rejected, 0);
}

static void t_a_refused_totals_step_still_copies_the_fact(ctest_t *test) {
    CHECK(test, sales_shared_bench_open());
    sales_shared_bench_refusing(true);
    CHECK_EQ_I64(test, step_totals(MONEY_SALES_NIGHT_TOTALS_SET, NIGHT), EVTEST_REFUSED);
    CHECK_EQ_I64(test, money_sales_shared_night_of(bench_sales(), NIGHT)->bar_cents, 700);
    CHECK_EQ_I64(test, step_totals(MONEY_SALES_NIGHT_TOTALS_DROPPED, NIGHT), EVTEST_REFUSED);
    CHECK_EQ_U64(test, money_sales_shared_night_of(bench_sales(), NIGHT)->source, MONEY_SOURCE_NONE);
    CHECK_EQ_U64(test, money_sales_shared_night_of(bench_sales(), NIGHT)->totals_dropped, 1);
}

static void t_a_refused_mark_and_rejection_step_still_copy_the_fact(ctest_t *test) {
    money_sales_receipt sale = sales_shared_bench_sale(11, NIGHT);
    CHECK(test, sales_shared_bench_open());
    CHECK_EQ_I64(test, bench_put(&sale), EVTEST_OK);
    sales_shared_bench_refusing(true);
    CHECK_EQ_I64(test, step_mark(), EVTEST_REFUSED);
    CHECK_EQ_I64(test, money_sales_shared_taken_up_to(bench_sales()), MARK);
    CHECK_EQ_I64(test, step_rejected(), EVTEST_REFUSED);
    CHECK_EQ_U64(test, bench_sales()->n_rejected, 1);
    CHECK_EQ_U64(test, money_sales_shared_night_of(bench_sales(), NIGHT)->refused, 1);
}

static void t_a_refused_step_changes_only_what_the_fact_carries(ctest_t *test) {
    static money_sales_shared_sales expected;
    money_sales_receipt sale = sales_shared_bench_sale(11, NIGHT);
    CHECK(test, sales_shared_bench_open());
    sales_shared_bench_refusing(true);
    CHECK_EQ_I64(test, bench_put_step(&sale), EVTEST_REFUSED);
    sales_shared_bench_refusing(false);
    memcpy(&expected, bench_sales(), sizeof expected);
    CHECK_EQ_I64(test, bench_put_step(&sale), EVTEST_OK);
    CHECK_EQ_MEM(test, bench_sales(), sizeof expected, &expected, sizeof expected);
}

static void t_a_step_that_is_not_refused_copies_the_fact(ctest_t *test) {
    money_sales_receipt sale = sales_shared_bench_sale(11, NIGHT);
    CHECK(test, sales_shared_bench_open());
    CHECK_EQ_I64(test, bench_put_step(&sale), EVTEST_OK);
    CHECK_EQ_I64(test, step_mark(), EVTEST_OK);
    CHECK(test, money_sales_shared_receipt(bench_sales(), 11) != NULL);
    CHECK_EQ_I64(test, money_sales_shared_taken_up_to(bench_sales()), MARK);
}

static void t_a_refused_step_leaves_a_state_that_refolds_the_same(ctest_t *test) {
    money_sales_receipt sale = sales_shared_bench_sale(11, NIGHT);
    CHECK(test, sales_shared_bench_open());
    sales_shared_bench_refusing(true);
    CHECK_EQ_I64(test, bench_put_step(&sale), EVTEST_REFUSED);
    CHECK_EQ_I64(test, step_mark(), EVTEST_REFUSED);
    memcpy(&kept, bench_sales(), sizeof kept);
    CHECK(test, sales_shared_bench_refold());
    CHECK_EQ_MEM(test, bench_sales(), sizeof kept, &kept, sizeof kept);
}

CTEST_SUITE("money_sales_shared_refused",
    {"a_refused_step_still_copies_the_fact", t_a_refused_step_still_copies_the_fact},
    {"a_refused_totals_step_still_copies_the_fact", t_a_refused_totals_step_still_copies_the_fact},
    {"a_refused_mark_and_rejection_step_still_copy_the_fact",
     t_a_refused_mark_and_rejection_step_still_copy_the_fact},
    {"a_refused_step_changes_only_what_the_fact_carries", t_a_refused_step_changes_only_what_the_fact_carries},
    {"a_step_that_is_not_refused_copies_the_fact", t_a_step_that_is_not_refused_copies_the_fact},
    {"a_refused_step_leaves_a_state_that_refolds_the_same", t_a_refused_step_leaves_a_state_that_refolds_the_same})
