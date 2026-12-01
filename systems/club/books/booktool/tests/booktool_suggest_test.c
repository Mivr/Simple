#include "ctest/ctest.h"
#include "systems/club/books/booktool/tests/btfx.h"

static const char ice_iban[] = "BG95EXMP12341012345678";
static const char print_iban[] = "BG10EXMP55551012345678";
static const char crew_iban[] = "BG83EXMP77771012345678";

static const char bank_main_suggestions[] =
    "Suggestions 2026-11 of bank-main: 13 items, 4 certain.\n"
    "Line 1 | 2026-11-04 | bank-main | 500.00 EUR | own_transfer | unmatched\n"
    "  -> certain: line 2 of wallet-eur (R1 own transfer) | match {\"line_ids\":[1,2]}\n"
    "Line 3 | 2026-11-10 | bank-main | 70.00 EUR | own_transfer | unmatched\n"
    "  -> maybe: line 4 of wallet-eur (R1 own transfer) | match {\"line_ids\":[4,3]}\n"
    "  -> maybe: line 5 of wallet-eur (R1 own transfer) | match {\"line_ids\":[3,5]}\n"
    "Line 7 | 2026-11-12 | bank-main | 300.00 EUR | cash_deposit | unmatched\n"
    "  -> certain: cash entry 1 (R2 cash deposit) | match {\"line_ids\":[7],\"cash_ids\":[1]}\n"
    "Line 8 | 2026-11-15 | bank-main | -40.00 EUR | cash_withdrawal | unmatched\n"
    "  -> maybe: cash entry 2 (R2 cash withdrawal) | match {\"line_ids\":[8],\"cash_ids\":[2]}\n"
    "  -> maybe: cash entry 3 (R2 cash withdrawal) | match {\"line_ids\":[8],\"cash_ids\":[3]}\n"
    "Line 9 | 2026-11-16 | bank-main | -0.30 EUR | fee | Example Bank | Transfer | unmatched\n"
    "  -> certain: reason fee (R3 fee row) | match {\"line_ids\":[9],\"reason\":\"fee\"}\n"
    "Line 10 | 2026-11-17 | bank-main | -2.50 EUR | transfer_out | Example Bank | "
    "\320\234\320\265\321\201\320\265\321\207\320\275\320\260 \320\242\320\220\320\232\320\241\320\220 | "
    "unmatched\n"
    "  -> maybe: reason fee (R3 fee row) | match {\"line_ids\":[10],\"reason\":\"fee\"}\n"
    "Line 11 | 2026-11-18 | bank-main | -25.00 EUR | transfer_out | Crew | Advance | "
    "BG83EXMP77771012345678 | unmatched\n"
    "  -> certain: request 1 (R5 payment request by IBAN) | match "
    "{\"line_ids\":[11],\"request_ids\":[1]}\n"
    "Line 12 | 2026-11-19 | bank-main | -18.00 EUR | transfer_out | Crew | Taxi | BG83EXMP77771012345678 "
    "| unmatched\n"
    "  -> maybe: request 2 (R5 payment request by IBAN) | match {\"line_ids\":[12],\"request_ids\":[2]}\n"
    "  -> maybe: request 3 (R5 payment request by IBAN) | match {\"line_ids\":[12],\"request_ids\":[3]}\n"
    "Line 13 | 2026-11-20 | bank-main | -245.80 EUR | transfer_out | Example Ice Ltd | Ice | "
    "BG95EXMP12341012345678 | unmatched\n"
    "  -> maybe: invoice 1, 245.80 EUR open (R6 invoice by IBAN) | match "
    "{\"line_ids\":[13],\"invoice_ids\":[1]}\n"
    "Line 14 | 2026-11-21 | bank-main | -100.00 EUR | transfer_out | Example Print Ltd | Posters | "
    "BG10EXMP55551012345678 | unmatched\n"
    "  -> maybe: invoices 2 + 4, 100.00 EUR open (R6 invoice by IBAN) | match "
    "{\"line_ids\":[14],\"invoice_ids\":[2,4]}\n"
    "Line 15 | 2026-11-22 | bank-main | -33.00 EUR | transfer_out | Example Glass Ltd | Payment of "
    "invoice 0000004711 | unmatched\n"
    "  -> maybe: invoice 5, 33.00 EUR open (R7 invoice number in the reference) | match "
    "{\"line_ids\":[15],\"invoice_ids\":[5]}\n"
    "Line 16 | 2026-11-23 | bank-main | -9.99 EUR | transfer_out | unmatched\n"
    "  -> no suggestion\n"
    "Line 6 | 2026-11-29 | bank-main | -120.00 EUR | payout | unmatched\n"
    "  -> maybe: reason own_transfer (R1 in transit) | match "
    "{\"line_ids\":[6],\"reason\":\"own_transfer\"}\n";

static const char wallet_suggestions[] =
    "Suggestions 2026-11 of wallet-eur: 5 items, 3 certain.\n"
    "Line 2 | 2026-11-05 | wallet-eur | -500.00 EUR | own_transfer | unmatched\n"
    "  -> certain: line 1 of bank-main (R1 own transfer) | match {\"line_ids\":[1,2]}\n"
    "Line 17 | 2026-11-08 | wallet-eur | 1200.00 EUR | card_settlement | unmatched | sum of 12 rows | "
    "night 2026-11-07\n"
    "  -> certain: reason card_income night 2026-11-07 (R4 card settlement) | match "
    "{\"line_ids\":[17],\"reason\":\"card_income\",\"night\":\"2026-11-07\"}\n"
    "Line 4 | 2026-11-09 | wallet-eur | -70.00 EUR | own_transfer | unmatched\n"
    "  -> maybe: line 3 of bank-main (R1 own transfer) | match {\"line_ids\":[4,3]}\n"
    "Line 5 | 2026-11-12 | wallet-eur | -70.00 EUR | own_transfer | unmatched\n"
    "  -> maybe: line 3 of bank-main (R1 own transfer) | match {\"line_ids\":[3,5]}\n"
    "Line 18 | 2026-11-25 | wallet-eur | 88.00 EUR | card_settlement | unmatched\n"
    "  -> certain: reason card_income night 2026-11-24 (R4 card settlement) | match "
    "{\"line_ids\":[18],\"reason\":\"card_income\",\"night\":\"2026-11-24\"}\n";

static const char cash_suggestions[] =
    "Suggestions 2026-11: 5 items, 2 certain.\n"
    "Cash 1 | night 2026-11-11 | out 300.00 EUR | pass_through | Bank | unmatched\n"
    "  -> no suggestion\n"
    "Cash 4 | night 2026-11-20 | out 30.00 EUR | supplies | Shop | unmatched\n"
    "  -> certain: invoices 6 + 7, 30.00 EUR open (R8 cash entry linked to invoices) | match "
    "{\"cash_ids\":[4],\"invoice_ids\":[6,7]}\n"
    "Cash 5 | night 2026-11-21 | out 4.50 EUR | count_reconciliation | (none) | unmatched\n"
    "  -> certain: reason count_difference (R9 cash correction) | match "
    "{\"cash_ids\":[5],\"reason\":\"count_difference\"}\n"
    "Cash 6 | night 2026-11-22 | out 60.00 EUR | staff_advance | Boris | unmatched\n"
    "  -> maybe: reason undocumented shift_pay night 2026-11-22 (R9 staff advance) | match "
    "{\"cash_ids\":[6],\"reason\":\"undocumented\",\"class\":\"shift_pay\",\"night\":\"2026-11-22\"}\n"
    "Cash 7 | night 2026-11-23 | out 12.00 EUR | supplies | Kiosk | unmatched\n"
    "  -> no suggestion\n";

static const char applied[] =
    "Applied certain suggestions for 2026-11: 8 matches made, 0 not made.\n"
    "Match 1: line 1 500.00 EUR, line 2 -500.00 EUR (R1 own transfer)\n"
    "Match 2: line 17 1200.00 EUR, reason card_income night 2026-11-07 (R4 card settlement)\n"
    "Match 3: line 7 300.00 EUR, cash 1 -300.00 EUR (R2 cash deposit)\n"
    "Match 4: line 9 -0.30 EUR, reason fee (R3 fee row)\n"
    "Match 5: line 11 -25.00 EUR, request 1 (R5 payment request by IBAN)\n"
    "Match 6: line 18 88.00 EUR, reason card_income night 2026-11-24 (R4 card settlement)\n"
    "Match 7: cash 4 -30.00 EUR, invoice 6, invoice 7 (R8 cash entry linked to invoices)\n"
    "Match 8: cash 5 -4.50 EUR, reason count_difference (R9 cash correction)\n"
    "Request 1 is now marked paid.\n"
    "Still unmatched in 2026-11: 11 bank lines, 779.29 EUR; 2 cash entries, 72.00 EUR.\n";

static const char applied_again[] =
    "No certain suggestions for 2026-11.\n"
    "Still unmatched in 2026-11: 11 bank lines, 779.29 EUR; 2 cash entries, 72.00 EUR.\n";

static const char bank_main_after[] =
    "Suggestions 2026-11 of bank-main: 9 items, 0 certain.\n"
    "Line 3 | 2026-11-10 | bank-main | 70.00 EUR | own_transfer | unmatched\n"
    "  -> maybe: line 4 of wallet-eur (R1 own transfer) | match {\"line_ids\":[4,3]}\n"
    "  -> maybe: line 5 of wallet-eur (R1 own transfer) | match {\"line_ids\":[3,5]}\n"
    "Line 8 | 2026-11-15 | bank-main | -40.00 EUR | cash_withdrawal | unmatched\n"
    "  -> maybe: cash entry 2 (R2 cash withdrawal) | match {\"line_ids\":[8],\"cash_ids\":[2]}\n"
    "  -> maybe: cash entry 3 (R2 cash withdrawal) | match {\"line_ids\":[8],\"cash_ids\":[3]}\n"
    "Line 10 | 2026-11-17 | bank-main | -2.50 EUR | transfer_out | Example Bank | "
    "\320\234\320\265\321\201\320\265\321\207\320\275\320\260 \320\242\320\220\320\232\320\241\320\220 | "
    "unmatched\n"
    "  -> maybe: reason fee (R3 fee row) | match {\"line_ids\":[10],\"reason\":\"fee\"}\n"
    "Line 12 | 2026-11-19 | bank-main | -18.00 EUR | transfer_out | Crew | Taxi | BG83EXMP77771012345678 "
    "| unmatched\n"
    "  -> maybe: request 2 (R5 payment request by IBAN) | match {\"line_ids\":[12],\"request_ids\":[2]}\n"
    "  -> maybe: request 3 (R5 payment request by IBAN) | match {\"line_ids\":[12],\"request_ids\":[3]}\n"
    "Line 13 | 2026-11-20 | bank-main | -245.80 EUR | transfer_out | Example Ice Ltd | Ice | "
    "BG95EXMP12341012345678 | unmatched\n"
    "  -> maybe: invoice 1, 245.80 EUR open (R6 invoice by IBAN) | match "
    "{\"line_ids\":[13],\"invoice_ids\":[1]}\n"
    "Line 14 | 2026-11-21 | bank-main | -100.00 EUR | transfer_out | Example Print Ltd | Posters | "
    "BG10EXMP55551012345678 | unmatched\n"
    "  -> maybe: invoices 2 + 4, 100.00 EUR open (R6 invoice by IBAN) | match "
    "{\"line_ids\":[14],\"invoice_ids\":[2,4]}\n"
    "Line 15 | 2026-11-22 | bank-main | -33.00 EUR | transfer_out | Example Glass Ltd | Payment of "
    "invoice 0000004711 | unmatched\n"
    "  -> maybe: invoice 5, 33.00 EUR open (R7 invoice number in the reference) | match "
    "{\"line_ids\":[15],\"invoice_ids\":[5]}\n"
    "Line 16 | 2026-11-23 | bank-main | -9.99 EUR | transfer_out | unmatched\n"
    "  -> no suggestion\n"
    "Line 6 | 2026-11-29 | bank-main | -120.00 EUR | payout | unmatched\n"
    "  -> maybe: reason own_transfer (R1 in transit) | match "
    "{\"line_ids\":[6],\"reason\":\"own_transfer\"}\n";

static const char not_made[] =
    "Applied certain suggestions for 2026-11 of wallet-eur: 0 matches made, 3 not made.\n"
    "Not made: line 1 500.00 EUR, line 2 -500.00 EUR: 2026-11 is closed; reopen it first.\n"
    "Not made: line 17 1200.00 EUR, reason card_income night 2026-11-07: 2026-11 is closed; reopen it "
    "first.\n"
    "Not made: line 18 88.00 EUR, reason card_income night 2026-11-24: 2026-11 is closed; reopen it "
    "first.\n"
    "Still unmatched in 2026-11: 18 bank lines, 3392.59 EUR; 5 cash entries, 406.50 EUR.\n";

static uint32_t plain(uint16_t statement, const char *booked, int64_t cents, uint8_t kind, uint32_t seed) {
    return btfx_bank_line(statement, booked, cents, kind, seed, NULL, NULL, NULL);
}

static bool transfers(void) {
    if (plain(1, "2026-11-04", 50000, BANKBOOK_KIND_OWN_TRANSFER, 1) != 1) return false;
    if (plain(2, "2026-11-05", -50000, BANKBOOK_KIND_OWN_TRANSFER, 2) != 2) return false;
    if (plain(1, "2026-11-10", 7000, BANKBOOK_KIND_OWN_TRANSFER, 3) != 3) return false;
    if (plain(2, "2026-11-09", -7000, BANKBOOK_KIND_OWN_TRANSFER, 4) != 4) return false;
    if (plain(2, "2026-11-12", -7000, BANKBOOK_KIND_OWN_TRANSFER, 5) != 5) return false;
    return plain(1, "2026-11-29", -12000, BANKBOOK_KIND_PAYOUT, 6) == 6;
}

static bool deposits_and_fees(void) {
    if (plain(1, "2026-11-12", 30000, BANKBOOK_KIND_CASH_DEPOSIT, 7) != 7) return false;
    if (btfx_cash("2026-11-11", 30000, LEDGER_OUT, LEDGER_KIND_TRANSFER, LEDGER_CATEGORY_PASS_THROUGH, "Bank") != 1) {
        return false;
    }
    if (plain(1, "2026-11-15", -4000, BANKBOOK_KIND_CASH_WITHDRAWAL, 8) != 8) return false;
    if (btfx_cash("2026-11-14", 4000, LEDGER_IN, LEDGER_KIND_TRANSFER, LEDGER_CATEGORY_PASS_THROUGH, "Bank") != 2) {
        return false;
    }
    if (btfx_cash("2026-11-16", 4000, LEDGER_IN, LEDGER_KIND_TRANSFER, LEDGER_CATEGORY_PASS_THROUGH, "Bank") != 3) {
        return false;
    }
    if (btfx_bank_line(1, "2026-11-16", -30, BANKBOOK_KIND_FEE, 9, "Example Bank", "Transfer", NULL) != 9) return false;
    return btfx_bank_line(1, "2026-11-17", -250, BANKBOOK_KIND_TRANSFER_OUT, 10, "Example Bank",
                          "\xD0\x9C\xD0\xB5\xD1\x81\xD0\xB5\xD1\x87\xD0\xBD\xD0\xB0 "
                          "\xD0\xA2\xD0\x90\xD0\x9A\xD0\xA1\xD0\x90",
                          NULL) == 10;
}

static bool requests(void) {
    if (btfx_bank_line(1, "2026-11-18", -2500, BANKBOOK_KIND_TRANSFER_OUT, 11, "Crew", "Advance", crew_iban) != 11) {
        return false;
    }
    if (btfx_bank_line(1, "2026-11-19", -1800, BANKBOOK_KIND_TRANSFER_OUT, 12, "Crew", "Taxi", crew_iban) != 12) {
        return false;
    }
    if (btfx_request(2500, crew_iban, "2026-11-10") != 1 || btfx_request(1800, crew_iban, "2026-11-11") != 2) {
        return false;
    }
    return btfx_request(1800, crew_iban, "2026-11-12") == 3 && btfx_request(2500, crew_iban, "2026-10-01") == 4;
}

static bool invoices(void) {
    if (btfx_bank_line(1, "2026-11-20", -24580, BANKBOOK_KIND_TRANSFER_OUT, 13, "Example Ice Ltd", "Ice", ice_iban) !=
        13) {
        return false;
    }
    if (btfx_bank_line(1, "2026-11-21", -10000, BANKBOOK_KIND_TRANSFER_OUT, 14, "Example Print Ltd", "Posters",
                       print_iban) != 14) {
        return false;
    }
    if (btfx_bank_line(1, "2026-11-22", -3300, BANKBOOK_KIND_TRANSFER_OUT, 15, "Example Glass Ltd",
                       "Payment of invoice 0000004711", NULL) != 15) {
        return false;
    }
    if (plain(1, "2026-11-23", -999, BANKBOOK_KIND_TRANSFER_OUT, 16) != 16) return false;
    if (btfx_invoice(24580, BTFX_EUR, INVOICES_KIND_INVOICE, "Example Ice Ltd", "1234", ice_iban) != 1) return false;
    if (btfx_invoice(6000, BTFX_EUR, INVOICES_KIND_INVOICE, "Example Print Ltd", "P-1", print_iban) != 2) return false;
    if (btfx_invoice(2500, BTFX_EUR, INVOICES_KIND_INVOICE, "Example Print Ltd", "P-2", print_iban) != 3) return false;
    if (btfx_invoice(4000, BTFX_EUR, INVOICES_KIND_INVOICE, "Example Print Ltd", "P-3", print_iban) != 4) return false;
    return btfx_invoice(3300, BTFX_EUR, INVOICES_KIND_INVOICE, "Example Glass Ltd", "INV-4711", NULL) == 5;
}

static bool cards(void) {
    if (btfx_card_night(2, "2026-11-08", 120000, "2026-11-07", 17) != 17) return false;
    return plain(2, "2026-11-25", 8800, BANKBOOK_KIND_CARD_SETTLEMENT, 18) == 18;
}

static bool cash(void) {
    if (btfx_cash("2026-11-20", 3000, LEDGER_OUT, LEDGER_KIND_EXPENSE, LEDGER_CATEGORY_SUPPLIES, "Shop") != 4) {
        return false;
    }
    if (btfx_invoice(1000, BTFX_EUR, INVOICES_KIND_INVOICE, "Shop Ltd", "S1", NULL) != 6) return false;
    if (btfx_invoice(2000, BTFX_EUR, INVOICES_KIND_INVOICE, "Shop Ltd", "S2", NULL) != 7) return false;
    if (!btfx_link(6, INVOICES_PAID_BY_LEDGER, 4) || !btfx_link(7, INVOICES_PAID_BY_LEDGER, 4)) return false;
    if (btfx_cash("2026-11-21", 450, LEDGER_OUT, LEDGER_KIND_CORRECTION, LEDGER_CATEGORY_COUNT_RECONCILIATION, NULL) !=
        5) {
        return false;
    }
    if (btfx_cash("2026-11-22", 6000, LEDGER_OUT, LEDGER_KIND_TRANSFER, LEDGER_CATEGORY_STAFF_ADVANCE, "Boris") != 6) {
        return false;
    }
    return btfx_cash("2026-11-23", 1200, LEDGER_OUT, LEDGER_KIND_EXPENSE, LEDGER_CATEGORY_SUPPLIES, "Kiosk") == 7;
}

static bool suggest_world(void) {
    return btfx_match_world() && transfers() && deposits_and_fees() && requests() && invoices() && cards() && cash();
}

static void t_every_rule_gives_its_candidates(ctest_t *test) {
    CHECK(test, suggest_world());
    CHECK_EQ_STR(test, btfx_ok("suggest_matches", "{\"month\":\"2026-11\",\"account\":\"bank-main\"}"),
                 bank_main_suggestions);
    CHECK_EQ_STR(test, btfx_ok("suggest_matches", "{\"month\":\"2026-11\",\"account\":\"wallet-eur\"}"),
                 wallet_suggestions);
    CHECK_EQ_STR(test, btfx_ok("suggest_matches", "{\"month\":\"2026-11\",\"source\":\"cash\"}"), cash_suggestions);
    CHECK_EQ_U64(test, btfx_submits(), 0);
}

static void t_apply_makes_the_certain_matches_once(ctest_t *test) {
    CHECK(test, suggest_world());
    CHECK_EQ_STR(test, btfx_ok("apply_certain_matches", "{\"month\":\"2026-11\"}"), applied);
    CHECK_EQ_STR(test, btfx_ok("apply_certain_matches", "{\"month\":\"2026-11\"}"), applied_again);
    CHECK_EQ_STR(test, btfx_ok("suggest_matches", "{\"month\":\"2026-11\",\"account\":\"bank-main\"}"),
                 bank_main_after);
}

static void t_apply_reports_refused_matches_and_closed_months(ctest_t *test) {
    CHECK(test, suggest_world());
    btfx_forge_rejection(RECON_ADD_MEMBER, RECON_REJECT_CLOSED);
    CHECK_EQ_STR(test, btfx_ok("apply_certain_matches", "{\"month\":\"2026-11\",\"account\":\"wallet-eur\"}"),
                 not_made);
    btfx_forge_rejection(0, 0);
    CHECK(test, btfx_close_month("2026-10-01"));
    CHECK_EQ_STR(test, btfx_error("apply_certain_matches", "{\"month\":\"2026-10\"}"),
                 "Refused: 2026-10 is closed; reopen it first. Nothing changed.\n");
}

static void t_apply_makes_at_most_two_hundred_matches(ctest_t *test) {
    const char *answer;
    CHECK(test, btfx_match_world());
    CHECK_EQ_U64(test, btfx_lines_on(1, btfx_day("2026-11-01"), 30, 205, -40, 500), 205);
    answer = btfx_ok("apply_certain_matches", "{\"month\":\"2026-11\"}");
    CHECK_EQ_U64(test, btfx_rows(answer), 203);
    CHECK_EQ_STR(test, btfx_row(answer, 0), "Applied certain suggestions for 2026-11: 200 matches made, 0 not made.");
    CHECK_EQ_STR(test, btfx_row(answer, 2), "Match 2: line 31 -0.40 EUR, reason fee (R3 fee row)");
    CHECK_EQ_STR(test, btfx_row(answer, 201),
                 "Still unmatched in 2026-11: 5 bank lines, 2.00 EUR; 0 cash entries, 0.00 EUR.");
    CHECK_EQ_STR(test, btfx_row(answer, 202), "5 more certain suggestions; call again for the rest.");
    CHECK_EQ_STR(test, btfx_row(btfx_ok("apply_certain_matches", "{\"month\":\"2026-11\"}"), 0),
                 "Applied certain suggestions for 2026-11: 5 matches made, 0 not made.");
}

CTEST_SUITE("booktool_suggest", {"every_rule_gives_its_candidates", t_every_rule_gives_its_candidates},
            {"apply_makes_the_certain_matches_once", t_apply_makes_the_certain_matches_once},
            {"apply_reports_refused_matches_and_closed_months", t_apply_reports_refused_matches_and_closed_months},
            {"apply_makes_at_most_two_hundred_matches", t_apply_makes_at_most_two_hundred_matches})
