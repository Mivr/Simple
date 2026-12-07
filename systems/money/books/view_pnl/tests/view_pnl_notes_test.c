#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/view_pnl/tests/view_pnl_bench.h"

enum { NOVEMBER_CLOSE_S = 1796112000 };

static const char accounting_empty[] =
    "Profit and loss 2026-11 (open; figures can still change).\n"
    "Sales net of VAT                         0.00\n"
    "Result                                   0.00\n";

static uint32_t bill(uint8_t kind, uint16_t currency, int32_t net, const char *eik) {
    vp_invoice_seed seed = {.kind = kind, .currency = currency, .net_cents = net, .gross_cents = net + net / 5,
                            .issued_day = "2026-11-10", .eik = eik, .supplier = "Example Supplier Ltd"};
    return vp_invoice(&seed);
}

static void t_an_empty_month_has_a_sales_row_and_a_result(ctest_t *test) {
    books_answered answered = vp_pnl("2026-11-01", BOOKS_VIEW_ACCOUNTING);
    CHECK(test, vp_open());
    CHECK_EQ_STR(test, view_pnl_vp_says(&answered, NULL), accounting_empty);
}

static void t_a_refunded_vat_is_worded_as_refunded(ctest_t *test) {
    books_answered answered = vp_pnl("2026-11-01", BOOKS_VIEW_ACCOUNTING);
    CHECK(test, vp_open());
    CHECK(test, vp_reason("2026-11-01", BOOKS_REASON_VAT, 0, -1200) != 0);
    CHECK_EQ_STR(test, view_pnl_vp_says(&answered, NULL),
                 "Profit and loss 2026-11 (open; figures can still change).\n"
                 "Sales net of VAT                         0.00\n"
                 "Result                                   0.00\n"
                 "VAT refunded by the tax office: 12.00 EUR (not in the result).\n");
}

static void t_a_reason_of_another_month_is_not_counted(ctest_t *test) {
    books_answered answered = vp_pnl("2026-11-01", BOOKS_VIEW_ACCOUNTING);
    CHECK(test, vp_open());
    CHECK(test, vp_reason("2026-10-01", BOOKS_REASON_SALARY, 0, 5000) != 0);
    CHECK_EQ_STR(test, view_pnl_vp_says(&answered, NULL), accounting_empty);
}

static void t_a_single_unclassified_eik_is_counted_in_the_singular(ctest_t *test) {
    books_answered answered = vp_pnl("2026-11-01", BOOKS_VIEW_ACCOUNTING);
    CHECK(test, vp_open());
    CHECK_EQ_U64(test, bill(INVOICES_KIND_INVOICE, VP_EUR, 10000, "204000050"), 1);
    CHECK_EQ_U64(test, bill(INVOICES_KIND_INVOICE, VP_EUR, 5000, "204000050"), 2);
    CHECK_EQ_STR(test, view_pnl_vp_says(&answered, NULL),
                 "Profit and loss 2026-11 (open; figures can still change).\n"
                 "Sales net of VAT                         0.00\n"
                 "Purchases: unclassified (1 EIK)       -150.00\n"
                 "Result                                -150.00\n");
}

static void t_an_invoice_without_an_eik_is_unclassified(ctest_t *test) {
    books_answered answered = vp_pnl("2026-11-01", BOOKS_VIEW_ACCOUNTING);
    CHECK(test, vp_open());
    CHECK_EQ_U64(test, bill(INVOICES_KIND_INVOICE, VP_EUR, 10000, NULL), 1);
    CHECK_EQ_STR(test, view_pnl_vp_says(&answered, NULL),
                 "Profit and loss 2026-11 (open; figures can still change).\n"
                 "Sales net of VAT                         0.00\n"
                 "Purchases: unclassified (1 EIK)       -100.00\n"
                 "Result                                -100.00\n");
}

static void t_a_credit_note_a_proforma_and_a_bgn_invoice(ctest_t *test) {
    books_answered answered = vp_pnl("2026-11-01", BOOKS_VIEW_ACCOUNTING);
    CHECK(test, vp_open());
    CHECK(test, vp_class("204000028", BOOKS_CLASS_STOCK));
    CHECK_EQ_U64(test, bill(INVOICES_KIND_INVOICE, VP_EUR, 10000, "204000028"), 1);
    CHECK_EQ_U64(test, bill(INVOICES_KIND_CREDIT_NOTE, VP_EUR, 2500, "204000028"), 2);
    CHECK_EQ_U64(test, bill(INVOICES_KIND_PROFORMA, VP_EUR, 90000, "204000028"), 3);
    CHECK_EQ_U64(test, bill(INVOICES_KIND_INVOICE, VP_BGN, 195583, "204000028"), 4);
    CHECK_EQ_STR(test, view_pnl_vp_says(&answered, NULL),
                 "Profit and loss 2026-11 (open; figures can still change).\n"
                 "Sales net of VAT                         0.00\n"
                 "Purchases: stock                     -1075.00\n"
                 "Result                               -1075.00\n");
}

static void t_the_tax_day_sets_the_month_of_a_purchase(ctest_t *test) {
    books_answered answered = vp_pnl("2026-11-01", BOOKS_VIEW_ACCOUNTING);
    vp_invoice_seed seed = {.kind = INVOICES_KIND_INVOICE, .currency = VP_EUR, .net_cents = 4000, .gross_cents = 4800,
                            .tax_day = "2026-11-30", .issued_day = "2026-12-02", .eik = "204000050"};
    CHECK(test, vp_open());
    CHECK_EQ_U64(test, vp_invoice(&seed), 1);
    seed.tax_day = "2026-12-01";
    seed.issued_day = "2026-11-30";
    CHECK_EQ_U64(test, vp_invoice(&seed), 2);
    CHECK_EQ_STR(test, view_pnl_vp_says(&answered, NULL),
                 "Profit and loss 2026-11 (open; figures can still change).\n"
                 "Sales net of VAT                         0.00\n"
                 "Purchases: unclassified (1 EIK)        -40.00\n"
                 "Result                                 -40.00\n");
}

static void t_an_invoice_with_only_a_found_day_is_in_no_month(ctest_t *test) {
    books_answered answered = vp_pnl("2026-11-01", BOOKS_VIEW_ACCOUNTING);
    vp_invoice_seed seed = {.kind = INVOICES_KIND_INVOICE, .currency = VP_EUR, .net_cents = 4000, .gross_cents = 4800,
                            .eik = "204000050"};
    CHECK(test, vp_open());
    CHECK_EQ_U64(test, vp_invoice(&seed), 1);
    CHECK_EQ_STR(test, view_pnl_vp_says(&answered, NULL), accounting_empty);
}

static void t_several_fee_invoices_and_uncounted_invoices_are_listed(ctest_t *test) {
    books_answered answered = vp_pnl("2026-11-01", BOOKS_VIEW_ACCOUNTING);
    CHECK(test, vp_open());
    CHECK(test, vp_class("204000074", BOOKS_CLASS_FEES));
    CHECK_EQ_U64(test, bill(INVOICES_KIND_INVOICE, VP_EUR, 1000, "204000074"), 1);
    CHECK_EQ_U64(test, bill(INVOICES_KIND_INVOICE, VP_USD, 1000, "204000050"), 2);
    CHECK_EQ_U64(test, bill(INVOICES_KIND_CREDIT_NOTE, VP_EUR, 500, "204000074"), 3);
    CHECK_EQ_U64(test, bill(INVOICES_KIND_INVOICE, VP_USD, 1000, NULL), 4);
    CHECK_EQ_STR(test, view_pnl_vp_says(&answered, NULL),
                 "Profit and loss 2026-11 (open; figures can still change).\n"
                 "Sales net of VAT                         0.00\n"
                 "Result                                   0.00\n"
                 "Fee invoices: 2 (invoice 1, 12.00 EUR; invoice 3, -6.00 EUR), documents of the fee line.\n"
                 "Not counted: 2 invoices without a euro amount (invoice 2, 4).\n");
}

static void t_a_fee_invoice_paid_by_a_match_joins_the_fee_row(ctest_t *test) {
    books_answered answered = vp_pnl("2026-11-01", BOOKS_VIEW_ACCOUNTING);
    CHECK(test, vp_open());
    CHECK(test, vp_class("204000074", BOOKS_CLASS_FEES));
    CHECK_EQ_U64(test, bill(INVOICES_KIND_INVOICE, VP_EUR, 1000, "204000074"), 1);
    CHECK(test, vp_invoice_member("2026-11-01", 1, 1200) != 0);
    CHECK(test, vp_invoice_member("2026-10-01", 1, 700) != 0);
    CHECK(test, vp_invoice_member("2026-11-01", 1, 100) != 0);
    CHECK(test, vp_invoice_member("2026-11-01", 1, 50) != 0);
    CHECK(test, vp_reason("2026-11-01", BOOKS_REASON_FEE, 0, 300) != 0);
    vp_matches()->matches[2].flags = RECON_MATCH_BALANCED | RECON_MATCH_DISSOLVED;
    vp_matches()->matches[3].flags = 0;
    CHECK_EQ_STR(test, view_pnl_vp_says(&answered, NULL),
                 "Profit and loss 2026-11 (open; figures can still change).\n"
                 "Sales net of VAT                         0.00\n"
                 "Fees                                   -15.00\n"
                 "Result                                 -15.00\n"
                 "Fee invoices: 1 (invoice 1, 12.00 EUR), documents of the fee line.\n");
}

static void t_a_closed_month_names_the_day_it_was_closed(ctest_t *test) {
    books_answered answered = vp_pnl("2026-11-01", BOOKS_VIEW_ACCOUNTING);
    CHECK(test, vp_open());
    CHECK(test, vp_close("2026-11-01", NOVEMBER_CLOSE_S, true));
    CHECK_EQ_STR(test, view_pnl_vp_says(&answered, NULL),
                 "Profit and loss 2026-11 (closed on 2026-12-01).\n"
                 "Sales net of VAT                         0.00\n"
                 "Result                                   0.00\n");
}

static void t_a_closed_month_says_when_the_figures_changed(ctest_t *test) {
    books_answered answered = vp_pnl("2026-11-01", BOOKS_VIEW_ACCOUNTING);
    CHECK(test, vp_open());
    CHECK(test, vp_close("2026-11-01", NOVEMBER_CLOSE_S, true));
    CHECK_EQ_U64(test, bill(INVOICES_KIND_INVOICE, VP_EUR, 10000, NULL), 1);
    CHECK_EQ_STR(test, view_pnl_vp_says(&answered, NULL),
                 "Profit and loss 2026-11 (closed on 2026-12-01; figures changed since).\n"
                 "Sales net of VAT                         0.00\n"
                 "Purchases: unclassified (1 EIK)       -100.00\n"
                 "Result                                -100.00\n");
}

static void t_sales_without_reports_come_from_the_receipts(ctest_t *test) {
    books_answered answered = vp_pnl("2026-11-01", BOOKS_VIEW_ACCOUNTING);
    CHECK(test, vp_open());
    CHECK(test, vp_receipt("2026-11-14", BOOKS_REGISTER_BAR, 100000, 50000));
    CHECK_EQ_STR(test, view_pnl_vp_says(&answered, NULL),
                 "Profit and loss 2026-11 (open; figures can still change).\n"
                 "Sales net of VAT                      1250.00   (bar: receipts, a report missing)\n"
                 "Result                                1250.00\n");
}

static void t_a_card_income_line_needs_a_bank_night_or_card_receipts(ctest_t *test) {
    books_answered answered = vp_pnl("2026-11-01", BOOKS_VIEW_REAL);
    CHECK(test, vp_open());
    CHECK(test, vp_bank_night("2026-11-20", 700, 50));
    CHECK(test, vp_bank_night("2026-12-01", 9000, 0));
    CHECK_EQ_STR(test, view_pnl_vp_says(&answered, NULL),
                 "Profit and loss 2026-11 (open; figures can still change).\n"
                 "Sales net of VAT                         0.00\n"
                 "Result                                   0.00\n"
                 "Card income received by the bank: 7.50 EUR; card payments on the receipts: 0.00 EUR.\n");
}

static void t_shift_pay_owed_without_a_payment_is_noted(ctest_t *test) {
    books_answered answered = vp_pnl("2026-11-01", BOOKS_VIEW_REAL);
    CHECK(test, vp_open());
    CHECK(test, vp_shift("2026-11-07", 41, 5000));
    CHECK_EQ_STR(test, view_pnl_vp_says(&answered, NULL),
                 "Profit and loss 2026-11 (open; figures can still change).\n"
                 "Sales net of VAT                         0.00\n"
                 "Result                                   0.00\n"
                 "Shift pay owed by the shifts of 2026-11: 50.00 EUR; paid as shift pay: 0.00 EUR documented by nothing, "
                 "50.00 EUR not yet paid or paid otherwise.\n");
}

static void t_shift_pay_paid_without_shifts_is_noted(ctest_t *test) {
    books_answered answered = vp_pnl("2026-11-01", BOOKS_VIEW_REAL);
    CHECK(test, vp_open());
    CHECK(test, vp_reason("2026-11-01", BOOKS_REASON_UNDOCUMENTED, BOOKS_UNDOCUMENTED_SHIFT_PAY, 3000) != 0);
    CHECK(test, strstr(view_pnl_vp_says(&answered, NULL), "Shift pay owed by the shifts of 2026-11: 0.00 EUR; paid as shift pay: 30.00 EUR") != NULL);
}

static void t_a_zsum_device_with_printed_reports_names_only_the_zsums(ctest_t *test) {
    static const int64_t amounts[BOOKS_AMOUNTS] = {0, 12000, 0, 0, 2000};
    books_answered answered = vp_pnl("2026-11-01", BOOKS_VIEW_ACCOUNTING);
    uint8_t device;
    vp_report_seed printed = {.kind = BOOKS_REPORT_VAT, .source = BOOKS_REPORT_PRINTED, .month = "2026-11-01", .amounts = amounts};
    vp_report_seed summed = {.kind = BOOKS_REPORT_VAT, .source = BOOKS_REPORT_ZSUM, .month = "2026-11-01", .amounts = amounts};
    CHECK(test, vp_open());
    device = vp_device(BOOKS_REGISTER_DOOR, BOOKS_MIRROR_NONE, "2026-02-01");
    printed.device = device;
    summed.device = device;
    CHECK(test, vp_report(&printed) && vp_report(&summed));
    CHECK(test, strstr(view_pnl_vp_says(&answered, NULL), "100.00   (door: Z sums)\n") != NULL);
}

CTEST_SUITE("view_pnl_notes", {"an_empty_month_has_a_sales_row_and_a_result", t_an_empty_month_has_a_sales_row_and_a_result},
            {"a_refunded_vat_is_worded_as_refunded", t_a_refunded_vat_is_worded_as_refunded},
            {"a_reason_of_another_month_is_not_counted", t_a_reason_of_another_month_is_not_counted},
            {"a_single_unclassified_eik_is_counted_in_the_singular", t_a_single_unclassified_eik_is_counted_in_the_singular},
            {"an_invoice_without_an_eik_is_unclassified", t_an_invoice_without_an_eik_is_unclassified},
            {"a_credit_note_a_proforma_and_a_bgn_invoice", t_a_credit_note_a_proforma_and_a_bgn_invoice},
            {"the_tax_day_sets_the_month_of_a_purchase", t_the_tax_day_sets_the_month_of_a_purchase},
            {"an_invoice_with_only_a_found_day_is_in_no_month", t_an_invoice_with_only_a_found_day_is_in_no_month},
            {"several_fee_invoices_and_uncounted_invoices_are_listed", t_several_fee_invoices_and_uncounted_invoices_are_listed},
            {"a_fee_invoice_paid_by_a_match_joins_the_fee_row", t_a_fee_invoice_paid_by_a_match_joins_the_fee_row},
            {"a_closed_month_names_the_day_it_was_closed", t_a_closed_month_names_the_day_it_was_closed},
            {"a_closed_month_says_when_the_figures_changed", t_a_closed_month_says_when_the_figures_changed},
            {"sales_without_reports_come_from_the_receipts", t_sales_without_reports_come_from_the_receipts},
            {"a_card_income_line_needs_a_bank_night_or_card_receipts", t_a_card_income_line_needs_a_bank_night_or_card_receipts},
            {"shift_pay_owed_without_a_payment_is_noted", t_shift_pay_owed_without_a_payment_is_noted},
            {"shift_pay_paid_without_shifts_is_noted", t_shift_pay_paid_without_shifts_is_noted},
            {"a_zsum_device_with_printed_reports_names_only_the_zsums", t_a_zsum_device_with_printed_reports_names_only_the_zsums})
