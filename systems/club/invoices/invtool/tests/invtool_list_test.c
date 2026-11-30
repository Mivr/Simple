#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/invoices/invtool/tests/itfx.h"

enum { BUDGET = 24000, EIK_BYTES = 16, ARGS_BYTES = 64 };

static bool opened(void) {
    return itfx_open(itfx_local("2026-12-20", 9, 0));
}

static const char *eik_of(uint32_t group) {
    static char eik[EIK_BYTES];
    int written = snprintf(eik, sizeof eik, "2041%05u", (unsigned)group);
    return written == 9 ? eik : "204123454";
}

static bool invoices_in_groups(uint32_t count, uint32_t groups) {
    uint32_t position;
    for (position = 1; position <= count; position++) {
        if (itfx_invoice(position, eik_of(position % groups), "2026-11-02", "100", "") != position) return false;
    }
    return true;
}

static const char *last_line(const char *text) {
    return itfx_line(text, itfx_lines(text) - 1u);
}

static uint32_t first_id(const char *text) {
    const char *line = itfx_line(text, 1);
    return itfx_starts(line, "invoice ") ? (uint32_t)strtoul(line + 8, NULL, 10) : 0;
}

static uint32_t next_offset(const char *text) {
    const char *found = strstr(text, "call again with offset ");
    return found == NULL ? 0 : (uint32_t)strtoul(found + 23, NULL, 10);
}

static void t_waiting_list_is_cut_at_the_budget_and_offset_continues(ctest_t *test) {
    char arguments[ARGS_BYTES];
    const char *text;
    uint32_t offset, shown;
    CHECK(test, opened());
    CHECK(test, itfx_fillers(200));
    text = itfx_ok("list_invoice_files_to_read", "{}");
    CHECK(test, itfx_text_len() <= BUDGET);
    CHECK_EQ_STR(test, itfx_line(text, 0), "200 files waiting to be read.");
    offset = next_offset(text);
    shown = (uint32_t)itfx_lines(text) - 2u;
    CHECK_EQ_U64(test, offset, shown);
    CHECK(test, offset > 100 && offset < 200);
    CHECK(test, itfx_text_len() + 200u > BUDGET - INVTOOL_NOT_SHOWN_RESERVE);
    snprintf(arguments, sizeof arguments, "{\"offset\":%u}", (unsigned)offset);
    text = itfx_ok("list_invoice_files_to_read", arguments);
    CHECK_EQ_U64(test, first_id(text), offset + 1u);
    CHECK_EQ_U64(test, itfx_lines(text), 1u + 200u - offset);
    CHECK(test, itfx_starts(last_line(text), "invoice 200 |"));
}

static void t_the_unpaid_totals_follow_a_cut_page(ctest_t *test) {
    char arguments[ARGS_BYTES];
    const char *text;
    uint32_t offset;
    CHECK(test, opened());
    CHECK(test, invoices_in_groups(200, 1));
    text = itfx_ok("list_invoices", "{}");
    CHECK(test, itfx_text_len() <= BUDGET);
    CHECK_EQ_STR(test, itfx_line(text, 0), "200 unpaid invoices.");
    CHECK_EQ_STR(test, last_line(text), "Total unpaid: 20000.00 EUR in 200 invoices.");
    CHECK(test, strstr(text, "To pay, by supplier and IBAN (1 group):\nSupplier 1 | EIK 204100000 | IBAN none | 200 "
                          "invoices | 20000.00 EUR\n") != NULL);
    offset = next_offset(text);
    CHECK(test, offset > 0 && offset < 200);
    snprintf(arguments, sizeof arguments, "{\"offset\":%u}", (unsigned)offset);
    text = itfx_ok("list_invoices", arguments);
    CHECK_EQ_U64(test, first_id(text), offset + 1u);
    CHECK(test, strstr(text, "not shown") == NULL);
    CHECK_EQ_STR(test, last_line(text), "Total unpaid: 20000.00 EUR in 200 invoices.");
}

static void t_more_than_thirty_groups_are_counted_not_shown(ctest_t *test) {
    const char *text;
    CHECK(test, opened());
    CHECK(test, invoices_in_groups(40, 40));
    text = itfx_ok("list_invoices", "{}");
    CHECK(test, strstr(text, "To pay, by supplier and IBAN (40 groups):\nSupplier 1 | EIK 204100001 |") != NULL);
    CHECK(test, strstr(text, "\n10 more groups not shown.\nTotal unpaid: 4000.00 EUR in 40 invoices.\n") != NULL);
    CHECK(test, strstr(text, "Supplier 30 | EIK 204100030 | IBAN none | 1 invoice | 100.00 EUR\n") != NULL);
    CHECK(test, strstr(text, "Supplier 31 | EIK 204100031 | IBAN none") == NULL);
}

static void t_duplicates_and_other_currencies_are_not_summed(ctest_t *test) {
    const char *text;
    CHECK(test, opened());
    CHECK(test, itfx_invoice(1, "204123454", "2026-11-02", "100", "") == 1);
    CHECK(test, itfx_invoice(2, "204123454", "2026-11-03", "50", "\"currency\":\"BGN\"") == 2);
    CHECK(test, itfx_invoice(3, "175032867", "2026-11-04", "30", "\"currency\":\"USD\"") == 3);
    CHECK(test, itfx_starts(itfx_ok("correct_invoice",
                                    "{\"invoice_id\":2,\"invoice_number\":\"N1\",\"currency\":\"EUR\"}"),
                         "Corrected invoice 2: invoice_number, currency."));
    text = itfx_ok("list_invoices", "{}");
    CHECK(test, strstr(text, "| 100.00 EUR | due 2026-11-16 (none printed) (34 days overdue) | method not printed | "
                             "IBAN "
                          "none | unpaid | possible duplicate of invoice 2\n") != NULL);
    CHECK(test, strstr(text, "| 30.00 USD |") != NULL);
    CHECK_EQ_STR(test, last_line(text),
                 "Total unpaid: 100.00 EUR in 1 invoice; 1 in other currencies not summed; 1 possible duplicate not "
                 "summed.");
}

static void t_the_header_names_the_filter(ctest_t *test) {
    CHECK(test, opened());
    CHECK_EQ_STR(test, itfx_ok("list_invoices",
                            "{\"status\":\"paid\",\"from_date\":\"2026-01-01\",\"to_date\":\"2026-02-01\",\"supplier\":"
                            "\"Lemon\"}"),
                 "No paid invoices from 2026-01-01 to 2026-02-01 of supplier \"Lemon\".\n");
    CHECK_EQ_STR(test, itfx_ok("list_invoices", "{\"status\":\"problems\",\"to_date\":\"2026-02-01\"}"),
                 "No invoices with problems to 2026-02-01.\n");
    CHECK_EQ_STR(test, itfx_ok("list_invoices", "{\"status\":\"all\"}"), "No files.\n");
    CHECK_EQ_STR(test, itfx_ok("list_invoice_files_to_read", "{\"include_unreadable\":true}"),
                 "No files waiting to be read.\n");
    CHECK(test, itfx_filler(1) == 1);
    CHECK_EQ_STR(test, itfx_line(itfx_ok("list_invoices", "{\"status\":\"all\"}"), 0), "1 file.");
    CHECK_EQ_STR(test, itfx_line(itfx_ok("list_invoice_files_to_read", "{\"include_unreadable\":true}"), 0),
                 "1 file waiting to be read or read again.");
}

static void t_paid_invoices_are_totalled(ctest_t *test) {
    const char *text;
    CHECK(test, opened());
    CHECK(test, itfx_invoice(1, "204123454", "2026-11-02", "100.5", "\"paid_on_document\":true") == 1);
    CHECK(test,
          itfx_invoice(2, "204123454", "2026-11-03", "1.95", "\"currency\":\"BGN\",\"paid_on_document\":true") == 2);
    CHECK(test, itfx_invoice(3, "204123454", "2026-11-04", "7", "") == 3);
    text = itfx_ok("list_invoices", "{\"status\":\"paid\"}");
    CHECK_EQ_STR(test, itfx_line(text, 0), "2 paid invoices.");
    CHECK(test, strstr(text, "| 1.95 BGN (1.00 EUR) | due 2026-11-17 (none printed) | method not printed | IBAN none | "
                          "paid on the document\n") != NULL);
    CHECK_EQ_STR(test, last_line(text), "Total paid: 101.50 EUR in 2 invoices.");
    CHECK_EQ_STR(test, itfx_line(itfx_ok("list_invoices", "{\"supplier\":\"204123454\"}"), 0), "1 unpaid invoice of "
                                                                                             "supplier \"204123454\".");
}

CTEST_SUITE("invtool_list",
            {"waiting_list_is_cut_at_the_budget_and_offset_continues",
             t_waiting_list_is_cut_at_the_budget_and_offset_continues},
            {"the_unpaid_totals_follow_a_cut_page", t_the_unpaid_totals_follow_a_cut_page},
            {"more_than_thirty_groups_are_counted_not_shown", t_more_than_thirty_groups_are_counted_not_shown},
            {"duplicates_and_other_currencies_are_not_summed", t_duplicates_and_other_currencies_are_not_summed},
            {"the_header_names_the_filter", t_the_header_names_the_filter},
            {"paid_invoices_are_totalled", t_paid_invoices_are_totalled})
