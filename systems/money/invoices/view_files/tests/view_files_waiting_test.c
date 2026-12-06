#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/invoices/view_files/tests/view_files_bench.h"

enum { BUDGET = 24000, RESERVE = 128 };

static bool opened(void) {
    if (!vfb_reset()) return false;
    vfb_set_now(vfb_local("2026-12-01", 10, 0));
    return vfb_seed_people();
}

static uint32_t first_id(void) {
    const char *line = vfb_line(1);
    return strncmp(line, "invoice ", 8) == 0 ? (uint32_t)strtoul(line + 8, NULL, 10) : 0u;
}

static uint32_t next_offset(void) {
    const char *found = strstr(vfb_text(), "call again with offset ");
    return found == NULL ? 0u : (uint32_t)strtoul(found + 23, NULL, 10);
}

static void t_no_waiting_file_says_so(ctest_t *test) {
    invoices_answered_files answered = vfb_waiting(false, 0);
    CHECK(test, opened());
    CHECK_EQ_STR(test, vfb_ok(&answered), "No files waiting to be read.\n");
    CHECK(test, vfb_filler(1) == 1 && vfb_invoice(2, "204123454", "2026-11-20", 4530) == 2);
    CHECK(test, vfb_ok(&answered)[0] == '1');
    CHECK_EQ_STR(test, vfb_line(0), "1 file waiting to be read.");
    CHECK_EQ_U64(test, vfb_lines(), 2);
}

static void t_the_list_is_cut_at_the_budget_and_offset_continues(ctest_t *test) {
    invoices_answered_files answered = vfb_waiting(false, 0);
    uint32_t offset;
    CHECK(test, opened() && vfb_fillers(200));
    CHECK(test, vfb_ok(&answered)[0] == '2');
    CHECK(test, vfb_text_bytes() <= BUDGET);
    CHECK_EQ_STR(test, vfb_line(0), "200 files waiting to be read.");
    offset = next_offset();
    CHECK_EQ_U64(test, offset, vfb_lines() - 2u);
    CHECK(test, offset > 100 && offset < 200);
    CHECK(test, vfb_text_bytes() + 200u > BUDGET - RESERVE);
    answered = vfb_waiting(false, offset);
    CHECK(test, vfb_ok(&answered)[0] == '2');
    CHECK_EQ_U64(test, first_id(), offset + 1u);
    CHECK_EQ_U64(test, vfb_lines(), 1u + 200u - offset);
    CHECK(test, strstr(vfb_line(vfb_lines() - 1u), "invoice 200 |") == vfb_line(vfb_lines() - 1u));
}

static void t_a_list_without_a_cut_has_no_not_shown_line(ctest_t *test) {
    invoices_answered_files answered = vfb_waiting(false, 0);
    CHECK(test, opened() && vfb_fillers(3));
    vfb_invoices()->n_records = 3;
    CHECK(test, vfb_ok(&answered)[0] == '3');
    CHECK(test, strstr(vfb_text(), "not shown") == NULL);
    answered = vfb_waiting(false, 5);
    CHECK_EQ_STR(test, vfb_ok(&answered), "3 files waiting to be read.\n");
}

static void t_unreadable_files_are_listed_only_on_request(ctest_t *test) {
    invoices_answered_files plain = vfb_waiting(false, 0);
    invoices_answered_files more = vfb_waiting(true, 0);
    vfb_reading reading = {.invoice = 1, .outcome = INVOICES_UNREADABLE, .note = "blurred", .supplier = "", .number = ""};
    CHECK(test, opened() && vfb_filler(1) == 1 && vfb_filler(2) == 2 && vfb_read(&reading));
    CHECK(test, vfb_ok(&plain)[0] == '1');
    CHECK_EQ_U64(test, vfb_lines(), 2);
    CHECK(test, vfb_ok(&more)[0] == '2');
    CHECK_EQ_STR(test, vfb_line(0), "2 files waiting to be read or read again.");
    CHECK_EQ_STR(test, vfb_line(1),
                 "invoice 1 | found 2026-12-01 10:00 | unreadable: blurred | pdf | 1001 bytes | md5 "
                 "00000000000000000000000000000001 | Drive file 1Fill00000001 | inbox/filler_1.pdf");
}

static void t_the_nearly_full_warning_starts_below_a_tenth(ctest_t *test) {
    invoices_answered_files answered = vfb_waiting(false, 0);
    CHECK(test, opened());
    vfb_invoices()->n_records = 7372;
    CHECK_EQ_STR(test, vfb_ok(&answered), "No files waiting to be read.\n");
    vfb_invoices()->n_records = 7373;
    CHECK_EQ_STR(test, vfb_ok(&answered),
                 "No files waiting to be read.\nWarning: the invoice list is nearly full: room for 819 more files, 1024 IBANs and "
                 "524288 bytes of text.\n");
}

CTEST_SUITE("view_files_waiting",
            {"no_waiting_file_says_so", t_no_waiting_file_says_so},
            {"the_list_is_cut_at_the_budget_and_offset_continues", t_the_list_is_cut_at_the_budget_and_offset_continues},
            {"a_list_without_a_cut_has_no_not_shown_line", t_a_list_without_a_cut_has_no_not_shown_line},
            {"unreadable_files_are_listed_only_on_request", t_unreadable_files_are_listed_only_on_request},
            {"the_nearly_full_warning_starts_below_a_tenth", t_the_nearly_full_warning_starts_below_a_tenth})
