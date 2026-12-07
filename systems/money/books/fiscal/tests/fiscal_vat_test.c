#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/fiscal/tests/fiscal_bench.h"

enum { Z_REPORTS = 31, RATE_NINE = 900, RATE_TWENTY = 2000 };

static books_fiscal_report_set vat_report(int64_t group_a, int64_t group_b, int64_t group_g, int64_t vat) {
    books_fiscal_report_set report =
        bench_vat(bench_at_month(1, bench_month("2026-11"), BOOKS_REPORT_PRINTED), group_a, group_b);
    report.amounts[FISCAL_GROUP_G] = group_g;
    report.amounts[FISCAL_VAT_TOTAL] = vat;
    return report;
}

static void t_groups_at_zero_nine_and_twenty_percent_add_up(ctest_t *test) {
    books_fiscal_report_set report = vat_report(21030, 462030, 10900, 77905);
    CHECK(test, fiscal_vat_ok(&report));
    report.amounts[FISCAL_VAT_TOTAL] = 77905 + FISCAL_TOLERANCE_CENTS;
    CHECK(test, fiscal_vat_ok(&report));
    report.amounts[FISCAL_VAT_TOTAL] = 77905 + FISCAL_TOLERANCE_CENTS + 1;
    CHECK(test, !fiscal_vat_ok(&report));
    report.amounts[FISCAL_VAT_TOTAL] = 77905 - FISCAL_TOLERANCE_CENTS - 1;
    CHECK(test, !fiscal_vat_ok(&report));
}

static void t_a_rate_of_zero_gives_no_vat(ctest_t *test) {
    books_fiscal_report_set report = vat_report(5000000, 0, 0, 0);
    CHECK(test, fiscal_vat_ok(&report));
    report.amounts[FISCAL_VAT_TOTAL] = 101;
    CHECK(test, !fiscal_vat_ok(&report));
}

static void t_a_half_cent_rounds_up(ctest_t *test) {
    books_fiscal_report_set report = vat_report(0, 3, 0, 1 + FISCAL_TOLERANCE_CENTS);
    CHECK(test, fiscal_vat_ok(&report));
    report.amounts[FISCAL_VAT_TOTAL] = -FISCAL_TOLERANCE_CENTS;
    CHECK(test, !fiscal_vat_ok(&report));
    report = vat_report(0, 0, 109, 9 + FISCAL_TOLERANCE_CENTS);
    report.rates[FISCAL_GROUP_G] = RATE_NINE;
    CHECK(test, fiscal_vat_ok(&report));
    report.amounts[FISCAL_VAT_TOTAL] = 9 - FISCAL_TOLERANCE_CENTS - 1;
    CHECK(test, !fiscal_vat_ok(&report));
}

static void t_a_negative_turnover_rounds_away_from_zero(ctest_t *test) {
    books_fiscal_report_set report = vat_report(0, -3, 0, -1 - FISCAL_TOLERANCE_CENTS);
    CHECK(test, fiscal_vat_ok(&report));
    report.amounts[FISCAL_VAT_TOTAL] = FISCAL_TOLERANCE_CENTS;
    CHECK(test, !fiscal_vat_ok(&report));
}

static int64_t rounded_vat(int64_t turnover, int64_t rate) {
    return (turnover * rate * 2 + (10000 + rate)) / (2 * (10000 + rate));
}

static bool month_of_z_reports_agrees(int64_t per_z) {
    int64_t printed_vat = 0;
    int64_t turnover = 0;
    books_fiscal_report_set report;
    for (unsigned z_report = 0; z_report < Z_REPORTS; z_report++) {
        printed_vat += rounded_vat(per_z, RATE_TWENTY) + rounded_vat(per_z, RATE_NINE);
        turnover += per_z;
    }
    report = vat_report(0, turnover, turnover, printed_vat);
    report.rates[FISCAL_GROUP_G] = RATE_NINE;
    return fiscal_vat_ok(&report);
}

static void t_vat_rounded_per_z_report_over_a_month_agrees(ctest_t *test) {
    CHECK(test, month_of_z_reports_agrees(9));
    CHECK(test, month_of_z_reports_agrees(100003));
    CHECK(test, month_of_z_reports_agrees(7799));
}

static void t_only_a_sound_vat_report_is_judged(ctest_t *test) {
    books_fiscal_report_set report = vat_report(0, 600, 0, 100);
    books_fiscal_report_set payments =
        bench_payments(bench_at_month(1, bench_month("2026-11"), BOOKS_REPORT_PRINTED), 0, 0);
    CHECK(test, fiscal_vat_ok(&report));
    CHECK(test, !fiscal_vat_ok(&payments));
    CHECK(test, !fiscal_vat_ok(NULL));
    report.rates[FISCAL_GROUP_V] = BOOKS_RATE_MAX + 1;
    CHECK(test, !fiscal_vat_ok(&report));
    report = vat_report(0, FISCAL_AMOUNT_MAX_CENTS + 6, 0, 0);
    CHECK(test, !fiscal_vat_ok(&report));
}

static bool put_card(uint32_t receipt, const char *night, uint8_t reg, int32_t card) {
    money_sales_receipt sale = fiscal_bench_sale(receipt, fiscal_bench_day(night), reg, card);
    return bench_put_sale(&sale);
}

static bool put_cash(uint32_t receipt, const char *night, uint8_t kind, int64_t after_start_s) {
    money_sales_receipt sale = fiscal_bench_sale(receipt, fiscal_bench_day(night), MONEY_REG_BAR, 0);
    sale.kind = kind;
    sale.cash_cents = kind == MONEY_RECEIPT_SALE ? 2000 : 1000;
    fiscal_bench_sale_at(&sale, after_start_s);
    return bench_put_sale(&sale);
}

static bool november_receipts(void) {
    money_sales_receipt tipped = fiscal_bench_sale(1, fiscal_bench_day("2026-11-30"), MONEY_REG_BAR, 10000);
    money_sales_receipt late = fiscal_bench_sale(2, fiscal_bench_day("2026-11-30"), MONEY_REG_BAR, 4000);
    bench_sales_reset();
    tipped.tip_cents = 500;
    fiscal_bench_sale_at(&late, BENCH_AFTER_MIDNIGHT_S);
    return bench_put_sale(&tipped) && bench_put_sale(&late) &&
           put_cash(3, "2026-10-31", MONEY_RECEIPT_SALE, BENCH_AFTER_MIDNIGHT_S) &&
           put_cash(4, "2026-11-10", MONEY_RECEIPT_REFUND, BENCH_EVENING_S) &&
           put_card(5, "2026-11-12", MONEY_REG_DOOR, 3000);
}

static void t_expected_figures_follow_the_calendar_month(ctest_t *test) {
    fiscal_expected expected;
    CHECK(test, november_receipts());
    CHECK(test, fiscal_expected_of(fiscal_bench_sales(), BOOKS_REGISTER_BAR, bench_month("2026-11"), &expected));
    CHECK_EQ_I64(test, expected.cash_cents, 1000);
    CHECK_EQ_I64(test, expected.card_cents, 10000);
    CHECK_EQ_I64(test, expected.other_cents, 0);
    CHECK_EQ_I64(test, expected.total_cents, 11000);
    CHECK_EQ_I64(test, expected.tip_cents, 500);
    CHECK_EQ_I64(test, expected.refund_cents, 1000);
    CHECK_EQ_I64(test, expected.turnover_cents[FISCAL_GROUP_A], 500);
    CHECK_EQ_I64(test, expected.turnover_cents[FISCAL_GROUP_B], 10500);
    CHECK_EQ_I64(test, expected.turnover_cents[FISCAL_GROUP_V], 0);
    CHECK_EQ_I64(test, expected.turnover_cents[FISCAL_GROUP_G], 0);
    CHECK_EQ_U64(test, expected.nights, 4);
}

static void t_expected_figures_are_per_register(ctest_t *test) {
    fiscal_expected expected;
    CHECK(test, november_receipts());
    CHECK(test, fiscal_expected_of(fiscal_bench_sales(), BOOKS_REGISTER_DOOR, bench_month("2026-11"), &expected));
    CHECK_EQ_I64(test, expected.card_cents, 3000);
    CHECK_EQ_I64(test, expected.total_cents, 3000);
    CHECK(test, fiscal_expected_of(fiscal_bench_sales(), BOOKS_REGISTER_BAR, bench_month("2026-12"), &expected));
    CHECK_EQ_I64(test, expected.card_cents, 4000);
}

static void t_expected_figures_need_door_or_bar_and_a_month(ctest_t *test) {
    fiscal_expected expected;
    int32_t november = bench_month("2026-11");
    CHECK(test, november_receipts());
    expected.cash_cents = 77;
    CHECK(test, !fiscal_expected_of(fiscal_bench_sales(), BOOKS_REGISTER_OTHER, november, &expected));
    CHECK_EQ_I64(test, expected.cash_cents, 0);
    CHECK(test, !fiscal_expected_of(fiscal_bench_sales(), BOOKS_REGISTER_BAR, november + 1, &expected));
    CHECK(test, !fiscal_expected_of(fiscal_bench_sales(), BOOKS_REGISTER_BAR, 0, &expected));
    CHECK(test, !fiscal_expected_of(fiscal_bench_sales(), BOOKS_REGISTER_BAR, november, NULL));
    CHECK(test, !fiscal_expected_of(NULL, BOOKS_REGISTER_BAR, november, &expected));
}

CTEST_SUITE("fiscal_vat",
    {"groups_at_zero_nine_and_twenty_percent_add_up", t_groups_at_zero_nine_and_twenty_percent_add_up},
    {"a_rate_of_zero_gives_no_vat", t_a_rate_of_zero_gives_no_vat},
    {"a_half_cent_rounds_up", t_a_half_cent_rounds_up},
    {"a_negative_turnover_rounds_away_from_zero", t_a_negative_turnover_rounds_away_from_zero},
    {"vat_rounded_per_z_report_over_a_month_agrees", t_vat_rounded_per_z_report_over_a_month_agrees},
    {"only_a_sound_vat_report_is_judged", t_only_a_sound_vat_report_is_judged},
    {"expected_figures_follow_the_calendar_month", t_expected_figures_follow_the_calendar_month},
    {"expected_figures_are_per_register", t_expected_figures_are_per_register},
    {"expected_figures_need_door_or_bar_and_a_month", t_expected_figures_need_door_or_bar_and_a_month})
