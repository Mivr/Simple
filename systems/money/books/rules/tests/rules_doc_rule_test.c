#include "ctest/ctest.h"
#include "systems/money/books/rules/tests/rules_world.h"

static const char supplier_iban[] = "BG95EXMP12341012345678";
static const char other_iban[] = "BG10EXMP55551012345678";

static bool paid_line(int64_t cents, const char *reference, const char *party) {
    rules_world_reset();
    if (rules_world_account("bank-a", BOOKS_ACCOUNT_BANK, WORLD_EUR) != 1) return false;
    if (rules_world_line(1, "2026-11-20", cents, cents < 0 ? WORLD_KIND_TRANSFER_OUT : WORLD_KIND_TRANSFER_IN) != 1) {
        return false;
    }
    return world_line_texts(1, "Example Supplier", reference, party);
}

static void t_a_request_by_iban_reaches_thirty_days_back(ctest_t *test) {
    static const char certain[] = "L1: certain R5 payment request by IBAN = request 1 | lines 1;\n";
    CHECK(test, paid_line(-2500, "Advance", supplier_iban));
    CHECK_EQ_U64(test, world_request(2500, supplier_iban, "2026-10-21"), 1);
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), certain);
    CHECK(test, paid_line(-2500, "Advance", supplier_iban));
    CHECK_EQ_U64(test, world_request(2500, supplier_iban, "2026-11-20"), 1);
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), certain);
    CHECK(test, paid_line(-2500, "Advance", supplier_iban));
    CHECK_EQ_U64(test, world_request(2500, supplier_iban, "2026-10-20"), 1);
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: none\n");
    CHECK(test, paid_line(-2500, "Advance", supplier_iban));
    CHECK_EQ_U64(test, world_request(2500, supplier_iban, "2026-11-21"), 1);
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: none\n");
}

static void t_a_request_needs_its_status_amount_and_iban(ctest_t *test) {
    CHECK(test, paid_line(-2500, "Advance", supplier_iban));
    CHECK_EQ_U64(test, world_request(2500, supplier_iban, "2026-11-10"), 1);
    CHECK(test, world_request_status(1, MONEY_BANK_PAID));
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: certain R5 payment request by IBAN = request 1 | lines 1;\n");
    CHECK(test, world_request_status(1, MONEY_BANK_CANCELLED));
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: none\n");
    CHECK(test, paid_line(-2500, "Advance", supplier_iban));
    CHECK_EQ_U64(test, world_request(2501, supplier_iban, "2026-11-10"), 1);
    CHECK_EQ_U64(test, world_request(2500, other_iban, "2026-11-10"), 2);
    CHECK_EQ_U64(test, world_request(2500, "BG95EXMP1234101234567", "2026-11-10"), 3);
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: none\n");
    CHECK(test, paid_line(-2500, "Advance", NULL));
    CHECK_EQ_U64(test, world_request(2500, supplier_iban, "2026-11-10"), 1);
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: none\n");
}

static void t_a_matched_request_is_not_suggested_again(ctest_t *test) {
    CHECK(test, paid_line(-2500, "Advance", supplier_iban));
    CHECK_EQ_U64(test, rules_world_line(1, "2026-11-21", -2500, WORLD_KIND_TRANSFER_OUT), 2);
    CHECK(test, world_line_texts(2, "Example Supplier", "Advance", supplier_iban));
    CHECK_EQ_U64(test, world_request(2500, supplier_iban, "2026-11-10"), 1);
    CHECK_EQ_STR(test, world_item(2, BOOKS_FROM_BANK), "L2: certain R5 payment request by IBAN = request 1 | lines 2;\n");
    CHECK_EQ_U64(test, world_commit(1, BOOKS_FROM_BANK), 1);
    CHECK_EQ_STR(test, world_item(2, BOOKS_FROM_BANK), "L2: none\n");
}

static void t_an_invoice_by_iban_takes_the_exact_open_amount(ctest_t *test) {
    CHECK(test, paid_line(-1000, "Ice", supplier_iban));
    CHECK_EQ_U64(test, rules_world_invoice(400, INVOICES_KIND_INVOICE, "A-1", supplier_iban), 1);
    CHECK_EQ_U64(test, rules_world_invoice(1000, INVOICES_KIND_INVOICE, "A-2", supplier_iban), 2);
    CHECK_EQ_U64(test, rules_world_invoice(1000, INVOICES_KIND_INVOICE, "B-1", other_iban), 3);
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: maybe R6 invoice by IBAN = invoices 2 open 1000 | lines 1;\n");
    CHECK_EQ_U64(test, rules_world_invoice(1000, INVOICES_KIND_INVOICE, "A-3", supplier_iban), 4);
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK),
                 "L1: maybe R6 invoice by IBAN = invoices 2 open 1000 | lines 1; maybe R6 invoice by IBAN = invoices 4 open 1000 | lines 1;\n");
}

static void t_an_invoice_by_iban_may_combine_open_invoices(ctest_t *test) {
    CHECK(test, paid_line(-1000, "Posters", supplier_iban));
    CHECK_EQ_U64(test, rules_world_invoice(400, INVOICES_KIND_INVOICE, "P-1", supplier_iban), 1);
    CHECK_EQ_U64(test, rules_world_invoice(900, INVOICES_KIND_INVOICE, "P-2", supplier_iban), 2);
    CHECK_EQ_U64(test, rules_world_invoice(600, INVOICES_KIND_INVOICE, "P-3", supplier_iban), 3);
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: maybe R6 invoice by IBAN = invoices 1+3 open 1000 | lines 1;\n");
    CHECK(test, paid_line(-1000, "Posters", supplier_iban));
    CHECK_EQ_U64(test, rules_world_invoice(100, INVOICES_KIND_INVOICE, "P-1", supplier_iban), 1);
    CHECK_EQ_U64(test, rules_world_invoice(200, INVOICES_KIND_INVOICE, "P-2", supplier_iban), 2);
    CHECK_EQ_U64(test, rules_world_invoice(300, INVOICES_KIND_INVOICE, "P-3", supplier_iban), 3);
    CHECK_EQ_U64(test, rules_world_invoice(450, INVOICES_KIND_INVOICE, "P-4", supplier_iban), 4);
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: none\n");
    CHECK_EQ_U64(test, rules_world_invoice(400, INVOICES_KIND_INVOICE, "P-5", supplier_iban), 5);
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK),
                 "L1: maybe R6 invoice by IBAN = invoices 1+2+3+5 open 1000 | lines 1;\n");
}

static bool small_invoices(uint32_t before, uint32_t count) {
    for (uint32_t made = before + 1u; made <= count; made++) {
        if (rules_world_invoice(1, INVOICES_KIND_INVOICE, "S", supplier_iban) != made) return false;
        if (!world_invoice_day(made, "2026-01-05")) return false;
    }
    return true;
}

static bool two_halves(uint32_t first) {
    if (rules_world_invoice(500, INVOICES_KIND_INVOICE, "H-1", supplier_iban) != first) return false;
    if (rules_world_invoice(500, INVOICES_KIND_INVOICE, "H-2", supplier_iban) != first + 1u) return false;
    return world_invoice_day(first, "2026-03-01") && world_invoice_day(first + 1u, "2026-04-01");
}

static void t_a_combination_may_use_the_two_oldest_invoices(ctest_t *test) {
    CHECK(test, paid_line(-1000, "Halves", supplier_iban));
    CHECK(test, two_halves(1));
    CHECK(test, small_invoices(2, 16));
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: maybe R6 invoice by IBAN = invoices 1+2 open 1000 | lines 1;\n");
}

static void t_a_combination_uses_the_sixteen_oldest_invoices(ctest_t *test) {
    CHECK(test, paid_line(-1000, "Halves", supplier_iban));
    CHECK(test, small_invoices(0, 15));
    CHECK(test, two_halves(16));
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: none\n");
    CHECK(test, paid_line(-1000, "Halves", supplier_iban));
    CHECK(test, small_invoices(0, 14));
    CHECK(test, two_halves(15));
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK),
                 "L1: maybe R6 invoice by IBAN = invoices 15+16 open 1000 | lines 1;\n");
}

static void t_proformas_and_paid_invoices_are_not_offered(ctest_t *test) {
    CHECK(test, paid_line(-1000, "Ice", supplier_iban));
    CHECK_EQ_U64(test, rules_world_invoice(1000, INVOICES_KIND_PROFORMA, "PF-1", supplier_iban), 1);
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: none\n");
    CHECK(test, paid_line(-1000, "Ice", supplier_iban));
    CHECK_EQ_U64(test, rules_world_line(1, "2026-11-22", -1000, WORLD_KIND_TRANSFER_OUT), 2);
    CHECK(test, world_line_texts(2, "Example Supplier", "Ice", supplier_iban));
    CHECK_EQ_U64(test, rules_world_invoice(1000, INVOICES_KIND_INVOICE, "I-1", supplier_iban), 1);
    CHECK_EQ_U64(test, world_commit(1, BOOKS_FROM_BANK), 1);
    CHECK_EQ_STR(test, world_item(2, BOOKS_FROM_BANK), "L2: none\n");
}

static void t_a_credit_note_answers_money_coming_back(ctest_t *test) {
    CHECK(test, paid_line(1000, "Refund", supplier_iban));
    CHECK_EQ_U64(test, rules_world_invoice(1000, INVOICES_KIND_CREDIT_NOTE, "CN-1", supplier_iban), 1);
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: maybe R6 invoice by IBAN = invoices 1 open -1000 | lines 1;\n");
    CHECK(test, paid_line(-1000, "Refund", supplier_iban));
    CHECK_EQ_U64(test, rules_world_invoice(1000, INVOICES_KIND_CREDIT_NOTE, "CN-1", supplier_iban), 1);
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: none\n");
}

static void t_an_invoice_number_in_the_reference_is_a_maybe(ctest_t *test) {
    static const char found[] = "L1: maybe R7 invoice number in the reference = invoices 1 open 3300 | lines 1;\n";
    CHECK(test, paid_line(-3300, "Payment of invoice 0000004711", NULL));
    CHECK_EQ_U64(test, rules_world_invoice(3300, INVOICES_KIND_INVOICE, "INV-4711", NULL), 1);
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), found);
    CHECK(test, paid_line(-3300, "Payment of invoice 4712", NULL));
    CHECK_EQ_U64(test, rules_world_invoice(3300, INVOICES_KIND_INVOICE, "INV-4711", NULL), 1);
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: none\n");
    CHECK(test, paid_line(-3301, "Payment of invoice 4711", NULL));
    CHECK_EQ_U64(test, rules_world_invoice(3300, INVOICES_KIND_INVOICE, "INV-4711", NULL), 1);
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: none\n");
    CHECK(test, paid_line(-3300, "Payment of invoice 4711", NULL));
    CHECK_EQ_U64(test, rules_world_invoice(3300, INVOICES_KIND_INVOICE, "NO-NUMBER", NULL), 1);
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: none\n");
}

static void t_an_invoice_number_holds_at_most_48_digits(ctest_t *test) {
    static const char digits48[] = "123456789012345678901234567890123456789012345678";
    static const char digits49[] = "1234567890123456789012345678901234567890123456789";
    CHECK(test, paid_line(-3300, digits49, NULL));
    CHECK_EQ_U64(test, rules_world_invoice(3300, INVOICES_KIND_INVOICE, digits48, NULL), 1);
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK),
                 "L1: maybe R7 invoice number in the reference = invoices 1 open 3300 | lines 1;\n");
    CHECK(test, paid_line(-3300, digits49, NULL));
    CHECK_EQ_U64(test, rules_world_invoice(3300, INVOICES_KIND_INVOICE, digits49, NULL), 1);
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: none\n");
}

static void t_a_request_comes_before_an_invoice(ctest_t *test) {
    CHECK(test, paid_line(-1000, "Invoice 4711", supplier_iban));
    CHECK_EQ_U64(test, rules_world_invoice(1000, INVOICES_KIND_INVOICE, "4711", supplier_iban), 1);
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: maybe R6 invoice by IBAN = invoices 1 open 1000 | lines 1;\n");
    CHECK_EQ_U64(test, world_request(1000, supplier_iban, "2026-11-19"), 1);
    CHECK_EQ_STR(test, world_item(1, BOOKS_FROM_BANK), "L1: certain R5 payment request by IBAN = request 1 | lines 1;\n");
}

CTEST_SUITE("rules_doc_rule", {"a_request_by_iban_reaches_thirty_days_back", t_a_request_by_iban_reaches_thirty_days_back},
            {"a_request_needs_its_status_amount_and_iban", t_a_request_needs_its_status_amount_and_iban},
            {"a_matched_request_is_not_suggested_again", t_a_matched_request_is_not_suggested_again},
            {"an_invoice_by_iban_takes_the_exact_open_amount", t_an_invoice_by_iban_takes_the_exact_open_amount},
            {"an_invoice_by_iban_may_combine_open_invoices", t_an_invoice_by_iban_may_combine_open_invoices},
            {"a_combination_may_use_the_two_oldest_invoices", t_a_combination_may_use_the_two_oldest_invoices},
            {"a_combination_uses_the_sixteen_oldest_invoices", t_a_combination_uses_the_sixteen_oldest_invoices},
            {"proformas_and_paid_invoices_are_not_offered", t_proformas_and_paid_invoices_are_not_offered},
            {"a_credit_note_answers_money_coming_back", t_a_credit_note_answers_money_coming_back},
            {"an_invoice_number_in_the_reference_is_a_maybe", t_an_invoice_number_in_the_reference_is_a_maybe},
            {"an_invoice_number_holds_at_most_48_digits", t_an_invoice_number_holds_at_most_48_digits},
            {"a_request_comes_before_an_invoice", t_a_request_comes_before_an_invoice})
