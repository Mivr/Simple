#include "ctest/ctest.h"
#include "systems/club/books/closetool/tests/ctfx.h"

static const char empty_pnl[] =
    "Profit and loss 2026-11 (open; figures can still change).\n"
    "Sales net of VAT                         0.00\n"
    "Result                                   0.00\n"
    "Not available: fiscal.\n";

static void t_without_fiscal_its_steps_are_unknown(ctest_t *test) {
    const char *text;
    CHECK(test, ctfx_november());
    CHECK(test, ctfx_bind_without(FISCAL_SLICE));
    text = ctfx_ok("get_month_status", "{}");
    CHECK_EQ_STR(test, ctfx_row(text, 2), "2 fiscal: unknown (fiscal not available).");
    CHECK_EQ_STR(test, ctfx_row(text, 6), "6 shifts: unknown (fiscal not available).");
    CHECK_EQ_STR(test, ctfx_ok("get_fiscal_month", "{}"), "Not available: fiscal.\n");
    CHECK_EQ_STR(test, ctfx_ok("list_fiscal_devices", "{}"), "Not available: fiscal.\n");
    CHECK_EQ_STR(test, ctfx_ok("get_month_pnl", "{}"), empty_pnl);
}

static void t_without_invoices_or_bank_books(ctest_t *test) {
    const char *text;
    CHECK(test, ctfx_november());
    CHECK(test, ctfx_bind_without(INVOICES_SLICE));
    CHECK_EQ_STR(test, ctfx_row(ctfx_ok("get_month_status", "{}"), 3), "3 invoices: unknown (invoices not available).");
    CHECK_EQ_STR(test, ctfx_ok("set_supplier_class", "{\"eik\":\"204000010\",\"class\":\"rent\"}"),
                 "Set 204000010 (no invoice yet) to rent.\nNot available: invoices.\n");
    CHECK(test, ctfx_bind_without(BANKBOOK_SLICE));
    text = ctfx_ok("get_month_status", "{}");
    CHECK_EQ_STR(test, ctfx_row(text, 1), "1 statements: unknown (bankbook not available).");
    CHECK_EQ_STR(test, ctfx_row(text, 4), "4 bank_matched: unknown (bankbook not available).");
    CHECK_EQ_STR(test, ctfx_row(text, 5), "5 cash: unknown (bankbook not available).");
    CHECK(test, ctfx_bind_without(CARDPAY_SLICE));
    text = ctfx_ok("get_month_pnl", "{\"view\":\"real\"}");
    CHECK_EQ_STR(test, ctfx_row(text, ctfx_rows(text) - 1u), "Not available: cardpay.");
}

CTEST_SUITE("closetool_slices", {"without_fiscal_its_steps_are_unknown", t_without_fiscal_its_steps_are_unknown},
            {"without_invoices_or_bank_books", t_without_invoices_or_bank_books})
