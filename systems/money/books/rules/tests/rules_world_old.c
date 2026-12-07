#include "systems/money/books/rules/tests/rules_world.h"

static const char ice_iban[] = "BG95EXMP12341012345678";
static const char print_iban[] = "BG10EXMP55551012345678";
static const char crew_iban[] = "BG83EXMP77771012345678";

static bool accounts(void) {
    if (rules_world_account("bank-main", BOOKS_ACCOUNT_BANK, WORLD_EUR) != 1) return false;
    if (rules_world_account("wallet-eur", BOOKS_ACCOUNT_ACQUIRER_WALLET, WORLD_EUR) != 2) return false;
    return rules_world_account("bank-leva", BOOKS_ACCOUNT_BANK, WORLD_BGN) == 3;
}

static bool transfers(void) {
    if (rules_world_line(1, "2026-11-04", 50000, WORLD_KIND_OWN_TRANSFER) != 1) return false;
    if (rules_world_line(2, "2026-11-05", -50000, WORLD_KIND_OWN_TRANSFER) != 2) return false;
    if (rules_world_line(1, "2026-11-10", 7000, WORLD_KIND_OWN_TRANSFER) != 3) return false;
    if (rules_world_line(2, "2026-11-09", -7000, WORLD_KIND_OWN_TRANSFER) != 4) return false;
    if (rules_world_line(2, "2026-11-12", -7000, WORLD_KIND_OWN_TRANSFER) != 5) return false;
    return rules_world_line(1, "2026-11-29", -12000, WORLD_KIND_PAYOUT) == 6;
}

static bool deposits(void) {
    uint8_t transfer = LEDGER_SHARED_KIND_TRANSFER, through = LEDGER_SHARED_CATEGORY_PASS_THROUGH;
    if (rules_world_line(1, "2026-11-12", 30000, WORLD_KIND_CASH_DEPOSIT) != 7) return false;
    if (rules_world_cash("2026-11-11", -30000, transfer, through) != 1) return false;
    if (rules_world_line(1, "2026-11-15", -4000, WORLD_KIND_CASH_WITHDRAWAL) != 8) return false;
    if (rules_world_cash("2026-11-14", 4000, transfer, through) != 2) return false;
    return rules_world_cash("2026-11-16", 4000, transfer, through) == 3;
}

static bool fees(void) {
    if (rules_world_line(1, "2026-11-16", -30, WORLD_KIND_FEE) != 9) return false;
    if (!world_line_texts(9, "Example Bank", "Transfer", NULL)) return false;
    if (rules_world_line(1, "2026-11-17", -250, WORLD_KIND_TRANSFER_OUT) != 10) return false;
    return world_line_texts(10, "Example Bank",
                            "\xD0\x9C\xD0\xB5\xD1\x81\xD0\xB5\xD1\x87\xD0\xBD\xD0\xB0 \xD0\xA2\xD0\x90\xD0\x9A\xD0\xA1\xD0\x90",
                            NULL);
}

static bool requests(void) {
    if (rules_world_line(1, "2026-11-18", -2500, WORLD_KIND_TRANSFER_OUT) != 11) return false;
    if (!world_line_texts(11, "Crew", "Advance", crew_iban)) return false;
    if (rules_world_line(1, "2026-11-19", -1800, WORLD_KIND_TRANSFER_OUT) != 12) return false;
    if (!world_line_texts(12, "Crew", "Taxi", crew_iban)) return false;
    if (world_request(2500, crew_iban, "2026-11-10") != 1 || world_request(1800, crew_iban, "2026-11-11") != 2) {
        return false;
    }
    return world_request(1800, crew_iban, "2026-11-12") == 3 && world_request(2500, crew_iban, "2026-10-01") == 4;
}

static bool invoice_lines(void) {
    if (rules_world_line(1, "2026-11-20", -24580, WORLD_KIND_TRANSFER_OUT) != 13) return false;
    if (!world_line_texts(13, "Example Ice Ltd", "Ice", ice_iban)) return false;
    if (rules_world_line(1, "2026-11-21", -10000, WORLD_KIND_TRANSFER_OUT) != 14) return false;
    if (!world_line_texts(14, "Example Print Ltd", "Posters", print_iban)) return false;
    if (rules_world_line(1, "2026-11-22", -3300, WORLD_KIND_TRANSFER_OUT) != 15) return false;
    if (!world_line_texts(15, "Example Glass Ltd", "Payment of invoice 0000004711", NULL)) return false;
    return rules_world_line(1, "2026-11-23", -999, WORLD_KIND_TRANSFER_OUT) == 16;
}

static bool invoices(void) {
    if (rules_world_invoice(24580, INVOICES_KIND_INVOICE, "1234", ice_iban) != 1) return false;
    if (rules_world_invoice(6000, INVOICES_KIND_INVOICE, "P-1", print_iban) != 2) return false;
    if (rules_world_invoice(2500, INVOICES_KIND_INVOICE, "P-2", print_iban) != 3) return false;
    if (rules_world_invoice(4000, INVOICES_KIND_INVOICE, "P-3", print_iban) != 4) return false;
    return rules_world_invoice(3300, INVOICES_KIND_INVOICE, "INV-4711", NULL) == 5;
}

static bool cards(void) {
    if (rules_world_line(2, "2026-11-08", 120000, WORLD_KIND_CARD_SETTLEMENT) != 17) return false;
    if (!world_card_night(17, "2026-11-07", 12)) return false;
    return rules_world_line(2, "2026-11-25", 8800, WORLD_KIND_CARD_SETTLEMENT) == 18;
}

static bool cash(void) {
    uint8_t expense = LEDGER_SHARED_KIND_EXPENSE, supplies = LEDGER_SHARED_CATEGORY_SUPPLIES;
    if (rules_world_cash("2026-11-20", -3000, expense, supplies) != 4) return false;
    if (rules_world_invoice(1000, INVOICES_KIND_INVOICE, "S1", NULL) != 6) return false;
    if (rules_world_invoice(2000, INVOICES_KIND_INVOICE, "S2", NULL) != 7) return false;
    if (!world_link_cash(6, 4) || !world_link_cash(7, 4)) return false;
    if (rules_world_cash("2026-11-21", -450, LEDGER_SHARED_KIND_CORRECTION, LEDGER_SHARED_CATEGORY_COUNT_RECONCILIATION) !=
        5) {
        return false;
    }
    if (rules_world_cash("2026-11-22", -6000, LEDGER_SHARED_KIND_TRANSFER, LEDGER_SHARED_CATEGORY_STAFF_ADVANCE) != 6) {
        return false;
    }
    return rules_world_cash("2026-11-23", -1200, expense, supplies) == 7;
}

bool world_old_month(void) {
    rules_world_reset();
    return accounts() && transfers() && deposits() && fees() && requests() && invoice_lines() && invoices() &&
           cards() && cash();
}

