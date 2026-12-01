#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/books/fiscal/tests/fifx.h"

enum { Z_REPORTS = 31, RATE_NINE = 900, RATE_TWENTY = 2000 };

static sales_slice_t g_sales;

static fiscal_report_t vat_report(int64_t group_a, int64_t group_b, int64_t group_g, int64_t vat) {
    fiscal_report_t report = fifx_vat(1, fifx_month("2026-11"), FISCAL_SOURCE_PRINTED, group_a, group_b);
    report.amounts[FISCAL_GROUP_G] = group_g;
    report.amounts[FISCAL_VAT_TOTAL] = vat;
    return report;
}

static void t_groups_at_zero_nine_and_twenty_percent_add_up(ctest_t *test) {
    fiscal_report_t report = vat_report(21030, 462030, 10900, 77905);
    CHECK(test, fiscal_vat_ok(&report));
    report.amounts[FISCAL_VAT_TOTAL] = 77905 + FISCAL_TOLERANCE_CENTS;
    CHECK(test, fiscal_vat_ok(&report));
    report.amounts[FISCAL_VAT_TOTAL] = 77905 + FISCAL_TOLERANCE_CENTS + 1;
    CHECK(test, !fiscal_vat_ok(&report));
    report.amounts[FISCAL_VAT_TOTAL] = 77905 - FISCAL_TOLERANCE_CENTS - 1;
    CHECK(test, !fiscal_vat_ok(&report));
}

static void t_a_rate_of_zero_gives_no_vat(ctest_t *test) {
    fiscal_report_t report = vat_report(5000000, 0, 0, 0);
    CHECK(test, fiscal_vat_ok(&report));
    report.amounts[FISCAL_VAT_TOTAL] = 101;
    CHECK(test, !fiscal_vat_ok(&report));
}

static void t_a_half_cent_rounds_up(ctest_t *test) {
    fiscal_report_t report = vat_report(0, 3, 0, 1 + FISCAL_TOLERANCE_CENTS);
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
    fiscal_report_t report = vat_report(0, -3, 0, -1 - FISCAL_TOLERANCE_CENTS);
    CHECK(test, fiscal_vat_ok(&report));
    report.amounts[FISCAL_VAT_TOTAL] = FISCAL_TOLERANCE_CENTS;
    CHECK(test, !fiscal_vat_ok(&report));
}

static int64_t rounded_vat(int64_t turnover, int64_t rate) {
    return (turnover * rate * 2 + (10000 + rate)) / (2 * (10000 + rate));
}

static void t_vat_rounded_per_z_report_over_a_month_agrees(ctest_t *test) {
    static const int64_t per_z[] = {9, 100003, 7799};
    size_t row;
    for (row = 0; row < sizeof per_z / sizeof per_z[0]; row++) {
        int64_t printed_vat = 0, turnover = 0;
        unsigned z_report;
        fiscal_report_t report;
        for (z_report = 0; z_report < Z_REPORTS; z_report++) {
            printed_vat += rounded_vat(per_z[row], RATE_TWENTY) + rounded_vat(per_z[row], RATE_NINE);
            turnover += per_z[row];
        }
        report = vat_report(0, turnover, turnover, printed_vat);
        report.rates[FISCAL_GROUP_G] = RATE_NINE;
        CHECK(test, fiscal_vat_ok(&report));
    }
}

static void t_only_a_sound_vat_report_is_judged(ctest_t *test) {
    fiscal_report_t report = vat_report(0, 600, 0, 100);
    fiscal_report_t payments = fifx_payments(1, fifx_month("2026-11"), FISCAL_SOURCE_PRINTED, 0, 0);
    CHECK(test, fiscal_vat_ok(&report));
    CHECK(test, !fiscal_vat_ok(&payments));
    report.rates[FISCAL_GROUP_V] = FISCAL_RATE_MAX + 1;
    CHECK(test, !fiscal_vat_ok(&report));
    report = vat_report(0, FISCAL_AMOUNT_MAX_CENTS + 6, 0, 0);
    CHECK(test, !fiscal_vat_ok(&report));
}

static bool put_sale(uint32_t receipt, int32_t night, uint8_t reg, int64_t after_start_s, int32_t card) {
    fifx_sale_t sale = fifx_sale(receipt, night, reg, card, 0);
    sale.after_start_s = after_start_s;
    return fifx_put_sale(&g_sales, &sale);
}

static bool put_cash(uint32_t receipt, int32_t night, uint8_t kind, int64_t after_start_s, int32_t cash) {
    fifx_sale_t sale = fifx_sale(receipt, night, SALES_REG_BAR, 0, 0);
    sale.kind = kind;
    sale.cash_cents = cash;
    sale.after_start_s = after_start_s;
    return fifx_put_sale(&g_sales, &sale);
}

static bool november_receipts(void) {
    fifx_sale_t tipped = fifx_sale(1, fifx_day("2026-11-30"), SALES_REG_BAR, 10000, 500);
    memset(&g_sales, 0, sizeof g_sales);
    return fifx_put_sale(&g_sales, &tipped) &&
           put_sale(2, fifx_day("2026-11-30"), SALES_REG_BAR, FIFX_AFTER_MIDNIGHT_S, 4000) &&
           put_cash(3, fifx_day("2026-10-31"), SALES_KIND_SALE, FIFX_AFTER_MIDNIGHT_S, 2000) &&
           put_cash(4, fifx_day("2026-11-10"), SALES_KIND_REFUND, FIFX_EVENING_S, 1000) &&
           put_sale(5, fifx_day("2026-11-12"), SALES_REG_DOOR, FIFX_EVENING_S, 3000);
}

static void t_expected_figures_follow_the_calendar_month(ctest_t *test) {
    fiscal_expected_t expected;
    CHECK(test, november_receipts());
    CHECK(test, fiscal_expected(&g_sales, SALES_REG_BAR, fifx_month("2026-11"), &expected));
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
    fiscal_expected_t expected;
    CHECK(test, november_receipts());
    CHECK(test, fiscal_expected(&g_sales, SALES_REG_DOOR, fifx_month("2026-11"), &expected));
    CHECK_EQ_I64(test, expected.card_cents, 3000);
    CHECK_EQ_I64(test, expected.total_cents, 3000);
    CHECK(test, fiscal_expected(&g_sales, SALES_REG_BAR, fifx_month("2026-12"), &expected));
    CHECK_EQ_I64(test, expected.card_cents, 4000);
}

static void t_expected_figures_need_door_or_bar_and_a_month(ctest_t *test) {
    fiscal_expected_t expected;
    CHECK(test, november_receipts());
    expected.cash_cents = 77;
    CHECK(test, !fiscal_expected(&g_sales, SALES_REG_OTHER, fifx_month("2026-11"), &expected));
    CHECK_EQ_I64(test, expected.cash_cents, 0);
    CHECK(test, !fiscal_expected(&g_sales, SALES_REG_BAR, fifx_month("2026-11") + 1, &expected));
    CHECK(test, !fiscal_expected(&g_sales, SALES_REG_BAR, 0, &expected));
    CHECK(test, !fiscal_expected(&g_sales, SALES_REG_BAR, fifx_month("2026-11"), NULL));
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
