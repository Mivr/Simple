#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/books/closetool/tests/ctfx.h"
#include "systems/club/staff/shifts/shifts.h"

enum { STAFF = LEDGER_CATEGORY_OPERATIONS, FILES = 1287, OPENING = 1000000, PAID_OUT = 447496, SHIFT_PAY = 98500 };

typedef struct {
    int32_t gross;
    int32_t net;
    uint16_t currency;
    uint8_t kind;
    const char *eik;
    uint32_t invoice;
} bill_t;

typedef struct {
    int64_t amount;
    uint8_t reason;
    uint32_t invoice;
} money_t;

static const bill_t bills[] = {
    {12000, 10000, CTFX_USD, INVOICES_KIND_INVOICE, NULL, 1288},
    {420000, 350000, CTFX_EUR, INVOICES_KIND_INVOICE, "204000028", 1289},
    {4210, 3508, CTFX_EUR, INVOICES_KIND_INVOICE, "204000074", 1290},
    {374440, 312033, CTFX_EUR, INVOICES_KIND_INVOICE, "204000028", 1291},
    {60000, 50000, CTFX_EUR, INVOICES_KIND_CREDIT_NOTE, "204000028", 1292},
    {250000, 250000, CTFX_EUR, INVOICES_KIND_INVOICE, "204000035", 1293},
    {162000, 135000, CTFX_EUR, INVOICES_KIND_INVOICE, "204000010", 1294},
    {54154, 45128, CTFX_EUR, INVOICES_KIND_INVOICE, "204000042", 1295},
    {13488, 11240, CTFX_EUR, INVOICES_KIND_INVOICE, "204000050", 1296},
    {12000, 10000, CTFX_EUR, INVOICES_KIND_INVOICE, "204000067", 1297},
};

static const money_t moneys[] = {
    {-5393, RECON_REASON_FEE, 0},         {-5393, RECON_REASON_FEE, 0},        {-4210, 0, 1290},
    {-150000, RECON_REASON_SALARY, 0},    {-48000, RECON_REASON_CONTRIBUTIONS, 0},
    {-3500, RECON_REASON_OTHER_TAX, 0},   {-231000, RECON_REASON_VAT, 0},
};

static const struct {
    const char *eik;
    uint8_t class_kind;
} classes[] = {
    {"204000028", MONTHEND_CLASS_STOCK},    {"204000035", MONTHEND_CLASS_RENT}, {"204000010", MONTHEND_CLASS_SECURITY},
    {"204000042", MONTHEND_CLASS_SERVICES}, {"204000074", MONTHEND_CLASS_FEES},
};

static const char *const reports[] = {
    "{\"label\":\"bar-1\",\"vendor\":\"daisy\",\"register\":\"bar\",\"mirror\":\"pos\",\"pos_register\":2,\"serial\":"
    "\"XB000101\",\"from_date\":\"2025-06-01\"}",
    "{\"label\":\"door-1\",\"vendor\":\"datecs\",\"register\":\"door\",\"mirror\":\"none\",\"serial\":\"XD000201\","
    "\"from_date\":\"2026-02-01\"}",
    "{\"device\":\"bar-1\",\"month\":\"2026-11\",\"kind\":\"payments\",\"figures\":{\"cash\":6455,\"card\":9105.40,"
    "\"total\":15560.40},\"file_id\":1280}",
    "{\"device\":\"bar-1\",\"month\":\"2026-11\",\"kind\":\"vat\",\"figures\":{\"group_a\":1820.40,\"group_b\":13740,"
    "\"rate_b\":\"20.00\",\"vat\":2290},\"file_id\":1281}",
    "{\"device\":\"door-1\",\"month\":\"2026-11\",\"kind\":\"payments\",\"source\":\"zsum\",\"figures\":{\"cash\":12000,"
    "\"total\":12000},\"first_z\":191,\"last_z\":220,\"z_count\":30}",
    "{\"device\":\"door-1\",\"month\":\"2026-11\",\"kind\":\"vat\",\"source\":\"zsum\",\"figures\":{\"group_b\":12000,"
    "\"rate_b\":\"20.00\",\"vat\":2000},\"first_z\":191,\"last_z\":220,\"z_count\":30}",
};

static const char pnl_example[] =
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

static bool pnl_invoices(void) {
    size_t position;
    for (position = 0; position < sizeof bills / sizeof bills[0]; position++) {
        ctfx_invoice_t spec = {bills[position].gross, bills[position].net, bills[position].currency,
                               bills[position].kind, "Example Supplier Ltd", "N-1", bills[position].eik,
                               "2026-11-10", NULL};
        if (ctfx_invoice(&spec) != bills[position].invoice) return false;
    }
    for (position = 0; position < sizeof classes / sizeof classes[0]; position++) {
        if (!ctfx_class(classes[position].eik, classes[position].class_kind)) return false;
    }
    return true;
}

static bool pnl_bank(void) {
    size_t position;
    if (ctfx_account("bank-main", CTFX_EUR, NULL, "2025-01-01") != 1) return false;
    if (ctfx_statement(1, "2026-11-01", "2026-11-30", OPENING, OPENING - PAID_OUT, 7, 0) != 1) return false;
    for (position = 0; position < sizeof moneys / sizeof moneys[0]; position++) {
        uint32_t line = ctfx_line(1, "2026-11-20", moneys[position].amount, BANKBOOK_KIND_TRANSFER_OUT, NULL, NULL);
        uint32_t match = moneys[position].invoice == 0 ? ctfx_settle_line(line, moneys[position].reason, 0)
                                                       : ctfx_pay_invoice(line, moneys[position].invoice);
        if (line == 0 || match == 0) return false;
    }
    return true;
}

static bool pnl_cash(void) {
    uint32_t first = ctfx_cash("2026-11-07", 108000, LEDGER_OUT, LEDGER_KIND_EXPENSE, STAFF, "Boris Kolev");
    uint32_t second = ctfx_cash("2026-11-14", 108000, LEDGER_OUT, LEDGER_KIND_EXPENSE, STAFF, "Boris Kolev");
    uint32_t third = ctfx_cash("2026-11-15", 18450, LEDGER_OUT, LEDGER_KIND_EXPENSE, LEDGER_CATEGORY_SUPPLIES, NULL);
    return first != 0 && second != 0 && third != 0 && ctfx_settle_shift_pay(first, "2026-11-07", CTFX_BORIS) != 0 &&
           ctfx_settle_shift_pay(second, "2026-11-14", CTFX_BORIS) != 0 &&
           ctfx_settle_cash(third, RECON_REASON_UNDOCUMENTED, RECON_UNDOCUMENTED_PURCHASE) != 0;
}

static bool pnl_sales(void) {
    static const char *const nights[] = {"2026-11-07", "2026-11-14", "2026-11-21", "2026-11-28"};
    size_t position;
    for (position = 0; position < sizeof reports / sizeof reports[0]; position++) {
        bool is_error = true;
        (void)ctfx_call(position < 2 ? "set_fiscal_device" : "submit_fiscal_report", reports[position], &is_error);
        if (is_error) return false;
    }
    for (position = 0; position < sizeof nights / sizeof nights[0]; position++) {
        if (!ctfx_shift(nights[position], CTFX_BORIS, SHIFTS_ROW_TIMES_FIXED | SHIFTS_ROW_PAY_FIXED, SHIFT_PAY)) {
            return false;
        }
    }
    return ctfx_receipt("2026-11-14", SALES_REG_BAR, 645500, 910540, 182040) &&
           ctfx_card_sale("2026-11-14", 912040, 1);
}

static bool pnl_world(void) {
    return ctfx_open(ctfx_local("2026-12-06", 10, 0)) && ctfx_files_until(FILES) == FILES && pnl_invoices() &&
           pnl_bank() && pnl_cash() && pnl_sales();
}

static void same(ctest_t *test, const char *got, const char *want) {
    CHECK_EQ_STR(test, ctfx_tail(got, want), ctfx_tail(want, got));
}

static void t_the_worked_month_is_checked_by_hand(ctest_t *test) {
    CHECK(test, pnl_world());
    same(test, ctfx_ok("get_month_pnl", "{\"month\":\"2026-11\",\"view\":\"both\"}"), pnl_example);
}

static void t_a_missing_report_falls_back_to_the_receipts(ctest_t *test) {
    CHECK(test, ctfx_november());
    CHECK_EQ_STR(test, ctfx_ok("get_month_pnl", "{\"month\":\"2026-11\"}"),
                 "Profit and loss 2026-11 (open; figures can still change).\n"
                 "Sales net of VAT                      6695.83   (bar: fiscal reports and receipts, a report missing; "
                 "door: Z sums)\n"
                 "Tips collected (group A)               210.30   (passed to staff; not in the result)\n"
                 "Result                                6695.83\n");
    CHECK_EQ_STR(test, ctfx_ok("get_month_pnl", "{\"month\":\"2026-11\",\"view\":\"real\"}"),
                 "Profit and loss 2026-11 (open; figures can still change).\n"
                 "Sales net of VAT                      6695.83   (bar: fiscal reports and receipts, a report missing; "
                 "door: Z sums)\n"
                 "Tips collected (group A)               210.30   (passed to staff; not in the result)\n"
                 "Result                                6695.83\n"
                 "Shift pay owed by the shifts of 2026-11: 80.00 EUR; paid as shift pay: 0.00 EUR documented by "
                 "nothing, 80.00 EUR not yet paid or paid otherwise.\n"
                 "Card income received by the bank: 0.00 EUR; card payments on the receipts: 3295.20 EUR.\n");
    CHECK_EQ_STR(test, ctfx_ok("get_month_pnl", "{\"month\":\"2026-10\"}"),
                 "Profit and loss 2026-10 (open; figures can still change).\n"
                 "Sales net of VAT                      4916.66   (bar: fiscal reports; door: Z sums)\n"
                 "Result                                4916.66\n");
}

CTEST_SUITE("closetool_pnl", {"the_worked_month_is_checked_by_hand", t_the_worked_month_is_checked_by_hand},
            {"a_missing_report_falls_back_to_the_receipts", t_a_missing_report_falls_back_to_the_receipts})
