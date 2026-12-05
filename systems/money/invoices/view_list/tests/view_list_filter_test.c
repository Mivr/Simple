#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/invoices/view_list/tests/view_list_bench.h"

enum { BUDGET = 24000 };

static bool opened(void) {
    if (!vlb_reset() || !vlb_seed_people()) return false;
    vlb_set_now(vlb_local("2026-12-01", 10, 0));
    return true;
}

static const char *named(uint8_t status, const char *from_date, const char *to_date, const char *supplier) {
    invoices_answered_list answered = vlb_list(status, from_date, to_date, 0);
    return vlb_listed(&answered, supplier);
}

static void t_dates_filter_both_ends_inclusive(ctest_t *test) {
    CHECK(test, opened() && vlb_invoice(1, "204123454", "2026-11-02", 1000) == 1);
    CHECK(test, vlb_invoice(2, "204123454", "2026-11-03", 1000) == 2 && vlb_invoice(3, "204123454", "2026-11-04", 1000) == 3);
    named(INVOICES_LIST_UNPAID, "2026-11-03", "2026-11-03", "");
    CHECK_EQ_STR(test, vlb_line(0), "1 unpaid invoice from 2026-11-03 to 2026-11-03.");
    named(INVOICES_LIST_UNPAID, "2026-11-03", NULL, "");
    CHECK_EQ_STR(test, vlb_line(0), "2 unpaid invoices from 2026-11-03.");
    named(INVOICES_LIST_UNPAID, NULL, "2026-11-03", "");
    CHECK_EQ_STR(test, vlb_line(0), "2 unpaid invoices to 2026-11-03.");
}

static void t_a_file_without_an_issue_date_is_dated_by_the_day_it_was_found(ctest_t *test) {
    CHECK(test, opened() && vlb_filler(1) == 1);
    named(INVOICES_LIST_ALL, "2026-12-01", "2026-12-01", "");
    CHECK_EQ_STR(test, vlb_line(0), "1 file from 2026-12-01 to 2026-12-01.");
    named(INVOICES_LIST_ALL, "2026-12-02", NULL, "");
    CHECK_EQ_STR(test, vlb_line(0), "No files from 2026-12-02.");
}

static void t_the_supplier_filter_folds_a_name_and_matches_an_eik_whole(ctest_t *test) {
    CHECK(test, opened() && vlb_invoice(1, "204123454", "2026-11-02", 1000) == 1);
    CHECK(test, vlb_invoice(2, "175032867", "2026-11-02", 1000) == 2);
    named(INVOICES_LIST_UNPAID, NULL, NULL, "SUPPLIER 2");
    CHECK_EQ_STR(test, vlb_line(0), "1 unpaid invoice of supplier \"SUPPLIER 2\".");
    named(INVOICES_LIST_UNPAID, NULL, NULL, "supplier");
    CHECK_EQ_STR(test, vlb_line(0), "2 unpaid invoices of supplier \"supplier\".");
    named(INVOICES_LIST_UNPAID, NULL, NULL, "20412");
    CHECK_EQ_STR(test, vlb_line(0), "No unpaid invoices of supplier \"20412\".");
    named(INVOICES_LIST_UNPAID, NULL, NULL, "204123454");
    CHECK_EQ_STR(test, vlb_line(0), "1 unpaid invoice of supplier \"204123454\".");
    named(INVOICES_LIST_UNPAID, NULL, NULL, "a very long name that no supplier has at all");
    CHECK_EQ_STR(test, vlb_line(0), "No unpaid invoices of supplier \"a very long name that no supplier has at all\".");
}

static void t_the_supplier_filter_folds_the_whole_alphabet_and_every_digit(ctest_t *test) {
    CHECK(test, opened() && vlb_invoice(1, "204123459", "2026-11-02", 1000) == 1);
    CHECK(test, vlb_text_set(1, INVOICES_FIELD_SUPPLIER, "Zed Zinc EOOD"));
    named(INVOICES_LIST_UNPAID, NULL, NULL, "zed zinc");
    CHECK_EQ_STR(test, vlb_line(0), "1 unpaid invoice of supplier \"zed zinc\".");
    named(INVOICES_LIST_UNPAID, NULL, NULL, "ZINC EOOD");
    CHECK_EQ_STR(test, vlb_line(0), "1 unpaid invoice of supplier \"ZINC EOOD\".");
    named(INVOICES_LIST_UNPAID, NULL, NULL, "204123459");
    CHECK_EQ_STR(test, vlb_line(0), "1 unpaid invoice of supplier \"204123459\".");
    named(INVOICES_LIST_UNPAID, NULL, NULL, "20412345");
    CHECK_EQ_STR(test, vlb_line(0), "No unpaid invoices of supplier \"20412345\".");
}

static void t_the_problems_filter_lists_what_needs_a_look(ctest_t *test) {
    vlb_reading bare;
    CHECK(test, opened() && vlb_invoice(1, "204123454", "2026-11-02", 1000) == 1 && vlb_filler(2) == 2 && vlb_filler(3) == 3);
    bare = vlb_reading_of(2, NULL, "", 0);
    bare.outcome = INVOICES_READ;
    CHECK(test, vlb_read(&bare));
    named(INVOICES_LIST_PROBLEMS, NULL, NULL, "");
    CHECK_EQ_STR(test, vlb_line(0), "1 invoice with problems.");
    CHECK(test, vlb_has("invoice 2 | found 2026-12-01 | Supplier 2 | EIK none | no N2 | gross not read |"));
    CHECK(test, vlb_has("| check: supplier_eik, issue_date, gross"));
}

static void t_a_requested_payment_is_unpaid_and_a_dead_link_is_not_paid(ctest_t *test) {
    CHECK(test, opened() && vlb_invoice(1, "204123454", "2026-11-02", 1000) == 1 && vlb_invoice(2, "204123454", "2026-11-03", 2000) == 2);
    CHECK(test, vlb_request(MONEY_BANK_REQUESTED) == 1u && vlb_pay(1, INVOICES_PAID_BY_REQUEST, 1, NULL));
    CHECK(test, vlb_request(MONEY_BANK_PAID) == 2u && vlb_pay(2, INVOICES_PAID_BY_REQUEST, 2, NULL));
    named(INVOICES_LIST_UNPAID, NULL, NULL, "");
    CHECK_EQ_STR(test, vlb_line(0), "1 unpaid invoice.");
    CHECK(test, vlb_has("| 1 invoice | 10.00 EUR | 1 payment requested\n"));
    named(INVOICES_LIST_PAID, NULL, NULL, "");
    CHECK_EQ_STR(test, vlb_line(0), "1 paid invoice.");
    CHECK(test, vlb_set_request(2, MONEY_BANK_CANCELLED));
    named(INVOICES_LIST_PAID, NULL, NULL, "");
    CHECK_EQ_STR(test, vlb_line(0), "No paid invoices.");
}

static void t_an_offset_past_the_matches_adds_no_more_line(ctest_t *test) {
    invoices_answered_list answered = vlb_list(INVOICES_LIST_UNPAID, NULL, NULL, 5);
    CHECK(test, opened() && vlb_invoice(1, "204123454", "2026-11-02", 1000) == 1 && vlb_invoice(2, "204123454", "2026-11-03", 1000) == 2);
    CHECK(test, strcmp(vlb_listed(&answered, ""), "(error)") != 0);
    CHECK_EQ_STR(test, vlb_line(0), "2 unpaid invoices.");
    CHECK(test, !vlb_has("not shown") && !vlb_has("\ninvoice "));
    CHECK(test, vlb_has("Total unpaid: 20.00 EUR in 2 invoices.\n"));
}

static bool has_cut_line(void) {
    return strstr(vlb_text(), "call again with offset ") != NULL && strstr(vlb_text(), " more files not shown; ") != NULL;
}

static uint32_t cut_offset(void) {
    const char *found = strstr(vlb_text(), "call again with offset ");
    return found == NULL ? 0u : (uint32_t)strtoul(found + 23, NULL, 10);
}

static void t_files_are_cut_at_the_budget_and_the_offset_continues(ctest_t *test) {
    invoices_answered_list answered = vlb_list(INVOICES_LIST_ALL, NULL, NULL, 0);
    CHECK(test, opened() && vlb_fillers(200));
    CHECK(test, strcmp(vlb_listed(&answered, ""), "(error)") != 0);
    CHECK(test, vlb_text_bytes() <= BUDGET && vlb_text_bytes() + 200u > BUDGET - 128u);
    CHECK(test, has_cut_line());
    answered.offset = cut_offset();
    CHECK_EQ_U64(test, answered.offset, vlb_lines() - 2u);
    CHECK(test, strcmp(vlb_listed(&answered, ""), "(error)") != 0);
    CHECK(test, vlb_has("\ninvoice 200 |") && !vlb_has("not shown"));
}

CTEST_SUITE("view_list_filter",
            {"dates_filter_both_ends_inclusive", t_dates_filter_both_ends_inclusive},
            {"a_file_without_an_issue_date_is_dated_by_the_day_it_was_found",
             t_a_file_without_an_issue_date_is_dated_by_the_day_it_was_found},
            {"the_supplier_filter_folds_a_name_and_matches_an_eik_whole",
             t_the_supplier_filter_folds_a_name_and_matches_an_eik_whole},
            {"the_supplier_filter_folds_the_whole_alphabet_and_every_digit",
             t_the_supplier_filter_folds_the_whole_alphabet_and_every_digit},
            {"the_problems_filter_lists_what_needs_a_look", t_the_problems_filter_lists_what_needs_a_look},
            {"a_requested_payment_is_unpaid_and_a_dead_link_is_not_paid",
             t_a_requested_payment_is_unpaid_and_a_dead_link_is_not_paid},
            {"an_offset_past_the_matches_adds_no_more_line", t_an_offset_past_the_matches_adds_no_more_line},
            {"files_are_cut_at_the_budget_and_the_offset_continues", t_files_are_cut_at_the_budget_and_the_offset_continues})
