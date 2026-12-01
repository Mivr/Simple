#include <string.h>

#include "systems/club/books/closetool/tests/ctfx.h"
#include "systems/club/staff/shifts/shifts.h"

enum {
    FILES = 1403,
    OLD_STATEMENTS = 12,
    FEE_LINES = 158,
    LINES = 160,
    INVOICES = 142,
    NIGHTS = 30,
    DOCUMENTED_OUT = 36,
    SHIFT_PAY = 98500,
    WALLET_OPENING = 279097,
    WALLET_CLOSING = 312055
};

static const char *const old_months[OLD_STATEMENTS][2] = {
    {"2025-11-01", "2025-11-30"}, {"2025-12-01", "2025-12-31"}, {"2026-01-01", "2026-01-31"},
    {"2026-02-01", "2026-02-28"}, {"2026-03-01", "2026-03-31"}, {"2026-04-01", "2026-04-30"},
    {"2026-05-01", "2026-05-31"}, {"2026-06-01", "2026-06-30"}, {"2026-07-01", "2026-07-31"},
    {"2026-08-01", "2026-08-31"}, {"2026-09-01", "2026-09-30"}, {"2026-10-01", "2026-10-31"},
};

static const char bar_one[] =
    "{\"label\":\"bar-1\",\"vendor\":\"daisy\",\"register\":\"bar\",\"mirror\":\"pos\",\"pos_register\":2,\"serial\":"
    "\"XB000101\",\"fiscal_memory\":\"50000101\",\"from_date\":\"2025-06-01\"}";

static const char door_one[] =
    "{\"label\":\"door-1\",\"vendor\":\"datecs\",\"register\":\"door\",\"mirror\":\"none\",\"serial\":\"XD000201\","
    "\"fiscal_memory\":\"02000201\",\"from_date\":\"2026-02-01\"}";

static const char *const reports[] = {
    "{\"device\":\"bar-1\",\"month\":\"2026-11\",\"kind\":\"payments\",\"figures\":{\"cash\":5000,\"card\":8000,"
    "\"total\":13000},\"file_id\":1402,\"checked\":true}",
    "{\"device\":\"bar-1\",\"month\":\"2026-11\",\"kind\":\"vat\",\"figures\":{\"group_b\":13000,\"rate_b\":\"20.00\","
    "\"vat\":2166.67},\"file_id\":1403,\"checked\":true}",
    "{\"device\":\"door-1\",\"month\":\"2026-11\",\"kind\":\"payments\",\"source\":\"zsum\",\"figures\":{\"cash\":"
    "12930.10,\"total\":12930.10},\"first_z\":191,\"last_z\":220,\"z_count\":30}",
    "{\"device\":\"door-1\",\"month\":\"2026-11\",\"kind\":\"vat\",\"source\":\"zsum\",\"figures\":{\"group_b\":"
    "12930.10,\"rate_b\":\"20.00\",\"vat\":2155.02},\"first_z\":191,\"last_z\":220,\"z_count\":30}",
};

static const char *const marks[] = {
    "{\"month\":\"2026-11\",\"item\":\"shifts\",\"mark\":\"waive\",\"note\":\"Nights of door-1 checked by hand\"}",
    "{\"month\":\"2026-11\",\"item\":\"paper_invoices_scanned\"}",
    "{\"month\":\"2026-11\",\"item\":\"undocumented_reviewed\"}",
};

static char g_night[16];

static const char *night_of(uint32_t day) {
    memcpy(g_night, "2026-11-", 8);
    g_night[8] = (char)('0' + day / 10u);
    g_night[9] = (char)('0' + day % 10u);
    g_night[10] = 0;
    return g_night;
}

static bool package_statements(void) {
    size_t month;
    if (ctfx_account("pay-old", CTFX_EUR, "LT123500010001234567", "2025-03-01") != 1) return false;
    if (ctfx_account("wallet-eur", CTFX_EUR, "BG18XMPL91550123456789", "2025-06-01") != 2) return false;
    for (month = 0; month < OLD_STATEMENTS; month++) {
        if (ctfx_statement(1, old_months[month][0], old_months[month][1], 0, 0, 0, 0) != month + 1u) return false;
    }
    return ctfx_statement(1, "2026-11-01", "2026-11-30", 0, 0, 0, 1201) == 13 &&
           ctfx_statement(2, "2026-11-01", "2026-11-30", WALLET_OPENING, WALLET_CLOSING, LINES, 1202) == 14;
}

static bool package_lines(void) {
    uint32_t position, line;
    line = ctfx_line(14, "2026-11-02", 621000, BANKBOOK_KIND_TRANSFER_IN, "Owner", "Deposit");
    if (line == 0 || ctfx_settle_line(line, RECON_REASON_OWNER, 0) == 0) return false;
    for (position = 0; position < FEE_LINES; position++) {
        line = ctfx_line(14, night_of(position % NIGHTS + 1u), -50, BANKBOOK_KIND_FEE, NULL, NULL);
        if (line == 0 || ctfx_settle_line(line, RECON_REASON_FEE, 0) == 0) return false;
    }
    line = ctfx_line(14, "2026-11-30", -580142, BANKBOOK_KIND_TRANSFER_OUT, "Staff", "Salaries");
    return line == LINES && ctfx_settle_line(line, RECON_REASON_SALARY, 0) != 0;
}

static bool package_invoices(void) {
    char number[16];
    ctfx_invoice_t spec;
    uint32_t position;
    memset(&spec, 0, sizeof spec);
    spec.currency = CTFX_EUR;
    spec.kind = INVOICES_KIND_INVOICE;
    spec.supplier = "Example Foods Ltd";
    spec.eik = "204000028";
    spec.issued = "2026-11-10";
    spec.number = number;
    for (position = 1; position <= INVOICES; position++) {
        spec.gross_cents = position == INVOICES ? 12420 : 7600;
        spec.net_cents = position == INVOICES ? 10350 : 6333;
        ctfx_numbered(number, sizeof number, "F-", position);
        if (ctfx_invoice(&spec) != FILES + position) return false;
    }
    return true;
}

static bool cash_out(uint32_t day, int32_t cents, uint8_t reason, uint8_t undocumented) {
    uint32_t entry = ctfx_cash(night_of(day), cents, LEDGER_OUT, LEDGER_KIND_EXPENSE, LEDGER_CATEGORY_SUPPLIES, NULL);
    return entry != 0 && ctfx_settle_cash(entry, reason, undocumented) != 0;
}

static bool package_cash(void) {
    uint32_t day, position;
    for (day = 1; day <= NIGHTS; day++) {
        if (ctfx_cash(night_of(day), 10000, LEDGER_IN, LEDGER_KIND_INCOME, LEDGER_CATEGORY_OPERATIONS, NULL) == 0 ||
            ctfx_cash(night_of(day), 10000, LEDGER_IN, LEDGER_KIND_INCOME, LEDGER_CATEGORY_OPERATIONS, NULL) == 0) {
            return false;
        }
    }
    for (position = 0; position < DOCUMENTED_OUT; position++) {
        int32_t cents = position + 1u == DOCUMENTED_OUT ? 7800 : 7900;
        if (!cash_out(position % NIGHTS + 1u, cents, RECON_REASON_SALARY, 0)) return false;
    }
    if (!cash_out(7, 100000, RECON_REASON_UNDOCUMENTED, RECON_UNDOCUMENTED_OTHER) ||
        !cash_out(14, 100000, RECON_REASON_UNDOCUMENTED, RECON_UNDOCUMENTED_OTHER) ||
        !cash_out(21, 34450, RECON_REASON_UNDOCUMENTED, RECON_UNDOCUMENTED_PURCHASE)) {
        return false;
    }
    for (day = 1; day <= NIGHTS; day++) {
        if (!ctfx_count(night_of(day), 50000, 50000)) return false;
    }
    return true;
}

static bool package_sales(void) {
    uint32_t day;
    size_t position;
    if (strncmp(ctfx_ok("set_fiscal_device", bar_one), "Added device 1 bar-1.", 21) != 0) return false;
    if (strncmp(ctfx_ok("set_fiscal_device", door_one), "Added device 2 door-1.", 22) != 0) return false;
    for (position = 0; position < sizeof reports / sizeof reports[0]; position++) {
        if (strncmp(ctfx_ok("submit_fiscal_report", reports[position]), "Recorded", 8) != 0) return false;
    }
    for (day = 7; day <= 28; day += 7) {
        if (!ctfx_shift(night_of(day), CTFX_BORIS, SHIFTS_ROW_TIMES_FIXED | SHIFTS_ROW_PAY_FIXED, SHIFT_PAY)) {
            return false;
        }
    }
    return ctfx_receipt("2026-11-14", SALES_REG_BAR, 500000, 800000, 0) &&
           ctfx_receipt("2026-11-14", SALES_REG_DOOR, 1293010, 0, 0);
}

bool ctfx_package_ready(void) {
    size_t position;
    if (!ctfx_open(ctfx_local("2026-12-06", 10, 0)) || ctfx_files_until(FILES) != FILES) return false;
    if (!package_statements() || !package_lines() || !package_invoices() || !package_cash() || !package_sales()) {
        return false;
    }
    for (position = 0; position < sizeof marks / sizeof marks[0]; position++) {
        bool is_error = true;
        (void)ctfx_call("confirm_month_item", marks[position], &is_error);
        if (is_error) return false;
    }
    ctfx_set_now(ctfx_local("2026-12-09", 18, 40));
    return true;
}
