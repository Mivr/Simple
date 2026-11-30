#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/invoices/invtool/tests/itfx.h"

typedef struct {
    const char *tool;
    const char *arguments;
    const char *expected;
} arg_case_t;

static const char amount_error[] =
    ": give an amount from -1000000 to 1000000 with at most two decimals, for example 437.38.\n";

static const arg_case_t file_cases[] = {
    {"submit_invoice_file", "[]", "arguments: give a JSON object.\n"},
    {"submit_invoice_file", "{\"action\":\"submit_file\"}", "unknown argument: action.\n"},
    {"submit_invoice_file", "{\"path\":\"\\n\"}", "drive_file_id: required.\n"},
    {"submit_invoice_file", "{\"drive_file_id\":\"a b\"}",
     "drive_file_id: give the Drive file id: 1 to 64 letters, digits, - or _.\n"},
    {"submit_invoice_file", "{\"drive_file_id\":\"\"}",
     "drive_file_id: give the Drive file id: 1 to 64 letters, digits, - or _.\n"},
    {"submit_invoice_file", "{\"drive_file_id\":\"A-_9\"}", "path: required.\n"},
    {"submit_invoice_file", "{\"drive_file_id\":\"A\",\"path\":\"a\\nb\"}",
     "path: give 1 to 255 bytes of text without line breaks.\n"},
    {"submit_invoice_file", "{\"drive_file_id\":\"A\",\"path\":\"p\"}", "md5: required.\n"},
    {"submit_invoice_file", "{\"drive_file_id\":\"A\",\"path\":\"p\",\"md5\":\"0123\"}",
     "md5: give the file's MD5 checksum as 32 hexadecimal digits.\n"},
    {"submit_invoice_file", "{\"drive_file_id\":\"A\",\"path\":\"p\",\"md5\":\"0123456789abcdef0123456789ABCDEG\"}",
     "md5: give the file's MD5 checksum as 32 hexadecimal digits.\n"},
    {"submit_invoice_file", "{\"drive_file_id\":\"A\",\"path\":\"p\",\"md5\":\"0123456789abcdef0123456789ABCDEF\"}",
     "size_bytes: required.\n"},
    {"submit_invoice_file",
     "{\"drive_file_id\":\"A\",\"path\":\"p\",\"md5\":\"0123456789abcdef0123456789ABCDEF\",\"size_bytes\":0}",
     "size_bytes: give a whole number from 1 to 4294967295.\n"},
    {"submit_invoice_file",
     "{\"drive_file_id\":\"A\",\"path\":\"p\",\"md5\":\"0123456789abcdef0123456789ABCDEF\",\"size_bytes\":4294967296}",
     "size_bytes: give a whole number from 1 to 4294967295.\n"},
    {"submit_invoice_file",
     "{\"drive_file_id\":\"A\",\"path\":\"p\",\"md5\":\"0123456789abcdef0123456789ABCDEF\",\"size_bytes\":\"5\"}",
     "size_bytes: give a whole number from 1 to 4294967295.\n"},
    {"submit_invoice_file",
     "{\"drive_file_id\":\"A\",\"path\":\"p\",\"md5\":\"0123456789abcdef0123456789ABCDEF\",\"size_bytes\":5}",
     "mime_type: required.\n"},
    {"submit_invoice_file",
     "{\"drive_file_id\":\"A\",\"path\":\"p\",\"md5\":\"0123456789abcdef0123456789ABCDEF\",\"size_bytes\":5,"
     "\"mime_type\":7}",
     "mime_type: give the MIME type as text, at most 255 bytes.\n"},
    {"submit_invoice_file",
     "{\"drive_file_id\":\"A\",\"path\":\"p\",\"md5\":\"0123456789abcdef0123456789ABCDEF\",\"size_bytes\":5,"
     "\"mime_type\":\"\",\"modified_utc_s\":4102444800}",
     "modified_utc_s: give Unix seconds from 0 to 4102444799.\n"},
    {"submit_invoice_file",
     "{\"drive_file_id\":\"A\",\"path\":\"p\",\"md5\":\"0123456789abcdef0123456789ABCDEF\",\"size_bytes\":5,"
     "\"mime_type\":\"\",\"modified_utc_s\":-1}",
     "modified_utc_s: give Unix seconds from 0 to 4102444799.\n"},
    {"list_invoice_files_to_read", "{\"include_unreadable\":\"yes\"}", "include_unreadable: give true or false.\n"},
    {"list_invoice_files_to_read", "{\"offset\":8193}", "offset: give a whole number from 0 to 8192.\n"},
    {"list_invoice_files_to_read", "{\"offset\":-1}", "offset: give a whole number from 0 to 8192.\n"},
};

static const arg_case_t reading_cases[] = {
    {"submit_invoice_reading", "{}", "invoice_id: required.\n"},
    {"submit_invoice_reading", "{\"invoice_id\":0}", "invoice_id: give a whole number from 1 to 8192.\n"},
    {"submit_invoice_reading", "{\"invoice_id\":8193}", "invoice_id: give a whole number from 1 to 8192.\n"},
    {"submit_invoice_reading", "{\"invoice_id\":1.0}", "invoice_id: give a whole number from 1 to 8192.\n"},
    {"submit_invoice_reading", "{\"invoice_id\":99}", "invoice_id: no invoice 99.\n"},
    {"submit_invoice_reading", "{\"invoice_id\":1}", "outcome: required.\n"},
    {"submit_invoice_reading", "{\"invoice_id\":1,\"outcome\":\"new\"}",
     "outcome: give read, unreadable, not_an_invoice or skipped.\n"},
    {"submit_invoice_reading", "{\"invoice_id\":1,\"outcome\":\"unreadable\"}",
     "reason: required unless outcome is read.\n"},
    {"submit_invoice_reading", "{\"invoice_id\":1,\"outcome\":\"read\",\"reason\":\"\"}",
     "reason: give 1 to 160 bytes of text without line breaks.\n"},
    {"submit_invoice_reading", "{\"invoice_id\":1,\"outcome\":\"skipped\",\"reason\":\"r\",\"gross\":1}",
     "gross: give reading fields only with outcome read.\n"},
    {"submit_invoice_reading", "{\"invoice_id\":1,\"outcome\":\"skipped\",\"reason\":\"r\",\"confidence\":{}}",
     "confidence: give reading fields only with outcome read.\n"},
    {"submit_invoice_reading", "{\"invoice_id\":1,\"outcome\":\"skipped\",\"reason\":\"r\",\"needs_review\":[]}",
     "needs_review: give reading fields only with outcome read.\n"},
    {"submit_invoice_reading", "{\"invoice_id\":1,\"outcome\":\"read\",\"supplier_name\":\"\"}",
     "supplier_name: give 1 to 120 bytes of text without line breaks.\n"},
    {"submit_invoice_reading", "{\"invoice_id\":1,\"outcome\":\"read\",\"supplier_eik\":\"12345\"}",
     "supplier_eik: give 9 or 13 digits.\n"},
    {"submit_invoice_reading", "{\"invoice_id\":1,\"outcome\":\"read\",\"supplier_vat_number\":\"B1234\"}",
     "supplier_vat_number: give 4 to 14 letters and digits starting with two letters, for example BG204123454.\n"},
    {"submit_invoice_reading", "{\"invoice_id\":1,\"outcome\":\"read\",\"iban\":\"BGXX\"}",
     "iban: give 15 to 34 letters and digits starting with a country code and two digits; spaces are removed.\n"},
    {"submit_invoice_reading", "{\"invoice_id\":1,\"outcome\":\"read\",\"bic\":\"XMP1BGSF\"}",
     "bic: give 8 or 11 letters and digits starting with four letters.\n"},
    {"submit_invoice_reading",
     "{\"invoice_id\":1,\"outcome\":\"read\",\"invoice_number\":\"012345678901234567890123456789012\"}",
     "invoice_number: give 1 to 32 bytes of text without line breaks.\n"},
    {"submit_invoice_reading", "{\"invoice_id\":1,\"outcome\":\"read\",\"tax_event_date\":\"1999-12-31\"}",
     "tax_event_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.\n"},
    {"submit_invoice_reading", "{\"invoice_id\":1,\"outcome\":\"read\",\"payment_method\":\"wire\"}",
     "payment_method: give bank_transfer, card, cash or other.\n"},
    {"submit_invoice_reading", "{\"invoice_id\":1,\"outcome\":\"read\",\"document_kind\":\"bill\"}",
     "document_kind: give invoice, credit_note, debit_note or proforma.\n"},
    {"submit_invoice_reading", "{\"invoice_id\":1,\"outcome\":\"read\",\"currency\":\"eur\"}",
     "currency: give one of EUR, BGN, USD, GBP, CHF, RON, PLN, CZK, HUF, SEK, DKK, NOK, TRY.\n"},
    {"submit_invoice_reading", "{\"invoice_id\":1,\"outcome\":\"read\",\"paid_on_document\":1}",
     "paid_on_document: give true or false.\n"},
    {"submit_invoice_reading", "{\"invoice_id\":1,\"outcome\":\"read\",\"confidence\":[]}",
     "confidence: give an object from reading field names to whole numbers from 0 to 100.\n"},
    {"submit_invoice_reading", "{\"invoice_id\":1,\"outcome\":\"read\",\"confidence\":{\"path\":1}}",
     "confidence: path is not a reading field.\n"},
    {"submit_invoice_reading", "{\"invoice_id\":1,\"outcome\":\"read\",\"confidence\":{\"net\":101}}",
     "confidence: give an object from reading field names to whole numbers from 0 to 100.\n"},
    {"submit_invoice_reading", "{\"invoice_id\":1,\"outcome\":\"read\",\"needs_review\":\"iban\"}",
     "needs_review: give an array of reading field names.\n"},
    {"submit_invoice_reading", "{\"invoice_id\":1,\"outcome\":\"read\",\"needs_review\":[\"iban\",3]}",
     "needs_review: give an array of reading field names.\n"},
    {"submit_invoice_reading", "{\"invoice_id\":1,\"outcome\":\"read\",\"needs_review\":[\"ibans\"]}",
     "needs_review: ibans is not a reading field.\n"},
    {"submit_invoice_reading", "{\"invoice_id\":1,\"outcome\":\"read\",\"extractors\":\"claude\"}",
     "extractors: give local or local_and_claude.\n"},
};

static const arg_case_t people_cases[] = {
    {"list_invoices", "{\"status\":\"open\"}", "status: give unpaid, paid, all or problems.\n"},
    {"list_invoices", "{\"from_date\":\"2026-02-30\"}",
     "from_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.\n"},
    {"list_invoices", "{\"from_date\":\"2026-02-03\",\"to_date\":\"2026-02-02\"}",
     "to_date: must not be before from_date.\n"},
    {"list_invoices", "{\"supplier\":\"\"}", "supplier: give 1 to 120 bytes: the EIK, or part of the name.\n"},
    {"list_invoices", "{\"offset\":1.5}", "offset: give a whole number from 0 to 8192.\n"},
    {"get_invoice", "{}", "give either invoice_id or md5.\n"},
    {"get_invoice", "{\"invoice_id\":1,\"md5\":\"0123456789abcdef0123456789abcdef\"}",
     "give either invoice_id or md5.\n"},
    {"get_invoice", "{\"md5\":7}", "md5: give the file's MD5 checksum as 32 hexadecimal digits.\n"},
    {"get_invoice", "{\"invoice_id\":2}", "invoice_id: no invoice 2.\n"},
    {"correct_invoice", "{\"iban\":\"\"}", "invoice_id: required.\n"},
    {"correct_invoice", "{\"invoice_id\":1}", "give at least one field to correct.\n"},
    {"correct_invoice", "{\"invoice_id\":1,\"currency\":\"\"}",
     "currency: give one of EUR, BGN, USD, GBP, CHF, RON, PLN, CZK, HUF, SEK, DKK, NOK, TRY.\n"},
    {"link_invoice_payment", "{\"invoice_id\":1}", "give either cash_entry_id or paid_elsewhere.\n"},
    {"link_invoice_payment", "{\"invoice_id\":1,\"cash_entry_id\":1,\"paid_elsewhere\":\"card\"}",
     "give either cash_entry_id or paid_elsewhere.\n"},
    {"link_invoice_payment", "{\"invoice_id\":1,\"cash_entry_id\":6145}",
     "cash_entry_id: give a whole number from 1 to 6144.\n"},
    {"link_invoice_payment", "{\"invoice_id\":1,\"cash_entry_id\":77}", "cash_entry_id: no entry 77 in the cash "
                                                                        "ledger.\n"},
    {"link_invoice_payment", "{\"invoice_id\":1,\"paid_elsewhere\":\"\"}",
     "paid_elsewhere: give 1 to 160 bytes of text without line breaks.\n"},
    {"unlink_invoice_payment", "{}", "invoice_id: required.\n"},
    {"unlink_invoice_payment", "{\"invoice_id\":1,\"note\":\"x\"}", "unknown argument: note.\n"},
    {"mark_not_an_invoice", "{\"invoice_id\":1}", "reason: required.\n"},
    {"mark_not_an_invoice", "{\"reason\":\"x\"}", "invoice_id: required.\n"},
};

static bool opened(void) {
    return itfx_open(itfx_local("2026-12-01", 8, 0)) && itfx_filler(1) == 1 &&
           itfx_cash(itfx_day("2026-11-20"), 4530, LEDGER_OUT, LEDGER_KIND_EXPENSE, "Lemon Stall") == 1;
}

static void check_cases(ctest_t *test, const arg_case_t *cases, size_t count) {
    size_t position;
    for (position = 0; position < count; position++) {
        uint32_t before = itfx_submits();
        CHECK_EQ_STR(test, itfx_error(cases[position].tool, cases[position].arguments), cases[position].expected);
        CHECK_EQ_U64(test, itfx_submits(), before);
    }
}

static void t_file_and_waiting_arguments_fail_in_schema_order(ctest_t *test) {
    CHECK(test, opened());
    check_cases(test, file_cases, sizeof file_cases / sizeof file_cases[0]);
}

static void t_reading_arguments_fail_in_schema_order(ctest_t *test) {
    CHECK(test, opened());
    check_cases(test, reading_cases, sizeof reading_cases / sizeof reading_cases[0]);
}

static void t_the_other_tools_fail_in_schema_order(ctest_t *test) {
    CHECK(test, opened());
    check_cases(test, people_cases, sizeof people_cases / sizeof people_cases[0]);
}

static void t_each_amount_rule_is_checked(ctest_t *test) {
    static const char *const bad[] = {"1.234", "\"1\"", "1e2", "1000000.01", "-1000000.01", "-0.001", "true"};
    char arguments[128], expected[160];
    size_t position;
    CHECK(test, opened());
    for (position = 0; position < sizeof bad / sizeof bad[0]; position++) {
        strcpy(arguments, "{\"invoice_id\":1,\"outcome\":\"read\",\"net\":");
        strcat(arguments, bad[position]);
        strcat(arguments, "}");
        strcpy(expected, "net");
        strcat(expected, amount_error);
        CHECK_EQ_STR(test, itfx_error("submit_invoice_reading", arguments), expected);
    }
    CHECK(test, itfx_starts(itfx_ok("submit_invoice_reading",
                                    "{\"invoice_id\":1,\"outcome\":\"read\",\"net\":-1000000}"),
                         "Recorded"));
}

static void t_unknown_names_are_cut_on_a_character_boundary(ctest_t *test) {
    char arguments[128], expected[128];
    CHECK(test, opened());
    strcpy(arguments, "{\"");
    memset(arguments + 2, 'a', 63);
    strcpy(arguments + 65, "\xD0\x96\xD0\x96\":1}");
    strcpy(expected, "unknown argument: ");
    memset(expected + 18, 'a', 63);
    strcpy(expected + 81, ".\n");
    CHECK_EQ_STR(test, itfx_error("get_invoice", arguments), expected);
}

static void t_unbound_tools_answer_not_available_after_the_argument_checks(ctest_t *test) {
    CHECK(test, opened());
    CHECK(test, !itfx_bind_without(INVOICES_SLICE));
    CHECK_EQ_STR(test, itfx_error("list_invoices", "{}"), "the invoice list is not available.\n");
    CHECK_EQ_STR(test, itfx_error("list_invoices", "{\"status\":\"x\"}"), "status: give unpaid, paid, all or "
                                                                          "problems.\n");
    CHECK_EQ_STR(test, itfx_error("get_invoice", "{\"invoice_id\":5}"), "the invoice list is not available.\n");
    CHECK_EQ_STR(test, itfx_error("mark_not_an_invoice", "{\"invoice_id\":5,\"reason\":\"r\"}"),
                 "the invoice list is not available.\n");
    CHECK_EQ_STR(test, itfx_error("link_invoice_payment", "{\"invoice_id\":5,\"cash_entry_id\":9}"),
                 "the invoice list is not available.\n");
    CHECK_EQ_STR(test, itfx_error("list_invoice_files_to_read", NULL), "the invoice list is not available.\n");
}

CTEST_SUITE("invtool_args",
            {"file_and_waiting_arguments_fail_in_schema_order", t_file_and_waiting_arguments_fail_in_schema_order},
            {"reading_arguments_fail_in_schema_order", t_reading_arguments_fail_in_schema_order},
            {"the_other_tools_fail_in_schema_order", t_the_other_tools_fail_in_schema_order},
            {"each_amount_rule_is_checked", t_each_amount_rule_is_checked},
            {"unknown_names_are_cut_on_a_character_boundary", t_unknown_names_are_cut_on_a_character_boundary},
            {"unbound_tools_answer_not_available_after_the_argument_checks",
             t_unbound_tools_answer_not_available_after_the_argument_checks})
