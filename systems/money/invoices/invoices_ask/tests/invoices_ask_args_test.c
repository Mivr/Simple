#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/invoices/invoices_ask/tests/invoices_ask_bench.h"

typedef struct arg_case {
    uint16_t tool;
    const char *arguments;
    const char *expected;
} arg_case;

static const char amount_error[] =
    ": give an amount from -1000000 to 1000000 with at most two decimals, for example 437.38.\n";

static const arg_case file_cases[] = {
    {INVOICES_ASK_SUBMIT_FILE, "[]", NULL},
    {INVOICES_ASK_SUBMIT_FILE, "{\"action\":\"submit_file\"}", "unknown argument: action.\n"},
    {INVOICES_ASK_SUBMIT_FILE, "{\"path\":\"\\n\"}", "drive_file_id: required.\n"},
    {INVOICES_ASK_SUBMIT_FILE, "{\"drive_file_id\":\"a b\"}",
     "drive_file_id: give the Drive file id: 1 to 64 letters, digits, - or _.\n"},
    {INVOICES_ASK_SUBMIT_FILE, "{\"drive_file_id\":\"\"}",
     "drive_file_id: give the Drive file id: 1 to 64 letters, digits, - or _.\n"},
    {INVOICES_ASK_SUBMIT_FILE, "{\"drive_file_id\":\"A-_9\"}", "path: required.\n"},
    {INVOICES_ASK_SUBMIT_FILE, "{\"drive_file_id\":\"A\",\"path\":\"a\\nb\"}",
     "path: give 1 to 255 bytes of text without line breaks.\n"},
    {INVOICES_ASK_SUBMIT_FILE, "{\"drive_file_id\":\"A\",\"path\":\"p\"}", "md5: required.\n"},
    {INVOICES_ASK_SUBMIT_FILE, "{\"drive_file_id\":\"A\",\"path\":\"p\",\"md5\":\"0123\"}",
     "md5: give the file's MD5 checksum as 32 hexadecimal digits.\n"},
    {INVOICES_ASK_SUBMIT_FILE, "{\"drive_file_id\":\"A\",\"path\":\"p\",\"md5\":\"0123456789abcdef0123456789ABCDEG\"}",
     "md5: give the file's MD5 checksum as 32 hexadecimal digits.\n"},
    {INVOICES_ASK_SUBMIT_FILE, "{\"drive_file_id\":\"A\",\"path\":\"p\",\"md5\":\"0123456789abcdef0123456789ABCDEF\"}",
     "size_bytes: required.\n"},
    {INVOICES_ASK_SUBMIT_FILE,
     "{\"drive_file_id\":\"A\",\"path\":\"p\",\"md5\":\"0123456789abcdef0123456789ABCDEF\",\"size_bytes\":0}",
     "size_bytes: give a whole number from 1 to 4294967295.\n"},
    {INVOICES_ASK_SUBMIT_FILE,
     "{\"drive_file_id\":\"A\",\"path\":\"p\",\"md5\":\"0123456789abcdef0123456789ABCDEF\",\"size_bytes\":4294967296}",
     "size_bytes: give a whole number from 1 to 4294967295.\n"},
    {INVOICES_ASK_SUBMIT_FILE,
     "{\"drive_file_id\":\"A\",\"path\":\"p\",\"md5\":\"0123456789abcdef0123456789ABCDEF\",\"size_bytes\":\"5\"}",
     "size_bytes: give a whole number from 1 to 4294967295.\n"},
    {INVOICES_ASK_SUBMIT_FILE,
     "{\"drive_file_id\":\"A\",\"path\":\"p\",\"md5\":\"0123456789abcdef0123456789ABCDEF\",\"size_bytes\":5}",
     "mime_type: required.\n"},
    {INVOICES_ASK_SUBMIT_FILE,
     "{\"drive_file_id\":\"A\",\"path\":\"p\",\"md5\":\"0123456789abcdef0123456789ABCDEF\",\"size_bytes\":5,"
     "\"mime_type\":7}",
     "mime_type: give the MIME type as text, at most 255 bytes.\n"},
    {INVOICES_ASK_SUBMIT_FILE,
     "{\"drive_file_id\":\"A\",\"path\":\"p\",\"md5\":\"0123456789abcdef0123456789ABCDEF\",\"size_bytes\":5,"
     "\"mime_type\":\"\",\"modified_utc_s\":4102444800}",
     "modified_utc_s: give Unix seconds from 0 to 4102444799.\n"},
    {INVOICES_ASK_SUBMIT_FILE,
     "{\"drive_file_id\":\"A\",\"path\":\"p\",\"md5\":\"0123456789abcdef0123456789ABCDEF\",\"size_bytes\":5,"
     "\"mime_type\":\"\",\"modified_utc_s\":-1}",
     "modified_utc_s: give Unix seconds from 0 to 4102444799.\n"},
    {INVOICES_ASK_LIST_FILES, "{\"include_unreadable\":\"yes\"}", "include_unreadable: give true or false.\n"},
    {INVOICES_ASK_LIST_FILES, "{\"offset\":8193}", "offset: give a whole number from 0 to 8192.\n"},
    {INVOICES_ASK_LIST_FILES, "{\"offset\":-1}", "offset: give a whole number from 0 to 8192.\n"},
};

static const arg_case reading_cases[] = {
    {INVOICES_ASK_SUBMIT_READING, "{}", "invoice_id: required.\n"},
    {INVOICES_ASK_SUBMIT_READING, "{\"invoice_id\":0}", "invoice_id: give a whole number from 1 to 8192.\n"},
    {INVOICES_ASK_SUBMIT_READING, "{\"invoice_id\":8193}", "invoice_id: give a whole number from 1 to 8192.\n"},
    {INVOICES_ASK_SUBMIT_READING, "{\"invoice_id\":1.0}", "invoice_id: give a whole number from 1 to 8192.\n"},
    {INVOICES_ASK_SUBMIT_READING, "{\"invoice_id\":99}", "invoice_id: no invoice 99.\n"},
    {INVOICES_ASK_SUBMIT_READING, "{\"invoice_id\":1}", "outcome: required.\n"},
    {INVOICES_ASK_SUBMIT_READING, "{\"invoice_id\":1,\"outcome\":\"new\"}",
     "outcome: give read, unreadable, not_an_invoice or skipped.\n"},
    {INVOICES_ASK_SUBMIT_READING, "{\"invoice_id\":1,\"outcome\":\"unreadable\"}",
     "reason: required unless outcome is read.\n"},
    {INVOICES_ASK_SUBMIT_READING, "{\"invoice_id\":1,\"outcome\":\"read\",\"reason\":\"\"}",
     "reason: give 1 to 160 bytes of text without line breaks.\n"},
    {INVOICES_ASK_SUBMIT_READING, "{\"invoice_id\":1,\"outcome\":\"skipped\",\"reason\":\"r\",\"gross\":1}",
     "gross: give reading fields only with outcome read.\n"},
    {INVOICES_ASK_SUBMIT_READING, "{\"invoice_id\":1,\"outcome\":\"skipped\",\"reason\":\"r\",\"confidence\":{}}",
     "confidence: give reading fields only with outcome read.\n"},
    {INVOICES_ASK_SUBMIT_READING, "{\"invoice_id\":1,\"outcome\":\"skipped\",\"reason\":\"r\",\"needs_review\":[]}",
     "needs_review: give reading fields only with outcome read.\n"},
    {INVOICES_ASK_SUBMIT_READING, "{\"invoice_id\":1,\"outcome\":\"read\",\"supplier_name\":\"\"}",
     "supplier_name: give 1 to 120 bytes of text without line breaks.\n"},
    {INVOICES_ASK_SUBMIT_READING, "{\"invoice_id\":1,\"outcome\":\"read\",\"supplier_eik\":\"12345\"}",
     "supplier_eik: give 9 or 13 digits.\n"},
    {INVOICES_ASK_SUBMIT_READING, "{\"invoice_id\":1,\"outcome\":\"read\",\"supplier_vat_number\":\"B1234\"}",
     "supplier_vat_number: give 4 to 14 letters and digits starting with two letters, for example BG204123454.\n"},
    {INVOICES_ASK_SUBMIT_READING, "{\"invoice_id\":1,\"outcome\":\"read\",\"iban\":\"BGXX\"}",
     "iban: give 15 to 34 letters and digits starting with a country code and two digits; spaces are removed.\n"},
    {INVOICES_ASK_SUBMIT_READING, "{\"invoice_id\":1,\"outcome\":\"read\",\"bic\":\"XMP1BGSF\"}",
     "bic: give 8 or 11 letters and digits starting with four letters.\n"},
    {INVOICES_ASK_SUBMIT_READING,
     "{\"invoice_id\":1,\"outcome\":\"read\",\"invoice_number\":\"012345678901234567890123456789012\"}",
     "invoice_number: give 1 to 32 bytes of text without line breaks.\n"},
    {INVOICES_ASK_SUBMIT_READING, "{\"invoice_id\":1,\"outcome\":\"read\",\"tax_event_date\":\"1999-12-31\"}",
     "tax_event_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.\n"},
    {INVOICES_ASK_SUBMIT_READING, "{\"invoice_id\":1,\"outcome\":\"read\",\"payment_method\":\"wire\"}",
     "payment_method: give bank_transfer, card, cash or other.\n"},
    {INVOICES_ASK_SUBMIT_READING, "{\"invoice_id\":1,\"outcome\":\"read\",\"document_kind\":\"bill\"}",
     "document_kind: give invoice, credit_note, debit_note or proforma.\n"},
    {INVOICES_ASK_SUBMIT_READING, "{\"invoice_id\":1,\"outcome\":\"read\",\"currency\":\"eur\"}",
     "currency: give one of EUR, BGN, USD, GBP, CHF, RON, PLN, CZK, HUF, SEK, DKK, NOK, TRY.\n"},
    {INVOICES_ASK_SUBMIT_READING, "{\"invoice_id\":1,\"outcome\":\"read\",\"paid_on_document\":1}",
     "paid_on_document: give true or false.\n"},
    {INVOICES_ASK_SUBMIT_READING, "{\"invoice_id\":1,\"outcome\":\"read\",\"confidence\":[]}",
     "confidence: give an object from reading field names to whole numbers from 0 to 100.\n"},
    {INVOICES_ASK_SUBMIT_READING, "{\"invoice_id\":1,\"outcome\":\"read\",\"confidence\":{\"path\":1}}",
     "confidence: path is not a reading field.\n"},
    {INVOICES_ASK_SUBMIT_READING, "{\"invoice_id\":1,\"outcome\":\"read\",\"confidence\":{\"net\":101}}",
     "confidence: give an object from reading field names to whole numbers from 0 to 100.\n"},
    {INVOICES_ASK_SUBMIT_READING, "{\"invoice_id\":1,\"outcome\":\"read\",\"needs_review\":\"iban\"}",
     "needs_review: give an array of reading field names.\n"},
    {INVOICES_ASK_SUBMIT_READING, "{\"invoice_id\":1,\"outcome\":\"read\",\"needs_review\":[\"iban\",3]}",
     "needs_review: give an array of reading field names.\n"},
    {INVOICES_ASK_SUBMIT_READING, "{\"invoice_id\":1,\"outcome\":\"read\",\"needs_review\":[\"ibans\"]}",
     "needs_review: ibans is not a reading field.\n"},
    {INVOICES_ASK_SUBMIT_READING, "{\"invoice_id\":1,\"outcome\":\"read\",\"extractors\":\"claude\"}",
     "extractors: give local or local_and_claude.\n"},
};

static const arg_case other_cases[] = {
    {INVOICES_ASK_LIST, "{\"status\":\"open\"}", "status: give unpaid, paid, all or problems.\n"},
    {INVOICES_ASK_LIST, "{\"from_date\":\"2026-02-30\"}",
     "from_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.\n"},
    {INVOICES_ASK_LIST, "{\"from_date\":\"2026-02-03\",\"to_date\":\"2026-02-02\"}",
     "to_date: must not be before from_date.\n"},
    {INVOICES_ASK_LIST, "{\"supplier\":\"\"}", "supplier: give 1 to 120 bytes: the EIK, or part of the name.\n"},
    {INVOICES_ASK_LIST, "{\"offset\":1.5}", "offset: give a whole number from 0 to 8192.\n"},
    {INVOICES_ASK_GET, "{}", "give either invoice_id or md5.\n"},
    {INVOICES_ASK_GET, "{\"invoice_id\":1,\"md5\":\"0123456789abcdef0123456789abcdef\"}",
     "give either invoice_id or md5.\n"},
    {INVOICES_ASK_GET, "{\"md5\":7}", "md5: give the file's MD5 checksum as 32 hexadecimal digits.\n"},
    {INVOICES_ASK_GET, "{\"invoice_id\":2}", "invoice_id: no invoice 2.\n"},
    {INVOICES_ASK_CORRECT, "{\"iban\":\"\"}", "invoice_id: required.\n"},
    {INVOICES_ASK_CORRECT, "{\"invoice_id\":1}", "give at least one field to correct.\n"},
    {INVOICES_ASK_CORRECT, "{\"invoice_id\":1,\"currency\":\"\"}",
     "currency: give one of EUR, BGN, USD, GBP, CHF, RON, PLN, CZK, HUF, SEK, DKK, NOK, TRY.\n"},
    {INVOICES_ASK_LINK, "{\"invoice_id\":1}", "give either cash_entry_id or paid_elsewhere.\n"},
    {INVOICES_ASK_LINK, "{\"invoice_id\":1,\"cash_entry_id\":1,\"paid_elsewhere\":\"card\"}",
     "give either cash_entry_id or paid_elsewhere.\n"},
    {INVOICES_ASK_LINK, "{\"invoice_id\":1,\"cash_entry_id\":6145}", "cash_entry_id: give a whole number from 1 to 6144.\n"},
    {INVOICES_ASK_LINK, "{\"invoice_id\":1,\"cash_entry_id\":77}", "cash_entry_id: no entry 77 in the cash ledger.\n"},
    {INVOICES_ASK_LINK, "{\"invoice_id\":1,\"paid_elsewhere\":\"\"}",
     "paid_elsewhere: give 1 to 160 bytes of text without line breaks.\n"},
    {INVOICES_ASK_UNLINK, "{}", "invoice_id: required.\n"},
    {INVOICES_ASK_UNLINK, "{\"invoice_id\":1,\"note\":\"x\"}", "unknown argument: note.\n"},
    {INVOICES_ASK_MARK, "{\"invoice_id\":1}", "reason: required.\n"},
    {INVOICES_ASK_MARK, "{\"reason\":\"x\"}", "invoice_id: required.\n"},
};

static bool opened(void) {
    if (!ask_bench_start()) return false;
    ask_bench_invoices_held(1);
    ask_bench_entries_held(1);
    return true;
}

static void check_cases(ctest_t *test, const arg_case *cases, size_t count) {
    for (size_t position = 0; position < count; position++) {
        const arg_case *row = &cases[position];
        if (row->expected == NULL) {
            CHECK(test, invoices_ask_bench_broken(row->tool, row->arguments));
            continue;
        }
        CHECK(test, invoices_ask_bench_refused(row->tool, row->arguments, row->expected));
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
    check_cases(test, other_cases, sizeof other_cases / sizeof other_cases[0]);
}

static void t_each_amount_rule_is_checked(ctest_t *test) {
    static const char *const bad[] = {"1.234", "\"1\"", "1e2", "1000000.01", "-1000000.01", "-0.001", "true"};
    char arguments[128];
    char expected[160];
    CHECK(test, opened());
    for (size_t position = 0; position < sizeof bad / sizeof bad[0]; position++) {
        strcpy(arguments, "{\"invoice_id\":1,\"outcome\":\"read\",\"net\":");
        strcat(arguments, bad[position]);
        strcat(arguments, "}");
        strcpy(expected, "net");
        strcat(expected, amount_error);
        CHECK(test, invoices_ask_bench_refused(INVOICES_ASK_SUBMIT_READING, arguments, expected));
    }
    CHECK_EQ_I64(test, invoices_ask_bench_ask(INVOICES_ASK_SUBMIT_READING, "{\"invoice_id\":1,\"outcome\":\"read\",\"net\":-1000000}"),
                 EVTEST_OK);
    CHECK_EQ_U64(test, invoices_ask_bench_outputs(), 1);
}

static void t_unknown_names_are_cut_on_a_character_boundary(ctest_t *test) {
    char arguments[128];
    char expected[128];
    CHECK(test, opened());
    strcpy(arguments, "{\"");
    memset(arguments + 2, 'a', 63);
    strcpy(arguments + 65, "\xD0\x96\xD0\x96\":1}");
    strcpy(expected, "unknown argument: ");
    memset(expected + 18, 'a', 63);
    strcpy(expected + 81, ".\n");
    CHECK(test, invoices_ask_bench_refused(INVOICES_ASK_GET, arguments, expected));
}

CTEST_SUITE("invoices_ask_args",
            {"file_and_waiting_arguments_fail_in_schema_order", t_file_and_waiting_arguments_fail_in_schema_order},
            {"reading_arguments_fail_in_schema_order", t_reading_arguments_fail_in_schema_order},
            {"the_other_tools_fail_in_schema_order", t_the_other_tools_fail_in_schema_order},
            {"each_amount_rule_is_checked", t_each_amount_rule_is_checked},
            {"unknown_names_are_cut_on_a_character_boundary", t_unknown_names_are_cut_on_a_character_boundary})
