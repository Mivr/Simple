#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/invoices/view_files/tests/view_files_bench.h"

static bool opened(void) {
    if (!vfb_reset()) return false;
    vfb_set_now(vfb_local("2026-11-10", 12, 0));
    return vfb_seed_people() && vfb_filler(1) == 1;
}

static bool read_bank_invoice(void) {
    vfb_reading reading = vfb_reading_of(1, "301186429", "2026-11-02", 12000);
    reading.supplier = "Example Trade Ltd";
    reading.number = "77";
    reading.iban = "BG42ZZBK40021000000555";
    reading.method = INVOICES_METHOD_BANK;
    return vfb_read(&reading);
}

static invoices_answered_files recorded(uint8_t result, uint8_t state) {
    invoices_answered_files answered = vfb_done(VIEW_FILES_TOOL_SUBMIT_READING, 1, result);
    answered.reading_state = state;
    return answered;
}

static void t_a_recorded_reading_shows_the_invoice(ctest_t *test) {
    invoices_answered_files answered = recorded(INVOICES_RESULT_DONE, INVOICES_READ);
    CHECK(test, opened() && read_bank_invoice());
    CHECK(test, vfb_ok(&answered)[0] == 'R');
    CHECK_EQ_STR(test, vfb_line(0), "Recorded the reading of invoice 1: read.");
    CHECK_EQ_STR(test, vfb_line(1),
                 "invoice 1 | 2026-11-02 | Example Trade Ltd | EIK 301186429 | no 77 | 120.00 EUR | due 2026-11-16 (none printed) | "
                 "bank_transfer | IBAN BG42ZZBK40021000000555 | unpaid");
    CHECK_EQ_U64(test, vfb_lines(), 2);
}

static void t_each_outcome_is_recorded_with_its_word(ctest_t *test) {
    invoices_answered_files unreadable = recorded(INVOICES_RESULT_DONE, INVOICES_UNREADABLE);
    invoices_answered_files not_invoice = recorded(INVOICES_RESULT_DONE, INVOICES_NOT_INVOICE);
    invoices_answered_files skipped = recorded(INVOICES_RESULT_DONE, INVOICES_SKIPPED);
    vfb_reading reading = {.invoice = 1, .outcome = INVOICES_UNREADABLE, .note = "blurred", .supplier = "", .number = ""};
    CHECK(test, opened() && vfb_read(&reading));
    CHECK_EQ_STR(test, vfb_ok(&unreadable),
                 "Recorded the reading of invoice 1: unreadable.\ninvoice 1 | found 2026-11-10 12:00 | unreadable: blurred | pdf | "
                 "1001 bytes | md5 00000000000000000000000000000001 | Drive file 1Fill00000001 | inbox/filler_1.pdf\n");
    CHECK(test, vfb_ok(&skipped)[0] == 'R');
    CHECK_EQ_STR(test, vfb_line(0), "Recorded the reading of invoice 1: skipped.");
    CHECK(test, vfb_ok(&not_invoice)[0] == 'R');
    CHECK_EQ_STR(test, vfb_line(0), "Recorded the reading of invoice 1: not an invoice.");
}

static void t_the_same_reading_twice_changes_nothing(ctest_t *test) {
    invoices_answered_files answered = recorded(INVOICES_RESULT_UNCHANGED, INVOICES_READ);
    CHECK(test, opened() && read_bank_invoice());
    CHECK(test, vfb_ok(&answered)[0] == 'A');
    CHECK_EQ_STR(test, vfb_line(0), "Already recorded; nothing changed.");
    CHECK(test, vfb_starts("Already recorded; nothing changed.\ninvoice 1 | 2026-11-02 | Example Trade Ltd"));
    CHECK_EQ_U64(test, vfb_lines(), 2);
}

static void t_only_a_new_reading_shows_the_nearly_full_warning(ctest_t *test) {
    invoices_answered_files done = recorded(INVOICES_RESULT_DONE, INVOICES_READ);
    invoices_answered_files again = recorded(INVOICES_RESULT_UNCHANGED, INVOICES_READ);
    CHECK(test, opened() && read_bank_invoice());
    vfb_invoices()->n_records = 7400;
    CHECK(test, vfb_ok(&done)[0] == 'R');
    CHECK(test, vfb_has("Warning: the invoice list is nearly full: room for 792 more files"));
    CHECK(test, vfb_ok(&again)[0] == 'A');
    CHECK(test, strstr(vfb_text(), "nearly full") == NULL);
}

static void t_a_full_iban_table_is_named(ctest_t *test) {
    invoices_answered_files answered = recorded(INVOICES_RESULT_DONE, INVOICES_READ);
    CHECK(test, opened() && read_bank_invoice());
    answered.flags = INVOICES_FILES_IBANS_FULL;
    vfb_record(1)->text_missing |= MONEY_INVOICES_MISSING_IBAN;
    CHECK(test, vfb_ok(&answered)[0] == 'R');
    CHECK_EQ_STR(test, vfb_line(2), "Warning: the IBAN was not recorded: the list of IBANs is full (1024).");
    CHECK(test, vfb_has("Check: iban not recorded completely; send the same call again.\n"));
}

static void t_a_text_still_missing_is_a_check_line(ctest_t *test) {
    invoices_answered_files answered = recorded(INVOICES_RESULT_UNCHANGED, INVOICES_READ);
    CHECK(test, opened() && read_bank_invoice());
    answered.flags = INVOICES_FILES_TEXT_INCOMPLETE;
    vfb_record(1)->text_missing |= MONEY_INVOICES_MISSING_NUMBER;
    CHECK(test, vfb_ok(&answered)[0] == 'A');
    CHECK(test, vfb_has("| no (incomplete) |"));
    CHECK(test, vfb_has("Check: invoice_number not recorded completely; send the same call again.\n"));
}

static void t_review_flags_and_missing_fields_become_check_lines(ctest_t *test) {
    invoices_answered_files answered = recorded(INVOICES_RESULT_DONE, INVOICES_READ);
    vfb_reading reading = vfb_reading_of(1, "204123455", "", 1300);
    reading.supplier = "";
    reading.number = "";
    reading.iban = "BG31XMPL96611012345679";
    reading.net_cents = 1000;
    reading.vat_cents = 200;
    reading.currency = 975;
    reading.method = INVOICES_METHOD_BANK;
    reading.review = (1u << 9) | (1u << 11);
    CHECK(test, opened() && vfb_read(&reading));
    CHECK(test, vfb_ok(&answered)[0] == 'R');
    CHECK_EQ_STR(test, vfb_line(1),
                 "invoice 1 | found 2026-11-10 | (supplier not read) | EIK 204123455 | no none | 13.00 BGN (6.65 EUR) | due unknown "
                 "| bank_transfer | IBAN BG31XMPL96611012345679 (fails its check) | unpaid | check: supplier_name, invoice_number, "
                 "issue_date, net, gross");
    CHECK_EQ_STR(test, vfb_line(2),
                 "Check: the reader asks a person to check net, gross; correct_invoice with the right value (also the same value) "
                 "clears this.");
    CHECK_EQ_STR(test, vfb_line(3), "Check: supplier_name, invoice_number, issue_date not read.");
    CHECK_EQ_STR(test, vfb_line(4), "Check: the EIK 204123455 fails its check digit.");
    CHECK_EQ_STR(test, vfb_line(6), "Check: net 10.00 BGN + VAT 2.00 BGN is 12.00 BGN, not the gross 13.00 BGN.");
    CHECK_EQ_U64(test, vfb_lines(), 7);
}

static void t_person_decisions_refuse_the_reading(ctest_t *test) {
    invoices_answered_files decided = vfb_refused(VIEW_FILES_TOOL_SUBMIT_READING, 1, INVOICES_REJECT_PERSON_DECIDED);
    invoices_answered_files texts = vfb_refused(VIEW_FILES_TOOL_SUBMIT_READING, 1, INVOICES_REJECT_TEXTS_FULL);
    invoices_answered_files date = vfb_refused(VIEW_FILES_TOOL_SUBMIT_READING, 1, INVOICES_REJECT_BAD_DATE);
    CHECK(test, opened());
    CHECK_EQ_STR(test, vfb_error(&decided),
                 "Refused: a person already corrected or marked invoice 1; a reading is no longer taken. Nothing changed.\n");
    CHECK_EQ_STR(test, vfb_error(&texts), "Refused: the invoice text space is full; nothing changed.\n");
    CHECK_EQ_STR(test, vfb_error(&date), "Refused: the reading is not valid (reason 2); nothing changed.\n");
}

static void t_a_reading_of_a_read_invoice_names_its_state(ctest_t *test) {
    invoices_answered_files answered = vfb_refused(VIEW_FILES_TOOL_SUBMIT_READING, 1, INVOICES_REJECT_ALREADY_READ);
    vfb_reading reading = {.invoice = 1, .outcome = INVOICES_NOT_INVOICE, .note = "delivery note", .supplier = "", .number = ""};
    CHECK(test, opened() && vfb_read(&reading));
    CHECK_EQ_STR(test, vfb_error(&answered),
                 "Refused: invoice 1 was already read (not an invoice: delivery note); a different reading cannot replace it. A "
                 "person can correct it with correct_invoice. Nothing changed.\n");
}

static void t_the_reading_example_is_exact(ctest_t *test) {
    invoices_answered_files answered = recorded(INVOICES_RESULT_DONE, INVOICES_READ);
    answered.invoice = 412;
    CHECK(test, vfb_reset() && vfb_story_until_412());
    vfb_set_now(vfb_local("2026-12-03", 10, 20));
    CHECK(test, vfb_ok(&answered)[0] == 'R');
    CHECK_EQ_STR(test, vfb_line(0), "Recorded the reading of invoice 412: read.");
    CHECK(test, vfb_has("| EIK 204123454 | no 0000004711 | 437.38 EUR | due 2026-12-16 | bank_transfer | IBAN BG31XMPL96611012345678 | "
                        "unpaid | check: iban\n"));
    CHECK_EQ_STR(test, vfb_line(2),
                 "Check: the reader asks a person to check iban; correct_invoice with the right value (also the same value) "
                 "clears this.");
    CHECK_EQ_U64(test, vfb_lines(), 3);
}

CTEST_SUITE("view_files_reading",
            {"a_recorded_reading_shows_the_invoice", t_a_recorded_reading_shows_the_invoice},
            {"each_outcome_is_recorded_with_its_word", t_each_outcome_is_recorded_with_its_word},
            {"the_same_reading_twice_changes_nothing", t_the_same_reading_twice_changes_nothing},
            {"only_a_new_reading_shows_the_nearly_full_warning", t_only_a_new_reading_shows_the_nearly_full_warning},
            {"a_full_iban_table_is_named", t_a_full_iban_table_is_named},
            {"a_text_still_missing_is_a_check_line", t_a_text_still_missing_is_a_check_line},
            {"review_flags_and_missing_fields_become_check_lines", t_review_flags_and_missing_fields_become_check_lines},
            {"person_decisions_refuse_the_reading", t_person_decisions_refuse_the_reading},
            {"a_reading_of_a_read_invoice_names_its_state", t_a_reading_of_a_read_invoice_names_its_state},
            {"the_reading_example_is_exact", t_the_reading_example_is_exact})
