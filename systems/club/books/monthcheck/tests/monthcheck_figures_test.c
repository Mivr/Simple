#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/books/monthcheck/tests/mcfx.h"

static mcfx_world_t g_world;

static bool figures_of(const char *month, monthend_figures_t *out) {
    monthcheck_inputs_t inputs = mcfx_inputs(&g_world);
    return monthcheck_figures(&inputs, mcfx_day(month), out);
}

static void t_the_clean_month_figures_add_up_by_hand(ctest_t *test) {
    monthend_figures_t figures;
    CHECK(test, mcfx_clean_month(&g_world));
    CHECK(test, figures_of("2026-11-01", &figures));
    CHECK_EQ_I64(test, figures.bank_net_cents, -12000 + 5000);
    CHECK_EQ_I64(test, figures.cash_net_cents, 10000 - 2500);
    CHECK_EQ_I64(test, figures.invoices_euro_cents, 0);
    CHECK_EQ_I64(test, figures.receipts_cents, 10000 + 20000);
    CHECK_EQ_I64(test, figures.fiscal_cents, 30000);
    CHECK_EQ_I64(test, figures.undocumented_cents, 2500);
    CHECK_EQ_I64(test, figures.shift_pay_cents, 8000);
}

static bool worked_invoices(void) {
    return mcfx_invoice(&g_world, INVOICES_READ, INVOICES_KIND_INVOICE, 24000, MCFX_EUR, "2026-11-05", "2026-11-06") ==
               1 &&
           mcfx_invoice(&g_world, INVOICES_READ, INVOICES_KIND_CREDIT_NOTE, 3000, MCFX_EUR, "2026-11-20",
                        "2026-11-21") == 2 &&
           mcfx_invoice(&g_world, INVOICES_READ, INVOICES_KIND_INVOICE, 19558, MCFX_BGN, NULL, "2026-11-07") == 3 &&
           mcfx_invoice(&g_world, INVOICES_READ, INVOICES_KIND_INVOICE, 7000, MCFX_EUR, "2026-10-28", "2026-11-02") ==
               4 &&
           mcfx_invoice(&g_world, INVOICES_READ, INVOICES_KIND_PROFORMA, 9900, MCFX_EUR, "2026-11-08", "2026-11-09") ==
               5 &&
           mcfx_invoice(&g_world, INVOICES_NEW, 0, 0, 0, NULL, "2026-11-11") == 6;
}

static bool worked_money(void) {
    uint32_t vat_line = mcfx_line(&g_world, 1, 1, "2026-11-26", -4000);
    uint32_t vat = mcfx_match(&g_world, RECON_LINE, vat_line, -4000, mcfx_day("2026-11-26"));
    uint32_t tax_line = mcfx_line(&g_world, 1, 1, "2026-11-27", -1500);
    uint32_t tax = mcfx_match(&g_world, RECON_LINE, tax_line, -1500, mcfx_day("2026-11-27"));
    uint32_t pay_entry = mcfx_cash(&g_world, "2026-11-15", LEDGER_OUT, 3000);
    uint32_t pay = mcfx_match(&g_world, RECON_CASH, pay_entry, -3000, mcfx_day("2026-11-15"));
    uint32_t october = mcfx_cash(&g_world, "2026-10-31", LEDGER_OUT, 1100);
    uint32_t old = mcfx_match(&g_world, RECON_CASH, october, -1100, mcfx_day("2026-10-31"));
    return mcfx_reason(&g_world, vat, RECON_REASON_VAT, 0, 4000) &&
           mcfx_reason(&g_world, tax, RECON_REASON_CONTRIBUTIONS, 0, 1500) &&
           mcfx_reason(&g_world, pay, RECON_REASON_UNDOCUMENTED, RECON_UNDOCUMENTED_SHIFT_PAY, 3000) &&
           mcfx_reason(&g_world, old, RECON_REASON_UNDOCUMENTED, RECON_UNDOCUMENTED_OTHER, 1100);
}

static bool worked_nights(void) {
    return mcfx_receipt(&g_world, "2026-11-21", SALES_REG_DOOR, 2000, 500, 0) &&
           mcfx_receipt(&g_world, "2026-10-31", SALES_REG_BAR, 9000, 0, 0) &&
           mcfx_shift(&g_world, "2026-11-21", 1, MCFX_PERSON, SHIFTS_ROW_TIMES_FIXED | SHIFTS_ROW_PAY_FIXED, 6500) &&
           mcfx_shift(&g_world, "2026-11-21", 2, 0, SHIFTS_ROW_TIMES_FIXED, 4000) &&
           mcfx_shift(&g_world, "2026-10-31", 1, MCFX_PERSON, SHIFTS_ROW_TIMES_FIXED | SHIFTS_ROW_PAY_FIXED, 7000);
}

static void t_a_worked_month_counts_each_figure_once(ctest_t *test) {
    monthend_figures_t figures;
    int64_t bank = -12000 + 5000 - 4000 - 1500;
    int64_t cash = 10000 - 2500 - 3000;
    int64_t invoices = 24000 - 3000 + 10000;
    int64_t receipts = 30000 + 2000 + 500;
    int64_t undocumented = 2500 + 3000;
    int64_t shift_pay = 8000 + 6500;
    CHECK(test, mcfx_clean_month(&g_world));
    CHECK(test, worked_invoices() && worked_money() && worked_nights());
    CHECK(test, figures_of("2026-11-01", &figures));
    CHECK_EQ_I64(test, figures.bank_net_cents, bank);
    CHECK_EQ_I64(test, figures.cash_net_cents, cash);
    CHECK_EQ_I64(test, figures.invoices_euro_cents, invoices);
    CHECK_EQ_I64(test, figures.receipts_cents, receipts);
    CHECK_EQ_I64(test, figures.fiscal_cents, 30000);
    CHECK_EQ_I64(test, figures.undocumented_cents, undocumented);
    CHECK_EQ_I64(test, figures.shift_pay_cents, shift_pay);
    CHECK_EQ_I64(test, bank, -12500);
    CHECK_EQ_I64(test, invoices, 31000);
    CHECK_EQ_I64(test, undocumented, 5500);
}

static void t_a_neighbour_month_keeps_its_own_figures(ctest_t *test) {
    monthend_figures_t figures;
    CHECK(test, mcfx_clean_month(&g_world));
    CHECK(test, worked_invoices() && worked_money() && worked_nights());
    CHECK(test, figures_of("2026-10-01", &figures));
    CHECK_EQ_I64(test, figures.bank_net_cents, 0);
    CHECK_EQ_I64(test, figures.cash_net_cents, -1100);
    CHECK_EQ_I64(test, figures.invoices_euro_cents, 7000);
    CHECK_EQ_I64(test, figures.receipts_cents, 9000);
    CHECK_EQ_I64(test, figures.fiscal_cents, 0);
    CHECK_EQ_I64(test, figures.undocumented_cents, 1100);
    CHECK_EQ_I64(test, figures.shift_pay_cents, 7000);
}

static void t_a_journal_device_counts_its_z_sum_in_the_fiscal_figure(ctest_t *test) {
    const int64_t payments[FISCAL_AMOUNTS] = {4000, 1000, 0, 5000, 0};
    const int64_t printed[FISCAL_AMOUNTS] = {4000, 1000, 0, 5100, 0};
    monthend_figures_t figures;
    fiscal_report_t report;
    CHECK(test, mcfx_clean_month(&g_world));
    CHECK(test, mcfx_device(&g_world, SALES_REG_DOOR, FISCAL_MIRROR_NONE, "2026-01-01") == 2);
    CHECK(test, mcfx_report(&g_world, 2, FISCAL_REPORT_PAYMENTS, FISCAL_SOURCE_PRINTED, "2026-11-01", printed, 31));
    memset(&report, 0, sizeof report);
    report.device = 2;
    report.kind = FISCAL_REPORT_PAYMENTS;
    report.currency = MCFX_EUR;
    report.month_day = mcfx_day("2026-11-01");
    report.source = FISCAL_SOURCE_ZSUM;
    memcpy(report.amounts, payments, sizeof report.amounts);
    CHECK(test, mcfx_apply(&g_world, MCFX_TO_FISCAL, FISCAL_REPORT_SET, &report, sizeof report));
    CHECK(test, figures_of("2026-11-01", &figures));
    CHECK_EQ_I64(test, figures.fiscal_cents, 30000 + 5000);
}

CTEST_SUITE("monthcheck_figures",
            {"the_clean_month_figures_add_up_by_hand", t_the_clean_month_figures_add_up_by_hand},
            {"a_worked_month_counts_each_figure_once", t_a_worked_month_counts_each_figure_once},
            {"a_neighbour_month_keeps_its_own_figures", t_a_neighbour_month_keeps_its_own_figures},
            {"a_journal_device_counts_its_z_sum_in_the_fiscal_figure",
             t_a_journal_device_counts_its_z_sum_in_the_fiscal_figure})
