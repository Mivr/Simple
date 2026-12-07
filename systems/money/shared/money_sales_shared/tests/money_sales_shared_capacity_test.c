#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/shared/money_sales_shared/tests/money_sales_shared_bench.h"

enum { NIGHT = BENCH_NIGHT, FIRST_NIGHT = BENCH_FIRST_NIGHT, RECEIPTS_PER_NIGHT = 1024, SALE_INCOME = 1200 + 3400 - 150 };

static money_sales_shared_sales before;

static const money_sales_shared_night *night_at(int32_t night) {
    return money_sales_shared_night_of(bench_sales(), night);
}

static void t_night_1024_is_accepted_and_1025_refused_full(ctest_t *test) {
    money_sales_receipt late = sales_shared_bench_sale(5000, FIRST_NIGHT + MONEY_SALES_SHARED_NIGHTS_CAP);
    CHECK(test, sales_shared_bench_open());
    CHECK_EQ_I64(test, bench_put_one_per_night(MONEY_SALES_SHARED_NIGHTS_CAP - 1u), EVTEST_OK);
    CHECK(test, !money_sales_shared_nights_full(bench_sales()));
    CHECK_EQ_I64(test, bench_put_one_per_night(MONEY_SALES_SHARED_NIGHTS_CAP), EVTEST_OK);
    CHECK(test, money_sales_shared_nights_full(bench_sales()));
    CHECK_EQ_U64(test, bench_sales()->n_rejected, 0);
    CHECK_EQ_I64(test, bench_put(&late), EVTEST_OK);
    CHECK_EQ_I64(test, bench_totals(FIRST_NIGHT - 1, 1, 1), EVTEST_OK);
    CHECK_EQ_U64(test, bench_sales()->n_rejected, 2);
    CHECK_EQ_U64(test, bench_sales()->n_nights, MONEY_SALES_SHARED_NIGHTS_CAP);
}

static void t_a_known_night_still_takes_receipts_when_full(ctest_t *test) {
    money_sales_receipt more = sales_shared_bench_sale(5000, FIRST_NIGHT + 7);
    CHECK(test, sales_shared_bench_open());
    CHECK_EQ_I64(test, bench_put_one_per_night(MONEY_SALES_SHARED_NIGHTS_CAP), EVTEST_OK);
    CHECK_EQ_I64(test, bench_put(&more), EVTEST_OK);
    CHECK_EQ_U64(test, bench_sales()->n_rejected, 0);
    CHECK_EQ_U64(test, night_at(FIRST_NIGHT + 7)->receipts, 2);
}

static void t_a_full_table_refuses_moving_a_kept_receipt_to_a_new_night(ctest_t *test) {
    money_sales_receipt moved = sales_shared_bench_sale(3, FIRST_NIGHT + MONEY_SALES_SHARED_NIGHTS_CAP);
    CHECK(test, sales_shared_bench_open());
    CHECK_EQ_I64(test, bench_put_one_per_night(MONEY_SALES_SHARED_NIGHTS_CAP), EVTEST_OK);
    CHECK_EQ_I64(test, bench_put(&moved), EVTEST_OK);
    CHECK_EQ_U64(test, bench_sales()->n_rejected, 1);
    CHECK_EQ_U64(test, night_at(FIRST_NIGHT + 2)->receipts, 1);
    CHECK_EQ_I64(test, money_sales_shared_receipt(bench_sales(), 3)->night, FIRST_NIGHT + 2);
}

static void t_receipt_4096_is_kept_without_eviction(ctest_t *test) {
    CHECK(test, sales_shared_bench_open());
    CHECK_EQ_I64(test, bench_put_receipts(1, MONEY_SALES_SHARED_KEPT_CAP), EVTEST_OK);
    CHECK_EQ_U64(test, bench_sales()->n_kept, MONEY_SALES_SHARED_KEPT_CAP);
    CHECK_EQ_U64(test, bench_sales()->kept_next, 0);
    CHECK_EQ_I64(test, money_sales_shared_frozen_up_to(bench_sales()), 0);
    CHECK(test, money_sales_shared_receipt(bench_sales(), 1) != NULL);
    CHECK(test, money_sales_shared_receipt(bench_sales(), MONEY_SALES_SHARED_KEPT_CAP) != NULL);
}

static void t_receipt_4097_evicts_the_oldest_and_freezes_its_night(ctest_t *test) {
    CHECK(test, sales_shared_bench_open());
    CHECK_EQ_I64(test, bench_put_receipts(1, MONEY_SALES_SHARED_KEPT_CAP + 1u), EVTEST_OK);
    CHECK_EQ_U64(test, bench_sales()->n_kept, MONEY_SALES_SHARED_KEPT_CAP);
    CHECK_EQ_U64(test, bench_sales()->kept_next, 1);
    CHECK(test, money_sales_shared_receipt(bench_sales(), 1) == NULL);
    CHECK(test, money_sales_shared_receipt(bench_sales(), 2) != NULL);
    CHECK_EQ_U64(test, bench_sales()->kept[0].receipt, MONEY_SALES_SHARED_KEPT_CAP + 1u);
    CHECK_EQ_I64(test, money_sales_shared_frozen_up_to(bench_sales()), NIGHT);
    CHECK_EQ_U64(test, night_at(NIGHT)->receipts, RECEIPTS_PER_NIGHT);
}

static void t_a_correction_of_an_evicted_receipt_is_refused_and_counted(ctest_t *test) {
    CHECK(test, sales_shared_bench_open());
    CHECK_EQ_I64(test, bench_put_receipts(1, MONEY_SALES_SHARED_KEPT_CAP + 1u), EVTEST_OK);
    memcpy(&before, bench_sales(), sizeof before);
    CHECK_EQ_I64(test, sales_shared_bench_rejected(1, NIGHT, MONEY_SALES_SHARED_REJECT_TOO_OLD), EVTEST_OK);
    CHECK_EQ_U64(test, night_at(NIGHT)->refused, 1);
    CHECK_EQ_U64(test, night_at(NIGHT)->receipts, RECEIPTS_PER_NIGHT);
    CHECK_EQ_U64(test, night_at(NIGHT)->voided, 0);
    CHECK_EQ_U64(test, bench_sales()->n_rejected, 1);
    CHECK_EQ_MEM(test, bench_sales()->kept, sizeof before.kept, before.kept, sizeof before.kept);
}

static void t_an_evicted_open_receipt_stays_counted_as_open(ctest_t *test) {
    bench_given_receipt given = {.receipt = 1, .night = NIGHT, .status = MONEY_RECEIPT_OPEN, .kind = MONEY_RECEIPT_SALE,
                                 .reg = MONEY_REG_BAR};
    money_sales_receipt open = bench_receipt(&given);
    CHECK(test, sales_shared_bench_open());
    CHECK_EQ_I64(test, bench_put(&open), EVTEST_OK);
    CHECK_EQ_I64(test, bench_put_receipts(2, MONEY_SALES_SHARED_KEPT_CAP), EVTEST_OK);
    CHECK(test, money_sales_shared_receipt(bench_sales(), 1) == NULL);
    CHECK_EQ_U64(test, night_at(NIGHT)->open, 1);
    CHECK_EQ_I64(test, night_at(NIGHT)->open_cents, 4600);
    CHECK_EQ_I64(test, money_sales_shared_frozen_up_to(bench_sales()), NIGHT);
}

static void t_a_kept_receipt_of_a_frozen_night_is_still_corrected(ctest_t *test) {
    money_sales_receipt kept = sales_shared_bench_sale(2, NIGHT);
    CHECK(test, sales_shared_bench_open());
    CHECK_EQ_I64(test, bench_put_receipts(1, MONEY_SALES_SHARED_KEPT_CAP + 1u), EVTEST_OK);
    bench_amounts(&kept, &(bench_cents){100, 0, 0, 0});
    CHECK_EQ_I64(test, bench_put(&kept), EVTEST_OK);
    CHECK_EQ_I64(test, night_at(NIGHT)->bar_cents, (RECEIPTS_PER_NIGHT - 1) * 4450 + 100);
    CHECK_EQ_U64(test, bench_sales()->kept[1].receipt, 2);
    CHECK_EQ_U64(test, bench_sales()->kept_next, 1);
}

static void t_new_receipts_after_the_frozen_night_are_accepted(ctest_t *test) {
    money_sales_receipt newer = sales_shared_bench_sale(9001, NIGHT + 1);
    CHECK(test, sales_shared_bench_open());
    CHECK_EQ_I64(test, bench_put_receipts(1, MONEY_SALES_SHARED_KEPT_CAP + 1u), EVTEST_OK);
    CHECK_EQ_I64(test, bench_put(&newer), EVTEST_OK);
    CHECK(test, money_sales_shared_receipt(bench_sales(), 9001) != NULL);
    CHECK_EQ_U64(test, bench_sales()->n_rejected, 0);
    CHECK_EQ_U64(test, night_at(NIGHT + 1)->receipts, RECEIPTS_PER_NIGHT + 1);
}

static void t_the_frozen_night_never_moves_back(ctest_t *test) {
    money_sales_receipt first = sales_shared_bench_sale(1, NIGHT + 3);
    CHECK(test, sales_shared_bench_open());
    CHECK_EQ_I64(test, bench_put(&first), EVTEST_OK);
    CHECK_EQ_I64(test, bench_put_receipts(2, MONEY_SALES_SHARED_KEPT_CAP), EVTEST_OK);
    CHECK_EQ_I64(test, money_sales_shared_frozen_up_to(bench_sales()), NIGHT + 3);
    CHECK_EQ_I64(test, bench_put_receipts(MONEY_SALES_SHARED_KEPT_CAP + 2u, 1), EVTEST_OK);
    CHECK(test, money_sales_shared_receipt(bench_sales(), 2) == NULL);
    CHECK_EQ_I64(test, money_sales_shared_frozen_up_to(bench_sales()), NIGHT + 3);
}

static void t_an_evicted_receipts_income_stays_in_the_night_total(ctest_t *test) {
    CHECK(test, sales_shared_bench_open());
    CHECK_EQ_I64(test, bench_put_receipts(1, MONEY_SALES_SHARED_KEPT_CAP + 1u), EVTEST_OK);
    CHECK_EQ_I64(test, night_at(NIGHT)->bar_cents, RECEIPTS_PER_NIGHT * SALE_INCOME);
    CHECK_EQ_I64(test, night_at(NIGHT)->tip_cents, RECEIPTS_PER_NIGHT * 150);
    CHECK(test, sales_shared_bench_income_balances(night_at(NIGHT)));
    CHECK(test, sales_shared_bench_income_balances(night_at(NIGHT + 3)));
}

CTEST_SUITE("money_sales_shared_capacity",
    {"night_1024_is_accepted_and_1025_refused_full", t_night_1024_is_accepted_and_1025_refused_full},
    {"a_known_night_still_takes_receipts_when_full", t_a_known_night_still_takes_receipts_when_full},
    {"a_full_table_refuses_moving_a_kept_receipt_to_a_new_night",
     t_a_full_table_refuses_moving_a_kept_receipt_to_a_new_night},
    {"receipt_4096_is_kept_without_eviction", t_receipt_4096_is_kept_without_eviction},
    {"receipt_4097_evicts_the_oldest_and_freezes_its_night", t_receipt_4097_evicts_the_oldest_and_freezes_its_night},
    {"a_correction_of_an_evicted_receipt_is_refused_and_counted",
     t_a_correction_of_an_evicted_receipt_is_refused_and_counted},
    {"an_evicted_open_receipt_stays_counted_as_open", t_an_evicted_open_receipt_stays_counted_as_open},
    {"a_kept_receipt_of_a_frozen_night_is_still_corrected", t_a_kept_receipt_of_a_frozen_night_is_still_corrected},
    {"new_receipts_after_the_frozen_night_are_accepted", t_new_receipts_after_the_frozen_night_are_accepted},
    {"the_frozen_night_never_moves_back", t_the_frozen_night_never_moves_back},
    {"an_evicted_receipts_income_stays_in_the_night_total", t_an_evicted_receipts_income_stays_in_the_night_total})
