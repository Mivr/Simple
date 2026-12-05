#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/invoices/view_list/tests/view_list_bench.h"

enum { FIELD_GROSS = 1u << 11 };

static bool opened(void) {
    vlb_reading reading;
    if (!vlb_reset() || !vlb_seed_people()) return false;
    vlb_set_now(vlb_local("2026-12-01", 10, 0));
    if (vlb_filler(1) != 1u) return false;
    reading = vlb_reading_of(1, "204123454", "2026-11-20", 4530);
    reading.iban = "BG31XMPL96611012345678";
    return vlb_read(&reading);
}

static invoices_answered_list corrected(uint16_t fields) {
    invoices_answered_list answered = vlb_done(VIEW_LIST_TOOL_CORRECT, 1);
    answered.given = fields;
    return answered;
}

static void t_a_correction_of_a_marked_file_makes_it_an_invoice_again(ctest_t *test) {
    invoices_answered_list answered = corrected(FIELD_GROSS);
    vlb_correction correction = {.invoice = 1, .fields = FIELD_GROSS, .gross_cents = 4530};
    CHECK(test, opened() && vlb_mark(1, VLB_BORIS, "a statement") && vlb_correct(&correction));
    answered.flags = INVOICES_LIST_WAS_MARKED;
    vlb_ok(&answered);
    CHECK(test, vlb_starts("Corrected invoice 1: gross. It was marked not an invoice; it is an invoice again.\ninvoice 1 | "
                           "2026-11-20 | Supplier 1 |"));
    CHECK_EQ_U64(test, money_invoices_state_of(vlb_invoices(), 1), INVOICES_READ);
}

static void t_the_same_values_again_change_nothing(ctest_t *test) {
    invoices_answered_list answered = corrected(FIELD_GROSS | (1u << 15));
    vlb_correction correction = {.invoice = 1, .fields = FIELD_GROSS | (1u << 15), .gross_cents = 4600,
                                 .flags = INVOICES_FLAG_PRINTED_PAID};
    CHECK(test, opened() && vlb_correct(&correction));
    vlb_ok(&answered);
    CHECK(test, vlb_starts("Corrected invoice 1: gross, paid_on_document.\n"));
    answered.result = INVOICES_RESULT_UNCHANGED;
    vlb_ok(&answered);
    CHECK(test, vlb_starts("Nothing to correct: invoice 1 already has these values.\ninvoice 1 |"));
    CHECK(test, vlb_has("| paid on the document\n"));
}

static void t_empty_values_clear_fields(ctest_t *test) {
    uint16_t fields = (uint16_t)((1u << 0) | (1u << 3) | (1u << 6) | FIELD_GROSS | (1u << 13));
    invoices_answered_list answered = corrected(fields);
    vlb_correction correction = {.invoice = 1, .fields = fields, .supplier = "", .iban = "", .method = INVOICES_METHOD_BANK};
    CHECK(test, opened() && vlb_correct(&correction));
    vlb_ok(&answered);
    CHECK_EQ_STR(test, vlb_line(0), "Corrected invoice 1: supplier_name, iban, issue_date, gross, payment_method.");
    CHECK_EQ_STR(test, vlb_line(1),
                 "invoice 1 | found 2026-12-01 | (supplier not read) | EIK 204123454 | no N1 | gross not read | due unknown | "
                 "bank_transfer | IBAN none | unpaid | check: supplier_name, iban, issue_date, gross");
    CHECK_EQ_STR(test, vlb_line(2), "Check: supplier_name, iban, issue_date, gross not read.");
}

static void t_payment_fields_are_locked_while_a_request_stands(ctest_t *test) {
    invoices_answered_list standing = vlb_refused(VIEW_LIST_TOOL_CORRECT, 1, INVOICES_REJECT_REQUEST_ACTIVE);
    invoices_answered_list renamed = corrected(1u << 0);
    vlb_correction correction = {.invoice = 1, .fields = 1u << 0, .supplier = "Renamed Ltd"};
    CHECK(test, opened() && vlb_request(MONEY_BANK_REQUESTED) == 1u && vlb_pay(1, INVOICES_PAID_BY_REQUEST, 1, NULL));
    CHECK_EQ_STR(test, vlb_error(&standing),
                 "Refused: invoice 1 is in payment request 1 (requested); its supplier EIK, IBAN, gross, currency and kind "
                 "cannot change while it stands. Nothing changed.\n");
    CHECK(test, vlb_set_request(1, MONEY_BANK_PAID));
    vlb_error(&standing);
    CHECK(test, vlb_starts("Refused: invoice 1 is in payment request 1 (paid);"));
    CHECK(test, vlb_correct(&correction));
    vlb_ok(&renamed);
    CHECK(test, vlb_starts("Corrected invoice 1: supplier_name.\ninvoice 1 | 2026-11-20 | Renamed Ltd |"));
}

static void t_refusals_have_their_texts(ctest_t *test) {
    invoices_answered_list full = vlb_refused(VIEW_LIST_TOOL_CORRECT, 1, INVOICES_REJECT_TEXTS_FULL);
    invoices_answered_list amount = vlb_refused(VIEW_LIST_TOOL_CORRECT, 1, INVOICES_REJECT_BAD_AMOUNT);
    CHECK(test, opened());
    CHECK_EQ_STR(test, vlb_error(&full), "Refused: the invoice text space is full; nothing changed.\n");
    CHECK_EQ_STR(test, vlb_error(&amount), "Refused: the correction is not valid (reason 3); nothing changed.\n");
}

static void t_a_corrected_iban_that_does_not_fit_is_reported(ctest_t *test) {
    invoices_answered_list answered = corrected(1u << 3);
    vlb_correction correction = {.invoice = 1, .fields = 1u << 3, .text_missing = INVOICES_MISSING_IBAN};
    CHECK(test, opened());
    CHECK(test, vlb_correct(&correction));
    answered.flags = INVOICES_LIST_IBANS_FULL;
    vlb_ok(&answered);
    CHECK_EQ_STR(test, vlb_line(2), "Warning: the IBAN was not recorded: the list of IBANs is full (1024).");
    CHECK_EQ_STR(test, vlb_line(3), "Check: iban not recorded completely; send the same call again.");
}

CTEST_SUITE("view_list_correct",
            {"a_correction_of_a_marked_file_makes_it_an_invoice_again",
             t_a_correction_of_a_marked_file_makes_it_an_invoice_again},
            {"the_same_values_again_change_nothing", t_the_same_values_again_change_nothing},
            {"empty_values_clear_fields", t_empty_values_clear_fields},
            {"payment_fields_are_locked_while_a_request_stands", t_payment_fields_are_locked_while_a_request_stands},
            {"refusals_have_their_texts", t_refusals_have_their_texts},
            {"a_corrected_iban_that_does_not_fit_is_reported", t_a_corrected_iban_that_does_not_fit_is_reported})
