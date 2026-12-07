#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/view_pnl/tests/view_pnl_bench.h"
#include "systems/money/books/view_pnl/tests/view_pnl_world.h"

static const char heading[] = "Profit and loss 2026-11 (open; figures can still change).\n";

static const char accounting_rows[] =
    "Sales net of VAT                     21450.00   (bar: fiscal reports; door: Z sums)\n"
    "Tips collected (group A)              1820.40   (passed to staff; not in the result)\n"
    "Purchases: stock                     -6120.33\n"
    "Purchases: rent                      -2500.00\n"
    "Purchases: security                  -1350.00\n"
    "Purchases: services                   -451.28\n"
    "Purchases: unclassified (2 EIKs)      -212.40\n"
    "Fees                                  -149.96\n"
    "Salaries                             -1500.00\n"
    "Contributions                         -480.00\n"
    "Other taxes                            -35.00\n";

static const char shared_notes[] =
    "VAT paid to the tax office: 2310.00 EUR (not in the result).\n"
    "Fee invoices: 1 (invoice 1290, 42.10 EUR), documents of the fee line.\n";

static const char real_notes[] =
    "Shift pay owed by the shifts of 2026-11: 3940.00 EUR; paid as shift pay: 2160.00 EUR documented by nothing, "
    "1780.00 EUR not yet paid or paid otherwise.\n"
    "Card income received by the bank: 9120.40 EUR; card payments on the receipts: 9105.40 EUR.\n";

static const char last_note[] = "Not counted: 1 invoice without a euro amount (invoice 1288).\n";

static const char both_example[] =
    "Profit and loss 2026-11 (open; figures can still change).\n"
    "                                   accounting      real\n"
    "Sales net of VAT                     21450.00  21450.00   (bar: fiscal reports; door: Z sums)\n"
    "Tips collected (group A)              1820.40   1820.40   (passed to staff; not in the result)\n"
    "Purchases: stock                     -6120.33  -6120.33\n"
    "Purchases: rent                      -2500.00  -2500.00\n"
    "Purchases: security                  -1350.00  -1350.00\n"
    "Purchases: services                   -451.28   -451.28\n"
    "Purchases: unclassified (2 EIKs)      -212.40   -212.40\n"
    "Fees                                  -149.96   -149.96\n"
    "Salaries                             -1500.00  -1500.00\n"
    "Contributions                         -480.00   -480.00\n"
    "Other taxes                            -35.00    -35.00\n"
    "Undocumented: shift pay                     -  -2160.00\n"
    "Undocumented: purchases                     -   -184.50\n"
    "Result                                8651.03   6306.53\n"
    "VAT paid to the tax office: 2310.00 EUR (not in the result).\n"
    "Fee invoices: 1 (invoice 1290, 42.10 EUR), documents of the fee line.\n"
    "Shift pay owed by the shifts of 2026-11: 3940.00 EUR; paid as shift pay: 2160.00 EUR documented by nothing, "
    "1780.00 EUR not yet paid or paid otherwise.\n"
    "Card income received by the bank: 9120.40 EUR; card payments on the receipts: 9105.40 EUR.\n"
    "Not counted: 1 invoice without a euro amount (invoice 1288).\n";

static char expected[2048];

static void same(ctest_t *test, const char *got, const char *want) {
    CHECK_EQ_STR(test, got, want);
}

static void t_the_worked_month_is_checked_by_hand(ctest_t *test) {
    books_answered answered = vp_pnl("2026-11-01", BOOKS_VIEW_BOTH);
    bool is_error = true;
    CHECK(test, world_worked_month());
    same(test, vp_text(&answered, NULL, &is_error), both_example);
    CHECK(test, !is_error);
}

static void t_the_accounting_view_has_one_column_and_no_real_notes(ctest_t *test) {
    books_answered answered = vp_pnl("2026-11-01", BOOKS_VIEW_ACCOUNTING);
    CHECK(test, world_worked_month());
    strcpy(expected, heading);
    strcat(expected, accounting_rows);
    strcat(expected, "Result                                8651.03\n");
    strcat(expected, shared_notes);
    strcat(expected, last_note);
    same(test, view_pnl_vp_says(&answered, NULL), expected);
}

static void t_the_real_view_adds_the_undocumented_rows_and_notes(ctest_t *test) {
    books_answered answered = vp_pnl("2026-11-01", BOOKS_VIEW_REAL);
    CHECK(test, world_worked_month());
    strcpy(expected, heading);
    strcat(expected, accounting_rows);
    strcat(expected, "Undocumented: shift pay              -2160.00\n");
    strcat(expected, "Undocumented: purchases               -184.50\n");
    strcat(expected, "Result                                6306.53\n");
    strcat(expected, shared_notes);
    strcat(expected, real_notes);
    strcat(expected, last_note);
    same(test, view_pnl_vp_says(&answered, NULL), expected);
}

CTEST_SUITE("view_pnl_month", {"the_worked_month_is_checked_by_hand", t_the_worked_month_is_checked_by_hand},
            {"the_accounting_view_has_one_column_and_no_real_notes", t_the_accounting_view_has_one_column_and_no_real_notes},
            {"the_real_view_adds_the_undocumented_rows_and_notes", t_the_real_view_adds_the_undocumented_rows_and_notes})
