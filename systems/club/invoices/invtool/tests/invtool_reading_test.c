#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/invoices/invtool/tests/itfx.h"

static const char read_args[] =
    "{\"invoice_id\":1,\"outcome\":\"read\",\"supplier_name\":\"Example Trade Ltd\",\"supplier_eik\":\"301 186 429\","
    "\"supplier_vat_number\":\"bg301186429\",\"iban\":\"bg42 zzbk 4002 1000 0005 55\",\"bic\":\"zzbkbgsf\","
    "\"invoice_number\":\"77\",\"issue_date\":\"2026-11-02\",\"net\":100,\"vat\":20,\"gross\":120,"
    "\"currency\":\"EUR\",\"payment_method\":\"bank_transfer\",\"reason\":\"two pages\"}";

static bool opened(void) {
    return itfx_open(itfx_local("2026-11-10", 12, 0)) && itfx_filler(1) == 1;
}

static void t_codes_are_normalised_before_they_are_stored(ctest_t *test) {
    CHECK(test, opened());
    CHECK_EQ_STR(test, itfx_line(itfx_ok("submit_invoice_reading", read_args), 1),
                 "invoice 1 | 2026-11-02 | Example Trade Ltd | EIK 301186429 | no 77 | 120.00 EUR | due 2026-11-16 "
                 "(none printed) | bank_transfer | IBAN BG42ZZBK40021000000555 | unpaid");
    CHECK(test,
          core_str_eq(invoices_code(itfx_ctx()->invoices, 1, INVOICES_FIELD_BIC), core_str_from_cstr("ZZBKBGSF")));
    CHECK(test, core_str_eq(invoices_text(itfx_ctx()->texts, 1, INVOICES_FIELD_VAT_NO),
                         core_str_from_cstr("BG301186429")));
    CHECK(test, core_str_eq(invoices_text(itfx_ctx()->texts, 1, INVOICES_FIELD_READER_NOTE),
                         core_str_from_cstr("two pages")));
}

static void t_each_outcome_is_recorded_with_its_word(ctest_t *test) {
    CHECK(test, opened());
    CHECK_EQ_STR(test, itfx_ok("submit_invoice_reading",
                            "{\"invoice_id\":1,\"outcome\":\"unreadable\",\"reason\":\"blurred\",\"extractors\":"
                            "\"local_and_claude\"}"),
                 "Recorded the reading of invoice 1: unreadable.\ninvoice 1 | found 2026-11-10 12:00 | unreadable: "
                 "blurred | pdf | 1001 bytes | md5 00000000000000000000000000000001 | Drive file 1Fill00000001 | "
                 "inbox/filler_1.pdf\n");
    CHECK(test, (invoices_record(itfx_ctx()->invoices, 1)->flags & INVOICES_FLAG_CLAUDE) != 0);
    CHECK(test, itfx_starts(itfx_ok("submit_invoice_reading",
                                 "{\"invoice_id\":1,\"outcome\":\"skipped\",\"reason\":\"a spreadsheet\"}"),
                         "Recorded the reading of invoice 1: skipped.\ninvoice 1 | found 2026-11-10 12:00 | skipped: "
                         "a spreadsheet |"));
    CHECK(test, itfx_starts(itfx_ok("submit_invoice_reading",
                                 "{\"invoice_id\":1,\"outcome\":\"not_an_invoice\",\"reason\":\"delivery note\"}"),
                         "Recorded the reading of invoice 1: not an invoice.\ninvoice 1 | found 2026-11-10 12:00 | not "
                         "an invoice: delivery note |"));
    CHECK_EQ_STR(test, itfx_error("submit_invoice_reading", read_args),
                 "Refused: invoice 1 was already read (not an invoice: delivery note); a different reading cannot "
                 "replace it. A person can correct it with correct_invoice. Nothing changed.\n");
}

static void t_the_same_reading_twice_changes_nothing(ctest_t *test) {
    const char *text;
    CHECK(test, opened());
    CHECK(test, itfx_starts(itfx_ok("submit_invoice_reading", read_args), "Recorded the reading of invoice 1: "
                                                                          "read.\n"));
    text = itfx_ok("submit_invoice_reading", read_args);
    CHECK(test, itfx_starts(text, "Already recorded; nothing changed.\ninvoice 1 | 2026-11-02 | Example Trade Ltd"));
    CHECK_EQ_U64(test, itfx_lines(text), 2);
}

static void t_a_part_refused_mid_text_is_completed_by_the_retry(ctest_t *test) {
    const char *text;
    CHECK(test, opened());
    itfx_refuse_part(2, INVOICES_REJECT_TEXT_ORDER);
    text = itfx_ok("submit_invoice_reading", read_args);
    CHECK(test, strstr(text, "| no (incomplete) |") != NULL);
    CHECK(test, strstr(text, "Check: supplier_eik, supplier_vat_number, iban, bic, invoice_number, reader_note not "
                          "recorded completely; send the same call again.\n") != NULL);
    itfx_refuse_part(0, 0);
    text = itfx_ok("submit_invoice_reading", read_args);
    CHECK(test, itfx_starts(text, "Already recorded; nothing changed.\n"));
    CHECK(test, strstr(text, "not recorded completely") == NULL);
    CHECK(test, strstr(text, "| no 77 |") != NULL);
}

static void t_a_full_iban_table_is_named(ctest_t *test) {
    const char *text;
    CHECK(test, opened());
    itfx_refuse_part(7, INVOICES_REJECT_IBANS_FULL);
    text = itfx_ok("submit_invoice_reading", read_args);
    CHECK_EQ_STR(test, itfx_line(text, 2), "Warning: the IBAN was not recorded: the list of IBANs is full (1024).");
    CHECK(test, strstr(text, "Check: iban not recorded completely; send the same call again.\n") != NULL);
}

static void t_person_decisions_and_failures_refuse_the_reading(ctest_t *test) {
    CHECK(test, opened());
    CHECK(test, itfx_starts(itfx_ok("correct_invoice", "{\"invoice_id\":1,\"gross\":5}"), "Corrected invoice 1: "
                                                                                          "gross."));
    CHECK_EQ_STR(test, itfx_error("submit_invoice_reading", read_args),
                 "Refused: a person already corrected or marked invoice 1; a reading is no longer taken. Nothing "
                 "changed.\n");
    itfx_forge_rejection(INVOICES_PUT_READING, INVOICES_REJECT_TEXTS_FULL);
    CHECK_EQ_STR(test, itfx_error("submit_invoice_reading", read_args),
                 "Refused: the invoice text space is full; nothing changed.\n");
    itfx_forge_rejection(INVOICES_PUT_READING, INVOICES_REJECT_BAD_DATE);
    CHECK_EQ_STR(test, itfx_error("submit_invoice_reading", read_args),
                 "Refused: the reading is not valid (reason 2); nothing changed.\n");
    itfx_forge_rejection(0, 0);
    itfx_fail_submit(1);
    CHECK_EQ_STR(test, itfx_error("submit_invoice_reading", read_args),
                 "Not recorded: the change could not be recorded.\n");
}

static void t_review_flags_and_missing_fields_become_check_lines(ctest_t *test) {
    const char *text;
    CHECK(test, opened());
    text = itfx_ok("submit_invoice_reading",
                   "{\"invoice_id\":1,\"outcome\":\"read\",\"supplier_eik\":\"204123455\",\"iban\":"
                   "\"BG31XMPL96611012345679\",\"net\":10,\"vat\":2,\"gross\":13,\"currency\":\"BGN\","
                   "\"payment_method\":"
                   "\"bank_transfer\",\"needs_review\":[\"gross\",\"net\"]}");
    CHECK_EQ_STR(test, itfx_line(text, 1),
                 "invoice 1 | found 2026-11-10 | (supplier not read) | EIK 204123455 | no none | 13.00 BGN (6.65 EUR) "
                 "| due unknown | bank_transfer | IBAN BG31XMPL96611012345679 (fails its check) | unpaid | check: "
                 "supplier_name, invoice_number, issue_date, net, gross");
    CHECK_EQ_STR(test, itfx_line(text, 2),
                 "Check: the reader asks a person to check net, gross; correct_invoice with the right value (also the "
                 "same value) clears this.");
    CHECK_EQ_STR(test, itfx_line(text, 3), "Check: supplier_name, invoice_number, issue_date not read.");
    CHECK_EQ_STR(test, itfx_line(text, 4), "Check: the EIK 204123455 fails its check digit.");
    CHECK_EQ_STR(test, itfx_line(text, 5),
                 "Check: the IBAN BG31XMPL96611012345679 fails its check digits; it cannot be paid by bank until "
                 "corrected.");
    CHECK_EQ_STR(test, itfx_line(text, 6), "Check: net 10.00 BGN + VAT 2.00 BGN is 12.00 BGN, not the gross 13.00 "
                                           "BGN.");
    CHECK_EQ_U64(test, itfx_lines(text), 7);
}

CTEST_SUITE("invtool_reading",
            {"codes_are_normalised_before_they_are_stored", t_codes_are_normalised_before_they_are_stored},
            {"each_outcome_is_recorded_with_its_word", t_each_outcome_is_recorded_with_its_word},
            {"the_same_reading_twice_changes_nothing", t_the_same_reading_twice_changes_nothing},
            {"a_part_refused_mid_text_is_completed_by_the_retry", t_a_part_refused_mid_text_is_completed_by_the_retry},
            {"a_full_iban_table_is_named", t_a_full_iban_table_is_named},
            {"person_decisions_and_failures_refuse_the_reading", t_person_decisions_and_failures_refuse_the_reading},
            {"review_flags_and_missing_fields_become_check_lines",
             t_review_flags_and_missing_fields_become_check_lines})
