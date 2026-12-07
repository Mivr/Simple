#include <string.h>

#include "systems/money/books/monthcheck/tests/monthcheck_world.h"

static const int64_t clean_payments[BOOKS_AMOUNTS] = {10000, 20000, 0, 30000, 0};
static const int64_t clean_vat[BOOKS_AMOUNTS] = {0, 30000, 0, 0, 5000};

static bool clean_bank(void) {
    uint8_t account = world_account("2026-10-01", NULL);
    uint16_t statement = world_statement(&(world_statement_spec){.account = account, .from = "2026-10-01",
                                                                 .until = "2026-11-30", .opening = 100000,
                                                                 .closing = 93000, .lines = 2, .file = 5});
    uint32_t salary_line = monthcheck_world_line(account, statement, "2026-11-10", -12000);
    uint32_t card_line = monthcheck_world_line(account, statement, "2026-11-20", 5000);
    uint32_t salary = world_match(BOOKS_MEMBER_LINE, salary_line, -12000, "2026-11-10");
    uint32_t card = world_match(BOOKS_MEMBER_LINE, card_line, 5000, "2026-11-20");
    return account == 1 && statement == 1 && salary == 1 && card == 2 &&
           monthcheck_world_reason(salary, BOOKS_REASON_SALARY, 0, 12000) &&
           monthcheck_world_reason(card, BOOKS_REASON_CARD_INCOME, 0, -5000);
}

static bool clean_cash(void) {
    uint32_t taken = monthcheck_world_cash("2026-11-14", LEDGER_SHARED_OUT, 2500);
    uint32_t match = world_match(BOOKS_MEMBER_CASH, taken, -2500, "2026-11-14");
    return monthcheck_world_cash("2026-11-14", LEDGER_SHARED_IN, 10000) == 2 && taken == 1 && match == 3 &&
           monthcheck_world_reason(match, BOOKS_REASON_UNDOCUMENTED, BOOKS_UNDOCUMENTED_PURCHASE, 2500) &&
           world_count("2026-11-30");
}

static bool clean_fiscal(void) {
    uint8_t device = world_device(BOOKS_REGISTER_BAR, BOOKS_MIRROR_POS, "2026-01-01");
    return device == 1 && world_receipt("2026-11-14", BOOKS_REGISTER_BAR, 10000, 20000) &&
           world_report(&(world_report_spec){.device = device, .kind = BOOKS_REPORT_PAYMENTS,
                                             .source = BOOKS_REPORT_PRINTED, .month = "2026-11-01",
                                             .amounts = clean_payments, .file = 11}) &&
           world_report(&(world_report_spec){.device = device, .kind = BOOKS_REPORT_VAT,
                                             .source = BOOKS_REPORT_PRINTED, .month = "2026-11-01",
                                             .amounts = clean_vat, .file = 12});
}

static bool clean_people(void) {
    int64_t decided = world_utc("2026-12-04", WORLD_NOON);
    return world_shift(&(world_shift_spec){.night = "2026-11-14", .slot = 1, .person = WORLD_PERSON,
                                           .flags = STAFF_ROW_TIMES_FIXED | STAFF_ROW_PAY_FIXED, .pay = 8000}) &&
           world_mark(&(world_mark_spec){.month = "2026-11-01", .item = BOOKS_ITEM_PAPER_INVOICES_SCANNED,
                                         .action = BOOKS_MARK_CONFIRM, .decided_s = decided}) &&
           world_mark(&(world_mark_spec){.month = "2026-11-01", .item = BOOKS_ITEM_UNDOCUMENTED_REVIEWED,
                                         .action = BOOKS_MARK_CONFIRM, .decided_s = decided});
}

bool world_clean_month(void) {
    world_reset();
    return clean_bank() && clean_cash() && clean_fiscal() && clean_people();
}
