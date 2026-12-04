#include "ctest/ctest.h"
#include "systems/money/books/rules/tests/rules_world.h"

static const char ice_iban[] = "BG95EXMP12341012345678";
static const char print_iban[] = "BG10EXMP55551012345678";
static const char crew_iban[] = "BG83EXMP77771012345678";

static const char bank_main_suggestions[] =
    "13 items, 4 certain\n"
    "L1: certain R1 own transfer = line 2 | lines 1,2;\n"
    "L3: maybe R1 own transfer = line 4 | lines 4,3; maybe R1 own transfer = line 5 | lines 3,5;\n"
    "L7: certain R2 cash deposit = cash 1 | lines 7 | cash 1;\n"
    "L8: maybe R2 cash withdrawal = cash 2 | lines 8 | cash 2; maybe R2 cash withdrawal = cash 3 | lines 8 | cash 3;\n"
    "L9: certain R3 fee row = reason fee | lines 9;\n"
    "L10: maybe R3 fee row = reason fee | lines 10;\n"
    "L11: certain R5 payment request by IBAN = request 1 | lines 11;\n"
    "L12: maybe R5 payment request by IBAN = request 2 | lines 12; maybe R5 payment request by IBAN = request 3 | lines 12;\n"
    "L13: maybe R6 invoice by IBAN = invoices 1 open 24580 | lines 13;\n"
    "L14: maybe R6 invoice by IBAN = invoices 2+4 open 10000 | lines 14;\n"
    "L15: maybe R7 invoice number in the reference = invoices 5 open 3300 | lines 15;\n"
    "L16: none\n"
    "L6: maybe R1 in transit = reason own_transfer | lines 6;\n";

static const char wallet_suggestions[] =
    "5 items, 3 certain\n"
    "L2: certain R1 own transfer = line 1 | lines 1,2;\n"
    "L17: certain R4 card settlement = reason card_income night 2026-11-07 | lines 17;\n"
    "L4: maybe R1 own transfer = line 3 | lines 4,3;\n"
    "L5: maybe R1 own transfer = line 3 | lines 3,5;\n"
    "L18: certain R4 card settlement = reason card_income night 2026-11-24 | lines 18;\n";

static const char cash_suggestions[] =
    "5 items, 2 certain\n"
    "C1: none\n"
    "C4: certain R8 cash entry linked to invoices = invoices 6+7 open 3000 | cash 4;\n"
    "C5: certain R9 cash correction = reason count_difference | cash 5;\n"
    "C6: maybe R9 staff advance = reason undocumented shift_pay night 2026-11-22 | cash 6;\n"
    "C7: none\n";

static const char bank_main_after[] =
    "9 items, 0 certain\n"
    "L3: maybe R1 own transfer = line 4 | lines 4,3; maybe R1 own transfer = line 5 | lines 3,5;\n"
    "L8: maybe R2 cash withdrawal = cash 2 | lines 8 | cash 2; maybe R2 cash withdrawal = cash 3 | lines 8 | cash 3;\n"
    "L10: maybe R3 fee row = reason fee | lines 10;\n"
    "L12: maybe R5 payment request by IBAN = request 2 | lines 12; maybe R5 payment request by IBAN = request 3 | lines 12;\n"
    "L13: maybe R6 invoice by IBAN = invoices 1 open 24580 | lines 13;\n"
    "L14: maybe R6 invoice by IBAN = invoices 2+4 open 10000 | lines 14;\n"
    "L15: maybe R7 invoice number in the reference = invoices 5 open 3300 | lines 15;\n"
    "L16: none\n"
    "L6: maybe R1 in transit = reason own_transfer | lines 6;\n";

static bool accounts(void) {
    if (world_account("bank-main", BOOKS_ACCOUNT_BANK, WORLD_EUR) != 1) return false;
    if (world_account("wallet-eur", BOOKS_ACCOUNT_ACQUIRER_WALLET, WORLD_EUR) != 2) return false;
    return world_account("bank-leva", BOOKS_ACCOUNT_BANK, WORLD_BGN) == 3;
}

static bool transfers(void) {
    if (world_line(1, "2026-11-04", 50000, WORLD_KIND_OWN_TRANSFER) != 1) return false;
    if (world_line(2, "2026-11-05", -50000, WORLD_KIND_OWN_TRANSFER) != 2) return false;
    if (world_line(1, "2026-11-10", 7000, WORLD_KIND_OWN_TRANSFER) != 3) return false;
    if (world_line(2, "2026-11-09", -7000, WORLD_KIND_OWN_TRANSFER) != 4) return false;
    if (world_line(2, "2026-11-12", -7000, WORLD_KIND_OWN_TRANSFER) != 5) return false;
    return world_line(1, "2026-11-29", -12000, WORLD_KIND_PAYOUT) == 6;
}

static bool deposits(void) {
    uint8_t transfer = LEDGER_SHARED_KIND_TRANSFER, through = LEDGER_SHARED_CATEGORY_PASS_THROUGH;
    if (world_line(1, "2026-11-12", 30000, WORLD_KIND_CASH_DEPOSIT) != 7) return false;
    if (world_cash("2026-11-11", -30000, transfer, through) != 1) return false;
    if (world_line(1, "2026-11-15", -4000, WORLD_KIND_CASH_WITHDRAWAL) != 8) return false;
    if (world_cash("2026-11-14", 4000, transfer, through) != 2) return false;
    return world_cash("2026-11-16", 4000, transfer, through) == 3;
}

static bool fees(void) {
    if (world_line(1, "2026-11-16", -30, WORLD_KIND_FEE) != 9) return false;
    if (!world_line_texts(9, "Example Bank", "Transfer", NULL)) return false;
    if (world_line(1, "2026-11-17", -250, WORLD_KIND_TRANSFER_OUT) != 10) return false;
    return world_line_texts(10, "Example Bank",
                            "\xD0\x9C\xD0\xB5\xD1\x81\xD0\xB5\xD1\x87\xD0\xBD\xD0\xB0 \xD0\xA2\xD0\x90\xD0\x9A\xD0\xA1\xD0\x90",
                            NULL);
}

static bool requests(void) {
    if (world_line(1, "2026-11-18", -2500, WORLD_KIND_TRANSFER_OUT) != 11) return false;
    if (!world_line_texts(11, "Crew", "Advance", crew_iban)) return false;
    if (world_line(1, "2026-11-19", -1800, WORLD_KIND_TRANSFER_OUT) != 12) return false;
    if (!world_line_texts(12, "Crew", "Taxi", crew_iban)) return false;
    if (world_request(2500, crew_iban, "2026-11-10") != 1 || world_request(1800, crew_iban, "2026-11-11") != 2) {
        return false;
    }
    return world_request(1800, crew_iban, "2026-11-12") == 3 && world_request(2500, crew_iban, "2026-10-01") == 4;
}

static bool invoice_lines(void) {
    if (world_line(1, "2026-11-20", -24580, WORLD_KIND_TRANSFER_OUT) != 13) return false;
    if (!world_line_texts(13, "Example Ice Ltd", "Ice", ice_iban)) return false;
    if (world_line(1, "2026-11-21", -10000, WORLD_KIND_TRANSFER_OUT) != 14) return false;
    if (!world_line_texts(14, "Example Print Ltd", "Posters", print_iban)) return false;
    if (world_line(1, "2026-11-22", -3300, WORLD_KIND_TRANSFER_OUT) != 15) return false;
    if (!world_line_texts(15, "Example Glass Ltd", "Payment of invoice 0000004711", NULL)) return false;
    return world_line(1, "2026-11-23", -999, WORLD_KIND_TRANSFER_OUT) == 16;
}

static bool invoices(void) {
    if (world_invoice(24580, INVOICES_KIND_INVOICE, "1234", ice_iban) != 1) return false;
    if (world_invoice(6000, INVOICES_KIND_INVOICE, "P-1", print_iban) != 2) return false;
    if (world_invoice(2500, INVOICES_KIND_INVOICE, "P-2", print_iban) != 3) return false;
    if (world_invoice(4000, INVOICES_KIND_INVOICE, "P-3", print_iban) != 4) return false;
    return world_invoice(3300, INVOICES_KIND_INVOICE, "INV-4711", NULL) == 5;
}

static bool cards(void) {
    if (world_line(2, "2026-11-08", 120000, WORLD_KIND_CARD_SETTLEMENT) != 17) return false;
    if (!world_card_night(17, "2026-11-07", 12)) return false;
    return world_line(2, "2026-11-25", 8800, WORLD_KIND_CARD_SETTLEMENT) == 18;
}

static bool cash(void) {
    uint8_t expense = LEDGER_SHARED_KIND_EXPENSE, supplies = LEDGER_SHARED_CATEGORY_SUPPLIES;
    if (world_cash("2026-11-20", -3000, expense, supplies) != 4) return false;
    if (world_invoice(1000, INVOICES_KIND_INVOICE, "S1", NULL) != 6) return false;
    if (world_invoice(2000, INVOICES_KIND_INVOICE, "S2", NULL) != 7) return false;
    if (!world_link_cash(6, 4) || !world_link_cash(7, 4)) return false;
    if (world_cash("2026-11-21", -450, LEDGER_SHARED_KIND_CORRECTION, LEDGER_SHARED_CATEGORY_COUNT_RECONCILIATION) !=
        5) {
        return false;
    }
    if (world_cash("2026-11-22", -6000, LEDGER_SHARED_KIND_TRANSFER, LEDGER_SHARED_CATEGORY_STAFF_ADVANCE) != 6) {
        return false;
    }
    return world_cash("2026-11-23", -1200, expense, supplies) == 7;
}

static bool suggest_world(void) {
    world_reset();
    return accounts() && transfers() && deposits() && fees() && requests() && invoice_lines() && invoices() &&
           cards() && cash();
}

static void t_every_rule_gives_its_candidates(ctest_t *test) {
    rules_range bank_main = world_month("2026-11-01", 1, BOOKS_FROM_BANK);
    rules_range wallet = world_month("2026-11-01", 2, BOOKS_FROM_BANK);
    rules_range cash_out = world_month("2026-11-01", 0, BOOKS_FROM_CASH);
    CHECK(test, suggest_world());
    CHECK_EQ_STR(test, world_items(&bank_main), bank_main_suggestions);
    CHECK_EQ_STR(test, world_items(&wallet), wallet_suggestions);
    CHECK_EQ_STR(test, world_items(&cash_out), cash_suggestions);
}

static void t_apply_takes_the_first_certain_applicable_candidate(ctest_t *test) {
    rules_range bank = world_month("2026-11-01", 0, BOOKS_FROM_BANK);
    rules_range cash_out = world_month("2026-11-01", 0, BOOKS_FROM_CASH);
    CHECK(test, suggest_world());
    CHECK_EQ_STR(test, world_apply(&bank), "L1 R1 L2 R1 L17 R4 L7 R2 L9 R3 L11 R5 L18 R4 ");
    CHECK_EQ_STR(test, world_apply(&cash_out), "C4 R8 C5 R9 ");
}

static void t_the_plans_of_the_certain_suggestions_balance(ctest_t *test) {
    CHECK(test, suggest_world());
    CHECK_EQ_STR(test, world_plan(1, BOOKS_FROM_BANK), "line 1 50000, line 2 -50000");
    CHECK_EQ_STR(test, world_plan(2, BOOKS_FROM_BANK), "line 1 50000, line 2 -50000");
    CHECK_EQ_STR(test, world_plan(17, BOOKS_FROM_BANK), "line 17 120000, reason -120000");
    CHECK_EQ_STR(test, world_plan(7, BOOKS_FROM_BANK), "line 7 30000, cash 1 -30000");
    CHECK_EQ_STR(test, world_plan(9, BOOKS_FROM_BANK), "line 9 -30, reason 30");
    CHECK_EQ_STR(test, world_plan(11, BOOKS_FROM_BANK), "line 11 -2500, request 1 2500");
    CHECK_EQ_STR(test, world_plan(18, BOOKS_FROM_BANK), "line 18 8800, reason -8800");
    CHECK_EQ_STR(test, world_plan(4, BOOKS_FROM_CASH), "cash 4 -3000, invoice 6 1000, invoice 7 2000");
    CHECK_EQ_STR(test, world_plan(5, BOOKS_FROM_CASH), "cash 5 -450, reason 450");
    CHECK_EQ_STR(test, world_plan(16, BOOKS_FROM_BANK), "no candidate");
}

static void t_applied_suggestions_leave_the_open_items(ctest_t *test) {
    static const uint32_t bank_items[] = {1, 17, 7, 9, 11, 18};
    rules_range bank_main = world_month("2026-11-01", 1, BOOKS_FROM_BANK);
    rules_range bank = world_month("2026-11-01", 0, BOOKS_FROM_BANK);
    rules_range cash_out = world_month("2026-11-01", 0, BOOKS_FROM_CASH);
    CHECK(test, suggest_world());
    for (uint32_t position = 0; position < sizeof bank_items / sizeof bank_items[0]; position++) {
        CHECK_EQ_U64(test, world_commit(bank_items[position], BOOKS_FROM_BANK), position + 1u);
    }
    CHECK_EQ_U64(test, world_commit(4, BOOKS_FROM_CASH), 7);
    CHECK_EQ_U64(test, world_commit(5, BOOKS_FROM_CASH), 8);
    CHECK_EQ_STR(test, world_items(&bank_main), bank_main_after);
    CHECK_EQ_STR(test, world_apply(&bank), "");
    CHECK_EQ_STR(test, world_apply(&cash_out), "");
}

CTEST_SUITE("rules_suggest", {"every_rule_gives_its_candidates", t_every_rule_gives_its_candidates},
            {"apply_takes_the_first_certain_applicable_candidate", t_apply_takes_the_first_certain_applicable_candidate},
            {"the_plans_of_the_certain_suggestions_balance", t_the_plans_of_the_certain_suggestions_balance},
            {"applied_suggestions_leave_the_open_items", t_applied_suggestions_leave_the_open_items})
