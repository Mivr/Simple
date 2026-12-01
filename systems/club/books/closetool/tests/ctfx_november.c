#include <string.h>

#include "systems/club/books/closetool/tests/ctfx.h"
#include "systems/club/staff/shifts/shifts.h"

enum {
    FILLER_LINES = 801,
    FILLER_ENTRIES = 1289,
    UNMATCHED_LINES = 22,
    TAKEN_OUT = 30,
    WALLET_OPENING = 287510,
    FILES = 1403
};

static const char *const filler_months[][2] = {
    {"2025-01-01", "2025-01-31"}, {"2025-02-01", "2025-02-28"}, {"2025-03-01", "2025-03-31"},
    {"2025-04-01", "2025-04-30"}, {"2025-05-01", "2025-05-31"}, {"2025-06-01", "2025-06-30"},
    {"2025-07-01", "2025-07-31"}, {"2025-08-01", "2025-08-31"}, {"2025-09-01", "2025-09-30"},
    {"2025-10-01", "2025-10-31"}, {"2025-11-01", "2025-11-30"}, {"2025-12-01", "2025-12-31"},
};

static const char bar_one[] =
    "{\"label\":\"bar-1\",\"vendor\":\"daisy\",\"register\":\"bar\",\"mirror\":\"pos\",\"pos_register\":2,\"serial\":"
    "\"XB000101\",\"fiscal_memory\":\"50000101\",\"from_date\":\"2025-06-01\"}";

static const char door_one[] =
    "{\"label\":\"door-1\",\"vendor\":\"datecs\",\"register\":\"door\",\"mirror\":\"none\",\"serial\":\"xd000201\","
    "\"fiscal_memory\":\"02000201\",\"from_date\":\"2026-02-01\"}";

static const char *const reports[] = {
    "{\"device\":\"bar-1\",\"month\":\"2026-10\",\"kind\":\"payments\",\"figures\":{\"cash\":1900,\"card\":3000,"
    "\"total\":4900},\"file_id\":1290,\"checked\":true}",
    "{\"device\":\"bar-1\",\"month\":\"2026-10\",\"kind\":\"vat\",\"figures\":{\"group_b\":4900,\"rate_b\":\"20.00\","
    "\"vat\":816.67},\"file_id\":1291,\"checked\":true}",
    "{\"device\":\"bar-1\",\"month\":\"2026-11\",\"kind\":\"vat\",\"figures\":{\"group_a\":210.30,\"group_b\":5204.40,"
    "\"rate_b\":\"20.00\",\"vat\":867.40},\"file_id\":1403,\"review\":[\"group_a\",\"group_b\"]}",
    "{\"device\":\"door-1\",\"month\":\"2026-10\",\"kind\":\"payments\",\"source\":\"zsum\",\"figures\":{\"cash\":1000,"
    "\"total\":1000},\"first_z\":160,\"last_z\":190,\"z_count\":31}",
    "{\"device\":\"door-1\",\"month\":\"2026-10\",\"kind\":\"vat\",\"source\":\"zsum\",\"figures\":{\"group_b\":1000,"
    "\"rate_b\":\"20.00\",\"vat\":166.67},\"first_z\":160,\"last_z\":190,\"z_count\":31}",
    "{\"device\":\"door-1\",\"month\":\"2026-11\",\"kind\":\"payments\",\"source\":\"zsum\",\"figures\":{\"cash\":1520.40,"
    "\"card\":1310.20,\"total\":2830.60},\"first_z\":191,\"last_z\":220,\"z_count\":30}",
    "{\"device\":\"door-1\",\"month\":\"2026-11\",\"kind\":\"vat\",\"source\":\"zsum\",\"figures\":{\"group_b\":2830.60,"
    "\"rate_b\":\"20.00\",\"rate_v\":\"20.00\",\"rate_g\":\"9.00\",\"vat\":471.77},\"first_z\":191,\"last_z\":220,"
    "\"z_count\":30}",
};

static bool old_bank(uint8_t account) {
    size_t month;
    uint32_t made = 0, position;
    if (ctfx_statement(account, filler_months[0][0], filler_months[0][1], 0, FILLER_LINES * 100, FILLER_LINES, 1) != 1) {
        return false;
    }
    for (month = 1; month < sizeof filler_months / sizeof filler_months[0]; month++) {
        int64_t balance = FILLER_LINES * 100;
        if (ctfx_statement(account, filler_months[month][0], filler_months[month][1], balance, balance, 0, 1) == 0) {
            return false;
        }
    }
    for (position = 0; position < FILLER_LINES; position++) {
        if (ctfx_line(1, "2025-01-15", 100, BANKBOOK_KIND_TRANSFER_IN, NULL, NULL) != 0) made++;
    }
    return made == FILLER_LINES;
}

static bool november_bank(void) {
    uint32_t position;
    if (ctfx_account("pay-old", CTFX_EUR, "LT123500010001234567", "2025-03-01") != 1) return false;
    if (ctfx_account("wallet-eur", CTFX_EUR, "BG18XMPL91550123456789", "2025-06-01") != 2) return false;
    if (ctfx_account("old-bank", CTFX_EUR, NULL, "2025-01-01") != 3 || !old_bank(3)) return false;
    if (ctfx_statement(1, "2026-11-01", "2026-11-30", 0, 0, 0, 1201) != 13) return false;
    if (ctfx_statement(2, "2026-11-01", "2026-11-30", WALLET_OPENING, WALLET_OPENING - 140612, 23, 0) != 14) {
        return false;
    }
    for (position = 0; position < UNMATCHED_LINES; position++) {
        if (ctfx_line(14, "2026-11-12", -5000, BANKBOOK_KIND_FEE, NULL, NULL) == 0) return false;
    }
    return ctfx_line(14, "2026-11-20", -30612, BANKBOOK_KIND_TRANSFER_OUT, NULL, NULL) == 824;
}

static bool november_cash(void) {
    uint32_t position;
    for (position = 0; position < FILLER_ENTRIES; position++) {
        if (ctfx_cash("2026-10-15", 1000, LEDGER_IN, LEDGER_KIND_INCOME, 1, NULL) == 0) return false;
    }
    for (position = 0; position < TAKEN_OUT; position++) {
        if (ctfx_cash("2026-11-10", 7000, LEDGER_OUT, LEDGER_KIND_EXPENSE, 1, NULL) == 0) return false;
    }
    return ctfx_cash("2026-11-11", 21000, LEDGER_OUT, LEDGER_KIND_EXPENSE, 1, NULL) == 1320 &&
           ctfx_count("2026-11-30", 50000, 50000);
}

static bool november_fiscal(void) {
    size_t position;
    if (strncmp(ctfx_ok("set_fiscal_device", bar_one), "Added device 1 bar-1.", 21) != 0) return false;
    if (strncmp(ctfx_ok("set_fiscal_device", door_one), "Added device 2 door-1.", 22) != 0) return false;
    for (position = 0; position < sizeof reports / sizeof reports[0]; position++) {
        if (strncmp(ctfx_ok("submit_fiscal_report", reports[position]), "Recorded", 8) != 0) return false;
    }
    return ctfx_receipt("2026-11-14", SALES_REG_BAR, 211650, 329520, 21030) &&
           ctfx_refund("2026-11-14", SALES_REG_BAR, 1200) &&
           ctfx_shift("2026-11-14", CTFX_BORIS, SHIFTS_ROW_TIMES_FIXED | SHIFTS_ROW_PAY_FIXED, 8000);
}

bool ctfx_november(void) {
    return ctfx_open(ctfx_local("2026-12-06", 10, 0)) && ctfx_files_until(FILES) == FILES && november_bank() &&
           november_cash() && november_fiscal();
}
