#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/invoices/invtool/tests/itfx.h"

enum { ARGS_CAP = 2048, EXPECTED_CAP = 8192 };

static const char file_args[] =
    "{\"drive_file_id\":\"1Exmpl0Fi1e0000000000000000000A01\",\"path\":\"inbox/scan_20261203_101500.pdf\","
    "\"md5\":\"fd48da544e5a7e0b8d565c56f35ff65d\",\"size_bytes\":218344,\"mime_type\":\"application/pdf\","
    "\"modified_utc_s\":1796292900}";
static const char copy_args[] =
    "{\"drive_file_id\":\"1Exmpl0Fi1e0000000000000000000B02\",\"path\":\"2026/2026-12/purchases/"
    "scan_20261203_101500.pdf\",\"md5\":\"fd48da544e5a7e0b8d565c56f35ff65d\",\"size_bytes\":218344,"
    "\"mime_type\":\"application/pdf\",\"modified_utc_s\":1796292900}";
static const char line_412_file[] =
    "invoice 412 | found 2026-12-03 10:17 | waiting to be read | pdf | 218344 bytes | md5 "
    "fd48da544e5a7e0b8d565c56f35ff65d | Drive file 1Exmpl0Fi1e0000000000000000000A01 | "
    "inbox/scan_20261203_101500.pdf\n";
static const char reading_args[] =
    "{\"invoice_id\":412,\"outcome\":\"read\",\"supplier_name\":\"Примерна Търговия ООД\","
    "\"supplier_eik\":\"204123454\",\"supplier_vat_number\":\"BG204123454\",\"iban\":\"BG31 XMPL 9661 1012 3456 78\","
    "\"bic\":\"XMPLBGSF\",\"invoice_number\":\"0000004711\",\"issue_date\":\"2026-12-02\",\"tax_event_date\":"
    "\"2026-12-02\",\"due_date\":\"2026-12-16\",\"net\":364.48,\"vat\":72.9,\"gross\":437.38,\"currency\":\"EUR\","
    "\"payment_method\":\"bank_transfer\",\"document_kind\":\"invoice\",\"paid_on_document\":false,\"confidence\":"
    "{\"supplier_name\":96,\"supplier_eik\":99,\"supplier_vat_number\":99,\"iban\":84,\"bic\":97,\"invoice_number\":"
    "99,\"issue_date\":98,\"tax_event_date\":95,\"due_date\":93,\"net\":97,\"vat\":97,\"gross\":99,\"currency\":99,"
    "\"payment_method\":92,\"document_kind\":99,\"paid_on_document\":90},\"needs_review\":[\"iban\"],"
    "\"extractors\":\"local_and_claude\"}";
static const char lemon_args[] =
    "{\"invoice_id\":380,\"outcome\":\"read\",\"supplier_name\":\"Lemon Stall EOOD\",\"supplier_eik\":\"175032867\","
    "\"invoice_number\":\"81\",\"issue_date\":\"2026-11-20\",\"tax_event_date\":\"2026-11-20\",\"net\":37.75,"
    "\"vat\":7.55,\"gross\":45.30,\"currency\":\"EUR\",\"payment_method\":\"cash\",\"document_kind\":\"invoice\","
    "\"paid_on_document\":false,\"confidence\":{\"supplier_name\":93,\"supplier_eik\":97,\"invoice_number\":95,"
    "\"issue_date\":98,\"tax_event_date\":98,\"net\":96,\"vat\":96,\"gross\":99,\"currency\":99,\"payment_method\":94,"
    "\"document_kind\":99,\"paid_on_document\":91}}";
static const char second_args[] =
    "{\"invoice_id\":431,\"outcome\":\"read\",\"supplier_name\":\"Примерна Търговия ООД\","
    "\"supplier_eik\":\"204123454\",\"iban\":\"BG31XMPL96611012345678\",\"invoice_number\":\"0000004790\","
    "\"issue_date\":\"2026-12-09\",\"due_date\":\"2026-12-23\",\"net\":737.43,\"vat\":147.48,\"gross\":884.91,"
    "\"currency\":\"EUR\",\"payment_method\":\"bank_transfer\"}";
static const char scan_args[] =
    "{\"drive_file_id\":\"1Exmpl0Fi1e0000000000000000000D04\",\"path\":\"inbox/scan_20261205_091000.pdf\","
    "\"md5\":\"c7382ce3941a33090ca32cf0dfe4ce2e\",\"size_bytes\":230117,\"mime_type\":\"application/pdf\"}";
static const char line_380[] =
    "invoice 380 | 2026-11-20 | Lemon Stall EOOD | EIK 175032867 | no 81 | 45.30 EUR | due 2026-12-04 (none "
    "printed) (16 days overdue) | cash | IBAN none | unpaid\n";

static char g_args[ARGS_CAP];
static char g_expected[EXPECTED_CAP];

static bool lemon_file(void) {
    int written = snprintf(g_args, sizeof g_args,
                           "{\"drive_file_id\":\"1Exmpl0Fi1e0000000000000000000C03\",\"path\":\"2026/2026-11/"
                           "purchases/scan_20261120_163000.pdf\",\"md5\":\"7eb7234657a05fb5e19cd82c552d9a45\","
                           "\"size_bytes\":95211,\"mime_type\":\"application/pdf\",\"modified_utc_s\":%lld}",
                           (long long)itfx_local("2026-11-20", 16, 31));
    return written > 0 && (size_t)written < sizeof g_args && itfx_file(g_args) == 380;
}

static bool first_part(void) {
    if (!itfx_open(itfx_local("2026-12-01", 8, 0)) || !itfx_fillers(379) || !lemon_file()) return false;
    if (!itfx_starts(itfx_ok("submit_invoice_reading", lemon_args), "Recorded")) return false;
    return itfx_fillers(31) && itfx_ctx()->invoices->n_records == 411;
}

static bool second_part(void) {
    uint32_t request;
    itfx_set_now(itfx_local("2026-12-03", 10, 20));
    if (!itfx_starts(itfx_ok("submit_invoice_reading", reading_args), "Recorded")) return false;
    if (!itfx_fillers(19) || !itfx_starts(itfx_ok("submit_invoice_reading", second_args), "Recorded")) return false;
    if (!itfx_requests(6)) return false;
    request = itfx_request(88491, itfx_day("2026-12-23"));
    if (request != 7 || !itfx_link(431, INVOICES_PAID_BY_REQUEST, request) || !itfx_fillers(1)) return false;
    itfx_set_now(itfx_local("2026-12-05", 9, 12));
    if (itfx_file(scan_args) != 433 || !itfx_cash_fillers(511)) return false;
    return itfx_cash(itfx_day("2026-11-20"), 4530, LEDGER_OUT, LEDGER_KIND_EXPENSE, "Lemon Stall") == 512;
}

static bool story_until_412(void) {
    if (!first_part()) return false;
    itfx_set_now(itfx_local("2026-12-03", 10, 17));
    return itfx_starts(itfx_ok("submit_invoice_file", file_args), "Added invoice 412");
}

static bool story(void) {
    if (!story_until_412() || !second_part()) return false;
    itfx_set_now(itfx_local("2026-12-20", 9, 0));
    return itfx_starts(itfx_ok("correct_invoice", "{\"invoice_id\":412,\"iban\":\"BG31XMPL96611012345678\"}"),
                       "Corrected invoice 412: iban.");
}

static void t_the_submit_file_examples_are_exact(ctest_t *test) {
    CHECK(test, first_part());
    itfx_set_now(itfx_local("2026-12-03", 10, 17));
    strcpy(g_expected, "Added invoice 412: waiting to be read.\n");
    strcat(g_expected, line_412_file);
    CHECK_EQ_STR(test, itfx_ok("submit_invoice_file", file_args), g_expected);
    strcpy(g_expected, "Already known: invoice 412 has the same content; nothing added.\n");
    strcat(g_expected, line_412_file);
    strcat(g_expected, "This copy (Drive file 1Exmpl0Fi1e0000000000000000000B02, "
                       "2026/2026-12/purchases/scan_20261203_101500.pdf) is not recorded.\n");
    CHECK_EQ_STR(test, itfx_ok("submit_invoice_file", copy_args), g_expected);
}

static void t_the_reading_example_is_exact(ctest_t *test) {
    CHECK(test, story_until_412());
    itfx_set_now(itfx_local("2026-12-03", 10, 20));
    strcpy(g_expected, "Recorded the reading of invoice 412: read.\n");
    strcat(g_expected, "invoice 412 | 2026-12-02 | Примерна Търговия ООД | EIK 204123454 | no 0000004711 | 437.38 EUR "
                       "| due 2026-12-16 | bank_transfer | IBAN BG31XMPL96611012345678 | unpaid | check: iban\n");
    strcat(g_expected, "Check: the reader asks a person to check iban; correct_invoice with the right value (also "
                       "the same value) clears this.\n");
    CHECK_EQ_STR(test, itfx_ok("submit_invoice_reading", reading_args), g_expected);
}

static void t_the_list_example_is_exact(ctest_t *test) {
    CHECK(test, story());
    strcpy(g_expected, "3 unpaid invoices.\n");
    strcat(g_expected, line_380);
    strcat(g_expected, "invoice 412 | 2026-12-02 | Примерна Търговия ООД | EIK 204123454 | no 0000004711 | 437.38 EUR "
                       "| due 2026-12-16 (4 days overdue) | bank_transfer | IBAN BG31XMPL96611012345678 | unpaid\n");
    strcat(g_expected, "invoice 431 | 2026-12-09 | Примерна Търговия ООД | EIK 204123454 | no 0000004790 | 884.91 EUR "
                       "| due 2026-12-23 | bank_transfer | IBAN BG31XMPL96611012345678 | payment requested (request "
                       "7)\n");
    strcat(g_expected, "To pay, by supplier and IBAN (2 groups):\n");
    strcat(g_expected, "Lemon Stall EOOD | EIK 175032867 | IBAN none | 1 invoice | 45.30 EUR\n");
    strcat(g_expected, "Примерна Търговия ООД | EIK 204123454 | IBAN BG31XMPL96611012345678 | 2 invoices | 1322.29 "
                       "EUR | 1 payment requested\n");
    strcat(g_expected, "Total unpaid: 1367.59 EUR in 3 invoices.\n");
    CHECK_EQ_STR(test, itfx_ok("list_invoices", "{}"), g_expected);
}

static void t_the_get_example_is_exact(ctest_t *test) {
    CHECK(test, story());
    strcpy(g_expected, "Invoice 380: read; unpaid, due 2026-12-04 (none printed) (16 days overdue).\n");
    strcat(g_expected, "File: 2026/2026-11/purchases/scan_20261120_163000.pdf | Drive file "
                       "1Exmpl0Fi1e0000000000000000000C03 (https://drive.google.com/file/d/"
                       "1Exmpl0Fi1e0000000000000000000C03/view) | pdf | 95211 bytes | md5 "
                       "7eb7234657a05fb5e19cd82c552d9a45 | modified 2026-11-20 16:31 | found 2026-12-01 08:00\n");
    strcat(g_expected, "supplier_name: Lemon Stall EOOD (confidence 93%)\nsupplier_eik: 175032867 (confidence 97%)\n"
                       "supplier_vat_number: not read\niban: not read\nbic: not read\n"
                       "invoice_number: 81 (confidence 95%)\nissue_date: 2026-11-20 (confidence 98%)\n"
                       "tax_event_date: 2026-11-20 (confidence 98%)\ndue_date: not read\n"
                       "net: 37.75 EUR (confidence 96%)\nvat: 7.55 EUR (confidence 96%)\n"
                       "gross: 45.30 EUR (confidence 99%)\ncurrency: EUR (confidence 99%)\n"
                       "payment_method: cash (confidence 94%)\ndocument_kind: invoice (confidence 99%)\n"
                       "paid_on_document: no (confidence 91%)\nRead by local models.\n");
    strcat(g_expected, "Possible cash entries: entry 512 (out 45.30 EUR on 2026-11-20, Lemon Stall)\n");
    CHECK_EQ_STR(test, itfx_ok("get_invoice", "{\"invoice_id\":380}"), g_expected);
}

static void t_the_link_and_unlink_examples_are_exact(ctest_t *test) {
    CHECK(test, story());
    strcpy(g_expected, "Linked invoice 380 to cash entry 512: paid in cash.\n");
    strcat(g_expected, "invoice 380 | 2026-11-20 | Lemon Stall EOOD | EIK 175032867 | no 81 | 45.30 EUR | due "
                       "2026-12-04 (none printed) | cash | IBAN none | paid in cash (cash entry 512)\n");
    strcat(g_expected, "Cash entry 512: out 45.30 EUR on 2026-11-20 | Lemon Stall; it pays invoices 380.\n");
    CHECK_EQ_STR(test, itfx_ok("link_invoice_payment", "{\"invoice_id\":380,\"cash_entry_id\":512}"), g_expected);
    strcpy(g_expected, "Unlinked invoice 380; it was paid in cash (cash entry 512).\n");
    strcat(g_expected, line_380);
    CHECK_EQ_STR(test, itfx_ok("unlink_invoice_payment", "{\"invoice_id\":380}"), g_expected);
}

static void t_the_correct_example_is_exact(ctest_t *test) {
    CHECK(test, story());
    strcpy(g_expected, "Corrected invoice 412: iban.\n");
    strcat(g_expected, "invoice 412 | 2026-12-02 | Примерна Търговия ООД | EIK 204123454 | no 0000004711 | 437.38 EUR "
                       "| due 2026-12-16 (4 days overdue) | bank_transfer | IBAN BG70XMPL96611087654321 | unpaid\n");
    CHECK_EQ_STR(test, itfx_ok("correct_invoice", "{\"invoice_id\":412,\"iban\":\"BG70XMPL96611087654321\"}"),
                 g_expected);
}

static void t_the_mark_example_is_exact(ctest_t *test) {
    CHECK(test, story());
    itfx_set_now(itfx_local("2026-12-20", 9, 5));
    itfx_set_caller(ITFX_ANA);
    strcpy(g_expected, "Marked invoice 433 as not an invoice.\n");
    strcat(g_expected, "invoice 433 | found 2026-12-05 09:12 | not an invoice, marked by Ana Petrova 2026-12-20 09:05: "
                       "second scan of invoice 412 | pdf | 230117 bytes | md5 c7382ce3941a33090ca32cf0dfe4ce2e | "
                       "Drive file 1Exmpl0Fi1e0000000000000000000D04 | inbox/scan_20261205_091000.pdf\n");
    CHECK_EQ_STR(test, itfx_ok("mark_not_an_invoice", "{\"invoice_id\":433,\"reason\":\"second scan of invoice 412\"}"),
                 g_expected);
}

CTEST_SUITE("invtool_examples", {"the_submit_file_examples_are_exact", t_the_submit_file_examples_are_exact},
            {"the_reading_example_is_exact", t_the_reading_example_is_exact},
            {"the_list_example_is_exact", t_the_list_example_is_exact},
            {"the_get_example_is_exact", t_the_get_example_is_exact},
            {"the_link_and_unlink_examples_are_exact", t_the_link_and_unlink_examples_are_exact},
            {"the_correct_example_is_exact", t_the_correct_example_is_exact},
            {"the_mark_example_is_exact", t_the_mark_example_is_exact})
