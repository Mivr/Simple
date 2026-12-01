#include "systems/club/books/monthcheck/tests/mcfx.h"

static bool clean_bank(mcfx_world_t *world) {
    uint8_t account = mcfx_account(world, "main-eur", MCFX_EUR, "2026-10-01", NULL);
    uint16_t statement = mcfx_statement(world, account, "2026-10-01", "2026-11-30", 100000, 93000, 2, 5);
    uint32_t salary_line = mcfx_line(world, account, statement, "2026-11-10", -12000);
    uint32_t card_line = mcfx_line(world, account, statement, "2026-11-20", 5000);
    uint32_t salary = mcfx_match(world, RECON_LINE, salary_line, -12000, mcfx_day("2026-11-10"));
    uint32_t card = mcfx_match(world, RECON_LINE, card_line, 5000, mcfx_day("2026-11-20"));
    return account == 1 && statement == 1 && salary == 1 && card == 2 &&
           mcfx_reason(world, salary, RECON_REASON_SALARY, 0, 12000) &&
           mcfx_reason(world, card, RECON_REASON_CARD_INCOME, 0, -5000);
}

static bool clean_cash(mcfx_world_t *world) {
    uint32_t taken = mcfx_cash(world, "2026-11-14", LEDGER_OUT, 2500);
    uint32_t match = mcfx_match(world, RECON_CASH, taken, -2500, mcfx_day("2026-11-14"));
    return mcfx_cash(world, "2026-11-14", LEDGER_IN, 10000) == 2 && taken == 1 && match == 3 &&
           mcfx_reason(world, match, RECON_REASON_UNDOCUMENTED, RECON_UNDOCUMENTED_PURCHASE, 2500) &&
           mcfx_count(world, "2026-11-30");
}

static bool clean_fiscal(mcfx_world_t *world) {
    const int64_t payments[FISCAL_AMOUNTS] = {10000, 20000, 0, 30000, 0};
    const int64_t vat[FISCAL_AMOUNTS] = {0, 30000, 0, 0, 5000};
    uint8_t device = mcfx_device(world, SALES_REG_BAR, FISCAL_MIRROR_POS, "2026-01-01");
    return device == 1 && mcfx_receipt(world, "2026-11-14", SALES_REG_BAR, 10000, 20000, 0) &&
           mcfx_report(world, device, FISCAL_REPORT_PAYMENTS, FISCAL_SOURCE_PRINTED, "2026-11-01", payments, 11) &&
           mcfx_report(world, device, FISCAL_REPORT_VAT, FISCAL_SOURCE_PRINTED, "2026-11-01", vat, 12);
}

static bool clean_people(mcfx_world_t *world) {
    int64_t decided = mcfx_utc("2026-12-04", MCFX_NOON);
    return mcfx_shift(world, "2026-11-14", 1, MCFX_PERSON, SHIFTS_ROW_TIMES_FIXED | SHIFTS_ROW_PAY_FIXED, 8000) &&
           mcfx_mark(world, "2026-11-01", MONTHEND_ITEM_PAPER_INVOICES_SCANNED, MONTHEND_CONFIRM, 0, 0, decided) &&
           mcfx_mark(world, "2026-11-01", MONTHEND_ITEM_UNDOCUMENTED_REVIEWED, MONTHEND_CONFIRM, 0, 0, decided);
}

bool mcfx_clean_month(mcfx_world_t *world) {
    mcfx_reset(world);
    return clean_bank(world) && clean_cash(world) && clean_fiscal(world) && clean_people(world);
}
