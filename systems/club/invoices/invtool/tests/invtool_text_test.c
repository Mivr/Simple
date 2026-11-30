#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/invoices/invtool/tests/itfx.h"

static bool opened(void) {
    return itfx_open(itfx_local("2026-12-01", 10, 0));
}

static void t_due_texts_count_overdue_days_only_when_unpaid(ctest_t *test) {
    uint32_t request;
    CHECK(test, opened());
    CHECK(test, itfx_invoice(1, "204123454", "2026-11-16", "10", "\"due_date\":\"2026-11-30\"") == 1);
    CHECK(test, itfx_invoice(2, "204123454", "2026-11-17", "10", "\"due_date\":\"2026-12-01\"") == 2);
    CHECK(test, itfx_invoice(3, "204123454", "2026-11-16", "10", "\"due_date\":\"2026-11-29\"") == 3);
    CHECK(test, itfx_filler(4) == 4);
    request = itfx_request(1000, itfx_day("2026-12-10"));
    CHECK(test, itfx_link(3, INVOICES_PAID_BY_REQUEST, request));
    CHECK(test, strstr(itfx_ok("get_invoice", "{\"invoice_id\":1}"), "; unpaid, due 2026-11-30 (1 day "
                                                                     "overdue).\n") != NULL);
    CHECK(test, strstr(itfx_ok("get_invoice", "{\"invoice_id\":2}"), "; unpaid, due 2026-12-01.\n") != NULL);
    CHECK(test, strstr(itfx_ok("get_invoice", "{\"invoice_id\":3}"), "; payment requested (request 1), due "
                                                                     "2026-11-29.\n") !=
                 NULL);
    CHECK_EQ_STR(test, itfx_line(itfx_ok("get_invoice", "{\"invoice_id\":4}"), 0), "Invoice 4: waiting to be read.");
}

static void t_amount_texts_name_what_was_not_read(ctest_t *test) {
    const char *text;
    CHECK(test, opened());
    CHECK(test, itfx_filler(1) == 1 && itfx_filler(2) == 2);
    text = itfx_ok("submit_invoice_reading", "{\"invoice_id\":1,\"outcome\":\"read\",\"gross\":12,\"net\":-3.5}");
    CHECK(test, strstr(text, "| 12.00 (currency not read) |") != NULL);
    CHECK(test, strstr(itfx_ok("get_invoice", "{\"invoice_id\":1}"), "\nnet: -3.50 (currency not read)\n") != NULL);
    text = itfx_ok("submit_invoice_reading", "{\"invoice_id\":2,\"outcome\":\"read\",\"currency\":\"EUR\"}");
    CHECK(test, strstr(text, "| gross not read |") != NULL);
}

static void t_a_credit_note_has_nothing_to_pay(ctest_t *test) {
    const char *text;
    CHECK(test, opened());
    CHECK(test, itfx_invoice(1, "204123454", "2026-11-02", "-12.5", "\"document_kind\":\"credit_note\"") == 1);
    text = itfx_ok("list_invoices", "{\"status\":\"all\"}");
    CHECK_EQ_STR(test, itfx_line(text, 1),
                 "invoice 1 | 2026-11-02 | Supplier 1 | EIK 204123454 | no N1 | -12.50 EUR | due 2026-11-16 (none "
                 "printed) | method not printed | IBAN none | credit note, nothing to pay");
    CHECK_EQ_STR(test, itfx_ok("list_invoices", "{}"), "No unpaid invoices.\n");
}

static void t_the_nearly_full_warning_starts_below_a_tenth(ctest_t *test) {
    const char *text;
    CHECK(test, opened());
    CHECK(test, itfx_bulk_files(7372));
    CHECK_EQ_STR(test, itfx_ok("list_invoices", "{}"), "No unpaid invoices.\n");
    CHECK(test, itfx_bulk_files(1));
    CHECK_EQ_STR(test, itfx_ok("list_invoices", "{}"),
                 "No unpaid invoices.\nWarning: the invoice list is nearly full: room for 819 more files, 1024 IBANs "
                 "and "
                 "1572864 bytes of text.\n");
    text = itfx_ok("submit_invoice_file", "{\"drive_file_id\":\"D1\",\"path\":\"p\",\"md5\":"
                                          "\"0123456789abcdef0123456789abcdef\",\"size_bytes\":1,\"mime_type\":\"\"}");
    CHECK(test, itfx_starts(text, "Added invoice 7374: waiting to be read.\n"));
    CHECK_EQ_STR(test, itfx_line(text, 2),
                 "Warning: the invoice list is nearly full: room for 818 more files, 1024 IBANs and 1572861 bytes of "
                 "text.");
    CHECK(test, itfx_text_len() <= INVTOOL_TEXT_BUDGET);
}

static void t_a_waiting_list_lists_unreadable_files_only_on_request(ctest_t *test) {
    CHECK(test, opened());
    CHECK(test, itfx_filler(1) == 1 && itfx_filler(2) == 2);
    CHECK(test, itfx_starts(itfx_ok("submit_invoice_reading", "{\"invoice_id\":1,\"outcome\":\"unreadable\",\"reason\":"
                                                           "\"blurred\"}"),
                         "Recorded"));
    CHECK_EQ_U64(test, itfx_lines(itfx_ok("list_invoice_files_to_read", "{}")), 2);
    CHECK_EQ_STR(test, itfx_line(itfx_ok("list_invoice_files_to_read", "{\"include_unreadable\":true}"), 1),
                 "invoice 1 | found 2026-12-01 10:00 | unreadable: blurred | pdf | 1001 bytes | md5 "
                 "00000000000000000000000000000001 | Drive file 1Fill00000001 | inbox/filler_1.pdf");
}

CTEST_SUITE("invtool_text",
            {"due_texts_count_overdue_days_only_when_unpaid", t_due_texts_count_overdue_days_only_when_unpaid},
            {"amount_texts_name_what_was_not_read", t_amount_texts_name_what_was_not_read},
            {"a_credit_note_has_nothing_to_pay", t_a_credit_note_has_nothing_to_pay},
            {"the_nearly_full_warning_starts_below_a_tenth", t_the_nearly_full_warning_starts_below_a_tenth},
            {"a_waiting_list_lists_unreadable_files_only_on_request",
             t_a_waiting_list_lists_unreadable_files_only_on_request})
