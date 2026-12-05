#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/bank/view_requests/tests/view_requests_bench.h"

static bank_answered_requests requested(uint32_t request, int32_t cents, const char *iban) {
    bank_answered_requests answered = rqb_done(VIEW_REQUESTS_TOOL_REQUEST_PAYMENT, request);
    answered.amount_cents = cents;
    answered.due_day = rqb_day("2026-12-05");
    answered.iban_len = (uint8_t)strlen(iban);
    memcpy(answered.iban, iban, answered.iban_len);
    return answered;
}

static bool invoices_made(uint32_t count) {
    for (uint32_t index = 1; index <= count; index++) {
        if (rqb_invoice((int32_t)index * 1000, INVOICES_KIND_INVOICE) != index) return false;
    }
    return true;
}

static void t_a_sum_that_differs_is_a_warning(ctest_t *test) {
    bank_answered_requests answered = requested(4, 9000, rqb_ice_iban);
    bool is_error = true;
    const char *text;
    CHECK(test, rqb_open() && invoices_made(13));
    answered.invoice_count = 2;
    answered.invoices[0] = 3;
    answered.invoices[1] = 13;
    text = rqb_text(&answered, "Ice for the bar", &is_error);
    CHECK(test, !is_error);
    CHECK_EQ_STR(test, rqb_line(text, 5), "Invoices: 3, 13 (together 160.00 EUR).");
    CHECK_EQ_STR(test, rqb_line(text, 6), "Warning: the invoices add up to 160.00 EUR, the request is 90.00 EUR.");
    CHECK_EQ_STR(test, rqb_line(text, 7), "When it is paid, call mark_payment_paid with request_id 4.");
}

static void t_a_sum_that_agrees_is_no_warning(ctest_t *test) {
    bank_answered_requests answered = requested(1, 4000, rqb_ice_iban);
    bool is_error = true;
    const char *text;
    CHECK(test, rqb_open() && invoices_made(4));
    answered.invoice_count = 1;
    answered.invoices[0] = 4;
    text = rqb_text(&answered, "x", &is_error);
    CHECK_EQ_STR(test, rqb_line(text, 5), "Invoices: 4 (together 40.00 EUR).");
    CHECK_EQ_STR(test, rqb_line(text, 6), "When it is paid, call mark_payment_paid with request_id 1.");
    CHECK_EQ_U64(test, rqb_lines(text), 7);
}

static void t_a_request_without_invoices_has_no_invoice_lines(ctest_t *test) {
    bank_answered_requests answered = requested(2, 1250, rqb_sound_iban);
    CHECK(test, rqb_open());
    CHECK(test, rqb_says(&answered, "Sound rental",
                         "Requested payment 2; not paid yet. Pay it in the Viva app:\n"
                         "  Beneficiary: not saved in the Viva app; add IBAN BG73TEST56781098765432 as a new beneficiary there "
                         "first.\n  Amount: 12.50 EUR\n  Reason: Sound rental\nDue 2026-12-05.\n"
                         "When it is paid, call mark_payment_paid with request_id 2.\n"));
}

static const char *const link_words[] = {
    "the invoice or the request is not known", "it is not a read invoice that can be paid", "the request cannot take it",
    "it is already linked to another payment", "there is no room left for its texts", "the link is not valid"};

static void t_a_refused_link_is_a_warning_with_its_words(ctest_t *test) {
    static const uint8_t codes[] = {INVOICES_REJECT_UNKNOWN, INVOICES_REJECT_NOT_PAYABLE, INVOICES_REJECT_UNUSABLE,
                                    INVOICES_REJECT_ALREADY_LINKED, INVOICES_REJECT_TEXTS_FULL, 77};
    bank_answered_requests answered = requested(4, 1000, rqb_ice_iban);
    char expected[160];
    bool is_error = true;
    const char *text;
    CHECK(test, rqb_open() && invoices_made(6));
    answered.invoice_count = 6;
    for (uint32_t index = 0; index < 6; index++) {
        answered.invoices[index] = index + 1u;
        answered.link_reasons[index] = codes[index];
    }
    text = rqb_text(&answered, "x", &is_error);
    for (uint32_t index = 0; index < 6; index++) {
        (void)snprintf(expected, sizeof expected, "Warning: invoice %u was not linked: %s.", index + 1u, link_words[index]);
        CHECK_EQ_STR(test, rqb_line(text, 7 + index), expected);
    }
}

static void t_a_linked_invoice_among_refused_ones_prints_no_warning(ctest_t *test) {
    bank_answered_requests answered = requested(4, 3000, rqb_ice_iban);
    bool is_error = true;
    const char *text;
    CHECK(test, rqb_open() && invoices_made(3));
    answered.invoice_count = 3;
    for (uint32_t index = 0; index < 3; index++) answered.invoices[index] = index + 1u;
    answered.link_reasons[1] = INVOICES_REJECT_NOT_PAYABLE;
    text = rqb_text(&answered, "x", &is_error);
    CHECK_EQ_STR(test, rqb_line(text, 7), "Warning: invoice 2 was not linked: it is not a read invoice that can be paid.");
    CHECK_EQ_STR(test, rqb_line(text, 8), "When it is paid, call mark_payment_paid with request_id 4.");
}

static void t_an_archived_beneficiary_is_marked_in_the_block(ctest_t *test) {
    bank_answered_requests answered = requested(1, 100, rqb_ice_iban);
    CHECK(test, rqb_open());
    CHECK(test, rqb_payee(rqb_ice_id, rqb_ice_iban, "Ice supplier", "Example Ice Ltd"));
    CHECK(test, rqb_payee_flagged(rqb_ice_id, rqb_ice_iban, BANK_BENEFICIARY_ARCHIVED));
    CHECK_EQ_STR(test, rqb_line(rqb_text(&answered, "x", &(bool){false}), 1),
                 "  Beneficiary: Ice supplier (saved as Example Ice Ltd), IBAN BG95EXMP12341012345678 (archived in the app; "
                 "restore it there first)");
}

static void t_names_are_shown_once_when_equal_and_alone_when_one_is_missing(ctest_t *test) {
    bank_answered_requests answered = requested(1, 100, rqb_ice_iban);
    bool is_error = false;
    CHECK(test, rqb_open());
    CHECK(test, rqb_payee(rqb_ice_id, rqb_ice_iban, "Same name", "Same name"));
    CHECK_EQ_STR(test, rqb_line(rqb_text(&answered, "x", &is_error), 1),
                 "  Beneficiary: Same name, IBAN BG95EXMP12341012345678");
    CHECK(test, rqb_open());
    CHECK(test, rqb_payee(rqb_ice_id, rqb_ice_iban, "", "Only name"));
    CHECK_EQ_STR(test, rqb_line(rqb_text(&answered, "x", &is_error), 1),
                 "  Beneficiary: Only name, IBAN BG95EXMP12341012345678");
    CHECK(test, rqb_open());
    CHECK(test, rqb_payee_flagged(rqb_ice_id, rqb_ice_iban, 0));
    CHECK_EQ_STR(test, rqb_line(rqb_text(&answered, "x", &is_error), 1), "  Beneficiary: (no name), IBAN BG95EXMP12341012345678");
}

static void t_a_credit_note_counts_negative_in_the_sum(ctest_t *test) {
    bank_answered_requests answered = requested(1, 500, rqb_ice_iban);
    bool is_error = true;
    const char *text;
    CHECK(test, rqb_open());
    CHECK_EQ_U64(test, rqb_invoice(1500, INVOICES_KIND_INVOICE), 1);
    CHECK_EQ_U64(test, rqb_invoice(1000, INVOICES_KIND_CREDIT_NOTE), 2);
    answered.invoice_count = 2;
    answered.invoices[0] = 1;
    answered.invoices[1] = 2;
    text = rqb_text(&answered, "x", &is_error);
    CHECK_EQ_STR(test, rqb_line(text, 5), "Invoices: 1, 2 (together 5.00 EUR).");
    CHECK_EQ_STR(test, rqb_line(text, 6), "When it is paid, call mark_payment_paid with request_id 1.");
}

CTEST_SUITE("view_requests_done",
            {"a_sum_that_differs_is_a_warning", t_a_sum_that_differs_is_a_warning},
            {"a_sum_that_agrees_is_no_warning", t_a_sum_that_agrees_is_no_warning},
            {"a_request_without_invoices_has_no_invoice_lines", t_a_request_without_invoices_has_no_invoice_lines},
            {"a_refused_link_is_a_warning_with_its_words", t_a_refused_link_is_a_warning_with_its_words},
            {"a_linked_invoice_among_refused_ones_prints_no_warning", t_a_linked_invoice_among_refused_ones_prints_no_warning},
            {"an_archived_beneficiary_is_marked_in_the_block", t_an_archived_beneficiary_is_marked_in_the_block},
            {"names_are_shown_once_when_equal_and_alone_when_one_is_missing",
             t_names_are_shown_once_when_equal_and_alone_when_one_is_missing},
            {"a_credit_note_counts_negative_in_the_sum", t_a_credit_note_counts_negative_in_the_sum})
