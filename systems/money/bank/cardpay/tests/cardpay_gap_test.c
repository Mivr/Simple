#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/cardpay/tests/cardpay_direct.h"

enum { NIGHT = BENCH_NIGHT };

static void viva(uint32_t number, int32_t amount) {
    bank_cardpay_sale sale = cardpay_bench_sale(number, NIGHT, amount);
    (void)direct_sale(&sale);
}

static void fiscal(uint32_t receipt, int32_t card) {
    money_sales_receipt made = direct_receipt(receipt, bench_evening(NIGHT), card);
    (void)direct_put_receipt(&made);
}

static void both_final(void) {
    (void)cardpay_direct_mark(cardpay_bench_start(NIGHT + 1));
    (void)direct_sales_mark(cardpay_bench_start(NIGHT + 1));
}

static int64_t gap_with(int32_t viva_cents, int32_t fiscal_cents, bool *raised) {
    int64_t gap = -1;
    direct_reset();
    if (viva_cents != 0) viva(1, viva_cents);
    if (fiscal_cents != 0) fiscal(11, fiscal_cents);
    both_final();
    *raised = cardpay_gap(direct_bank(), direct_sales(), NIGHT, &gap);
    return gap;
}

static void t_a_gap_is_more_than_one_euro_of_viva_money_over_fiscal(ctest_t *test) {
    bool raised = true;
    CHECK_EQ_I64(test, gap_with(10100, 10000, &raised), 100);
    CHECK(test, !raised);
    CHECK_EQ_I64(test, gap_with(10101, 10000, &raised), 101);
    CHECK(test, raised);
    CHECK_EQ_I64(test, gap_with(5000, 10000, &raised), -5000);
    CHECK(test, !raised);
}

static void t_a_gap_needs_a_record_on_one_side(ctest_t *test) {
    bool raised = false;
    CHECK_EQ_I64(test, gap_with(500, 0, &raised), 500);
    CHECK(test, raised);
    CHECK_EQ_I64(test, gap_with(0, 0, &raised), 0);
    CHECK(test, !raised);
    CHECK_EQ_I64(test, gap_with(0, 300, &raised), -300);
    CHECK(test, !raised);
}

static void t_a_gap_needs_both_sides_final(ctest_t *test) {
    int64_t gap = -1;
    direct_reset();
    viva(1, 900);
    (void)cardpay_direct_mark(cardpay_bench_start(NIGHT + 1));
    CHECK(test, !cardpay_gap(direct_bank(), direct_sales(), NIGHT, &gap));
    CHECK_EQ_I64(test, gap, 0);
    direct_reset();
    viva(1, 900);
    (void)direct_sales_mark(cardpay_bench_start(NIGHT + 1));
    CHECK(test, !cardpay_gap(direct_bank(), direct_sales(), NIGHT, &gap));
    CHECK(test, !cardpay_gap(NULL, direct_sales(), NIGHT, &gap));
    CHECK(test, !cardpay_gap(direct_bank(), NULL, NIGHT, &gap));
    CHECK(test, !cardpay_gap(direct_bank(), direct_sales(), NIGHT, NULL));
}

static void t_a_gap_of_a_night_out_of_range_is_none(ctest_t *test) {
    int64_t gap = -1;
    direct_reset();
    direct_bank()->taken_up_to_utc = INT64_MAX;
    direct_sales()->taken_up_to_utc = INT64_MAX;
    CHECK(test, !cardpay_gap(direct_bank(), direct_sales(), BANK_DAY_MAX + 1, &gap));
    CHECK_EQ_I64(test, gap, 0);
    CHECK(test, !cardpay_gap(direct_bank(), direct_sales(), BANK_DAY_MIN - 1, &gap));
}

CTEST_SUITE("cardpay_gap",
    {"a_gap_is_more_than_one_euro_of_viva_money_over_fiscal", t_a_gap_is_more_than_one_euro_of_viva_money_over_fiscal},
    {"a_gap_needs_a_record_on_one_side", t_a_gap_needs_a_record_on_one_side},
    {"a_gap_needs_both_sides_final", t_a_gap_needs_both_sides_final},
    {"a_gap_of_a_night_out_of_range_is_none", t_a_gap_of_a_night_out_of_range_is_none})
