#include "ctest/ctest.h"
#include "systems/club/books/booktool/tests/btfx.h"

enum {
    FILLER_CENTS = 200,
    FILLER_SEED = 100000,
    FILLER_MATCHES = 239,
    FILES_BEFORE = 30,
    CASH_ENTRIES = 30,
    CASH_CENTS = 7500,
    LAST_CASH_CENTS = 6000,
    MATCHED_OUT = 43
};

static const char ice_iban[] = "BG95EXMP12341012345678";

static const char lines_example[] =
    "Bank lines 2026-11 of bank-main: 48 lines, in 6210.00 EUR, out -5880.42 EUR; unmatched 2, 305.80 EUR.\n"
    "Line 907 | 2026-11-12 | bank-main | -60.00 EUR | transfer_out | Example Print Ltd | Order 77 | unmatched\n"
    "Line 812 | 2026-11-30 | bank-main | -245.80 EUR | transfer_out | Example Ice Ltd | Invoice 0000001234 | "
    "BG95EXMP12341012345678 | unmatched\n";

static const char match_example[] =
    "Matched 2 items as match 240: money -245.80 EUR, explained by invoice 31.\n"
    "Line 812 | 2026-11-30 | bank-main | -245.80 EUR | transfer_out | Example Ice Ltd | Invoice 0000001234 | "
    "BG95EXMP12341012345678 | matched (match 240)\n"
    "Invoice 31 | Example Ice Ltd | 0000001234 | 245.80 EUR | now 0.00 EUR open\n"
    "Invoice 31 is now marked paid by bank (it had no payment link).\n";

static const char unmatch_example[] =
    "Dissolved match 240.\n"
    "Line 812 | 2026-11-30 | bank-main | -245.80 EUR | transfer_out | Example Ice Ltd | Invoice 0000001234 | "
    "BG95EXMP12341012345678 | unmatched\n"
    "Invoice 31 | Example Ice Ltd | 0000001234 | 245.80 EUR | now 245.80 EUR open\n"
    "Removed the payment link of invoice 31 (paid by bank, match 240).\n";

static const char void_example[] =
    "Voided line 907 (duplicate).\n"
    "Line 907 | 2026-11-12 | bank-main | -60.00 EUR | transfer_out | Example Print Ltd | Order 77 | voided "
    "(duplicate)\n";

static const char suggest_example[] =
    "Suggestions 2026-11 of bank-main: 3 items, 2 certain.\n"
    "Line 802 | 2026-11-02 | bank-main | -0.30 EUR | fee | Example Bank | Transfer fee | unmatched\n"
    "  -> certain: reason fee (R3 fee row) | match {\"line_ids\":[802],\"reason\":\"fee\"}\n"
    "Line 805 | 2026-11-04 | bank-main | 500.00 EUR | own_transfer | Example Venue Ltd | Payout | unmatched\n"
    "  -> certain: line 1290 of wallet-eur (R1 own transfer) | match {\"line_ids\":[805,1290]}\n"
    "Line 812 | 2026-11-30 | bank-main | -245.80 EUR | transfer_out | Example Ice Ltd | Invoice 0000001234 | "
    "BG95EXMP12341012345678 | unmatched\n"
    "  -> maybe: invoice 31, 245.80 EUR open (R6 invoice by IBAN) | match {\"line_ids\":[812],\"invoice_ids\":[31]}\n";

static const char apply_example[] =
    "Applied certain suggestions for 2026-11 of bank-main: 2 matches made, 0 not made.\n"
    "Match 241: line 802 -0.30 EUR, reason fee (R3 fee row)\n"
    "Match 242: line 805 500.00 EUR, line 1290 -500.00 EUR (R1 own transfer)\n"
    "Still unmatched in 2026-11: 1 bank line, 245.80 EUR; 31 cash entries, 2310.00 EUR.\n";

static const char apply_again[] =
    "No certain suggestions for 2026-11 of bank-main.\n"
    "Still unmatched in 2026-11: 1 bank line, 245.80 EUR; 31 cash entries, 2310.00 EUR.\n";

static uint32_t g_seed = FILLER_SEED;

static bool fill_to(uint16_t statement, uint32_t last_line) {
    uint32_t count = last_line - btfx_book()->n_lines;
    uint32_t made = btfx_lines_on(statement, btfx_day("2026-10-01"), 31, count, FILLER_CENTS, g_seed);
    g_seed += count;
    return made == count && btfx_book()->n_lines == last_line;
}

static bool open_books(void) {
    if (!btfx_open(btfx_local("2026-12-01", 10, 0))) return false;
    if (btfx_account("bank-main", BANKBOOK_ACCOUNT_BANK, BTFX_EUR, "BG80EXMP96611020345678", "2025-01-01") != 1) {
        return false;
    }
    if (btfx_account("wallet-eur", BANKBOOK_ACCOUNT_ACQUIRER_WALLET, BTFX_EUR, NULL, "2025-01-01") != 2) return false;
    return btfx_statement(1, "2026-11-01", "2026-11-30", 0, 0, 0) == 1 &&
           btfx_statement(2, "2026-10-01", "2026-10-31", 0, 0, 0) == 2 &&
           btfx_statement(2, "2026-11-01", "2026-11-30", 0, 0, 0) == 3;
}

static bool ice_and_print(void) {
    if (!fill_to(2, 811)) return false;
    if (btfx_bank_line(1, "2026-11-30", -24580, BANKBOOK_KIND_TRANSFER_OUT, 812, "Example Ice Ltd",
                       "Invoice 0000001234", ice_iban) != 812) {
        return false;
    }
    if (!fill_to(2, 906)) return false;
    return btfx_bank_line(1, "2026-11-12", -6000, BANKBOOK_KIND_TRANSFER_OUT, 907, "Example Print Ltd", "Order 77",
                          NULL) == 907;
}

static bool matched_november(void) {
    uint32_t position, line;
    for (position = 0; position < 2; position++) {
        line = btfx_line(1, "2026-11-05", 310500, 9000 + position);
        if (line == 0 || btfx_settle(line, RECON_REASON_OWNER) == 0) return false;
    }
    for (position = 0; position <= MATCHED_OUT; position++) {
        line = btfx_line(1, "2026-11-06", position == MATCHED_OUT ? -15662 : -12600, 9100 + position);
        if (line == 0 || btfx_settle(line, RECON_REASON_FEE) == 0) return false;
    }
    return btfx_book()->n_lines == 46;
}

static void t_lines_lists_a_month_of_an_account_with_totals(ctest_t *test) {
    CHECK(test, open_books());
    CHECK(test, matched_november());
    CHECK(test, ice_and_print());
    CHECK_EQ_STR(test, btfx_ok("list_bank_lines", "{\"month\":\"2026-11\",\"account\":\"bank-main\"}"), lines_example);
}

static bool story_lines(void) {
    if (!fill_to(2, 801)) return false;
    if (btfx_bank_line(1, "2026-11-02", -30, BANKBOOK_KIND_FEE, 802, "Example Bank", "Transfer fee", NULL) != 802) {
        return false;
    }
    if (!fill_to(2, 804)) return false;
    if (btfx_bank_line(1, "2026-11-04", 50000, BANKBOOK_KIND_OWN_TRANSFER, 805, "Example Venue Ltd", "Payout", NULL) !=
        805) {
        return false;
    }
    if (!ice_and_print() || !fill_to(2, 1289)) return false;
    return btfx_bank_line(3, "2026-11-04", -50000, BANKBOOK_KIND_OWN_TRANSFER, 1290, "Example Venue Ltd", "Payout",
                          NULL) == 1290;
}

static bool story_world(void) {
    uint32_t position;
    if (!open_books() || !story_lines()) return false;
    for (position = 1; position <= FILLER_MATCHES; position++) {
        if (btfx_settle(position, RECON_REASON_OWNER) != position) return false;
    }
    if (btfx_files(FILES_BEFORE) != FILES_BEFORE) return false;
    if (btfx_invoice(24580, BTFX_EUR, INVOICES_KIND_INVOICE, "Example Ice Ltd", "0000001234", ice_iban) != 31) {
        return false;
    }
    for (position = 0; position <= CASH_ENTRIES; position++) {
        if (btfx_cash(position % 2 == 0 ? "2026-11-07" : "2026-11-14",
                      position == CASH_ENTRIES ? LAST_CASH_CENTS : CASH_CENTS, LEDGER_OUT, LEDGER_KIND_EXPENSE,
                      LEDGER_CATEGORY_OPERATIONS, "Example Shop") == 0) {
            return false;
        }
    }
    return true;
}

static void t_the_matching_story_of_the_contract_is_exact(ctest_t *test) {
    CHECK(test, story_world());
    CHECK_EQ_STR(test, btfx_ok("match_money", "{\"line_ids\":[812],\"invoice_ids\":[31]}"), match_example);
    CHECK_EQ_STR(test, btfx_ok("dissolve_match", "{\"match_id\":240,\"why\":\"Paid from the wallet, not from the bank\"}"),
                 unmatch_example);
    CHECK_EQ_STR(test, btfx_ok("void_bank_entry", "{\"line_id\":907,\"void_reason\":\"duplicate\"}"), void_example);
    CHECK_EQ_STR(test, btfx_ok("suggest_matches", "{\"month\":\"2026-11\",\"account\":\"bank-main\"}"),
                 suggest_example);
    CHECK_EQ_STR(test, btfx_ok("apply_certain_matches", "{\"month\":\"2026-11\",\"account\":\"bank-main\"}"),
                 apply_example);
    CHECK_EQ_STR(test, btfx_ok("apply_certain_matches", "{\"month\":\"2026-11\",\"account\":\"bank-main\"}"),
                 apply_again);
}

CTEST_SUITE("booktool_match_examples",
            {"lines_lists_a_month_of_an_account_with_totals", t_lines_lists_a_month_of_an_account_with_totals},
            {"the_matching_story_of_the_contract_is_exact", t_the_matching_story_of_the_contract_is_exact})
