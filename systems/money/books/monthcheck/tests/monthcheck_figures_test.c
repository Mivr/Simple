#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/monthcheck/tests/monthcheck_world.h"

static books_month_figures figures;

static bool figures_of(const char *month) {
    return world_figures(month, &figures);
}

static uint32_t invoice(uint8_t kind, int32_t gross, uint16_t currency, const char *tax_day) {
    return monthcheck_world_invoice(&(world_invoice_spec){.state = INVOICES_READ, .kind = kind, .gross = gross,
                                               .currency = currency, .tax_day = tax_day,
                                               .seen_day = tax_day == NULL ? "2026-11-07" : tax_day});
}

static bool worked_invoices(void) {
    return invoice(INVOICES_KIND_INVOICE, 24000, WORLD_EUR, "2026-11-05") == 1 &&
           invoice(INVOICES_KIND_CREDIT_NOTE, 3000, WORLD_EUR, "2026-11-20") == 2 &&
           invoice(INVOICES_KIND_INVOICE, 19558, WORLD_BGN, NULL) == 3 &&
           invoice(INVOICES_KIND_INVOICE, 7000, WORLD_EUR, "2026-10-28") == 4 &&
           invoice(INVOICES_KIND_PROFORMA, 9900, WORLD_EUR, "2026-11-08") == 5 &&
           monthcheck_world_invoice(&(world_invoice_spec){.state = INVOICES_NEW, .seen_day = "2026-11-11"}) == 6;
}

static bool matched_line(const char *day, int64_t amount, uint8_t reason) {
    uint32_t line = monthcheck_world_line(1, 1, day, amount);
    uint32_t match = world_match(BOOKS_MEMBER_LINE, line, amount, day);
    return match != 0 && monthcheck_world_reason(match, reason, 0, -amount);
}

static bool matched_cash(const char *night, int32_t amount, uint8_t undocumented) {
    uint32_t entry = monthcheck_world_cash(night, LEDGER_SHARED_OUT, amount);
    uint32_t match = world_match(BOOKS_MEMBER_CASH, entry, -amount, night);
    return match != 0 && monthcheck_world_reason(match, BOOKS_REASON_UNDOCUMENTED, undocumented, amount);
}

static bool worked_money(void) {
    return matched_line("2026-11-26", -4000, BOOKS_REASON_VAT) &&
           matched_line("2026-11-27", -1500, BOOKS_REASON_CONTRIBUTIONS) &&
           matched_cash("2026-11-15", 3000, BOOKS_UNDOCUMENTED_SHIFT_PAY) &&
           matched_cash("2026-10-31", 1100, BOOKS_UNDOCUMENTED_OTHER);
}

static bool paid_shift(const char *night, uint8_t slot, uint32_t person, int32_t pay) {
    uint8_t flags = person == 0 ? STAFF_ROW_TIMES_FIXED : STAFF_ROW_TIMES_FIXED | STAFF_ROW_PAY_FIXED;
    return world_shift(&(world_shift_spec){.night = night, .slot = slot, .person = person, .flags = flags,
                                           .pay = pay});
}

static bool worked_nights(void) {
    return world_receipt("2026-11-21", BOOKS_REGISTER_DOOR, 2000, 500) &&
           world_receipt("2026-10-31", BOOKS_REGISTER_BAR, 9000, 0) &&
           paid_shift("2026-11-21", 1, WORLD_PERSON, 6500) && paid_shift("2026-11-21", 2, 0, 4000) &&
           paid_shift("2026-10-31", 1, WORLD_PERSON, 7000);
}

static void t_the_clean_month_figures_add_up_by_hand(ctest_t *test) {
    CHECK(test, world_clean_month());
    CHECK(test, figures_of("2026-11-01"));
    CHECK_EQ_I64(test, figures.bank_net_cents, -12000 + 5000);
    CHECK_EQ_I64(test, figures.cash_net_cents, 10000 - 2500);
    CHECK_EQ_I64(test, figures.invoices_euro_cents, 0);
    CHECK_EQ_I64(test, figures.receipts_cents, 10000 + 20000);
    CHECK_EQ_I64(test, figures.fiscal_cents, 30000);
    CHECK_EQ_I64(test, figures.undocumented_cents, 2500);
    CHECK_EQ_I64(test, figures.shift_pay_cents, 8000);
}

static void t_a_worked_month_counts_each_figure_once(ctest_t *test) {
    int64_t bank = -12000 + 5000 - 4000 - 1500;
    int64_t invoices = 24000 - 3000 + 10000;
    int64_t undocumented = 2500 + 3000;
    CHECK(test, world_clean_month());
    CHECK(test, worked_invoices() && worked_money() && worked_nights());
    CHECK(test, figures_of("2026-11-01"));
    CHECK_EQ_I64(test, figures.bank_net_cents, bank);
    CHECK_EQ_I64(test, figures.cash_net_cents, 10000 - 2500 - 3000);
    CHECK_EQ_I64(test, figures.invoices_euro_cents, invoices);
    CHECK_EQ_I64(test, figures.receipts_cents, 30000 + 2000 + 500);
    CHECK_EQ_I64(test, figures.fiscal_cents, 30000);
    CHECK_EQ_I64(test, figures.undocumented_cents, undocumented);
    CHECK_EQ_I64(test, figures.shift_pay_cents, 8000 + 6500);
    CHECK_EQ_I64(test, bank, -12500);
    CHECK_EQ_I64(test, invoices, 31000);
    CHECK_EQ_I64(test, undocumented, 5500);
}

static void t_a_neighbour_month_keeps_its_own_figures(ctest_t *test) {
    CHECK(test, world_clean_month());
    CHECK(test, worked_invoices() && worked_money() && worked_nights());
    CHECK(test, figures_of("2026-10-01"));
    CHECK_EQ_I64(test, figures.bank_net_cents, 0);
    CHECK_EQ_I64(test, figures.cash_net_cents, -1100);
    CHECK_EQ_I64(test, figures.invoices_euro_cents, 7000);
    CHECK_EQ_I64(test, figures.receipts_cents, 9000);
    CHECK_EQ_I64(test, figures.fiscal_cents, 0);
    CHECK_EQ_I64(test, figures.undocumented_cents, 1100);
    CHECK_EQ_I64(test, figures.shift_pay_cents, 7000);
}

static void t_a_journal_device_counts_its_z_sum_in_the_fiscal_figure(ctest_t *test) {
    const int64_t payments[BOOKS_AMOUNTS] = {4000, 1000, 0, 5000, 0};
    const int64_t amounts[BOOKS_AMOUNTS] = {4000, 1000, 0, 5100, 0};
    books_fiscal_report_set report;
    CHECK(test, world_clean_month());
    CHECK(test, world_device(BOOKS_REGISTER_DOOR, BOOKS_MIRROR_NONE, "2026-01-01") == 2);
    CHECK(test, world_report(&(world_report_spec){.device = 2, .kind = BOOKS_REPORT_PAYMENTS,
                                                  .source = BOOKS_REPORT_PRINTED, .month = "2026-11-01",
                                                  .amounts = amounts, .file = 31}));
    memset(&report, 0, sizeof report);
    report.device = 2;
    report.kind = BOOKS_REPORT_PAYMENTS;
    report.currency = FISCAL_EURO;
    report.month_day = world_day("2026-11-01");
    report.source = BOOKS_REPORT_ZSUM;
    memcpy(report.amounts, payments, sizeof report.amounts);
    CHECK(test, world_fold(WORLD_TO_FISCAL, BOOKS_FISCAL_REPORT_SET, &report, sizeof report));
    CHECK(test, figures_of("2026-11-01"));
    CHECK_EQ_I64(test, figures.fiscal_cents, 30000 + 5000);
}

CTEST_SUITE("monthcheck_figures",
            {"the_clean_month_figures_add_up_by_hand", t_the_clean_month_figures_add_up_by_hand},
            {"a_worked_month_counts_each_figure_once", t_a_worked_month_counts_each_figure_once},
            {"a_neighbour_month_keeps_its_own_figures", t_a_neighbour_month_keeps_its_own_figures},
            {"a_journal_device_counts_its_z_sum_in_the_fiscal_figure",
             t_a_journal_device_counts_its_z_sum_in_the_fiscal_figure})
