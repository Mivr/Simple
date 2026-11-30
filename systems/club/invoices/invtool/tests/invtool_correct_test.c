#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/invoices/invtool/tests/itfx.h"

static bool opened(void) {
    return itfx_open(itfx_local("2026-12-01", 10, 0)) &&
           itfx_invoice(1, "204123454", "2026-11-20", "45.30", "\"iban\":\"BG31XMPL96611012345678\"") == 1;
}

static void t_a_correction_of_a_marked_file_makes_it_an_invoice_again(ctest_t *test) {
    CHECK(test, opened());
    CHECK(test, itfx_starts(itfx_ok("mark_not_an_invoice", "{\"invoice_id\":1,\"reason\":\"a statement\"}"), "Marked"));
    CHECK(test, itfx_starts(itfx_ok("correct_invoice", "{\"invoice_id\":1,\"gross\":45.3}"),
                         "Corrected invoice 1: gross. It was marked not an invoice; it is an invoice again.\ninvoice 1 "
                         "| 2026-11-20 | Supplier 1 |"));
    CHECK_EQ_U64(test, invoices_state(itfx_ctx()->invoices, 1), INVOICES_READ);
}

static void t_the_same_values_again_change_nothing(ctest_t *test) {
    const char *text;
    CHECK(test, opened());
    CHECK(test, itfx_starts(itfx_ok("correct_invoice", "{\"invoice_id\":1,\"gross\":46,\"paid_on_document\":true}"),
                         "Corrected invoice 1: gross, paid_on_document.\n"));
    text = itfx_ok("correct_invoice", "{\"invoice_id\":1,\"gross\":46,\"paid_on_document\":true}");
    CHECK(test, itfx_starts(text, "Nothing to correct: invoice 1 already has these values.\ninvoice 1 |"));
    CHECK(test, strstr(text, "| paid on the document\n") != NULL);
}

static void t_empty_values_clear_fields(ctest_t *test) {
    const char *text;
    CHECK(test, opened());
    text = itfx_ok("correct_invoice", "{\"invoice_id\":1,\"supplier_name\":\"\",\"iban\":\" \",\"issue_date\":\"\","
                                      "\"gross\":0,\"payment_method\":\"bank_transfer\"}");
    CHECK_EQ_STR(test, itfx_line(text, 0), "Corrected invoice 1: supplier_name, iban, issue_date, gross, "
                                           "payment_method.");
    CHECK_EQ_STR(test, itfx_line(text, 1),
                 "invoice 1 | found 2026-12-01 | (supplier not read) | EIK 204123454 | no N1 | gross not read | due "
                 "unknown | bank_transfer | IBAN none | unpaid | check: supplier_name, iban, issue_date, gross");
    CHECK_EQ_STR(test, itfx_line(text, 2), "Check: supplier_name, iban, issue_date, gross not read.");
}

static void t_payment_fields_are_locked_while_a_request_stands(ctest_t *test) {
    uint32_t request;
    CHECK(test, opened());
    request = itfx_request(4530, itfx_day("2026-12-10"));
    CHECK(test, itfx_link(1, INVOICES_PAID_BY_REQUEST, request));
    CHECK_EQ_STR(test, itfx_error("correct_invoice", "{\"invoice_id\":1,\"iban\":\"BG70XMPL96611087654321\"}"),
                 "Refused: invoice 1 is in payment request 1 (requested); its supplier EIK, IBAN, gross, currency and "
                 "kind cannot change while it stands. Nothing changed.\n");
    CHECK(test, itfx_pay_request(request));
    CHECK(test, itfx_starts(itfx_error("correct_invoice", "{\"invoice_id\":1,\"gross\":1}"),
                         "Refused: invoice 1 is in payment request 1 (paid);"));
    CHECK(test, itfx_starts(itfx_ok("correct_invoice", "{\"invoice_id\":1,\"supplier_name\":\"Renamed Ltd\"}"),
                         "Corrected invoice 1: supplier_name.\ninvoice 1 | 2026-11-20 | Renamed Ltd |"));
}

static void t_refusals_and_failures_have_their_texts(ctest_t *test) {
    CHECK(test, opened());
    itfx_forge_rejection(INVOICES_CORRECT, INVOICES_REJECT_TEXTS_FULL);
    CHECK_EQ_STR(test, itfx_error("correct_invoice", "{\"invoice_id\":1,\"net\":1}"),
                 "Refused: the invoice text space is full; nothing changed.\n");
    itfx_forge_rejection(INVOICES_CORRECT, INVOICES_REJECT_BAD_AMOUNT);
    CHECK_EQ_STR(test, itfx_error("correct_invoice", "{\"invoice_id\":1,\"net\":1}"),
                 "Refused: the correction is not valid (reason 3); nothing changed.\n");
    itfx_forge_rejection(0, 0);
    itfx_fail_submit(1);
    CHECK_EQ_STR(test, itfx_error("correct_invoice", "{\"invoice_id\":1,\"net\":1}"),
                 "Not recorded: the change could not be recorded.\n");
}

static void t_a_corrected_iban_part_that_fails_is_reported(ctest_t *test) {
    const char *text;
    CHECK(test, opened());
    itfx_refuse_part(1, INVOICES_REJECT_IBANS_FULL);
    text = itfx_ok("correct_invoice", "{\"invoice_id\":1,\"iban\":\"BG42ZZBK40021000000555\"}");
    CHECK_EQ_STR(test, itfx_line(text, 2), "Warning: the IBAN was not recorded: the list of IBANs is full (1024).");
    CHECK_EQ_STR(test, itfx_line(text, 3), "Check: iban not recorded completely; send the same call again.");
}

CTEST_SUITE("invtool_correct",
            {"a_correction_of_a_marked_file_makes_it_an_invoice_again",
             t_a_correction_of_a_marked_file_makes_it_an_invoice_again},
            {"the_same_values_again_change_nothing", t_the_same_values_again_change_nothing},
            {"empty_values_clear_fields", t_empty_values_clear_fields},
            {"payment_fields_are_locked_while_a_request_stands", t_payment_fields_are_locked_while_a_request_stands},
            {"refusals_and_failures_have_their_texts", t_refusals_and_failures_have_their_texts},
            {"a_corrected_iban_part_that_fails_is_reported", t_a_corrected_iban_part_that_fails_is_reported})
