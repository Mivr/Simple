#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/invoices/view_list/tests/view_list_bench.h"

enum { EXPECTED_CAP = 8192 };

static const char supplier_line[] =
    "\xD0\x9F\xD1\x80\xD0\xB8\xD0\xBC\xD0\xB5\xD1\x80\xD0\xBD\xD0\xB0 \xD0\xA2\xD1\x8A\xD1\x80\xD0\xB3\xD0\xBE\xD0\xB2\xD0\xB8\xD1\x8F "
    "\xD0\x9E\xD0\x9E\xD0\x94";

static const char line_380[] =
    "invoice 380 | 2026-11-20 | Lemon Stall EOOD | EIK 175032867 | no 81 | 45.30 EUR | due 2026-12-04 (none printed) (16 days "
    "overdue) | cash | IBAN none | unpaid\n";

static char expected[EXPECTED_CAP];

static void add(const char *part) {
    strcat(expected, part);
}

static void t_the_list_example_is_exact(ctest_t *test) {
    invoices_answered_list answered = vlb_list(INVOICES_LIST_UNPAID, NULL, NULL, 0);
    CHECK(test, vlb_reset() && vlb_story());
    strcpy(expected, "3 unpaid invoices.\n");
    add(line_380);
    add("invoice 412 | 2026-12-02 | ");
    add(supplier_line);
    add(" | EIK 204123454 | no 0000004711 | 437.38 EUR | due 2026-12-16 (4 days overdue) | bank_transfer | IBAN "
        "BG31XMPL96611012345678 | unpaid\n");
    add("invoice 431 | 2026-12-09 | ");
    add(supplier_line);
    add(" | EIK 204123454 | no 0000004790 | 884.91 EUR | due 2026-12-23 | bank_transfer | IBAN BG31XMPL96611012345678 | payment "
        "requested (request 7)\n");
    add("To pay, by supplier and IBAN (2 groups):\nLemon Stall EOOD | EIK 175032867 | IBAN none | 1 invoice | 45.30 EUR\n");
    add(supplier_line);
    add(" | EIK 204123454 | IBAN BG31XMPL96611012345678 | 2 invoices | 1322.29 EUR | 1 payment requested\n");
    add("Total unpaid: 1367.59 EUR in 3 invoices.\n");
    CHECK_EQ_STR(test, vlb_listed(&answered, ""), expected);
}

static void t_the_get_example_is_exact(ctest_t *test) {
    invoices_answered_list answered = vlb_get_invoice(380);
    CHECK(test, vlb_reset() && vlb_story());
    strcpy(expected, "Invoice 380: read; unpaid, due 2026-12-04 (none printed) (16 days overdue).\n");
    add("File: 2026/2026-11/purchases/scan_20261120_163000.pdf | Drive file 1Exmpl0Fi1e0000000000000000000C03 "
        "(https://drive.google.com/file/d/1Exmpl0Fi1e0000000000000000000C03/view) | pdf | 95211 bytes | md5 "
        "7eb7234657a05fb5e19cd82c552d9a45 | modified 2026-11-20 16:31 | found 2026-12-01 08:00\n");
    add("supplier_name: Lemon Stall EOOD (confidence 93%)\nsupplier_eik: 175032867 (confidence 97%)\n"
        "supplier_vat_number: not read\niban: not read\nbic: not read\ninvoice_number: 81 (confidence 95%)\n"
        "issue_date: 2026-11-20 (confidence 98%)\ntax_event_date: 2026-11-20 (confidence 98%)\ndue_date: not read\n"
        "net: 37.75 EUR (confidence 96%)\nvat: 7.55 EUR (confidence 96%)\ngross: 45.30 EUR (confidence 99%)\n"
        "currency: EUR (confidence 99%)\npayment_method: cash (confidence 94%)\ndocument_kind: invoice (confidence 99%)\n"
        "paid_on_document: no (confidence 91%)\nRead by local models.\n");
    add("Possible cash entries: entry 512 (out 45.30 EUR on 2026-11-20, Lemon Stall)\n");
    CHECK_EQ_STR(test, vlb_ok(&answered), expected);
}

static void t_the_link_and_unlink_examples_are_exact(ctest_t *test) {
    invoices_answered_list linked = vlb_done(VIEW_LIST_TOOL_LINK, 380);
    invoices_answered_list unlinked = vlb_done(VIEW_LIST_TOOL_UNLINK, 380);
    linked.entry = 512;
    unlinked.entry = 512;
    unlinked.pay_before = INVOICES_PAY_PAID;
    CHECK(test, vlb_reset() && vlb_story() && vlb_pay(380, INVOICES_PAID_BY_LEDGER, 512, NULL));
    strcpy(expected, "Linked invoice 380 to cash entry 512: paid in cash.\n");
    add("invoice 380 | 2026-11-20 | Lemon Stall EOOD | EIK 175032867 | no 81 | 45.30 EUR | due 2026-12-04 (none printed) | cash | "
        "IBAN none | paid in cash (cash entry 512)\n");
    add("Cash entry 512: out 45.30 EUR on 2026-11-20 | Lemon Stall; it pays invoices 380.\n");
    CHECK_EQ_STR(test, vlb_ok(&linked), expected);
    CHECK(test, vlb_pay(380, INVOICES_PAID_BY_NONE, 0, NULL));
    strcpy(expected, "Unlinked invoice 380; it was paid in cash (cash entry 512).\n");
    add(line_380);
    CHECK_EQ_STR(test, vlb_ok(&unlinked), expected);
}

static void t_the_correct_example_is_exact(ctest_t *test) {
    invoices_answered_list answered = vlb_done(VIEW_LIST_TOOL_CORRECT, 412);
    vlb_correction correction = {.invoice = 412, .fields = 1u << 3, .iban = "BG70XMPL96611087654321"};
    answered.given = 1u << 3;
    CHECK(test, vlb_reset() && vlb_story() && vlb_correct(&correction));
    strcpy(expected, "Corrected invoice 412: iban.\ninvoice 412 | 2026-12-02 | ");
    add(supplier_line);
    add(" | EIK 204123454 | no 0000004711 | 437.38 EUR | due 2026-12-16 (4 days overdue) | bank_transfer | IBAN "
        "BG70XMPL96611087654321 | unpaid\n");
    CHECK_EQ_STR(test, vlb_ok(&answered), expected);
}

static void t_the_mark_example_is_exact(ctest_t *test) {
    invoices_answered_list answered = vlb_done(VIEW_LIST_TOOL_MARK, 433);
    CHECK(test, vlb_reset() && vlb_story());
    vlb_set_now(vlb_local("2026-12-20", 9, 5));
    CHECK(test, vlb_mark(433, VLB_ANA, "second scan of invoice 412"));
    strcpy(expected, "Marked invoice 433 as not an invoice.\n");
    add("invoice 433 | found 2026-12-05 09:12 | not an invoice, marked by Ana Petrova 2026-12-20 09:05: second scan of invoice "
        "412 | pdf | 230117 bytes | md5 c7382ce3941a33090ca32cf0dfe4ce2e | Drive file 1Exmpl0Fi1e0000000000000000000D04 | "
        "inbox/scan_20261205_091000.pdf\n");
    CHECK_EQ_STR(test, vlb_ok(&answered), expected);
}

CTEST_SUITE("view_list_examples",
            {"the_list_example_is_exact", t_the_list_example_is_exact},
            {"the_get_example_is_exact", t_the_get_example_is_exact},
            {"the_link_and_unlink_examples_are_exact", t_the_link_and_unlink_examples_are_exact},
            {"the_correct_example_is_exact", t_the_correct_example_is_exact},
            {"the_mark_example_is_exact", t_the_mark_example_is_exact})
