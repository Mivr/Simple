#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/invoices/invtool/tests/itfx.h"

static const char cash_extra[] = "\"payment_method\":\"cash\",\"reason\":\"two pages\"";

static bool opened(void) {
    return itfx_open(itfx_local("2026-12-01", 10, 0));
}

static uint32_t cash_invoice(void) {
    return itfx_invoice(1, "175032867", "2026-11-20", "45.30", cash_extra);
}

static void t_a_file_found_by_md5_shows_two_lines(ctest_t *test) {
    CHECK(test, opened());
    CHECK(test, itfx_filler(1) == 1);
    CHECK_EQ_STR(test, itfx_ok("get_invoice", "{\"md5\":\"00000000000000000000000000000001\"}"),
                 "Invoice 1: waiting to be read.\nFile: inbox/filler_1.pdf | Drive file 1Fill00000001 "
                 "(https://drive.google.com/file/d/1Fill00000001/view) | pdf | 1001 bytes | md5 "
                 "00000000000000000000000000000001 | modified unknown | found 2026-12-01 10:00\n");
    CHECK_EQ_STR(test, itfx_ok("get_invoice", "{\"md5\":\"0000000000000000000000000000000F\"}"),
                 "No invoice has md5 0000000000000000000000000000000f.\n");
}

static void t_each_request_status_is_shown(ctest_t *test) {
    uint32_t request;
    CHECK(test, opened());
    CHECK(test, itfx_invoice(1, "204123454", "2026-11-20", "45.30", "") == 1);
    request = itfx_request(4530, itfx_day("2026-12-10"));
    CHECK(test, itfx_link(1, INVOICES_PAID_BY_REQUEST, request));
    CHECK(test, itfx_starts(itfx_ok("get_invoice", "{\"invoice_id\":1}"),
                         "Invoice 1: read; payment requested (request 1), due 2026-12-04 (none printed).\n"));
    CHECK(test, strstr(itfx_ok("get_invoice", "{\"invoice_id\":1}"), "\nPayment request 1: requested.\n") != NULL);
    CHECK(test, itfx_cancel_request(request));
    CHECK(test, itfx_starts(itfx_ok("get_invoice", "{\"invoice_id\":1}"),
                         "Invoice 1: read; unpaid; request 1 was cancelled, due 2026-12-04 (none printed).\n"));
    CHECK(test, strstr(itfx_ok("get_invoice", "{\"invoice_id\":1}"), "\nPayment request 1: cancelled.\n") != NULL);
    request = itfx_request(4530, itfx_day("2026-12-10"));
    CHECK(test, itfx_link(1, INVOICES_PAID_BY_REQUEST, request) && itfx_pay_request(request));
    CHECK(test, itfx_starts(itfx_ok("get_invoice", "{\"invoice_id\":1}"),
                         "Invoice 1: read; paid by bank (request 2), due 2026-12-04 (none printed).\n"));
}

static void t_a_voided_cash_link_is_shown_dead(ctest_t *test) {
    uint32_t entry;
    const char *text;
    CHECK(test, opened());
    CHECK(test, cash_invoice() == 1);
    entry = itfx_cash(itfx_day("2026-11-20"), 4530, LEDGER_OUT, LEDGER_KIND_EXPENSE, "Lemon Stall");
    CHECK(test, itfx_starts(itfx_ok("link_invoice_payment", "{\"invoice_id\":1,\"cash_entry_id\":1}"), "Linked"));
    CHECK(test, itfx_void_cash(entry));
    text = itfx_ok("get_invoice", "{\"invoice_id\":1}");
    CHECK(test, itfx_starts(text, "Invoice 1: read; unpaid; cash entry 1 was voided, due 2026-12-04 (none "
                                  "printed).\n"));
    CHECK(test, strstr(text, "\nCash entry 1: out 45.30 EUR on 2026-11-20 | Lemon Stall | VOIDED; it pays invoices 1.\n"
                          "No cash entry of 45.30 EUR found near the invoice date.\nReader note: two pages\n") != NULL);
}

static void t_corrections_flags_and_notes_are_marked(ctest_t *test) {
    const char *text;
    CHECK(test, opened());
    CHECK(test, itfx_filler(1) == 1);
    CHECK(test, itfx_starts(itfx_ok("submit_invoice_reading",
                                 "{\"invoice_id\":1,\"outcome\":\"read\",\"gross\":12,\"currency\":\"BGN\","
                                 "\"confidence\":"
                                 "{\"gross\":40,\"currency\":88},\"needs_review\":[\"currency\",\"gross\"],"
                                 "\"extractors\":\"local_and_claude\"}"),
                         "Recorded"));
    itfx_set_caller(ITFX_VERA);
    CHECK(test, itfx_starts(itfx_ok("correct_invoice", "{\"invoice_id\":1,\"gross\":13}"), "Corrected invoice 1: "
                                                                                           "gross."));
    CHECK(test, itfx_starts(itfx_ok("link_invoice_payment", "{\"invoice_id\":1,\"paid_elsewhere\":\"owner's card\"}"),
                         "Marked invoice 1 as paid elsewhere."));
    text = itfx_ok("get_invoice", "{\"invoice_id\":1}");
    CHECK(test, strstr(text, "\ngross: 13.00 BGN (6.65 EUR) (corrected)\ncurrency: BGN (confidence 88%) NEEDS "
                             "CHECK\n") !=
                 NULL);
    CHECK(test, strstr(text, "\npaid_on_document: no\nRead by local models and Claude.\nCorrected by Вера Иванова "
                          "2026-12-01 10:00.\n") != NULL);
    CHECK(test, itfx_starts(text, "Invoice 1: read; paid elsewhere: owner's card, due unknown.\n"));
    CHECK(test, strstr(text, "\nNote: owner's card\n") != NULL);
    CHECK(test, strstr(text, "Check: the reader asks a person to check currency;") != NULL);
}

static void t_a_marked_file_shows_its_note(ctest_t *test) {
    const char *text;
    CHECK(test, opened());
    CHECK(test, itfx_filler(1) == 1);
    itfx_set_caller(ITFX_UNKNOWN);
    CHECK(test, itfx_starts(itfx_ok("mark_not_an_invoice", "{\"invoice_id\":1,\"reason\":\"a statement\"}"), "Marked"));
    text = itfx_ok("get_invoice", "{\"invoice_id\":1}");
    CHECK(test, itfx_starts(text, "Invoice 1: not an invoice, marked by person 9 2026-12-01 10:00: a statement.\n"));
    CHECK(test, strstr(text, "\nNote: a statement\n") != NULL);
    CHECK_EQ_U64(test, itfx_lines(text), 3);
}

static void t_cash_candidates_are_listed_nearest_first(ctest_t *test) {
    CHECK(test, opened());
    CHECK(test, cash_invoice() == 1);
    CHECK(test, itfx_cash(itfx_day("2026-11-25"), 4530, LEDGER_OUT, LEDGER_KIND_EXPENSE, "Far") == 1);
    CHECK(test, itfx_cash(itfx_day("2026-11-21"), 4530, LEDGER_OUT, LEDGER_KIND_EXPENSE, "Near") == 2);
    CHECK(test, itfx_cash(itfx_day("2026-11-21"), 4531, LEDGER_OUT, LEDGER_KIND_EXPENSE, "Other amount") == 3);
    CHECK(test, strstr(itfx_ok("get_invoice", "{\"invoice_id\":1}"),
                    "\nPossible cash entries: entry 2 (out 45.30 EUR on 2026-11-21, Near), entry 1 (out 45.30 EUR on "
                    "2026-11-25, Far)\n") != NULL);
}

CTEST_SUITE("invtool_get", {"a_file_found_by_md5_shows_two_lines", t_a_file_found_by_md5_shows_two_lines},
            {"each_request_status_is_shown", t_each_request_status_is_shown},
            {"a_voided_cash_link_is_shown_dead", t_a_voided_cash_link_is_shown_dead},
            {"corrections_flags_and_notes_are_marked", t_corrections_flags_and_notes_are_marked},
            {"a_marked_file_shows_its_note", t_a_marked_file_shows_its_note},
            {"cash_candidates_are_listed_nearest_first", t_cash_candidates_are_listed_nearest_first})
